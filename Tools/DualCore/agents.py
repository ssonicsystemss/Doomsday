"""ChatGPT (Codex CLI) i Claude (Claude Code) jako czat: bez plikow, polecen, MCP i hookow.

Jedyne narzedzie to wyszukiwarka internetowa (web=True, tylko w rozmowie). Dziala na serwerach OpenAI i Anthropic,
nie na tym komputerze. Przy pisaniu i ocenianiu kodu jest wylaczona.

Trzy warstwy: pudelko Windows (container.py), w ktorym system nie wpuszcza programu do plikow uzytkownika,
przelaczniki CLI odbierajace narzedzia i test przy kazdym starcie (isolation.py). Bez pudelka i zaliczonych
testow ask() odmawia pracy. Kazda prawdziwa odpowiedz jest dodatkowo sprawdzana pod katem uzycia narzedzi.
"""
import json
import os
import re
import shlex
import tempfile
import threading
from pathlib import Path

import isolation
from proc import WINDOWS, CallError, Stopped, clean_env, find_program, run_process

CHATGPT, CLAUDE, USER, SYSTEM = "CHATGPT", "CLAUDE", "USER", "SYSTEM"
NAMES = {CHATGPT: "ChatGPT", CLAUDE: "Claude", USER: "Ty", SYSTEM: "DUALCORE"}


class Agent:
    who = program = package = install = login = ""
    status_args = []

    def __init__(self, exe=None):
        self.fixed = exe                      # testy podstawiaja atrape (lista argumentow)
        self.box = None                       # pudelko Windows; ustawia je okno przy starcie
        self.searched = []                    # czego agent szukal w sieci przy ostatniej odpowiedzi
        self.verified = None                  # odcisk programu, ktory zaliczyl test izolacji

    def base(self):
        cmd = self.fixed or find_program(self.program, self.package)
        if not cmd:
            raise CallError("Nie znaleziono programu „%s”. Instalacja: %s" % (self.program, self.install))
        return list(cmd)

    def fingerprint(self):
        out = []
        for p in self.base():
            try:
                s = os.stat(p)
                out.append((p, s.st_size, s.st_mtime_ns))
            except OSError:
                out.append((p, 0, 0))
        return out

    def run(self, prompt, timeout, stop, extra_args=(), env=None, web=False):
        with tempfile.TemporaryDirectory(prefix="dualcore-", dir=str(self.box.work) if self.box else None, ignore_cleanup_errors=True) as empty:
            return run_process(self.base() + self.args(stop, web) + list(extra_args) + self.tail, prompt, empty, timeout, stop, env, self.box)

    def ask(self, prompt, timeout, stop, web=False):
        self.searched = []
        if self.box is None and not self.fixed:
            raise CallError(isolation.ONLY_WINDOWS)
        if self.verified is None or self.verified != self.fingerprint():
            raise CallError("%s jest zablokowany, dopóki test izolacji nie przejdzie. Kliknij „Sprawdź”." % NAMES[self.who])
        return self.parse(*self.run(prompt, timeout, stop, web=web), web=web)

    def signed_in(self, base, stop):
        code, out, err = run_process(base + self.status_args, "", None, 60, stop, box=self.box)
        return self.logged_in(code, out + err)

    def package_dir(self, exe):
        """Folder samej paczki programu, tylko do odczytu dla pudelka."""
        parts = self.package.replace("/", os.sep)
        for p in Path(exe).parents:
            if str(p).endswith(parts) or p.name.startswith(self.program + "-win32"):
                return p
        return Path(exe)

    def login_command(self):
        """Oficjalne logowanie w osobnym oknie. Poza pudelkiem, bo wraca do niego przegladarka; model tu nie bierze udzialu."""
        return self.base() + shlex.split(self.login)[1:], clean_env({"CLAUDE_CONFIG_DIR": str(self.box.config)} if self.box and self.who == CLAUDE else {})

    def fail(self, detail):
        raise CallError("%s zgłosił błąd: %s" % (NAMES[self.who], (detail or "").strip()[-600:] or "brak opisu"))

    def diagnose(self):
        """(stan, opis): brak / niezalogowany / izolacja / blad / ok. Nie wysyla nic do prawdziwego modelu."""
        self.verified = None
        stop = threading.Event()
        try:
            base = self.base()
        except CallError as e:
            return "brak", str(e)
        if self.box is None and not self.fixed:
            return "izolacja", isolation.ONLY_WINDOWS
        if self.box and not self.box.consent:
            return "zgoda", ""
        try:
            if self.box:
                problem = isolation.check_box(self.box, self.package_dir(base[0]))
                if problem:
                    return "izolacja", problem
            code, out, err = run_process(base + ["--version"], "", None, 60, stop, box=self.box)
            if code != 0:
                return "blad", (err or out).strip()[:200]
            version = (out.strip().splitlines() or ["?"])[0]
            mark = self.fingerprint()
            self.args(stop)                   # lista funkcji powstaje w pudelku, zanim ruszy test blokady
            problem = isolation.check(self)
            if problem:
                return "izolacja", problem
            if not self.signed_in(base, stop):
                return "niezalogowany", version
            self.verified = mark
            return "ok", version
        except (CallError, Stopped, OSError) as e:
            return "blad", str(e)


def json_lines(out):
    for line in out.splitlines():
        try:
            d = json.loads(line)
        except ValueError:
            continue
        if isinstance(d, dict):
            yield d


class Codex(Agent):
    who, program, package = CHATGPT, "codex", "@openai/codex"
    install, login, status_args = "npm install -g @openai/codex", 'codex login -c cli_auth_credentials_store=\'"file"\'', ["login", "status"]
    tail = ["-"]
    # Glowna blokada na kazdym systemie: wszystkie narzedzia wylaczone (features) + test izolacji.
    # Poza Windows druga warstwa: profil bez odczytu dysku, zapisu i sieci. Nie laczyc z --sandbox, bo to wylacza profil.
    # Windows bez uprawnien administratora nie umie egzekwowac takiego profilu i Codex odmawia startu
    # (sprawdzone w CI, codex-cli 0.180.0), wiec tam zostaje --sandbox read-only: zero zapisu i sieci.
    LOCK = ["--sandbox", "read-only", "-c", 'approval_policy="never"', "--web-search", "disabled"] if WINDOWS else [
            "-c", 'default_permissions="dualcore"', "-c", 'permissions.dualcore.filesystem={":root"="deny",":minimal"="read"}',
            "-c", "permissions.dualcore.network.enabled=false", "-c", 'approval_policy="never"', "--web-search", "disabled"]
    KEEP = re.compile(r"untrusted|auth|account|retry|model_discovery|compression|output_truncation")

    def __init__(self, exe=None):
        super().__init__(exe)
        self._features = None

    def signed_in(self, base, stop):
        # `codex login status` czyta config.toml, do ktorego pudelko nie ma dostepu
        return self.box.codex_signed_in() if self.box else super().signed_in(base, stop)

    def features(self, stop):
        """Wylaczamy KAZDA wlaczona funkcje zgloszona przez zainstalowana wersje (poza logowaniem i transportem)."""
        mark = self.fingerprint()
        if self._features is None or self._features[0] != mark:
            # `features list` czyta config.toml, a pudelko go nie widzi. Dostaje wiec pusty folder zamiast ~/.codex.
            # To tylko wypisanie nazw: bez modelu, konta i danych uzytkownika.
            with tempfile.TemporaryDirectory(prefix="dualcore-", ignore_cleanup_errors=True) as empty:
                code, out, err = run_process(self.base() + ["features", "list"], "", empty, 60, stop, {"CODEX_HOME": empty})
            on = [l.split()[0] for l in out.splitlines() if re.match(r"^\w+\s.*\btrue\s*$", l) and "removed" not in l]
            if code != 0 or not on:
                raise CallError("Codex nie podał listy funkcji do wyłączenia. " + (err or out).strip()[-200:])
            self._features = (mark, [f for f in on if not self.KEEP.search(f)])
        return self._features[1]

    def args(self, stop, web=False):
        # Nowe modele szukaja przez modul "code mode": odizolowany JavaScript bez plikow, sieci i procesow.
        # Jedyne, co z niego dziala, to web__run (zapytanie do serwera OpenAI). "indexed" = tylko strony z ich indeksu,
        # wiec model nie moze otworzyc dowolnego adresu i wyniesc w nim danych.
        off = [a for f in self.features(stop) if not (web and f == "code_mode_host") for a in ("--disable", f)]
        lock = ["indexed" if web and x == "disabled" else x for x in self.LOCK]
        return ["exec", "--json", "--skip-git-repo-check", "--ephemeral", "--ignore-user-config", "--ignore-rules",
                "--color", "never"] + lock + off

    # kazde uzycie narzedzia, nawet nieudane, odrzuca odpowiedz
    HARMLESS = {"agent_message", "reasoning", "error", "todo_list"}

    def parse(self, code, out, err, web=False):
        text, problem = "", ""
        for d in json_lines(out):
            item = d.get("item") if isinstance(d.get("item"), dict) else {}
            kind = item.get("type")
            if kind == "agent_message":
                text = str(item.get("text") or "")
            elif web and kind == "web_search":
                if d.get("type") == "item.completed" and item.get("query"):
                    self.searched.append(str(item["query"]))
            elif web and kind == "tool_call" and item.get("tool") in ("exec", "wait"):
                pass                          # opakowanie wyszukiwarki, patrz args()
            elif kind and kind not in self.HARMLESS:
                raise CallError("ChatGPT próbował użyć narzędzia (%s). Odpowiedź odrzucona." % (item.get("tool") or kind))
            if d.get("type") in ("error", "turn.failed"):
                problem = str(d.get("message") or (d.get("error") or {}).get("message") or d)
        if code != 0 or problem or not text.strip():
            self.fail(problem or err or out)
        return text.strip()

    def logged_in(self, code, text):
        return code == 0 and "not logged in" not in text.lower()


class ClaudeCode(Agent):
    who, program, package = CLAUDE, "claude", "@anthropic-ai/claude-code"
    install, login, status_args = "npm install -g @anthropic-ai/claude-code", "claude auth login", ["auth", "status"]
    tail = []

    def args(self, stop, web=False):
        # bez WebFetch: szukac wolno, ale nie otwierac dowolnych adresow
        return ["-p", "--output-format", "stream-json", "--verbose"] + (["--tools", "WebSearch", "--allowedTools", "WebSearch"] if web else ["--tools", ""]) + [
                "--restricted", "--safe-mode",
                "--strict-mcp-config", "--disable-slash-commands", "--permission-mode", "dontAsk",
                "--permission-prompts", "none", "--no-session-persistence"]

    def parse(self, code, out, err, web=False):
        locked, text, bad = False, "", True
        for d in json_lines(out):
            if d.get("type") == "system" and d.get("subtype") == "init":
                if d.get("tools") != (["WebSearch"] if web else []) or d.get("mcp_servers") != []:
                    raise CallError("Claude dostał narzędzia mimo blokady. Odpowiedź odrzucona.")
                locked = True
            elif d.get("type") == "assistant":
                for b in (d.get("message") or {}).get("content") or ():
                    if isinstance(b, dict) and b.get("type") == "tool_use" and b.get("name") == "WebSearch":
                        self.searched.append(str((b.get("input") or {}).get("query") or ""))
            elif d.get("type") == "result":
                text, bad = str(d.get("result") or ""), bool(d.get("is_error"))
        if code != 0 or bad or not text.strip():
            self.fail(text or err or out)
        if not locked:
            raise CallError("Claude nie potwierdził blokady narzędzi. Odpowiedź odrzucona.")
        return text.strip()

    def logged_in(self, code, text):
        return code == 0 and re.search(r'"loggedIn"\s*:\s*false', text) is None


class Demo(Agent):
    """Tryb demonstracyjny: nic nie wysyla, kazda odpowiedz jest wyraznie oznaczona."""
    MARK = "[DEMO – to nie jest prawdziwa odpowiedź]"

    def __init__(self, who):
        super().__init__()
        self.who = who

    def ask(self, prompt, timeout, stop, web=False):
        if stop.wait(0.8):
            raise Stopped()
        text = self.MARK + " Tak będzie wyglądać wiadomość od: " + NAMES[self.who] + "."
        if "ZADANIE |" in prompt:
            text += ("\nZADANIE | CHATGPT | Przykładowe zadanie w silniku | FourGE1/Source/DSP/Engine.h"
                     "\nZADANIE | CLAUDE | Przykładowe sprawdzenie testów | FourGE1/Tests/RenderTest.cpp")
        return text + ("\nZGODA | TAK" if "ZGODA |" in prompt else "")
