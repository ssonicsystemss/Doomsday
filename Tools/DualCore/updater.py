"""Automatyczne aktualizacje z glownej galezi Doomsday (czyli tylko z tego, co wlasciciel zaakceptowal).

Kolejnosc: numer wersji -> pobranie wszystkich plikow z jednego commita -> sumy SHA-256 -> kompilacja probna ->
kopia zapasowa -> podmiana. start.py wraca do kopii, jesli nowa wersja sie nie uruchomi.
"""
import hashlib
import json
import os
import re
import shutil
from pathlib import Path

import start
from github import download
from proc import CallError

HERE = Path(__file__).resolve().parent
SOURCE = "ssonicsystemss/Doomsday"
FOLDER = "Tools/DualCore"
MANIFEST = "version.json"
NAME = re.compile(r"^([a-z_]+\.py|START_DUALCORE\.bat|README\.md|workflows\.json)$")


def number(v):
    return tuple(int(x) for x in str(v).split("."))


def current(root=HERE):
    return json.loads((root / MANIFEST).read_text(encoding="utf-8"))["version"]


def developer_copy(root=HERE):
    return any((p / ".git").exists() for p in [root, *root.parents])


def fetch(sha, name):
    return download("https://raw.githubusercontent.com/%s/%s/%s/%s" % (SOURCE, sha, FOLDER, name))


def latest_sha():
    """Commit z main, ale tylko gdy ostatnia zmiana DUALCORE weszla przez zlaczony PR. Bezposredni push sie nie zainstaluje."""
    api = "https://api.github.com/repos/%s/" % SOURCE
    head = json.loads(download(api + "commits/main"))["sha"]
    last = json.loads(download(api + "commits?sha=%s&path=%s&per_page=1" % (head, FOLDER)))
    pulls = json.loads(download(api + "commits/%s/pulls" % last[0]["sha"])) if last else []
    if not any(p.get("merged_at") and p["base"]["ref"] == "main" and p["base"]["repo"]["full_name"] == SOURCE for p in pulls):
        raise CallError("Ostatnia zmiana DUALCORE nie przeszła przez PR.")
    return head


def update(root=HERE, fetch=fetch, latest=latest_sha):
    """Numer zainstalowanej nowej wersji albo None. Przy kazdym bledzie obecna wersja zostaje nietknieta."""
    root = Path(root)
    if developer_copy(root) or (root / ".proba").exists() or root.is_symlink():
        return None                                         # .proba: poprzednia aktualizacja jest jeszcze w trakcie proby
    try:
        sha = latest()
        manifest = json.loads(fetch(sha, MANIFEST))
        version, files = manifest["version"], manifest["files"]
        skip = root / ".pomin"
        if number(version) <= number(current(root)) or (skip.exists() and skip.read_text() == version):
            return None
        data = {}
        for name, digest in files.items():
            if not NAME.match(name) or (root / name).is_symlink():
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
        (root / ".dodane").write_text("\n".join(n for n in data if not (root / n).exists()), encoding="utf-8")
        (root / ".proba").write_text(version)               # start.py: ta wersja jest jeszcze niesprawdzona
        try:
            for name in data:
                os.replace(part / name, root / name)
        except OSError:
            start.put_back(root)
            (root / ".proba").unlink(missing_ok=True)
            raise
        shutil.rmtree(part, ignore_errors=True)
        return version
    except (CallError, OSError, ValueError, KeyError, TypeError, IndexError, SyntaxError):
        return None


def confirm(root=HERE):
    """Okno dziala: nowa wersja jest dobra."""
    for n in (".proba", ".proba-start", ".dodane"):
        (Path(root) / n).unlink(missing_ok=True)
