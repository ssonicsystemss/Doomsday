"""Uruchamianie programow: bez shella, bez kluczy w srodowisku, STOP zamyka caly proces z potomkami."""
import json
import os
import re
import signal
import subprocess
import threading
import time
from pathlib import Path

WINDOWS = os.name == "nt"
HERE = Path(__file__).resolve().parent


class CallError(Exception):
    pass


class Stopped(Exception):
    pass


SECRET = re.compile(r"(TOKEN|SECRET|PASSWORD|API_?KEY|CREDENTIAL)", re.I)
DROP_PREFIX = ("ANTHROPIC_", "OPENAI_", "GH_", "GITHUB_", "AWS_", "CLAUDE_CODE_", "CLAUDECODE", "NODE_OPTIONS")


def clean_env(extra=None):
    env = {k: v for k, v in os.environ.items()
           if k.upper() == "CLAUDE_CODE_GIT_BASH_PATH"
           or (not SECRET.search(k) and not k.upper().startswith(DROP_PREFIX))}
    env["NoDefaultCurrentDirectoryInExePath"] = "1"
    env.update(extra or {})
    return env


# ------------------------------------------------------------------ szukanie programow
def _search(names):
    cwd = Path.cwd().resolve()
    for d in os.environ.get("PATH", "").split(os.pathsep):
        d = d.strip('"')
        if not d or not os.path.isabs(d):
            continue                                   # nigdy z biezacego folderu
        real = Path(d).resolve()
        if real == cwd or real == HERE or HERE in real.parents:
            continue
        for n in names:
            p = Path(d) / n
            if p.is_file() and (WINDOWS or os.access(p, os.X_OK)):
                return p
    return None


def find_program(name, package=None):
    """Lista poczatkowych argumentow albo None. Plik .cmd z npm omijamy: czytamy, co uruchamia,
    i startujemy to bezposrednio, zeby cmd.exe niczego nie interpretowal."""
    p = _search([name + ".exe"] if WINDOWS else [name])
    if p:
        return [str(p)]
    if not (WINDOWS and package):
        return None
    shim = _search([name + ".cmd"])
    if not shim:
        return None
    root = shim.parent / "node_modules" / package
    try:
        entry = json.loads((root / "package.json").read_text(encoding="utf-8"))["bin"]
        entry = entry if isinstance(entry, str) else entry[name]
        target = (root / entry).resolve(strict=True)
    except (OSError, ValueError, KeyError, TypeError):
        return None
    if root.resolve() not in target.parents:
        return None
    if target.suffix.lower() == ".exe":
        return [str(target)]
    # npm Codexa to tylko starter w node: prawdziwy program lezy w paczce dla Windows
    native = [p for base in (root, root.parent) for p in base.glob("**/%s-win32-*/vendor/*/bin/%s.exe" % (name, name))]
    if native:
        return [str(native[0].resolve())]
    node = _search(["node.exe"])
    return [str(node), str(target)] if node else None


# ------------------------------------------------------------------ grupa procesow
class _Job:
    """Windows Job Object: zamkniecie uchwytu zabija wszystkie procesy, takze osierocone."""

    def __init__(self):
        import ctypes
        from ctypes import wintypes as w

        class Basic(ctypes.Structure):
            _fields_ = [("a", ctypes.c_int64), ("b", ctypes.c_int64), ("LimitFlags", w.DWORD), ("c", ctypes.c_size_t),
                        ("d", ctypes.c_size_t), ("e", w.DWORD), ("f", ctypes.c_size_t), ("g", w.DWORD), ("h", w.DWORD)]

        class Extended(ctypes.Structure):
            _fields_ = [("Basic", Basic), ("io", ctypes.c_uint64 * 6), ("p", ctypes.c_size_t * 4)]
        self.k = ctypes.WinDLL("kernel32", use_last_error=True)
        self.k.CreateJobObjectW.restype = w.HANDLE
        self.k.CreateJobObjectW.argtypes = [ctypes.c_void_p, w.LPCWSTR]
        self.k.SetInformationJobObject.argtypes = [w.HANDLE, ctypes.c_int, ctypes.c_void_p, w.DWORD]
        self.k.AssignProcessToJobObject.argtypes = [w.HANDLE, w.HANDLE]
        self.k.CloseHandle.argtypes = [w.HANDLE]
        self.nt = ctypes.WinDLL("ntdll")
        self.nt.NtResumeProcess.argtypes = [w.HANDLE]
        self.h = self.k.CreateJobObjectW(None, None)
        info = Extended()
        info.Basic.LimitFlags = 0x2000                 # KILL_ON_JOB_CLOSE
        if not self.h or not self.k.SetInformationJobObject(self.h, 9, ctypes.byref(info), ctypes.sizeof(info)):
            self.close()
            raise CallError("Windows nie pozwolił utworzyć zabezpieczonej grupy procesów.")

    def adopt(self, proc):
        """Proces startuje wstrzymany: najpierw trafia do grupy, dopiero potem rusza."""
        ok = self.k.AssignProcessToJobObject(self.h, int(proc._handle)) and self.nt.NtResumeProcess(int(proc._handle)) == 0
        if not ok:
            proc.kill()
            self.close()
            raise CallError("Windows nie pozwolił objąć programu kontrolą STOP.")

    def close(self):
        if self.h:
            self.k.CloseHandle(self.h)
            self.h = None


def _kill_group(proc, job):
    if job:
        job.close()
    elif not WINDOWS:
        try:
            os.killpg(proc.pid, signal.SIGKILL)        # pid == pgid; dziala tez, gdy rodzic juz sie skonczyl
        except (ProcessLookupError, PermissionError):
            pass


def run_process(cmd, text, cwd, timeout, stop, env=None, box=None):
    """(kod, stdout, stderr). Po powrocie z tej funkcji nie zyje zaden proces z grupy."""
    if stop.is_set():
        raise Stopped()
    job = _Job() if WINDOWS else None
    if box is not None:
        import container
        try:
            box.refresh()
            code, out, err = container.run(box.program, cmd, text, cwd or box.work, timeout, stop, {**box.env(clean_env()), **(env or {})}, job)
        except container.ContainerError as e:
            job.close()
            raise CallError(str(e))
        if code == "stop":
            raise Stopped()
        if code == "czas":
            raise CallError("Brak odpowiedzi w ciągu %d s – przerwano. Nie ponawiam automatycznie." % timeout)
        return code, out, err
    opts = {"creationflags": subprocess.CREATE_NO_WINDOW | 0x4} if WINDOWS else {"start_new_session": True}
    try:
        proc = subprocess.Popen(cmd, stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                                cwd=cwd, env=clean_env(env), **opts)
    except OSError as e:
        if job:
            job.close()
        raise CallError("Nie można uruchomić programu: %s" % e)
    if job:
        job.adopt(proc)
    got = {}

    def talk():
        try:
            got["out"], got["err"] = proc.communicate(text.encode("utf-8"))
        except (OSError, ValueError) as e:
            got["fail"] = str(e)

    t = threading.Thread(target=talk, daemon=True)
    t.start()
    end = time.monotonic() + timeout
    try:
        while t.is_alive():
            t.join(0.1)
            if stop.is_set():
                raise Stopped()
            if t.is_alive() and time.monotonic() >= end:
                raise CallError("Brak odpowiedzi w ciągu %d s – przerwano. Nie ponawiam automatycznie." % timeout)
    finally:
        _kill_group(proc, job)
        t.join(5)
    if "out" not in got:
        raise CallError("Błąd komunikacji z programem: " + got.get("fail", "brak wyniku"))
    return proc.returncode, got["out"].decode("utf-8", "replace"), got["err"].decode("utf-8", "replace")
