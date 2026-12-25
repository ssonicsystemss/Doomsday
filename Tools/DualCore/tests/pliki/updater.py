"""Automatyczne aktualizacje z podpisanych wydan. Podpis powstaje na GitHubie dopiero po zatwierdzeniu przez wlasciciela.

Kolejnosc: podpis -> numer wersji -> pobranie wszystkich plikow z jednego commita -> sumy SHA-256 -> kompilacja probna ->
kopia zapasowa -> podmiana. start.py wraca do kopii, jesli nowa wersja sie nie uruchomi.
"""
import hashlib
import json
import os
import re
import shutil
import threading
from pathlib import Path

import signing
import start
from github import download
from proc import CallError

HERE = Path(__file__).resolve().parent
SOURCE = "ssonicsystemss/Doomsday"
FOLDER = "Tools/DualCore"
MANIFEST = "version.json"
KEY_FILE = "klucz-aktualizacji.json"
NAME = re.compile(r"^([a-z_]+\.py|START_DUALCORE\.bat|README\.md|workflows\.json|logo\.png|ikona\.ico)$")


def number(v):
    return tuple(int(x) for x in str(v).split("."))


def current(root=HERE):
    return json.loads((root / MANIFEST).read_text(encoding="utf-8"))["version"]


def developer_copy(root=HERE):
    return any((p / ".git").exists() for p in [root, *root.parents])


def fetch(sha, name):
    return download("https://raw.githubusercontent.com/%s/%s/%s/%s" % (SOURCE, sha, FOLDER, name))


def release():
    return download("https://github.com/%s/releases/download/dualcore-latest/dualcore-release.json" % SOURCE, 200_000)


def public_key(store_root):
    try:
        return int(json.loads((Path(store_root) / KEY_FILE).read_text(encoding="utf-8"))["n"], 16)
    except (OSError, ValueError, KeyError, TypeError):
        return None


def verified(blob, n):
    """Tresc wydania, ale tylko z poprawnym podpisem kluczem z tego komputera."""
    d = json.loads(blob)
    data = d["data"].encode("utf-8")
    if not signing.verify(data, bytes.fromhex(d["signature"]), n):
        raise CallError("Podpis aktualizacji się nie zgadza.")
    m = json.loads(data)
    if not re.match(r"^[0-9a-f]{40}$", m["commit"]):
        raise CallError("Zły commit w aktualizacji.")
    return m


def gate_problem(writer, repo, owner, stop):
    """None, gdy srodowisko naprawde wymaga zatwierdzenia wlasciciela, nie da sie go ominac i dziala tylko dla main."""
    env = "repos/%s/environments/dualcore-release" % repo
    d = writer.api("GET", env, stop=stop)
    people = [r["reviewer"]["id"] for rule in d.get("protection_rules", []) if rule.get("type") == "required_reviewers" for r in rule["reviewers"]]
    if people != [owner]:
        return "GitHub nie zapisał wymaganego zatwierdzania przez Ciebie."
    if (d.get("deployment_branch_policy") or {}).get("custom_branch_policies") is not True:
        return "GitHub nie ograniczył podpisywania do głównej gałęzi."
    rules = writer.api("GET", env + "/deployment-branch-policies", stop=stop).get("branch_policies", [])
    if [(r["name"], r.get("type", "branch")) for r in rules] != [("main", "branch")]:
        return "GitHub nie ograniczył podpisywania do głównej gałęzi."
    if d.get("can_admins_bypass") is not False:
        return ("administrator może ominąć zatwierdzanie. Otwórz github.com/%s/settings/environments, wybierz dualcore-release, odznacz "
                "„Allow administrators to bypass configured protection rules”, zapisz i kliknij jeszcze raz." % repo)
    return None


def enable(store_root, writer, repo=SOURCE):
    """Jednorazowo, po kliknieciu wlasciciela: nowy klucz, chronione srodowisko na GitHubie, klucz prywatny tylko tam."""
    stop = threading.Event()
    me = writer.api("GET", "user", stop=stop)["id"]
    env = "repos/%s/environments/dualcore-release" % repo
    writer.api("PUT", env, {"wait_timer": 0, "prevent_self_review": False, "reviewers": [{"type": "User", "id": me}],
                            "deployment_branch_policy": {"protected_branches": False, "custom_branch_policies": True}}, stop)
    rules = writer.api("GET", env + "/deployment-branch-policies", stop=stop).get("branch_policies", [])
    if [r["name"] for r in rules] != ["main"]:
        for r in rules:
            writer.api("DELETE", "%s/deployment-branch-policies/%d" % (env, r["id"]), stop=stop)
        writer.api("POST", env + "/deployment-branch-policies", {"name": "main", "type": "branch"}, stop)
    problem = gate_problem(writer, repo, me, stop)
    if problem:                                # nie wierzymy, ze zapis sie udal: czytamy, co GitHub naprawde ma
        raise CallError("Nie włączam aktualizacji: " + problem)
    n, d = signing.new_key()
    writer.secret(repo, "dualcore-release", "DUALCORE_KEY", json.dumps({"n": "%x" % n, "d": "%x" % d}), stop)
    tmp = Path(store_root) / (KEY_FILE + ".tmp")
    tmp.write_text(json.dumps({"n": "%x" % n}), encoding="utf-8")
    os.replace(tmp, Path(store_root) / KEY_FILE)


def update(key, root=HERE, fetch=fetch, release=release):
    """Numer zainstalowanej nowej wersji albo None. Przy kazdym bledzie obecna wersja zostaje nietknieta."""
    root = Path(root)
    if key is None or developer_copy(root) or (root / ".proba").exists() or root.is_symlink():
        return None                                         # .proba: poprzednia aktualizacja jest jeszcze w trakcie proby
    try:
        manifest = verified(release(), key)
        sha, version, files = manifest["commit"], manifest["version"], manifest["files"]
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
