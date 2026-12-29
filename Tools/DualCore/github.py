"""GitHub: odczyt publicznego repo bez logowania, zapis tylko przez oficjalne `gh` (token zostaje w gh)."""
import base64
import hashlib
import json
import posixpath
import re
import threading
import urllib.error
import urllib.parse
import urllib.request
from pathlib import Path

from proc import CallError, Stopped, find_program, run_process

HOSTS = {"api.github.com", "raw.githubusercontent.com"}
RELEASES = {"github.com", "release-assets.githubusercontent.com", "objects.githubusercontent.com"}      # tylko podpisane wydanie
REPO = re.compile(r"^[A-Za-z0-9][A-Za-z0-9-]*/[A-Za-z0-9._-]+$")
BINARY = re.compile(r"\.(png|jpe?g|gif|ico|ttf|otf|wav|mp3|flac|ogg|zip|vst3|exe|dll|pdf|pos|fxp|bin|7z)$", re.I)
MAX_FILE = 400_000


class _NoStrangers(urllib.request.HTTPRedirectHandler):
    def redirect_request(self, req, fp, code, msg, headers, newurl):
        u = urllib.parse.urlparse(newurl)
        if u.scheme != "https" or u.hostname not in HOSTS | RELEASES:
            raise CallError("GitHub przekierował pod nieznany adres. Przerwano.")
        return super().redirect_request(req, fp, code, msg, headers, newurl)


def download(url, limit=8_000_000):
    u = urllib.parse.urlparse(url)
    if u.scheme != "https" or not (u.hostname in HOSTS or u.hostname == "github.com" and "/releases/download/dualcore-latest/" in u.path):
        raise CallError("Niedozwolony adres.")
    try:
        req = urllib.request.Request(url, headers={"User-Agent": "DualCore", "Accept": "application/vnd.github+json" if u.hostname == "api.github.com" else "*/*"})
        with urllib.request.build_opener(_NoStrangers).open(req, timeout=30) as r:
            data = r.read(limit + 1)
    except urllib.error.HTTPError as e:
        raise CallError({404: "Nie znaleziono na GitHubie (repo musi być publiczne).",
                         403: "GitHub ograniczył liczbę zapytań. Spróbuj za godzinę."}.get(e.code, "GitHub odpowiedział błędem %d." % e.code))
    except (OSError, ValueError) as e:
        raise CallError("Brak połączenia z GitHubem: %s" % e)
    if len(data) > limit:
        raise CallError("Plik z GitHuba jest za duży.")
    return data


def clean_path(path):
    """Sciezka wzgledem repo albo None, gdy wychodzi poza repo lub jest niejasna."""
    p = path.strip().strip("`\"'").replace("\\", "/")
    if not p or p.startswith(("/", "~")) or ":" in p or "\0" in p:
        return None
    p = re.sub(r"/\*{1,2}$", "", p)
    if re.search(r"[*?\[\]{}]", p):
        return None
    p = posixpath.normpath(p)
    return None if p == ".." or p.startswith("../") else p


class Repo:
    """Odczyt. Kazda tresc pochodzi z jednego, przypietego commita."""

    def snapshot(self, name, ref):
        name = re.sub(r"^https://github\.com/|\.git$|/$", "", name.strip())
        if not REPO.match(name):
            raise CallError("Podaj repo w postaci właściciel/nazwa, np. ssonicsystemss/Doomsday.")
        q = lambda s: urllib.parse.quote(s, safe="")
        c = json.loads(download("https://api.github.com/repos/%s/commits/%s" % (name, q(ref.strip() or "HEAD"))))
        tree = json.loads(download("https://api.github.com/repos/%s/git/trees/%s?recursive=1" % (name, c["commit"]["tree"]["sha"])))
        if tree.get("truncated"):
            raise CallError("To repo jest za duże dla DUALCORE.")
        paths = {t["path"]: t["size"] for t in tree["tree"] if t["type"] == "blob" and t["mode"] in ("100644", "100755")
                 and not BINARY.search(t["path"]) and t.get("size", 0) <= MAX_FILE}
        # "all" ma tez pliki binarne, duze, dowiazania i foldery: agent nie moze ich nadpisac jako "nowe"
        return {"repo": name, "ref": ref.strip() or "HEAD", "sha": c["sha"], "tree": c["commit"]["tree"]["sha"], "paths": paths,
                "all": {t["path"]: t["mode"] for t in tree["tree"]}}

    def file(self, snap, path):
        if path not in snap["paths"]:
            raise CallError("Tego pliku nie ma w repo: " + path)
        data = download("https://raw.githubusercontent.com/%s/%s/%s" % (snap["repo"], snap["sha"], urllib.parse.quote(path)), MAX_FILE)
        return decode(data, path)


def decode(data, name):
    try:
        if b"\0" in data:
            raise ValueError
        return data.decode("utf-8")
    except ValueError:
        raise CallError("To nie jest plik tekstowy: " + name)


class Writer:
    """Zapis: nowa galaz + commit + szkic PR. Nie potrafi merge, nie rusza istniejacych galezi spoza dualcore/."""

    def __init__(self, exe=None):
        self.fixed = exe

    def _gh(self, args, body, stop, timeout=60):
        exe = self.fixed or find_program("gh")
        if not exe:
            raise CallError("Do pracy nad kodem potrzebny jest program GitHub CLI (https://cli.github.com), potem: gh auth login")
        return run_process(list(exe) + args, body, None, timeout, stop)

    def api(self, method, path, body=None, stop=None, raw=False):
        code, out, err = self._gh(["api", path, "--method", method] + (["--input", "-"] if body is not None else []),
                                  json.dumps(body) if body is not None else "", stop or threading.Event())
        if code != 0:
            raise CallError("GitHub: " + (err or out).strip()[-300:])
        return out if raw else (json.loads(out) if out.strip() else {})

    def secret(self, repo, environment, name, value, stop):
        code, out, err = self._gh(["secret", "set", name, "--env", environment, "--repo", repo], value, stop)
        if code != 0:
            raise CallError("GitHub: " + (err or out).strip()[-300:])

    def ready(self, repo):
        """None albo powod, dla ktorego nie da sie pracowac."""
        try:
            d = self.api("GET", "repos/%s" % repo)
            return None if (d.get("permissions") or {}).get("push") else "Twoje konto GitHub nie ma prawa zapisu do " + repo
        except (CallError, ValueError) as e:
            return str(e)

    def commit(self, repo, branch, parent, files, message, stop, modes=None):
        """files: {sciezka: tekst}. Nowy commit na galezi dualcore/...; zwraca sha."""
        if not re.match(r"^dualcore/(chatgpt|claude)/[a-z0-9-]+$", branch):
            raise CallError("Niedozwolona nazwa gałęzi.")
        base = self.api("GET", "repos/%s/git/commits/%s" % (repo, parent), stop=stop)
        tree = []
        for path, text in files.items():
            blob = self.api("POST", "repos/%s/git/blobs" % repo,
                            {"content": base64.b64encode(text.encode("utf-8")).decode("ascii"), "encoding": "base64"}, stop)
            tree.append({"path": path, "mode": (modes or {}).get(path, "100644"), "type": "blob", "sha": blob["sha"]})
        t = self.api("POST", "repos/%s/git/trees" % repo, {"base_tree": base["tree"]["sha"], "tree": tree}, stop)
        return self.api("POST", "repos/%s/git/commits" % repo, {"message": message, "tree": t["sha"], "parents": [parent]}, stop)["sha"]

    def push(self, repo, branch, sha, new, stop):
        if new:
            self.api("POST", "repos/%s/git/refs" % repo, {"ref": "refs/heads/" + branch, "sha": sha}, stop)
        else:
            self.api("PATCH", "repos/%s/git/refs/heads/%s" % (repo, branch), {"sha": sha, "force": False}, stop)

    def unsafe_builds(self, snap, stop, trusted=None):
        """Powod, dla ktorego testy na galezi bylyby niebezpieczne, albo None.

        Budowanie uruchamia kod napisany przez agenta, wiec KAZDY plik automatyki w repo musi byc co do bajtu tym,
        ktory przeszedl review (workflows.json). Nowy, zmieniony lub usuniety plik = blokada, bez zgadywania po tresci."""
        trusted = trusted or json.loads(Path(__file__).with_name("workflows.json").read_text(encoding="utf-8"))
        if snap["repo"].lower() != trusted["repo"].lower():
            return "automatyka tego repo nie była sprawdzana."
        found = {p for p, mode in snap["all"].items() if p.lower().startswith(".github/") and mode != "040000"}
        for path in sorted(found ^ set(trusted["files"])):
            return ("nieznany plik " if path in found else "brakuje pliku ") + path
        for path, digest in trusted["files"].items():
            if stop.is_set():
                raise Stopped()
            data = download("https://raw.githubusercontent.com/%s/%s/%s" % (snap["repo"], snap["sha"], path))
            if hashlib.sha256(data).hexdigest() != digest:
                return "niesprawdzona wersja " + path
        return None

    def draft_pr(self, repo, branch, base, title, body, stop):
        d = self.api("POST", "repos/%s/pulls" % repo, {"title": title, "head": branch, "base": base, "body": body, "draft": True}, stop)
        return d["number"], d["html_url"]

    def checks(self, repo, sha, stop):
        """('brak' | 'trwa' | 'ok' | 'blad', opis, id nieudanego zadania)."""
        runs = self.api("GET", "repos/%s/commits/%s/check-runs?per_page=100" % (repo, sha), stop=stop).get("check_runs", [])
        if not runs:
            return "brak", "", None
        if any(r["status"] != "completed" for r in runs):
            return "trwa", "", None
        bad = [r for r in runs if r["conclusion"] not in ("success", "skipped", "neutral")]
        if bad:
            return "blad", ", ".join(r["name"] for r in bad), bad[0]["id"]
        good = [r["name"] for r in runs if r["conclusion"] == "success"]
        return ("ok", ", ".join(good), None) if good else ("brak", "", None)      # same pominiete to nie zaliczone

    def log(self, repo, job, stop):
        try:
            return self.api("GET", "repos/%s/actions/jobs/%d/logs" % (repo, job), stop=stop, raw=True)[-6000:]
        except CallError:
            return ""
