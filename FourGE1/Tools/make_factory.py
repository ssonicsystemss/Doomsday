#!/usr/bin/env python3
"""4GE v1 - writes Source/Presets/FactoryKicksData.inc from lane_fit.py results.
usage: make_factory.py "<NAME>|<old preset name>|<fit_dir>/best.txt" ...
Also: --ab <ref.wav> <new.wav> <out.wav> = old, new, old, new (one beat apart at 150 BPM) for listening."""
import sys, os
import numpy as np, soundfile as sf

if sys.argv[1] == "--ab":
    a, sr = sf.read(sys.argv[2]); b, _ = sf.read(sys.argv[3])
    beat = int(0.8 * sr)                                                   # two beats per hit: enough to hear the tail
    def hit(x): x = x if x.ndim > 1 else np.stack([x, x], 1); y = np.zeros((beat, 2)); y[:min(beat, len(x))] = x[:beat]; return y
    out = np.concatenate([hit(a), hit(b), hit(a), hit(b)])
    sf.write(sys.argv[4], out / max(1.0, np.abs(out).max() / 0.98), sr, subtype="PCM_24")
    sys.exit(0)

out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Source", "Presets", "FactoryKicksData.inc")
rows = []
for arg in sys.argv[1:]:
    name, frm, path = arg.split("|")
    lines = [l.strip() for l in open(path) if l.strip() and not l.startswith("#")]
    dist = [l for l in open(path) if l.startswith("# distance")]
    body = "\\n".join(lines)
    rows.append(f'// {name} <- old 4GE "{frm}" {dist[0][2:].strip() if dist else ""}\n{{ "{name}", "{frm}", "{body}\\n" }},')
open(out, "w").write("\n".join(rows) + "\n")
print("wrote", out, len(rows), "kicks")
