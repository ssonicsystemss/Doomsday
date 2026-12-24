"""Automatyczne aktualizacje z glownej galezi Doomsday (czyli tylko z tego, co wlasciciel zaakceptowal).

Kolejnosc: numer wersji -> pobranie wszystkich plikow z jednego commita -> sumy SHA-256 -> kompilacja probna ->
kopia zapasowa -> podmiana. start.py wraca do kopii, jesli nowa wersja sie nie uruchomi.
"""
import hashlib
import json
import os
import shutil
from pathlib import Path

from github import clean_path, download
from proc import CallError

HERE = Path(__file__).resolve().parent
SOURCE = "ssonicsystemss/Doomsday"
FOLDER = "Tools/DualCore"
MANIFEST = "version.json"


def number(v):
    return tuple(int(x) for x in str(v).split("."))


def current(root=HERE):
    return json.loads((root / MANIFEST).read_text(encoding="utf-8"))["version"]


def developer_copy(root=HERE):
    return any((p / ".git").exists() for p in [root, *root.parents])


def fetch(sha, name):
    return download("https://raw.githubusercontent.com/%s/%s/%s/%s" % (SOURCE, sha, FOLDER, name))


def latest_sha():
    return json.loads(download("https://api.github.com/repos/%s/commits/main" % SOURCE))["sha"]


def update(root=HERE, fetch=fetch, latest=latest_sha):
    """Numer zainstalowanej nowej wersji albo None. Przy kazdym bledzie obecna wersja zostaje nietknieta."""
    root = Path(root)
    if developer_copy(root):
        return None
    try:
        sha = latest()
        manifest = json.loads(fetch(sha, MANIFEST))
        version, files = manifest["version"], manifest["files"]
        skip = root / ".pomin"
        if number(version) <= number(current(root)) or (skip.exists() and skip.read_text() == version):
            return None
        data = {}
        for name, digest in files.items():
            if clean_path(name) != name or "/" in name:
                raise CallError("Zła nazwa pliku w aktualizacji.")
            data[name] = fetch(sha, name)
            if hashlib.sha256(data[name]).hexdigest() != digest:
                raise CallError("Plik aktualizacji jest uszkodzony: " + name)
            if name.endswith(".py"):
                compile(data[name], name, "exec")
        if not {"start.py", "dualcore.py", "updater.py"} <= set(files):
            raise CallError("Aktualizacja jest niepełna.")
        data[MANIFEST] = json.dumps(manifest, indent=1).encode()
        backup, part = root / ".poprzednia", root / ".nowa"
        shutil.rmtree(backup, ignore_errors=True)
        shutil.rmtree(part, ignore_errors=True)
        backup.mkdir()
        part.mkdir()
        for name, blob in data.items():
            (part / name).write_bytes(blob)
            if (root / name).exists():
                shutil.copy2(root / name, backup / name)
        (root / ".proba").write_text(version)               # start.py: ta wersja jest jeszcze niesprawdzona
        try:
            for name in data:
                os.replace(part / name, root / name)
        except OSError:
            rollback(root)
            raise
        shutil.rmtree(part, ignore_errors=True)
        return version
    except (CallError, OSError, ValueError, KeyError, TypeError, SyntaxError):
        return None


def rollback(root=HERE):
    root = Path(root)
    for f in (root / ".poprzednia").glob("*"):
        shutil.copy2(f, root / f.name)


def confirm(root=HERE):
    """Okno dziala: nowa wersja jest dobra."""
    (Path(root) / ".proba").unlink(missing_ok=True)
