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
    enum class Unit : uint8_t { None, Hz, Ms, Db, Pct, Semi, Cents, Deg, Bip };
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
        const juce::StringArray& hybridSrcs();    // SINE / 909 / BD / NOISE / SAW / SQUARE (the two halves of a HYBRID lane)
        const juce::StringArray& noiseTypes();    // WHITE / PINK / SNARE / TONAL (spec V2 6.3)
        const juce::StringArray& pitchShapes();   // FALL / S-CURVE / SLOW START / TWO STAGE (spec V2 6.2)
        const juce::StringArray& pitchSyncs();    // FREE / LANE LENGTH / 1/16 .. 1/2 (spec V2 6.2 "synchronizacja")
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
    G4_SRC (F, B, C, 25) G4_SRC (F, B, C, 26) G4_SRC (F, B, C, 27) G4_SRC (F, B, C, 28) G4_SRC (F, B, C, 29) G4_SRC (F, B, C, 30) G4_SRC (F, B, C, 31) G4_SRC (F, B, C, 32)
    // ---- APPEND NEW PARAMETERS BELOW (processing chain per lane = the next per-lane block) - never insert above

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
    // TUNE / FINE, TONE (909 shape, BD overtones, SINE drive, SNARE noise) / CLICK (909 / BD attack), HYBRID A / B / MIX, NOISE type /
    // FREQ / WIDTH, SAMPLE start / track / reverse / root, PITCH SHAPE + PITCH SYNC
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
        // every parameter of a slot (both blocks): i = 0 .. numAll - 1
        inline constexpr int numAll = NumFields + NumSrcFields;
        inline int paramAt (int slot, int i) { return i < NumFields ? param (slot, i) : src (slot, i - NumFields); }
        enum KindValue : int { Empty = 0, Audio, Control };
        enum SourceValue : int { Sine = 0, Tr909, Bd, Hybrid, Noise, Sample };
        enum SyncValue : int { Free = 0, Bpm, Note, LaneSync };
        enum HybValue : int { HSine = 0, H909, HBd, HNoise, HSaw, HSquare };
        enum NoiseValue : int { White = 0, Pink, Snare, Tonal };
    }
}
