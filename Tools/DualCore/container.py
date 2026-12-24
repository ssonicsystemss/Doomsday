"""Pudelko Windows (AppContainer): system sam odmawia programowi dostepu do plikow uzytkownika. Bez administratora.

Program w srodku widzi tylko Windows, wlasny plik .exe i jeden folder DUALCORE. Zwykle konto Windows ma dostep do
Dokumentow czy Pulpitu, a pudelko nie, niezaleznie od tego, co zrobi Codex, Claude albo ich model.
"""
import ctypes
import os
import subprocess
import threading
import time
from ctypes import wintypes as w
from pathlib import Path

NAME = "SonicSystems.DualCore"
INTERNET = "S-1-15-3-1"


class ContainerError(Exception):
    pass


class _Attr(ctypes.Structure):
    _fields_ = [("Sid", ctypes.c_void_p), ("Attributes", w.DWORD)]


class _Caps(ctypes.Structure):
    _fields_ = [("Sid", ctypes.c_void_p), ("Caps", ctypes.POINTER(_Attr)), ("Count", w.DWORD), ("Reserved", w.DWORD)]


class _Startup(ctypes.Structure):
    _fields_ = [("cb", w.DWORD), ("r", w.LPWSTR), ("desktop", w.LPWSTR), ("title", w.LPWSTR)] + [(n, w.DWORD) for n in "x y xs ys xc yc fill flags".split()] + [
        ("show", w.WORD), ("cb2", w.WORD), ("r2", ctypes.c_void_p), ("stdin", w.HANDLE), ("stdout", w.HANDLE), ("stderr", w.HANDLE), ("attrs", ctypes.c_void_p)]


class _Info(ctypes.Structure):
    _fields_ = [("process", w.HANDLE), ("thread", w.HANDLE), ("pid", w.DWORD), ("tid", w.DWORD)]


def _api():
    k, a, u = (ctypes.WinDLL(n, use_last_error=True) for n in ("kernel32", "advapi32", "userenv"))
    P = ctypes.c_void_p
    u.CreateAppContainerProfile.argtypes = [w.LPCWSTR, w.LPCWSTR, w.LPCWSTR, P, w.DWORD, ctypes.POINTER(P)]
    u.DeriveAppContainerSidFromAppContainerName.argtypes = [w.LPCWSTR, ctypes.POINTER(P)]
    u.CreateAppContainerProfile.restype = u.DeriveAppContainerSidFromAppContainerName.restype = ctypes.c_long
    a.ConvertSidToStringSidW.argtypes = [P, ctypes.POINTER(w.LPWSTR)]
    a.ConvertStringSidToSidW.argtypes = [w.LPCWSTR, ctypes.POINTER(P)]
    k.InitializeProcThreadAttributeList.argtypes = [P, w.DWORD, w.DWORD, ctypes.POINTER(ctypes.c_size_t)]
    k.UpdateProcThreadAttribute.argtypes = [P, w.DWORD, ctypes.c_size_t, P, ctypes.c_size_t, P, P]
    k.DeleteProcThreadAttributeList.argtypes = [P]
    k.CreateProcessW.argtypes = [w.LPCWSTR, w.LPWSTR, P, P, w.BOOL, w.DWORD, P, w.LPCWSTR, P, ctypes.POINTER(_Info)]
    k.ResumeThread.argtypes = k.CloseHandle.argtypes = [w.HANDLE]
    k.TerminateProcess.argtypes = [w.HANDLE, w.UINT]
    k.WaitForSingleObject.argtypes = [w.HANDLE, w.DWORD]
    k.GetExitCodeProcess.argtypes = [w.HANDLE, ctypes.POINTER(w.DWORD)]
    return k, a, u


def sid():
    """(wskaznik, tekst) identyfikatora pudelka. Tworzy je przy pierwszym uzyciu."""
    k, a, u = _api()
    p = ctypes.c_void_p()
    hr = u.CreateAppContainerProfile(NAME, "DUALCORE", "Rozmowa bez dostepu do plikow", None, 0, ctypes.byref(p))
    if hr != 0 and u.DeriveAppContainerSidFromAppContainerName(NAME, ctypes.byref(p)) != 0:
        raise ContainerError("Windows nie pozwolił utworzyć pudełka (0x%08X)." % (hr & 0xFFFFFFFF))
    s = w.LPWSTR()
    if not a.ConvertSidToStringSidW(p, ctypes.byref(s)):
        raise ContainerError("Windows nie podał identyfikatora pudełka.")
    return p, s.value


def _icacls(path, kind, spec=None):
    icacls = os.path.join(os.environ.get("SystemRoot", r"C:\Windows"), "System32", "icacls.exe")
    r = subprocess.run([icacls, str(path), kind] + ([] if spec is None else ["*" + sid()[1] + spec]) + ["/Q"], capture_output=True, creationflags=subprocess.CREATE_NO_WINDOW)
    if r.returncode != 0:
        raise ContainerError("Windows nie pozwolił ustawić dostępu pudełka do: %s" % path)


class Box:
    """Folder pudelka i wyjatki dostepu. Wszystkie wpisy dotycza tylko tozsamosci pudelka, nie zmieniaja praw uzytkownika."""
    # stare rozmowy i ustawienia zwyklego Codexa: pudelko ich nie widzi
    CODEX_PRIVATE = ("sessions", "archived_sessions", "memories")
    CODEX_PRIVATE_FILES = ("history.jsonl", "config.toml")

    def __init__(self, root):
        self.root = Path(root) / "pudelko"
        self.home, self.claude, self.work = (self.root / n for n in ("dom", "claude", "praca"))
        self.codex = Path.home() / ".codex"

    def prepare(self, programs):
        for d in (self.home, self.claude, self.work, self.codex):
            d.mkdir(parents=True, exist_ok=True)
        _icacls(self.root, "/grant", ":(OI)(CI)(M)")
        # Codex na Windows zna tylko swoj zwykly folder ~/.codex. Dostaje go bez prywatnych czesci, a z folderu
        # uzytkownika samo prawo sprawdzenia, ze istnieje (bez listy plikow i bez ich tresci).
        _icacls(Path.home(), "/grant", ":(X,RA)")
        # Windows ignoruje zakazy (deny) dla pudelek, wiec prywatne czesci nie moga dostac pozwolenia w ogole:
        # najpierw odcinamy je od dziedziczenia (prawa uzytkownika zostaja te same), dopiero potem dopuszczamy .codex.
        for n in self.CODEX_PRIVATE:
            (self.codex / n).mkdir(exist_ok=True)
        for p in self.private():
            _icacls(p, "/inheritance:d")
            _icacls(p, "/remove:g", "")
        _icacls(self.codex, "/grant", ":(OI)(CI)(M)")
        for p in programs:
            _icacls(p, "/grant", ":(OI)(CI)(RX)" if Path(p).is_dir() else ":(RX)")

    def private(self):
        return [self.codex / n for n in self.CODEX_PRIVATE + self.CODEX_PRIVATE_FILES if (self.codex / n).exists()]

    def env(self, base):
        e = dict(base)
        e.pop("CODEX_HOME", None)
        for n in ("USERPROFILE", "HOME", "APPDATA", "LOCALAPPDATA", "TEMP", "TMP"):
            e[n] = str(self.home)
        e.update(HOMEDRIVE=self.home.drive, HOMEPATH=str(self.home)[len(self.home.drive):], CLAUDE_CONFIG_DIR=str(self.claude))
        return e


def run(cmd, text, cwd, timeout, stop, env, job):
    """(kod, stdout, stderr) albo ('stop'|'czas', '', ''). job: Job Object z proc.py, zamykany przez wolajacego."""
    import msvcrt
    k, a, u = _api()
    box, _ = sid()
    net = ctypes.c_void_p()
    a.ConvertStringSidToSidW(INTERNET, ctypes.byref(net))
    caps = (_Attr * 1)(_Attr(net, 4))
    sec = _Caps(box, caps, 1, 0)
    pipes = [os.pipe() for _ in range(3)]
    theirs = [pipes[0][0], pipes[1][1], pipes[2][1]]
    ours = [pipes[0][1], pipes[1][0], pipes[2][0]]
    handles = (w.HANDLE * 3)(*[msvcrt.get_osfhandle(f) for f in theirs])
    size = ctypes.c_size_t()
    k.InitializeProcThreadAttributeList(None, 2, 0, ctypes.byref(size))
    attrs = ctypes.create_string_buffer(size.value)
    info = _Info()
    try:
        for f in theirs:
            os.set_inheritable(f, True)
        ok = (k.InitializeProcThreadAttributeList(attrs, 2, 0, ctypes.byref(size))
              and k.UpdateProcThreadAttribute(attrs, 0, 0x00020009, ctypes.byref(sec), ctypes.sizeof(sec), None, None)
              and k.UpdateProcThreadAttribute(attrs, 0, 0x00020002, handles, ctypes.sizeof(handles), None, None))
        si = _Startup(cb=ctypes.sizeof(_Startup), flags=0x100, stdin=handles[0], stdout=handles[1], stderr=handles[2],
                      attrs=ctypes.cast(attrs, ctypes.c_void_p))
        block = ctypes.create_unicode_buffer("".join("%s=%s\0" % kv for kv in sorted(env.items(), key=lambda x: x[0].upper())) + "\0")
        line = ctypes.create_unicode_buffer(subprocess.list2cmdline(cmd))
        # EXTENDED_STARTUPINFO | UNICODE_ENV | NO_WINDOW | SUSPENDED
        if not ok or not k.CreateProcessW(cmd[0], line, None, None, True, 0x80000 | 0x400 | 0x8000000 | 0x4, block, str(cwd), ctypes.byref(si), ctypes.byref(info)):
            raise ContainerError("Windows nie uruchomił programu w pudełku (błąd %d)." % ctypes.get_last_error())
    except BaseException:
        for f in ours + theirs:
            os.close(f)
        raise
    finally:
        k.DeleteProcThreadAttributeList(attrs)
    for f in theirs:
        os.close(f)
    got = [b"", b""]

    def feed():
        try:
            with os.fdopen(ours[0], "wb") as f:
                f.write(text.encode("utf-8"))
        except OSError:
            pass

    def read(i):
        with os.fdopen(ours[i + 1], "rb") as f:
            got[i] = f.read()
    ts = [threading.Thread(target=feed, daemon=True)] + [threading.Thread(target=read, args=(i,), daemon=True) for i in (0, 1)]
    try:
        if not job.k.AssignProcessToJobObject(job.h, info.process) or k.ResumeThread(info.thread) == 0xFFFFFFFF:
            k.TerminateProcess(info.process, 1)
            raise ContainerError("Windows nie pozwolił objąć programu kontrolą STOP.")
        [t.start() for t in ts]
        end = time.monotonic() + timeout
        while any(t.is_alive() for t in ts[1:]):
            ts[1].join(0.05)
            ts[2].join(0.05)
            if stop.is_set():
                return "stop", "", ""
            if time.monotonic() >= end:
                return "czas", "", ""
        k.WaitForSingleObject(info.process, 5000)
        code = w.DWORD()
        k.GetExitCodeProcess(info.process, ctypes.byref(code))
        return code.value, got[0].decode("utf-8", "replace"), got[1].decode("utf-8", "replace")
    finally:
        job.close()                                     # zabija wszystko, co zostalo w grupie
        k.CloseHandle(info.thread)
        k.CloseHandle(info.process)
