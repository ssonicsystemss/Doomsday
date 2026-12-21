#pragma once
// =====================================================================
//  4GE v1.0 - PARAMETER REGISTRY (CORE ENGINE, spec V2 17)
//  ONE X-macro table -> the APVTS layout, the enum P:: the DSP reads (no string lookups on the audio thread) and the frozen ID list
//  (Tests/param_ids.txt). RULES: the order = the FL automation index -> APPEND ONLY, an ID never changes (owner 2026-12-20: "32 stałe
//  zestawy parametrów LANE, stabilne identyfikatory, dodawanie i usuwanie warstw nie może przesuwać automatyzacji").
// =====================================================================
#include <juce_core/juce_core.h>
#include <array>
#include <cstdint>

namespace g4
{
    enum class Kind : uint8_t { Float, Bool, Choice };
    enum class Unit : uint8_t { None, Hz, Ms, Db, Pct, Semi, Cents, Deg, Bip, Sgn };   // Sgn = signed % (-100 .. +100)
    enum Flags : uint32_t
    {
        FNone   = 0,
        FMod    = 1u << 0,      // a modulation / macro target
        FSmooth = 1u << 1,      // smoothed by the DSP (gains / pans)
        FNoAuto = 1u << 2       // not automatable in the DAW (structure: a slot's KIND)
    };

    namespace Choices      // indices are saved - APPEND ONLY
    {
        const juce::StringArray& laneKinds();     // EMPTY / AUDIO / CONTROL
        const juce::StringArray& sources();       // SINE / 909 / BD / HYBRID / NOISE / SAMPLE (spec V2 6.1)
        const juce::StringArray& pitchModes();    // FOLLOW MIDI / CONSTANT KEY
        const juce::StringArray& notes();         // C0 .. B5
        const juce::StringArray& syncModes();     // FREE / BPM / NOTE / LANE (spec V2 5.1)
        const juce::StringArray& syncDivs();      // 1/16 .. 1 BAR (spec V2 5.2)
        const juce::StringArray& laneRefs();      // LANE 1 .. LANE 32
        const juce::StringArray& hybridSrcs();    // (retired with HYBRID: l<n>_hyb_* stay registered, unused)
        const juce::StringArray& noiseTypes();    // WHITE / PINK
        const juce::StringArray& pitchShapes();   // FALL / S-CURVE / SLOW START / TWO STAGE (spec V2 6.2)
        const juce::StringArray& pitchSyncs();    // FREE / LANE LENGTH / 1/16 .. 1/2 (spec V2 6.2 "synchronizacja")
        const juce::StringArray& distTypes();     // SOFT / HARD / SATURATION / WAVESHAPE / DRIVE (spec V2 7.3)
        const juce::StringArray& busModes();      // DRIVE / DRY (retired with the DRIVE ENGINE: l<n>_bus / dv_* stay registered, unused)
        const juce::StringArray& driveTypes();    // TUBE / SOFT / HARD / FUZZ / FOLD
        const juce::StringArray& clipTypes();     // HARD / SOFT / FOLD
        const juce::StringArray& distAlgos();     // the 13 DISTORTION algorithms (owner spec FourGE/DISTORTION_MODULE.md 3)
        const juce::StringArray& osModes();       // OFF / 2x / 4x / 8x
        const juce::StringArray& satTypes();      // TAPE / TUBE / TRANSFORMER / SOFT
        const juce::StringArray& spacePos();      // PRE / POST
        const juce::StringArray& ctlCurves();     // LINEAR / EXPONENTIAL / LOGARITHMIC / S-CURVE (CONTROL lane rise)
        const juce::StringArray& ctlEnds();       // HOLD / RELEASE / DROP (CONTROL lane after its END)
        const juce::StringArray& versionSlots();  // A .. H
        const juce::StringArray& none();
    }
    inline constexpr int noteBase = 12;           // notes() index 0 = MIDI 12 (C0)

    //  F (enum, id, name, unit, min, max, default, skewCentre (0 = linear), flags)   B (enum, id, name, default, flags)   C (enum, id, name, choices, default, flags)
#define G4_PARAMS(F, B, C) \
    F (masterGain,  "master_gain",   "Master",               Unit::Db,  -60.f,  12.f,  0.f,  0.f, FSmooth) \
    B (masterClip,  "master_clip",   "Master Safety Clip",   true, FNone) \
    F (velocity,    "velocity",      "Velocity Sensitivity", Unit::Pct,   0.f,   1.f,  0.f,  0.f, FNone) \
    F (tempoLocal,  "tempo_local",   "Local BPM",            Unit::None, 60.f, 300.f, 150.f, 0.f, FNone) \
    G4_LANE (F, B, C, 1)  G4_LANE (F, B, C, 2)  G4_LANE (F, B, C, 3)  G4_LANE (F, B, C, 4)  G4_LANE (F, B, C, 5)  G4_LANE (F, B, C, 6)  G4_LANE (F, B, C, 7)  G4_LANE (F, B, C, 8) \
    G4_LANE (F, B, C, 9)  G4_LANE (F, B, C, 10) G4_LANE (F, B, C, 11) G4_LANE (F, B, C, 12) G4_LANE (F, B, C, 13) G4_LANE (F, B, C, 14) G4_LANE (F, B, C, 15) G4_LANE (F, B, C, 16) \
    G4_LANE (F, B, C, 17) G4_LANE (F, B, C, 18) G4_LANE (F, B, C, 19) G4_LANE (F, B, C, 20) G4_LANE (F, B, C, 21) G4_LANE (F, B, C, 22) G4_LANE (F, B, C, 23) G4_LANE (F, B, C, 24) \
    G4_LANE (F, B, C, 25) G4_LANE (F, B, C, 26) G4_LANE (F, B, C, 27) G4_LANE (F, B, C, 28) G4_LANE (F, B, C, 29) G4_LANE (F, B, C, 30) G4_LANE (F, B, C, 31) G4_LANE (F, B, C, 32) \
    G4_SRC (F, B, C, 1)  G4_SRC (F, B, C, 2)  G4_SRC (F, B, C, 3)  G4_SRC (F, B, C, 4)  G4_SRC (F, B, C, 5)  G4_SRC (F, B, C, 6)  G4_SRC (F, B, C, 7)  G4_SRC (F, B, C, 8) \
    G4_SRC (F, B, C, 9)  G4_SRC (F, B, C, 10) G4_SRC (F, B, C, 11) G4_SRC (F, B, C, 12) G4_SRC (F, B, C, 13) G4_SRC (F, B, C, 14) G4_SRC (F, B, C, 15) G4_SRC (F, B, C, 16) \
    G4_SRC (F, B, C, 17) G4_SRC (F, B, C, 18) G4_SRC (F, B, C, 19) G4_SRC (F, B, C, 20) G4_SRC (F, B, C, 21) G4_SRC (F, B, C, 22) G4_SRC (F, B, C, 23) G4_SRC (F, B, C, 24) \
    G4_SRC (F, B, C, 25) G4_SRC (F, B, C, 26) G4_SRC (F, B, C, 27) G4_SRC (F, B, C, 28) G4_SRC (F, B, C, 29) G4_SRC (F, B, C, 30) G4_SRC (F, B, C, 31) G4_SRC (F, B, C, 32) \
    G4_PROC (F, B, C, 1) G4_PROC (F, B, C, 2) G4_PROC (F, B, C, 3) G4_PROC (F, B, C, 4) G4_PROC (F, B, C, 5) G4_PROC (F, B, C, 6) G4_PROC (F, B, C, 7) G4_PROC (F, B, C, 8) \
    G4_PROC (F, B, C, 9) G4_PROC (F, B, C, 10) G4_PROC (F, B, C, 11) G4_PROC (F, B, C, 12) G4_PROC (F, B, C, 13) G4_PROC (F, B, C, 14) G4_PROC (F, B, C, 15) G4_PROC (F, B, C, 16) \
    G4_PROC (F, B, C, 17) G4_PROC (F, B, C, 18) G4_PROC (F, B, C, 19) G4_PROC (F, B, C, 20) G4_PROC (F, B, C, 21) G4_PROC (F, B, C, 22) G4_PROC (F, B, C, 23) G4_PROC (F, B, C, 24) \
    G4_PROC (F, B, C, 25) G4_PROC (F, B, C, 26) G4_PROC (F, B, C, 27) G4_PROC (F, B, C, 28) G4_PROC (F, B, C, 29) G4_PROC (F, B, C, 30) G4_PROC (F, B, C, 31) G4_PROC (F, B, C, 32) \
    G4_KPROC (F, B, C) \
    G4_LX (F, B, C, 1) G4_LX (F, B, C, 2) G4_LX (F, B, C, 3) G4_LX (F, B, C, 4) G4_LX (F, B, C, 5) G4_LX (F, B, C, 6) G4_LX (F, B, C, 7) G4_LX (F, B, C, 8) \
    G4_LX (F, B, C, 9) G4_LX (F, B, C, 10) G4_LX (F, B, C, 11) G4_LX (F, B, C, 12) G4_LX (F, B, C, 13) G4_LX (F, B, C, 14) G4_LX (F, B, C, 15) G4_LX (F, B, C, 16) \
    G4_LX (F, B, C, 17) G4_LX (F, B, C, 18) G4_LX (F, B, C, 19) G4_LX (F, B, C, 20) G4_LX (F, B, C, 21) G4_LX (F, B, C, 22) G4_LX (F, B, C, 23) G4_LX (F, B, C, 24) \
    G4_LX (F, B, C, 25) G4_LX (F, B, C, 26) G4_LX (F, B, C, 27) G4_LX (F, B, C, 28) G4_LX (F, B, C, 29) G4_LX (F, B, C, 30) G4_LX (F, B, C, 31) G4_LX (F, B, C, 32) \
    G4_DRV (F, B, C) \
    G4_LDIST (F, B, C, 1)  G4_LDIST (F, B, C, 2)  G4_LDIST (F, B, C, 3)  G4_LDIST (F, B, C, 4)  G4_LDIST (F, B, C, 5)  G4_LDIST (F, B, C, 6)  G4_LDIST (F, B, C, 7)  G4_LDIST (F, B, C, 8) \
    G4_LDIST (F, B, C, 9)  G4_LDIST (F, B, C, 10) G4_LDIST (F, B, C, 11) G4_LDIST (F, B, C, 12) G4_LDIST (F, B, C, 13) G4_LDIST (F, B, C, 14) G4_LDIST (F, B, C, 15) G4_LDIST (F, B, C, 16) \
    G4_LDIST (F, B, C, 17) G4_LDIST (F, B, C, 18) G4_LDIST (F, B, C, 19) G4_LDIST (F, B, C, 20) G4_LDIST (F, B, C, 21) G4_LDIST (F, B, C, 22) G4_LDIST (F, B, C, 23) G4_LDIST (F, B, C, 24) \
    G4_LDIST (F, B, C, 25) G4_LDIST (F, B, C, 26) G4_LDIST (F, B, C, 27) G4_LDIST (F, B, C, 28) G4_LDIST (F, B, C, 29) G4_LDIST (F, B, C, 30) G4_LDIST (F, B, C, 31) G4_LDIST (F, B, C, 32) \
    G4_DMOD (F, B, C, kd, "kd", "Kick Dist") \
    G4_MACROS (F, B, C) \
    G4_SATSPACE (F, B, C) \
    G4_LSP (F, B, C, 1)  G4_LSP (F, B, C, 2)  G4_LSP (F, B, C, 3)  G4_LSP (F, B, C, 4)  G4_LSP (F, B, C, 5)  G4_LSP (F, B, C, 6)  G4_LSP (F, B, C, 7)  G4_LSP (F, B, C, 8) \
    G4_LSP (F, B, C, 9)  G4_LSP (F, B, C, 10) G4_LSP (F, B, C, 11) G4_LSP (F, B, C, 12) G4_LSP (F, B, C, 13) G4_LSP (F, B, C, 14) G4_LSP (F, B, C, 15) G4_LSP (F, B, C, 16) \
    G4_LSP (F, B, C, 17) G4_LSP (F, B, C, 18) G4_LSP (F, B, C, 19) G4_LSP (F, B, C, 20) G4_LSP (F, B, C, 21) G4_LSP (F, B, C, 22) G4_LSP (F, B, C, 23) G4_LSP (F, B, C, 24) \
    G4_LSP (F, B, C, 25) G4_LSP (F, B, C, 26) G4_LSP (F, B, C, 27) G4_LSP (F, B, C, 28) G4_LSP (F, B, C, 29) G4_LSP (F, B, C, 30) G4_LSP (F, B, C, 31) G4_LSP (F, B, C, 32) \
    G4_LCTL (F, B, C, 1)  G4_LCTL (F, B, C, 2)  G4_LCTL (F, B, C, 3)  G4_LCTL (F, B, C, 4)  G4_LCTL (F, B, C, 5)  G4_LCTL (F, B, C, 6)  G4_LCTL (F, B, C, 7)  G4_LCTL (F, B, C, 8) \
    G4_LCTL (F, B, C, 9)  G4_LCTL (F, B, C, 10) G4_LCTL (F, B, C, 11) G4_LCTL (F, B, C, 12) G4_LCTL (F, B, C, 13) G4_LCTL (F, B, C, 14) G4_LCTL (F, B, C, 15) G4_LCTL (F, B, C, 16) \
    G4_LCTL (F, B, C, 17) G4_LCTL (F, B, C, 18) G4_LCTL (F, B, C, 19) G4_LCTL (F, B, C, 20) G4_LCTL (F, B, C, 21) G4_LCTL (F, B, C, 22) G4_LCTL (F, B, C, 23) G4_LCTL (F, B, C, 24) \
    G4_LCTL (F, B, C, 25) G4_LCTL (F, B, C, 26) G4_LCTL (F, B, C, 27) G4_LCTL (F, B, C, 28) G4_LCTL (F, B, C, 29) G4_LCTL (F, B, C, 30) G4_LCTL (F, B, C, 31) G4_LCTL (F, B, C, 32) \
    G4_VERS (F, B, C)
    // ---- APPEND NEW PARAMETERS BELOW - never insert above

    // SATURATION (KICK PROCESSING 3, 2026-12-20): TAPE / TUBE / TRANSFORMER / SOFT (SOFT = the old one-knob saturation; kp_sat is
    // retired -> ks_drive). ON stays kp_sat_on. SPACE (KICK PROCESSING 5): a room reverb fed by the lanes' SENDs, PRE (before the
    // kick's EQ / DISTORTION: distorted with the kick) or POST (after the CLIPPER), + STEREO WIDTH with MONO BELOW (the sub stays mono).
#define G4_SATSPACE(F, B, C) \
    C (ksType,   "ks_type",   "Kick Saturation Type",     satTypes, 3, FNone) \
    F (ksDrive,  "ks_drive",  "Kick Saturation Drive",    Unit::Db,   0.f,   24.f,   9.8f,   0.f, FMod | FSmooth) \
    F (ksChar,   "ks_char",   "Kick Saturation Character",Unit::Pct,  0.f,    1.f,   0.5f,   0.f, FMod | FSmooth) \
    F (ksMix,    "ks_mix",    "Kick Saturation Mix",      Unit::Pct,  0.f,    1.f,   1.f,    0.f, FMod | FSmooth) \
    F (ksOut,    "ks_out",    "Kick Saturation Output",   Unit::Db, -24.f,   12.f,   0.f,    0.f, FMod | FSmooth) \
    B (ksAuto,   "ks_auto",   "Kick Saturation Auto Gain", false, FNone) \
    B (spOn,     "sp_on",     "Space On",                 false, FNone) \
    C (spPos,    "sp_pos",    "Space Reverb Position",    spacePos, 1, FNone) \
    F (spSize,   "sp_size",   "Space Reverb Size",        Unit::Pct,  0.f,    1.f,   0.4f,   0.f, FNone) \
    F (spDecay,  "sp_decay",  "Space Reverb Decay",       Unit::Ms,  50.f, 6000.f, 700.f, 600.f, FMod) \
    F (spPre,    "sp_pre",    "Space Reverb Pre-delay",   Unit::Ms,   0.f,  150.f,   0.f,  20.f, FNone) \
    F (spDamp,   "sp_damp",   "Space Reverb Damping",     Unit::Hz, 800.f, 20000.f, 7000.f, 4000.f, FMod) \
    F (spLowCut, "sp_lowcut", "Space Reverb Low Cut",     Unit::Hz,  20.f, 1500.f, 250.f, 200.f, FMod) \
    F (spMix,    "sp_mix",    "Space Reverb Mix",         Unit::Pct,  0.f,    1.f,   0.25f,  0.f, FMod | FSmooth) \
    F (spRWidth, "sp_rwidth", "Space Reverb Width",       Unit::Pct,  0.f,    1.f,   1.f,    0.f, FMod | FSmooth) \
    F (spWidth,  "sp_width",  "Space Stereo Width",       Unit::Pct,  0.f,    2.f,   1.f,    0.f, FMod | FSmooth) \
    F (spMono,   "sp_mono",   "Space Mono Below",         Unit::Hz,  20.f,  500.f, 120.f, 120.f, FMod)
    // per lane: REVERB SEND (into SPACE) and WIDTH (a decorrelated side above ~150 Hz; 0 = mono as before)
#define G4_LSP(F, B, C, n) \
    F (l##n##Send,  "l" #n "_send",  "Lane " #n " Reverb Send", Unit::Pct, 0.f, 1.f, 1.f, 0.f, FMod | FSmooth) \
    F (l##n##Width, "l" #n "_width", "Lane " #n " Width",       Unit::Pct, 0.f, 1.f, 0.f, 0.f, FMod | FSmooth)

    // CONTROL LANE / RISE (spec V2 4 + 13, 2026-12-20): a lane of kind CONTROL makes no sound - inside its time window (START / LENGTH /
    // SYNC: FREE, BPM grid "1/4 @ 75 %", NOTE, LANE = another lane's length) it rises 0 -> 1 along CURVE and moves its assigned knobs
    // (state child CTRLS, Presets/Controls.h) towards their MIN / MAX by AMOUNT; after the END: HOLD / RELEASE (the lane's RELEASE) / DROP.
#define G4_LCTL(F, B, C, n) \
    C (l##n##CtlCurve,  "l" #n "_ctl_curve",  "Lane " #n " Control Curve",  ctlCurves, 0, FNone) \
    C (l##n##CtlEnd,    "l" #n "_ctl_end",    "Lane " #n " Control End",    ctlEnds, 0, FNone) \
    F (l##n##CtlAmount, "l" #n "_ctl_amount", "Lane " #n " Control Amount", Unit::Pct, 0.f, 1.f, 1.f, 0.f, FMod)

    // VERSIONS + MORPH (spec V2 14.1 / 14.6, FourGE/VERSIONS.md): up to 8 versions A..H of the kick in the project (state child
    // VERSIONS, Presets/Versions.h); MORPH plays a blend of two of them (knobs: the blend in their normalised range, switches / lists
    // jump at 50 %, a lane that exists in one version only fades in / out by its volume). The modulation (LFO / macros / control) = the current one.
#define G4_VERS(F, B, C) \
    B (vsMorphOn, "vs_morph_on", "Morph On",        false, FNone) \
    C (vsMorphA,  "vs_morph_a",  "Morph Version A", versionSlots, 0, FNone) \
    C (vsMorphB,  "vs_morph_b",  "Morph Version B", versionSlots, 1, FNone) \
    F (vsMorph,   "vs_morph",    "Morph",           Unit::Pct, 0.f, 1.f, 0.f, 0.f, FNone)

    // MACRO SYSTEM (owner spec FourGE/MACRO_SYSTEM.md, 2026-12-20): 8 macro knobs, 0..1 (host automation, MIDI link in FL). Their names,
    // BIPOLAR mode and assignments live in the state child MACROS (Presets/Macros.h) - renaming never touches these IDs.
#define G4_MACROS(F, B, C) \
    F (macro1, "macro_1", "Macro 1", Unit::Pct, 0.f, 1.f, 0.f, 0.f, FNone) \
    F (macro2, "macro_2", "Macro 2", Unit::Pct, 0.f, 1.f, 0.f, 0.f, FNone) \
    F (macro3, "macro_3", "Macro 3", Unit::Pct, 0.f, 1.f, 0.f, 0.f, FNone) \
    F (macro4, "macro_4", "Macro 4", Unit::Pct, 0.f, 1.f, 0.f, 0.f, FNone) \
    F (macro5, "macro_5", "Macro 5", Unit::Pct, 0.f, 1.f, 0.f, 0.f, FNone) \
    F (macro6, "macro_6", "Macro 6", Unit::Pct, 0.f, 1.f, 0.f, 0.f, FNone) \
    F (macro7, "macro_7", "Macro 7", Unit::Pct, 0.f, 1.f, 0.f, 0.f, FNone) \
    F (macro8, "macro_8", "Macro 8", Unit::Pct, 0.f, 1.f, 0.f, 0.f, FNone)

    // one LANE slot (spec V2 4): GENERAL (kind / enable / mute / solo / source / level / pan / start / length / phase / polarity),
    // PITCH (mode / key / start / end / time / curve / range), AMP envelope AHDSR (lane time), SYNC (mode / grid / start % / lane)
#define G4_LANE(F, B, C, n) \
    C (l##n##Kind,     "l" #n "_kind",      "Lane " #n " Kind",        laneKinds, 0, FNoAuto) \
    B (l##n##Enable,   "l" #n "_enable",    "Lane " #n " Enable",      true, FNone) \
    B (l##n##Mute,     "l" #n "_mute",      "Lane " #n " Mute",        false, FNone) \
    B (l##n##Solo,     "l" #n "_solo",      "Lane " #n " Solo",        false, FNone) \
    C (l##n##Source,   "l" #n "_source",    "Lane " #n " Source",      sources, 0, FNone) \
    F (l##n##Level,    "l" #n "_level",     "Lane " #n " Volume",      Unit::Db,  -60.f,   12.f,   0.f,   0.f,  FMod | FSmooth) \
    F (l##n##Pan,      "l" #n "_pan",       "Lane " #n " Pan",         Unit::Bip,  -1.f,    1.f,   0.f,   0.f,  FMod | FSmooth) \
    F (l##n##Start,    "l" #n "_start",     "Lane " #n " Start",       Unit::Ms,    0.f, 2000.f,   0.f, 200.f,  FMod) \
    F (l##n##Length,   "l" #n "_length",    "Lane " #n " Length",      Unit::Ms,    1.f, 4000.f, 400.f, 400.f,  FMod) \
    F (l##n##Phase,    "l" #n "_phase",     "Lane " #n " Phase",       Unit::Deg,   0.f,  360.f,   0.f,   0.f,  FNone) \
    B (l##n##Polarity, "l" #n "_polarity",  "Lane " #n " Polarity Invert", false, FNone) \
    C (l##n##PMode,    "l" #n "_pitch_mode","Lane " #n " Pitch Mode",  pitchModes, 0, FNone) \
    C (l##n##Key,      "l" #n "_key",       "Lane " #n " Key",         notes, 19, FNone) \
    F (l##n##PStart,   "l" #n "_pitch_start","Lane " #n " Pitch Start",Unit::Semi, -48.f,  96.f,   0.f,   0.f,  FMod) \
    F (l##n##PEnd,     "l" #n "_pitch_end", "Lane " #n " Pitch End",   Unit::Semi, -48.f,  48.f,   0.f,   0.f,  FMod) \
    F (l##n##PTime,    "l" #n "_pitch_time","Lane " #n " Pitch Time",  Unit::Ms,    1.f, 2000.f,  40.f,  60.f,  FMod) \
    F (l##n##PCurve,   "l" #n "_pitch_curve","Lane " #n " Pitch Curve",Unit::Pct,   0.f,    1.f,   0.5f,  0.f,  FMod) \
    F (l##n##PRange,   "l" #n "_pitch_range","Lane " #n " Pitch Range",Unit::Pct,   0.f,    2.f,   1.f,   1.f,  FMod) \
    F (l##n##Attack,   "l" #n "_attack",    "Lane " #n " Attack",      Unit::Ms,    0.f, 1000.f,   0.5f, 20.f,  FMod) \
    F (l##n##Hold,     "l" #n "_hold",      "Lane " #n " Hold",        Unit::Ms,    0.f, 2000.f,   0.f, 100.f,  FMod) \
    F (l##n##Decay,    "l" #n "_decay",     "Lane " #n " Decay",       Unit::Ms,    1.f, 4000.f, 200.f, 300.f,  FMod) \
    F (l##n##Sustain,  "l" #n "_sustain",   "Lane " #n " Sustain",     Unit::Pct,   0.f,    1.f,   1.f,   0.f,  FMod) \
    F (l##n##Release,  "l" #n "_release",   "Lane " #n " Release",     Unit::Ms,    1.f, 2000.f,  15.f,  60.f,  FMod) \
    C (l##n##Sync,     "l" #n "_sync",      "Lane " #n " Sync",        syncModes, 0, FNone) \
    C (l##n##SyncDiv,  "l" #n "_sync_div",  "Lane " #n " Sync Grid",   syncDivs, 2, FNone) \
    F (l##n##SyncStart,"l" #n "_sync_start","Lane " #n " Sync Start",  Unit::Pct,   0.f,    1.f,   0.f,   0.f,  FMod) \
    C (l##n##SyncLane, "l" #n "_sync_lane", "Lane " #n " Sync Lane",   laneRefs, 0, FNone)

    // STAGE 3 (2026-12-20): the SOURCE + PITCH ENGINE block of one lane (appended after the 32 lanes - the stage-1 IDs never move):
    // TUNE / FINE, TONE (= SHAPE: SINE towards triangle / driven, SQUARE pulse width), NOISE type / FREQ / WIDTH, SAMPLE start /
    // track / reverse / root, PITCH SHAPE + PITCH SYNC. Retired 2026-12-20 (owner: basic generators only): CLICK, HYBRID A / B / MIX.
#define G4_SRC(F, B, C, n) \
    F (l##n##Tune,      "l" #n "_tune",        "Lane " #n " Tune",         Unit::Semi, -48.f,    48.f,    0.f,    0.f, FMod) \
    F (l##n##Fine,      "l" #n "_fine",        "Lane " #n " Fine",         Unit::Cents,-100.f,  100.f,    0.f,    0.f, FMod) \
    F (l##n##Tone,      "l" #n "_tone",        "Lane " #n " Tone",         Unit::Pct,    0.f,     1.f,    0.5f,   0.f, FMod) \
    F (l##n##Click,     "l" #n "_click",       "Lane " #n " Click",        Unit::Pct,    0.f,     1.f,    0.5f,   0.f, FMod) \
    C (l##n##HybA,      "l" #n "_hyb_a",       "Lane " #n " Hybrid A",     hybridSrcs, 0, FNone) \
    C (l##n##HybB,      "l" #n "_hyb_b",       "Lane " #n " Hybrid B",     hybridSrcs, 1, FNone) \
    F (l##n##HybMix,    "l" #n "_hyb_mix",     "Lane " #n " Hybrid Mix",   Unit::Pct,    0.f,     1.f,    0.5f,   0.f, FMod) \
    C (l##n##NoiseType, "l" #n "_noise_type",  "Lane " #n " Noise Type",   noiseTypes, 0, FNone) \
    F (l##n##NoiseFreq, "l" #n "_noise_freq",  "Lane " #n " Noise Freq",   Unit::Hz,    40.f, 18000.f, 3000.f, 1000.f, FMod) \
    F (l##n##NoiseWidth,"l" #n "_noise_width", "Lane " #n " Noise Width",  Unit::Pct,    0.f,     1.f,    0.3f,   0.f, FMod) \
    F (l##n##SmpStart,  "l" #n "_smp_start",   "Lane " #n " Sample Start", Unit::Pct,    0.f,    0.95f,   0.f,    0.f, FMod) \
    B (l##n##SmpTrack,  "l" #n "_smp_track",   "Lane " #n " Sample Track Pitch", false, FNone) \
    B (l##n##SmpReverse,"l" #n "_smp_reverse", "Lane " #n " Sample Reverse", false, FNone) \
    C (l##n##SmpRoot,   "l" #n "_smp_root",    "Lane " #n " Sample Root",  notes, 12, FNone) \
    C (l##n##PShape,    "l" #n "_pitch_shape", "Lane " #n " Pitch Shape",  pitchShapes, 0, FNone) \
    C (l##n##PSync,     "l" #n "_pitch_sync",  "Lane " #n " Pitch Sync",   pitchSyncs, 0, FNone)

    // STAGE 4 (2026-12-20, spec V2 7): the PROCESSING CHAIN of one AUDIO lane, after its envelope:
    // PRE EQ (low shelf / mid bell FREQ GAIN Q / high shelf) -> DISTORTION (type / drive / mix / out) -> POST EQ -> DISTORTION 2 ->
    // ASYMMETRIC DRIVE (drive / EVEN = bias / out) -> CLIPPER (ceiling / knee). Every stage has its own ON.
#define G4_EQ(F, B, C, n, p, P2, nm) \
    B (l##n##P2##On,   "l" #n "_" p "_on",   "Lane " #n " " nm " On",   false, FNone) \
    F (l##n##P2##Low,  "l" #n "_" p "_low",  "Lane " #n " " nm " Low",  Unit::Db, -18.f, 18.f, 0.f, 0.f, FMod) \
    F (l##n##P2##Freq, "l" #n "_" p "_freq", "Lane " #n " " nm " Mid Freq", Unit::Hz, 30.f, 16000.f, 1000.f, 800.f, FMod) \
    F (l##n##P2##Gain, "l" #n "_" p "_gain", "Lane " #n " " nm " Mid Gain", Unit::Db, -24.f, 24.f, 0.f, 0.f, FMod) \
    F (l##n##P2##Q,    "l" #n "_" p "_q",    "Lane " #n " " nm " Mid Q", Unit::None, 0.2f, 12.f, 1.f, 1.5f, FMod) \
    F (l##n##P2##High, "l" #n "_" p "_high", "Lane " #n " " nm " High", Unit::Db, -18.f, 18.f, 0.f, 0.f, FMod)
#define G4_DIST(F, B, C, n, p, P2, nm, ty) \
    B (l##n##P2##On,   "l" #n "_" p "_on",   "Lane " #n " " nm " On",    false, FNone) \
    C (l##n##P2##Type, "l" #n "_" p "_type", "Lane " #n " " nm " Type",  distTypes, ty, FNone) \
    F (l##n##P2##Drive,"l" #n "_" p "_drive","Lane " #n " " nm " Drive", Unit::Db, 0.f, 48.f, 12.f, 0.f, FMod) \
    F (l##n##P2##Mix,  "l" #n "_" p "_mix",  "Lane " #n " " nm " Mix",   Unit::Pct, 0.f, 1.f, 1.f, 0.f, FMod) \
    F (l##n##P2##Out,  "l" #n "_" p "_out",  "Lane " #n " " nm " Output", Unit::Db, -36.f, 12.f, 0.f, 0.f, FMod)
#define G4_PROC(F, B, C, n) \
    G4_EQ (F, B, C, n, "peq", Peq, "Pre EQ") \
    G4_DIST (F, B, C, n, "d1", D1, "Distortion", 0) \
    G4_EQ (F, B, C, n, "poq", Poq, "Post EQ") \
    G4_DIST (F, B, C, n, "d2", D2, "Distortion 2", 3) \
    B (l##n##AsOn,    "l" #n "_as_on",    "Lane " #n " Asym On",     false, FNone) \
    F (l##n##AsDrive, "l" #n "_as_drive", "Lane " #n " Asym Drive",  Unit::Db, 0.f, 36.f, 9.f, 0.f, FMod) \
    F (l##n##AsBias,  "l" #n "_as_bias",  "Lane " #n " Asym Even",   Unit::Pct, 0.f, 1.f, 0.4f, 0.f, FMod) \
    F (l##n##AsOut,   "l" #n "_as_out",   "Lane " #n " Asym Output", Unit::Db, -36.f, 12.f, 0.f, 0.f, FMod) \
    B (l##n##ClOn,    "l" #n "_cl_on",    "Lane " #n " Clipper On",  false, FNone) \
    F (l##n##ClCeil,  "l" #n "_cl_ceil",  "Lane " #n " Clipper Ceiling", Unit::Db, -30.f, 0.f, -0.3f, 0.f, FMod) \
    F (l##n##ClSoft,  "l" #n "_cl_soft",  "Lane " #n " Clipper Knee", Unit::Pct, 0.f, 1.f, 0.f, 0.f, FMod)

    // STAGE 4: KICK PROCESSING (spec V2 9) on the sum of the lanes: EQ -> DISTORTION -> SATURATION -> CLIPPER (then MASTER OUT)
#define G4_KPROC(F, B, C) \
    B (kpEqOn,    "kp_eq_on",    "Kick EQ On",        false, FNone) \
    F (kpEqLow,   "kp_eq_low",   "Kick EQ Low",       Unit::Db, -18.f, 18.f, 0.f, 0.f, FMod) \
    F (kpEqFreq,  "kp_eq_freq",  "Kick EQ Mid Freq",  Unit::Hz, 30.f, 16000.f, 1000.f, 800.f, FMod) \
    F (kpEqGain,  "kp_eq_gain",  "Kick EQ Mid Gain",  Unit::Db, -24.f, 24.f, 0.f, 0.f, FMod) \
    F (kpEqQ,     "kp_eq_q",     "Kick EQ Mid Q",     Unit::None, 0.2f, 12.f, 1.f, 1.5f, FMod) \
    F (kpEqHigh,  "kp_eq_high",  "Kick EQ High",      Unit::Db, -18.f, 18.f, 0.f, 0.f, FMod) \
    B (kpDOn,     "kp_d_on",     "Kick Distortion On",     false, FNone) \
    C (kpDType,   "kp_d_type",   "Kick Distortion Type",   distTypes, 0, FNone) \
    F (kpDDrive,  "kp_d_drive",  "Kick Distortion Drive",  Unit::Db, 0.f, 48.f, 12.f, 0.f, FMod) \
    F (kpDMix,    "kp_d_mix",    "Kick Distortion Mix",    Unit::Pct, 0.f, 1.f, 1.f, 0.f, FMod) \
    F (kpDOut,    "kp_d_out",    "Kick Distortion Output", Unit::Db, -36.f, 12.f, 0.f, 0.f, FMod) \
    B (kpSatOn,   "kp_sat_on",   "Kick Saturation On",     false, FNone) \
    F (kpSat,     "kp_sat",      "Kick Saturation",        Unit::Pct, 0.f, 1.f, 0.3f, 0.f, FMod) \
    B (kpClOn,    "kp_cl_on",    "Kick Clipper On",        false, FNone) \
    F (kpClCeil,  "kp_cl_ceil",  "Kick Clipper Ceiling",   Unit::Db, -30.f, 0.f, -0.3f, 0.f, FMod)

    // STAGE 4 part 3 (2026-12-20, owner: "zbuduj nowe silniki"): per lane BUS (DRIVE = the lane goes through the DRIVE ENGINE with the
    // other DRIVE lanes - distorted TOGETHER, the hardstyle / hardcore way; DRY = kept clean, beside it) + PITCH HOLD (the start pitch held
    // before the drop: the OPS-style tok)
#define G4_LX(F, B, C, n) \
    C (l##n##Bus,       "l" #n "_bus",        "Lane " #n " Bus",          busModes, 0, FNone) \
    F (l##n##PHold,     "l" #n "_pitch_hold", "Lane " #n " Pitch Hold",   Unit::Ms, 0.f, 200.f, 0.f, 30.f, FMod)

    // the DRIVE ENGINE (new, stage 4 part 3): the sum of the DRIVE lanes -> IN -> PRE EQ (low shelf 120 Hz / 2 bells / high shelf 4 kHz)
    // -> DRIVE 1 -> BETWEEN EQ (bell + low-pass) -> COMPRESSOR (slow attack: the punch survives) -> DRIVE 2 -> ASYMMETRY -> CLIP ->
    // POST EQ (low cut / body 120 Hz / crunch bell / high shelf 8 kHz) -> OUT -> OUT CLIP. Off by default (the lanes sum as before).
#define G4_DRV(F, B, C) \
    B (dvOn,       "dv_on",        "Drive Engine On",          false, FNone) \
    F (dvIn,       "dv_in",        "Drive In",                 Unit::Db, -24.f, 24.f, 0.f, 0.f, FMod) \
    F (dvLo,       "dv_lo",        "Drive Pre Low",            Unit::Db, -18.f, 18.f, 0.f, 0.f, FMod) \
    F (dvB1Hz,     "dv_b1_hz",     "Drive Pre Bell 1 Freq",    Unit::Hz, 40.f, 8000.f, 200.f, 400.f, FMod) \
    F (dvB1Db,     "dv_b1_db",     "Drive Pre Bell 1 Gain",    Unit::Db, -18.f, 18.f, 0.f, 0.f, FMod) \
    F (dvB1Q,      "dv_b1_q",      "Drive Pre Bell 1 Q",       Unit::None, 0.3f, 8.f, 1.f, 1.5f, FMod) \
    F (dvB2Hz,     "dv_b2_hz",     "Drive Pre Bell 2 Freq",    Unit::Hz, 200.f, 12000.f, 1500.f, 1500.f, FMod) \
    F (dvB2Db,     "dv_b2_db",     "Drive Pre Bell 2 Gain",    Unit::Db, -18.f, 18.f, 0.f, 0.f, FMod) \
    F (dvHi,       "dv_hi",        "Drive Pre High",           Unit::Db, -18.f, 18.f, 0.f, 0.f, FMod) \
    C (dvD1Type,   "dv_d1_type",   "Drive 1 Type",             driveTypes, 0, FNone) \
    F (dvD1,       "dv_d1",        "Drive 1",                  Unit::Db, 0.f, 48.f, 18.f, 0.f, FMod) \
    F (dvBtwHz,    "dv_btw_hz",    "Drive Between Freq",       Unit::Hz, 100.f, 8000.f, 800.f, 800.f, FMod) \
    F (dvBtwDb,    "dv_btw_db",    "Drive Between Gain",       Unit::Db, -18.f, 18.f, 0.f, 0.f, FMod) \
    F (dvLp,       "dv_lp",        "Drive Between Low-pass",   Unit::Hz, 1000.f, 20000.f, 20000.f, 5000.f, FMod) \
    F (dvComp,     "dv_comp",      "Drive Compressor",         Unit::Pct, 0.f, 1.f, 0.f, 0.f, FMod) \
    F (dvCompAtk,  "dv_comp_atk",  "Drive Compressor Attack",  Unit::Ms, 0.1f, 100.f, 30.f, 15.f, FMod) \
    F (dvCompRel,  "dv_comp_rel",  "Drive Compressor Release", Unit::Ms, 5.f, 500.f, 80.f, 80.f, FMod) \
    B (dvD2On,     "dv_d2_on",     "Drive 2 On",               false, FNone) \
    C (dvD2Type,   "dv_d2_type",   "Drive 2 Type",             driveTypes, 2, FNone) \
    F (dvD2,       "dv_d2",        "Drive 2",                  Unit::Db, 0.f, 48.f, 18.f, 0.f, FMod) \
    F (dvAsym,     "dv_asym",      "Drive Asymmetry",          Unit::Pct, 0.f, 1.f, 0.f, 0.f, FMod) \
    C (dvClipType, "dv_clip_type", "Drive Clip Type",          clipTypes, 0, FNone) \
    F (dvClip,     "dv_clip",      "Drive Clip",               Unit::Db, 0.f, 24.f, 6.f, 0.f, FMod) \
    F (dvCut,      "dv_cut",       "Drive Post Low Cut",       Unit::Hz, 10.f, 300.f, 20.f, 40.f, FMod) \
    F (dvBody,     "dv_body",      "Drive Post Body",          Unit::Db, -12.f, 12.f, 0.f, 0.f, FMod) \
    F (dvCrHz,     "dv_cr_hz",     "Drive Post Crunch Freq",   Unit::Hz, 1000.f, 8000.f, 4000.f, 3000.f, FMod) \
    F (dvCrDb,     "dv_cr_db",     "Drive Post Crunch Gain",   Unit::Db, -12.f, 12.f, 0.f, 0.f, FMod) \
    F (dvPostHi,   "dv_post_hi",   "Drive Post High",          Unit::Db, -18.f, 18.f, 0.f, 0.f, FMod) \
    F (dvOut,      "dv_out",       "Drive Out",                Unit::Db, -24.f, 12.f, 0.f, 0.f, FMod) \
    B (dvOutClip,  "dv_out_clip",  "Drive Out Clip",           false, FNone)

    // DISTORTION MODULE (owner spec 2026-12-20, FourGE/DISTORTION_MODULE.md): one module per lane (l<n>_ds_*) + one in KICK PROCESSING
    // (kd_*), the same DSP (DSP/Proc/Distortion.h). Module: OVERSAMPLING / DC BLOCKER / AUTO GAIN; then 3 serial STAGES, each with ON,
    // TYPE, INPUT, DRIVE, MIX, OUTPUT, SYMMETRY, BIAS, CHARACTER (the algorithm's own knob), PRE FILTER (HP / LP / RES), POST FILTER.
    // The module's ON stays l<n>_d1_on / kp_d_on (the row toggle); d1_type / drive / mix / out and kp_d_type / drive / mix / out are retired
    // (old states are moved to STAGE 1 on load, Presets/DistState.h). HP at 20 Hz / LP at 20 kHz = the filter is off.
#define G4_DST(F, B, C, e, id, nm, s, ty, on) \
    B (e##S##s##On,     id "_s" #s "_on",      nm " " #s " On",          on, FNone) \
    C (e##S##s##Type,   id "_s" #s "_type",    nm " " #s " Type",        distAlgos, ty, FNone) \
    F (e##S##s##In,     id "_s" #s "_in",      nm " " #s " Input",       Unit::Db, -24.f, 24.f, 0.f, 0.f, FMod | FSmooth) \
    F (e##S##s##Drive,  id "_s" #s "_drive",   nm " " #s " Drive",       Unit::Db, 0.f, 48.f, 12.f, 0.f, FMod | FSmooth) \
    F (e##S##s##Mix,    id "_s" #s "_mix",     nm " " #s " Mix",         Unit::Pct, 0.f, 1.f, 1.f, 0.f, FMod | FSmooth) \
    F (e##S##s##Out,    id "_s" #s "_out",     nm " " #s " Output",      Unit::Db, -36.f, 12.f, 0.f, 0.f, FMod | FSmooth) \
    F (e##S##s##Sym,    id "_s" #s "_sym",     nm " " #s " Symmetry",    Unit::Sgn, -1.f, 1.f, 0.f, 0.f, FMod | FSmooth) \
    F (e##S##s##Bias,   id "_s" #s "_bias",    nm " " #s " Bias",        Unit::Sgn, -1.f, 1.f, 0.f, 0.f, FMod | FSmooth) \
    F (e##S##s##Char,   id "_s" #s "_char",    nm " " #s " Character",   Unit::Pct, 0.f, 1.f, 0.5f, 0.f, FMod | FSmooth) \
    F (e##S##s##PreHp,  id "_s" #s "_pre_hp",  nm " " #s " Pre High-pass",  Unit::Hz, 20.f, 2000.f, 20.f, 150.f, FMod | FSmooth) \
    F (e##S##s##PreLp,  id "_s" #s "_pre_lp",  nm " " #s " Pre Low-pass",   Unit::Hz, 200.f, 20000.f, 20000.f, 2500.f, FMod | FSmooth) \
    F (e##S##s##PreRes, id "_s" #s "_pre_res", nm " " #s " Pre Resonance",  Unit::Pct, 0.f, 1.f, 0.f, 0.f, FMod | FSmooth) \
    F (e##S##s##PostHp, id "_s" #s "_post_hp", nm " " #s " Post High-pass", Unit::Hz, 20.f, 2000.f, 20.f, 150.f, FMod | FSmooth) \
    F (e##S##s##PostLp, id "_s" #s "_post_lp", nm " " #s " Post Low-pass",  Unit::Hz, 200.f, 20000.f, 20000.f, 2500.f, FMod | FSmooth) \
    F (e##S##s##PostRes,id "_s" #s "_post_res",nm " " #s " Post Resonance", Unit::Pct, 0.f, 1.f, 0.f, 0.f, FMod | FSmooth)
#define G4_DMOD(F, B, C, e, id, nm) \
    C (e##Os,   id "_os",   nm " Oversampling", osModes, 2, FNone) \
    B (e##Dc,   id "_dc",   nm " DC Blocker",   true, FNone) \
    B (e##Auto, id "_auto", nm " Auto Gain",    false, FNone) \
    G4_DST (F, B, C, e, id, nm, 1, 1, true) \
    G4_DST (F, B, C, e, id, nm, 2, 0, false) \
    G4_DST (F, B, C, e, id, nm, 3, 2, false)
#define G4_LDIST(F, B, C, n) G4_DMOD (F, B, C, l##n##Ds, "l" #n "_ds", "Lane " #n " Dist")
    namespace P
    {
#define G4_ENUM(e, ...) e,
        enum Id : int { G4_PARAMS (G4_ENUM, G4_ENUM, G4_ENUM) count };
#undef G4_ENUM
    }

    struct ParamDef
    {
        const char* id; const char* name; Kind kind; Unit unit;
        float min, max, def, centre;
        const juce::StringArray& (*choices)();
        uint32_t flags;
        bool has (uint32_t f) const { return (flags & f) != 0; }
    };
    const std::array<ParamDef, P::count>& registry();
    inline const ParamDef& def (int id) { return registry()[(size_t) id]; }
    juce::String formatValue (const ParamDef&, float v);
    float parseValue (const ParamDef&, const juce::String&);

    // ---- one snapshot of every parameter (real values), read once per block: the DSP only sees this
    struct Frame
    {
        std::array<float, P::count> v {};
        float operator[] (int id) const { return v[(size_t) id]; }
        float& operator[] (int id) { return v[(size_t) id]; }
        bool on (int id) const { return v[(size_t) id] > 0.5f; }
        int idx (int id) const { return (int) std::lround (v[(size_t) id]); }
        static Frame defaults() { Frame f; for (int i = 0; i < P::count; ++i) f.v[(size_t) i] = def (i).def; return f; }
    };

    // ---- the LANE slots: every slot has the same fields in the same order (stride = l2Kind - l1Kind)
    namespace lane
    {
        inline constexpr int numSlots = 32;
        enum Field : int { FKind = 0, Enable, Mute, Solo, Source, Level, Pan, Start, Length, Phase, Polarity, PMode, Key, PStart, PEnd, PTime, PCurve,
                           PRange, Attack, Hold, Decay, Sustain, Release, Sync, SyncDiv, SyncStart, SyncLane, NumFields };
        inline constexpr int stride = P::l2Kind - P::l1Kind;
        static_assert (stride == NumFields, "the Field enum must match G4_LANE");
        inline int param (int slot, int field) { return P::l1Kind + slot * stride + field; }
        // the SOURCE + PITCH ENGINE block (stage 3)
        enum SrcField : int { Tune = 0, Fine, Tone, Click, HybA, HybB, HybMix, NoiseType, NoiseFreq, NoiseWidth, SmpStart, SmpTrack, SmpReverse, SmpRoot,
                              PShape, PSync, NumSrcFields };
        inline constexpr int srcStride = P::l2Tune - P::l1Tune;
        static_assert (srcStride == NumSrcFields, "the SrcField enum must match G4_SRC");
        inline int src (int slot, int field) { return P::l1Tune + slot * srcStride + field; }
        // the PROCESSING CHAIN block (stage 4)
        enum ProcField : int { PeqOn = 0, PeqLow, PeqFreq, PeqGain, PeqQ, PeqHigh, D1On, D1Type, D1Drive, D1Mix, D1Out,
                               PoqOn, PoqLow, PoqFreq, PoqGain, PoqQ, PoqHigh, D2On, D2Type, D2Drive, D2Mix, D2Out,
                               AsOn, AsDrive, AsBias, AsOut, ClOn, ClCeil, ClSoft, NumProcFields };
        inline constexpr int procStride = P::l2PeqOn - P::l1PeqOn;
        static_assert (procStride == NumProcFields, "the ProcField enum must match G4_PROC");
        inline int proc (int slot, int field) { return P::l1PeqOn + slot * procStride + field; }
        // the per-lane BUS block (stage 4 part 3)
        enum LxField : int { Bus = 0, PHold, NumLxFields };
        inline constexpr int lxStride = P::l2Bus - P::l1Bus;
        static_assert (lxStride == NumLxFields, "the LxField enum must match G4_LX");
        inline int lx (int slot, int field) { return P::l1Bus + slot * lxStride + field; }
        enum BusValue : int { BusDrive = 0, BusDry };
        // the DISTORTION MODULE block (owner spec 2026-12-20)
        inline constexpr int dsStride = P::l2DsOs - P::l1DsOs;
        // every parameter of a slot (all blocks): i = 0 .. numAll - 1
        // REVERB SEND + WIDTH (SPACE, 2026-12-20)
        enum SpField : int { Send = 0, Width, NumSpFields };
        inline constexpr int spStride = P::l2Send - P::l1Send;
        static_assert (spStride == NumSpFields, "the SpField enum must match G4_LSP");
        inline int sp (int slot, int field) { return P::l1Send + slot * spStride + field; }
        // CONTROL lane (RISE)
        enum CtlField : int { CtlCurve = 0, CtlEnd, CtlAmount, NumCtlFields };
        inline constexpr int ctlStride = P::l2CtlCurve - P::l1CtlCurve;
        static_assert (ctlStride == NumCtlFields, "the CtlField enum must match G4_LCTL");
        inline int ctl (int slot, int field) { return P::l1CtlCurve + slot * ctlStride + field; }
        enum CtlEndValue : int { EndHold = 0, EndRelease, EndDrop };
        inline constexpr int numAll = NumFields + NumSrcFields + NumProcFields + NumLxFields + dsStride + NumSpFields + NumCtlFields;
        inline int paramAt (int slot, int i)
        {
            if (i < NumFields) return param (slot, i);
            if (i < NumFields + NumSrcFields) return src (slot, i - NumFields);
            if (i < NumFields + NumSrcFields + NumProcFields) return proc (slot, i - NumFields - NumSrcFields);
            if (i < NumFields + NumSrcFields + NumProcFields + NumLxFields) return lx (slot, i - NumFields - NumSrcFields - NumProcFields);
            const int j = i - NumFields - NumSrcFields - NumProcFields - NumLxFields;
            if (j < dsStride) return P::l1DsOs + slot * dsStride + j;
            if (j < dsStride + NumSpFields) return sp (slot, j - dsStride);
            return ctl (slot, j - dsStride - NumSpFields);
        }
        enum DistValue : int { DSoft = 0, DHard, DSat, DShape, DDrive };
        enum KindValue : int { Empty = 0, Audio, Control };
        enum SourceValue : int { Sine = 0, Triangle, Saw, Square, Noise, Sample };   // (2026-12-20: the basic generators; 909 / BD / HYBRID retired)
        enum SyncValue : int { Free = 0, Bpm, Note, LaneSync };
        enum HybValue : int { HSine = 0, H909, HBd, HNoise, HSaw, HSquare };
        enum NoiseValue : int { White = 0, Pink };
    }

    // ---- the DISTORTION MODULES: 0 .. 31 = the lanes, 32 = KICK PROCESSING. Same fields in the same order everywhere.
    namespace dist
    {
        inline constexpr int numModules = lane::numSlots + 1, kickModule = lane::numSlots, numStages = 3;
        enum ModField : int { Os = 0, Dc, Auto, NumModFields };
        enum StageField : int { SOn = 0, SType, SIn, SDrive, SMix, SOut, SSym, SBias, SChar, SPreHp, SPreLp, SPreRes, SPostHp, SPostLp, SPostRes, NumStageFields };
        inline constexpr int blockSize = NumModFields + numStages * NumStageFields;
        static_assert (blockSize == lane::dsStride, "the dist fields must match G4_DMOD");
        static_assert (P::kdS3PostRes == P::kdOs + blockSize - 1, "kick dist block");
        inline int base (int module) { return module == kickModule ? (int) P::kdOs : P::l1DsOs + module * blockSize; }
        inline int param (int module, int field) { return base (module) + field; }
        inline int stage (int module, int s, int field) { return base (module) + NumModFields + s * NumStageFields + field; }
        inline int onParam (int module) { return module == kickModule ? (int) P::kpDOn : lane::proc (module, lane::D1On); }   // the module's ON (the row toggle)
        enum Algo : int { Hard = 0, Soft, Tube, Diode, Overdrive, Asym, Foldback, Rectify, SineFold, Custom, Bitcrush, Downsample, DigiCrush, NumAlgos };
        enum OsValue : int { OsOff = 0, Os2, Os4, Os8 };
    }
    namespace macro
    {
        inline constexpr int count = 8;
        inline int param (int m) { return P::macro1 + m; }
        static_assert (P::macro8 - P::macro1 == 7, "the macro knobs must be consecutive");
    }
}
