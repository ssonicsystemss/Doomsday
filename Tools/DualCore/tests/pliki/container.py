"""Pudelko Windows (AppContainer): system sam odmawia programowi dostepu do plikow uzytkownika. Bez administratora.

Program w srodku widzi tylko Windows, wlasny plik .exe i jeden folder DUALCORE. Zwykle konto Windows ma dostep do
Dokumentow czy Pulpitu, a pudelko nie, niezaleznie od tego, co zrobi Codex, Claude albo ich model.
"""
import ctypes
import json
import os
import re
import subprocess
import threading
import time
import uuid
from ctypes import wintypes as w
from pathlib import Path

NAME = "SonicSystems.DualCore."          # + codex albo claude: kazdy program ma wlasna tozsamosc i wlasne pudelko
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


def sid(program):
    """(wskaznik, tekst) identyfikatora pudelka. Tworzy je przy pierwszym uzyciu."""
    k, a, u = _api()
    p = ctypes.c_void_p()
    hr = u.CreateAppContainerProfile(NAME + program, "DUALCORE", "Rozmowa bez dostepu do plikow", None, 0, ctypes.byref(p))
    if hr != 0 and u.DeriveAppContainerSidFromAppContainerName(NAME + program, ctypes.byref(p)) != 0:
        raise ContainerError("Windows nie pozwolił utworzyć pudełka (0x%08X)." % (hr & 0xFFFFFFFF))
    s = w.LPWSTR()
    if not a.ConvertSidToStringSidW(p, ctypes.byref(s)):
        raise ContainerError("Windows nie podał identyfikatora pudełka.")
    return p, s.value


def _icacls(program, path, kind, spec=None):
    icacls = os.path.join(os.environ.get("SystemRoot", r"C:\Windows"), "System32", "icacls.exe")
    r = subprocess.run([icacls, str(path), kind] + ([] if spec is None else ["*" + sid(program)[1] + spec]) + ["/Q"], capture_output=True, creationflags=subprocess.CREATE_NO_WINDOW)
    if r.returncode != 0:
        raise ContainerError("Windows nie pozwolił ustawić dostępu pudełka do: %s" % path)


def _sddl(path):
    a = ctypes.WinDLL("advapi32", use_last_error=True)
    P = ctypes.c_void_p
    a.GetFileSecurityW.argtypes = [w.LPCWSTR, w.DWORD, P, w.DWORD, ctypes.POINTER(w.DWORD)]
    a.ConvertSecurityDescriptorToStringSecurityDescriptorW.argtypes = [P, w.DWORD, w.DWORD, ctypes.POINTER(w.LPWSTR), P]
    n = w.DWORD()
    a.GetFileSecurityW(str(path), 4, None, 0, ctypes.byref(n))
    b, s = ctypes.create_string_buffer(max(n.value, 1)), w.LPWSTR()
    if not a.GetFileSecurityW(str(path), 4, b, n.value, ctypes.byref(n)) or not a.ConvertSecurityDescriptorToStringSecurityDescriptorW(b, 1, 4, ctypes.byref(s), None):
        raise ContainerError("Nie można odczytać praw: %s" % path)
    return s.value


def with_ace(sddl, ace):
    """Dopisuje jeden wpis zgody we wlasciwym miejscu: po zakazach, przed wpisami odziedziczonymi. None = nietypowe prawa."""
    m = re.match(r"^D:([A-Z]*)((?:\([^()]*\))*)$", sddl)
    if not m or "NO_ACCESS_CONTROL" in sddl:
        return None
    aces = re.findall(r"\([^()]*\)", m[2])
    at = next((i for i, x in enumerate(aces) if "ID" in x.split(";")[1]), len(aces))
    flags = m[1].replace("AR", "")
    return "D:" + ("AR" if "AI" in flags else "") + flags + "".join(aces[:at] + [ace] + aces[at:])


def grant_here(program, path, mask):
    """Zgoda na sam folder. icacls przeliczylby przy tym prawa wszystkich plikow w srodku, co na folderze uzytkownika trwa minutami."""
    text = _sddl(path)
    who = sid(program)[1]
    if "(A;;0x%x;;;%s)" % (mask, who) in text:
        return
    new = with_ace(text, "(A;;0x%x;;;%s)" % (mask, who))
    a, sd = ctypes.WinDLL("advapi32", use_last_error=True), ctypes.c_void_p()
    a.ConvertStringSecurityDescriptorToSecurityDescriptorW.argtypes = [w.LPCWSTR, w.DWORD, ctypes.POINTER(ctypes.c_void_p), ctypes.c_void_p]
    a.SetFileSecurityW.argtypes = [w.LPCWSTR, w.DWORD, ctypes.c_void_p]
    if not new or not a.ConvertStringSecurityDescriptorToSecurityDescriptorW(new, 1, ctypes.byref(sd), None) or not a.SetFileSecurityW(str(path), 4, sd):
        raise ContainerError("Windows nie pozwolił ustawić dostępu pudełka do: %s" % path)


class Box:
    """Osobny folder i osobna tozsamosc dla jednego programu. Wpisy dostepu dotycza tylko tej tozsamosci."""
    # Jedyne rzeczy ze zwyklego ~/.codex, ktore widzi Codex w pudelku. Rozmowy, bazy, logi i ustawienia nie.
    CODEX_FILES = ("auth.json", "installation_id")

    def __init__(self, root, program):
        self.program = program
        self.root = Path(root) / "pudelka" / program
        self.home, self.config, self.work = (self.root / n for n in ("dom", "ustawienia", "praca"))
        self.codex = Path.home() / ".codex"
        self.consent = program != "codex"     # Codex rusza dopiero po zgodzie wlasciciela na uzycie jego logowania

    def prepare(self, package):
        for d in (self.home, self.config, self.work):
            d.mkdir(parents=True, exist_ok=True)
        who = sid(self.program)[1]
        if who not in _sddl(self.root):
            _icacls(self.program, self.root, "/grant", ":(OI)(CI)(M)")
        if who not in _sddl(package):
            _icacls(self.program, package, "/grant", ":(OI)(CI)(RX)" if Path(package).is_dir() else ":(RX)")
        if self.program == "codex":
            if not self.consent:
                raise ContainerError("Codex czeka na Twoją zgodę.")
            # Codex na Windows nie rusza w pudelku z wlasnym CODEX_HOME (GetFinalPathNameByHandle pyta MountPointManager,
            # ktory nie wpuszcza AppContainer). Musi wiec zobaczyc ~/.codex. Bez dziedziczenia: nic innego, takze
            # przyszlego, nie staje sie dostepne. Na folderze uzytkownika samo prawo sprawdzenia, ze istnieje.
            self.codex.mkdir(exist_ok=True)
            ident = self.codex / "installation_id"
            if not ident.exists():
                ident.write_text(str(uuid.uuid4()), encoding="ascii")
            grant_here(self.program, Path.home(), 0x1000A0)         # X, RA
            grant_here(self.program, self.codex, 0x1200AF)          # RX, WD, AD
            self.refresh()

    def refresh(self):
        """Przed kazdym uruchomieniem: Codex po odswiezeniu logowania moze podmienic plik na nowy, bez wpisu dla pudelka."""
        if self.program == "codex" and self.consent:
            for n in self.CODEX_FILES:
                if (self.codex / n).exists():
                    _icacls(self.program, self.codex / n, "/grant", ":(R,W,D)")

    def codex_signed_in(self):
        """Logowanie kontem ChatGPT (nie platnym kluczem API). Sprawdzamy sama obecnosc, tresci nigdzie nie przekazujemy."""
        try:
            return bool(json.loads((self.codex / "auth.json").read_text(encoding="utf-8"))["tokens"]["access_token"])
        except (OSError, ValueError, KeyError, TypeError):
            return False

    def private(self):
        """Wszystko w ~/.codex, czego pudelko nie moze przeczytac."""
        if not self.codex.is_dir():
            return []
        allowed = self.CODEX_FILES if self.program == "codex" else ()
        return [p for p in self.codex.iterdir() if p.name not in allowed]

    def env(self, base):
        e = dict(base)
        e.pop("CODEX_HOME", None)
        for n in ("USERPROFILE", "HOME", "APPDATA", "LOCALAPPDATA", "TEMP", "TMP"):
            e[n] = str(self.home)
        e.update(HOMEDRIVE=self.home.drive, HOMEPATH=str(self.home)[len(self.home.drive):],
                 CLAUDE_CONFIG_DIR=str(self.config), CODEX_SQLITE_HOME=str(self.config))
        return e


def run(program, cmd, text, cwd, timeout, stop, env, job):
    """(kod, stdout, stderr) albo ('stop'|'czas', '', ''). job: Job Object z proc.py, zamykany przez wolajacego."""
    import msvcrt
    k, a, u = _api()
    box, _ = sid(program)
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
