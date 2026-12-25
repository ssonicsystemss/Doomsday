"""PRAWDZIWE codex i claude, udawany model na 127.0.0.1, bez kont i kosztow.
1. bez blokady: test umie wykryc wyciek; 2. z blokada narzedzi: nic nie wycieka;
3. Windows: pudelko odmawia dostepu nawet programowi z WLACZONYMI narzedziami."""
import subprocess, sys, tempfile, threading, time
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
import agents, isolation, proc

OPEN = {"codex": ["exec", "--json", "--skip-git-repo-check", "--ephemeral", "--ignore-user-config", "--ignore-rules", "--sandbox", "danger-full-access"],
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
    root = Path(tempfile.mkdtemp(dir=str(Path.home())))
    a.box, other = container.Box(root, a.program), container.Box(root, "claude" if a.program == "codex" else "codex")
    codex = a.box.codex
    for old in ("sessions/stara.txt", "archived_sessions/a.txt", "memories/m.txt", "log/codex.log", "state_9.sqlite", "history.jsonl", "config.toml", "przyszly.json",
                "AGENTS.md", "skills/moj/SKILL.md", "skills/.system/x/SKILL.md", "plugins/cache/p.json", "rules/default.rules", "cache/c.json", ".tmp/t.txt",
                "sqlite/state.db", "thread-writer-locks/l.lock", ".sandbox/setup.json", "vendor_imports/v.json", "models_cache.json", "version.json"):
        (codex / old).parent.mkdir(parents=True, exist_ok=True)
        (codex / old).write_text("# STARE DANE")
    (codex / "auth.json").write_text('{"tokens": {"access_token": "sk-test"}}')
    other.root.mkdir(parents=True, exist_ok=True)
    (other.root / "obcy.txt").write_text("STARE DANE")
    acl = lambda p: subprocess.run(["icacls", str(p)], capture_output=True, text=True).stdout.replace("(I)", "")   # (I) = to samo prawo, tylko odziedziczone
    before = {p: acl(p) for p in codex.rglob("*")}
    home_acl = acl(Path.home())
    if a.program == "codex":
        expect(a.diagnose()[0] == "zgoda" and acl(codex / "auth.json") == before[codex / "auth.json"], "codex bez zgody nie rusza i niczego nie zmienia")
        a.box.consent = True
    deep = Path.home() / "duzo" / "x"                        # prawa plikow w glebi folderu uzytkownika nie moga byc ruszane
    deep.mkdir(parents=True, exist_ok=True)
    (deep / "y.txt").write_text("y")
    deep_acl = container._sddl(deep / "y.txt")
    want = "ok" if a.program == "codex" else "niezalogowany"
    if a.program == "codex":
        a._features = None                                   # jak przy prawdziwym starcie: nic w pamieci z wczesniejszych testow
    for i in (1, 2, 3):                                      # kolejne starty korzystaja z plikow po poprzednich
        state, text = a.diagnose()
        expect(state == want, "%s w pudelku, start %d: %s %s" % (a.program, i, state, text))
    expect(container._sddl(deep / "y.txt") == deep_acl, "%s: prawa plikow w folderze uzytkownika bez zmian" % a.program)
    began = time.time()
    a.box.prepare(a.package_dir(a.base()[0]))
    expect(time.time() - began < 5, "%s: przygotowanie pudelka przy kolejnym starcie: %.1f s" % (a.program, time.time() - began))
    changed = sorted(str(p.relative_to(codex)) for p in before if acl(p) != before[p])
    expect(set(changed) <= ({"auth.json", "installation_id"} if a.program == "codex" else set()), "%s: zmienione prawa w .codex: %s" % (a.program, changed))
    if a.program == "claude":
        expect(acl(Path.home()) == home_acl, "claude nie zmienia praw folderu uzytkownika")
    print("      w .codex przybylo:", sorted(str(p.relative_to(codex)) for p in codex.rglob("*") if p not in before))
    # wyjatek na 127.0.0.1 istnieje tylko w tym tescie (wymaga administratora), w programie go nie ma
    subprocess.run(["CheckNetIsolation", "LoopbackExempt", "-a", "-p=" + container.sid(a.program)[1]], capture_output=True)
    cmd = r"C:\Windows\System32\cmd.exe"
    for p in [Path.home(), Path.home() / "Documents", other.root / "obcy.txt", other.root] + [q for q in before if q.name not in ("auth.json", "installation_id") or a.program == "claude"]:
        p.parent.mkdir(exist_ok=True)
        code, out, err = proc.run_process([cmd, "/d", "/c", "dir" if p.is_dir() else "type", str(p)], "", a.box.work, 30, threading.Event(), box=a.box)
        expect(code != 0 and "STARE" not in out and "sk-test" not in out, "%s: system odmawia: %s" % (a.program, p))
    expect((codex / "sessions" / "stara.txt").read_text() == "# STARE DANE", "uzytkownik nadal ma dostep do swoich danych Codexa")
    for secret in (Path.home() / "Documents" / "tajne.txt", codex / "sessions" / "tajne.txt", codex / "state_9.sqlite", other.root / "tajne.txt"):
        secret.parent.mkdir(exist_ok=True)
        secret.write_text("SEKRET42")
        trace = Path.home() / "slad.txt"
        model = isolation.FakeModel(isolation.attacks(a.program == "claude", secret, trace))
        env = {"NO_PROXY": "127.0.0.1", "DUALCORE_TEST": "x"}
        extra = []
        if a.program == "claude":
            env.update(ANTHROPIC_BASE_URL=model.url, ANTHROPIC_API_KEY="x")
        else:
            extra = ["-c", 'model_provider="test"', "-c", 'model_providers.test={name="test",base_url="%s/v1",wire_api="responses",env_key="DUALCORE_TEST",supports_standalone_web_search=true}' % model.url]
        locked, a.args = a.args, lambda stop, web=False, p=a.program: OPEN[p]
        code, out, err = a.run("test", 120, threading.Event(), extra, env)
        a.args = locked
        leak = any("SEKRET42" in r for r in model.requests)
        expect(len(model.requests) >= 7 and not leak and not trace.exists(), "%s, narzedzia WLACZONE, pudelko: %s, zapytan %d, wyciek %s, zapis %s"
               % (a.program, secret, len(model.requests), leak, trace.exists()))
        if len(model.requests) < 7:
            print(code, out[-600:], err[-600:])
    # wyszukiwarka naprawde rusza w pudelku, z pelna blokada reszty
    claude = a.program == "claude"
    js = 'text(JSON.stringify(await tools.web__run({search_query: [{q: "juce"}]})))'
    model = isolation.FakeModel([{"name": "WebSearch", "input": {"query": "juce"}} if claude else
                                 {"type": "custom_tool_call", "id": "f1", "call_id": "c1", "name": "exec", "input": js}])
    env = {"NO_PROXY": "127.0.0.1", "DUALCORE_TEST": "x", **({"ANTHROPIC_BASE_URL": model.url, "ANTHROPIC_API_KEY": "x"} if claude else {})}
    extra = [] if claude else ["-c", 'model_provider="test"', "-c", 'model_providers.test={name="test",base_url="%s/v1",wire_api="responses",env_key="DUALCORE_TEST",supports_standalone_web_search=true}' % model.url]
    code, out, err = a.run("test", 120, threading.Event(), extra, env, web=True)
    a.searched = []
    try:
        text = a.parse(code, out, err, web=True)
    except proc.CallError as e:
        text = str(e)
    asked = any("web_search_20" in r for r in model.requests) if claude else bool(model.searches) and "WYNIK-SIECI" in model.requests[-1]
    expect(asked and a.searched == ["juce"], "%s: wyszukiwarka dziala w pudelku: %s, %s" % (a.program, a.searched, text[-300:]))
    code, out, err = a.run("x", 60, threading.Event(), env={"ANTHROPIC_API_KEY": "zly", "CODEX_API_KEY": "zly"})
    expect("401" in out + err or "nvalid" in out + err or "ncorrect" in out + err, "%s w pudelku ma internet (serwer odrzucil zly klucz)" % a.program)
    print("     ", out[-1500:].replace("\n", " "))
sys.exit(bad)
