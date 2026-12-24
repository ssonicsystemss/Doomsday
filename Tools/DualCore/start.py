"""Start programu. Jesli swiezo zainstalowana wersja nie ruszy, przywraca poprzednia i ja pomija."""
import shutil
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent


def recover(root=HERE):
    """Wolane na starcie. .proba zostala z poprzedniego razu = nowa wersja nie doszla do dzialajacego okna."""
    trial, tried = root / ".proba", root / ".proba-start"
    if not trial.exists():
        tried.unlink(missing_ok=True)
        return False
    if not tried.exists():
        tried.write_text("1")                               # pierwszy start nowej wersji
        return False
    return restore(root)


def restore(root):
    trial = root / ".proba"
    if not trial.exists() or not (root / ".poprzednia").is_dir():
        return False
    (root / ".pomin").write_text(trial.read_text())
    for f in (root / ".poprzednia").iterdir():
        shutil.copy2(f, root / f.name)
    trial.unlink(missing_ok=True)
    (root / ".proba-start").unlink(missing_ok=True)
    return True


if __name__ == "__main__":
    recover()
    sys.path.insert(0, str(HERE))
    try:
        import dualcore
        dualcore.main()
    except Exception:
        if not restore(HERE):
            raise
        subprocess.Popen([sys.executable, str(HERE / "start.py")] + sys.argv[1:])
