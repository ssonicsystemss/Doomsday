"""python -m unittest discover -s tests   (atrapy, zero prawdziwych wywolan)"""
import hashlib, json, os, sys, tempfile, threading, time, unittest
from pathlib import Path
HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
import agents, core, github, proc, release, signing, start, updater
from agents import CHATGPT, CLAUDE, SYSTEM, USER

KEY = signing.new_key()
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
        self.store.settings.update(timeout=30, plan_seen=True, repo="a/b", ref="main")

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


class ReadsRepo(Base):
    def test_repo_loads_itself_and_files_are_fetched_on_request(self):
        chat = self.run_mode("Dyskusja", self.session(gpt="codex_reads"), rounds=1)
        self.assertEqual(self.who(chat), [USER, CHATGPT, SYSTEM, CHATGPT, CLAUDE])
        prompts = [c["prompt"] for c in self.calls()]
        self.assertIn("Masz dostęp do repo", prompts[0])
        self.assertNotIn("dwa\ntrzy", prompts[0])
        self.assertTrue(all("raz\ndwa\ntrzy" in p for p in prompts[1:]))       # obaj widza ten sam plik
        self.assertEqual(list(chat["context"]["files"]), ["src/a.txt"])

    def test_reading_is_bounded(self):
        core_max = core.MAX_SHARED
        core.MAX_SHARED = 14                                                    # miesci sie tylko jeden plik naraz
        try:
            chat = self.run_mode("ChatGPT", self.session(gpt="codex_greedy"))
        finally:
            core.MAX_SHARED = core_max
        self.assertLessEqual(len(self.calls()), core.MAX_READS + 1)
        self.assertEqual(len(chat["context"]["files"]), 1)

    def test_no_repo_does_not_stop_the_chat(self):
        s = self.session()

        def broken(name, ref):
            raise core.CallError("brak sieci")
        s.repo.snapshot = broken
        self.assertEqual(self.who(self.run_mode("ChatGPT", s)), [USER, SYSTEM, CHATGPT])
        self.assertIn("Repo nie jest teraz wczytane", self.calls()[0]["prompt"])

    def test_new_commit_refreshes_shared_files(self):
        chat = self.chat(repo=True)
        chat["context"]["snap"]["sha"] = "stary"
        chat["context"]["files"] = {"src/a.txt": "STARA TREŚĆ"}
        self.run_mode("ChatGPT", chat=chat)
        self.assertEqual((chat["context"]["snap"]["sha"], chat["context"]["files"]["src/a.txt"]), ("c0", FILES["src/a.txt"]))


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
        s, chat = self.session(), self.chat()
        real, n = s.repo.snapshot, []

        def moving(name, ref):
            n.append(1)
            return {**real(name, ref), "sha": "c%d" % len(n)}
        s.repo.snapshot = moving
        s.send(chat, "x", "Plan i praca")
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

        def slow(who, prompt, stop, web=False):
            if len(self.calls()) == 2:                          # agent dostal prompt, wlasciciel pisze w tym czasie
                s.interject(chat, "zmieniłem zdanie", lambda *a: None)
            return ask(who, prompt, stop, web)
        s._ask = slow
        s.send(chat, "x", "Plan i praca")
        self.assertEqual(self.calls(self.gh), [])

    def test_first_auto_start_needs_the_owner_to_see_the_plan(self):
        self.store.settings.update(auto=True, plan_seen=False)
        chat = self.run_mode("Plan i praca", chat=self.chat(repo=True))
        self.assertEqual(self.calls(self.gh), [])
        self.assertIn("ZADANIE | CHATGPT", chat["brief"])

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
    def test_only_search_no_keys_empty_folder(self):
        keys = ("OPENAI_API_KEY", "ANTHROPIC_API_KEY", "GH_TOKEN", "MY_SECRET")
        os.environ.update({k: "x" for k in keys})
        try:
            self.run_mode("Obaj")
        finally:
            for k in keys:
                del os.environ[k]
        gpt, claude = self.calls()
        self.assertEqual(claude["args"][claude["args"].index("--tools") + 1], "WebSearch")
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

    def test_real_agent_needs_the_box(self):
        a = agents.ClaudeCode()
        a.verified = []
        a.fingerprint = lambda: []
        self.assertRaises(core.CallError, a.ask, "x", 5, threading.Event())

    def test_ace_goes_before_inherited_ones(self):
        import container
        f, x = container.with_ace, "(A;;0x1;;;S)"
        self.assertEqual(f("D:PAI(D;;FA;;;Z)(A;OICI;FA;;;SY)", x), "D:ARPAI(D;;FA;;;Z)(A;OICI;FA;;;SY)" + x)
        self.assertEqual(f("D:AI(A;;FA;;;BA)(A;OICIID;FA;;;SY)", x), "D:ARAI(A;;FA;;;BA)" + x + "(A;OICIID;FA;;;SY)")
        self.assertIsNone(f("D:(XA;;FX;;;WD;(@User.x == (1)))", x))
        self.assertIsNone(f("D:NO_ACCESS_CONTROL", x))

    def test_sign_in_state_and_command(self):
        import container
        box = container.Box(self.root, "codex")
        box.codex = self.root
        self.assertFalse(box.codex_signed_in())
        for text, want in (('{"OPENAI_API_KEY": "x"}', False), ("{", False), ('{"tokens": {"access_token": "x"}}', True)):
            (self.root / "auth.json").write_text(text)
            self.assertEqual(box.codex_signed_in(), want)
        self.assertFalse(box.consent)
        self.assertEqual(agents.Codex(["codex"]).login_command()[0], ["codex", "login", "-c", 'cli_auth_credentials_store="file"'])

    def test_tool_use_is_rejected(self):
        self.assertEqual(self.who(self.run_mode("Claude", self.session(claude="claude_tools"))), [USER, SYSTEM])
        self.assertEqual(self.who(self.run_mode("ChatGPT", self.session(gpt="codex_tool"))), [USER, SYSTEM])
        self.assertEqual(self.who(self.run_mode("ChatGPT", self.session(gpt="codex_shell"))), [USER, SYSTEM])

    def test_search_is_visible_in_chat(self):
        chat = self.run_mode("Dyskusja", self.session("codex_web", "claude_web"), rounds=1)
        self.assertEqual(self.who(chat), [USER, SYSTEM, CHATGPT, SYSTEM, CLAUDE])
        self.assertIn("juce 8", chat["messages"][1]["text"])
        self.assertIn("juce 9", chat["messages"][3]["text"])
        for c in self.calls():
            self.assertIn("Masz wyszukiwarkę", c["prompt"])

    def test_no_internet_while_working_on_code(self):
        self.store.settings["auto"] = True
        self.run_mode("Plan i praca")
        work = [c for c in self.calls() if "nie masz internetu" in c["prompt"]]
        self.assertGreaterEqual(len(work), 2)
        for c in self.calls():
            on = c not in work
            if "--web-search" in c["args"]:
                self.assertEqual(c["args"][c["args"].index("--web-search") + 1], "indexed" if on else "disabled")
                self.assertEqual("code_mode_host" in c["args"], not on)
                self.assertIn("shell_tool", c["args"])
            else:
                self.assertEqual(c["args"][c["args"].index("--tools") + 1], "WebSearch" if on else "")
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


class Window(Base):
    def test_every_button_is_visible_and_reachable(self):
        try:
            import tkinter
            tkinter.Tk().destroy()
        except Exception as e:
            self.skipTest("brak ekranu: %s" % e)
        import dualcore
        app = dualcore.App(self.store, demo=True)
        try:
            app.demo = False
            app.ready = {CHATGPT: "ok"}
            app._connection(CLAUDE, "niezalogowany", "x")
            app.wanted = ["a"]
            app.want_btn.configure(text="Pokaż im pliki")
            app.want_btn.grid()
            app.geometry("1060x700")                             # ekran laptopa ze skalowaniem
            app.update()
            boxes = []
            for b in (app.work_btn, app.auto_box, app.repo_btn, app.files_btn, app.attach_btn, app.remove_btn, app.want_btn,
                      app.login_btn, app.upd_btn, app.check_btn, app.demo_btn, app.send_btn, app.stop_btn):
                x, y, wd, h = b.winfo_rootx(), b.winfo_rooty(), b.winfo_width(), b.winfo_height()
                self.assertTrue(b.winfo_viewable() and h > 10, str(b))
                self.assertLessEqual(y + h, app.winfo_rooty() + app.winfo_height(), str(b))
                for x2, y2, w2, h2 in boxes:
                    self.assertFalse(x < x2 + w2 and x2 < x + wd and y < y2 + h2 and y2 < y + h, "zasłonięty: %s" % b)
                boxes.append((x, y, wd, h))
        finally:
            app.closing = True
            app.destroy()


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
        data = json.dumps({"commit": "a" * 40, "version": version, "files": {n: hashlib.sha256(b + (b"!" if wrong else b"")).hexdigest() for n, b in files.items()}})
        blob = json.dumps({"data": data, "signature": signing.sign(data.encode(), *KEY).hex()}).encode()
        return lambda sha, name: files[name], lambda: blob

    def go(self, root, key=None, **kw):
        fetch, rel = self.server(**kw)
        return updater.update(key or KEY[0], root, fetch, rel)

    def test_signature_is_required(self):
        root = self.install()
        self.assertIsNone(self.go(root, key=signing.new_key()[0]))               # inny klucz
        fetch, rel = self.server()
        forged = rel().replace(b'1.1.0', b'9.9.9')
        self.assertIsNone(updater.update(KEY[0], root, fetch, lambda: forged))
        self.assertIsNone(updater.update(None, root, fetch, rel))                 # aktualizacje niewlaczone
        self.assertEqual(self.go(root), "1.1.0")

    def test_verifier_matches_openssl_layout_and_rejects_garbage(self):
        s = signing.sign(b"x", *KEY)
        self.assertTrue(signing.verify(b"x", s, KEY[0]))
        for bad in (b"", s[:-1], b"\0" * len(s), s[:-1] + bytes([s[-1] ^ 1]), KEY[0].to_bytes(len(s), "big")):
            self.assertFalse(signing.verify(b"x", bad, KEY[0]))
        self.assertFalse(signing.verify(b"x", b"\1", 3))

    def test_enable_keeps_private_key_off_disk(self):
        sent, state = {}, {"branches": [{"id": 1, "name": "*"}], "bypass": False, "people": [7]}

        class W:
            def api(self, method, path, body=None, stop=None):
                sent[method + " " + path.split("/")[-1]] = body
                if method == "DELETE":
                    state["branches"] = []
                if method == "POST":
                    state["branches"].append({"id": 2, **body})
                if path.endswith("policies"):
                    return {"branch_policies": state["branches"]}
                return {"id": 7, "can_admins_bypass": state["bypass"], "deployment_branch_policy": {"custom_branch_policies": True},
                        "protection_rules": [{"type": "required_reviewers", "reviewers": [{"reviewer": {"id": i}} for i in state["people"]]}]}

            def secret(self, repo, env, name, value, stop):
                sent["secret"] = (env, json.loads(value))
        for bad in ({"bypass": True}, {"people": []}, {"people": [7, 8]}):
            good = dict(state)
            state.update(bad)
            self.assertRaises(core.CallError, updater.enable, self.root, W())
            state.update({k: good[k] for k in bad})
        self.assertNotIn("secret", sent)
        self.assertIsNone(updater.public_key(self.root))
        updater.enable(self.root, W())
        n = updater.public_key(self.root)
        env, key = sent["secret"]
        self.assertEqual((env, int(key["n"], 16)), ("dualcore-release", n))
        self.assertEqual(sent["PUT dualcore-release"]["reviewers"], [{"type": "User", "id": 7}])
        self.assertEqual(sent["POST deployment-branch-policies"]["name"], "main")
        self.assertIn("DELETE 1", sent)
        for f in self.root.rglob("*"):
            if f.is_file():
                self.assertNotIn(key["d"], f.read_text(errors="replace"))
        self.assertTrue(signing.verify(b"y", signing.sign(b"y", n, int(key["d"], 16)), n))

    def test_release_workflow_signs_what_the_app_accepts(self):
        import subprocess, textwrap
        y = (HERE.parents[2] / ".github/workflows/release-dualcore.yml").read_text(encoding="utf-8").replace("\r\n", "\n")
        code = textwrap.dedent(y.split("<<'PY'\n")[1].split("          PY\n")[0])
        (self.root / "manifest.json").write_text((HERE.parent / "version.json").read_text(encoding="utf-8"), encoding="utf-8")
        env = {**os.environ, "GITHUB_SHA": "b" * 40, "DUALCORE_KEY": json.dumps({"n": "%x" % KEY[0], "d": "%x" % KEY[1]})}
        subprocess.run([sys.executable, "-I", "-"], input=code.encode(), cwd=self.root, env=env, check=True)
        m = updater.verified((self.root / "dualcore-release.json").read_bytes(), KEY[0])
        self.assertEqual((m["commit"], m["files"]), ("b" * 40, release.digests()))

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

    def test_git_checkout_is_left_alone(self):
        root = self.install()
        (root / ".git").mkdir()
        self.assertIsNone(self.go(root))

    def test_manifest_is_current(self):
        man = json.loads((HERE.parent / "version.json").read_text(encoding="utf-8"))
        self.assertEqual(man["files"], release.digests(), "uruchom: python release.py <nowy numer>")


if __name__ == "__main__":
    unittest.main()
