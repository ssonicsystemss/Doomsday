"""Dla agentow: python release.py 2.0.1  -> zapisuje version.json (numer + sumy SHA-256). Aktualizacja rusza po merge do main."""
import hashlib
import json
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
FILES = sorted(p.name for p in HERE.iterdir() if (p.suffix in (".py", ".bat", ".md") or p.name in ("workflows.json", "logo.png", "ikona.ico")) and p.name != "release.py")


def content(name):
    """Bajty takie jak na GitHubie: git na Windows zamienia konce linii we wszystkim poza .bat."""
    data = (HERE / name).read_bytes()
    return data if name.endswith((".bat", ".png", ".ico")) else data.replace(b"\r\n", b"\n")


def digests():
    return {n: hashlib.sha256(content(n)).hexdigest() for n in FILES}


if __name__ == "__main__":
    (HERE / "version.json").write_text(json.dumps({"version": sys.argv[1], "files": digests()}, indent=1) + "\n", encoding="utf-8", newline="\n")
