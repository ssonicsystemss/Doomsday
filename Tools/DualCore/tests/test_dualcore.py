"""python -m unittest discover -s tests   (atrapy, zero prawdziwych wywolan)"""
import hashlib, json, os, sys, tempfile, threading, time, unittest
from pathlib import Path
HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
import agents, core, github, proc, release, start, updater
from agents import CHATGPT, CLAUDE, SYSTEM, USER

FILES = {"src/a.txt": "raz\ndwa\ntrzy\n", "src/b.txt": "raz\r\ndwa\r\n", "README.md": "x"}


class FakeRepo:
    def snapshot(self, name, ref):
        return {"repo": "a/b", "ref": ref, "sha": "c0", "tree": "t0", "paths": {p: len(t) for p, t in FILES.items()},
                "all": {"src": "040000", "src/a.txt": "100755", "src/b.txt": "100644", "README.md": "100644", "src/x.png": "100644", "src/link": "120000"}}

    def file(self, snap, path):
        return FILES[path]


class Base(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory(ignore_cleanup_errors=True)
        self.addCleanup(self.tmp.cleanup)
        self.root = Path(self.tmp.name)
        self.log, self.gh = str(self.root / "log.txt"), str(self.root / "gh.txt")
        self.store = core.Store(self.root / "data")
        self.store.settings["timeout"] = 30

    def fake(self, mode, log=None):
        return [sys.executable, str(HERE / "fake_cli.py"), mode, log or self.log]

    def session(self, gpt="codex", claude="claude"):
        a = {CHATGPT: agents.Codex(self.fake(gpt)), CLAUDE: agents.ClaudeCode(self.fake(claude))}
        for x in a.values():
            x.fingerprint = lambda: ["atrapa"]      # plik logu atrapy rosnie, wiec prawdziwy odcisk by sie zmienial
            x.verified = x.fingerprint()
        s = core.Session(self.store, a, FakeRepo(), github.Writer(self.fake("gh", self.gh)))
        s.CI_START, s.CI_STEP = 0, 0.01
        s.writer.unsafe_builds = lambda *a: None
        return s

    def calls(self, log=None):
        p = Path(log or self.log)
        return [json.loads(l) for l in p.read_text(encoding="utf-8").splitlines()] if p.exists() else []

    def chat(self, repo=False):
        c = self.store.new_chat()
        if repo:
            c["context"]["snap"] = FakeRepo().snapshot("a/b", "main")
        return c

    def run_mode(self, mode, s=None, text="temat główny", chat=None, **kw):
        chat = chat or self.chat()
        (s or self.session()).send(chat, text, mode, **kw)
        return chat

    def who(self, chat):
        return [m["who"] for m in chat["messages"]]


class Group(Base):
    def test_single(self):
        self.assertEqual(self.who(self.run_mode("ChatGPT")), [USER, CHATGPT])
        self.assertEqual(self.who(self.run_mode("Claude")), [USER, CLAUDE])

    def test_both_get_identical_snapshot(self):
        chat = self.chat(repo=True)
        chat["context"]["files"]["src/a.txt"] = FILES["src/a.txt"]
        self.assertEqual(self.who(self.run_mode("Obaj", chat=chat)), [USER, CHATGPT, CLAUDE])
        a, b = (c["prompt"] for c in self.calls())
        self.assertEqual(a.replace("Jesteś ChatGPT", "Jesteś X"), b.replace("Jesteś Claude", "Jesteś X"))
        self.assertIn("raz\ndwa\ntrzy", a)

    def test_both_survives_one_failure(self):
        self.assertEqual(self.who(self.run_mode("Obaj", self.session(gpt="limit"))), [USER, SYSTEM, CLAUDE])

    def test_discussion_sees_other(self):
        self.assertEqual(self.who(self.run_mode("Dyskusja", rounds=2, first=CLAUDE)), [USER, CLAUDE, CHATGPT, CLAUDE, CHATGPT])
        self.assertIn("zażółć odpowiedź 1", self.calls()[1]["prompt"])

    def test_round_limit_is_hard(self):
        for auto in (False, True):
            for who in (CHATGPT, CLAUDE):
                self.assertLessEqual([w for w, _ in core.Session.plan("Dyskusja", 99, CHATGPT, auto)].count(who), 3)

    def test_owner_can_interject(self):
        s, chat = self.session(), self.chat()

        def on_event(kind, data):
            if kind == "message" and data["who"] == CHATGPT and len(self.calls()) == 1:
                s.interject(chat, "WTRĄCENIE", lambda *a: None)
        s.send(chat, "x", "Dyskusja", 1, on_event=on_event)
        self.assertEqual(self.who(chat), [USER, CHATGPT, USER, CLAUDE])
        self.assertIn("WTRĄCENIE", self.calls()[1]["prompt"])


class Plan(Base):
    def test_agreement_waits_for_owner_by_default(self):
        chat = self.run_mode("Plan i praca", chat=self.chat(repo=True))
        self.assertEqual(self.who(chat), [USER, CHATGPT, CLAUDE, CHATGPT, CLAUDE, SYSTEM])
        self.assertEqual(len(chat["tasks"]), 2)
        self.assertEqual(self.calls(self.gh), [])

    def test_auto_starts_after_agreement(self):
        self.store.settings["auto"] = True
        chat = self.run_mode("Plan i praca", chat=self.chat(repo=True))
        self.assertEqual([t["state"] for t in chat["tasks"]], ["gotowe", "gotowe"])
        gh = self.calls(self.gh)
        refs = [c["body"]["ref"] for c in gh if c["path"].endswith("/git/refs")]
        self.assertEqual([r.split("/")[2:4] for r in refs], [["dualcore", "chatgpt"], ["dualcore", "claude"]])
        self.assertTrue(all(c["body"]["draft"] for c in gh if c["path"].endswith("/pulls")))
        self.assertFalse([c for c in gh if "merge" in c["path"] or c["method"] == "DELETE"])
        trees = [[f["path"] for f in c["body"]["tree"]] for c in gh if c["path"].endswith("/git/trees")]
        self.assertEqual(trees, [["src/a.txt"], ["src/b.txt"]])
        self.assertEqual([c["body"]["tree"][0]["mode"] for c in gh if c["path"].endswith("/git/trees")], ["100755", "100644"])

    def test_nothing_private_is_published(self):
        self.store.settings["auto"] = True
        chat = self.chat(repo=True)
        self.run_mode("Plan i praca", chat=chat, text="PRYWATNE SŁOWA")
        gh = json.dumps(self.calls(self.gh), ensure_ascii=False)
        self.assertNotIn("PRYWATNE", gh)
        self.assertNotIn("odpowiedź", gh)                       # opis i ocena agentow zostaja w czacie

    def test_attachments_need_a_click_and_never_reach_the_author(self):
        self.store.settings["auto"] = True
        s, chat = self.session(), self.chat(repo=True)
        chat["context"]["attachments"]["n.txt"] = "TAJNY ZAŁĄCZNIK"
        s.send(chat, "x", "Plan i praca")
        self.assertEqual(self.calls(self.gh), [])
        n = len(self.calls())
        s.work(chat)
        later = self.calls()[n:]
        self.assertTrue(later and not any("TAJNY" in c["prompt"] for c in later))

    def test_changed_branch_needs_new_approval(self):
        self.store.settings["auto"] = True
        chat = self.chat(repo=True)
        chat["context"]["snap"]["sha"] = "stary"
        self.run_mode("Plan i praca", chat=chat)
        self.assertIn("zmieniła się", chat["messages"][-1]["text"])
        self.assertEqual(len(self.calls(self.gh)), 1)

    def test_owner_message_pauses_before_push(self):
        self.store.settings["auto"] = True
        s, chat = self.session(), self.chat(repo=True)

        def on_event(kind, data):
            if kind == "status" and "pracuje" in data:
                s.interject(chat, "czekajcie", lambda *a: None)
        s.send(chat, "x", "Plan i praca", on_event=on_event)
        self.assertFalse([c for c in self.calls(self.gh) if c["method"] != "GET"])

    def test_only_reviewed_workflows(self):
        w, files = github.Writer(), {".github/workflows/a.yml": b"on: push"}
        trusted = {"repo": "a/b", "files": {p: hashlib.sha256(d).hexdigest() for p, d in files.items()}}
        snap = lambda **more: {"repo": "a/b", "sha": "c", "all": {".github": "040000", ".github/workflows/a.yml": "100644", "x": "100644", **more}}
        old, github.download = github.download, lambda url: files[url.split("/c/")[1]]
        try:
            check = lambda s: w.unsafe_builds(s, threading.Event(), trusted)
            self.assertIsNone(check(snap()))
            self.assertIn("nieznany", check(snap(**{".github/actions/z/action.yml": "100644"})))
            self.assertIn("nie była", check({**snap(), "repo": "c/d"}))
            self.assertIn("brakuje", check({**snap(), "all": {}}))
            files[".github/workflows/a.yml"] = b"on: push\npermissions: {contents: write}"
            self.assertIn("niesprawdzona", check(snap()))
        finally:
            github.download = old

    def test_skipped_checks_are_not_a_pass(self):
        w = github.Writer()
        for runs, want in (([], "brak"), (["skipped", "neutral"], "brak"), (["success", "skipped"], "ok"), (["success", "cancelled"], "blad")):
            w.api = lambda *a, **k: {"check_runs": [{"name": c, "status": "completed", "conclusion": c, "id": 1} for c in runs]}
            self.assertEqual(w.checks("a/b", "c", None)[0], want)

    def test_worker_and_reviewer_never_see_the_chat(self):
        self.store.settings["auto"] = True
        self.run_mode("Plan i praca", self.session(gpt="codex_bad"), text="PRYWATNE SŁOWA", chat=self.chat(repo=True))
        work = [c["prompt"] for c in self.calls() if "Uzgodniony plan" in c["prompt"]]
        self.assertGreaterEqual(len(work), 6)
        self.assertFalse(any("PRYWATNE" in p for p in work))

    def test_new_file_cannot_hit_hidden_paths(self):
        all_paths = FakeRepo().snapshot("a/b", "main")["all"]
        for p in ("src/x.png", "src/X.PNG", "src/link", "src/link/n.txt", "src", "src/a.txt/n.txt"):
            with self.assertRaises(core.CallError, msg=p):
                core.apply_edits("NOWY PLIK: %s\n<<<<<<< TREŚĆ\na\n>>>>>>> KONIEC" % p, FILES, ["src"], all_paths)
        self.assertEqual(core.apply_edits("NOWY PLIK: src/n.txt\n<<<<<<< TREŚĆ\na\n>>>>>>> KONIEC", FILES, ["src"], all_paths), {"src/n.txt": "a\n"})

    def test_interjection_while_final_plan_is_written(self):
        self.store.settings["auto"] = True
        s, chat = self.session(), self.chat(repo=True)
        ask = s._ask

        def slow(who, prompt, stop):
            if len(self.calls()) == 2:                          # agent dostal prompt, wlasciciel pisze w tym czasie
                s.interject(chat, "zmieniłem zdanie", lambda *a: None)
            return ask(who, prompt, stop)
        s._ask = slow
        s.send(chat, "x", "Plan i praca")
        self.assertEqual(self.calls(self.gh), [])

    def test_auto_discussion_starts_work_too(self):
        self.store.settings["auto"] = True
        chat = self.run_mode("Dyskusja", rounds=3, chat=self.chat(repo=True))
        self.assertEqual([t["state"] for t in chat["tasks"]], ["gotowe", "gotowe"])

    def test_no_agreement_no_work(self):
        self.store.settings["auto"] = True
        self.run_mode("Plan i praca", self.session(claude="claude_no"), chat=self.chat(repo=True))
        self.assertEqual(self.calls(self.gh), [])

    def test_late_interjection_blocks_auto(self):
        self.store.settings["auto"] = True
        s, chat = self.session(), self.chat(repo=True)

        def on_event(kind, data):
            if kind == "status" and data.startswith("Claude") and len(self.calls()) == 3:
                s.interject(chat, "stójcie", lambda *a: None)
        s.send(chat, "x", "Plan i praca", on_event=on_event)
        self.assertEqual(self.calls(self.gh), [])

    def test_bad_review_gives_one_fix(self):
        self.store.settings["auto"] = True
        chat = self.run_mode("Plan i praca", self.session(gpt="codex_bad"), chat=self.chat(repo=True))
        self.assertEqual(chat["tasks"][0]["state"], "gotowe")
        self.assertEqual(len([c for c in self.calls(self.gh) if c["method"] == "PATCH"]), 1)

    def test_red_tests_reach_the_author(self):
        self.store.settings["auto"] = True
        Path(self.gh + ".red").write_text("")
        self.run_mode("Plan i praca", chat=self.chat(repo=True))
        self.assertTrue(any("LOG: assertion failed" in c["prompt"] for c in self.calls()))

    def test_out_of_scope_change_is_refused(self):
        self.store.settings["auto"] = True
        chat = self.run_mode("Plan i praca", self.session(gpt="codex_escape"), chat=self.chat(repo=True))
        self.assertEqual([t["state"] for t in chat["tasks"]], ["nie wyszło", "gotowe"])
        self.assertFalse(any(".github" in json.dumps(c) for c in self.calls(self.gh)))

    def test_no_write_access(self):
        self.store.settings["auto"] = True
        Path(self.gh + ".ro").write_text("")
        chat = self.run_mode("Plan i praca", chat=self.chat(repo=True))
        self.assertIn("prawa zapisu", chat["messages"][-1]["text"])
        self.assertEqual(len(self.calls(self.gh)), 1)

    def test_paths(self):
        t = lambda a, b: core.parse_tasks("ZADANIE | CHATGPT | a | %s\nZADANIE | CLAUDE | b | %s" % (a, b))
        self.assertEqual(core.conflicts(t("./FourGE1/Source/Engine.h", "FourGE1/Source/Engine.h")), ["FourGE1/Source/Engine.h"])
        self.assertEqual(core.conflicts(t("Source/../Tests/test.cpp", "Tests\\test.cpp")), ["Tests/test.cpp"])
        self.assertEqual(core.conflicts(t("FourGE1/**", "fourge1/Source/a.h")), ["fourge1/Source/a.h"])
        self.assertEqual(core.conflicts(t("FourGE1", "FourGE")), [])
        for bad in ("../x", "/etc/passwd", "C:\\x", "src/*.h", "~/x"):
            self.assertTrue(core.plan_problems(t(bad, "a")), bad)
        for locked in (".github/workflows/x.yml", "CLAUDE.md", "Tools", "Tools/DualCore/core.py", "."):
            self.assertIn("zastrzeżone", " ".join(core.plan_problems(t(locked, "a"))), locked)

    def test_edits_are_exact(self):
        block = "PLIK: src/%s\n<<<<<<< SZUKAJ\n%s\n=======\n%s\n>>>>>>> KONIEC\n"
        ok = core.apply_edits(block % ("b.txt", "dwa", "2"), FILES, ["src"], FILES)
        self.assertEqual(ok, {"src/b.txt": "raz\r\n2\r\n"})
        new = core.apply_edits("NOWY PLIK: src/n.txt\n<<<<<<< TREŚĆ\na\nb\n>>>>>>> KONIEC", FILES, ["src"], FILES)
        self.assertEqual(new, {"src/n.txt": "a\nb\n"})
        for bad in (block % ("a.txt", "nie ma", "x"), block % ("../README.md", "x", "y"), "PLIK: README.md\n",
                    "NOWY PLIK: src/a.txt\n<<<<<<< TREŚĆ\nx\n>>>>>>> KONIEC", "tekst\n>>>>>>> KONIEC"):
            with self.assertRaises(core.CallError):
                core.apply_edits(bad, FILES, ["src"], FILES)

    def test_wanted_files(self):
        chat = self.chat(repo=True)
        chat["messages"] = [{"who": USER, "text": "x"}, {"who": CLAUDE, "text": "POTRZEBNY PLIK | ./src/a.txt\nPOTRZEBNY PLIK | ../../etc/passwd"}]
        self.assertEqual(core.wanted_files(chat), ["src/a.txt"])


class Safety(Base):
    def test_no_tools_no_keys_empty_folder(self):
        keys = ("OPENAI_API_KEY", "ANTHROPIC_API_KEY", "GH_TOKEN", "MY_SECRET")
        os.environ.update({k: "x" for k in keys})
        try:
            self.run_mode("Obaj")
        finally:
            for k in keys:
                del os.environ[k]
        gpt, claude = self.calls()
        self.assertEqual(claude["args"][claude["args"].index("--tools") + 1], "")
        for x in ("--restricted", "--safe-mode", "--strict-mcp-config"):
            self.assertIn(x, claude["args"])
        if proc.WINDOWS:
            self.assertEqual(gpt["args"][gpt["args"].index("--sandbox") + 1], "read-only")
        else:
            self.assertIn('permissions.dualcore.filesystem={":root"="deny",":minimal"="read"}', gpt["args"])
            self.assertNotIn("--sandbox", gpt["args"])
        off = [b for a, b in zip(gpt["args"], gpt["args"][1:]) if a == "--disable"]
        self.assertEqual(off, ["shell_tool", "apps"])
        for c in (gpt, claude):
            self.assertFalse(set(keys) & set(c["env"]))
            self.assertEqual(c["files"], [])
            self.assertNotIn("temat", " ".join(c["args"]))

    def test_unverified_agent_is_blocked(self):
        s = self.session()
        s.agents[CLAUDE].verified = None
        self.assertEqual(self.who(self.run_mode("Claude", s)), [USER, SYSTEM])
        self.assertEqual(self.calls(), [])

    def test_tool_use_is_rejected(self):
        self.assertEqual(self.who(self.run_mode("Claude", self.session(claude="claude_tools"))), [USER, SYSTEM])
        self.assertEqual(self.who(self.run_mode("ChatGPT", self.session(gpt="codex_tool"))), [USER, SYSTEM])
        line = lambda i: json.dumps({"type": "item.completed", "item": i})
        for tool in ("exec", "exec_command", "wait"):
            with self.assertRaises(core.CallError):
                agents.Codex().parse(0, line({"type": "tool_call", "tool": tool}) + "\n" + line({"type": "agent_message", "text": "x"}), "")

    def test_errors_are_not_retried(self):
        chat = self.run_mode("Dyskusja", self.session(gpt="limit"), rounds=3)
        self.assertEqual(self.who(chat), [USER, SYSTEM])
        self.assertIn("usage limit", chat["messages"][1]["text"])
        self.assertEqual(len(self.calls()), 1)
        self.assertEqual(self.who(self.run_mode("Claude", self.session(claude="claude_err"))), [USER, SYSTEM])

    def test_daily_limit_is_atomic(self):
        self.store.settings["daily_limit"] = 25
        other = core.Store(self.root / "data")
        other.settings["daily_limit"] = 25
        ok = []

        def take(s):
            for _ in range(20):
                try:
                    s.take_call()
                    ok.append(1)
                except core.CallError:
                    pass
        ts = [threading.Thread(target=take, args=(s,)) for s in (self.store, other)]
        [t.start() for t in ts]
        [t.join() for t in ts]
        self.assertEqual((len(ok), self.store.used_today()), (25, 25))

    def test_single_window_lock(self):
        a, b = core.FileLock(self.root / "x.lock"), core.FileLock(self.root / "x.lock")
        self.assertTrue(a.acquire())
        self.assertFalse(b.acquire())
        a.release()
        self.assertTrue(b.acquire())
        b.release()

    def child_dead(self):
        pid = int(Path(self.log + ".pid").read_text())
        for _ in range(50):
            if proc.WINDOWS:
                import ctypes
                k = ctypes.windll.kernel32
                h = k.OpenProcess(0x1000, False, pid)
                if not h:
                    return True
                code = ctypes.c_ulong()
                k.GetExitCodeProcess(h, ctypes.byref(code))
                k.CloseHandle(h)
                if code.value != 259:
                    return True
            else:
                stat = Path("/proc/%d/stat" % pid)
                if not stat.exists() or stat.read_text().split()[2] == "Z":
                    return True
            time.sleep(0.1)
        return False

    def test_timeout_kills_tree(self):
        self.store.settings["timeout"] = 3
        self.assertEqual(self.who(self.run_mode("ChatGPT", self.session(gpt="hang"))), [USER, SYSTEM])
        self.assertTrue(self.child_dead())

    def test_stop_kills_tree_even_orphans(self):
        for mode in ("hang", "orphan"):
            Path(self.log + ".pid").unlink(missing_ok=True)
            s, chat = self.session(gpt=mode), self.chat()
            stop = s.begin()
            t = threading.Thread(target=s.send, args=(chat, "x", "Dyskusja", 3), kwargs={"stop": stop})
            t.start()
            for _ in range(100):
                if Path(self.log + ".pid").exists() and Path(self.log + ".pid").read_text():
                    break
                time.sleep(0.1)
            with self.assertRaises(core.CallError):
                s.send(chat, "drugi raz", "Claude", stop=threading.Event())
            stop.set()
            t.join(15)
            self.assertFalse(t.is_alive())
            self.assertEqual(self.who(chat), [USER, SYSTEM])
            self.assertTrue(self.child_dead(), mode)

    def test_stop_before_worker_starts(self):
        s, chat = self.session(), self.chat()
        stop = s.begin()
        stop.set()
        s.send(chat, "x", "Obaj", stop=stop)
        self.assertEqual(self.calls(), [])

    @unittest.skipUnless(proc.WINDOWS, "Windows")
    def test_npm_shim_without_shell(self):
        npm = self.root / "npm & spacja %PATH%"
        pkg = npm / "node_modules" / "@openai" / "codex"
        pkg.mkdir(parents=True)
        (npm / "codex.cmd").write_text("@exit 99")
        (npm / "node.exe").write_bytes(b"")
        (pkg / "x.js").write_text("")
        (pkg / "package.json").write_text('{"bin": {"codex": "x.js"}}')
        old = os.environ["PATH"]
        os.environ["PATH"] = str(npm)
        try:
            found = proc.find_program("codex", "@openai/codex")
        finally:
            os.environ["PATH"] = old
        self.assertEqual([Path(p).name for p in found], ["node.exe", "x.js"])

    def test_foreign_download_refused(self):
        for u in ("https://example.com/x", "http://api.github.com/x", "file:///etc/passwd"):
            with self.assertRaises(core.CallError):
                github.download(u)


class History(Base):
    def test_saved_and_continued(self):
        s, chat = self.session(), self.chat()
        s.send(chat, "pierwsza", "ChatGPT")
        again = core.Store(self.root / "data").list()[0]
        self.assertEqual(again["messages"], chat["messages"])
        s.send(again, "druga", "Claude")
        p = self.calls()[1]["prompt"]
        self.assertTrue("pierwsza" in p and "druga" in p and "zażółć odpowiedź 1" in p)

    def test_broken_file_is_skipped(self):
        (self.store.chats / "zepsuty.json").write_text("{", encoding="utf-8")
        self.assertEqual(self.store.list(), [])

    def test_context_is_bounded(self):
        t = core.transcript([{"who": USER, "text": "a" * 20000}, {"who": CLAUDE, "text": "b" * 20000}])
        self.assertLess(len(t), core.MAX_CONTEXT + 200)

    def test_demo_is_marked_free_and_never_works(self):
        self.store.settings["auto"] = True
        s = core.Session(self.store, {w: agents.Demo(w) for w in (CHATGPT, CLAUDE)}, FakeRepo(), github.Writer(self.fake("gh", self.gh)))
        chat = self.store.new_chat(demo=True)
        s.send(chat, "x", "Plan i praca")
        self.assertTrue(all(agents.Demo.MARK in m["text"] for m in chat["messages"] if m["who"] in (CHATGPT, CLAUDE)))
        self.assertEqual((self.store.used_today(), self.calls(self.gh), len(chat["tasks"])), (0, [], 2))


class Update(Base):
    def install(self, version="1.0.0"):
        root = self.root / "app"
        root.mkdir()
        for n in ("start.py", "dualcore.py", "updater.py"):
            (root / n).write_text("STARE = 1\n")
        (root / "version.json").write_text(json.dumps({"version": version, "files": {}}))
        return root

    def server(self, version="1.1.0", text=b"NOWE = 1\n", wrong=False, extra=()):
        files = {n: text for n in ("start.py", "dualcore.py", "updater.py", *extra)}
        man = {"version": version, "files": {n: hashlib.sha256(b + (b"!" if wrong else b"")).hexdigest() for n, b in files.items()}}
        return lambda sha, name: json.dumps(man).encode() if name == "version.json" else files[name]

    def go(self, root, **kw):
        return updater.update(root, self.server(**kw), lambda: "abc")

    def test_installs_newer_only(self):
        root = self.install()
        self.assertIsNone(self.go(root, version="1.0.0"))
        self.assertIsNone(self.go(root, version="0.9.9"))
        self.assertEqual(self.go(root), "1.1.0")
        self.assertIn("NOWE", (root / "dualcore.py").read_text())
        self.assertEqual(updater.current(root), "1.1.0")
        self.assertFalse(start.recover(root))                       # pierwszy start
        updater.confirm(root)
        self.assertFalse(start.recover(root))
        self.assertIn("NOWE", (root / "dualcore.py").read_text())

    def test_bad_download_changes_nothing(self):
        root = self.install()
        self.assertIsNone(self.go(root, wrong=True))
        self.assertIsNone(self.go(root, text=b"def ("))
        self.assertIn("STARE", (root / "dualcore.py").read_text())

    def test_broken_version_rolls_back_and_is_skipped(self):
        root = self.install()
        self.go(root)
        self.assertFalse(start.recover(root))
        self.assertTrue(start.recover(root))                        # drugi start bez potwierdzenia
        self.assertIn("STARE", (root / "dualcore.py").read_text())
        self.assertEqual(updater.current(root), "1.0.0")
        self.assertIsNone(self.go(root))
        self.assertEqual(self.go(root, version="1.2.0"), "1.2.0")

    def test_rollback_removes_added_files(self):
        root = self.install()
        self.go(root, extra=("nowy.py",))
        self.assertTrue((root / "nowy.py").exists())
        self.assertIsNone(self.go(root, version="1.3.0"))           # w trakcie proby nie ma kolejnej aktualizacji
        start.recover(root)
        self.assertTrue(start.recover(root))
        self.assertFalse((root / "nowy.py").exists())

    def test_only_known_names(self):
        for name in ("x.exe", "../x.py", "a/b.py", ".pomin", "X.PY"):
            self.assertIsNone(self.go(self.install() if not (self.root / "app").exists() else self.root / "app", extra=(name,)), name)

    def test_direct_push_is_not_installed(self):
        def web(merged):
            def get(url):
                if "/pulls" in url:
                    return json.dumps([{"merged_at": merged, "base": {"ref": "main", "repo": {"full_name": updater.SOURCE}}}]).encode()
                return b'[{"sha": "x"}]' if "path=" in url else b'{"sha": "h"}'
            return get
        old = updater.download
        try:
            updater.download = web("2026-12-24")
            self.assertEqual(updater.latest_sha(), "h")
            updater.download = web(None)
            self.assertRaises(core.CallError, updater.latest_sha)
        finally:
            updater.download = old

    def test_git_checkout_is_left_alone(self):
        root = self.install()
        (root / ".git").mkdir()
        self.assertIsNone(self.go(root))

    def test_manifest_is_current(self):
        man = json.loads((HERE.parent / "version.json").read_text(encoding="utf-8"))
        self.assertEqual(man["files"], release.digests(), "uruchom: python release.py <nowy numer>")


if __name__ == "__main__":
    unittest.main()
