"""Dla agentow: python release.py 2.0.1  -> zapisuje version.json (numer + sumy SHA-256). Aktualizacja rusza po merge do main."""
import hashlib
import json
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
FILES = sorted(p.name for p in HERE.iterdir() if p.suffix in (".py", ".bat", ".md") and p.name != "release.py")


def digests():
    return {n: hashlib.sha256((HERE / n).read_bytes()).hexdigest() for n in FILES}


if __name__ == "__main__":
    (HERE / "version.json").write_text(json.dumps({"version": sys.argv[1], "files": digests()}, indent=1) + "\n", encoding="utf-8", newline="\n")
