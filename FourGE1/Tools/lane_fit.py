#!/usr/bin/env python3
"""4GE v1 - LANE FIT: fits a lane patch of 4GE v1 to a reference kick (an old 4GE render or any WAV), stage 4 part 2.

usage: lane_fit.py <ref.wav> <out_dir> [--gens N] [--pop P] [--seed S] [--template NAME]
needs: FourGE1 RenderTest built (--render mode), numpy, scipy, soundfile, cma (pip install cma)

The patch = TOK (SINE) + PUNCH (BD) + TAIL (909) + SUB (SINE) + CRACK (NOISE) with their stage-4 chains + KICK PROCESSING.
CMA-ES moves ~50 values in 0..1; every candidate is rendered by RenderTest (one D1 hit, held one beat at 150 BPM) and compared
with the reference on a log-band spectrogram (0-600 ms, 5 ms frames, 40 bands 30 Hz-16 kHz, dB) + the broadband envelope.
Writes best.txt (the settings, RenderTest --render format), best.wav and fit.log. A lane whose level ends at the floor is dropped.
"""
import argparse, os, subprocess, sys, tempfile, shutil
import numpy as np, soundfile as sf
import cma

HERE = os.path.dirname(os.path.abspath(__file__))
RT = os.path.join(HERE, "..", "build", "RenderTest_artefacts", "Release", "RenderTest")
SR = 44100

# (lane, field, lo, hi, log) - lane None = a global id
P = [
    ("TOK", "level", -50, 0, 0), ("TOK", "length", 3, 40, 1), ("TOK", "decay", 2, 40, 1), ("TOK", "pitch_end", 0, 48, 0),
    ("TOK", "pitch_start", 0, 48, 0), ("TOK", "pitch_time", 1, 30, 1),
    ("PUNCH", "level", -50, 0, 0), ("PUNCH", "length", 20, 220, 1), ("PUNCH", "decay", 5, 300, 1), ("PUNCH", "pitch_start", 0, 60, 0),
    ("PUNCH", "pitch_time", 2, 150, 1), ("PUNCH", "pitch_curve", 0, 1, 0), ("PUNCH", "tone", 0, 1, 0), ("PUNCH", "click", 0, 1, 0),
    ("PUNCH", "d1_drive", 0, 36, 0), ("PUNCH", "d1_out", -30, 0, 0), ("PUNCH", "peq_freq", 60, 5000, 1), ("PUNCH", "peq_gain", -12, 12, 0),
    ("TAIL", "level", -50, 0, 0), ("TAIL", "start", 0, 60, 0), ("TAIL", "length", 150, 520, 0), ("TAIL", "decay", 50, 2000, 1),
    ("TAIL", "sustain", 0, 1, 0), ("TAIL", "release", 5, 80, 1), ("TAIL", "pitch_start", 0, 60, 0), ("TAIL", "pitch_time", 5, 250, 1),
    ("TAIL", "pitch_curve", 0, 1, 0), ("TAIL", "tone", 0, 1, 0), ("TAIL", "d1_drive", 0, 42, 0), ("TAIL", "d1_out", -36, 0, 0),
    ("TAIL", "poq_freq", 100, 6000, 1), ("TAIL", "poq_gain", -12, 18, 0), ("TAIL", "poq_q", 0.3, 6, 1), ("TAIL", "poq_low", -12, 12, 0),
    ("TAIL", "poq_high", -12, 12, 0), ("TAIL", "d2_drive", 0, 30, 0), ("TAIL", "d2_mix", 0, 1, 0), ("TAIL", "as_drive", 0, 30, 0),
    ("TAIL", "as_bias", 0, 1, 0),
    ("SUB", "level", -60, 0, 0), ("SUB", "length", 100, 520, 0), ("SUB", "decay", 50, 2000, 1),
    ("CRACK", "level", -60, 0, 0), ("CRACK", "length", 2, 40, 1), ("CRACK", "decay", 2, 40, 1), ("CRACK", "noise_freq", 1000, 15000, 1),
    ("CRACK", "noise_width", 0, 1, 0), ("CRACK", "d1_drive", 0, 36, 0),
    (None, "kp_sat", 0, 1, 0), (None, "kp_cl_ceil", -12, 0, 0), (None, "master_gain", -12, 12, 0),
]
LANES = [("TOK", "SINE", {"sustain": 0, "attack": 0, "release": 3}),
         ("PUNCH", "BD", {"sustain": 0, "attack": 0, "release": 5, "d1_on": 1, "d1_type": 1, "peq_on": 1, "peq_q": 1.0}),
         ("TAIL", "909", {"attack": 0.5, "d1_on": 1, "d1_type": 0, "poq_on": 1, "d2_on": 1, "d2_type": 3, "as_on": 1}),
         ("SUB", "SINE", {"sustain": 0, "attack": 1, "release": 20}),
         ("CRACK", "NOISE", {"sustain": 0, "attack": 0, "release": 2, "noise_type": 0, "d1_on": 1, "d1_type": 1})]
GLOBAL = {"kp_sat_on": 1, "kp_cl_on": 1}


def value(p, u):
    _, _, lo, hi, lg = p
    u = min(1.0, max(0.0, u))
    return float(np.exp(np.log(lo) + u * (np.log(hi) - np.log(lo)))) if lg else lo + u * (hi - lo)


def settings(u):
    vals = {(p[0], p[1]): value(p, x) for p, x in zip(P, u)}
    out = []
    for name, src, fixed in LANES:
        if vals[(name, "level")] <= -48.0 and name != "TAIL":
            continue                                                   # (a lane at the floor is dropped)
        out.append(f"lane {src} {name}")
        for k, v in fixed.items(): out.append(f"{k}={v}")
        for (ln, f), v in vals.items():
            if ln == name: out.append(f"{f}={v:.4f}")
    for k, v in GLOBAL.items(): out.append(f"{k}={v}")
    for (ln, f), v in vals.items():
        if ln is None: out.append(f"{f}={v:.4f}")
    return out


EDGES = np.geomspace(30, 16000, 41)


def features(x):
    if x.ndim > 1: x = x.mean(1)
    n, hop, N = 2048, 220, int(0.6 * SR)
    x = np.pad(x[:N], (n // 2, n))
    win = np.hanning(n)
    frames = np.stack([x[i:i + n] * win for i in range(0, N, hop)])
    S = np.abs(np.fft.rfft(frames, axis=1)) ** 2
    fr = np.fft.rfftfreq(n, 1 / SR)
    B = np.stack([S[:, (fr >= a) & (fr < b)].sum(1) for a, b in zip(EDGES[:-1], EDGES[1:])], 1)
    return 10 * np.log10(B + 1e-10), 10 * np.log10(S.sum(1) + 1e-10)


def distance(ref, cand):
    (Br, Er), (Bc, Ec) = ref, cand
    floor = Br.max() - 70
    br, bc = np.maximum(Br, floor), np.maximum(Bc, floor)
    w = np.ones(len(br)); w[:20] = 2.0                                  # the first 100 ms count double
    spec = (np.abs(br - bc).mean(1) * w).sum() / w.sum()
    ef = Er.max() - 60
    env = (np.abs(np.maximum(Er, ef) - np.maximum(Ec, ef)) * w).sum() / w.sum()
    return spec + ENV_W * env


ENV_W = 0.5


def invert(path):
    """best.txt -> the 0..1 vector (lanes missing from the file = level at its floor)"""
    vals, lane = {}, None
    for l in open(path):
        l = l.strip()
        if not l or l.startswith("#"): continue
        if l.startswith("lane "): lane = l.split()[2]; continue
        k, v = l.split("="); vals[(lane if lane else None, k)] = float(v)
        if k.startswith("kp_") or k == "master_gain": vals[(None, k)] = float(v)
    u = []
    for p in P:
        ln, f, lo, hi, lg = p
        v = vals.get((ln, f), lo)
        u.append((np.log(v) - np.log(lo)) / (np.log(hi) - np.log(lo)) if lg else (v - lo) / (hi - lo))
    return [min(1.0, max(0.0, x)) for x in u]


def render(batch, tmp):
    txt = os.path.join(tmp, "batch.txt")
    with open(txt, "w") as f: f.write("\n===\n".join("\n".join(s) for s in batch))
    od = os.path.join(tmp, "o"); shutil.rmtree(od, ignore_errors=True); os.makedirs(od)
    r = subprocess.run(["xvfb-run", "-a", RT, od, "--render", txt], capture_output=True, text=True)
    if r.returncode != 0: sys.exit("RenderTest failed: " + r.stdout + r.stderr)
    return [sf.read(os.path.join(od, f"out_{i:03d}.wav"))[0] for i in range(len(batch))]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("ref"); ap.add_argument("out")
    ap.add_argument("--init", default=None, help="start from a best.txt (refinement pass)")
    ap.add_argument("--sigma", type=float, default=0.25)
    ap.add_argument("--env", type=float, default=0.5, help="weight of the broadband envelope")
    ap.add_argument("--gens", type=int, default=120); ap.add_argument("--pop", type=int, default=24); ap.add_argument("--seed", type=int, default=1)
    a = ap.parse_args()
    os.makedirs(a.out, exist_ok=True)
    x, sr = sf.read(a.ref); assert sr == SR, "the reference must be 44.1 kHz"
    ref = features(x)
    tmp = tempfile.mkdtemp()
    global ENV_W; ENV_W = a.env
    x0 = [0.5] * len(P) if a.init is None else invert(a.init)
    es = cma.CMAEvolutionStrategy(x0, a.sigma, {"bounds": [0, 1], "popsize": a.pop, "seed": a.seed, "verbose": -9})
    best, bestU, log = 1e9, None, open(os.path.join(a.out, "fit.log"), "w")
    for g in range(a.gens):
        U = es.ask()
        ys = render([settings(u) for u in U], tmp)
        D = [distance(ref, features(y)) for y in ys]
        es.tell(U, D)
        i = int(np.argmin(D))
        if D[i] < best:
            best, bestU = D[i], U[i]
            open(os.path.join(a.out, "best.txt"), "w").write(f"# distance {best:.2f} dB, gen {g}\n" + "\n".join(settings(bestU)) + "\n")
        print(f"gen {g:3d}  best {best:6.2f}  this {D[i]:6.2f}", file=log, flush=True)
    s = settings(bestU)
    y = render([s], tmp)[0]
    sf.write(os.path.join(a.out, "best.wav"), y, SR, subtype="PCM_24")
    print(f"{os.path.basename(a.ref)}: distance {best:.2f} dB")


if __name__ == "__main__":
    main()
