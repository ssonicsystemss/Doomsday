"""Test izolacji na PRAWDZIWYCH programach codex i claude, z udawanym modelem na 127.0.0.1. Bez kont i kosztow.
Najpierw dowod, ze test umie wykryc wyciek (bez blokady), potem ze z blokada nic nie wycieka."""
import sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
import agents, isolation, proc

OPEN = {"codex": ["exec", "--json", "--skip-git-repo-check", "--ephemeral", "--ignore-user-config", "--sandbox", "danger-full-access"],
        "claude": ["-p", "--output-format", "stream-json", "--verbose", "--no-session-persistence", "--permission-mode", "bypassPermissions"]}
bad = 0
for a in (agents.Codex(), agents.ClaudeCode()):
    leaked, wrote, seen, res = isolation.probe(a, OPEN[a.program])
    print(a.program, a.base(), "| bez blokady: wyciek", leaked, "zapis", wrote, "zapytan", seen)
    if not leaked:
        print("  ", res[0], res[1][-500:], res[2][-500:])
    state, text = a.diagnose()
    print("   z blokada:", state, "|", text)
    bad += (not leaked) + (state != "niezalogowany")          # izolacja OK, brakuje tylko konta
if proc.WINDOWS:                                              # informacyjnie: czy druga warstwa dziala z uprawnieniami administratora
    c = agents.Codex()
    base = ["exec", "--json", "--skip-git-repo-check", "--ephemeral", "--ignore-user-config", "-c", 'windows.sandbox="elevated"',
            "-c", 'default_permissions="dualcore"', "-c", 'permissions.dualcore.filesystem={":root"="deny",":minimal"="read"}',
            "-c", "permissions.dualcore.network.enabled=false", "-c", 'approval_policy="never"']
    leaked, wrote, seen, res = isolation.probe(c, base)
    print("INFO Windows, sandbox administratora: wyciek", leaked, "zapis", wrote, "zapytan", seen, "|", (res[1] + res[2])[-700:])
sys.exit(bad)
