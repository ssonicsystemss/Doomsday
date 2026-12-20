# 4GE v1 — DISTORTION MODULE (owner spec 2026-12-20)

The owner's spec "4GE — DISTORTION MODULE" (pasted 2026-12-20). What it asks for:

- a multi-stage system (never one DRIVE knob), the same DSP in every AUDIO LANE and in the GLOBAL KICK PROCESSING chain (independent);
- 3 serial stages, each with ENABLE (off = bypassed), TYPE, INPUT, DRIVE, MIX, OUTPUT, SYMMETRY, BIAS (SYMMETRY and BIAS separate);
- 13 algorithms: CLASSIC (HARD CLIP, SOFT CLIP, TUBE, DIODE, OVERDRIVE), WAVESHAPING (ASYMMETRIC, FOLDBACK, RECTIFY, SINE FOLD, CUSTOM),
  DIGITAL (BITCRUSH, DOWNSAMPLE, DIGITAL CRUSH); V1 priority = the first 9 + CUSTOM, V2 = the rest (all 13 are built);
- PRE FILTER and POST FILTER per stage (HP / LP / cutoff / resonance) - never an automatic low cut, the full EQ stays its own module;
- CUSTOM WAVESHAPER editor: add / move / delete points, curvature, reset, ready curves, SYMMETRIC / ASYMMETRIC, transfer curve + in / out wave;
  the curve is the DSP, not a picture;
- OVERSAMPLING OFF / 2x / 4x (default) / 8x, DC BLOCKER, optional AUTO GAIN (never replacing INPUT / OUTPUT);
- every important knob automatable (stable IDs, a type change never shifts IDs) + LFO;
- global order EQ -> DISTORTION -> SATURATION -> CLIPPER; TAPE belongs to SATURATION; not locked to a genre.

## How it is built

| What | Where |
|---|---|
| parameters `l<n>_ds_*` (32 lanes) + `kd_*` (kick): `_os`, `_dc`, `_auto`, `_s1.._s3_{on,type,in,drive,mix,out,sym,bias,char,pre_hp,pre_lp,pre_res,post_hp,post_lp,post_res}` | `Source/Core/Params.h` `G4_DMOD`, helpers `g4::dist::stage / param / onParam` |
| the module's ON = the old row toggle `l<n>_d1_on` / `kp_d_on`; `d1_type/drive/mix/out`, `kp_d_type/drive/mix/out` retired (old states -> STAGE 1) | `Presets/DistState.h migrate` |
| DSP: stages, curves, SVF pre / post filters, DC blocker (only where the stage can make DC), sample-and-hold, AUTO GAIN, half-band polyphase 2x for 8x / 2x / OFF, 5 ms smoothing of gains / bias / filter freqs, curve tables (no pow / tanh per sample) | `Source/DSP/Proc/Distortion.h` |
| the engine runs at 4x the host: 4x = as is (no latency), 8x = a local 2x up / down, 2x / OFF = the stage runs at 1/2 / 1/4 of the engine rate | same |
| CUSTOM curves: state child `CURVES { CURVE target="l3_ds_s2" points sym }`, published to the audio thread like the LFO set; go with undo / duplicate / lane presets | `Presets/DistState.h`, `G4Processor::curves / setCurve` |
| editor (popup): module ON / OVERSAMPLING / DC / AUTO GAIN, STAGE tabs, 13 knobs, transfer curve + wave, CUSTOM drawing | `Source/GUI/DistEditor.h`; opened by EDIT DISTORTION (lane FX) and the KICK PROCESSING card |

Tests (`Tests/RenderTest.cpp`, "DIST:"): every algorithm sounds and differs, CHARACTER works; every control of a lane module and the KICK
module changes the sound; stage off = bypass (-340 dB), MIX 0 = clean; SYMMETRY / BIAS = 2nd harmonic; DC blocker; pre HP keeps the sub
out; aliasing OFF -23 / 2x -42 / 4x -52 / 8x -54 dB; AUTO GAIN 3.8 -> 0 dB; 32 lanes x 3 stages x 8x = 0.7 of real time (one core of the
test machine); CUSTOM INVERT = the inverted lane (-141 dB), undo / duplicate / lane preset; old projects; OUTPUT jump smoothed.
