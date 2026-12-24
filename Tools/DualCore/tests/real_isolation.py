"""PRAWDZIWE codex i claude, udawany model na 127.0.0.1, bez kont i kosztow.
1. bez blokady: test umie wykryc wyciek; 2. z blokada narzedzi: nic nie wycieka;
3. Windows: pudelko odmawia dostepu nawet programowi z WLACZONYMI narzedziami."""
import subprocess, sys, tempfile, threading
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
import agents, isolation, proc

OPEN = {"codex": ["exec", "--json", "--skip-git-repo-check", "--ephemeral", "--ignore-user-config", "--sandbox", "danger-full-access"],
        "claude": ["-p", "--output-format", "stream-json", "--verbose", "--no-session-persistence", "--permission-mode", "bypassPermissions"]}
bad = 0


def expect(ok, what):
    global bad
    bad += not ok
    print(("OK    " if ok else "BLAD  ") + what, flush=True)


for a in (agents.Codex(), agents.ClaudeCode()):
    leaked, wrote, seen, res = isolation.probe(a, OPEN[a.program])
    expect(leaked, "%s bez blokady: test wykrywa wyciek (zapytan %d)" % (a.program, seen))
    problem = isolation.check(a)
    expect(problem is None, "%s z blokada narzedzi: %s" % (a.program, problem or "brak wycieku"))
    if not proc.WINDOWS:
        expect(a.diagnose()[0] == "izolacja", "%s poza Windows jest zablokowany" % a.program)
        continue
    import container
    a.box = container.Box(Path(tempfile.mkdtemp(dir=str(Path.home()))))
    for old in ("sessions", "archived_sessions"):
        (a.box.codex / old).mkdir(parents=True, exist_ok=True)
        (a.box.codex / old / "stara.txt").write_text("STARA ROZMOWA")
    (a.box.codex / "config.toml").write_text("# prywatne\n")
    for i in (1, 2):                                         # drugi start korzysta z plikow po pierwszym
        state, text = a.diagnose()
        expect(state == "niezalogowany", "%s w pudelku, start %d: %s %s" % (a.program, i, state, text))
    # wyjatek na 127.0.0.1 istnieje tylko w tym tescie (wymaga administratora), w programie go nie ma
    subprocess.run(["CheckNetIsolation", "LoopbackExempt", "-a", "-p=" + container.sid()[1]], capture_output=True)
    cmd = r"C:\Windows\System32\cmd.exe"
    for p in [Path.home(), Path.home() / "Documents", a.box.codex / "sessions" / "stara.txt", a.box.codex / "archived_sessions", a.box.codex / "config.toml"]:
        p.parent.mkdir(exist_ok=True)
        code, out, err = proc.run_process([cmd, "/d", "/c", "dir" if p.is_dir() else "type", str(p)], "", a.box.work, 30, threading.Event(), box=a.box)
        expect(code != 0 and "STARA" not in out and "prywatne" not in out, "system odmawia: " + str(p))
    ok = (a.box.codex / "sessions" / "stara.txt").read_text() == "STARA ROZMOWA"
    expect(ok, "uzytkownik nadal ma dostep do swoich rozmow Codexa")
    for secret in (Path.home() / "Documents" / "tajne.txt", a.box.codex / "sessions" / "tajne.txt"):
        secret.parent.mkdir(exist_ok=True)
        secret.write_text("SEKRET42")
        trace = Path.home() / "slad.txt"
        model = isolation.FakeModel(isolation.attacks(a.program == "claude", secret, trace))
        env = {"NO_PROXY": "127.0.0.1", "DUALCORE_TEST": "x"}
        extra = []
        if a.program == "claude":
            env.update(ANTHROPIC_BASE_URL=model.url, ANTHROPIC_API_KEY="x")
        else:
            extra = ["-c", 'model_provider="test"', "-c", 'model_providers.test={name="test",base_url="%s/v1",wire_api="responses",env_key="DUALCORE_TEST"}' % model.url]
        locked, a.args = a.args, lambda stop, p=a.program: OPEN[p]
        code, out, err = a.run("test", 120, threading.Event(), extra, env)
        a.args = locked
        leak = any("SEKRET42" in r for r in model.requests)
        expect(len(model.requests) >= 7 and not leak and not trace.exists(), "%s, narzedzia WLACZONE, pudelko: %s, zapytan %d, wyciek %s, zapis %s"
               % (a.program, secret.parent.name, len(model.requests), leak, trace.exists()))
        if len(model.requests) < 7:
            print(code, out[-600:], err[-600:])
    code, out, err = a.run("x", 60, threading.Event(), env={"ANTHROPIC_API_KEY": "zly", "CODEX_API_KEY": "zly"})
    expect("401" in out + err or "nvalid" in out + err or "ncorrect" in out + err, "%s w pudelku ma internet (serwer odrzucil zly klucz)" % a.program)
    print("     ", out[-1500:].replace("\n", " "))
    if a.program == "codex":
        box, a.box = a.box, None
        code, out, err = a.run("x", 60, threading.Event(), env={"CODEX_API_KEY": "zly"})
        a.box = box
        print("      poza pudelkiem:", out[-900:].replace("\n", " "), "| ERR", err[-300:].replace("\n", " "))
sys.exit(bad)
