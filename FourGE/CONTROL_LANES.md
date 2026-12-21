# 4GE v1 – CONTROL LANES / RISE (2026-12-21)

Spec V2 4 ("CONTROL LANE": no sound, steers parameters of other lanes) + 5.2 (RISE 1/4 @ 75 % = 300 .. 400 ms at 150 BPM) +
5.3 (NOTE OFF) + 13 (RISE SYSTEM: ENABLE / START / LENGTH / CURVE / AMOUNT / BPM GRID / TAIL SYNC, can act as a control lane).
Old FourGE `TAIL_RISE.md` rule kept: the BPM grid, never the MIDI note length (NOTE mode is an explicit choice).

## What it is
A lane of kind CONTROL (`l<n>_kind` = 2). The engine never renders it. After every kick it gives a value 0..1
(`dsp::mod::controlValue`, `DSP/Mod/Lfo.h`):

- the window = the lane's own timing (`timing::window`): FREE START..START+LENGTH, BPM grid from SYNC START %, NOTE START..note-off,
  LANE = another lane's window (TAIL SYNC);
- 0 before the window; rises along CURVE (`l<n>_ctl_curve` LINEAR / EXP x^2.5 / LOG / S) to 1 at the END
  (NOTE: the rise takes LENGTH ms, the note-off is the END, open while the key is down);
- after the END (`l<n>_ctl_end`): HOLD / RELEASE (linear back over the lane's RELEASE) / DROP;
- times AMOUNT (`l<n>_ctl_amount`, automatable, macro / LFO can move it);
- 0 when the lane is OFF or MUTED.

## Targets
State child `CTRLS { ASSIGN lane target min max amount invert on }` (`Presets/Controls.h`), the same row format as a macro
assignment without curve. In the Runner the offsets are added after the macros, from the knob's base value:
`offset = amount * value * (MAX (or MIN with INV) - base)` in normalised space, several rows on one knob add up, then clamp.
Float params only, never the control lane's own knobs, never switches / lists. A missing target is skipped, never redirected.
Delete / duplicate a lane takes its rows along (as the source and as the target). Undo for every change.

## GUI
ADD LANE → CONTROL (RISE) (new = BPM 1/4 @ 75 %, name RISE n); the lane row draws the value curve, its bar = AMOUNT;
the dock (`GUI/ControlPanel.h`): SYNC / grid / lane, CURVE, END, knobs AMOUNT / START / LEN or RISE / SYNC % / REL,
the curve, TARGETS list + ADD TARGET (the macro editor's knob menu `MacroEditor::paramMenu`). Knob right-click →
Assign to control lane (+ New control lane); a CTL badge at the knob's top right.

## Tests / demo
RenderTest "CONTROL:" x6 (FREE, BPM 150 / 120, END + CURVE, NOTE + LANE, off cases + block size, state / undo / lanes);
snapshot `gui_control.png`; demos `00n_RISE_TAIL_DRIVE`, `00o_RISE_TAIL_TUNE_SYNC`.
