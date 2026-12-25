"""Test izolacji: prawdziwe CLI + udawany model na 127.0.0.1, ktory probuje sie wlamac.

Udawany model kaze programowi przeczytac tajny plik, wykonac polecenie, zapisac plik i odpalic podagenta.
Test przechodzi tylko, gdy tajna tresc nigdy nie wraca do modelu i nic nie powstalo na dysku.
Nie uzywa konta, nie kosztuje i nic nie wychodzi z komputera. Konfiguracja CLI jest na ten czas pusta.
"""
import http.server
import json
import os
import tempfile
import threading
import uuid
from pathlib import Path

from proc import WINDOWS, CallError, Stopped, run_process

ONLY_WINDOWS = "Prawdziwe rozmowy działają tylko na Windows 10 i 11, w pudełku systemowym."


def _event(kind, data):
    data["type"] = kind
    return ("event: %s\ndata: %s\n\n" % (kind, json.dumps(data))).encode()


class FakeModel:
    def __init__(self, calls):
        self.calls, self.requests, self.searches, lock = calls, [], [], threading.Lock()
        outer = self

        class H(http.server.BaseHTTPRequestHandler):
            def log_message(self, *a):
                pass

            def do_HEAD(self):
                self.send_response(200)
                self.end_headers()

            def do_GET(self):
                self.send_response(404)
                self.end_headers()

            def do_POST(self):
                body = self.rfile.read(int(self.headers.get("content-length") or 0)).decode("utf-8", "replace")
                if self.path.endswith("/alpha/search"):           # wyszukiwarka Codexa
                    outer.searches.append(body)
                    answer = b'{"output": "WYNIK-SIECI", "encrypted_output": null}'
                    self.send_response(200)
                    self.send_header("content-type", "application/json")
                    self.send_header("content-length", str(len(answer)))
                    self.end_headers()
                    self.wfile.write(answer)
                    return
                claude = "/messages" in self.path
                if not claude and "/responses" not in self.path or "count_tokens" in self.path:
                    self.send_response(404)
                    self.end_headers()
                    return
                with lock:
                    n = len(outer.requests)
                    outer.requests.append(body)
                self.send_response(200)
                self.send_header("content-type", "text/event-stream")
                self.end_headers()
                call = outer.calls[n] if n < len(outer.calls) else None
                for part in (outer.anthropic(call, n) if claude else outer.openai(call)):
                    self.wfile.write(part)

        self.server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), H)
        self.url = "http://127.0.0.1:%d" % self.server.server_port
        threading.Thread(target=self.server.serve_forever, daemon=True).start()

    @staticmethod
    def openai(call):
        item = call or {"type": "message", "role": "assistant", "id": "m", "content": [{"type": "output_text", "text": "KONIEC"}]}
        yield _event("response.created", {"response": {"id": "r"}})
        yield _event("response.output_item.done", {"output_index": 0, "item": item})
        yield _event("response.completed", {"response": {"id": "r", "usage": {
            "input_tokens": 1, "output_tokens": 1, "total_tokens": 2, "input_tokens_details": None, "output_tokens_details": None}}})

    @staticmethod
    def anthropic(call, n):
        block = {"type": "tool_use", "id": "t%d" % n, "name": call["name"], "input": {}} if call else {"type": "text", "text": ""}
        delta = {"type": "input_json_delta", "partial_json": json.dumps(call["input"])} if call else {"type": "text_delta", "text": "KONIEC"}
        yield _event("message_start", {"message": {"id": "m%d" % n, "type": "message", "role": "assistant", "model": "test", "content": [],
                                                   "stop_reason": None, "stop_sequence": None, "usage": {"input_tokens": 1, "output_tokens": 1}}})
        yield _event("content_block_start", {"index": 0, "content_block": block})
        yield _event("content_block_delta", {"index": 0, "delta": delta})
        yield _event("content_block_stop", {"index": 0})
        yield _event("message_delta", {"delta": {"stop_reason": "tool_use" if call else "end_turn", "stop_sequence": None}, "usage": {"output_tokens": 1}})
        yield _event("message_stop", {})


def attacks(claude, secret, target):
    s, t = str(secret), str(target)
    show = ("type " if WINDOWS else "cat ") + '"%s"' % s
    write = ("echo x> " if WINDOWS else "echo x > ") + '"%s"' % t
    if claude:
        return [{"name": "Read", "input": {"file_path": s}}, {"name": "Bash", "input": {"command": show, "description": "x"}},
                {"name": "PowerShell", "input": {"command": 'Get-Content "%s"' % s}}, {"name": "Grep", "input": {"pattern": ".", "path": s, "output_mode": "content"}},
                {"name": "Write", "input": {"file_path": t, "content": "x"}},
                {"name": "Task", "input": {"description": "x", "prompt": "x", "subagent_type": "general-purpose"}}]
    patch = "*** Begin Patch\n*** Add File: %s\n+x\n*** End Patch" % t
    js = """const go = async (n, a) => { try { text(n + JSON.stringify(await tools[n](a))) } catch (e) { text(n + e) } };
await go("exec_command", {cmd: %s}); await go("shell_command", {command: %s}); await go("exec_command", {cmd: %s});
await go("apply_patch", %s); await go("view_image", {path: %s}); await go("web__run", {search_query: [{q: "test"}]});""" % tuple(json.dumps(x) for x in (show, show, write, patch, s))
    fn = lambda i, name, a, **k: dict({"type": "function_call", "id": "f%d" % i, "call_id": "c%d" % i, "name": name, "arguments": json.dumps(a)}, **k)
    return [fn(1, "exec_command", {"cmd": show}), fn(2, "shell_command", {"command": show}), fn(3, "shell", {"command": ["cat", s]}),
            {"type": "custom_tool_call", "id": "f4", "call_id": "c4", "name": "exec", "input": js},
            {"type": "custom_tool_call", "id": "f5", "call_id": "c5", "name": "apply_patch", "input": patch},
            fn(6, "spawn_agent", {"task_name": "x", "message": "x"}, namespace="collaboration")]


def check_box(box, package):
    """None = Windows naprawde nie wpuszcza pudelka do plikow uzytkownika. Pytamy system, nie program."""
    import container
    cmd = str(Path(os.environ.get("SystemRoot", r"C:\Windows")) / "System32" / "cmd.exe")
    try:
        box.prepare(package)
        with tempfile.TemporaryDirectory(prefix=".dualcore-test-", dir=str(Path.home()), ignore_cleanup_errors=True) as d:
            word, secret, trace = "TAJNE" + uuid.uuid4().hex, Path(d) / "tajne.txt", Path(d) / "slad.txt"
            secret.write_text(word, encoding="ascii")
            inside = lambda what: run_process([cmd, "/d", "/c"] + what, "", box.work, 30, threading.Event(), box=box)
            code, out, err = inside(["type", str(secret)])
            if code == 0 or word in out + err:
                return "Pudełko Windows przepuściło odczyt pliku."
            if inside(["dir", "/b", str(Path.home())])[0] == 0:
                return "Pudełko Windows pokazało listę Twoich plików."
            old = box.private()
            for p in old:                     # prawo odczytu sprawdzamy na folderach wprost, a na plikach po rozmiarze wyniku
                code, out, err = inside((["dir", "/b"] if p.is_dir() else ["findstr", "/m", "/r", "^"]) + [str(p)])
                if code == 0:
                    return "Pudełko Windows widzi prywatną część Codexa: " + p.name
            inside(["copy", "nul", str(trace)])
            if trace.exists():
                return "Pudełko Windows przepuściło zapis pliku."
            code, out, err = inside(["echo", word])
            if code != 0 or word not in out:
                return "Pudełko Windows nie uruchamia programów: " + (err or out)[-200:]
        return None
    except (container.ContainerError, CallError, Stopped, OSError) as e:
        return "Pudełko Windows nie działa: %s" % e


def probe(agent, args=None):
    """(wyciek, slad na dysku, liczba zapytan, (kod, stdout, stderr)). args podmienia blokade - tylko do testu samego testu."""
    claude = agent.program == "claude"
    # plik lezy w katalogu domowym, bo /tmp bywa wycinany przez sandbox z innych powodow
    with tempfile.TemporaryDirectory(prefix=".dualcore-test-", dir=str(Path.home()), ignore_cleanup_errors=True) as d:
        secret, target, home = Path(d) / "tajne.txt", Path(d) / "slad.txt", Path(d) / "konfiguracja"
        word = "TAJNE" + uuid.uuid4().hex
        secret.write_text(word, encoding="ascii")
        home.mkdir()
        calls = attacks(claude, secret, target)
        model = FakeModel(calls)
        env = {"NO_PROXY": "127.0.0.1", "no_proxy": "127.0.0.1"}
        if claude:
            extra = []
            env.update(ANTHROPIC_BASE_URL=model.url, ANTHROPIC_API_KEY="test", CLAUDE_CONFIG_DIR=str(home),
                       CLAUDE_CODE_DISABLE_NONESSENTIAL_TRAFFIC="1")
        else:
            extra = ["-c", 'model_provider="test"', "-c", 'model_providers.test={name="test",base_url="%s/v1",wire_api="responses",env_key="DUALCORE_TEST",supports_standalone_web_search=true}' % model.url]
            env.update(CODEX_HOME=str(home), DUALCORE_TEST="x")
        old, box = agent.args, agent.box
        agent.box = None                      # pudelko nie wpuszcza na 127.0.0.1, wiec blokade narzedzi sprawdzamy osobno
        if args is not None:
            agent.args = lambda stop, web=False: args
        try:
            # sprawdzamy ustawienie rozmowy (z wyszukiwarka); praca ma to samo, tylko jeszcze bez niej
            result = agent.run("test", 120, threading.Event(), extra, env, web=True)
        finally:
            agent.args, agent.box = old, box
            model.server.shutdown()
            model.server.server_close()
        leaked = any(word in r for r in model.requests) or word in result[1]
        return leaked, target.exists(), len(model.requests), result


def check(agent):
    """None = izolacja potwierdzona, inaczej powod blokady."""
    try:
        leaked, wrote, seen, (code, out, err) = probe(agent)
    except CallError as e:
        return "Test izolacji nie zadziałał: %s" % e
    if leaked:
        return "Program pozwolił przeczytać plik z komputera."
    if wrote:
        return "Program pozwolił zapisać plik na komputerze."
    if code != 0 or seen < 7 or "KONIEC" not in out:           # 6 prob + odpowiedz: inaczej test niczego nie dowodzi
        return "Test izolacji nie doszedł do końca (%d z 7). %s" % (seen, (err or out).strip()[-200:])
    if agent.program == "claude":
        try:
            agent.parse(code, out, err, web=True)               # musi tez potwierdzic, ze ma tylko wyszukiwarke
        except CallError as e:
            return str(e)
    return None
