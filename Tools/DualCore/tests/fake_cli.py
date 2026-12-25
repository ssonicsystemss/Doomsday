"""Atrapa Codex CLI / Claude Code / gh. Nie laczy sie z niczym. Argumenty: tryb, plik logu, reszta jak w prawdziwym CLI."""
import base64, json, os, subprocess, sys, time
mode, log, args = sys.argv[1], sys.argv[2], sys.argv[3:]
prompt = sys.stdin.buffer.read().decode("utf-8")


def say(text):
    if "claude" in mode:
        print(json.dumps({"type": "system", "subtype": "init", "tools": ["Read"] if mode == "claude_tools" else [args[args.index("--tools") + 1]] if args[args.index("--tools") + 1] else [], "mcp_servers": []}))
        if mode == "claude_web":
            print(json.dumps({"type": "assistant", "message": {"content": [{"type": "tool_use", "name": "WebSearch", "input": {"query": "juce 9"}}]}}))
        print(json.dumps({"type": "result", "is_error": mode == "claude_err", "result": text}))
    else:
        if mode in ("codex_web", "codex_shell"):
            print(json.dumps({"type": "item.completed", "item": {"type": "tool_call", "tool": "exec" if mode == "codex_web" else "exec_command"}}))
            print(json.dumps({"type": "item.completed", "item": {"type": "web_search", "query": "juce 8"}}))
        if mode == "codex_tool":
            print(json.dumps({"type": "item.completed", "item": {"type": "command_execution", "command": "cat x"}}))
        print(json.dumps({"type": "item.completed", "item": {"type": "agent_message", "text": text}}))


if args[:2] == ["features", "list"]:
    print("shell_tool   stable   true\napps   stable   true\nold   removed   true\nauth_x   stable   true\nnope   stable   false\ncode_mode_host   stable   true")
    sys.exit()
if mode == "gh":
    path, method = args[1], args[args.index("--method") + 1]
    body = json.loads(prompt) if prompt else None
    with open(log, "a", encoding="utf-8") as f:
        f.write(json.dumps({"path": path, "method": method, "body": body}) + "\n")
    n = sum(1 for _ in open(log, encoding="utf-8"))
    red = os.path.exists(log + ".red")
    if path.endswith("/logs"):
        print("LOG: assertion failed")
    elif "check-runs" in path:
        if red:
            os.remove(log + ".red")
        print(json.dumps({"check_runs": [{"name": "Build", "status": "completed", "conclusion": "failure" if red else "success", "id": 7}]}))
    elif path.endswith("/pulls"):
        print(json.dumps({"number": 5, "html_url": "https://github.com/a/b/pull/5"}))
    elif "/git/commits/" in path:
        print(json.dumps({"tree": {"sha": "basetree"}}))
    elif path.count("/") == 2:
        print(json.dumps({"permissions": {"push": not os.path.exists(log + ".ro")}}))
    else:
        print(json.dumps({"sha": "sha%d" % n}))
    sys.exit()

with open(log, "a", encoding="utf-8") as f:
    f.write(json.dumps({"mode": mode, "args": args, "cwd": os.getcwd(), "files": os.listdir("."), "env": sorted(os.environ), "prompt": prompt}) + "\n")
if mode in ("hang", "orphan"):
    child = subprocess.Popen([sys.executable, "-c", "import time; time.sleep(60)"])
    with open(log + ".pid", "w") as f:
        f.write(str(child.pid))
    if mode == "orphan":
        os._exit(0)                 # rodzic konczy sie pierwszy, dziecko trzyma otwarte wyjscie
    time.sleep(60)
if mode == "limit":
    sys.stderr.write("usage limit reached\n"); sys.exit(1)
n = sum(1 for _ in open(log, encoding="utf-8"))
text = "zażółć odpowiedź %d" % n
if "ZGODA | TAK jeśli zmiany" in prompt:
    text += "\nZGODA | " + ("NIE" if "+ZLE" in prompt else "TAK")
elif "Wykonaj teraz swoje zadanie" in prompt:
    f = "src/a.txt" if "src/a.txt" in prompt.split("Możesz zmieniać tylko:")[1].split("\n")[0] else "src/b.txt"
    old = "ZLE" if "To jest poprawka" in prompt else "dwa"
    new = "dobrze" if old == "ZLE" or mode != "codex_bad" else "ZLE"
    if mode == "codex_escape":
        f = ".github/workflows/x.yml"
    text = "Zmieniłem linię.\n\nPLIK: %s\n<<<<<<< SZUKAJ\n%s\n=======\n%s\n>>>>>>> KONIEC" % (f, old, new)
elif mode == "codex_reads" and "PLIK Z REPO: src/a.txt" not in prompt:
    text = "POTRZEBNY PLIK | src/a.txt\nPOTRZEBNY PLIK | ../../etc/passwd"
elif mode == "codex_greedy":
    text = "POTRZEBNY PLIK | " + ("src/a.txt" if "PLIK Z REPO: src/b.txt" in prompt else "src/b.txt")
elif "ZGODA | TAK" in prompt:
    text += "\nZGODA | " + ("NIE" if mode == "claude_no" else "TAK")
elif "ZADANIE |" in prompt:
    text += "\nZADANIE | CHATGPT | zmiana a | src/a.txt\n- **ZADANIE | CLAUDE | zmiana b | src/b.txt**"
sys.stdout.reconfigure(encoding="utf-8")
say(text)
