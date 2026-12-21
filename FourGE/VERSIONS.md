# 4GE v1 – VERSIONS + MORPH (2026-12-21)

Spec V2 14 (VARIATION SYSTEM without a randomizer: "every change predictable and controllable"): 14.1 VERSIONS + 14.6 MORPH.
SCULPT / MUTATE / VARIATION / HUMANIZE (14.2–14.5) are one line each in the spec → to be designed with the owner first.

## VERSIONS
- Up to 8 slots A..H inside the project (and the preset): state child `VERSIONS { current ; VERSION slot name { PARAMS ; LANES ;
  MODS ; MACROS ; CTRLS ; CURVES } }` (`Presets/Versions.h`). PARAMS keeps only values that differ from the default.
- STORE = the kick now → slot. RECALL = slot → the kick (one undo step: params through `patch::setParam` with the undo manager,
  the children replaced with undo). Samples are NOT in a version (a version knows which lane plays a sample, not the audio).
- Not in a version: the MORPH controls (`vs_*`) and the local BPM. NEW KICK clears all versions (undoable).
- GUI: header tab VERSIONS → `GUI/VersionPanel.h` call-out (STORE / click = RECALL / double-click = rename / X); the tab lights up when
  versions exist and shows "MORPH n %" when MORPH is on.

## MORPH
- Params `vs_morph_on`, `vs_morph_a` / `vs_morph_b` (A..H), `vs_morph` 0..1 (automatable).
- `DSP/Mod/Morph.h` `MorphBank` (normalised values of every stored version, published like the mod set) → `apply()` in
  `processBlock` replaces the knob frame: knobs linear in their normalised range, switches / lists jump at 50 %, a lane that exists
  in one version only keeps that version's settings and fades by its VOLUME. The position glides ~20 ms per block.
- The modulation (LFO / macros / control lanes) of the current kick runs on top. The knobs keep showing the current kick;
  APPLY writes the blend into the knobs (+ the lanes' names from the closer version) and turns MORPH off. The KICK PREVIEW plays the blend.
- An empty slot = MORPH does nothing.

## Tests / demo
RenderTest "VERSIONS:" + "MORPH:"; snapshot `gui_versions.png`; demo `00p_MORPH_A_TO_B` (16 kicks, NEW KICK → GRIT / SCREAM / TAIL macros up).
