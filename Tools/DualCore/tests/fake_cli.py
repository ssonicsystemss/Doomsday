"""Atrapa Codex CLI / Claude Code do testow. Nie laczy sie z niczym."""
import json, os, subprocess, sys, time
mode, log = sys.argv[1], sys.argv[2]
prompt = sys.stdin.buffer.read().decode("utf-8")
with open(log, "a", encoding="utf-8") as f:
    f.write(json.dumps({"mode": mode, "args": sys.argv[3:], "cwd": os.getcwd(), "env": sorted(os.environ), "prompt": prompt}) + "\n")
if mode == "hang":
    child = subprocess.Popen([sys.executable, "-c", "import time; time.sleep(60)"])
    open(log + ".pid", "w").write(str(child.pid))
    time.sleep(60)
if mode == "limit":
    sys.stderr.write("usage limit reached\n"); sys.exit(1)
n = sum(1 for _ in open(log, encoding="utf-8"))
text = "zażółć odpowiedź %d" % n
if "ZADANIE |" in prompt:
    text += "\nZADANIE | CHATGPT | silnik | FourGE1/Source/DSP/Engine.h\n- **ZADANIE | CLAUDE | testy | FourGE1/Tests**"
if mode == "claude":
    text = json.dumps({"type": "result", "is_error": False, "result": text})
if mode == "claude_err":
    text = json.dumps({"type": "result", "is_error": True, "result": "Not logged in"})
sys.stdout.buffer.write(text.encode("utf-8"))
