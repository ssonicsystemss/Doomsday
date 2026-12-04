#pragma once
// =====================================================================
//  4GE - PARAMETER REGISTRY (step 0, the foundation of every module - MODULE09 9.1)
//  ONE table of every parameter: stable ID, name, module, kind, unit, range, default, skew, flags.
//  From it come: the APVTS layout, the enum P:: the DSP uses (no string lookups on the audio thread),
//  the frozen ID list (Tests/param_ids.txt), the GUI labels / tooltips and (module 09) the modulation targets.
//  RULES: the ORDER is the DAW automation index -> new parameters are only APPENDED at the end of the list,
//         an existing ID never changes (saved projects).  A macro is NOT a parameter here (RULES.md 2).
// =====================================================================
#include <juce_core/juce_core.h>
#include <array>
#include <cstdint>

namespace fge
{
    enum class Kind : uint8_t { Float, Bool, Choice };
    enum class Unit : uint8_t { None, Hz, Ms, Db, Pct, Semi, Cents, Deg, Bip };
    enum Flags : uint32_t
    {
        FNone   = 0,
        FMod    = 1u << 0,      // may be a modulation / macro-mapping target (module 09)
        FSafety = 1u << 1,      // safety-critical: hard limits a modulation can never override
        FSmooth = 1u << 2,      // the DSP smooths it (gains / pans) - changes never click
        FGlobal = 1u << 3       // a global / mixer control (not part of one component's sound design)
    };

    // choice lists (indices are saved - only append items at the end)
    namespace Choices
    {
        const juce::StringArray& punchSources();
        const juce::StringArray& bodySources();
        const juce::StringArray& tailSources();
        const juce::StringArray& subSources();
        const juce::StringArray& tailCharacters();
        const juce::StringArray& pitchModes();
        const juce::StringArray& voiceModes();
        const juce::StringArray& envModes();
        const juce::StringArray& polarities();
        const juce::StringArray& triggers();
        const juce::StringArray& linkModes();
        const juce::StringArray& parts();
        const juce::StringArray& stageTypes();
        // module 03
        const juce::StringArray& oscWaves();
        const juce::StringArray& noiseTypes();
        const juce::StringArray& oscTracks();
        const juce::StringArray& phaseModes();
        const juce::StringArray& oscSelect();
        const juce::StringArray& uniModes();
        const juce::StringArray& uniPhases();
        const juce::StringArray& ringSources();
        const juce::StringArray& syncSources();
        const juce::StringArray& syncModes();
        const juce::StringArray& wtTables();
        const juce::StringArray& wtModes();
        // module 04
        const juce::StringArray& noiseKinds();
        const juce::StringArray& filterTypes();
        const juce::StringArray& noiseEnvSources();
        const juce::StringArray& randomModes();
        const juce::StringArray& trSources();
        const juce::StringArray& trSyncs();
        const juce::StringArray& busOutputs();
        const juce::StringArray& layerSources();
        const juce::StringArray& layerGroups();
        const juce::StringArray& layerEnvModes();
        const juce::StringArray& routeModes();
        const juce::StringArray& layerLinks();
        const juce::StringArray& soloModes();
        // module 05
        const juce::StringArray& distTypes();
        const juce::StringArray& distLocations();
        const juce::StringArray& distPaths();
        const juce::StringArray& distBands();
        const juce::StringArray& driveCurves();
        const juce::StringArray& ditherModes();
        const juce::StringArray& rectModes();
        const juce::StringArray& curveInterps();
        const juce::StringArray& stageOversampling();
        const juce::StringArray& distFilterTypes();
        const juce::StringArray& filterSlopes();
        const juce::StringArray& distModSources();
        const juce::StringArray& bandSolo();
        const juce::StringArray& globalDistPos();
        const juce::StringArray& offlineQuality();
        // module 06
        const juce::StringArray& m06Locations();
        const juce::StringArray& m06Positions();
        const juce::StringArray& eqTypes(); const juce::StringArray& eqStereo(); const juce::StringArray& deqModes(); const juce::StringArray& deqSources();
        const juce::StringArray& deqDetectors(); const juce::StringArray& mbCrossovers(); const juce::StringArray& mbListen(); const juce::StringArray& mbDynModes();
        const juce::StringArray& excModes(); const juce::StringArray& dynLocations(); const juce::StringArray& cmpTypes(); const juce::StringArray& cmpDetections();
        const juce::StringArray& autoReleases(); const juce::StringArray& scSources(); const juce::StringArray& tsDetections(); const juce::StringArray& tsModes();
        const juce::StringArray& clipTypes(); const juce::StringArray& limModes(); const juce::StringArray& limOversampling(); const juce::StringArray& autoGainModes();
        const juce::StringArray& smpModes(); const juce::StringArray& smpLinks();
        const juce::StringArray& spcModes(); const juce::StringArray& spcPolarity(); const juce::StringArray& spcHaasCh(); const juce::StringArray& outModes(); const juce::StringArray& noteCutModes(); const juce::StringArray& lenSyncs(); const juce::StringArray& tokModes(); const juce::StringArray& punchModes(); const juce::StringArray& tokNoteModes(); const juce::StringArray& tailStartModes(); const juce::StringArray& roomInputs(); const juce::StringArray& colorTracks(); const juce::StringArray& pshSources(); const juce::StringArray& pshSubWaves(); const juce::StringArray& pvcSources(); const juce::StringArray& pvcMaterials(); const juce::StringArray& tailEngines(); const juce::StringArray& gtGateModes(); const juce::StringArray& gtGateDivs(); const juce::StringArray& pvcModels(); const juce::StringArray& pvcPhModes(); const juce::StringArray& ptSources(); const juce::StringArray& ptGateCurves(); const juce::StringArray& zgOcts(); const juce::StringArray& zgFltTypes(); const juce::StringArray& zgSubSrcs(); const juce::StringArray& zgVariants(); const juce::StringArray& zgRsnModes(); const juce::StringArray& zgRsnPositions(); const juce::StringArray& zgDistTypes(); const juce::StringArray& tokTypes(); const juce::StringArray& tokPitchModes(); const juce::StringArray& frontModes(); const juce::StringArray& rawOsc1s(); const juce::StringArray& rawOsc2s(); const juce::StringArray& rawNoises(); const juce::StringArray& rawStages(); const juce::StringArray& rawFltShapes(); const juce::StringArray& tailSyncs(); const juce::StringArray& expOscs(); const juce::StringArray& expNoises(); const juce::StringArray& expPitchCurves(); const juce::StringArray& expFxTypes(); const juce::StringArray& expModSrcs(); const juce::StringArray& expSeeds(); const juce::StringArray& cpWsTypes(); const juce::StringArray& clickTypes(); const juce::StringArray& rawPunchTypes(); const juce::StringArray& riseSyncs(); const juce::StringArray& riseGrids(); const juce::StringArray& riseCurves(); const juce::StringArray& riseModes(); const juce::StringArray& riseReleases(); const juce::StringArray& crackPitchModes(); const juce::StringArray& crackShapes(); const juce::StringArray& crackModels(); const juce::StringArray& crackSources(); const juce::StringArray& crackWs(); const juce::StringArray& crackListens(); const juce::StringArray& crackRoutes(); const juce::StringArray& crackRvDrives(); const juce::StringArray& crunchSources(); const juce::StringArray& crunchWs(); const juce::StringArray& hcSources(); const juce::StringArray& hcCurves(); const juce::StringArray& hcKeyModes(); const juce::StringArray& hcCrSources(); const juce::StringArray& hcCrModes(); const juce::StringArray& hcTextures(); const juce::StringArray& hcClips(); const juce::StringArray& hcStages(); const juce::StringArray& hcLenModes(); const juce::StringArray& hcGrids(); const juce::StringArray& hcBursts(); const juce::StringArray& hcMsTracks(); const juce::StringArray& hcMsWaves(); const juce::StringArray& hcHarmNs(); const juce::StringArray& hcFdModes(); const juce::StringArray& hcRvSrcs(); const juce::StringArray& laneTypes(); const juce::StringArray& laneGroups(); const juce::StringArray& lgShapes(); const juce::StringArray& lsWaves(); const juce::StringArray& lzTypes(); const juce::StringArray& lfxTypes(); const juce::StringArray& stickNotes(); const juce::StringArray& rbLengths(); const juce::StringArray& rbPitchModes(); const juce::StringArray& rbWarpModes(); const juce::StringArray& rbVoices();
        const juce::StringArray& folSources(); const juce::StringArray& folDetects(); const juce::StringArray& lfoInterps();
        const juce::StringArray& lfoWaves(); const juce::StringArray& modDivisions(); const juce::StringArray& modRetrigs(); const juce::StringArray& lfoModes();
        const juce::StringArray& modPolarities(); const juce::StringArray& seqDirections(); const juce::StringArray& seqSkips(); const juce::StringArray& rndModes();
        const juce::StringArray& dynOrders(); const juce::StringArray& mbLinks(); const juce::StringArray& excHarm(); const juce::StringArray& toneOrders(); const juce::StringArray& stwLocations();
        const juce::StringArray& m06FilterTypes();
        const juce::StringArray& stereoModes();
        const juce::StringArray& resModes();
        const juce::StringArray& resSources();
        const juce::StringArray& scrModes();
        const juce::StringArray& scrWaves();
        const juce::StringArray& scrOscSel();
        const juce::StringArray& scrOutputs();
        const juce::StringArray& fbFilters();
        const juce::StringArray& scrPitchModes();
        const juce::StringArray& scrStartModes();
        const juce::StringArray& quantizeModes();
        const juce::StringArray& none();
    }

    // ------------------------------------------------------------------ the table
    //  F (enum, id, name, unit, min, max, default, skewCentre (0 = linear), flags)
    //  B (enum, id, name, default, flags)
    //  C (enum, id, name, choices, default, flags)
    //  MODULE 01 - CORE KICK ENGINE
#define FGE_PARAMS(F, B, C) \
    /* ---- core / global */ \
    F (coreLength,   "core_length",     "Length",              Unit::Ms,    100.f, 2500.f, 450.f, 450.f, FMod | FGlobal) \
    F (coreMaster,   "core_master",     "Master",              Unit::Db,    -60.f,  6.f,    0.f,   0.f,  FSmooth | FSafety | FGlobal) \
    B (coreAutoLen,  "core_auto_length","Auto Length",         true,  FGlobal) \
    B (corePhaseRst, "core_phase_reset","Phase Reset",         true,  FGlobal) \
    B (coreKeyTrack, "core_key_track",  "Pitch Tracking",      true,  FGlobal) \
    C (coreVoice,    "core_voice_mode", "Voice Mode",          voiceModes, 0, FGlobal) \
    F (coreVelocity, "core_velocity",   "Velocity Sensitivity",Unit::Pct,   0.f,    1.f,    0.f,   0.f,  FGlobal) \
    /* ---- pitch engine (basic, module 01 - module 02 makes it multipoint per component) */ \
    C (peMode,       "pe_mode",         "Pitch Mode",          pitchModes, 0, FNone) \
    F (peStart,      "pe_start",        "Start Pitch",         Unit::Hz,    20.f,  2000.f, 220.f, 220.f, FMod) \
    F (peEnd,        "pe_end",          "End Pitch",           Unit::Hz,    20.f,  2000.f, 49.f,  100.f, FMod) \
    F (peTime,       "pe_time",         "Pitch Time",          Unit::Ms,    1.f,   1000.f, 80.f,  80.f,  FMod) \
    F (peCurve,      "pe_curve",        "Pitch Curve",         Unit::Pct,   0.f,    1.f,   0.3f,  0.f,   FMod) \
    F (peAmount,     "pe_amount",       "Pitch Amount",        Unit::Semi,  -48.f, 48.f,   0.f,   0.f,   FMod) \
    F (peFine,       "pe_fine",         "Pitch Fine",          Unit::Cents, -100.f, 100.f, 0.f,   0.f,   FMod) \
    /* ---- PUNCH */ \
    C (punchSrc,     "punch_source",    "Punch Source",        punchSources, 0, FNone) \
    F (punchLevel,   "punch_level",     "Punch Level",         Unit::Db,    -60.f, 12.f,  -9.f,   0.f,   FMod | FSmooth) \
    F (punchPitch,   "punch_pitch",     "Punch Pitch",         Unit::Hz,    20.f,  2000.f, 320.f, 300.f, FMod) \
    F (punchGlide,   "punch_glide",     "Punch Glide",         Unit::Ms,    0.5f,  100.f,  9.f,   12.f,  FMod) \
    F (punchLen,     "punch_length",    "Punch Length",        Unit::Ms,    1.f,   150.f,  35.f,  35.f,  FMod) \
    F (punchAttack,  "punch_attack",    "Punch Attack",        Unit::Ms,    0.f,   20.f,   0.f,   3.f,   FMod) \
    F (punchDecay,   "punch_decay",     "Punch Decay",         Unit::Ms,    1.f,   150.f,  22.f,  30.f,  FMod) \
    F (punchSustain, "punch_sustain",   "Punch Sustain",       Unit::Pct,   0.f,    1.f,   0.35f, 0.f,   FMod) \
    F (punchRelease, "punch_release",   "Punch Release",       Unit::Ms,    0.f,   50.f,   6.f,   8.f,   FMod) \
    F (punchTone,    "punch_tone",      "Punch Tone",          Unit::Hz,    20.f,  20000.f, 9000.f, 1500.f, FMod) \
    F (punchDrive,   "punch_drive",     "Punch Drive",         Unit::Pct,   0.f,    1.f,   0.25f, 0.f,   FMod) \
    F (punchMix,     "punch_mix",       "Punch Mix",           Unit::Pct,   0.f,    1.f,   1.f,   0.f,   FMod) \
    F (punchPhase,   "punch_phase",     "Punch Phase",         Unit::Deg,   0.f,   360.f,  0.f,   0.f,   FNone) \
    /* ---- BODY */ \
    C (bodySrc,      "body_source",     "Body Source",         bodySources, 0, FNone) \
    F (bodyLevel,    "body_level",      "Body Level",          Unit::Db,    -60.f, 12.f,  -13.f,   0.f,   FMod | FSmooth) \
    F (bodyPitch,    "body_pitch",      "Body Pitch",          Unit::Hz,    20.f,  2000.f, 150.f, 200.f, FMod) \
    F (bodyGlide,    "body_glide",      "Body Glide",          Unit::Ms,    1.f,   500.f,  45.f,  50.f,  FMod) \
    F (bodyLen,      "body_length",     "Body Length",         Unit::Ms,    10.f,  1000.f, 220.f, 220.f, FMod) \
    F (bodyAttack,   "body_attack",     "Body Attack",         Unit::Ms,    0.f,   100.f,  1.5f,  10.f,  FMod) \
    F (bodyDecay,    "body_decay",      "Body Decay",          Unit::Ms,    1.f,   1000.f, 120.f, 120.f, FMod) \
    F (bodySustain,  "body_sustain",    "Body Sustain",        Unit::Pct,   0.f,    1.f,   0.3f,  0.f,   FMod) \
    F (bodyRelease,  "body_release",    "Body Release",        Unit::Ms,    0.f,   500.f,  50.f,  60.f,  FMod) \
    F (bodyTone,     "body_tone",       "Body Tone",           Unit::Hz,    20.f,  20000.f, 2400.f, 1500.f, FMod) \
    F (bodyReso,     "body_resonance",  "Body Resonance",      Unit::Pct,   0.f,    1.f,   0.25f, 0.f,   FMod) \
    F (bodyDrive,    "body_drive",      "Body Drive",          Unit::Pct,   0.f,    1.f,   0.3f,  0.f,   FMod) \
    F (bodyMix,      "body_mix",        "Body Mix",            Unit::Pct,   0.f,    1.f,   1.f,   0.f,   FMod) \
    F (bodyPhase,    "body_phase",      "Body Phase",          Unit::Deg,   0.f,   360.f,  0.f,   0.f,   FNone) \
    /* ---- TAIL (its pitch = the pitch engine: START -> END / the played note) */ \
    C (tailSrc,      "tail_source",     "Tail Source",         tailSources, 0, FNone) \
    F (tailLevel,    "tail_level",      "Tail Level",          Unit::Db,    -60.f, 12.f,  -6.f,   0.f,   FMod | FSmooth) \
    F (tailLen,      "tail_length",     "Tail Length",         Unit::Ms,    10.f,  2500.f, 420.f, 420.f, FMod) \
    F (tailAttack,   "tail_attack",     "Tail Attack",         Unit::Ms,    0.f,   200.f,  0.f,   10.f,  FMod) \
    F (tailDecay,    "tail_decay",      "Tail Decay",          Unit::Ms,    1.f,   2500.f, 700.f, 400.f, FMod) \
    F (tailSustain,  "tail_sustain",    "Tail Sustain",        Unit::Pct,   0.f,    1.f,   0.8f,  0.f,   FMod) \
    F (tailRelease,  "tail_release",    "Tail Release",        Unit::Ms,    0.f,   1000.f, 70.f,  80.f,  FMod) \
    F (tailTone,     "tail_tone",       "Tail Tone",           Unit::Hz,    20.f,  20000.f, 9000.f, 1500.f, FMod) \
    F (tailReso,     "tail_resonance",  "Tail Resonance",      Unit::Pct,   0.f,    1.f,   0.15f, 0.f,   FMod) \
    F (tailDrive,    "tail_drive",      "Tail Drive",          Unit::Pct,   0.f,    1.f,   0.7f,  0.f,   FMod) \
    C (tailChar,     "tail_character",  "Tail Character",      tailCharacters, 2, FNone) \
    F (tailMix,      "tail_mix",        "Tail Mix",            Unit::Pct,   0.f,    1.f,   1.f,   0.f,   FMod) \
    F (tailPw,       "tail_pulse_width","Tail Pulse Width",    Unit::Pct,   0.05f, 0.95f,  0.5f,  0.f,   FMod) \
    F (tailPhase,    "tail_phase",      "Tail Phase",          Unit::Deg,   0.f,   360.f,  0.f,   0.f,   FNone) \
    /* ---- SUB (on the end pitch / the played note when tracking is on) */ \
    C (subSrc,       "sub_source",      "Sub Source",          subSources, 0, FNone) \
    F (subLevel,     "sub_level",       "Sub Level",           Unit::Db,    -60.f, 12.f,  -12.f,   0.f,   FMod | FSmooth) \
    F (subPitch,     "sub_pitch",       "Sub Pitch",           Unit::Hz,    20.f,  120.f,  49.f,  50.f,  FMod) \
    F (subLen,       "sub_length",      "Sub Length",          Unit::Ms,    10.f,  1500.f, 380.f, 380.f, FMod) \
    F (subAttack,    "sub_attack",      "Sub Attack",          Unit::Ms,    0.f,   100.f,  12.f,  15.f,  FMod) \
    F (subDecay,     "sub_decay",       "Sub Decay",           Unit::Ms,    1.f,   1500.f, 900.f, 400.f, FMod) \
    F (subSustain,   "sub_sustain",     "Sub Sustain",         Unit::Pct,   0.f,    1.f,   0.85f, 0.f,   FMod) \
    F (subRelease,   "sub_release",     "Sub Release",         Unit::Ms,    0.f,   1000.f, 80.f,  80.f,  FMod) \
    F (subDrive,     "sub_drive",       "Sub Drive",           Unit::Pct,   0.f,    1.f,   0.f,   0.f,   FMod) \
    F (subPhase,     "sub_phase",       "Sub Phase",           Unit::Deg,   0.f,   360.f,  0.f,   0.f,   FNone) \
    /* ---- CORE MIXER (channel = PUNCH / BODY / TAIL / SUB) */ \
    F (mixPunchLvl,  "mix_punch_level", "Mixer Punch Level",   Unit::Db,    -60.f,  6.f,   0.f,   0.f,   FMod | FSmooth | FGlobal) \
    F (mixPunchPan,  "mix_punch_pan",   "Mixer Punch Pan",     Unit::Bip,   -1.f,   1.f,   0.f,   0.f,   FMod | FSmooth | FGlobal) \
    B (mixPunchMute, "mix_punch_mute",  "Punch Mute",          false, FGlobal) \
    B (mixPunchSolo, "mix_punch_solo",  "Punch Solo",          false, FGlobal) \
    B (mixPunchInv,  "mix_punch_invert","Punch Phase Invert",  false, FGlobal) \
    F (mixBodyLvl,   "mix_body_level",  "Mixer Body Level",    Unit::Db,    -60.f,  6.f,   0.f,   0.f,   FMod | FSmooth | FGlobal) \
    F (mixBodyPan,   "mix_body_pan",    "Mixer Body Pan",      Unit::Bip,   -1.f,   1.f,   0.f,   0.f,   FMod | FSmooth | FGlobal) \
    B (mixBodyMute,  "mix_body_mute",   "Body Mute",           false, FGlobal) \
    B (mixBodySolo,  "mix_body_solo",   "Body Solo",           false, FGlobal) \
    B (mixBodyInv,   "mix_body_invert", "Body Phase Invert",   false, FGlobal) \
    F (mixTailLvl,   "mix_tail_level",  "Mixer Tail Level",    Unit::Db,    -60.f,  6.f,   0.f,   0.f,   FMod | FSmooth | FGlobal) \
    F (mixTailPan,   "mix_tail_pan",    "Mixer Tail Pan",      Unit::Bip,   -1.f,   1.f,   0.f,   0.f,   FMod | FSmooth | FGlobal) \
    B (mixTailMute,  "mix_tail_mute",   "Tail Mute",           false, FGlobal) \
    B (mixTailSolo,  "mix_tail_solo",   "Tail Solo",           false, FGlobal) \
    B (mixTailInv,   "mix_tail_invert", "Tail Phase Invert",   false, FGlobal) \
    F (mixSubLvl,    "mix_sub_level",   "Mixer Sub Level",     Unit::Db,    -60.f,  6.f,   0.f,   0.f,   FMod | FSmooth | FGlobal) \
    F (mixSubPan,    "mix_sub_pan",     "Mixer Sub Pan",       Unit::Bip,   -1.f,   1.f,   0.f,   0.f,   FMod | FSmooth | FGlobal) \
    B (mixSubMute,   "mix_sub_mute",    "Sub Mute",            false, FGlobal) \
    B (mixSubSolo,   "mix_sub_solo",    "Sub Solo",            false, FGlobal) \
    B (mixSubInv,    "mix_sub_invert",  "Sub Phase Invert",    false, FGlobal) \
    /* ================= MODULE 02 - ADVANCED PITCH & ENVELOPE ENGINE ================= */ \
    F (envTimeScale, "env_time_scale",  "Envelope Time Scale", Unit::Pct,   0.1f,   4.f,   1.f,   1.f,   FMod | FGlobal) \
    F (envTimeOffset,"env_time_offset", "Envelope Time Offset",Unit::Ms,    0.f,  2500.f,  0.f,  200.f,  FMod | FGlobal) \
    B (envSync,      "env_sync",        "Envelope Global Sync",false, FGlobal) \
    F (envLocalBpm,  "env_local_bpm",   "Local BPM",           Unit::None,  60.f,  220.f, 150.f,  0.f,   FGlobal) \
    FGE_PITCH_PART (F, B, C, punch, "punch", "Punch") \
    FGE_PITCH_PART (F, B, C, body,  "body",  "Body") \
    FGE_PITCH_PART (F, B, C, tail,  "tail",  "Tail") \
    FGE_PITCH_PART (F, B, C, sub,   "sub",   "Sub") \
    C (punchPMode,   "punch_penv_mode", "Punch Pitch Mode",    pitchModes, 0, FNone) \
    F (punchPCurve,  "punch_penv_curve","Punch Pitch Curve",   Unit::Pct,   0.f,    1.f,   0.15f, 0.f,   FMod) \
    C (bodyPMode,    "body_penv_mode",  "Body Pitch Mode",     pitchModes, 0, FNone) \
    F (bodyPCurve,   "body_penv_curve", "Body Pitch Curve",    Unit::Pct,   0.f,    1.f,   0.3f,  0.f,   FMod) \
    C (subPMode,     "sub_penv_mode",   "Sub Pitch Mode",      pitchModes, 0, FNone) \
    F (subPCurve,    "sub_penv_curve",  "Sub Pitch Curve",     Unit::Pct,   0.f,    1.f,   0.3f,  0.f,   FMod) \
    F (subPDepth,    "sub_penv_depth",  "Sub Pitch Depth",     Unit::Semi,  -48.f, 48.f,   0.f,   0.f,   FMod) \
    F (subPTime,     "sub_penv_time",   "Sub Pitch Time",      Unit::Ms,    1.f,  1000.f, 60.f,  60.f,   FMod) \
    FGE_AMP_SLOT (F, B, C, punchAmp, "punch_amp_env", "Punch Amp Env") \
    FGE_AMP_SLOT (F, B, C, bodyAmp,  "body_amp_env",  "Body Amp Env") \
    FGE_AMP_SLOT (F, B, C, tailAmp,  "tail_amp_env",  "Tail Amp Env") \
    FGE_AMP_SLOT (F, B, C, subAmp,   "sub_amp_env",   "Sub Amp Env") \
    FGE_MOD_SLOT (F, B, C, punchFlt, "punch_filter_env", "Punch Filter Env") \
    FGE_MOD_SLOT (F, B, C, bodyFlt,  "body_filter_env",  "Body Filter Env") \
    FGE_MOD_SLOT (F, B, C, tailFlt,  "tail_filter_env",  "Tail Filter Env") \
    FGE_MOD_SLOT (F, B, C, punchDrv, "punch_drive_env",  "Punch Drive Env") \
    FGE_MOD_SLOT (F, B, C, bodyDrv,  "body_drive_env",   "Body Drive Env") \
    FGE_MOD_SLOT (F, B, C, tailDrv,  "tail_drive_env",   "Tail Drive Env") \
    FGE_MOD_SLOT (F, B, C, subDrv,   "sub_drive_env",    "Sub Drive Env") \
    FGE_MOD_SLOT (F, B, C, bodyRes,  "body_reso_env",    "Body Resonance Env") \
    FGE_MOD_SLOT (F, B, C, tailRes,  "tail_reso_env",    "Tail Resonance Env") \
    /* ================= SOUND PASS (2026-11-04, after the owner's first A/B) - early parts of modules 03 / 05 / 07 / 08 ================= */ \
    F (tailUniVoices,"tail_uni_voices", "Tail Unison Voices",  Unit::None,  1.f,    7.f,   5.f,   0.f,   FNone) \
    F (tailUniDetune,"tail_uni_detune", "Tail Unison Detune",  Unit::Cents, 0.f,   60.f,  18.f,   0.f,   FMod) \
    F (tailUniDrift, "tail_uni_drift",  "Tail Unison Drift",   Unit::Cents, 0.f,   30.f,   6.f,   0.f,   FMod) \
    F (tailUniMix,   "tail_uni_mix",    "Tail Unison Mix",     Unit::Pct,   0.f,    1.f,   0.6f,  0.f,   FMod) \
    F (tailWidth,    "tail_width",      "Tail Width",          Unit::Pct,   0.f,    1.f,   0.4f,  0.f,   FMod) \
    F (tailWidthFrom,"tail_width_from", "Tail Width From",     Unit::Hz,    80.f, 1500.f, 350.f, 350.f,  FMod) \
    C (tailSt2Type,  "tail_st2_type",   "Tail Stage 2 Type",   stageTypes, 0, FNone) \
    F (tailSt2Drive, "tail_st2_drive",  "Tail Stage 2 Drive",  Unit::Db,    0.f,   36.f,   6.f,  10.f,   FMod) \
    F (tailSt2Bias,  "tail_st2_bias",   "Tail Stage 2 Bias",   Unit::Bip,   -1.f,   1.f,   0.f,   0.f,   FMod) \
    F (tailSt2Mix,   "tail_st2_mix",    "Tail Stage 2 Mix",    Unit::Pct,   0.f,    1.f,   1.f,   0.f,   FMod) \
    F (tailMidHz,    "tail_mid_hz",     "Tail Mid EQ Freq",    Unit::Hz,    80.f, 8000.f, 800.f, 800.f,  FMod) \
    F (tailMidGain,  "tail_mid_gain",   "Tail Mid EQ Gain",    Unit::Db,   -18.f,  18.f,   0.f,   0.f,   FMod) \
    F (tailMidQ,     "tail_mid_q",      "Tail Mid EQ Q",       Unit::None,  0.3f,   8.f,   1.f,   1.2f,  FMod) \
    F (tailLowCut,   "tail_low_cut",    "Tail Low Cut",        Unit::Hz,    20.f,  400.f,  20.f,  80.f,  FMod) \
    F (tailHighCut,  "tail_high_cut",   "Tail High Cut",       Unit::Hz,   500.f, 20000.f, 20000.f, 5000.f, FMod) \
    F (clipDrive,    "master_clip_drive","Master Clip Drive",         Unit::Db,    0.f,   24.f,   0.f,   6.f,   FMod | FGlobal) \
    F (clipSoft,     "master_clip_soft","Clip Softness",       Unit::Pct,   0.f,    1.f,   0.5f,  0.f,   FMod | FGlobal) \
    F (tailHoldLvl,  "tail_hold_level", "Tok Level",           Unit::Db,   -24.f,   6.f,   0.f,   0.f,   FMod) \
    FGE_OSC (F, B, C, 1) FGE_OSC (F, B, C, 2) FGE_OSC (F, B, C, 3) FGE_OSC (F, B, C, 4) \
    FGE_FM (F, 1, 2) FGE_FM (F, 1, 3) FGE_FM (F, 1, 4) FGE_FM (F, 2, 1) FGE_FM (F, 2, 3) FGE_FM (F, 2, 4) \
    FGE_FM (F, 3, 1) FGE_FM (F, 3, 2) FGE_FM (F, 3, 4) FGE_FM (F, 4, 1) FGE_FM (F, 4, 2) FGE_FM (F, 4, 3) \
    B (osc1Mute, "osc1_mute", "Osc 1 Mute", false, FNone) B (osc1Solo, "osc1_solo", "Osc 1 Solo", false, FNone) \
    B (osc2Mute, "osc2_mute", "Osc 2 Mute", false, FNone) B (osc2Solo, "osc2_solo", "Osc 2 Solo", false, FNone) \
    B (osc3Mute, "osc3_mute", "Osc 3 Mute", false, FNone) B (osc3Solo, "osc3_solo", "Osc 3 Solo", false, FNone) \
    B (osc4Mute, "osc4_mute", "Osc 4 Mute", false, FNone) B (osc4Solo, "osc4_solo", "Osc 4 Solo", false, FNone) \
    FGE_NOISE (F, B, C, NA, "noiseA", "Noise A") FGE_NOISE (F, B, C, NB, "noiseB", "Noise B") \
    FGE_TRANSIENT (F, B, C) \
    FGE_LAYER (F, B, C, 1) FGE_LAYER (F, B, C, 2) FGE_LAYER (F, B, C, 3) FGE_LAYER (F, B, C, 4) \
    FGE_LAYER (F, B, C, 5) FGE_LAYER (F, B, C, 6) FGE_LAYER (F, B, C, 7) FGE_LAYER (F, B, C, 8) \
    FGE_GROUP (F, B, C, Punch, "punch", "Punch", 0) FGE_GROUP (F, B, C, Body, "body", "Body", 1) FGE_GROUP (F, B, C, Tail, "tail", "Tail", 2) \
    FGE_GROUP (F, B, C, Sub, "sub", "Sub", 3) FGE_GROUP (F, B, C, Texture, "texture", "Texture", 4) FGE_GROUP (F, B, C, Custom, "custom", "Custom", 5) \
    F (busTextureLvl, "bus_texture_level", "Texture Bus Level",  Unit::Db, -60.f, 12.f, 0.f, 0.f, FMod | FSmooth | FGlobal) \
    F (busCustomLvl,  "bus_custom_level",  "Custom Bus Level",   Unit::Db, -60.f, 12.f, 0.f, 0.f, FMod | FSmooth | FGlobal) \
    C (layerSoloMode, "layer_solo_mode",   "Layer Solo Mode",    soloModes, 0, FGlobal) \
    FGE_DIST (F, B, C, 1) FGE_DIST (F, B, C, 2) FGE_DIST (F, B, C, 3) FGE_DIST (F, B, C, 4) FGE_DIST (F, B, C, 5) FGE_DIST (F, B, C, 6) \
    FGE_DIST (F, B, C, 7) FGE_DIST (F, B, C, 8) FGE_DIST (F, B, C, 9) FGE_DIST (F, B, C, 10) FGE_DIST (F, B, C, 11) FGE_DIST (F, B, C, 12) \
    FGE_DIST (F, B, C, 13) FGE_DIST (F, B, C, 14) FGE_DIST (F, B, C, 15) FGE_DIST (F, B, C, 16) \
    F (distXLow,    "dist_xover_low",    "Distortion Low / Mid Crossover", Unit::Hz,  20.f,  2000.f, 200.f,  200.f, FMod) \
    F (distXHigh,   "dist_xover_high",   "Distortion Mid / High Crossover",Unit::Hz, 200.f, 20000.f, 2500.f, 2500.f, FMod) \
    C (distBandSolo,"dist_band_solo",    "Distortion Band Solo",           bandSolo, 0, FNone) \
    C (distGlobPos, "dist_global_position","Global Distortion Position",   globalDistPos, 0, FNone) \
    C (distOffline, "dist_offline_quality","Offline Render Quality",       offlineQuality, 0, FNone) \
    FGE_FLT (F, B, C, 1) FGE_FLT (F, B, C, 2) FGE_FLT (F, B, C, 3) FGE_FLT (F, B, C, 4) FGE_FLT (F, B, C, 5) FGE_FLT (F, B, C, 6) \
    FGE_FLT (F, B, C, 7) FGE_FLT (F, B, C, 8) \
    F (fltXLow,  "filter_xover_low",  "Filter Split Low / Mid",  Unit::Hz,  20.f,  2000.f, 200.f,  200.f, FMod) \
    F (fltXHigh, "filter_xover_high", "Filter Split Mid / High", Unit::Hz, 200.f, 20000.f, 2500.f, 2500.f, FMod) \
    FGE_RES (F, B, C, 1) FGE_RES (F, B, C, 2) \
    FGE_SCREECH (F, B, C) \
    FGE_SCR_OSC (F, B, C, 1) FGE_SCR_OSC (F, B, C, 2) FGE_SCR_OSC (F, B, C, 3) FGE_SCR_OSC (F, B, C, 4) \
    FGE_SCR_FLT (F, B, C, 1) FGE_SCR_FLT (F, B, C, 2) \
    FGE_EQ (F, B, C, 1) FGE_EQ (F, B, C, 2) FGE_EQ (F, B, C, 3) FGE_EQ (F, B, C, 4) FGE_EQ (F, B, C, 5) FGE_EQ (F, B, C, 6) \
    FGE_EQ (F, B, C, 7) FGE_EQ (F, B, C, 8) FGE_EQ (F, B, C, 9) FGE_EQ (F, B, C, 10) FGE_EQ (F, B, C, 11) FGE_EQ (F, B, C, 12) \
    FGE_EQ (F, B, C, 13) FGE_EQ (F, B, C, 14) FGE_EQ (F, B, C, 15) FGE_EQ (F, B, C, 16) \
    FGE_DEQ (F, B, C, 1) FGE_DEQ (F, B, C, 2) FGE_DEQ (F, B, C, 3) FGE_DEQ (F, B, C, 4) \
    FGE_MB (F, B, C) FGE_MBB (F, B, C, 1) FGE_MBB (F, B, C, 2) FGE_MBB (F, B, C, 3) FGE_MBB (F, B, C, 4) \
    FGE_SPEC (F, B, C) FGE_STW (F, B, C) \
    FGE_CMP (F, B, C, 1) FGE_CMP (F, B, C, 2) FGE_CMP (F, B, C, 3) FGE_CMP (F, B, C, 4) \
    FGE_TS (F, B, C, 1, 1) FGE_TS (F, B, C, 2, 2) FGE_TS (F, B, C, 3, 3) FGE_TS (F, B, C, 4, 4) FGE_TS (F, B, C, 5, 5) \
    FGE_CLP (F, B, C, 1) FGE_CLP (F, B, C, 2) FGE_LIM (F, B, C, 1) FGE_LIM (F, B, C, 2) FGE_DYNG (F, B, C) \
    /* ================= MODULE 09 - MODULATION: MASTER MACROS (sources only - no DSP reads them), LFO 1-8, STEP SEQ, RANDOM 1-2 ================= */ \
    FGE_MACRO (F, impact, "impact", "IMPACT") FGE_MACRO (F, body, "body", "BODY") FGE_MACRO (F, tail, "tail", "TAIL") FGE_MACRO (F, pitch, "pitch", "PITCH") \
    FGE_MACRO (F, grit, "grit", "GRIT") FGE_MACRO (F, scream, "scream", "SCREAM") FGE_MACRO (F, weight, "weight", "WEIGHT") FGE_MACRO (F, chaos, "chaos", "CHAOS") \
    FGE_MACRO (F, user1, "user1", "USER 1") FGE_MACRO (F, user2, "user2", "USER 2") FGE_MACRO (F, user3, "user3", "USER 3") FGE_MACRO (F, user4, "user4", "USER 4") \
    FGE_LFO (F, B, C, 1) FGE_LFO (F, B, C, 2) FGE_LFO (F, B, C, 3) FGE_LFO (F, B, C, 4) FGE_LFO (F, B, C, 5) FGE_LFO (F, B, C, 6) FGE_LFO (F, B, C, 7) FGE_LFO (F, B, C, 8) \
    FGE_SEQ (F, B, C) FGE_RND (F, B, C, 1) FGE_RND (F, B, C, 2) \
    F (modMovement,  "mod_movement",    "MOVEMENT",                Unit::Pct,   0.f,   2.f,   1.f,   1.f,   FMod) \
    /* module 09 part 2: MIDI CC 1-4, AUDIO FOLLOWER, CUSTOM LFO interpolation, MACRO MORPH */ \
    FGE_CC (F, 1, 1.f) FGE_CC (F, 2, 74.f) FGE_CC (F, 3, 71.f) FGE_CC (F, 4, 11.f) \
    C (folSource,    "fol_source",      "Follower Source",         folSources, 0, FNone) \
    C (folDetect,    "fol_detect",      "Follower Detection",      folDetects, 0, FNone) \
    F (folAttack,    "fol_attack",      "Follower Attack",         Unit::Ms,    0.1f, 200.f,  2.f,  10.f,   FMod) \
    F (folRelease,   "fol_release",     "Follower Release",        Unit::Ms,    1.f, 2000.f, 80.f, 100.f,   FMod) \
    F (folGain,      "fol_gain",        "Follower Input Gain",     Unit::Db,   -24.f,  24.f,  0.f,   0.f,   FMod) \
    F (folThresh,    "fol_threshold",   "Follower Threshold",      Unit::Db,   -80.f,   0.f, -40.f,  0.f,   FMod) \
    F (folRange,     "fol_range",       "Follower Range",          Unit::Db,     3.f,  60.f,  30.f, 20.f,   FMod) \
    F (folSens,      "fol_sensitivity", "Follower Gate",           Unit::Pct,    0.f,   0.5f, 0.02f, 0.f,   FMod) \
    F (folSmooth,    "fol_smooth",      "Follower Smoothing",      Unit::Ms,     0.f, 200.f,   0.f,  20.f,   FMod) \
    C (lfo1Interp,   "lfo1_interp",     "LFO 1 Custom Interpolation", lfoInterps, 0, FNone) C (lfo2Interp, "lfo2_interp", "LFO 2 Custom Interpolation", lfoInterps, 0, FNone) \
    C (lfo3Interp,   "lfo3_interp",     "LFO 3 Custom Interpolation", lfoInterps, 0, FNone) C (lfo4Interp, "lfo4_interp", "LFO 4 Custom Interpolation", lfoInterps, 0, FNone) \
    C (lfo5Interp,   "lfo5_interp",     "LFO 5 Custom Interpolation", lfoInterps, 0, FNone) C (lfo6Interp, "lfo6_interp", "LFO 6 Custom Interpolation", lfoInterps, 0, FNone) \
    C (lfo7Interp,   "lfo7_interp",     "LFO 7 Custom Interpolation", lfoInterps, 0, FNone) C (lfo8Interp, "lfo8_interp", "LFO 8 Custom Interpolation", lfoInterps, 0, FNone) \
    B (macroMorphOn, "macro_morph_on",  "Macro Morph On",          false, FGlobal) \
    F (macroMorph,   "macro_morph",     "Macro Morph",             Unit::Pct,    0.f,   1.f,   0.f,   0.f,   FGlobal) \
    /* ================= MODULE 10 - ADVANCED SAMPLE ENGINE: 8 sample slots (the audio itself is state data, SAMPLES) ================= */ \
    FGE_SMP (F, B, C, 1) FGE_SMP (F, B, C, 2) FGE_SMP (F, B, C, 3) FGE_SMP (F, B, C, 4) FGE_SMP (F, B, C, 5) FGE_SMP (F, B, C, 6) FGE_SMP (F, B, C, 7) FGE_SMP (F, B, C, 8) \
    /* ================= MODULE 11 - STEREO & SPATIAL ENGINE: one unit per group (PUNCH ... CUSTOM) + MASTER ================= */ \
    FGE_SPC (F, B, C, Punch, "punch", "Punch", 1.f, true) FGE_SPC (F, B, C, Body, "body", "Body", 1.f, false) FGE_SPC (F, B, C, Tail, "tail", "Tail", 1.2f, false) \
    FGE_SPC (F, B, C, Sub, "sub", "Sub", 0.f, true) FGE_SPC (F, B, C, Tex, "texture", "Texture", 1.3f, false) FGE_SPC (F, B, C, Cust, "custom", "Custom", 1.f, false) \
    FGE_SPC (F, B, C, Master, "master", "Master", 1.f, false) \
    B (spcSubLock,   "spc_sub_mono_lock", "Sub Mono Lock",         true, FNone) \
    /* ================= MODULE 12 - MASTER OUTPUT (the level = core_master) ================= */ \
    B (masterMute,     "master_mute",          "Master Mute",          false, FGlobal) \
    B (masterBypass,   "master_bypass",        "Master Bypass",        false, FGlobal) \
    C (masterOutMode,  "master_output_mode",   "Output Mode",          outModes, 0, FGlobal) \
    B (masterSafeClip, "master_safety_clip",   "Safety Clip",          false, FGlobal) \
    B (masterSafeLim,  "master_safety_limiter","Safety Limiter",       false, FGlobal) \
    /* ================= MODULE 14 (part) - the kick ends where the MIDI note ends ================= */ \
    C (coreNoteCut,    "core_note_cut",        "Kick End",             noteCutModes, 1, FGlobal) \
    /* ================= MODULE 14 - KICK LENGTH ENGINE ================= */ \
    C (lenSync,        "len_sync",             "Length Sync",          lenSyncs, 0, FGlobal) \
    F (lenFollowPunch, "len_follow_punch",     "Punch Follows Length", Unit::Pct, 0.f, 1.f, 0.f,  0.f, FNone) \
    F (lenFollowBody,  "len_follow_body",      "Body Follows Length",  Unit::Pct, 0.f, 1.f, 0.5f, 0.f, FNone) \
    F (lenFollowTail,  "len_follow_tail",      "Tail Follows Length",  Unit::Pct, 0.f, 1.f, 1.f,  0.f, FNone) \
    F (lenFollowSub,   "len_follow_sub",       "Sub Follows Length",   Unit::Pct, 0.f, 1.f, 1.f,  0.f, FNone) \
    /* ================= owner 2026-11-09: the TOK (pitch START) at a FIXED pitch while the tail lands on the played note ================= */ \
    C (peStartMode,    "pe_start_mode",        "Tok Pitch Mode",       tokModes, 0, FNone) \
    /* ================= owner 2026-11-09: PUNCH / TOK -> TAIL (two parts): PUNCH = TRANSIENT + TOK CORE before the tail ================= */ \
    C (punchMode,      "punch_mode",           "Punch Mode",           punchModes, 0, FNone) \
    C (punchNoteMode,  "punch_note_mode",      "Tok Note Mode",        tokNoteModes, 0, FNone) \
    F (punchOverlap,   "punch_overlap",        "Tok To Tail Overlap",  Unit::Ms,  0.f,  60.f,  20.f,  15.f, FNone) \
    F (punchTrLevel,   "punch_transient",      "Tok Transient",        Unit::Pct, 0.f,   1.f,   0.f,   0.f, FMod) \
    F (punchTrLength,  "punch_transient_len",  "Tok Transient Length", Unit::Ms,  0.2f, 10.f,   1.5f,  2.f, FNone) \
    F (punchTrTone,    "punch_transient_tone", "Tok Transient Tone",   Unit::Hz,  500.f, 16000.f, 5000.f, 4000.f, FMod) \
    /* ================= owner 2026-11-10: TOK LENGTH per style, TAIL START MODE, SUB START, the tok's own decay / pitch bend / OFFSET ================= */ \
    C (tailStartMode,  "tail_start_mode",      "Tail Start Mode",      tailStartModes, 0, FNone) \
    F (tailStart,      "tail_start",           "Tail Start",           Unit::Ms,  0.f, 300.f, 100.f, 80.f, FNone) \
    F (punchTokDecay,  "punch_tok_decay",      "Tok Decay",            Unit::Db, -24.f,  0.f,   0.f,   0.f, FMod) \
    F (punchTokBend,   "punch_tok_bend",       "Tok Pitch Bend",       Unit::Semi, -24.f, 24.f, 0.f,   0.f, FMod) \
    F (punchNoteOffset,"punch_note_offset",    "Tok Note Offset",      Unit::Semi, -24.f, 36.f, 12.f,  0.f, FNone) \
    /* ================= owner 2026-11-12: the EARLY kick - a room on the tail BEFORE its distortion ================= */ \
    F (tailRoom,       "tail_room",            "Tail Room",            Unit::Pct, 0.f, 1.f, 0.f, 0.f, FMod) \
    F (tailRoomDecay,  "tail_room_decay",      "Tail Room Decay",      Unit::Ms,  80.f, 1500.f, 450.f, 400.f, FNone) \
    F (tailRoomTone,   "tail_room_tone",       "Tail Room Tone",       Unit::Hz,  500.f, 16000.f, 5000.f, 3000.f, FNone) \
    /* owner 2026-11-12: the euphoric CRACK - the room also on the tok (before its distortion) + a pre-delay */ \
    C (tailRoomInput,  "tail_room_input",      "Tail Room Input",      roomInputs, 0, FNone) \
    F (tailRoomDelay,  "tail_room_delay",      "Tail Room Delay",      Unit::Ms,  0.f, 300.f, 0.f, 80.f, FNone) \
    /* owner 2026-11-12: TAIL COLOR - the EQ after the tail's distortion chooses which harmonics stay (BOOM / GRRRAAANG / KRAAASH) */ \
    F (tailColorGain,  "tail_color_gain",      "Tail Color Gain",      Unit::Db, -12.f, 18.f, 0.f, 0.f, FMod) \
    F (tailColorFreq,  "tail_color_freq",      "Tail Color Freq",      Unit::Hz,  60.f, 8000.f, 500.f, 600.f, FMod) \
    F (tailColorQ,     "tail_color_q",         "Tail Color Q",         Unit::None, 0.3f, 8.f, 2.f, 1.5f, FNone) \
    C (tailColorTrack, "tail_color_track",     "Tail Color Track",     colorTracks, 0, FNone) \
    F (tailColorHarm,  "tail_color_harm",      "Tail Color Harmonic",  Unit::None, 1.f, 32.f, 8.f, 0.f, FNone) \
    /* ================= owner 2026-11-14 ("no kurwa mamy to"): the SHAPED PUNCH (Eternize framework) - punch_mode SHAPED ================= */ \
    C (pshSource,      "psh_source",           "Shaped Source",        pshSources, 0, FNone) \
    F (pshTranspose,   "psh_transpose",        "Shaped Transpose",     Unit::Semi, -12.f, 24.f, 14.f, 0.f, FNone) \
    F (pshMidFreq,     "psh_mid_freq",         "Shaped Mid Freq",      Unit::Hz,  300.f, 4000.f, 1000.f, 1000.f, FNone) \
    F (pshMidGain,     "psh_mid_gain",         "Shaped Mid Gain",      Unit::Db,  0.f, 24.f, 12.f, 0.f, FNone) \
    F (pshDrive,       "psh_drive",            "Punch Drive (Euphoric)",         Unit::Db,  0.f, 40.f, 24.f, 0.f, FNone) \
    F (pshAsym,        "psh_asym",             "Shaped Asymmetry",     Unit::Pct, 0.f, 1.f, 0.5f, 0.f, FNone) \
    F (pshTape,        "psh_tape",             "Shaped Tape Stop",     Unit::Pct, 0.f, 0.9f, 0.5f, 0.f, FNone) \
    F (pshTapeStart,   "psh_tape_start",       "Shaped Tape Start",    Unit::Pct, 0.f, 0.9f, 0.35f, 0.f, FNone) \
    F (pshSpike,       "psh_spike",            "Shaped Spike",         Unit::Ms,  1.f, 30.f, 6.f, 0.f, FNone) \
    F (pshBody,        "psh_body",             "Shaped Body Level",    Unit::Pct, 0.f, 1.f, 0.55f, 0.f, FNone) \
    F (pshBodyMs,      "psh_body_ms",          "Shaped Body Time",     Unit::Ms,  15.f, 250.f, 70.f, 80.f, FNone) \
    F (pshEnd,         "psh_end",              "Shaped End",           Unit::Ms,  30.f, 400.f, 140.f, 150.f, FNone) \
    F (pshLowCut,      "psh_low_cut",          "Shaped Low Cut",       Unit::Hz,  40.f, 1200.f, 250.f, 300.f, FNone) \
    F (pshClick,       "psh_click",            "Shaped Click",         Unit::Pct, 0.f, 1.f, 0.5f, 0.f, FNone) \
    F (pshSub,         "psh_sub",              "Shaped Sub",           Unit::Pct, 0.f, 1.5f, 0.9f, 0.f, FNone) \
    F (pshSubDelay,    "psh_sub_delay",        "Shaped Sub Delay",     Unit::Ms,  0.f, 80.f, 25.f, 0.f, FNone) \
    F (pshVerb,        "psh_verb",             "Shaped Reverb",        Unit::Pct, 0.f, 0.6f, 0.12f, 0.f, FNone) \
    B (pshTonalOnly,   "psh_tonal_only",       "Shaped Tonal Only",    false, FNone) \
    /* owner 2026-11-14: the PUNCH ENGINE = TONAL + CLICK + SUB PUNCH (+ BODY / TAIL) with its own blend */ \
    F (pshTonal,       "psh_tonal",            "Shaped Tonal Level",   Unit::Pct, 0.f, 1.5f, 1.f, 0.f, FNone) \
    F (pshClickLen,    "psh_click_len",        "Shaped Click Length",  Unit::Ms,  1.f, 30.f, 6.f, 0.f, FNone) \
    F (pshClickTone,   "psh_click_tone",       "Shaped Click Tone",    Unit::Hz,  1500.f, 16000.f, 8000.f, 6000.f, FNone) \
    C (pshSubWave,     "psh_sub_wave",         "Shaped Sub Wave",      pshSubWaves, 0, FNone) \
    F (pshSubStart,    "psh_sub_start",        "Shaped Sub Start",     Unit::Semi, 0.f, 36.f, 14.f, 0.f, FNone) \
    F (pshSubDrop,     "psh_sub_drop",         "Shaped Sub Drop",      Unit::Ms,  2.f, 200.f, 20.f, 30.f, FNone) \
    F (pshSubDecay,    "psh_sub_decay",        "Shaped Sub Decay",     Unit::Ms,  60.f, 800.f, 300.f, 300.f, FNone) \
    /* owner 2026-11-14: the PVC model of the PUNCH ENGINE (KLOENK) - source -> resonance / ring / flanger / comb -> blend -> comp -> drive -> EQ -> shaper */ \
    C (pvcSource,      "pvc_source",           "PVC Source",           pvcSources, 0, FNone) \
    F (pvcPitch,       "pvc_pitch",            "PVC Pitch",            Unit::Hz,  60.f, 600.f, 150.f, 150.f, FNone) \
    F (pvcResFreq,     "pvc_res_freq",         "PVC Resonance Freq",   Unit::Hz,  150.f, 2500.f, 1200.f, 800.f, FNone) \
    F (pvcResQ,        "pvc_res_q",            "PVC Resonance Q",      Unit::None, 1.f, 30.f, 8.f, 8.f, FNone) \
    F (pvcResAmount,   "pvc_res_amount",       "PVC Resonance Amount", Unit::Pct, 0.f, 1.f, 0.7f, 0.f, FNone) \
    C (pvcMaterial,    "pvc_material",         "PVC Material",         pvcMaterials, 1, FNone) \
    F (pvcMix,         "pvc_mix",              "PVC Blend",            Unit::Pct, 0.f, 1.f, 0.5f, 0.f, FNone) \
    F (pvcRingRatio,   "pvc_ring_ratio",       "PVC Ring Ratio",       Unit::None, 0.25f, 8.f, 2.f, 2.f, FNone) \
    F (pvcComp,        "pvc_comp",             "PVC Compressor",       Unit::Pct, 0.f, 1.f, 0.6f, 0.f, FNone) \
    F (pvcDrive,       "pvc_drive",            "Punch Drive (PVC)",            Unit::Db,  0.f, 40.f, 20.f, 0.f, FNone) \
    F (pvcSat,         "pvc_sat",              "PVC Saturation",       Unit::Pct, 0.f, 1.f, 0.3f, 0.f, FNone) \
    F (pvcAsym,        "pvc_asym",             "PVC Asymmetry",        Unit::Pct, 0.f, 1.f, 0.4f, 0.f, FNone) \
    F (pvcLowMid,      "pvc_low_mid",          "PVC Low Mid",          Unit::Db,  -12.f, 12.f, 0.f, 0.f, FNone) \
    F (pvcMid,         "pvc_mid",              "PVC Mid",              Unit::Db,  -12.f, 12.f, 3.f, 0.f, FNone) \
    F (pvcHighMid,     "pvc_high_mid",         "PVC High Mid",         Unit::Db,  -12.f, 12.f, 0.f, 0.f, FNone) \
    F (pvcAttack,      "pvc_attack",           "PVC Attack",           Unit::Ms,  0.f, 10.f, 0.5f, 0.f, FNone) \
    F (pvcLength,      "pvc_length",           "PVC Punch Length",     Unit::Ms,  10.f, 300.f, 70.f, 80.f, FNone) \
    F (pvcDecay,       "pvc_decay",            "PVC Decay",            Unit::Ms,  5.f, 300.f, 40.f, 50.f, FNone) \
    /* owner 2026-11-14: TAIL ENGINE GATED (the PVC tail: gated bass, pre-comp, moving resonant filter, gate END / PATTERN) */ \
    C (tailEngine,     "tail_engine",          "Tail Engine",          tailEngines, 0, FNone) \
    F (gtComp,         "gt_comp",              "Gated Pre-Comp",       Unit::Pct, 0.f, 1.f, 0.5f, 0.f, FNone) \
    C (gtGate,         "gt_gate",              "Gated Gate Mode",      gtGateModes, 0, FNone) \
    F (gtGateLen,      "gt_gate_len",          "Gated Gate Length",    Unit::Ms,  40.f, 1000.f, 260.f, 260.f, FNone) \
    F (gtGateDepth,    "gt_gate_depth",        "Gated Gate Depth",     Unit::Pct, 0.f, 1.f, 0.9f, 0.f, FNone) \
    C (gtGateDiv,      "gt_gate_div",          "Gated Gate Rate",      gtGateDivs, 1, FNone) \
    F (gtFilter,       "gt_filter",            "Gated Filter",         Unit::Hz,  80.f, 12000.f, 2000.f, 1500.f, FNone) \
    F (gtReso,         "gt_reso",              "Gated Resonance",      Unit::None, 0.5f, 10.f, 2.f, 2.f, FNone) \
    F (gtMoveRate,     "gt_move_rate",         "Gated Movement Rate",  Unit::Hz,  0.2f, 30.f, 6.f, 6.f, FNone) \
    F (gtMoveDepth,    "gt_move_depth",        "Gated Movement Depth", Unit::Pct, 0.f, 1.f, 0.3f, 0.f, FNone) \
    /* owner 2026-11-14 (from his 2 PVC samples): PVC PUNCH model TUBE = 2 tube tones + a pipe comb, a pitch jump at the start ("ciup"), a drop at the end, a phaser, brightness */ \
    C (pvcModel,       "pvc_model",            "PVC Model",            pvcModels, 1, FNone) \
    F (pvcTubeHz,      "pvc_tube_hz",          "PVC Tube Pitch",       Unit::Hz,  200.f, 2500.f, 1120.f, 900.f, FNone) \
    F (pvcTubeComb,    "pvc_tube_comb",        "PVC Tube Comb",        Unit::Pct, 0.f, 1.f, 0.3f, 0.f, FNone) \
    F (pvcJump,        "pvc_jump",             "PVC Start Jump",       Unit::Semi, 0.f, 24.f, 6.f, 0.f, FNone) \
    F (pvcDrop,        "pvc_drop",             "PVC End Drop",         Unit::Semi, -36.f, 0.f, -12.f, 0.f, FNone) \
    F (pvcDropTime,    "pvc_drop_time",        "PVC Drop Time",        Unit::Ms,  5.f, 200.f, 100.f, 60.f, FNone) \
    F (pvcPhaser,      "pvc_phaser",           "PVC Phaser",           Unit::Pct, 0.f, 1.f, 0.5f, 0.f, FNone) \
    C (pvcPhMode,      "pvc_ph_mode",          "PVC Phaser Mode",      pvcPhModes, 0, FNone) \
    F (pvcPhRate,      "pvc_ph_rate",          "PVC Phaser Rate",      Unit::Hz,  0.5f, 20.f, 4.f, 4.f, FNone) \
    F (pvcPhFb,        "pvc_ph_fb",            "PVC Phaser Feedback",  Unit::Pct, 0.f, 0.9f, 0.7f, 0.f, FNone) \
    F (pvcBright,      "pvc_bright",           "PVC Brightness",       Unit::Hz,  1500.f, 16000.f, 7500.f, 6000.f, FNone) \
    /* owner 2026-11-14: TAIL ENGINE PVC (his spec): SOURCE (+ pitch, resonance) -> REVERB (the material) -> HIGH CUT -> DRIVE 1 -> CLIP -> GATE -> DRIVE 2 -> SPECTRUM -> MONO LOW / STEREO HIGH -> FINAL SHAPE */ \
    C (ptSource,       "pt_source",            "PVC Tail Source",      ptSources, 0, FNone) \
    F (ptStart,        "pt_start",             "PVC Tail Start Pitch", Unit::Semi, 0.f, 36.f, 7.f, 0.f, FNone) \
    F (ptHold,         "pt_hold",              "PVC Tail Pitch Hold",  Unit::Ms,  0.f, 200.f, 0.f, 40.f, FNone) \
    F (ptDropTime,     "pt_drop_time",         "PVC Tail Drop Time",   Unit::Ms,  2.f, 300.f, 30.f, 40.f, FNone) \
    F (ptRoot,         "pt_root",              "PVC Tail Root",        Unit::Semi, -24.f, 24.f, 0.f, 0.f, FNone) \
    F (ptSlide,        "pt_slide",             "PVC Tail Slide",       Unit::Semi, -24.f, 0.f, 0.f, 0.f, FNone) \
    F (ptResFreq,      "pt_res_freq",          "PVC Tail Res Freq",    Unit::Hz,  40.f, 2000.f, 300.f, 300.f, FNone) \
    F (ptResQ,         "pt_res_q",             "PVC Tail Res Q",       Unit::None, 0.5f, 20.f, 4.f, 4.f, FNone) \
    F (ptResAmount,    "pt_res_amount",        "PVC Tail Res Amount",  Unit::Pct, 0.f, 1.f, 0.f, 0.f, FNone) \
    F (ptRevSize,      "pt_rev_size",          "PVC Tail Reverb Size", Unit::Pct, 0.3f, 2.f, 1.f, 1.f, FNone) \
    F (ptRevDecay,     "pt_rev_decay",         "PVC Tail Reverb Decay", Unit::Ms, 100.f, 4000.f, 1200.f, 1000.f, FNone) \
    F (ptRevPre,       "pt_rev_pre",           "PVC Tail Pre-delay",   Unit::Ms,  0.f, 100.f, 0.f, 20.f, FNone) \
    F (ptRevCut,       "pt_rev_cut",           "PVC Tail High Cut",    Unit::Hz,  60.f, 8000.f, 450.f, 400.f, FNone) \
    F (ptRevWet,       "pt_rev_wet",           "PVC Tail Reverb Wet",  Unit::Pct, 0.f, 1.f, 1.f, 0.f, FNone) \
    F (ptDrive1,       "pt_drive1",            "Tail Drive 1 (PVC)",     Unit::Db,  0.f, 30.f, 18.f, 0.f, FNone) \
    F (ptClip,         "pt_clip",              "PVC Tail Clip",        Unit::Pct, 0.f, 1.f, 0.7f, 0.f, FNone) \
    F (ptDrive2,       "pt_drive2",            "Tail Drive 2 (PVC)",     Unit::Db,  0.f, 30.f, 16.f, 0.f, FNone) \
    F (ptAsym,         "pt_asym",              "PVC Tail Asymmetry",   Unit::Pct, 0.f, 1.f, 0.2f, 0.f, FNone) \
    C (ptGateCurve,    "pt_gate_curve",        "PVC Tail Gate Curve",  ptGateCurves, 0, FNone) \
    F (ptMovement,     "pt_movement",          "PVC Tail Movement",    Unit::Pct, 0.f, 1.f, 0.5f, 0.f, FNone) \
    F (ptLow,          "pt_low",               "PVC Tail Low",         Unit::Db,  -12.f, 12.f, 0.f, 0.f, FNone) \
    F (ptLowMid,       "pt_low_mid",           "PVC Tail Low Mid",     Unit::Db,  -12.f, 12.f, 0.f, 0.f, FNone) \
    F (ptMid,          "pt_mid",               "PVC Tail Mid",         Unit::Db,  -12.f, 12.f, 0.f, 0.f, FNone) \
    F (ptHigh,         "pt_high",              "PVC Tail High",        Unit::Db,  -12.f, 12.f, 0.f, 0.f, FNone) \
    F (ptMonoBelow,    "pt_mono_below",        "PVC Tail Mono Below",  Unit::Hz,  60.f, 400.f, 150.f, 150.f, FNone) \
    F (ptWidth,        "pt_width",             "PVC Tail Width",       Unit::Pct, 0.f, 1.f, 0.8f, 0.f, FNone) \
    F (ptSide,         "pt_side",              "PVC Tail Side Amount", Unit::Pct, 0.f, 1.f, 0.5f, 0.f, FNone) \
    F (ptDelay,        "pt_delay",             "PVC Tail Start",       Unit::Ms,  0.f, 400.f, 170.f, 150.f, FNone) \
    F (ptAttack,       "pt_attack",            "PVC Tail Attack",      Unit::Ms,  0.f, 50.f, 6.f, 10.f, FNone) \
    F (ptLength,       "pt_length",            "PVC Tail Length",      Unit::Ms,  40.f, 1000.f, 330.f, 300.f, FNone) \
    F (ptFade,         "pt_fade",              "PVC Tail Fade",        Unit::Ms,  1.f, 100.f, 5.f, 10.f, FNone) \
    /* owner 2026-11-14 (zaag: "tail mocno drapiący i narastający"; OPS zaag kicks: the highs rise ~6 dB over the tail) */ \
    F (ptGrow,         "pt_grow",              "Tail Drive Grow",      Unit::Db,  0.f, 24.f, 0.f, 0.f, FNone) \
    /* owner 2026-11-14: TAIL ENGINE ZAAG (OPS zaag kicks + his picks: one huge bass from 0 ms, PIEP then TRASK, a reverb on the punch) */ \
    F (zgStart, "zg_start", "Tail Pitch Start (Zaag)", Unit::Semi, 0.f, 36.f, 12.f, 0.f, FNone) \
    F (zgDrop, "zg_drop", "Tail Drop Time (Zaag)", Unit::Ms, 3.f, 300.f, 100.f, 80.f, FNone) \
    F (zgSaw, "zg_saw", "Tail Saw A (Zaag)", Unit::Pct, 0.f, 1.f, 0.15f, 0.f, FNone) \
    F (zgDrive, "zg_drive", "Tail Drive (Zaag)", Unit::Db, 0.f, 40.f, 12.f, 0.f, FNone) \
    F (zgDirt, "zg_dirt", "Tail Dirt (Zaag)", Unit::Pct, 0.f, 0.3f, 0.09f, 0.f, FNone) \
    F (zgDirtTone, "zg_dirt_tone", "Tail Dirt Tone (Zaag)", Unit::Hz, 1000.f, 12000.f, 9000.f, 5000.f, FNone) \
    F (zgSub, "zg_sub", "Tail Sub Amount (Zaag)", Unit::Pct, 0.f, 2.f, 1.0f, 0.f, FNone) \
    F (zgPress, "zg_press", "Tail Soft Clip (Zaag)", Unit::Pct, 0.5f, 5.f, 1.5f, 0.f, FNone) \
    F (zgWidth, "zg_width", "Tail Width (Zaag)", Unit::Pct, 0.f, 2.f, 0.8f, 0.f, FNone) \
    F (zgClick, "zg_click", "Punch Click (Zaag)", Unit::Pct, 0.f, 1.f, 0.5f, 0.f, FNone) \
    F (zgPiep, "zg_piep", "Punch Piep (Zaag)", Unit::Pct, 0.f, 1.f, 0.6f, 0.f, FNone) \
    F (zgPiepHz, "zg_piep_hz", "Punch Piep Pitch (Zaag)", Unit::Hz, 300.f, 4000.f, 1400.f, 1400.f, FNone) \
    F (zgPiepMs, "zg_piep_ms", "Punch Piep Length (Zaag)", Unit::Ms, 3.f, 80.f, 15.f, 15.f, FNone) \
    F (zgTrask, "zg_trask", "Punch Trask (Zaag)", Unit::Pct, 0.f, 1.f, 0.7f, 0.f, FNone) \
    F (zgTraskDelay, "zg_trask_delay", "Punch Trask Delay (Zaag)", Unit::Ms, 0.f, 60.f, 15.f, 15.f, FNone) \
    F (zgTraskMs, "zg_trask_ms", "Punch Trask Length (Zaag)", Unit::Ms, 5.f, 120.f, 40.f, 40.f, FNone) \
    F (zgVerb, "zg_verb", "Punch Reverb (Zaag)", Unit::Pct, 0.f, 4.f, 2.f, 0.f, FNone) \
    F (zgVerbDecay, "zg_verb_decay", "Punch Reverb Decay (Zaag)", Unit::Ms, 200.f, 4000.f, 1600.f, 1200.f, FNone) \
    F (zgVerbSize, "zg_verb_size", "Punch Reverb Size (Zaag)", Unit::Pct, 0.3f, 2.f, 1.2f, 1.f, FNone) \
    F (zgVerbSend, "zg_verb_send", "Punch Reverb Send (Zaag)", Unit::Ms, 10.f, 200.f, 80.f, 60.f, FNone) \
    F (zgVerbPre, "zg_verb_pre", "Punch Reverb Pre-delay (Zaag)", Unit::Ms, 0.f, 60.f, 0.f, 20.f, FNone) \
    F (zgVerbGate, "zg_verb_gate", "Punch Reverb Gate (Zaag)", Unit::Ms, 0.f, 400.f, 0.f, 150.f, FNone) \
    F (zgVerbDamp, "zg_verb_damp", "Punch Reverb Brightness (Zaag)", Unit::Hz, 1000.f, 12000.f, 4500.f, 4500.f, FNone) \
    F (zgVerbLowCut, "zg_verb_low_cut", "Punch Reverb Low Cut (Zaag)", Unit::Hz, 100.f, 2000.f, 400.f, 400.f, FNone) \
    /* owner 2026-11-15: the ZAAG TAIL rebuilt per his spec (2 saws, pitch, 3 serial stages, squash + soft clip, filter movement, sub support, shape, macros) */ \
    C (zgSawbOct, "zg_sawb_oct", "Tail Saw B Octave (Zaag)", zgOcts, 1, FNone) \
    F (zgSawbDetune, "zg_sawb_detune", "Tail Saw B Detune (Zaag)", Unit::None, 0.f, 50.f, 7.f, 10.f, FNone) \
    F (zgSawbLevel, "zg_sawb_level", "Tail High Saw Level (Zaag)", Unit::Pct, 0.f, 1.f, 0.25f, 0.f, FNone) \
    F (zgCurve, "zg_curve", "Tail Pitch Curve (Zaag)", Unit::Pct, 0.f, 1.f, 0.6f, 0.f, FNone) \
    F (zgRoot, "zg_root", "Tail Root (Zaag)", Unit::Semi, -24.f, 24.f, 0.f, 0.f, FNone) \
    F (zgLowCtrl, "zg_low_ctrl", "Tail Low Control (Zaag)", Unit::Pct, 0.f, 1.f, 0.6f, 0.f, FNone) \
    F (zgS1Fund, "zg_s1_fund", "Tail Fundamental Boost (Zaag)", Unit::Db, 0.f, 12.f, 8.f, 0.f, FNone) \
    F (zgS1MidHz, "zg_s1_mid_hz", "Tail Stage 1 Mid Freq (Zaag)", Unit::Hz, 200.f, 4000.f, 800.f, 800.f, FNone) \
    F (zgS1Mid, "zg_s1_mid", "Tail Mid Boost (Zaag)", Unit::Db, -6.f, 12.f, 2.5f, 0.f, FNone) \
    F (zgS1LowCut, "zg_s1_low_cut", "Tail Stage 1 Low Cut (Zaag)", Unit::Hz, 10.f, 300.f, 10.f, 60.f, FNone) \
    F (zgS1Drive, "zg_s1_drive", "Tail Dist 1 Drive (Zaag)", Unit::Db, 0.f, 24.f, 20.f, 0.f, FNone) \
    F (zgS1Asym, "zg_s1_asym", "Tail Stage 1 Asymmetry (Zaag)", Unit::Pct, 0.f, 1.f, 0.f, 0.f, FNone) \
    F (zgS1Curve, "zg_s1_curve", "Tail Dist 1 Hardness (Zaag)", Unit::Pct, 0.f, 1.f, 0.8f, 0.f, FNone) \
    F (zgS2Low, "zg_s2_low", "Tail Stage 2 Low (Zaag)", Unit::Db, -12.f, 12.f, 0.f, 0.f, FNone) \
    F (zgS2LowMid, "zg_s2_low_mid", "Tail Stage 2 Low Mid (Zaag)", Unit::Db, -12.f, 12.f, 0.f, 0.f, FNone) \
    F (zgS2Mid, "zg_s2_mid", "Tail Stage 2 Mid (Zaag)", Unit::Db, -12.f, 12.f, 0.f, 0.f, FNone) \
    F (zgS2HiMid, "zg_s2_hi_mid", "Tail Stage 2 High Mid (Zaag)", Unit::Db, -12.f, 12.f, 0.f, 0.f, FNone) \
    F (zgS2Drive, "zg_s2_drive", "Tail Dist 2 Drive (Zaag)", Unit::Db, 0.f, 30.f, 10.f, 0.f, FNone) \
    F (zgS3Asym, "zg_s3_asym", "Tail Dist 3 Asymmetry (Zaag)", Unit::Pct, 0.f, 1.f, 0.f, 0.f, FNone) \
    F (zgBits, "zg_bits", "Tail Bit Reduction (Zaag)", Unit::Pct, 0.f, 0.2f, 0.f, 0.f, FNone) \
    F (zgFold, "zg_fold", "Tail Fold (Zaag)", Unit::Pct, 0.f, 1.f, 0.f, 0.f, FNone) \
    F (zgSquash, "zg_squash", "Tail Sub Push (Zaag)", Unit::Pct, 0.f, 1.f, 0.2f, 0.f, FNone) \
    F (zgFinalTone, "zg_final_tone", "Tail High Enhance (Zaag)", Unit::None, -1.f, 1.f, 0.5f, 0.f, FNone) \
    F (zgKnee, "zg_knee", "Tail Clip Knee (Zaag)", Unit::Pct, 0.f, 1.f, 0.5f, 0.f, FNone) \
    C (zgFltType, "zg_flt_type", "Tail Filter Type (Zaag)", zgFltTypes, 0, FNone) \
    F (zgFltStart, "zg_flt_start", "Tail Filter Start (Zaag)", Unit::Hz, 200.f, 20000.f, 1500.f, 3000.f, FNone) \
    F (zgFltEnd, "zg_flt_end", "Tail Filter End (Zaag)", Unit::Hz, 200.f, 20000.f, 14000.f, 3000.f, FNone) \
    F (zgFltTime, "zg_flt_time", "Tail Filter Time (Zaag)", Unit::Ms, 20.f, 800.f, 250.f, 250.f, FNone) \
    F (zgFltCurve, "zg_flt_curve", "Tail Filter Curve (Zaag)", Unit::Pct, 0.f, 1.f, 0.5f, 0.f, FNone) \
    F (zgFltReso, "zg_flt_reso", "Tail Filter Resonance (Zaag)", Unit::None, 0.5f, 10.f, 1.f, 2.f, FNone) \
    F (zgFltLfo, "zg_flt_lfo", "Tail Filter LFO (Zaag)", Unit::Pct, 0.f, 1.f, 0.f, 0.f, FNone) \
    F (zgFltLfoRate, "zg_flt_lfo_rate", "Tail Filter LFO Rate (Zaag)", Unit::Hz, 0.5f, 20.f, 5.f, 5.f, FNone) \
    C (zgSubSrc, "zg_sub_src", "Tail Sub Source (Zaag)", zgSubSrcs, 1, FNone) \
    F (zgSubFreq, "zg_sub_freq", "Tail Sub Freq (Zaag)", Unit::Hz, 60.f, 300.f, 130.f, 150.f, FNone) \
    F (zgSubDecay, "zg_sub_decay", "Tail Sub Decay (Zaag)", Unit::Ms, 50.f, 2000.f, 2000.f, 400.f, FNone) \
    F (zgCharacter, "zg_character", "Zaag Character", Unit::Pct, 0.f, 1.f, 0.5f, 0.f, FNone) \
    F (zgGrit, "zg_grit", "Zaag Drive", Unit::Pct, 0.f, 1.f, 0.5f, 0.f, FNone) \
    F (zgTone, "zg_tone", "Tail Tone (Zaag)", Unit::None, -1.f, 1.f, 0.f, 0.f, FNone) \
    F (zgFocus, "zg_focus", "Tail Focus (Zaag)", Unit::Pct, 0.f, 1.f, 0.5f, 0.f, FNone) \
    B (zgLenFollow, "zg_len_follow", "Tail Length Follows Kick (Zaag)", true, FNone) \
    F (zgLength, "zg_length", "Tail Length (Zaag)", Unit::Ms, 100.f, 600.f, 400.f, 350.f, FNone) \
    F (zgAttack, "zg_attack", "Tail Attack (Zaag)", Unit::Ms, 0.f, 30.f, 1.f, 5.f, FNone) \
    F (zgBody, "zg_body", "Tail Body (Zaag)", Unit::Pct, 0.f, 1.f, 0.7f, 0.f, FNone) \
    F (zgDecay, "zg_decay", "Tail Decay (Zaag)", Unit::Pct, 0.f, 1.f, 0.4f, 0.f, FNone) \
    F (zgFade, "zg_fade", "Tail Fade (Zaag)", Unit::Pct, 0.f, 1.f, 0.5f, 0.f, FNone) \
    F (zgTraskTone, "zg_trask_tone", "Punch Trask Tone (Zaag)", Unit::Hz, 2000.f, 16000.f, 3500.f, 5000.f, FNone) \
    /* owner 2026-11-15 "tego jebnięcia na start nie ma": a THUMP in PUNCH TYPE ZAAG - a short driven hit falling from THUMP HZ to the note */ \
    F (zgThump, "zg_thump", "Punch Thump (Zaag)", Unit::Pct, 0.f, 1.5f, 1.2f, 0.f, FNone) \
    F (zgThumpHz, "zg_thump_hz", "Punch Thump Pitch (Zaag)", Unit::Hz, 60.f, 800.f, 130.f, 200.f, FNone) \
    F (zgThumpMs, "zg_thump_ms", "Punch Thump Length (Zaag)", Unit::Ms, 10.f, 150.f, 60.f, 50.f, FNone) \
    F (zgThumpDrive, "zg_thump_drive", "Punch Thump Drive (Zaag)", Unit::Db, 0.f, 30.f, 24.f, 0.f, FNone) \
    /* ZAAG ENGINE (owner's tutorial 2026-11-15, ZAAG_ENGINE.md): variant, 6 new macros, cascade blocks; every movement in fractions of KICK LENGTH */ \
    C (zgVariant, "zg_variant", "Zaag Variant", zgVariants, 0, FNone) \
    F (zgZaag, "zg_zaag", "Zaag (Intensity)", Unit::Pct, 0.f, 1.f, 0.5f, 0.f, FMod) \
    F (zgResonance, "zg_resonance", "Zaag Resonance", Unit::Pct, 0.f, 1.f, 0.5f, 0.f, FMod) \
    F (zgMovement, "zg_movement", "Zaag Movement", Unit::Pct, 0.f, 1.f, 0.5f, 0.f, FMod) \
    F (zgBass, "zg_bass", "Zaag Bass (Sub - Mids)", Unit::Pct, 0.f, 1.f, 0.5f, 0.f, FMod) \
    F (zgStereo, "zg_stereo", "Zaag Stereo", Unit::Pct, 0.f, 1.f, 0.5f, 0.f, FMod) \
    F (zgCrush, "zg_crush", "Zaag Crush", Unit::Pct, 0.f, 1.f, 0.5f, 0.f, FMod) \
    F (zgS1Mix, "zg_s1_mix", "Zaag Dist 1 Mix", Unit::Pct, 0.f, 1.f, 1.f, 0.f, FNone) \
    F (zgEqmShelf, "zg_eqm_shelf", "Zaag Low Shelf Amount", Unit::Db, 0.f, 18.f, 9.f, 0.f, FNone) \
    F (zgEqmDepth, "zg_eqm_depth", "Zaag Motion Depth", Unit::Pct, 0.f, 1.f, 0.5f, 0.f, FNone) \
    F (zgEqmTime, "zg_eqm_time", "Zaag Motion Timing", Unit::Pct, 0.03f, 0.6f, 0.18f, 0.f, FNone) \
    F (zgPeak, "zg_peak", "Zaag Sweep Gain", Unit::Db, 0.f, 18.f, 15.f, 0.f, FNone) \
    F (zgPeakQ, "zg_peak_q", "Zaag Sweep Q", Unit::None, 1.f, 20.f, 8.f, 6.f, FNone) \
    F (zgSwStart, "zg_sw_start", "Zaag Sweep Start (x fund.)", Unit::None, 2.f, 32.f, 16.f, 10.f, FNone) \
    F (zgSwPlateau, "zg_sw_plateau", "Zaag Sweep Plateau (x fund.)", Unit::None, 1.f, 24.f, 6.f, 6.f, FNone) \
    F (zgSwEnd, "zg_sw_end", "Zaag Sweep End (x fund.)", Unit::None, 1.f, 16.f, 2.f, 3.f, FNone) \
    F (zgSwHold, "zg_sw_hold", "Zaag Sweep Hold Until", Unit::Pct, 0.2f, 1.f, 0.82f, 0.f, FNone) \
    F (zgSwReopen, "zg_sw_reopen", "Zaag Sweep Reopen", Unit::Pct, 0.f, 1.f, 0.f, 0.f, FNone) \
    C (zgRsnMode, "zg_rsn_mode", "Zaag Resonator Mode", zgRsnModes, 0, FNone) \
    F (zgRsnFreq, "zg_rsn_freq", "Zaag Resonator Freq (x fund.)", Unit::None, 1.f, 16.f, 4.f, 4.f, FNone) \
    F (zgRsnReso, "zg_rsn_reso", "Zaag Resonator Resonance", Unit::Pct, 0.f, 0.95f, 0.5f, 0.f, FNone) \
    F (zgRsnWidth, "zg_rsn_width", "Zaag Resonator Stereo Width", Unit::Pct, 0.f, 1.f, 0.5f, 0.f, FNone) \
    F (zgRsnMix, "zg_rsn_mix", "Zaag Resonator Mix", Unit::Pct, 0.f, 1.f, 0.25f, 0.f, FNone) \
    C (zgRsnPos, "zg_rsn_pos", "Zaag Resonator Position", zgRsnPositions, 2, FNone) \
    C (zgS3Type, "zg_s3_type", "Zaag Distortion Type", zgDistTypes, 1, FNone) \
    F (zgS3Preamp, "zg_s3_preamp", "Zaag Dist 3 Preamp", Unit::Db, -12.f, 12.f, 0.f, 0.f, FNone) \
    F (zgS3Mix, "zg_s3_mix", "Zaag Dist 3 Mix", Unit::Pct, 0.f, 1.f, 1.f, 0.f, FNone) \
    F (zgDistEnv, "zg_dist_env", "Zaag Distortion Envelope", Unit::Pct, 0.f, 1.f, 0.3f, 0.f, FNone) \
    F (zgLmCut, "zg_lm_cut", "Zaag Low-Mid Cut", Unit::Db, 0.f, 12.f, 3.f, 0.f, FNone) \
    F (zgSideCut, "zg_side_cut", "Zaag Side Low Cut", Unit::Hz, 80.f, 600.f, 180.f, 200.f, FNone) \
    F (zgSideBoostHz, "zg_side_boost_hz", "Zaag Side Boost Freq", Unit::Hz, 800.f, 10000.f, 3000.f, 3000.f, FNone) \
    F (zgSideBoost, "zg_side_boost", "Zaag Side Boost", Unit::Db, 0.f, 12.f, 0.f, 0.f, FNone) \
    F (zgHverb, "zg_hverb", "Zaag High Reverb", Unit::Pct, 0.f, 1.f, 0.2f, 0.f, FNone) \
    /* PUP (owner 2026-11-15): the raw-style "pup" in PUNCH TYPE ZAAG - a driven saw diving down, through the punch reverb + master clip */ \
    F (zgPup, "zg_pup", "Punch Pup (Zaag)", Unit::Pct, 0.f, 8.f, 0.f, 0.f, FNone) \
    F (zgPupHz, "zg_pup_hz", "Punch Pup Pitch (Zaag)", Unit::Hz, 200.f, 6000.f, 1000.f, 1000.f, FNone) \
    F (zgPupMs, "zg_pup_ms", "Punch Pup Length (Zaag)", Unit::Ms, 4.f, 80.f, 30.f, 25.f, FNone) \
    F (zgPupOct, "zg_pup_oct", "Punch Pup Dive (Zaag)", Unit::None, 0.f, 4.f, 2.f, 2.f, FNone) \
    F (zgPupDrive, "zg_pup_drive", "Punch Pup Drive (Zaag)", Unit::Pct, 0.f, 1.f, 1.f, 0.f, FNone) \
    /* FRONT OF THE KICK (owner 2026-11-16): TOK (its own layer before the PUNCH ENGINE), CLICK + SUB PUNCH (shared modules with */ \
    /* PUNCH TYPE profiles), ZAAG SEND (TOK + PUNCH into the ZAAG cascade). LEVEL -60 dB = off (the old sounds unchanged) */ \
    F (tkLevel, "tk_level", "Tok Level", Unit::Db, -60.f, 12.f, -8.f, -12.f, FMod) \
    C (tkType, "tk_type", "Tok Type", tokTypes, 0, FNone) \
    F (tkTune, "tk_tune", "Tok Pitch", Unit::Semi, -24.f, 24.f, 0.f, 0.f, FNone) \
    F (tkLength, "tk_length", "Tok Length", Unit::Ms, 10.f, 80.f, 45.f, 40.f, FNone) \
    F (tkPeak, "tk_peak", "Tok Attack", Unit::Ms, 1.f, 10.f, 4.f, 4.f, FNone) \
    F (tkFade, "tk_fade", "Tok Decay", Unit::Pct, 0.f, 1.f, 0.4f, 0.f, FNone) \
    F (tkTone, "tk_tone", "Tok Tone", Unit::Pct, 0.f, 1.f, 0.5f, 0.f, FNone) \
    F (clkLevel, "clk_level", "Global Click Level", Unit::Db, -60.f, 12.f, -12.f, -12.f, FMod) \
    C (clkType, "clk_type", "Global Click Type", clickTypes, 1, FNone) \
    F (clkPitch, "clk_pitch", "Global Click Pitch", Unit::Hz, 200.f, 12000.f, 3000.f, 2500.f, FNone) \
    F (clkLength, "clk_length", "Global Click Length", Unit::Ms, 1.f, 30.f, 12.f, 10.f, FNone) \
    F (clkDecay, "clk_decay", "Global Click Decay", Unit::Pct, 0.f, 1.f, 0.5f, 0.f, FNone) \
    F (clkTone, "clk_tone", "Global Click Tone", Unit::Pct, 0.f, 1.f, 0.6f, 0.f, FNone) \
    F (clkDrive, "clk_drive", "Global Click Drive", Unit::Pct, 0.f, 1.f, 0.3f, 0.f, FNone) \
    F (clkMix, "clk_mix", "Global Click Mix", Unit::Pct, 0.f, 1.f, 1.f, 0.f, FNone) \
    F (spkLevel, "spk_level", "Global Sub Punch Level", Unit::Db, -60.f, 12.f, -9.f, -12.f, FMod) \
    F (spkStart, "spk_start", "Global Sub Punch Pitch Start", Unit::Hz, 60.f, 400.f, 180.f, 160.f, FNone) \
    F (spkEnd, "spk_end", "Global Sub Punch Pitch End", Unit::Hz, 35.f, 200.f, 90.f, 80.f, FNone) \
    F (spkDelay, "spk_delay", "Global Sub Punch Start", Unit::Ms, 0.f, 40.f, 10.f, 10.f, FNone) \
    F (spkLength, "spk_length", "Global Sub Punch Length", Unit::Ms, 10.f, 120.f, 50.f, 50.f, FNone) \
    F (spkDrive, "spk_drive", "Global Sub Punch Drive", Unit::Pct, 0.f, 1.f, 0.3f, 0.f, FNone) \
    F (spkTone, "spk_tone", "Global Sub Punch Tone", Unit::Pct, 0.f, 1.f, 0.4f, 0.f, FNone) \
    F (zgSend, "zg_send", "Zaag Send (Tok + Punch)", Unit::Pct, 0.f, 1.f, 0.f, 0.f, FNone) \
    C (tkPitchMode, "tk_pitch_mode", "Tok Pitch Mode", tokPitchModes, 0, FNone) \
    F (tkPenvStart, "tk_penv_start", "Tok Pitch Start", Unit::Semi, -12.f, 36.f, 12.f, 0.f, FNone) \
    F (tkPenvEnd, "tk_penv_end", "Tok Pitch End", Unit::Semi, -24.f, 12.f, 0.f, 0.f, FNone) \
    F (tkPenvTime, "tk_penv_time", "Tok Drop Time", Unit::Ms, 0.5f, 40.f, 5.f, 6.f, FNone) \
    F (tkDrive, "tk_drive", "Tok Drive", Unit::Pct, 0.f, 1.f, 0.2f, 0.f, FNone) \
    C (tkMode, "tk_mode", "Tok Mode", frontModes, 0, FNone) \
    C (clkMode, "clk_mode", "Global Click Mode", frontModes, 0, FNone) \
    C (spkMode, "spk_mode", "Global Sub Punch Mode", frontModes, 0, FNone) \
    B (tkAuto, "tk_auto", "Tok Auto On (Style)", false, FNone) \
    B (clkAuto, "clk_auto", "Global Click Auto On (Style)", false, FNone) \
    B (spkAuto, "spk_auto", "Global Sub Punch Auto On (Style)", false, FNone) \
    C (rwOsc1, "rw_osc1", "Raw Osc 1", rawOsc1s, 1, FNone) \
    C (rwOsc2, "rw_osc2", "Raw Osc 2", rawOsc2s, 3, FNone) \
    F (rwOsc2Lvl, "rw_osc2_level", "Raw Osc 2 Level", Unit::Pct, 0.0f, 1.0f, 0.5f, 0.0f, FNone) \
    F (rwOsc2St, "rw_osc2_tune", "Raw Osc 2 Tune", Unit::Semi, -24.0f, 24.0f, 12.0f, 0.0f, FNone) \
    C (rwNoise, "rw_noise", "Raw Noise", rawNoises, 2, FNone) \
    F (rwNoiseLvl, "rw_noise_level", "Raw Noise Level", Unit::Pct, 0.0f, 1.0f, 0.3f, 0.0f, FNone) \
    F (rwStart, "rw_start", "Raw Pitch Start", Unit::Semi, 0.0f, 48.0f, 36.0f, 0.0f, FNone) \
    F (rwDrop, "rw_drop", "Raw Pitch Drop", Unit::Ms, 10.0f, 300.0f, 160.0f, 70.0f, FNone) \
    F (rwCurve, "rw_curve", "Raw Pitch Curve", Unit::Pct, 0.0f, 1.0f, 0.25f, 0.0f, FNone) \
    F (rwRoot, "rw_root", "Raw Root", Unit::Semi, -12.0f, 12.0f, 0.0f, 0.0f, FNone) \
    B (rwPreOn, "rw_pre_on", "Raw Pre-EQ On", true, FNone) \
    F (rwLowCut, "rw_low_cut", "Raw Pre Low Cut", Unit::Hz, 10.0f, 200.0f, 63.0f, 40.0f, FNone) \
    F (rwPreMid, "rw_pre_mid", "Raw Pre Mid", Unit::Db, -12.0f, 12.0f, 2.4f, 0.0f, FNone) \
    B (rwD1On, "rw_d1_on", "Raw Dist 1 On", true, FNone) \
    C (rwD1Type, "rw_d1_type", "Raw Dist 1 Type", rawStages, 2, FNone) \
    F (rwD1Db, "rw_d1_drive", "Raw Dist 1 Drive", Unit::Db, 0.0f, 48.0f, 28.5f, 0.0f, FNone) \
    B (rwShapeOn, "rw_shape_on", "Raw Shaping EQ On", true, FNone) \
    F (rwGrowlHz, "rw_growl_hz", "Raw Growl Freq", Unit::Hz, 200.0f, 1200.0f, 370.0f, 450.0f, FNone) \
    F (rwGrowlDb, "rw_growl_db", "Raw Growl Gain", Unit::Db, 0.0f, 18.0f, 16.0f, 0.0f, FNone) \
    F (rwGrowlQ, "rw_growl_q", "Raw Growl Q", Unit::None, 0.5f, 8.0f, 0.6f, 2.0f, FNone) \
    B (rwD2On, "rw_d2_on", "Raw Dist 2 On", true, FNone) \
    C (rwD2Type, "rw_d2_type", "Raw Dist 2 Type", rawStages, 2, FNone) \
    F (rwD2Db, "rw_d2_drive", "Raw Dist 2 Drive", Unit::Db, 0.0f, 36.0f, 12.4f, 0.0f, FNone) \
    B (rwBpOn, "rw_bp_on", "Raw Band-Pass On", true, FNone) \
    C (rwFltShape, "rw_flt_shape", "Raw Sweep Shape", rawFltShapes, 4, FNone) \
    F (rwFltStart, "rw_flt_start", "Raw Filter Start", Unit::Hz, 200.0f, 8000.0f, 4200.0f, 1500.0f, FNone) \
    F (rwFltEnd, "rw_flt_end", "Raw Filter End", Unit::Hz, 100.0f, 4000.0f, 340.0f, 600.0f, FNone) \
    F (rwFltMid, "rw_flt_mid", "Raw Filter Mid (Custom)", Unit::Hz, 100.0f, 8000.0f, 1200.0f, 1200.0f, FNone) \
    F (rwFltReso, "rw_flt_reso", "Raw Filter Resonance", Unit::Pct, 0.0f, 1.0f, 0.3f, 0.0f, FNone) \
    F (rwFltSpeed, "rw_flt_speed", "Raw Sweep Speed (Sync)", Unit::Pct, 0.05f, 1.0f, 0.76f, 0.0f, FNone) \
    F (rwFltTime, "rw_flt_time", "Raw Sweep Time (Free)", Unit::Ms, 20.0f, 1000.0f, 250.0f, 250.0f, FNone) \
    F (rwFltCurve, "rw_flt_curve", "Raw Sweep Curve", Unit::Pct, 0.0f, 1.0f, 0.0f, 0.0f, FNone) \
    F (rwFltMix, "rw_flt_mix", "Raw Filter Mix", Unit::Pct, 0.0f, 1.0f, 0.34f, 0.0f, FNone) \
    C (rwSync, "rw_sync", "Raw Time Sync", tailSyncs, 0, FNone) \
    B (rwD3On, "rw_d3_on", "Raw Dist 3 On", true, FNone) \
    C (rwD3Type, "rw_d3_type", "Raw Dist 3 Type", rawStages, 1, FNone) \
    F (rwD3Db, "rw_d3_drive", "Raw Dist 3 Drive", Unit::Db, 0.0f, 24.0f, 18.8f, 0.0f, FNone) \
    B (rwPostOn, "rw_post_on", "Raw Post-EQ On", true, FNone) \
    F (rwPostLowCut, "rw_post_low_cut", "Raw Post Low Cut", Unit::Hz, 10.0f, 120.0f, 25.0f, 30.0f, FNone) \
    F (rwPostHigh, "rw_post_high", "Raw Post High", Unit::Db, -12.0f, 12.0f, 9.0f, 0.0f, FNone) \
    B (rwClipOn, "rw_clip_on", "Raw Clipper On", true, FNone) \
    F (rwClipHard, "rw_clip_hard", "Raw Clipper Hardness", Unit::Pct, 0.0f, 1.0f, 0.1f, 0.0f, FNone) \
    F (rwGrowl, "rw_growl", "Raw Growl", Unit::Pct, 0.0f, 1.0f, 0.5f, 0.0f, FNone) \
    F (rwCrunch, "rw_crunch", "Raw Crunch", Unit::Pct, 0.0f, 1.0f, 0.5f, 0.0f, FNone) \
    F (rwVerb, "rw_verb", "Raw Reverb Mix", Unit::Pct, 0.0f, 0.5f, 0.08f, 0.0f, FNone) \
    F (rwVerbSize, "rw_verb_size", "Raw Reverb Size", Unit::None, 0.3f, 2.0f, 0.8f, 0.8f, FNone) \
    F (rwVerbDecay, "rw_verb_decay", "Raw Reverb Decay", Unit::Ms, 100.0f, 3000.0f, 600.0f, 600.0f, FNone) \
    F (rwVerbDamp, "rw_verb_damp", "Raw Reverb Damping", Unit::Hz, 2000.0f, 16000.0f, 7000.0f, 6000.0f, FNone) \
    F (rwVerbPre, "rw_verb_pre", "Raw Reverb Pre-Delay", Unit::Ms, 0.0f, 60.0f, 10.0f, 10.0f, FNone) \
    F (rwVerbLowCut, "rw_verb_low_cut", "Raw Reverb Low Cut", Unit::Hz, 100.0f, 2000.0f, 400.0f, 400.0f, FNone) \
    F (rwSub, "rw_sub", "Raw Sub (Clean)", Unit::Pct, 0.0f, 1.5f, 0.0f, 0.0f, FNone) \
    F (rwSubHz, "rw_sub_hz", "Raw Sub Freq", Unit::Hz, 40.0f, 250.0f, 122.0f, 110.0f, FNone) \
    F (rwWidth, "rw_width", "Raw Width (Highs)", Unit::Pct, 0.0f, 1.0f, 0.3f, 0.0f, FNone) \
    F (rwAttack, "rw_attack", "Raw Tail Attack", Unit::Ms, 0.0f, 30.0f, 2.0f, 0.0f, FNone) \
    F (rwBody, "rw_body", "Raw Tail Body", Unit::Pct, 0.0f, 1.0f, 0.61f, 0.0f, FNone) \
    F (rwDecay, "rw_tail_decay", "Raw Tail Decay", Unit::Pct, 0.0f, 1.0f, 0.43f, 0.0f, FNone) \
    F (rwFade, "rw_fade", "Raw Tail Fade", Unit::Pct, 0.0f, 1.0f, 0.98f, 0.0f, FNone) \
    F (tlDrive, "tl_drive", "Tail Macro Drive", Unit::Pct, 0.0f, 1.0f, 0.5f, 0.0f, FMod) \
    F (tlTone, "tl_tone", "Tail Macro Tone", Unit::Pct, 0.0f, 1.0f, 0.5f, 0.0f, FMod) \
    F (tlMove, "tl_movement", "Tail Macro Movement", Unit::Pct, 0.0f, 1.0f, 0.5f, 0.0f, FMod) \
    F (tlReso, "tl_resonance", "Tail Macro Resonance", Unit::Pct, 0.0f, 1.0f, 0.5f, 0.0f, FMod) \
    F (tlDensity, "tl_density", "Tail Macro Density", Unit::Pct, 0.0f, 1.0f, 0.5f, 0.0f, FMod) \
    F (tlSpace, "tl_space", "Tail Macro Space", Unit::Pct, 0.0f, 1.0f, 0.5f, 0.0f, FMod) \
    F (tlChaos, "tl_chaos", "Tail Macro Chaos", Unit::Pct, 0.0f, 1.0f, 0.5f, 0.0f, FMod) \
    F (tlWidth, "tl_width", "Tail Macro Width", Unit::Pct, 0.0f, 1.0f, 0.5f, 0.0f, FMod) \
    C (exOsc, "ex_osc", "Exp Oscillator", expOscs, 2, FNone) \
    F (exWtPos, "ex_wt_pos", "Exp Wavetable Position", Unit::Pct, 0.0f, 1.0f, 0.0f, 0.0f, FNone) \
    F (exOscLvl, "ex_osc_level", "Exp Oscillator Level", Unit::Pct, 0.0f, 1.0f, 1.0f, 0.0f, FNone) \
    F (exFmLvl, "ex_fm_level", "Exp FM Level", Unit::Pct, 0.0f, 1.0f, 0.0f, 0.0f, FNone) \
    F (exFmAmt, "ex_fm_amount", "Exp FM Amount", Unit::None, 0.0f, 10.0f, 2.0f, 2.0f, FNone) \
    F (exFmRatio, "ex_fm_ratio", "Exp FM Ratio", Unit::None, 0.25f, 8.0f, 2.0f, 2.0f, FNone) \
    C (exNoise, "ex_noise", "Exp Noise", expNoises, 0, FNone) \
    F (exNoiseLvl, "ex_noise_level", "Exp Noise Level", Unit::Pct, 0.0f, 1.0f, 0.0f, 0.0f, FNone) \
    F (exRingRatio, "ex_ring_ratio", "Exp Ring Mod Ratio", Unit::None, 0.25f, 8.0f, 1.5f, 1.5f, FNone) \
    C (exPCurve, "ex_pitch_curve", "Exp Pitch Curve", expPitchCurves, 2, FNone) \
    F (exStart, "ex_start", "Exp Start Pitch", Unit::Semi, -24.0f, 48.0f, 24.0f, 0.0f, FNone) \
    F (exEnd, "ex_end", "Exp End Pitch", Unit::Semi, -24.0f, 24.0f, 0.0f, 0.0f, FNone) \
    F (exMid, "ex_mid", "Exp Mid Pitch (Custom)", Unit::Semi, -24.0f, 48.0f, 7.0f, 0.0f, FNone) \
    F (exRange, "ex_range", "Exp Pitch Range", Unit::Pct, 0.0f, 2.0f, 1.0f, 0.0f, FNone) \
    F (exPTime, "ex_pitch_time", "Exp Pitch Time", Unit::Ms, 5.0f, 1000.0f, 120.0f, 120.0f, FNone) \
    F (exPShape, "ex_pitch_shape", "Exp Pitch Curve Amount", Unit::Pct, 0.0f, 1.0f, 0.5f, 0.0f, FNone) \
    F (exPmRate, "ex_pm_rate", "Exp Pitch Mod Rate", Unit::Hz, 0.1f, 40.0f, 6.0f, 6.0f, FNone) \
    F (exPmDepth, "ex_pm_depth", "Exp Pitch Mod Depth", Unit::Semi, 0.0f, 12.0f, 0.0f, 0.0f, FNone) \
    F (exRoot, "ex_root", "Exp Root", Unit::Semi, -12.0f, 12.0f, 0.0f, 0.0f, FNone) \
    C (exS1Type, "ex_s1_type", "Exp Slot 1 Type", expFxTypes, 5, FNone) \
    F (exS1Mix, "ex_s1_mix", "Exp Slot 1 Mix", Unit::Pct, 0.0f, 1.0f, 1.0f, 0.0f, FNone) \
    F (exS1Amt, "ex_s1_amount", "Exp Slot 1 Amount", Unit::Pct, 0.0f, 1.0f, 0.5f, 0.0f, FNone) \
    F (exS1Par, "ex_s1_param", "Exp Slot 1 Param", Unit::Pct, 0.0f, 1.0f, 0.5f, 0.0f, FNone) \
    C (exS1Mod, "ex_s1_mod", "Exp Slot 1 Mod Source", expModSrcs, 0, FNone) \
    F (exS1Depth, "ex_s1_depth", "Exp Slot 1 Mod Depth", Unit::Bip, -1.0f, 1.0f, 0.0f, 0.0f, FNone) \
    C (exS2Type, "ex_s2_type", "Exp Slot 2 Type", expFxTypes, 1, FNone) \
    F (exS2Mix, "ex_s2_mix", "Exp Slot 2 Mix", Unit::Pct, 0.0f, 1.0f, 1.0f, 0.0f, FNone) \
    F (exS2Amt, "ex_s2_amount", "Exp Slot 2 Amount", Unit::Pct, 0.0f, 1.0f, 0.5f, 0.0f, FNone) \
    F (exS2Par, "ex_s2_param", "Exp Slot 2 Param", Unit::Pct, 0.0f, 1.0f, 0.5f, 0.0f, FNone) \
    C (exS2Mod, "ex_s2_mod", "Exp Slot 2 Mod Source", expModSrcs, 0, FNone) \
    F (exS2Depth, "ex_s2_depth", "Exp Slot 2 Mod Depth", Unit::Bip, -1.0f, 1.0f, 0.0f, 0.0f, FNone) \
    C (exS3Type, "ex_s3_type", "Exp Slot 3 Type", expFxTypes, 8, FNone) \
    F (exS3Mix, "ex_s3_mix", "Exp Slot 3 Mix", Unit::Pct, 0.0f, 1.0f, 0.5f, 0.0f, FNone) \
    F (exS3Amt, "ex_s3_amount", "Exp Slot 3 Amount", Unit::Pct, 0.0f, 1.0f, 0.4f, 0.0f, FNone) \
    F (exS3Par, "ex_s3_param", "Exp Slot 3 Param", Unit::Pct, 0.0f, 1.0f, 0.5f, 0.0f, FNone) \
    C (exS3Mod, "ex_s3_mod", "Exp Slot 3 Mod Source", expModSrcs, 0, FNone) \
    F (exS3Depth, "ex_s3_depth", "Exp Slot 3 Mod Depth", Unit::Bip, -1.0f, 1.0f, 0.0f, 0.0f, FNone) \
    C (exS4Type, "ex_s4_type", "Exp Slot 4 Type", expFxTypes, 0, FNone) \
    F (exS4Mix, "ex_s4_mix", "Exp Slot 4 Mix", Unit::Pct, 0.0f, 1.0f, 1.0f, 0.0f, FNone) \
    F (exS4Amt, "ex_s4_amount", "Exp Slot 4 Amount", Unit::Pct, 0.0f, 1.0f, 0.5f, 0.0f, FNone) \
    F (exS4Par, "ex_s4_param", "Exp Slot 4 Param", Unit::Pct, 0.0f, 1.0f, 0.5f, 0.0f, FNone) \
    C (exS4Mod, "ex_s4_mod", "Exp Slot 4 Mod Source", expModSrcs, 0, FNone) \
    F (exS4Depth, "ex_s4_depth", "Exp Slot 4 Mod Depth", Unit::Bip, -1.0f, 1.0f, 0.0f, 0.0f, FNone) \
    C (exS5Type, "ex_s5_type", "Exp Slot 5 Type", expFxTypes, 0, FNone) \
    F (exS5Mix, "ex_s5_mix", "Exp Slot 5 Mix", Unit::Pct, 0.0f, 1.0f, 1.0f, 0.0f, FNone) \
    F (exS5Amt, "ex_s5_amount", "Exp Slot 5 Amount", Unit::Pct, 0.0f, 1.0f, 0.5f, 0.0f, FNone) \
    F (exS5Par, "ex_s5_param", "Exp Slot 5 Param", Unit::Pct, 0.0f, 1.0f, 0.5f, 0.0f, FNone) \
    C (exS5Mod, "ex_s5_mod", "Exp Slot 5 Mod Source", expModSrcs, 0, FNone) \
    F (exS5Depth, "ex_s5_depth", "Exp Slot 5 Mod Depth", Unit::Bip, -1.0f, 1.0f, 0.0f, 0.0f, FNone) \
    C (exS6Type, "ex_s6_type", "Exp Slot 6 Type", expFxTypes, 0, FNone) \
    F (exS6Mix, "ex_s6_mix", "Exp Slot 6 Mix", Unit::Pct, 0.0f, 1.0f, 1.0f, 0.0f, FNone) \
    F (exS6Amt, "ex_s6_amount", "Exp Slot 6 Amount", Unit::Pct, 0.0f, 1.0f, 0.5f, 0.0f, FNone) \
    F (exS6Par, "ex_s6_param", "Exp Slot 6 Param", Unit::Pct, 0.0f, 1.0f, 0.5f, 0.0f, FNone) \
    C (exS6Mod, "ex_s6_mod", "Exp Slot 6 Mod Source", expModSrcs, 0, FNone) \
    F (exS6Depth, "ex_s6_depth", "Exp Slot 6 Mod Depth", Unit::Bip, -1.0f, 1.0f, 0.0f, 0.0f, FNone) \
    C (exS7Type, "ex_s7_type", "Exp Slot 7 Type", expFxTypes, 0, FNone) \
    F (exS7Mix, "ex_s7_mix", "Exp Slot 7 Mix", Unit::Pct, 0.0f, 1.0f, 1.0f, 0.0f, FNone) \
    F (exS7Amt, "ex_s7_amount", "Exp Slot 7 Amount", Unit::Pct, 0.0f, 1.0f, 0.5f, 0.0f, FNone) \
    F (exS7Par, "ex_s7_param", "Exp Slot 7 Param", Unit::Pct, 0.0f, 1.0f, 0.5f, 0.0f, FNone) \
    C (exS7Mod, "ex_s7_mod", "Exp Slot 7 Mod Source", expModSrcs, 0, FNone) \
    F (exS7Depth, "ex_s7_depth", "Exp Slot 7 Mod Depth", Unit::Bip, -1.0f, 1.0f, 0.0f, 0.0f, FNone) \
    C (exS8Type, "ex_s8_type", "Exp Slot 8 Type", expFxTypes, 0, FNone) \
    F (exS8Mix, "ex_s8_mix", "Exp Slot 8 Mix", Unit::Pct, 0.0f, 1.0f, 1.0f, 0.0f, FNone) \
    F (exS8Amt, "ex_s8_amount", "Exp Slot 8 Amount", Unit::Pct, 0.0f, 1.0f, 0.5f, 0.0f, FNone) \
    F (exS8Par, "ex_s8_param", "Exp Slot 8 Param", Unit::Pct, 0.0f, 1.0f, 0.5f, 0.0f, FNone) \
    C (exS8Mod, "ex_s8_mod", "Exp Slot 8 Mod Source", expModSrcs, 0, FNone) \
    F (exS8Depth, "ex_s8_depth", "Exp Slot 8 Mod Depth", Unit::Bip, -1.0f, 1.0f, 0.0f, 0.0f, FNone) \
    F (exLfo1, "ex_lfo1_rate", "Exp LFO 1 Rate", Unit::Hz, 0.1f, 40.0f, 4.0f, 4.0f, FNone) \
    F (exLfo2, "ex_lfo2_rate", "Exp LFO 2 Rate", Unit::Hz, 0.1f, 40.0f, 9.0f, 9.0f, FNone) \
    F (exRndRate, "ex_rnd_rate", "Exp Random Rate", Unit::Hz, 0.5f, 60.0f, 12.0f, 12.0f, FNone) \
    F (exCurve0, "ex_curve_start", "Exp Curve Start", Unit::Pct, 0.0f, 1.0f, 1.0f, 0.0f, FNone) \
    F (exCurve1, "ex_curve_mid", "Exp Curve Mid", Unit::Pct, 0.0f, 1.0f, 0.2f, 0.0f, FNone) \
    F (exCurve2, "ex_curve_end", "Exp Curve End", Unit::Pct, 0.0f, 1.0f, 0.6f, 0.0f, FNone) \
    C (exSeed, "ex_seed", "Exp Random Seed", expSeeds, 0, FNone) \
    F (exFmMod, "ex_fm_mod", "Exp FM Mod (LFO 2)", Unit::Pct, 0.0f, 1.0f, 0.0f, 0.0f, FNone) \
    F (exFsMod, "ex_fs_mod", "Exp Freq Shift Mod (Random)", Unit::Pct, 0.0f, 1.0f, 0.0f, 0.0f, FNone) \
    F (exSub, "ex_sub", "Exp Sub (Clean)", Unit::Pct, 0.0f, 1.5f, 0.8f, 0.0f, FNone) \
    F (exSubHz, "ex_sub_hz", "Exp Sub Freq", Unit::Hz, 40.0f, 250.0f, 120.0f, 120.0f, FNone) \
    F (exWidth, "ex_width", "Exp Width", Unit::Pct, 0.0f, 1.0f, 0.5f, 0.0f, FNone) \
    F (exDrive, "ex_drive", "Exp Output Drive", Unit::Pct, 0.0f, 1.0f, 0.3f, 0.0f, FNone) \
    F (exAttack, "ex_attack", "Exp Tail Attack", Unit::Ms, 0.0f, 30.0f, 2.0f, 0.0f, FNone) \
    F (exBody, "ex_body", "Exp Tail Body", Unit::Pct, 0.0f, 1.0f, 0.6f, 0.0f, FNone) \
    F (exDecay, "ex_tail_decay", "Exp Tail Decay", Unit::Pct, 0.0f, 1.0f, 0.5f, 0.0f, FNone) \
    F (exFade, "ex_fade", "Exp Tail Fade", Unit::Pct, 0.0f, 1.0f, 0.5f, 0.0f, FNone) \
    F (cpShape, "cp_shape", "Classic Punch Shape", Unit::Pct, 0.0f, 1.0f, 0.2f, 0.0f, FNone) \
    F (cpTrans, "cp_trans", "Classic Punch Transient", Unit::Pct, 0.0f, 2.0f, 1.3f, 0.0f, FNone) \
    F (cpTransMs, "cp_trans_ms", "Classic Punch Transient Length", Unit::Ms, 0.2f, 6.0f, 1.1f, 1.0f, FNone) \
    F (cpTransHz, "cp_trans_hz", "Classic Punch Transient Freq", Unit::Hz, 800.0f, 8000.0f, 2300.0f, 2500.0f, FNone) \
    F (cpRes, "cp_res", "Classic Punch Resonance", Unit::Pct, 0.0f, 1.5f, 0.85f, 0.0f, FNone) \
    F (cpResHz, "cp_res_hz", "Classic Punch Resonance Freq", Unit::Hz, 150.0f, 1500.0f, 380.0f, 400.0f, FNone) \
    F (cpResQ, "cp_res_q", "Classic Punch Resonance Q", Unit::None, 0.5f, 12.0f, 7.9f, 4.0f, FNone) \
    F (cpNoise, "cp_noise", "Classic Punch Noise", Unit::Pct, 0.0f, 1.0f, 0.05f, 0.0f, FNone) \
    F (cpNoiseHz, "cp_noise_hz", "Classic Punch Noise Freq", Unit::Hz, 1000.0f, 10000.0f, 4400.0f, 4000.0f, FNone) \
    F (cpStart, "cp_start", "Classic Punch Start", Unit::Hz, 300.0f, 2500.0f, 1300.0f, 1000.0f, FNone) \
    F (cpHit, "cp_hit", "Classic Punch Hit Freq", Unit::Hz, 120.0f, 400.0f, 240.0f, 240.0f, FNone) \
    F (cpDrop, "cp_drop", "Classic Punch Drop", Unit::Ms, 2.0f, 30.0f, 11.7f, 10.0f, FNone) \
    F (cpGlide, "cp_glide", "Classic Punch Glide", Unit::Ms, 10.0f, 200.0f, 70.0f, 70.0f, FNone) \
    F (cpCurve, "cp_curve", "Classic Punch Curve", Unit::Pct, 0.0f, 1.0f, 0.6f, 0.0f, FNone) \
    F (cpEndSt, "cp_end", "Classic Punch End (st over note)", Unit::Semi, 0.0f, 24.0f, 13.5f, 0.0f, FNone) \
    F (cpLowCut, "cp_low_cut", "Classic Punch Low Cut", Unit::Hz, 10.0f, 200.0f, 35.0f, 40.0f, FNone) \
    F (cpLmHz, "cp_lowmid_hz", "Classic Punch Low-Mid Freq", Unit::Hz, 80.0f, 1000.0f, 157.0f, 250.0f, FNone) \
    F (cpLmDb, "cp_lowmid_db", "Classic Punch Low-Mid", Unit::Db, -12.0f, 12.0f, -3.0f, 0.0f, FNone) \
    F (cpMidHz, "cp_mid_hz", "Classic Punch Mid Freq", Unit::Hz, 300.0f, 5000.0f, 2860.0f, 1500.0f, FNone) \
    F (cpMidDb, "cp_mid_db", "Classic Punch Mid", Unit::Db, -12.0f, 12.0f, 8.3f, 0.0f, FNone) \
    F (cpHighCut, "cp_high_cut", "Classic Punch High Cut", Unit::Hz, 1000.0f, 20000.0f, 16000.0f, 6000.0f, FNone) \
    F (cpSat, "cp_sat", "Classic Punch Saturation", Unit::Db, 0.0f, 40.0f, 32.0f, 0.0f, FNone) \
    F (cpAsym, "cp_asym", "Classic Punch Asymmetry", Unit::Pct, 0.0f, 1.0f, 0.1f, 0.0f, FNone) \
    F (cpSatDecay, "cp_sat_decay", "Classic Punch Saturation Decay", Unit::Ms, 2.0f, 300.0f, 113.0f, 100.0f, FNone) \
    C (cpWsType, "cp_ws_type", "Classic Punch Waveshaper", cpWsTypes, 1, FNone) \
    F (cpWsDb, "cp_ws_drive", "Classic Punch Waveshaper Drive", Unit::Db, 0.0f, 30.0f, 21.8f, 0.0f, FNone) \
    F (cpTransCtrl, "cp_trans_ctrl", "Classic Punch Transient Control", Unit::Bip, -1.0f, 1.0f, 0.22f, 0.0f, FNone) \
    F (cpAttack, "cp_attack", "Classic Punch Attack", Unit::Ms, 0.0f, 10.0f, 0.5f, 0.0f, FNone) \
    F (cpHold, "cp_hold", "Classic Punch Hold", Unit::Ms, 0.0f, 120.0f, 30.0f, 30.0f, FNone) \
    F (cpDecay, "cp_decay", "Classic Punch Decay", Unit::Ms, 5.0f, 300.0f, 84.0f, 80.0f, FNone) \
    F (cpDecayCurve, "cp_decay_curve", "Classic Punch Decay Curve", Unit::Pct, 0.0f, 1.0f, 0.5f, 0.0f, FNone) \
    F (kvHumanize, "kv_humanize", "Humanize", Unit::Pct, 0.0f, 1.0f, 0.0f, 0.0f, FNone) \
    /* ================= owner 2026-11-21: PUNCH TYPE RAW - two independent architectures (RAW_PUNCH.md) ================= */ \
    C (rpType, "rp_type", "Raw Punch Type", rawPunchTypes, 0, FNone) \
    F (rcSnap, "rc_snap", "Raw Classic Snap", Unit::Pct, 0.0f, 1.0f, 0.55f, 0.0f, FNone) \
    F (rcCrack, "rc_crack", "Raw Classic Crack", Unit::Pct, 0.0f, 1.0f, 0.6f, 0.0f, FNone) \
    F (rcCrackDecay, "rc_crack_decay", "Raw Classic Crack Decay", Unit::Ms, 5.0f, 80.0f, 28.0f, 25.0f, FNone) \
    F (rcCoupling, "rc_coupling", "Raw Classic Body Coupling", Unit::Pct, 0.0f, 1.0f, 0.65f, 0.0f, FNone) \
    F (rcStart, "rc_start", "Raw Classic Punch Start", Unit::Hz, 200.0f, 1500.0f, 700.0f, 600.0f, FNone) \
    F (rcDrop, "rc_drop", "Raw Classic Punch Drop", Unit::Ms, 5.0f, 80.0f, 22.0f, 20.0f, FNone) \
    F (rcEnd, "rc_end", "Raw Classic Punch End", Unit::Semi, 0.0f, 24.0f, 12.0f, 0.0f, FNone) \
    F (rcDecay, "rc_decay", "Raw Classic Punch Decay", Unit::Ms, 30.0f, 300.0f, 110.0f, 100.0f, FNone) \
    F (rcDensity, "rc_density", "Raw Classic Source Density", Unit::Pct, 0.0f, 1.0f, 0.4f, 0.0f, FNone) \
    F (rcCrackHz, "rc_crack_hz", "Raw Classic Crack Freq", Unit::Hz, 500.0f, 4000.0f, 1500.0f, 1500.0f, FNone) \
    F (rcDrive, "rc_drive", "Raw Classic Punch Drive", Unit::Db, 0.0f, 30.0f, 10.0f, 0.0f, FNone) \
    F (rkSnap, "rk_snap", "Raw Cracking Snap", Unit::Pct, 0.0f, 1.0f, 0.8f, 0.0f, FNone) \
    F (rkCrack, "rk_crack", "Raw Cracking Crack", Unit::Pct, 0.0f, 1.0f, 0.8f, 0.0f, FNone) \
    F (rkDensity, "rk_density", "Raw Cracking Density", Unit::Pct, 0.0f, 1.0f, 0.6f, 0.0f, FNone) \
    F (rkEdge, "rk_edge", "Raw Cracking Edge", Unit::Pct, 0.0f, 1.0f, 0.5f, 0.0f, FNone) \
    F (rkTone, "rk_tone", "Raw Cracking Dark / Bright", Unit::Pct, 0.0f, 1.0f, 0.55f, 0.0f, FNone) \
    F (rkCrackDecay, "rk_crack_decay", "Raw Cracking Crack Decay", Unit::Ms, 5.0f, 60.0f, 18.0f, 18.0f, FNone) \
    F (rkCoupling, "rk_coupling", "Raw Cracking Body Coupling", Unit::Pct, 0.0f, 1.0f, 0.85f, 0.0f, FNone) \
    F (rkDynamic, "rk_dynamic", "Raw Cracking Dynamic Response", Unit::Pct, 0.0f, 1.0f, 0.5f, 0.0f, FNone) \
    F (rkStart, "rk_start", "Raw Cracking Punch Start", Unit::Hz, 300.0f, 2500.0f, 1100.0f, 1000.0f, FNone) \
    F (rkDrop, "rk_drop", "Raw Cracking Punch Drop", Unit::Ms, 3.0f, 60.0f, 14.0f, 14.0f, FNone) \
    F (rkEnd, "rk_end", "Raw Cracking Punch End", Unit::Semi, 0.0f, 24.0f, 12.0f, 0.0f, FNone) \
    F (rkDecay, "rk_decay", "Raw Cracking Punch Decay", Unit::Ms, 30.0f, 300.0f, 90.0f, 90.0f, FNone) \
    F (rkDrive, "rk_drive", "Raw Cracking Bridge Drive", Unit::Db, 0.0f, 30.0f, 14.0f, 0.0f, FNone) \
    /* ================= owner 2026-11-21: TAIL RISE - the end of the tail grows, synced to the BPM grid (TAIL_RISE.md) ================= */ \
    B (rsOn, "rs_on", "Rise On", false, FNone) \
    C (rsSync, "rs_sync", "Rise Sync", riseSyncs, 0, FNone) \
    C (rsGrid, "rs_grid", "Rise Grid", riseGrids, 2, FNone) \
    F (rsStart, "rs_start", "Rise Start", Unit::Pct, 0.0f, 1.0f, 0.75f, 0.0f, FNone) \
    F (rsAmount, "rs_amount", "Rise Amount", Unit::Pct, 0.0f, 1.0f, 0.5f, 0.0f, FNone) \
    C (rsCurve, "rs_curve", "Rise Curve", riseCurves, 0, FNone) \
    C (rsMode, "rs_mode", "Rise Mode", riseModes, 0, FNone) \
    C (rsRelease, "rs_release", "Rise Release", riseReleases, 0, FNone) \
    F (rsGain, "rs_gain", "Rise Gain", Unit::Pct, 0.0f, 1.0f, 0.5f, 0.0f, FNone) \
    F (rsPitch, "rs_pitch", "Rise Pitch", Unit::Pct, 0.0f, 1.0f, 0.0f, 0.0f, FNone) \
    F (rsDrive, "rs_drive", "Rise Drive", Unit::Pct, 0.0f, 1.0f, 0.5f, 0.0f, FNone) \
    F (rsHarm, "rs_harm", "Rise Harmonics", Unit::Pct, 0.0f, 1.0f, 0.3f, 0.0f, FNone) \
    F (rsFilter, "rs_filter", "Rise Filter", Unit::Pct, 0.0f, 1.0f, 0.2f, 0.0f, FNone) \
    F (rsNoise, "rs_noise", "Rise Noise", Unit::Pct, 0.0f, 1.0f, 0.0f, 0.0f, FNone) \
    F (rsPitchRange, "rs_pitch_range", "Rise Pitch Range", Unit::Semi, 1.0f, 24.0f, 7.0f, 0.0f, FNone) \
    /* ================= owner 2026-11-21: RAW PUNCH ENGINE EXTENSION - CRACK SOURCE + SNAP + BODY COUPLING (RAW_CRACK.md) ================= */ \
    B (ckOn, "cr_on", "Crack On", true, FNone) \
    F (ckLevel, "cr_level", "Crack Level", Unit::Db, -60.0f, 6.0f, 0.0f, -12.0f, FNone) \
    F (ckSnap, "cr_snap", "Snap", Unit::Pct, 0.0f, 1.0f, 0.6f, 0.0f, FNone) \
    F (ckCrack, "cr_crack", "Crack", Unit::Pct, 0.0f, 1.0f, 0.6f, 0.0f, FNone) \
    F (ckDensity, "cr_density", "Crack Density", Unit::Pct, 0.0f, 1.0f, 0.4f, 0.0f, FNone) \
    F (ckEdge, "cr_edge", "Crack Edge", Unit::Pct, 0.0f, 1.0f, 0.5f, 0.0f, FNone) \
    F (ckCoupling, "cr_coupling", "Crack Body Coupling", Unit::Pct, 0.0f, 1.0f, 0.6f, 0.0f, FNone) \
    C (ckPitchMode, "cr_pitch_mode", "Crack Pitch Mode", crackPitchModes, 0, FNone) \
    F (ckPitch, "cr_pitch", "Crack Pitch", Unit::Semi, -24.0f, 36.0f, 19.0f, 0.0f, FNone) \
    F (ckToneHz, "cr_tone_hz", "Crack Fixed Pitch", Unit::Hz, 300.0f, 3000.0f, 1200.0f, 1000.0f, FNone) \
    F (ckPitchMod, "cr_pitch_mod", "Crack Pitch Mod", Unit::Pct, 0.0f, 1.0f, 0.3f, 0.0f, FNone) \
    F (ckDrive, "cr_drive", "Crack Drive", Unit::Db, 0.0f, 36.0f, 14.0f, 0.0f, FNone) \
    C (ckShape, "cr_shape", "Crack Drive Type", crackShapes, 3, FNone) \
    F (ckClip, "cr_clip", "Crack Clip", Unit::Pct, 0.0f, 1.0f, 0.5f, 0.0f, FNone) \
    F (ckLow, "cr_low", "Crack Tone Low", Unit::Db, -24.0f, 6.0f, -12.0f, 0.0f, FNone) \
    F (ckMid, "cr_mid", "Crack Tone Mid", Unit::Db, -12.0f, 12.0f, 3.0f, 0.0f, FNone) \
    F (ckHigh, "cr_high", "Crack Tone High", Unit::Db, -12.0f, 12.0f, 4.0f, 0.0f, FNone) \
    F (ckSnapLen, "cr_snap_len", "Snap Length", Unit::Ms, 1.0f, 15.0f, 4.0f, 4.0f, FNone) \
    F (ckSnapTone, "cr_snap_tone", "Snap Tone", Unit::Pct, 0.0f, 1.0f, 0.6f, 0.0f, FNone) \
    F (ckSnapBody, "cr_snap_body", "Snap Body", Unit::Pct, 0.0f, 1.0f, 0.4f, 0.0f, FNone) \
    F (ckSnapEdge, "cr_snap_edge", "Snap Edge", Unit::Pct, 0.0f, 1.0f, 0.5f, 0.0f, FNone) \
    F (ckSrcPunch, "cr_src_punch", "Crack Source Punch", Unit::Pct, 0.0f, 1.0f, 0.3f, 0.0f, FNone) \
    F (ckSrcTrans, "cr_src_trans", "Crack Source Transient", Unit::Pct, 0.0f, 1.0f, 0.4f, 0.0f, FNone) \
    F (ckSrcNoise, "cr_src_noise", "Crack Source Noise", Unit::Pct, 0.0f, 1.0f, 0.1f, 0.0f, FNone) \
    F (ckAttack, "cr_attack", "Crack Attack", Unit::Ms, 0.0f, 2.0f, 0.3f, 0.0f, FNone) \
    F (ckDecay, "cr_decay", "Crack Decay", Unit::Ms, 10.0f, 50.0f, 25.0f, 25.0f, FNone) \
    F (ckSustain, "cr_sustain", "Crack Sustain", Unit::Pct, 0.0f, 0.3f, 0.05f, 0.0f, FNone) \
    F (ckRelease, "cr_release", "Crack Release", Unit::Ms, 5.0f, 80.0f, 20.0f, 20.0f, FNone) \
    F (ckLength, "cr_length", "Crack Length", Unit::Ms, 20.0f, 150.0f, 60.0f, 60.0f, FNone) \
    /* ================= owner 2026-11-21: RAW PUNCH - DYNAMIC DISTORTED CRUNCH, a parallel path of the punch source (RAW_CRUNCH.md) ================= */ \
    B (cnOn, "cn_on", "Crunch On", false, FNone) \
    F (cnCrunch, "cn_crunch", "Crunch Mix", Unit::Pct, 0.0f, 1.0f, 0.7f, 0.0f, FNone) \
    F (cnGrit, "cn_grit", "Crunch Asymmetry", Unit::Pct, 0.0f, 1.0f, 0.6f, 0.0f, FNone) \
    F (cnDensity, "cn_density", "Crunch Density", Unit::Pct, 0.0f, 1.0f, 0.5f, 0.0f, FNone) \
    F (cnTone, "cn_tone", "Crunch Tone", Unit::Pct, 0.0f, 1.0f, 0.5f, 0.0f, FNone) \
    F (cnFollow, "cn_follow", "Crunch Length", Unit::Pct, 0.0f, 1.0f, 0.4f, 0.0f, FNone) \
    C (cnSource, "cn_source", "Crunch Source", pshSources, 2, FNone) \
    /* owner 2026-11-21 rework #2: the crunch = a TONAL layer (cn_density / cn_source RETIRED, kept for old projects) */ \
    F (cnPitch, "cn_pitch", "Crunch Pitch", Unit::Semi, -24.0f, 0.0f, -6.0f, 0.0f, FNone) \
    F (cnOffset, "cn_offset", "Crunch Delay", Unit::Ms, 0.0f, 80.0f, 20.0f, 0.0f, FNone) \
    F (cnTube, "cn_tube", "Crunch Tube", Unit::Pct, 0.0f, 1.0f, 0.3f, 0.0f, FNone) \
    /* owner 2026-11-21 RAW CRACK REWORK (RAW_CRACK.md): TRANSIENT CRACK = one short event (2-25 ms), not a layer / noise / tail */ \
    C (ckModel, "cr_model", "Crack Model", crackModels, 0, FNone) \
    C (ckSource, "cr_source", "Crack Source", crackSources, 5, FNone) \
    F (ckRaw, "cr_raw", "Raw Crack", Unit::Pct, 0.0f, 1.0f, 0.5f, 0.0f, FNone) \
    F (ckPosition, "cr_position", "Crack Position", Unit::Pct, 0.0f, 1.0f, 0.5f, 0.0f, FNone) \
    F (ckWidth, "cr_width", "Crack Width", Unit::Pct, 0.0f, 1.0f, 0.5f, 0.0f, FNone) \
    F (ckPitchOff, "cr_pitch_off", "Crack Pitch Offset", Unit::Semi, -24.0f, 24.0f, 9.0f, 0.0f, FNone) \
    F (ckPitchEnv, "cr_pitch_env", "Crack Pitch Drop", Unit::Semi, 0.0f, 24.0f, 12.0f, 0.0f, FNone) \
    C (ckWs, "cr_ws", "Crack Waveshaper", crackWs, 2, FNone) \
    F (ckAsym, "cr_asym", "Crack Asymmetry", Unit::Pct, 0.0f, 1.0f, 0.6f, 0.0f, FNone) \
    F (ckBpHz, "cr_bp_freq", "Crack Band Freq", Unit::Hz, 300.0f, 8000.0f, 3000.0f, 1500.0f, FNone) \
    F (ckBpWidth, "cr_bp_width", "Crack Band Width", Unit::None, 0.5f, 4.0f, 2.0f, 0.0f, FNone) \
    F (ckBpRes, "cr_bp_res", "Crack Band Resonance", Unit::Pct, 0.0f, 1.0f, 0.3f, 0.0f, FNone) \
    F (ckBody, "cr_cbody", "Crack Body", Unit::Pct, 0.0f, 1.0f, 0.3f, 0.0f, FNone) \
    C (ckListen, "cr_listen", "Crack Listen", crackListens, 0, FNone) \
    /* owner 2026-11-21 CRACK REVERB ENGINE: a short room / early reflections only for the crack, ROUTING PRE / POST / PARALLEL */ \
    B (ckRvOn, "cr_rv_on", "Crack Reverb On", true, FNone) \
    C (ckRvRoute, "cr_rv_route", "Crack Reverb Routing", crackRoutes, 2, FNone) \
    F (ckRvMix, "cr_rv_mix", "Crack Reverb Mix", Unit::Pct, 0.0f, 1.0f, 0.4f, 0.0f, FNone) \
    F (ckRvSize, "cr_rv_size", "Crack Reverb Size", Unit::Pct, 0.0f, 1.0f, 0.4f, 0.0f, FNone) \
    F (ckRvDecay, "cr_rv_decay", "Crack Reverb Decay", Unit::Ms, 10.0f, 500.0f, 120.0f, 100.0f, FNone) \
    F (ckRvPre, "cr_rv_predelay", "Crack Reverb Pre-Delay", Unit::Ms, 0.0f, 30.0f, 2.0f, 0.0f, FNone) \
    F (ckRvEarly, "cr_rv_early", "Crack Reverb Early", Unit::Pct, 0.0f, 1.0f, 0.7f, 0.0f, FNone) \
    F (ckRvLate, "cr_rv_late", "Crack Reverb Late", Unit::Pct, 0.0f, 1.0f, 0.5f, 0.0f, FNone) \
    F (ckRvDiff, "cr_rv_diff", "Crack Reverb Diffusion", Unit::Pct, 0.0f, 1.0f, 0.5f, 0.0f, FNone) \
    F (ckRvDamp, "cr_rv_damp", "Crack Reverb Damping", Unit::Pct, 0.0f, 1.0f, 0.4f, 0.0f, FNone) \
    F (ckRvDrive, "cr_rv_drive", "Crack Reverb Drive", Unit::Pct, 0.0f, 1.0f, 0.3f, 0.0f, FNone) \
    C (ckRvDriveType, "cr_rv_drive_type", "Crack Reverb Drive Type", crackRvDrives, 2, FNone) \
    B (ckRvGate, "cr_rv_gate", "Crack Reverb Gate", true, FNone) \
    F (ckRvHp, "cr_rv_hp", "Crack Reverb HP", Unit::Hz, 20.0f, 2000.0f, 400.0f, 300.0f, FNone) \
    F (ckRvLp, "cr_rv_lp", "Crack Reverb LP", Unit::Hz, 1000.0f, 16000.0f, 7000.0f, 5000.0f, FNone) \
    F (ckRvRes, "cr_rv_res", "Crack Reverb Filter Res", Unit::Pct, 0.0f, 1.0f, 0.1f, 0.0f, FNone) \
    /* owner 2026-11-21: "boost hi eq" on the PARALLEL crack - a high shelf on the whole crack (dry + wet) */ \
    F (ckHiGain, "cr_hi_gain", "Crack Hi EQ Gain", Unit::Db, 0.0f, 18.0f, 0.0f, 0.0f, FNone) \
    F (ckHiFreq, "cr_hi_freq", "Crack Hi EQ Freq", Unit::Hz, 2000.0f, 12000.0f, 5000.0f, 5000.0f, FNone) \
    /* owner 2026-11-21 "brakuje ruchu": CRACK MOVEMENT on the reverb's wet path */ \
    F (ckMvSweep, "cr_mv_sweep", "Crack Move Sweep", Unit::Bip, -1.0f, 1.0f, 0.0f, 0.0f, FNone) \
    F (ckMvFlange, "cr_mv_flange", "Crack Move Flanger", Unit::Pct, 0.0f, 1.0f, 0.0f, 0.0f, FNone) \
    F (ckMvPhaser, "cr_mv_phaser", "Crack Move Phaser", Unit::Pct, 0.0f, 1.0f, 0.0f, 0.0f, FNone) \
    F (ckMvPitch, "cr_mv_pitch", "Crack Move Pitch Drop", Unit::Semi, -24.0f, 0.0f, 0.0f, 0.0f, FNone) \
    F (ckMvRate, "cr_mv_rate", "Crack Move Rate", Unit::Hz, 0.1f, 20.0f, 2.0f, 2.0f, FNone) \
    F (ckMvTime, "cr_mv_time", "Crack Move Time", Unit::Ms, 20.0f, 600.0f, 200.0f, 150.0f, FNone) \
    /* owner spec 2026-11-21 "RAW CRUNCH / CRACK SOURCE REWORK" (RAW_CRUNCH.md); cn_pitch RETIRED (now cn_pitch_off against the punch) */ \
    C (cnSrc, "cn_src", "Crunch Source Type", crunchSources, 2, FNone) \
    F (cnSrcMix, "cn_src_mix", "Crunch Source Mix", Unit::Pct, 0.0f, 1.0f, 0.3f, 0.0f, FNone) \
    F (cnPitchOff, "cn_pitch_off", "Crunch Pitch Offset", Unit::Semi, -24.0f, 12.0f, -12.0f, 0.0f, FNone) \
    F (cnPhase, "cn_phase", "Crunch Phase", Unit::Deg, 0.0f, 360.0f, 0.0f, 0.0f, FNone) \
    F (cnAttack, "cn_attack", "Crunch Attack", Unit::Ms, 0.0f, 10.0f, 0.5f, 0.0f, FNone) \
    F (cnDecay, "cn_decay", "Crunch Decay", Unit::Ms, 5.0f, 200.0f, 40.0f, 40.0f, FNone) \
    F (cnLowCut, "cn_low_cut", "Crunch Low Cut", Unit::Hz, 20.0f, 800.0f, 150.0f, 150.0f, FNone) \
    F (cnBodyLimit, "cn_body_limit", "Crunch Body Limit", Unit::Pct, 0.0f, 1.0f, 0.5f, 0.0f, FNone) \
    F (cnMidBoost, "cn_mid_boost", "Crunch Mid Boost", Unit::Db, 0.0f, 18.0f, 6.0f, 0.0f, FNone) \
    F (cnHighCut, "cn_high_cut", "Crunch High Cut", Unit::Hz, 1000.0f, 18000.0f, 8000.0f, 5000.0f, FNone) \
    F (cnPreEmph, "cn_pre_emph", "Crunch Pre Emphasis", Unit::Pct, 0.0f, 1.0f, 0.2f, 0.0f, FNone) \
    C (cnWs, "cn_ws", "Crunch Waveshaper", crunchWs, 1, FNone) \
    F (cnClip, "cn_clip", "Crunch Clip", Unit::Pct, 0.0f, 1.0f, 0.7f, 0.0f, FNone) \
    F (cnDistMix, "cn_dist_mix", "Crunch Distortion Mix", Unit::Pct, 0.0f, 1.0f, 0.85f, 0.0f, FNone) \
    B (cnSolo, "cn_solo", "Solo Crunch", false, FNone) \
    /* owner spec 2026-11-24 HARDCORE KICK ENGINE (TAIL TYPE HARDCORE, HARDCORE_ENGINE.md) */ \
    C (hcSrc, "hc_src", "HC Source", hcSources, 0, FNone) \
    F (hcSrcMix, "hc_src_mix", "HC Source Mix", Unit::Pct, 0.0f, 1.0f, 0.5f, 0.0f, FNone) \
    F (hcDrop, "hc_drop", "HC Pitch Drop", Unit::Semi, 0.0f, 48.0f, 30.0f, 0.0f, FNone) \
    F (hcTime, "hc_time", "HC Pitch Time", Unit::Ms, 1.0f, 100.0f, 25.0f, 25.0f, FNone) \
    C (hcCurve, "hc_curve", "HC Pitch Curve", hcCurves, 1, FNone) \
    F (hcCurveAmt, "hc_curve_amt", "HC Custom Curve", Unit::Pct, 0.0f, 1.0f, 0.5f, 0.0f, FNone) \
    C (hcKeyMode, "hc_key_mode", "HC Key Mode", hcKeyModes, 0, FNone) \
    F (hcRootNote, "hc_root_note", "HC Root Key", Unit::None, 12.0f, 60.0f, 31.0f, 0.0f, FNone) \
    F (hcEnd, "hc_end", "HC End Pitch", Unit::Semi, -24.0f, 24.0f, 0.0f, 0.0f, FNone) \
    F (hcFine, "hc_fine", "HC Fine Tune", Unit::Cents, -100.0f, 100.0f, 0.0f, 0.0f, FNone) \
    F (hcPunchLen, "hc_punch_len", "HC Punch Length", Unit::Ms, 5.0f, 150.0f, 30.0f, 0.0f, FNone) \
    F (hcBodyLen, "hc_body_len", "HC Body Length", Unit::Ms, 10.0f, 300.0f, 90.0f, 0.0f, FNone) \
    F (hcPunchDb, "hc_punch_db", "HC Punch", Unit::Db, -12.0f, 12.0f, 3.0f, 0.0f, FNone) \
    F (hcBodyDb, "hc_body_db", "HC Body", Unit::Db, -12.0f, 12.0f, 0.0f, 0.0f, FNone) \
    F (hcTailDb, "hc_tail_db", "HC Tail", Unit::Db, -18.0f, 12.0f, -3.0f, 0.0f, FNone) \
    F (hcTailDecay, "hc_tail_decay", "HC Tail Decay", Unit::Pct, 0.0f, 1.0f, 0.6f, 0.0f, FNone) \
    F (hcAttack, "hc_attack", "HC Attack", Unit::Ms, 0.0f, 10.0f, 0.3f, 0.0f, FNone) \
    B (hcCrOn, "hc_cr_on", "HC Crunch On", true, FNone) \
    C (hcCrSrc, "hc_cr_src", "HC Crunch Source", hcCrSources, 0, FNone) \
    F (hcCrStart, "hc_cr_start", "HC Crunch Start", Unit::Ms, 0.0f, 80.0f, 10.0f, 0.0f, FNone) \
    F (hcCrLen, "hc_cr_len", "HC Crunch Length", Unit::Ms, 5.0f, 300.0f, 80.0f, 80.0f, FNone) \
    F (hcCrPitch, "hc_cr_pitch", "HC Crunch Pitch", Unit::Semi, -24.0f, 36.0f, 12.0f, 0.0f, FNone) \
    C (hcCrPMode, "hc_cr_pmode", "HC Crunch Pitch Mode", hcCrModes, 0, FNone) \
    F (hcCrPAmt, "hc_cr_pamt", "HC Crunch Pitch Amount", Unit::Semi, 0.0f, 24.0f, 7.0f, 0.0f, FNone) \
    F (hcCrPTime, "hc_cr_ptime", "HC Crunch Pitch Time", Unit::Ms, 1.0f, 200.0f, 30.0f, 30.0f, FNone) \
    F (hcCrMix, "hc_cr_mix", "HC Crunch Mix", Unit::Pct, 0.0f, 1.0f, 0.4f, 0.0f, FNone) \
    F (hcCrDrive, "hc_cr_drive", "HC Crunch Drive", Unit::Pct, 0.0f, 1.0f, 0.5f, 0.0f, FNone) \
    F (hcCrAsym, "hc_cr_asym", "HC Crunch Asymmetry", Unit::Pct, 0.0f, 1.0f, 0.5f, 0.0f, FNone) \
    C (hcTxType, "hc_tx_type", "HC Texture", hcTextures, 0, FNone) \
    F (hcTxMix, "hc_tx_mix", "HC Texture Mix", Unit::Pct, 0.0f, 0.3f, 0.0f, 0.0f, FNone) \
    F (hcTxLen, "hc_tx_len", "HC Texture Length", Unit::Ms, 1.0f, 60.0f, 15.0f, 0.0f, FNone) \
    F (hcEqLowDb, "hc_eq_low_db", "HC Pre EQ Low", Unit::Db, -12.0f, 12.0f, 0.0f, 0.0f, FNone) \
    F (hcEqLowHz, "hc_eq_low_hz", "HC Pre EQ Low Freq", Unit::Hz, 30.0f, 200.0f, 70.0f, 70.0f, FNone) \
    F (hcEqLmDb, "hc_eq_lm_db", "HC Pre EQ Low-Mid", Unit::Db, -12.0f, 12.0f, 0.0f, 0.0f, FNone) \
    F (hcEqLmHz, "hc_eq_lm_hz", "HC Pre EQ Low-Mid Freq", Unit::Hz, 120.0f, 600.0f, 250.0f, 250.0f, FNone) \
    F (hcEqMidDb, "hc_eq_mid_db", "HC Pre EQ Mid", Unit::Db, -12.0f, 12.0f, 0.0f, 0.0f, FNone) \
    F (hcEqMidHz, "hc_eq_mid_hz", "HC Pre EQ Mid Freq", Unit::Hz, 400.0f, 2000.0f, 900.0f, 900.0f, FNone) \
    F (hcEqHmDb, "hc_eq_hm_db", "HC Pre EQ High-Mid", Unit::Db, -12.0f, 12.0f, 0.0f, 0.0f, FNone) \
    F (hcEqHmHz, "hc_eq_hm_hz", "HC Pre EQ High-Mid Freq", Unit::Hz, 1500.0f, 6000.0f, 2500.0f, 2500.0f, FNone) \
    F (hcEqHighDb, "hc_eq_high_db", "HC Pre EQ High", Unit::Db, -12.0f, 12.0f, 0.0f, 0.0f, FNone) \
    F (hcEqHighHz, "hc_eq_high_hz", "HC Pre EQ High Freq", Unit::Hz, 5000.0f, 16000.0f, 8000.0f, 8000.0f, FNone) \
    F (hcD1, "hc_d1", "HC Drive 1", Unit::Db, 0.0f, 30.0f, 12.0f, 0.0f, FNone) \
    F (hcBtwHz, "hc_btw_hz", "HC Between EQ Freq", Unit::Hz, 150.0f, 4000.0f, 600.0f, 600.0f, FNone) \
    F (hcBtwDb, "hc_btw_db", "HC Between EQ", Unit::Db, -12.0f, 12.0f, 0.0f, 0.0f, FNone) \
    F (hcD2, "hc_d2", "HC Drive 2", Unit::Db, 0.0f, 36.0f, 18.0f, 0.0f, FNone) \
    F (hcAsym, "hc_asym", "HC Asymmetry", Unit::Pct, 0.0f, 1.0f, 0.5f, 0.0f, FNone) \
    F (hcBias, "hc_bias", "HC Bias", Unit::Pct, 0.0f, 1.0f, 0.2f, 0.0f, FNone) \
    C (hcClipMode, "hc_clip_mode", "HC Clip Mode", hcClips, 0, FNone) \
    F (hcClip, "hc_clip", "HC Clip", Unit::Db, 0.0f, 24.0f, 6.0f, 0.0f, FNone) \
    F (hcResample, "hc_resample", "HC Resample Feel", Unit::Pct, 0.0f, 1.0f, 0.0f, 0.0f, FNone) \
    C (hcStages, "hc_stages", "HC Distortion Stages", hcStages, 2, FNone) \
    F (hcPostLowCut, "hc_post_lowcut", "HC Post Low Cut", Unit::Hz, 10.0f, 200.0f, 30.0f, 40.0f, FNone) \
    F (hcPostBody, "hc_post_body", "HC Post Body", Unit::Db, -12.0f, 12.0f, 0.0f, 0.0f, FNone) \
    F (hcPostMid, "hc_post_mid", "HC Post Mid", Unit::Db, -12.0f, 12.0f, 0.0f, 0.0f, FNone) \
    F (hcPostCrunch, "hc_post_crunch", "HC Post Crunch", Unit::Db, -12.0f, 12.0f, 0.0f, 0.0f, FNone) \
    F (hcPostCrunchHz, "hc_post_crunch_hz", "HC Post Crunch Freq", Unit::Hz, 2000.0f, 6000.0f, 3500.0f, 3500.0f, FNone) \
    F (hcPostHigh, "hc_post_high", "HC Post High", Unit::Db, -12.0f, 12.0f, 0.0f, 0.0f, FNone) \
    C (hcLenMode, "hc_len_mode", "HC Length Mode", hcLenModes, 0, FNone) \
    C (hcGrid, "hc_grid", "HC Length Grid", hcGrids, 2, FNone) \
    F (hcFill, "hc_fill", "HC Grid Fill", Unit::Pct, 0.2f, 1.0f, 0.9f, 0.0f, FNone) \
    C (hcBurst, "hc_burst", "HC Burst", hcBursts, 0, FNone) \
    F (hcMsMix, "hc_ms_mix", "HC Mid Scream Mix", Unit::Pct, 0.0f, 1.5f, 0.0f, 0.0f, FNone) \
    C (hcMsTrack, "hc_ms_track", "HC Mid Scream Pitch", hcMsTracks, 0, FNone) \
    F (hcMsHz, "hc_ms_hz", "HC Mid Scream Hz", Unit::Hz, 150.0f, 3000.0f, 800.0f, 800.0f, FNone) \
    F (hcMsHarm, "hc_ms_harm", "HC Mid Scream Harmonic", Unit::None, 2.0f, 40.0f, 16.0f, 0.0f, FNone) \
    C (hcMsWave, "hc_ms_wave", "HC Mid Scream Wave", hcMsWaves, 0, FNone) \
    F (hcMsSweep, "hc_ms_sweep", "HC Mid Scream Sweep", Unit::Semi, -24.0f, 36.0f, 12.0f, 0.0f, FNone) \
    F (hcMsSweepMs, "hc_ms_sweep_ms", "HC Mid Scream Sweep Time", Unit::Ms, 5.0f, 400.0f, 60.0f, 60.0f, FNone) \
    F (hcMsStart, "hc_ms_start", "HC Mid Scream Start", Unit::Ms, 0.0f, 300.0f, 0.0f, 0.0f, FNone) \
    F (hcMsFade, "hc_ms_fade", "HC Mid Scream Fade In", Unit::Ms, 0.0f, 300.0f, 10.0f, 40.0f, FNone) \
    F (hcMsMotion, "hc_ms_motion", "HC Mid Scream Motion", Unit::Pct, 0.0f, 1.0f, 0.0f, 0.0f, FNone) \
    F (hcMsRate, "hc_ms_rate", "HC Mid Scream Rate", Unit::Hz, 0.5f, 20.0f, 5.0f, 5.0f, FNone) \
    F (hcOutClip, "hc_out_clip", "HC Output Clip", Unit::Db, 0.0f, 18.0f, 0.0f, 0.0f, FNone) \
    F (hcAsymPos, "hc_asym_pos", "HC Asymmetry + Drive", Unit::Db, -12.0f, 12.0f, 0.0f, 0.0f, FNone) \
    F (hcAsymNeg, "hc_asym_neg", "HC Asymmetry - Drive", Unit::Db, -12.0f, 12.0f, 0.0f, 0.0f, FNone) \
    F (hcHold, "hc_hold", "HC Pitch Hold", Unit::Ms, 0.0f, 100.0f, 0.0f, 20.0f, FNone) \
    F (hcDropX, "hc_drop_x", "HC Pitch Drop +", Unit::Semi, 0.0f, 36.0f, 0.0f, 0.0f, FNone) \
    F (hcMsDip, "hc_ms_dip", "HC Mid Scream Dip", Unit::Pct, 0.0f, 1.0f, 0.0f, 0.0f, FNone) \
    F (hcMsDipAt, "hc_ms_dip_at", "HC Mid Scream Dip At", Unit::Ms, 20.0f, 400.0f, 85.0f, 85.0f, FNone) \
    F (hcMsDipLen, "hc_ms_dip_len", "HC Mid Scream Dip Length", Unit::Ms, 10.0f, 400.0f, 120.0f, 120.0f, FNone) \
    F (hcMsClick, "hc_ms_click", "HC Mid Scream Click", Unit::Pct, 0.0f, 1.0f, 0.0f, 0.0f, FNone) \
    B (hcMsOwn, "hc_ms_own", "HC Mid Scream Own Level", false, FNone) \
    F (hcClip2, "hc_clip2", "HC Clip 2", Unit::Db, 0.0f, 24.0f, 0.0f, 0.0f, FNone) \
    F (hcLp, "hc_lp", "HC Distortion Low Pass", Unit::Hz, 500.0f, 20000.0f, 20000.0f, 4000.0f, FNone) \
    F (hcFuzz, "hc_fuzz", "HC Fuzz Bias", Unit::Bip, -1.0f, 1.0f, 0.0f, 0.0f, FNone) \
    F (hcHarmDb, "hc_harm_db", "HC Harmonic Emphasis", Unit::Db, -12.0f, 18.0f, 0.0f, 0.0f, FNone) \
    C (hcHarmN, "hc_harm_n", "HC Harmonic Emphasis Harmonic", hcHarmNs, 1, FNone) \
    F (hcComp, "hc_comp", "HC Compressor", Unit::Pct, 0.0f, 1.0f, 0.0f, 0.0f, FNone) \
    F (hcCompAtk, "hc_comp_atk", "HC Compressor Attack", Unit::Ms, 0.1f, 100.0f, 50.0f, 20.0f, FNone) \
    F (hcCompRel, "hc_comp_rel", "HC Compressor Release", Unit::Ms, 10.0f, 500.0f, 120.0f, 120.0f, FNone) \
    F (hcClickLen, "hc_click_len", "HC Click Length", Unit::Ms, 0.05f, 8.0f, 0.12f, 1.0f, FNone) \
    F (hcClickNoise, "hc_click_noise", "HC Click Noise", Unit::Pct, 0.0f, 1.0f, 0.0f, 0.0f, FNone) \
    F (hcClickBal, "hc_click_bal", "HC Click Balance", Unit::Pct, 0.0f, 1.0f, 0.0f, 0.0f, FNone) \
    F (hcPreDecay, "hc_pre_decay", "HC Pre Decay", Unit::Pct, 0.0f, 1.0f, 0.0f, 0.0f, FNone) \
    /* FAST DIST x 2 (owner spec 2026-11-25 FAST DIST STAGE) */ \
    B (hcFd1On, "hc_fd1_on", "HC Fast Dist 1 On", false, FNone) \
    F (hcFd1Pre, "hc_fd1_pre", "HC Fast Dist 1 Pre", Unit::Pct, 0.0f, 1.0f, 0.5f, 0.0f, FNone) \
    F (hcFd1Thres, "hc_fd1_thres", "HC Fast Dist 1 Threshold", Unit::Pct, 0.02f, 1.0f, 1.0f, 0.0f, FNone) \
    C (hcFd1Mode, "hc_fd1_mode", "HC Fast Dist 1 Type", hcFdModes, 0, FNone) \
    F (hcFd1Mix, "hc_fd1_mix", "HC Fast Dist 1 Mix", Unit::Pct, 0.0f, 1.0f, 1.0f, 0.0f, FNone) \
    F (hcFd1Post, "hc_fd1_post", "HC Fast Dist 1 Post", Unit::Db, -24.0f, 12.0f, 0.0f, 0.0f, FNone) \
    B (hcFd2On, "hc_fd2_on", "HC Fast Dist 2 On", false, FNone) \
    F (hcFd2Pre, "hc_fd2_pre", "HC Fast Dist 2 Pre", Unit::Pct, 0.0f, 1.0f, 0.5f, 0.0f, FNone) \
    F (hcFd2Thres, "hc_fd2_thres", "HC Fast Dist 2 Threshold", Unit::Pct, 0.02f, 1.0f, 1.0f, 0.0f, FNone) \
    C (hcFd2Mode, "hc_fd2_mode", "HC Fast Dist 2 Type", hcFdModes, 0, FNone) \
    F (hcFd2Mix, "hc_fd2_mix", "HC Fast Dist 2 Mix", Unit::Pct, 0.0f, 1.0f, 1.0f, 0.0f, FNone) \
    F (hcFd2Post, "hc_fd2_post", "HC Fast Dist 2 Post", Unit::Db, -24.0f, 12.0f, 0.0f, 0.0f, FNone) \
    F (hcFdAsym, "hc_fd_asym", "HC Fast Dist Asymmetry", Unit::Pct, 0.0f, 1.0f, 0.0f, 0.0f, FNone) \
    F (hcFdPos, "hc_fd_pos", "HC Fast Dist + Drive", Unit::Db, -12.0f, 12.0f, 0.0f, 0.0f, FNone) \
    F (hcFdNeg, "hc_fd_neg", "HC Fast Dist - Drive", Unit::Db, -12.0f, 12.0f, 0.0f, 0.0f, FNone) \
    F (hcFdBias, "hc_fd_bias", "HC Fast Dist Bias", Unit::Bip, -1.0f, 1.0f, 0.0f, 0.0f, FNone) \
    F (hcOutPunch, "hc_out_punch_db", "HC Out Punch", Unit::Db, -40.0f, 6.0f, 0.0f, 0.0f, FNone) \
    F (hcOutBody, "hc_out_body_db", "HC Out Body", Unit::Db, -40.0f, 6.0f, 0.0f, 0.0f, FNone) \
    B (hcMsPost, "hc_ms_post", "HC Mid Scream After Drive", false, FNone) \
    F (hcPnMix, "hc_pn_mix", "HC Pre Noise", Unit::Pct, 0.0f, 2.0f, 0.0f, 0.0f, FNone) \
    F (hcPnHold, "hc_pn_hold", "HC Pre Noise Hold", Unit::Ms, 0.0f, 80.0f, 10.0f, 0.0f, FNone) \
    F (hcPnLen, "hc_pn_len", "HC Pre Noise Length", Unit::Ms, 2.0f, 200.0f, 40.0f, 40.0f, FNone) \
    F (hcPnHz, "hc_pn_hz", "HC Pre Noise Tone", Unit::Hz, 300.0f, 9000.0f, 2500.0f, 2500.0f, FNone) \
    F (hcPnGrain, "hc_pn_grain", "HC Pre Noise Grain", Unit::Pct, 0.0f, 1.0f, 0.0f, 0.0f, FNone) \
    F (hcRvMix, "hc_rv_mix", "HC CZ Room", Unit::Pct, 0.0f, 2.0f, 0.0f, 0.0f, FNone) \
    C (hcRvSrc, "hc_rv_src", "HC CZ Room Send", hcRvSrcs, 0, FNone) \
    F (hcRvSize, "hc_rv_size", "HC CZ Room Size", Unit::Pct, 0.0f, 1.0f, 0.4f, 0.4f, FNone) \
    F (hcRvDecay, "hc_rv_decay", "HC CZ Room Decay", Unit::Ms, 30.0f, 800.0f, 150.0f, 150.0f, FNone) \
    F (hcRvPre, "hc_rv_pre", "HC CZ Room Pre-Delay", Unit::Ms, 0.0f, 30.0f, 2.0f, 0.0f, FNone) \
    F (hcRvDiff, "hc_rv_diff", "HC CZ Room Diffusion", Unit::Pct, 0.0f, 1.0f, 0.7f, 0.7f, FNone) \
    F (hcRvLowCut, "hc_rv_lowcut", "HC CZ Room Low Cut", Unit::Hz, 100.0f, 800.0f, 300.0f, 300.0f, FNone) \
    F (hcRvHighCut, "hc_rv_highcut", "HC CZ Room High Cut", Unit::Hz, 1000.0f, 12000.0f, 4500.0f, 4500.0f, FNone) \
    F (hcRvHold, "hc_rv_hold", "HC CZ Room Gate Hold", Unit::Ms, 0.0f, 300.0f, 50.0f, 50.0f, FNone) \
    F (hcRvRel, "hc_rv_rel", "HC CZ Room Gate Release", Unit::Ms, 1.0f, 300.0f, 25.0f, 25.0f, FNone) \
    /* ================= LANES (owner 2026-11-28, LANES_REWORK.md): the patch = up to 16 independent LANE slots ================= */ \
    B (lanesOn, "lanes_on", "Lanes Mode", false, FGlobal) \
    /* SINE lane type (SUB / BASS / TONE): own params, stored per lane */ \
    C (lsWave, "ls_wave", "Sine Wave", lsWaves, 0, FNone) \
    F (lsStart, "ls_start", "Sine Pitch Start", Unit::Semi, 0.0f, 60.0f, 0.0f, 0.0f, FNone) \
    F (lsTime, "ls_time", "Sine Pitch Time", Unit::Ms, 1.0f, 500.0f, 40.0f, 40.0f, FNone) \
    F (lsCurve, "ls_curve", "Sine Pitch Curve", Unit::Pct, 0.0f, 1.0f, 0.5f, 0.5f, FNone) \
    F (lsHarm, "ls_harm", "Sine Harmonics", Unit::Pct, 0.0f, 1.0f, 0.0f, 0.0f, FNone) \
    F (lsPhase, "ls_phase", "Sine Phase", Unit::Deg, 0.0f, 360.0f, 0.0f, 0.0f, FNone) \
    /* NOISE lane type */ \
    C (lzType, "lz_type", "Noise Type", lzTypes, 0, FNone) \
    F (lzTone, "lz_tone", "Noise Tone", Unit::Hz, 200.0f, 12000.0f, 2500.0f, 2500.0f, FNone) \
    F (lzWidth, "lz_width", "Noise Band Width", Unit::Pct, 0.0f, 1.0f, 0.6f, 0.6f, FNone) \
    F (lzGrain, "lz_grain", "Noise Grain", Unit::Pct, 0.0f, 1.0f, 0.0f, 0.0f, FNone) \
    FGE_LANE (F, B, C, 1) FGE_LANE (F, B, C, 2) FGE_LANE (F, B, C, 3) FGE_LANE (F, B, C, 4) FGE_LANE (F, B, C, 5) FGE_LANE (F, B, C, 6) \
    FGE_LANE (F, B, C, 7) FGE_LANE (F, B, C, 8) FGE_LANE (F, B, C, 9) FGE_LANE (F, B, C, 10) FGE_LANE (F, B, C, 11) FGE_LANE (F, B, C, 12) \
    FGE_LANE (F, B, C, 13) FGE_LANE (F, B, C, 14) FGE_LANE (F, B, C, 15) FGE_LANE (F, B, C, 16) \
    FGE_LGROUP (F, B, C, 1) FGE_LGROUP (F, B, C, 2) FGE_LGROUP (F, B, C, 3) FGE_LGROUP (F, B, C, 4) \
    /* LANE FX (owner 2026-11-29): every lane's own rack of 6 slots */ \
    FGE_LANE_FX (F, B, C, 1) FGE_LANE_FX (F, B, C, 2) FGE_LANE_FX (F, B, C, 3) FGE_LANE_FX (F, B, C, 4) FGE_LANE_FX (F, B, C, 5) FGE_LANE_FX (F, B, C, 6) FGE_LANE_FX (F, B, C, 7) FGE_LANE_FX (F, B, C, 8) FGE_LANE_FX (F, B, C, 9) FGE_LANE_FX (F, B, C, 10) FGE_LANE_FX (F, B, C, 11) FGE_LANE_FX (F, B, C, 12) FGE_LANE_FX (F, B, C, 13) FGE_LANE_FX (F, B, C, 14) FGE_LANE_FX (F, B, C, 15) FGE_LANE_FX (F, B, C, 16) \
    /* LANE STICK TO (owner 2026-12-01): a lane locked to one note, whatever note plays the kick */ \
    FGE_LANE_STICK (F, B, C, 1) FGE_LANE_STICK (F, B, C, 2) FGE_LANE_STICK (F, B, C, 3) FGE_LANE_STICK (F, B, C, 4) FGE_LANE_STICK (F, B, C, 5) FGE_LANE_STICK (F, B, C, 6) FGE_LANE_STICK (F, B, C, 7) FGE_LANE_STICK (F, B, C, 8) \
     FGE_LANE_STICK (F, B, C, 9) FGE_LANE_STICK (F, B, C, 10) FGE_LANE_STICK (F, B, C, 11) FGE_LANE_STICK (F, B, C, 12) FGE_LANE_STICK (F, B, C, 13) FGE_LANE_STICK (F, B, C, 14) FGE_LANE_STICK (F, B, C, 15) FGE_LANE_STICK (F, B, C, 16) \
    /* REVERSE BASS lane type (owner 2026-12-04: the RE4GE reverse bass inside 4GE, DSP/Tone/ReverseBass.h): one beat after the kick */ \
    C (rbLength,    "rb_length",     "Reverse Length",       rbLengths, 2, FNone) \
    F (rbDelay,     "rb_delay",      "Reverse Delay",        Unit::Pct,   0.0f,   0.9f,   0.28f,  0.0f,   FMod) \
    F (rbSwell,     "rb_swell",      "Reverse Swell",        Unit::Pct,   0.05f,  1.0f,   0.5f,   0.0f,   FMod) \
    F (rbCurve,     "rb_curve",      "Reverse Curve",        Unit::Bip,  -1.0f,   1.0f,  -0.4f,   0.0f,   FMod) \
    F (rbSustain,   "rb_sustain",    "Reverse Sustain",      Unit::Pct,   0.0f,   1.0f,   0.4f,   0.0f,   FMod) \
    F (rbDecay,     "rb_decay",      "Reverse Decay",        Unit::Pct,   0.0f,   1.0f,   0.6f,   0.0f,   FMod) \
    F (rbGap,       "rb_gap",        "Reverse Gap",          Unit::Pct,   0.0f,   0.2f,   0.03f,  0.0f,   FMod) \
    C (rbPitchMode, "rb_pitch_mode", "Reverse Pitch Mode",   rbPitchModes, 3, FNone) \
    F (rbPitchAmt,  "rb_pitch_amt",  "Reverse Pitch Amount", Unit::Semi, -24.0f, 24.0f, -24.0f,   0.0f,   FMod) \
    F (rbPitchTime, "rb_pitch_time", "Reverse Pitch Time",   Unit::Ms,    5.0f, 400.0f,  60.0f,  60.0f,   FMod) \
    F (rbTune,      "rb_tune",       "Reverse Tune",         Unit::Semi, -24.0f, 24.0f,  12.0f,   0.0f,   FMod) \
    F (rbWave,      "rb_wave",       "Reverse Wave",         Unit::Pct,   0.0f,   1.0f,   0.3f,   0.0f,   FMod) \
    C (rbWarpMode,  "rb_warp_mode",  "Reverse Warp Mode",    rbWarpModes, 3, FNone) \
    F (rbWarp,      "rb_warp",       "Reverse Warp",         Unit::Pct,   0.0f,   1.0f,   0.17f,  0.0f,   FMod) \
    C (rbVoices,    "rb_voices",     "Reverse Unison",       rbVoices, 2, FNone) \
    F (rbDetune,    "rb_detune",     "Reverse Detune",       Unit::Cents, 0.0f,  50.0f,  18.0f,   0.0f,   FMod) \
    F (rbWidth,     "rb_width",      "Reverse Width",        Unit::Pct,   0.0f,   1.0f,   0.6f,   0.0f,   FMod) \
    F (rbDrive,     "rb_drive",      "Reverse Drive",        Unit::Db,    0.0f,  36.0f,  15.0f,   0.0f,   FMod) \
    F (rbAsym,      "rb_asym",       "Reverse Asymmetry",    Unit::Pct,   0.0f,   1.0f,   0.3f,   0.0f,   FMod) \
    F (rbClip,      "rb_clip",       "Reverse Clip",         Unit::Pct,   0.0f,   1.0f,   0.65f,  0.0f,   FMod) \
    F (rbBite,      "rb_bite",       "Reverse Bite",         Unit::Db,  -12.0f,  12.0f,   8.0f,   0.0f,   FMod) \
    F (rbBiteHz,    "rb_bite_hz",    "Reverse Bite Freq",    Unit::Hz,  500.0f, 6000.0f, 2000.0f, 2000.0f, FMod) \
    F (rbHighCut,   "rb_highcut",    "Reverse High Cut",     Unit::Hz, 1000.0f, 20000.0f, 16000.0f, 5000.0f, FMod) \
    F (rbSub,       "rb_sub",        "Reverse Sub",          Unit::Db,  -60.0f,   6.0f,  -4.0f,   0.0f,   FMod) \
    F (rbSubCut,    "rb_sub_cut",    "Reverse Sub Cut",      Unit::Hz,   60.0f, 300.0f, 120.0f, 120.0f,   FMod) \
    /* REVERSE BASS - LAYER 2 = BASS (owner 2026-12-04: "reverse jeszcze 2 layer powinien miec basowy"): a warm bass on the note under the main layer */ \
    F (rbBLevel,    "rb_b_level",    "Reverse Bass Layer Level", Unit::Db, -60.0f,  6.0f,  -6.0f,   0.0f,   FMod) \
    C (rbBWave,     "rb_b_wave",     "Reverse Bass Layer Wave",  lsWaves, 2, FNone) \
    F (rbBOct,      "rb_b_oct",      "Reverse Bass Layer Pitch", Unit::Semi, -24.0f, 24.0f, 0.0f,   0.0f,   FMod) \
    F (rbBDrive,    "rb_b_drive",    "Reverse Bass Layer Drive", Unit::Db,    0.0f, 24.0f,  6.0f,   0.0f,   FMod) \
    F (rbBTone,     "rb_b_tone",     "Reverse Bass Layer Tone",  Unit::Hz,   80.0f, 3000.0f, 400.0f, 400.0f, FMod) \
    F (rbBFollow,   "rb_b_follow",   "Reverse Bass Layer Pitch Follow", Unit::Pct, 0.0f, 1.0f, 1.0f,  0.0f,   FMod) \
    /* OSC lane type (owner 2026-12-04 "zwykly osc do lane, z niego wykrecic wszystko"): one plain oscillator (DSP/Lanes/OscLane.h), the lane FX rack = its chain */ \
    F (loWave,      "lo_wave",       "Osc Wave",             Unit::Pct,   0.0f,   1.0f,   0.0f,   0.0f,   FMod) \
    F (loPw,        "lo_pw",         "Osc Pulse Width",      Unit::Pct,   0.05f,  0.95f,  0.5f,   0.5f,   FMod) \
    F (loWarp,      "lo_warp",       "Osc Warp",             Unit::Pct,   0.0f,   1.0f,   0.0f,   0.0f,   FMod) \
    F (loPhase,     "lo_phase",      "Osc Start Phase",      Unit::Deg,   0.0f, 360.0f,   0.0f,   0.0f,   FNone) \
    F (loStart,     "lo_start",      "Osc Pitch Start",      Unit::Semi,  0.0f,  96.0f,  36.0f,   0.0f,   FMod) \
    F (loTime,      "lo_time",       "Osc Pitch Time",       Unit::Ms,    1.0f, 500.0f,  40.0f,  40.0f,   FMod) \
    F (loCurve,     "lo_curve",      "Osc Pitch Curve",      Unit::Pct,   0.0f,   1.0f,   0.5f,   0.0f,   FMod) \
    F (loHold,      "lo_hold",       "Osc Pitch Hold",       Unit::Ms,    0.0f,  50.0f,   0.0f,  10.0f,   FMod) \
    F (loEnd,       "lo_end",        "Osc Pitch End",        Unit::Semi, -24.0f, 24.0f,   0.0f,   0.0f,   FMod) \
    F (loFm,        "lo_fm",         "Osc FM Amount",        Unit::Pct,   0.0f,   1.0f,   0.0f,   0.0f,   FMod) \
    F (loFmRatio,   "lo_fm_ratio",   "Osc FM Ratio",         Unit::None,  0.25f, 16.0f,   2.0f,   2.0f,   FMod) \
    F (loFmDecay,   "lo_fm_decay",   "Osc FM Decay",         Unit::Ms,    1.0f, 2000.0f, 80.0f,  80.0f,   FMod) \
    F (loNoise,     "lo_noise",      "Osc Noise",            Unit::Pct,   0.0f,   1.0f,   0.0f,   0.0f,   FMod) \
    F (loNoiseHz,   "lo_noise_hz",   "Osc Noise Tone",       Unit::Hz,  200.0f, 12000.0f, 3000.0f, 3000.0f, FMod) \
    F (loNoiseDecay,"lo_noise_decay","Osc Noise Decay",      Unit::Ms,    1.0f, 2000.0f, 30.0f,  30.0f,   FMod) \
    C (loVoices,    "lo_voices",     "Osc Unison",           rbVoices, 0, FNone) \
    F (loDetune,    "lo_detune",     "Osc Detune",           Unit::Cents, 0.0f,  50.0f,  12.0f,   0.0f,   FMod) \
    F (loWidth,     "lo_width",      "Osc Width",            Unit::Pct,   0.0f,   1.0f,   0.5f,   0.0f,   FMod) \
    F (loSub,       "lo_sub",        "Osc Sub",              Unit::Db,  -60.0f,   6.0f, -60.0f,   0.0f,   FMod) \
    F (loDrive,     "lo_drive",      "Osc Drive",            Unit::Db,    0.0f,  48.0f,   0.0f,   0.0f,   FMod)
    // ---- APPEND NEW MODULES BELOW (module 03 ...) - never insert above

    // one LANE slot (LANES_REWORK.md 3): TYPE / ON / MUTE / SOLO / START / LENGTH / LEVEL / PAN / ADSR (relative to the lane) / PITCH /
    // own chain (DRIVE / LOW CUT / HIGH CUT) / GROUP + 8 QUICK knobs (0..1, their meaning = the lane type's 8 main parameters)
#define FGE_LANE(F, B, C, n) \
    C (ln##n##Type,    "ln" #n "_type",    "Lane " #n " Type",      laneTypes, 0, FNone) \
    B (ln##n##Mute,    "ln" #n "_mute",    "Lane " #n " Mute",      false, FNone) \
    B (ln##n##Solo,    "ln" #n "_solo",    "Lane " #n " Solo",      false, FNone) \
    F (ln##n##Start,   "ln" #n "_start",   "Lane " #n " Start",     Unit::Ms,   0.f, 1000.f, 0.f,   100.f, FMod) \
    F (ln##n##Length,  "ln" #n "_length",  "Lane " #n " Length",    Unit::Ms,   5.f, 2000.f, 400.f, 300.f, FMod) \
    F (ln##n##Level,   "ln" #n "_level",   "Lane " #n " Level",     Unit::Db, -60.f,   12.f, 0.f,   0.f,   FMod | FSmooth) \
    F (ln##n##Pan,     "ln" #n "_pan",     "Lane " #n " Pan",       Unit::Bip, -1.f,    1.f, 0.f,   0.f,   FMod) \
    F (ln##n##Attack,  "ln" #n "_attack",  "Lane " #n " Attack",    Unit::Ms,   0.f,  500.f, 0.5f,  10.f,  FMod) \
    F (ln##n##Decay,   "ln" #n "_decay",   "Lane " #n " Decay",     Unit::Ms,   1.f, 2000.f, 200.f, 200.f, FMod) \
    F (ln##n##Sustain, "ln" #n "_sustain", "Lane " #n " Sustain",   Unit::Pct,  0.f,    1.f, 1.f,   0.f,   FMod) \
    F (ln##n##Release, "ln" #n "_release", "Lane " #n " Release",   Unit::Ms,   1.f, 1000.f, 15.f,  50.f,  FMod) \
    F (ln##n##Pitch,   "ln" #n "_pitch",   "Lane " #n " Pitch",     Unit::Semi,-48.f,  48.f, 0.f,   0.f,   FMod) \
    F (ln##n##Drive,   "ln" #n "_drive",   "Lane " #n " Drive",     Unit::Db,   0.f,   36.f, 0.f,   0.f,   FMod) \
    F (ln##n##LowCut,  "ln" #n "_lowcut",  "Lane " #n " Low Cut",   Unit::Hz,  10.f, 2000.f, 10.f,  100.f, FMod) \
    F (ln##n##HighCut, "ln" #n "_highcut", "Lane " #n " High Cut",  Unit::Hz, 200.f,20000.f,20000.f,5000.f,FMod) \
    C (ln##n##Group,   "ln" #n "_group",   "Lane " #n " Group",     laneGroups, 0, FNone) \
    F (ln##n##Q1, "ln" #n "_q1", "Lane " #n " Knob 1", Unit::Pct, 0.f, 1.f, 0.f, 0.f, FMod) \
    F (ln##n##Q2, "ln" #n "_q2", "Lane " #n " Knob 2", Unit::Pct, 0.f, 1.f, 0.f, 0.f, FMod) \
    F (ln##n##Q3, "ln" #n "_q3", "Lane " #n " Knob 3", Unit::Pct, 0.f, 1.f, 0.f, 0.f, FMod) \
    F (ln##n##Q4, "ln" #n "_q4", "Lane " #n " Knob 4", Unit::Pct, 0.f, 1.f, 0.f, 0.f, FMod) \
    F (ln##n##Q5, "ln" #n "_q5", "Lane " #n " Knob 5", Unit::Pct, 0.f, 1.f, 0.f, 0.f, FMod) \
    F (ln##n##Q6, "ln" #n "_q6", "Lane " #n " Knob 6", Unit::Pct, 0.f, 1.f, 0.f, 0.f, FMod) \
    F (ln##n##Q7, "ln" #n "_q7", "Lane " #n " Knob 7", Unit::Pct, 0.f, 1.f, 0.f, 0.f, FMod) \
    F (ln##n##Q8, "ln" #n "_q8", "Lane " #n " Knob 8", Unit::Pct, 0.f, 1.f, 0.f, 0.f, FMod)
    // LANE FX: one slot = TYPE + 3 generic knobs (meaning by the type, Lanes/LaneFx.h) + MIX; the slot number = the order in the rack
#define FGE_LFX(F, B, C, n, s) \
    C (ln##n##Fx##s##Type, "ln" #n "_fx" #s "_type", "Lane " #n " FX " #s " Type", lfxTypes, 0, FNone) \
    F (ln##n##Fx##s##A,    "ln" #n "_fx" #s "_a",    "Lane " #n " FX " #s " A",    Unit::Pct, 0.f, 1.f, 0.5f, 0.f, FMod) \
    F (ln##n##Fx##s##B,    "ln" #n "_fx" #s "_b",    "Lane " #n " FX " #s " B",    Unit::Pct, 0.f, 1.f, 0.5f, 0.f, FMod) \
    F (ln##n##Fx##s##C,    "ln" #n "_fx" #s "_c",    "Lane " #n " FX " #s " C",    Unit::Pct, 0.f, 1.f, 0.5f, 0.f, FMod) \
    F (ln##n##Fx##s##Mix,  "ln" #n "_fx" #s "_mix",  "Lane " #n " FX " #s " Mix",  Unit::Pct, 0.f, 1.f, 1.f,  0.f, FMod)
#define FGE_LANE_FX(F, B, C, n) FGE_LFX (F, B, C, n, 1) FGE_LFX (F, B, C, n, 2) FGE_LFX (F, B, C, n, 3) FGE_LFX (F, B, C, n, 4) FGE_LFX (F, B, C, n, 5) FGE_LFX (F, B, C, n, 6)
    // STICK TO: ON = the lane plays on its NOTE (C0 .. B4) instead of the played MIDI note (its PITCH knob still moves it from there)
#define FGE_LANE_STICK(F, B, C, n) \
    B (ln##n##Stick,     "ln" #n "_stick",      "Lane " #n " Stick To",      false, FNone) \
    C (ln##n##StickNote, "ln" #n "_stick_note", "Lane " #n " Stick Note",    stickNotes, 19, FNone)
    // one LANE GROUP (the shared distortion of the lanes sent to it: e.g. the millennium "cz" noise + the tone in ONE drive)
#define FGE_LGROUP(F, B, C, n) \
    F (lg##n##Drive,   "lg" #n "_drive",   "Lane Group " #n " Drive",    Unit::Db,  0.f,   36.f, 12.f,  0.f,   FMod) \
    C (lg##n##Shape,   "lg" #n "_shape",   "Lane Group " #n " Shape",    lgShapes, 0, FNone) \
    F (lg##n##Asym,    "lg" #n "_asym",    "Lane Group " #n " Asymmetry",Unit::Pct, 0.f,   1.f, 0.f,   0.f,   FMod) \
    F (lg##n##Tone,    "lg" #n "_tone",    "Lane Group " #n " Tone",     Unit::Hz, 500.f,20000.f,20000.f,5000.f,FMod) \
    F (lg##n##Level,   "lg" #n "_level",   "Lane Group " #n " Level",    Unit::Db, -60.f,  12.f, 0.f,   0.f,   FMod | FSmooth)

    // per part pitch envelope (module 02, 5 + 6): ENABLE / AMOUNT / TIME SCALE / OFFSET + the LINK system
#define FGE_PITCH_PART(F, B, C, e, id, nm) \
    B (e##POn,      id "_penv_on",      nm " Pitch Env On",      true, FNone) \
    F (e##PAmount,  id "_penv_amount",  nm " Pitch Env Amount",  Unit::Pct,  0.f,   2.f,   1.f,   1.f,   FMod) \
    F (e##PScale,   id "_penv_scale",   nm " Pitch Time Scale",  Unit::Pct,  0.1f,  4.f,   1.f,   1.f,   FMod) \
    F (e##POffset,  id "_penv_offset",  nm " Pitch Env Offset",  Unit::Ms,   0.f, 2500.f,  0.f,  100.f,  FMod) \
    C (e##Link,     id "_link",         nm " Pitch Link",        linkModes, 0, FNone) \
    C (e##LinkSrc,  id "_link_source",  nm " Pitch Link Source", parts, 2, FNone) \
    F (e##FDepth,   id "_follow_depth", nm " Follow Depth",      Unit::Pct,  0.f,   2.f,   1.f,   1.f,   FMod) \
    F (e##FOffset,  id "_follow_offset",nm " Follow Offset",     Unit::Semi, -48.f, 48.f,  0.f,   0.f,   FMod) \
    F (e##FTime,    id "_follow_time",  nm " Follow Time",       Unit::Pct,  0.1f,  4.f,   1.f,   1.f,   FMod)
    // amplitude envelope (the A / D / S / R knobs of module 01 are its ADSR mode)
#define FGE_AMP_SLOT(F, B, C, e, id, nm) \
    C (e##Mode,     id "_mode",         nm " Mode",              envModes, 0, FNone) \
    F (e##Delay,    id "_delay",        nm " Delay",             Unit::Ms,   0.f, 2500.f,  0.f,  100.f,  FMod) \
    F (e##Curve,    id "_curve",        nm " Curve",             Unit::Pct,  0.f,   1.f,   0.5f,  0.f,   FMod) \
    F (e##Amount,   id "_amount",       nm " Amount",            Unit::Pct,  0.f,   1.f,   1.f,   0.f,   FMod) \
    C (e##Trig,     id "_trigger",      nm " Trigger",           triggers, 0, FNone) \
    B (e##Sync,     id "_sync",         nm " Sync",              false, FNone)
    // module 03: one oscillator (4 now, the engine is sized for 8). Routed INTO the parts (before their tone / drive),
    // so an oscillator sent to TAIL goes through the tail's character, envelope and cuts.
#define FGE_OSC(F, B, C, n) \
    B (osc##n##On,       "osc" #n "_on",         "Osc " #n " On",            false, FNone) \
    C (osc##n##Wave,     "osc" #n "_wave",       "Osc " #n " Waveform",      oscWaves, 2, FNone) \
    C (osc##n##Noise,    "osc" #n "_noise",      "Osc " #n " Noise Type",    noiseTypes, 0, FNone) \
    C (osc##n##Track,    "osc" #n "_track",      "Osc " #n " Pitch From",    oscTracks, 2, FNone) \
    F (osc##n##Freq,     "osc" #n "_freq",       "Osc " #n " Frequency",     Unit::Hz,    20.f,  4000.f, 110.f, 200.f, FMod) \
    F (osc##n##Oct,      "osc" #n "_octave",     "Osc " #n " Octave",        Unit::None,  -4.f,   4.f,   0.f,   0.f,   FMod) \
    F (osc##n##Semi,     "osc" #n "_semitone",   "Osc " #n " Semitone",      Unit::Semi, -24.f,  24.f,   0.f,   0.f,   FMod) \
    F (osc##n##Fine,     "osc" #n "_fine",       "Osc " #n " Fine",          Unit::Cents,-100.f, 100.f,  0.f,   0.f,   FMod) \
    F (osc##n##Ratio,    "osc" #n "_ratio",      "Osc " #n " FM Ratio",      Unit::None,   0.1f,  32.f,  1.f,   2.f,   FMod) \
    F (osc##n##RatioFine,"osc" #n "_ratio_fine", "Osc " #n " FM Fine",       Unit::Bip,   -1.f,   1.f,   0.f,   0.f,   FMod) \
    F (osc##n##Level,    "osc" #n "_level",      "Osc " #n " Level",         Unit::Db,   -60.f,  12.f,  -6.f,   0.f,   FMod | FSmooth) \
    F (osc##n##Pan,      "osc" #n "_pan",        "Osc " #n " Pan",           Unit::Bip,   -1.f,   1.f,   0.f,   0.f,   FMod) \
    F (osc##n##Phase,    "osc" #n "_phase",      "Osc " #n " Phase",         Unit::Deg,    0.f, 360.f,   0.f,   0.f,   FNone) \
    C (osc##n##PhMode,   "osc" #n "_phase_mode", "Osc " #n " Phase Mode",    phaseModes, 0, FNone) \
    F (osc##n##PhRand,   "osc" #n "_phase_random","Osc " #n " Phase Random", Unit::Pct,   0.f,   1.f,   1.f,   0.f,   FNone) \
    C (osc##n##PhSrc,    "osc" #n "_phase_source","Osc " #n " Phase Source", oscSelect, 0, FNone) \
    B (osc##n##Invert,   "osc" #n "_invert",     "Osc " #n " Phase Invert",  false, FNone) \
    F (osc##n##Pw,       "osc" #n "_pw",         "Osc " #n " Pulse Width",   Unit::Pct,  0.01f,  0.99f, 0.5f,  0.f,   FMod) \
    F (osc##n##Uni,      "osc" #n "_unison",     "Osc " #n " Unison",        Unit::None,   1.f,  16.f,  1.f,   0.f,   FMod) \
    F (osc##n##Detune,   "osc" #n "_detune",     "Osc " #n " Detune",        Unit::Pct,    0.f,   1.f,   0.2f,  0.f,   FMod) \
    F (osc##n##Spread,   "osc" #n "_spread",     "Osc " #n " Stereo Spread", Unit::Pct,    0.f,   1.f,   0.5f,  0.f,   FMod) \
    F (osc##n##Blend,    "osc" #n "_blend",      "Osc " #n " Unison Blend",  Unit::Pct,    0.f,   1.f,   1.f,   0.f,   FMod) \
    C (osc##n##UniMode,  "osc" #n "_unison_mode","Osc " #n " Unison Mode",   uniModes, 0, FNone) \
    C (osc##n##UniPh,    "osc" #n "_unison_phase","Osc " #n " Unison Phase", uniPhases, 1, FNone) \
    F (osc##n##Seed,     "osc" #n "_seed",       "Osc " #n " Seed",          Unit::None,   0.f, 9999.f, (float) n, 0.f, FNone) \
    F (osc##n##FmFb,     "osc" #n "_fm_feedback","Osc " #n " FM Feedback",   Unit::Pct,    0.f,   1.f,   0.f,   0.f,   FMod) \
    F (osc##n##FmEnv,    "osc" #n "_fm_env",     "Osc " #n " FM Envelope",   Unit::Pct,    0.f,   1.f,   0.f,   0.f,   FMod) \
    F (osc##n##ModDecay, "osc" #n "_mod_decay",  "Osc " #n " FM / Ring Decay",Unit::Ms,    1.f, 2000.f, 150.f, 150.f, FMod) \
    C (osc##n##RingSrc,  "osc" #n "_ring_source","Osc " #n " Ring Source",   ringSources, 0, FNone) \
    F (osc##n##RingAmt,  "osc" #n "_ring_amount","Osc " #n " Ring Amount",   Unit::Pct,    0.f,   1.f,   1.f,   0.f,   FMod) \
    F (osc##n##RingMix,  "osc" #n "_ring_mix",   "Osc " #n " Ring Mix",      Unit::Pct,    0.f,   1.f,   1.f,   0.f,   FMod) \
    F (osc##n##RingHz,   "osc" #n "_ring_freq",  "Osc " #n " Ring Frequency",Unit::Hz,    20.f, 8000.f, 440.f, 500.f, FMod) \
    F (osc##n##RingEnv,  "osc" #n "_ring_env",   "Osc " #n " Ring Envelope", Unit::Pct,    0.f,   1.f,   0.f,   0.f,   FMod) \
    C (osc##n##SyncSrc,  "osc" #n "_sync_source","Osc " #n " Sync Master",   syncSources, 0, FNone) \
    C (osc##n##SyncMode, "osc" #n "_sync_mode",  "Osc " #n " Sync Mode",     syncModes, 0, FNone) \
    F (osc##n##SyncAmt,  "osc" #n "_sync_amount","Osc " #n " Sync Amount",   Unit::Pct,    0.f,   1.f,   0.3f,  0.f,   FMod) \
    F (osc##n##ToPunch,  "osc" #n "_to_punch",   "Osc " #n " -> Punch",      Unit::Db,   -60.f,  12.f, -60.f,   0.f,   FMod | FSmooth) \
    F (osc##n##ToBody,   "osc" #n "_to_body",    "Osc " #n " -> Body",       Unit::Db,   -60.f,  12.f, -60.f,   0.f,   FMod | FSmooth) \
    F (osc##n##ToTail,   "osc" #n "_to_tail",    "Osc " #n " -> Tail",       Unit::Db,   -60.f,  12.f,   0.f,   0.f,   FMod | FSmooth) \
    F (osc##n##ToSub,    "osc" #n "_to_sub",     "Osc " #n " -> Sub",        Unit::Db,   -60.f,  12.f, -60.f,   0.f,   FMod | FSmooth) \
    C (osc##n##WtTable,  "osc" #n "_wt_table",   "Osc " #n " Wavetable",     wtTables, 0, FNone) \
    F (osc##n##WtPos,    "osc" #n "_wt_position","Osc " #n " WT Position",   Unit::Pct,    0.f,   1.f,   0.f,   0.f,   FMod) \
    F (osc##n##WtMorph,  "osc" #n "_wt_morph",   "Osc " #n " WT Morph",      Unit::Pct,    0.f,   1.f,   0.f,   0.f,   FMod) \
    C (osc##n##WtMode,   "osc" #n "_wt_mode",    "Osc " #n " WT Mode",       wtModes, 0, FNone) \
    F (osc##n##WtStart,  "osc" #n "_wt_start",   "Osc " #n " WT Start",      Unit::Pct,    0.f,   1.f,   0.f,   0.f,   FMod) \
    F (osc##n##WtEnd,    "osc" #n "_wt_end",     "Osc " #n " WT End",        Unit::Pct,    0.f,   1.f,   1.f,   0.f,   FMod) \
    F (osc##n##WtRate,   "osc" #n "_wt_scan",    "Osc " #n " WT Scan Time",  Unit::Ms,     5.f, 4000.f, 300.f, 300.f, FMod) \
    F (osc##n##HAmount,  "osc" #n "_h_amount",   "Osc " #n " Harmonic Amount",Unit::Pct,   0.f,   2.f,   1.f,   1.f,   FMod) \
    F (osc##n##HOdd,     "osc" #n "_h_odd",      "Osc " #n " Odd Harmonics", Unit::Pct,    0.f,   2.f,   1.f,   1.f,   FMod) \
    F (osc##n##HEven,    "osc" #n "_h_even",     "Osc " #n " Even Harmonics",Unit::Pct,    0.f,   2.f,   1.f,   1.f,   FMod) \
    F (osc##n##HRoll,    "osc" #n "_h_rolloff",  "Osc " #n " Harmonic Roll-off",Unit::Pct, 0.f,   1.f,   0.f,   0.f,   FMod) \
    F (osc##n##HTilt,    "osc" #n "_h_tilt",     "Osc " #n " Harmonic Tilt", Unit::Bip,   -1.f,   1.f,   0.f,   0.f,   FMod) \
    F (osc##n##HSpread,  "osc" #n "_h_spread",   "Osc " #n " Harmonic Spread",Unit::Pct,   0.f,   1.f,   0.f,   0.f,   FMod) \
    F (osc##n##HPhase,   "osc" #n "_h_phase",    "Osc " #n " Harmonic Phase",Unit::Pct,    0.f,   1.f,   0.f,   0.f,   FMod) \
    F (osc##n##HRandom,  "osc" #n "_h_random",   "Osc " #n " Harmonic Random",Unit::Pct,   0.f,   1.f,   0.f,   0.f,   FMod)
    // module 04: NOISE generator (A / B)
#define FGE_NOISE(F, B, C, X, id, nm) \
    B (noise##X##On,     id "_on",          nm " On",               false, FNone) \
    C (noise##X##Type,   id "_type",        nm " Source",           noiseKinds, 0, FNone) \
    F (noise##X##Level,  id "_level",       nm " Level",            Unit::Db,  -60.f,  12.f, -12.f,  0.f,  FMod | FSmooth) \
    F (noise##X##Color,  id "_color",       nm " Color",            Unit::Bip,  -1.f,   1.f,   0.f,  0.f,  FMod) \
    C (noise##X##Filter, id "_filter",      nm " Filter",           filterTypes, 0, FNone) \
    F (noise##X##Cutoff, id "_cutoff",      nm " Cutoff",           Unit::Hz,   20.f, 20000.f, 20000.f, 1000.f, FMod) \
    F (noise##X##Reso,   id "_resonance",   nm " Resonance",        Unit::Pct,   0.f,   1.f,   0.f,  0.f,  FMod) \
    F (noise##X##Drive,  id "_drive",       nm " Drive",            Unit::Pct,   0.f,   1.f,   0.f,  0.f,  FMod) \
    F (noise##X##Attack, id "_attack",      nm " Attack",           Unit::Ms,    0.f, 2500.f,  0.5f, 20.f, FMod) \
    F (noise##X##Decay,  id "_decay",       nm " Decay",            Unit::Ms,    1.f, 2500.f, 60.f,  80.f, FMod) \
    F (noise##X##Length, id "_length",      nm " Length",           Unit::Ms,    1.f, 2500.f, 150.f, 150.f, FMod) \
    F (noise##X##Mix,    id "_mix",         nm " Mix",              Unit::Pct,   0.f,   1.f,   1.f,  0.f,  FMod) \
    F (noise##X##Width,  id "_width",       nm " Stereo Width",     Unit::Pct,   0.f,   1.f,   0.f,  0.f,  FMod) \
    B (noise##X##Track,  id "_track",       nm " Pitch Tracking",   false, FNone) \
    C (noise##X##Env,    id "_env",         nm " Envelope",         noiseEnvSources, 0, FNone) \
    F (noise##X##ResHz,  id "_res_freq",    nm " Resonator Freq",   Unit::Hz,  100.f, 12000.f, 3000.f, 2000.f, FMod) \
    F (noise##X##ResQ,   id "_res_q",       nm " Resonator Q",      Unit::Pct,   0.f,   1.f,   0.5f, 0.f,  FMod) \
    F (noise##X##ResAmt, id "_res_amount",  nm " Resonator Amount", Unit::Pct,   0.f,   1.f,   0.8f, 0.f,  FMod) \
    F (noise##X##Metal,  id "_metal",       nm " Metallic Character",Unit::Pct,  0.f,   1.f,   0.5f, 0.f,  FMod) \
    F (noise##X##Bits,   id "_bits",        nm " Bit Depth",        Unit::None,  1.f,  16.f,   6.f,  0.f,  FMod) \
    F (noise##X##Srr,    id "_sr_reduce",   nm " Sample Rate Reduce",Unit::Pct,  0.f,   1.f,   0.4f, 0.f,  FMod) \
    F (noise##X##Quant,  id "_quant",       nm " Quantization",     Unit::Pct,   0.f,   1.f,   0.f,  0.f,  FMod) \
    F (noise##X##Grain,  id "_grain",       nm " Grain Amount",     Unit::Pct,   0.f,   1.f,   0.f,  0.f,  FMod) \
    F (noise##X##Seed,   id "_seed",        nm " Seed",             Unit::None,  0.f, 9999.f, 11.f,  0.f,  FNone) \
    C (noise##X##RMode,  id "_random_mode", nm " Random Mode",      randomModes, 1, FNone) \
    F (noise##X##RAmt,   id "_random_amount",nm " Random Amount",   Unit::Pct,   0.f,   1.f,   1.f,  0.f,  FNone) \
    F (noise##X##ToPunch,id "_to_punch",    nm " -> Punch",         Unit::Db,  -60.f,  12.f, -60.f,  0.f,  FMod | FSmooth) \
    F (noise##X##ToBody, id "_to_body",     nm " -> Body",          Unit::Db,  -60.f,  12.f, -60.f,  0.f,  FMod | FSmooth) \
    F (noise##X##ToTail, id "_to_tail",     nm " -> Tail",          Unit::Db,  -60.f,  12.f, -60.f,  0.f,  FMod | FSmooth) \
    F (noise##X##ToSub,  id "_to_sub",      nm " -> Sub",           Unit::Db,  -60.f,  12.f, -60.f,  0.f,  FMod | FSmooth) \
    F (noise##X##ToTex,  id "_to_texture",  nm " -> Texture Bus",   Unit::Db,  -60.f,  12.f,   0.f,  0.f,  FMod | FSmooth) \
    B (noise##X##ModOn,  id "_mod_on",      nm " Mod Env On",       false, FNone) \
    C (noise##X##ModMode,id "_mod_mode",    nm " Mod Env Mode",     envModes, 0, FNone) \
    F (noise##X##ModA,   id "_mod_attack",  nm " Mod Env Attack",   Unit::Ms,    0.f, 2500.f,  0.f,  20.f, FMod) \
    F (noise##X##ModD,   id "_mod_decay",   nm " Mod Env Decay",    Unit::Ms,    1.f, 2500.f, 40.f,  80.f, FMod) \
    F (noise##X##ModLvl, id "_mod_level",   nm " Mod -> Level",     Unit::Bip,  -1.f,   1.f,   0.f,  0.f,  FMod) \
    F (noise##X##ModCut, id "_mod_cutoff",  nm " Mod -> Cutoff",    Unit::Bip,  -1.f,   1.f,   0.f,  0.f,  FMod) \
    F (noise##X##ModRes, id "_mod_resonance",nm " Mod -> Resonance",Unit::Bip,  -1.f,   1.f,   0.f,  0.f,  FMod) \
    F (noise##X##ModDrv, id "_mod_drive",   nm " Mod -> Drive",     Unit::Bip,  -1.f,   1.f,   0.f,  0.f,  FMod) \
    F (noise##X##ModCol, id "_mod_color",   nm " Mod -> Color",     Unit::Bip,  -1.f,   1.f,   0.f,  0.f,  FMod) \
    F (noise##X##ModWid, id "_mod_width",   nm " Mod -> Width",     Unit::Bip,  -1.f,   1.f,   0.f,  0.f,  FMod) \
    F (noise##X##ModGrn, id "_mod_grain",   nm " Mod -> Grain",     Unit::Bip,  -1.f,   1.f,   0.f,  0.f,  FMod)
    // module 05: one DISTORTION STAGE (16 in a pool; each stage sits at a LOCATION in an ORDER, serial / parallel / multiband)
#define FGE_DIST(F, B, C, n) \
    B (dist##n##On,      "dist" #n "_on",          "Dist " #n " On",              false, FNone) \
    C (dist##n##Loc,     "dist" #n "_location",    "Dist " #n " Location",        distLocations, 0, FNone) \
    F (dist##n##Order,   "dist" #n "_order",       "Dist " #n " Order",           Unit::None,  1.f,  16.f, (float) n, 0.f, FNone) \
    C (dist##n##Path,    "dist" #n "_path",        "Dist " #n " Path",            distPaths, 0, FNone) \
    C (dist##n##Band,    "dist" #n "_band",        "Dist " #n " Band",            distBands, 0, FNone) \
    C (dist##n##Type,    "dist" #n "_type",        "Dist " #n " Type",            distTypes, 0, FNone) \
    C (dist##n##MorphT,  "dist" #n "_morph_type",  "Dist " #n " Morph To",        distTypes, 1, FNone) \
    F (dist##n##Morph,   "dist" #n "_morph",       "Dist " #n " Morph",           Unit::Pct,   0.f,   1.f,  0.f,  0.f,  FMod) \
    F (dist##n##Drive,   "dist" #n "_drive",       "Dist " #n " Drive",           Unit::Pct,   0.f,   1.f,  0.4f, 0.f,  FMod) \
    C (dist##n##DCurve,  "dist" #n "_drive_curve", "Dist " #n " Drive Curve",     driveCurves, 1, FNone) \
    F (dist##n##In,      "dist" #n "_input",       "Dist " #n " Input Gain",      Unit::Db,  -24.f,  24.f,  0.f,  0.f,  FMod) \
    F (dist##n##Out,     "dist" #n "_output",      "Dist " #n " Output Gain",     Unit::Db,  -24.f,  12.f,  0.f,  0.f,  FMod) \
    F (dist##n##Mix,     "dist" #n "_mix",         "Dist " #n " Mix",             Unit::Pct,   0.f,   1.f,  1.f,  0.f,  FMod) \
    B (dist##n##Auto,    "dist" #n "_auto_gain",   "Dist " #n " Auto Gain",       true, FNone) \
    F (dist##n##Bias,    "dist" #n "_bias",        "Dist " #n " Bias",            Unit::Bip,  -1.f,   1.f,  0.f,  0.f,  FMod) \
    F (dist##n##Sym,     "dist" #n "_symmetry",    "Dist " #n " Symmetry",        Unit::Bip,  -1.f,   1.f,  0.f,  0.f,  FMod) \
    F (dist##n##Thr,     "dist" #n "_threshold",   "Dist " #n " Threshold",       Unit::Pct,   0.f,   1.f,  0.8f, 0.f,  FMod) \
    F (dist##n##Shape,   "dist" #n "_shape",       "Dist " #n " Knee / Hardness / Warmth / Amount", Unit::Pct, 0.f, 1.f, 0.5f, 0.f, FMod) \
    F (dist##n##Ceil,    "dist" #n "_ceiling",     "Dist " #n " Ceiling",         Unit::Db,  -24.f,   0.f, -3.f,  0.f,  FMod) \
    F (dist##n##Even,    "dist" #n "_even",        "Dist " #n " Even Harmonics",  Unit::Pct,   0.f,   1.f,  0.4f, 0.f,  FMod) \
    F (dist##n##Odd,     "dist" #n "_odd",         "Dist " #n " Odd Harmonics",   Unit::Pct,   0.f,   1.f,  0.8f, 0.f,  FMod) \
    F (dist##n##Stages,  "dist" #n "_fold_stages", "Dist " #n " Fold Stages",     Unit::None,  1.f,   8.f,  3.f,  0.f,  FMod) \
    F (dist##n##NegDrv,  "dist" #n "_neg_drive",   "Dist " #n " Negative Drive",  Unit::Pct,   0.f,   1.f,  0.7f, 0.f,  FMod) \
    F (dist##n##NegThr,  "dist" #n "_neg_threshold","Dist " #n " Negative Threshold",Unit::Pct, 0.f,   1.f,  0.5f, 0.f,  FMod) \
    F (dist##n##Bits,    "dist" #n "_bits",        "Dist " #n " Bit Depth",       Unit::None,  1.f,  24.f,  8.f,  0.f,  FMod) \
    F (dist##n##Srr,     "dist" #n "_sr_reduce",   "Dist " #n " Sample Rate Reduction", Unit::Pct, 0.01f, 1.f, 0.3f, 0.f, FMod) \
    C (dist##n##Dither,  "dist" #n "_dither",      "Dist " #n " Dither",          ditherModes, 0, FNone) \
    C (dist##n##Rect,    "dist" #n "_rect_mode",   "Dist " #n " Rectifier Mode",  rectModes, 1, FNone) \
    C (dist##n##Interp,  "dist" #n "_curve_interp","Dist " #n " Curve Interpolation", curveInterps, 1, FNone) \
    C (dist##n##Os,      "dist" #n "_oversampling","Dist " #n " Oversampling",    stageOversampling, 0, FNone) \
    B (dist##n##PreOn,   "dist" #n "_pre_on",      "Dist " #n " Pre Filter On",   false, FNone) \
    C (dist##n##PreType, "dist" #n "_pre_type",    "Dist " #n " Pre Filter Type", distFilterTypes, 1, FNone) \
    F (dist##n##PreCut,  "dist" #n "_pre_cutoff",  "Dist " #n " Pre Cutoff",      Unit::Hz,   20.f, 20000.f, 120.f, 1000.f, FMod) \
    F (dist##n##PreRes,  "dist" #n "_pre_resonance","Dist " #n " Pre Resonance",  Unit::Pct,   0.f,   1.f,  0.f,  0.f,  FMod) \
    F (dist##n##PreDrv,  "dist" #n "_pre_drive",   "Dist " #n " Pre Filter Drive",Unit::Pct,   0.f,   1.f,  0.f,  0.f,  FMod) \
    C (dist##n##PreSlope,"dist" #n "_pre_slope",   "Dist " #n " Pre Slope",       filterSlopes, 1, FNone) \
    B (dist##n##PostOn,  "dist" #n "_post_on",     "Dist " #n " Post Filter On",  false, FNone) \
    C (dist##n##PostType,"dist" #n "_post_type",   "Dist " #n " Post Filter Type",distFilterTypes, 0, FNone) \
    F (dist##n##PostCut, "dist" #n "_post_cutoff", "Dist " #n " Post Cutoff",     Unit::Hz,   20.f, 20000.f, 8000.f, 1000.f, FMod) \
    F (dist##n##PostRes, "dist" #n "_post_resonance","Dist " #n " Post Resonance",Unit::Pct,   0.f,   1.f,  0.f,  0.f,  FMod) \
    F (dist##n##PostDrv, "dist" #n "_post_drive",  "Dist " #n " Post Filter Drive",Unit::Pct,  0.f,   1.f,  0.f,  0.f,  FMod) \
    C (dist##n##PostSlope,"dist" #n "_post_slope", "Dist " #n " Post Slope",      filterSlopes, 1, FNone) \
    F (dist##n##PostMix, "dist" #n "_post_mix",    "Dist " #n " Post Filter Mix", Unit::Pct,   0.f,   1.f,  1.f,  0.f,  FMod) \
    C (dist##n##ModSrc,  "dist" #n "_mod_source",  "Dist " #n " Mod Source",      distModSources, 0, FNone) \
    F (dist##n##ModA,    "dist" #n "_mod_attack",  "Dist " #n " Mod Attack",      Unit::Ms,    0.f, 2500.f, 20.f, 50.f,  FMod) \
    F (dist##n##ModD,    "dist" #n "_mod_decay",   "Dist " #n " Mod Decay",       Unit::Ms,    1.f, 2500.f, 200.f, 200.f, FMod) \
    F (dist##n##MDrive,  "dist" #n "_mod_drive",   "Dist " #n " Mod -> Drive",    Unit::Bip,  -1.f,   1.f,  0.f,  0.f,  FMod) \
    F (dist##n##MBias,   "dist" #n "_mod_bias",    "Dist " #n " Mod -> Bias",     Unit::Bip,  -1.f,   1.f,  0.f,  0.f,  FMod) \
    F (dist##n##MThr,    "dist" #n "_mod_threshold","Dist " #n " Mod -> Threshold",Unit::Bip, -1.f,   1.f,  0.f,  0.f,  FMod) \
    F (dist##n##MFold,   "dist" #n "_mod_fold",    "Dist " #n " Mod -> Fold / Shape",Unit::Bip,-1.f,  1.f,  0.f,  0.f,  FMod) \
    F (dist##n##MMix,    "dist" #n "_mod_mix",     "Dist " #n " Mod -> Mix",      Unit::Bip,  -1.f,   1.f,  0.f,  0.f,  FMod) \
    F (dist##n##MOut,    "dist" #n "_mod_output",  "Dist " #n " Mod -> Output",   Unit::Bip,  -1.f,   1.f,  0.f,  0.f,  FMod) \
    F (dist##n##MCut,    "dist" #n "_mod_cutoff",  "Dist " #n " Mod -> Post Cutoff",Unit::Bip, -1.f,  1.f,  0.f,  0.f,  FMod)
    // module 06: FILTER ENGINE instance (8)
#define FGE_FLT(F, B, C, n) \
    B (flt##n##On,      "flt" #n "_on",          "Filter " #n " On",            false, FNone) \
    C (flt##n##Loc,     "flt" #n "_location",    "Filter " #n " Location",      m06Locations, 3, FNone) \
    C (flt##n##Pos,     "flt" #n "_position",    "Filter " #n " Position",      m06Positions, 0, FNone) \
    F (flt##n##Order,   "flt" #n "_order",       "Filter " #n " Order",         Unit::None,  1.f,   8.f, (float) n, 0.f, FNone) \
    C (flt##n##Path,    "flt" #n "_path",        "Filter " #n " Path",          distPaths, 0, FNone) \
    C (flt##n##Band,    "flt" #n "_band",        "Filter " #n " Split Band",    distBands, 0, FNone) \
    C (flt##n##Type,    "flt" #n "_type",        "Filter " #n " Type",          m06FilterTypes, 0, FNone) \
    F (flt##n##Cut,     "flt" #n "_cutoff",      "Filter " #n " Cutoff",        Unit::Hz,   20.f, 20000.f, 2000.f, 1000.f, FMod) \
    F (flt##n##Res,     "flt" #n "_resonance",   "Filter " #n " Resonance",     Unit::Pct,   0.f,   1.f,  0.2f,  0.f,  FMod) \
    F (flt##n##Drive,   "flt" #n "_drive",       "Filter " #n " Drive",         Unit::Pct,   0.f,   1.f,  0.f,   0.f,  FMod) \
    F (flt##n##Mix,     "flt" #n "_mix",         "Filter " #n " Mix",           Unit::Pct,   0.f,   1.f,  1.f,   0.f,  FMod) \
    C (flt##n##Slope,   "flt" #n "_slope",       "Filter " #n " Slope",         filterSlopes, 1, FNone) \
    F (flt##n##Key,     "flt" #n "_key_track",   "Filter " #n " Key Track",     Unit::Pct,   0.f,   2.f,  0.f,   0.f,  FMod) \
    F (flt##n##EnvAmt,  "flt" #n "_env_amount",  "Filter " #n " Env Amount",    Unit::Bip,  -1.f,   1.f,  0.f,   0.f,  FMod) \
    F (flt##n##Vel,     "flt" #n "_velocity",    "Filter " #n " Velocity",      Unit::Bip,  -1.f,   1.f,  0.f,   0.f,  FMod) \
    C (flt##n##Stereo,  "flt" #n "_stereo_mode", "Filter " #n " Stereo Mode",   stereoModes, 0, FNone) \
    F (flt##n##SvfMode, "flt" #n "_svf_mode",    "Filter " #n " SVF Mode (LP-BP-HP)", Unit::Pct, 0.f, 1.f, 0.f, 0.f, FMod) \
    F (flt##n##Vowel,   "flt" #n "_vowel",       "Filter " #n " Vowel (A-E-I-O-U)",   Unit::None, 0.f, 4.f, 0.f, 0.f, FMod) \
    F (flt##n##EnvA,    "flt" #n "_env_attack",  "Filter " #n " Env Attack",    Unit::Ms,    0.f, 2000.f,  1.f,  20.f,  FMod) \
    F (flt##n##EnvD,    "flt" #n "_env_decay",   "Filter " #n " Env Decay",     Unit::Ms,    0.f, 5000.f, 150.f, 200.f, FMod) \
    F (flt##n##EnvS,    "flt" #n "_env_sustain", "Filter " #n " Env Sustain",   Unit::Pct,   0.f,   1.f,  0.f,   0.f,  FMod) \
    F (flt##n##EnvR,    "flt" #n "_env_release", "Filter " #n " Env Release",   Unit::Ms,    0.f, 5000.f, 100.f, 200.f, FMod) \
    C (flt##n##EnvCurve,"flt" #n "_env_curve",   "Filter " #n " Env Curve",     driveCurves, 1, FNone) \
    B (flt##n##EnvInv,  "flt" #n "_env_invert",  "Filter " #n " Env Invert",    false, FNone) \
    B (flt##n##EnvSync, "flt" #n "_env_sync",    "Filter " #n " Env Sync To Kick Length", false, FNone) \
    F (flt##n##EnvRes,  "flt" #n "_env_to_reso", "Filter " #n " Env -> Resonance", Unit::Bip, -1.f,  1.f,  0.f,   0.f,  FMod) \
    F (flt##n##EnvDrv,  "flt" #n "_env_to_drive","Filter " #n " Env -> Drive",  Unit::Bip,  -1.f,   1.f,  0.f,   0.f,  FMod)
    // module 06: RESONANCE ENGINE (2 resonators)
#define FGE_RES(F, B, C, n) \
    B (res##n##On,      "res" #n "_on",          "Resonator " #n " On",         false, FNone) \
    C (res##n##Loc,     "res" #n "_location",    "Resonator " #n " Location",   m06Locations, 3, FNone) \
    C (res##n##Pos,     "res" #n "_position",    "Resonator " #n " Position",   m06Positions, 0, FNone) \
    C (res##n##Mode,    "res" #n "_mode",        "Resonator " #n " Mode",       resModes, 0, FNone) \
    C (res##n##Src,     "res" #n "_source",      "Resonator " #n " Excitation Source", resSources, 0, FNone) \
    F (res##n##Freq,    "res" #n "_freq",        "Resonator " #n " Frequency",  Unit::Hz,   20.f, 20000.f, 1800.f, 1000.f, FMod) \
    F (res##n##Q,       "res" #n "_q",           "Resonator " #n " Q",          Unit::None, 0.1f, 100.f,  12.f,  8.f,  FMod) \
    F (res##n##Decay,   "res" #n "_decay",       "Resonator " #n " Decay",      Unit::Ms,    1.f, 5000.f, 300.f, 300.f, FMod) \
    F (res##n##Amount,  "res" #n "_amount",      "Resonator " #n " Amount",     Unit::Pct,   0.f,   1.f,  0.5f,  0.f,  FMod) \
    F (res##n##Damp,    "res" #n "_damping",     "Resonator " #n " Damping",    Unit::Pct,   0.f,   1.f,  0.3f,  0.f,  FMod) \
    F (res##n##Exc,     "res" #n "_excitation",  "Resonator " #n " Excitation", Unit::Pct,   0.f,   1.f,  0.5f,  0.f,  FMod) \
    F (res##n##Fb,      "res" #n "_feedback",    "Resonator " #n " Feedback",   Unit::Pct,   0.f, 0.95f,  0.f,   0.f,  FMod) \
    F (res##n##Track,   "res" #n "_pitch_track", "Resonator " #n " Pitch Track",Unit::Pct,   0.f,   2.f,  0.f,   0.f,  FMod) \
    F (res##n##Mix,     "res" #n "_mix",         "Resonator " #n " Mix",        Unit::Pct,   0.f,   1.f,  1.f,   0.f,  FMod) \
    F (res##n##PAmt,    "res" #n "_penv_amount", "Resonator " #n " Pitch Env Amount", Unit::Pct, 0.f, 1.f, 0.f,  0.f,  FMod) \
    F (res##n##PStart,  "res" #n "_penv_start",  "Resonator " #n " Pitch Env Start", Unit::Hz, 20.f, 20000.f, 8000.f, 1000.f, FMod) \
    F (res##n##PEnd,    "res" #n "_penv_end",    "Resonator " #n " Pitch Env End",   Unit::Hz, 20.f, 20000.f, 1800.f, 1000.f, FMod) \
    F (res##n##PA,      "res" #n "_penv_attack", "Resonator " #n " Pitch Env Attack", Unit::Ms, 0.f, 2000.f, 0.f,  20.f,  FMod) \
    F (res##n##PD,      "res" #n "_penv_decay",  "Resonator " #n " Pitch Env Decay",  Unit::Ms, 1.f, 5000.f, 250.f, 250.f, FMod) \
    F (res##n##PS,      "res" #n "_penv_sustain","Resonator " #n " Pitch Env Sustain",Unit::Pct, 0.f, 1.f,  0.f,  0.f,  FMod) \
    F (res##n##PR,      "res" #n "_penv_release","Resonator " #n " Pitch Env Release",Unit::Ms, 0.f, 5000.f, 100.f, 200.f, FMod) \
    C (res##n##PCurve,  "res" #n "_penv_curve",  "Resonator " #n " Pitch Env Curve",  driveCurves, 1, FNone)
    // module 06: SCREECH ENGINE (one generator per kick)
#define FGE_SCREECH(F, B, C) \
    B (scrOn,        "scr_on",            "Screech On",               false, FNone) \
    C (scrMode,      "scr_mode",          "Screech Mode",             scrModes, 0, FNone) \
    F (scrLevel,     "scr_level",         "Screech Level",            Unit::Db,  -60.f,  12.f,  0.f,   0.f,  FMod | FSmooth) \
    C (scrOutput,    "scr_output",        "Screech Output",           scrOutputs, 6, FNone) \
    F (scrWidth,     "scr_width",         "Screech Width",            Unit::Pct,   0.f,   1.f,  0.5f,  0.f,  FMod) \
    C (scrPitchMode, "scr_pitch_mode",    "Screech Pitch Mode",       scrPitchModes, 1, FNone) \
    F (scrBaseHz,    "scr_base_hz",       "Screech Base Frequency",   Unit::Hz,   20.f, 5000.f, 200.f, 300.f, FMod) \
    F (scrFmRatio,   "scr_fm_ratio",      "Screech FM Ratio",         Unit::None, 0.25f, 16.f,  2.f,   2.f,  FMod) \
    F (scrFmIndex,   "scr_fm_index",      "Screech FM Index",         Unit::Pct,   0.f,   1.f,  0.5f,  0.f,  FMod) \
    F (scrFmFb,      "scr_fm_feedback",   "Screech FM Feedback",      Unit::Pct,   0.f,   1.f,  0.2f,  0.f,  FMod) \
    F (scrMetal,     "scr_metal",         "Screech Metal (inharmonic)",Unit::Pct,  0.f,   1.f,  0.5f,  0.f,  FMod) \
    F (scrMetalQ,    "scr_metal_q",       "Screech Metal Resonance",  Unit::Pct,   0.f,   1.f,  0.6f,  0.f,  FMod) \
    F (scrNoiseCol,  "scr_noise_color",   "Screech Noise Color",      Unit::Bip,  -1.f,   1.f,  0.f,   0.f,  FMod) \
    F (scrNoiseQ,    "scr_noise_q",       "Screech Noise Resonance",  Unit::Pct,   0.f,   1.f,  0.85f, 0.f,  FMod) \
    F (scrVowel,     "scr_vowel",         "Screech Formant Vowel",    Unit::None,  0.f,   4.f,  0.f,   0.f,  FMod) \
    F (scrVowelEnd,  "scr_vowel_end",     "Screech Formant Vowel End",Unit::None,  0.f,   4.f,  2.f,   0.f,  FMod) \
    B (scrVowelAuto, "scr_vowel_auto",    "Screech Formant Auto Morph", false, FNone) \
    F (scrFmtWidth,  "scr_formant_width", "Screech Formant Width",    Unit::Pct,   0.f,   1.f,  0.5f,  0.f,  FMod) \
    F (scrFmtReso,   "scr_formant_reso",  "Screech Formant Resonance",Unit::Pct,   0.f,   1.f,  0.6f,  0.f,  FMod) \
    F (scrFbAmt,     "scr_fb_amount",     "Screech Feedback",         Unit::Pct,   0.f, 0.95f,  0.6f,  0.f,  FMod) \
    F (scrFbTone,    "scr_fb_tone",       "Screech Feedback Tone",    Unit::Pct,   0.f,   1.f,  0.5f,  0.f,  FMod) \
    C (scrFbFilter,  "scr_fb_filter",     "Screech Feedback Filter",  fbFilters, 2, FNone) \
    F (scrFbDelay,   "scr_fb_delay",      "Screech Feedback Delay",   Unit::Ms,    0.f, 100.f,  0.f,  10.f,  FMod) \
    F (scrFbDrive,   "scr_fb_drive",      "Screech Feedback Drive",   Unit::Pct,   0.f,   1.f,  0.5f,  0.f,  FMod) \
    F (scrFbMix,     "scr_fb_mix",        "Screech Feedback Mix",     Unit::Pct,   0.f,   1.f,  1.f,   0.f,  FMod) \
    F (scrFbStab,    "scr_fb_stability",  "Screech Feedback Stability",Unit::Pct,  0.f,   1.f,  0.5f,  0.f,  FMod) \
    F (scrMixTonal,  "scr_mix_tonal",     "Screech Custom: Tonal",    Unit::Pct,   0.f,   1.f,  0.5f,  0.f,  FMod) \
    F (scrMixMetal,  "scr_mix_metal",     "Screech Custom: Metallic", Unit::Pct,   0.f,   1.f,  0.f,   0.f,  FMod) \
    F (scrMixFmt,    "scr_mix_formant",   "Screech Custom: Formant",  Unit::Pct,   0.f,   1.f,  0.f,   0.f,  FMod) \
    F (scrMixFm,     "scr_mix_fm",        "Screech Custom: FM",       Unit::Pct,   0.f,   1.f,  0.5f,  0.f,  FMod) \
    F (scrMixNoise,  "scr_mix_noise",     "Screech Custom: Noise",    Unit::Pct,   0.f,   1.f,  0.f,   0.f,  FMod) \
    F (scrMixFb,     "scr_mix_feedback",  "Screech Custom: Feedback", Unit::Pct,   0.f,   1.f,  0.f,   0.f,  FMod) \
    F (scrAtk,       "scr_attack",        "Screech Attack",           Unit::Ms,    0.f, 2000.f,  2.f,  20.f,  FMod) \
    F (scrHold,      "scr_hold",          "Screech Hold",             Unit::Ms,    0.f, 2000.f,  0.f,  50.f,  FMod) \
    F (scrDec,       "scr_decay",         "Screech Decay",            Unit::Ms,    0.f, 5000.f, 300.f, 300.f, FMod) \
    F (scrSus,       "scr_sustain",       "Screech Sustain",          Unit::Pct,   0.f,   1.f,  0.6f,  0.f,  FMod) \
    F (scrRel,       "scr_release",       "Screech Release",          Unit::Ms,    0.f, 5000.f,  60.f, 100.f, FMod) \
    C (scrCurve,     "scr_curve",         "Screech Amp Curve",        driveCurves, 1, FNone) \
    F (scrModA,      "scr_mod_attack",    "Screech Mod Env Attack",   Unit::Ms,    0.f, 2000.f,  0.f,  20.f,  FMod) \
    F (scrModD,      "scr_mod_decay",     "Screech Mod Env Decay",    Unit::Ms,    1.f, 5000.f, 200.f, 200.f, FMod) \
    C (scrModCurve,  "scr_mod_curve",     "Screech Mod Env Curve",    driveCurves, 1, FNone) \
    F (scrMPitch,    "scr_mod_pitch",     "Screech Mod -> Pitch",     Unit::Semi,-48.f,  48.f,  0.f,   0.f,  FMod) \
    F (scrMFm,       "scr_mod_fm",        "Screech Mod -> FM",        Unit::Bip,  -1.f,   1.f,  0.f,   0.f,  FMod) \
    F (scrMCut,      "scr_mod_cutoff",    "Screech Mod -> Cutoff",    Unit::Bip,  -1.f,   1.f,  0.f,   0.f,  FMod) \
    F (scrMRes,      "scr_mod_reso",      "Screech Mod -> Resonance", Unit::Bip,  -1.f,   1.f,  0.f,   0.f,  FMod) \
    F (scrMFb,       "scr_mod_feedback",  "Screech Mod -> Feedback",  Unit::Bip,  -1.f,   1.f,  0.f,   0.f,  FMod) \
    F (scrMFmt,      "scr_mod_formant",   "Screech Mod -> Formant",   Unit::Bip,  -1.f,   1.f,  0.f,   0.f,  FMod) \
    F (scrMDrive,    "scr_mod_drive",     "Screech Mod -> Screech Drive",     Unit::Bip,  -1.f,   1.f,  0.f,   0.f,  FMod) \
    F (scrMDetune,   "scr_mod_detune",    "Screech Mod -> Detune",    Unit::Bip,  -1.f,   1.f,  0.f,   0.f,  FMod) \
    F (scrPStart,    "scr_pitch_start",   "Screech Pitch Env Start",  Unit::Semi,-48.f,  48.f, 12.f,   0.f,  FMod) \
    F (scrPEnd,      "scr_pitch_end",     "Screech Pitch Env End",    Unit::Semi,-48.f,  48.f,  0.f,   0.f,  FMod) \
    F (scrPAmt,      "scr_pitch_amount",  "Screech Pitch Env Amount", Unit::Pct,   0.f,   1.f,  0.f,   0.f,  FMod) \
    F (scrPA,        "scr_pitch_attack",  "Screech Pitch Env Attack", Unit::Ms,    0.f, 2000.f,  0.f,  20.f,  FMod) \
    F (scrPD,        "scr_pitch_decay",   "Screech Pitch Env Decay",  Unit::Ms,    1.f, 5000.f, 150.f, 200.f, FMod) \
    F (scrPR,        "scr_pitch_release", "Screech Pitch Env Release (end drop)", Unit::Ms, 0.f, 2000.f, 0.f, 50.f, FMod) \
    C (scrPCurve,    "scr_pitch_curve",   "Screech Pitch Env Curve",  driveCurves, 1, FNone) \
    C (scrStartMode, "scr_start_mode",    "Screech Start Mode",       scrStartModes, 0, FNone) \
    F (scrStart,     "scr_start",         "Screech Start",            Unit::Ms,    0.f, 2500.f, 180.f, 300.f, FMod) \
    F (scrOffset,    "scr_offset",        "Screech Start Offset",     Unit::Ms, -250.f, 1000.f,  0.f,   0.f,  FMod) \
    F (scrLength,    "scr_length",        "Screech Length",           Unit::Ms,    1.f, 2500.f, 450.f, 400.f, FMod) \
    F (scrFadeIn,    "scr_fade_in",       "Screech Fade In",          Unit::Ms,    0.f, 1000.f,  5.f,  30.f,  FMod) \
    F (scrFadeOut,   "scr_fade_out",      "Screech Fade Out",         Unit::Ms,    0.f, 2000.f,  60.f, 100.f, FMod) \
    B (scrPreTrig,   "scr_pre_trigger",   "Screech Pre-Trigger",      false, FNone) \
    B (scrSyncTail,  "scr_sync_tail",     "Screech Length = Tail",    false, FNone) \
    B (scrAutoLen,   "scr_auto_length",   "Screech Auto Length",      false, FNone) \
    C (scrQuant,     "scr_quantize",      "Screech Start Quantize",   quantizeModes, 0, FNone) \
    B (scrFollowBody,"scr_follow_body",   "Screech Follow Body Release", true, FNone) \
    B (scrFree,      "scr_independent",   "Screech Independent Tail", false, FNone)
#define FGE_SCR_OSC(F, B, C, n) \
    B (so##n##On,     "scr_osc" #n "_on",        "Screech Osc " #n " On",      n == 1, FNone) \
    C (so##n##Wave,   "scr_osc" #n "_wave",      "Screech Osc " #n " Wave",    scrWaves, 1, FNone) \
    F (so##n##Level,  "scr_osc" #n "_level",     "Screech Osc " #n " Level",   Unit::Pct,   0.f,   1.f,  0.8f,  0.f,  FMod) \
    F (so##n##Pitch,  "scr_osc" #n "_pitch",     "Screech Osc " #n " Pitch",   Unit::Semi,-48.f,  48.f, (n - 1) * 7.f, 0.f, FMod) \
    F (so##n##Fine,   "scr_osc" #n "_fine",      "Screech Osc " #n " Fine",    Unit::Cents,-100.f,100.f, 0.f,  0.f,  FMod) \
    F (so##n##Phase,  "scr_osc" #n "_phase",     "Screech Osc " #n " Phase",   Unit::Deg,   0.f, 360.f,  0.f,   0.f,  FNone) \
    F (so##n##Detune, "scr_osc" #n "_detune",    "Screech Osc " #n " Detune",  Unit::Pct,   0.f,   1.f,  0.f,   0.f,  FMod) \
    F (so##n##Pw,     "scr_osc" #n "_pw",        "Screech Osc " #n " Pulse Width", Unit::Pct, 0.05f, 0.95f, 0.3f, 0.f, FMod) \
    C (so##n##FmSrc,  "scr_osc" #n "_fm_source", "Screech Osc " #n " FM Source", scrOscSel, 0, FNone) \
    F (so##n##Fm,     "scr_osc" #n "_fm_amount", "Screech Osc " #n " FM Amount", Unit::Pct,   0.f,   1.f,  0.f,   0.f,  FMod) \
    C (so##n##RingSrc,"scr_osc" #n "_ring_source","Screech Osc " #n " Ring Source", scrOscSel, 0, FNone) \
    F (so##n##Ring,   "scr_osc" #n "_ring",      "Screech Osc " #n " Ring Mod", Unit::Pct,   0.f,   1.f,  0.f,   0.f,  FMod) \
    F (so##n##Pan,    "scr_osc" #n "_pan",       "Screech Osc " #n " Pan",     Unit::Bip,  -1.f,   1.f,  0.f,   0.f,  FMod)
    // module 07: one PARAMETRIC EQ band (16 in a pool; each placed on a LOCATION, BEFORE / AFTER that place's distortion)
#define FGE_EQ(F, B, C, n) \
    B (eq##n##On,     "eq" #n "_on",        "EQ " #n " On",          false, FNone) \
    C (eq##n##Loc,    "eq" #n "_location",  "EQ " #n " Location",    m06Locations, 0, FNone) \
    C (eq##n##Pos,    "eq" #n "_position",  "EQ " #n " Position",    m06Positions, 1, FNone) \
    C (eq##n##Type,   "eq" #n "_type",      "EQ " #n " Type",        eqTypes, 0, FNone) \
    F (eq##n##Freq,   "eq" #n "_freq",      "EQ " #n " Frequency",   Unit::Hz,   20.f, 20000.f, 25.f * (float) (n * n) + 15.f, 1000.f, FMod | FSmooth) \
    F (eq##n##Gain,   "eq" #n "_gain",      "EQ " #n " Gain",        Unit::Db,  -24.f,  24.f,   0.f,   0.f,  FMod | FSmooth) \
    F (eq##n##Q,      "eq" #n "_q",         "EQ " #n " Q",           Unit::None, 0.1f,  30.f,   0.9f,  1.f,  FMod | FSmooth) \
    C (eq##n##Slope,  "eq" #n "_slope",     "EQ " #n " Slope",       filterSlopes, 1, FNone) \
    F (eq##n##Mix,    "eq" #n "_mix",       "EQ " #n " Mix",         Unit::Pct,   0.f,   1.f,   1.f,   0.f,  FMod | FSmooth) \
    C (eq##n##Stereo, "eq" #n "_stereo",    "EQ " #n " Stereo Mode", eqStereo, 0, FNone)
    // module 07: one DYNAMIC EQ band (4 in a pool)
#define FGE_DEQ(F, B, C, n) \
    B (deq##n##On,    "deq" #n "_on",        "Dyn EQ " #n " On",          false, FNone) \
    C (deq##n##Loc,   "deq" #n "_location",  "Dyn EQ " #n " Location",    m06Locations, 0, FNone) \
    C (deq##n##Pos,   "deq" #n "_position",  "Dyn EQ " #n " Position",    m06Positions, 1, FNone) \
    C (deq##n##Mode,  "deq" #n "_mode",      "Dyn EQ " #n " Mode",        deqModes, 0, FNone) \
    C (deq##n##Src,   "deq" #n "_detector_source","Dyn EQ " #n " Detector Source", deqSources, 0, FNone) \
    C (deq##n##Det,   "deq" #n "_detector",  "Dyn EQ " #n " Detector",    deqDetectors, 0, FNone) \
    F (deq##n##Win,   "deq" #n "_window",    "Dyn EQ " #n " RMS Window",  Unit::Ms,   0.5f,  50.f,   5.f,   5.f,  FMod) \
    F (deq##n##Freq,  "deq" #n "_freq",      "Dyn EQ " #n " Frequency",   Unit::Hz,   20.f, 20000.f, 3500.f, 1000.f, FMod | FSmooth) \
    F (deq##n##Q,     "deq" #n "_q",         "Dyn EQ " #n " Q",           Unit::None, 0.1f,  30.f,   2.f,   1.f,  FMod) \
    F (deq##n##Thr,   "deq" #n "_threshold", "Dyn EQ " #n " Threshold",   Unit::Db,  -60.f,   0.f, -24.f, -20.f, FMod) \
    F (deq##n##Range, "deq" #n "_range",     "Dyn EQ " #n " Range",       Unit::Db,    0.f,  24.f,   9.f,   0.f,  FMod) \
    F (deq##n##Ratio, "deq" #n "_ratio",     "Dyn EQ " #n " Ratio",       Unit::None,  1.f,  20.f,   4.f,   4.f,  FMod) \
    F (deq##n##Knee,  "deq" #n "_knee",      "Dyn EQ " #n " Knee",        Unit::Db,    0.f,  24.f,   6.f,   0.f,  FMod) \
    F (deq##n##Atk,   "deq" #n "_attack",    "Dyn EQ " #n " Attack",      Unit::Ms,   0.1f, 500.f,   2.f,  10.f,  FMod) \
    F (deq##n##Rel,   "deq" #n "_release",   "Dyn EQ " #n " Release",     Unit::Ms,    1.f, 2000.f, 80.f, 100.f, FMod) \
    F (deq##n##Mix,   "deq" #n "_mix",       "Dyn EQ " #n " Mix",         Unit::Pct,   0.f,   1.f,   1.f,   0.f,  FMod | FSmooth)
    // module 07: the MULTIBAND engine (4 bands, LR crossovers) + its bands
#define FGE_MB(F, B, C) \
    B (mbOn,     "mb_on",         "Multiband On",            false, FNone) \
    C (mbLoc,    "mb_location",   "Multiband Location",      m06Locations, 0, FNone) \
    C (mbPos,    "mb_position",   "Multiband Position",      m06Positions, 1, FNone) \
    C (mbXType,  "mb_crossover",  "Multiband Crossover",     mbCrossovers, 1, FNone) \
    F (mbX1,     "mb_xover1",     "Multiband Split SUB / LOW",  Unit::Hz, 20.f,  500.f,   80.f,  80.f, FMod) \
    F (mbX2,     "mb_xover2",     "Multiband Split LOW / MID",  Unit::Hz, 40.f, 2000.f,  250.f, 250.f, FMod) \
    F (mbX3,     "mb_xover3",     "Multiband Split MID / HIGH", Unit::Hz, 200.f, 18000.f, 2500.f, 2500.f, FMod) \
    C (mbListen, "mb_listen",     "Multiband Listen",        mbListen, 0, FNone)
#define FGE_MBB(F, B, C, n) \
    F (mb##n##Gain,  "mb" #n "_gain",      "Band " #n " Gain",          Unit::Db,  -24.f,  24.f,   0.f,   0.f,  FMod | FSmooth) \
    F (mb##n##Width, "mb" #n "_width",     "Band " #n " Width",         Unit::Pct,   0.f,   2.f,   1.f,   0.f,  FMod | FSmooth) \
    B (mb##n##Inv,   "mb" #n "_invert",    "Band " #n " Phase Invert",  false, FNone) \
    B (mb##n##Mute,  "mb" #n "_mute",      "Band " #n " Mute",          false, FNone) \
    B (mb##n##Solo,  "mb" #n "_solo",      "Band " #n " Solo",          false, FNone) \
    C (mb##n##Dyn,   "mb" #n "_dynamics",  "Band " #n " Dynamics",      mbDynModes, 0, FNone) \
    F (mb##n##Thr,   "mb" #n "_threshold", "Band " #n " Threshold",     Unit::Db,  -60.f,   0.f, -18.f, -20.f, FMod) \
    F (mb##n##Ratio, "mb" #n "_ratio",     "Band " #n " Ratio",         Unit::None,  1.f,  20.f,   4.f,   4.f,  FMod) \
    F (mb##n##Atk,   "mb" #n "_attack",    "Band " #n " Attack",        Unit::Ms,   0.1f, 500.f,   5.f,  10.f,  FMod) \
    F (mb##n##Rel,   "mb" #n "_release",   "Band " #n " Release",       Unit::Ms,    1.f, 2000.f, 120.f, 100.f, FMod) \
    F (mb##n##Knee,  "mb" #n "_knee",      "Band " #n " Knee",          Unit::Db,    0.f,  24.f,   6.f,   0.f,  FMod) \
    F (mb##n##Makeup,"mb" #n "_makeup",    "Band " #n " Makeup",        Unit::Db,  -24.f,  24.f,   0.f,   0.f,  FMod) \
    F (mb##n##Mix,   "mb" #n "_mix",       "Band " #n " Dynamics Mix",  Unit::Pct,   0.f,   1.f,   1.f,   0.f,  FMod) \
    F (mb##n##TrA,   "mb" #n "_tr_attack", "Band " #n " Transient Attack",  Unit::Db, -24.f, 24.f, 0.f, 0.f, FMod) \
    F (mb##n##TrS,   "mb" #n "_tr_sustain","Band " #n " Transient Sustain", Unit::Db, -24.f, 24.f, 0.f, 0.f, FMod)
    // module 07: the SPECTRAL SHAPER (tilt, harmonic shaper, exciter, spectral compression, spectral freeze)
#define FGE_SPEC(F, B, C) \
    B (spOn,       "sp_on",              "Spectral On",                false, FNone) \
    C (spLoc,      "sp_location",        "Spectral Location",          m06Locations, 0, FNone) \
    C (spPos,      "sp_position",        "Spectral Position",          m06Positions, 1, FNone) \
    F (spTilt,     "sp_tilt",            "Spectral Tilt",              Unit::Bip,  -1.f,   1.f,   0.f,   0.f,  FMod | FSmooth) \
    F (spPivot,    "sp_tilt_pivot",      "Tilt Pivot",                 Unit::Hz,   20.f, 20000.f, 1000.f, 1000.f, FMod) \
    F (spTiltInt,  "sp_tilt_intensity",  "Tilt Intensity",             Unit::Pct,   0.f,   1.f,   0.5f,  0.f,  FMod) \
    F (spTiltMix,  "sp_tilt_mix",        "Tilt Mix",                   Unit::Pct,   0.f,   1.f,   1.f,   0.f,  FMod) \
    B (spHOn,      "sp_harm_on",         "Harmonic Shaper On",         false, FNone) \
    F (spHEven,    "sp_harm_even",       "Even Harmonics",             Unit::Pct,   0.f,   1.f,   0.5f,  0.f,  FMod) \
    F (spHOdd,     "sp_harm_odd",        "Odd Harmonics",              Unit::Pct,   0.f,   1.f,   0.5f,  0.f,  FMod) \
    F (spHLow,     "sp_harm_low",        "Low Harmonics",              Unit::Pct,   0.f,   1.f,   0.5f,  0.f,  FMod) \
    F (spHHigh,    "sp_harm_high",       "High Harmonics",             Unit::Pct,   0.f,   1.f,   0.5f,  0.f,  FMod) \
    F (spHSplit,   "sp_harm_split",      "Harmonic Low / High Split",  Unit::Hz,  100.f, 8000.f, 800.f, 800.f, FMod) \
    F (spHDrive,   "sp_harm_drive",      "EQ Harmonic Drive",             Unit::Pct,   0.f,   1.f,   0.4f,  0.f,  FMod) \
    F (spHMix,     "sp_harm_mix",        "Harmonic Mix",               Unit::Pct,   0.f,   1.f,   0.5f,  0.f,  FMod) \
    F (spHBal,     "sp_harm_balance",    "Harmonic Balance",           Unit::Bip,  -1.f,   1.f,   0.f,   0.f,  FMod) \
    B (spXOn,      "sp_exc_on",          "Exciter On",                 false, FNone) \
    C (spXMode,    "sp_exc_mode",        "Exciter Mode",               excModes, 1, FNone) \
    C (spXHarm,    "sp_exc_harmonics",   "Exciter Harmonic Mode",      excHarm, 2, FNone) \
    F (spXLo,      "sp_exc_low",         "Exciter Range Low",          Unit::Hz,   20.f, 20000.f, 2500.f, 2000.f, FMod) \
    F (spXHi,      "sp_exc_high",        "Exciter Range High",         Unit::Hz,   20.f, 20000.f, 12000.f, 5000.f, FMod) \
    F (spXAmt,     "sp_exc_amount",      "Excitation",                 Unit::Pct,   0.f,   1.f,   0.4f,  0.f,  FMod) \
    F (spXColor,   "sp_exc_color",       "Exciter Color",              Unit::Pct,   0.f,   1.f,   0.5f,  0.f,  FMod) \
    F (spXDrive,   "sp_exc_drive",       "EQ Exciter Drive",              Unit::Pct,   0.f,   1.f,   0.5f,  0.f,  FMod) \
    F (spXMix,     "sp_exc_mix",         "Exciter Mix",                Unit::Pct,   0.f,   1.f,   1.f,   0.f,  FMod) \
    B (spCOn,      "sp_comp_on",         "Spectral Compression On",    false, FNone) \
    F (spCSens,    "sp_comp_sensitivity","Spectral Sensitivity",       Unit::Pct,   0.f,   1.f,   0.5f,  0.f,  FMod) \
    F (spCThr,     "sp_comp_threshold",  "Spectral Threshold",         Unit::Db,    0.f,  24.f,   6.f,   0.f,  FMod) \
    F (spCRed,     "sp_comp_reduction",  "Spectral Max Reduction",     Unit::Db,    0.f,  24.f,   9.f,   0.f,  FMod) \
    F (spCAtk,     "sp_comp_attack",     "Spectral Attack",            Unit::Ms,   0.1f, 200.f,   3.f,  10.f,  FMod) \
    F (spCRel,     "sp_comp_release",    "Spectral Release",           Unit::Ms,    1.f, 2000.f, 80.f, 100.f, FMod) \
    F (spCLo,      "sp_comp_low",        "Spectral Range Low",         Unit::Hz,   20.f, 20000.f, 300.f, 1000.f, FMod) \
    F (spCHi,      "sp_comp_high",       "Spectral Range High",        Unit::Hz,   20.f, 20000.f, 12000.f, 5000.f, FMod) \
    F (spCSmooth,  "sp_comp_smoothing",  "Spectral Smoothing",         Unit::Pct,   0.f,   1.f,   0.5f,  0.f,  FMod) \
    F (spCMix,     "sp_comp_mix",        "Spectral Compression Mix",   Unit::Pct,   0.f,   1.f,   1.f,   0.f,  FMod) \
    B (spFOn,      "sp_freeze",          "Spectral Freeze",            false, FNone) \
    F (spFCap,     "sp_freeze_capture",  "Freeze Capture Time",        Unit::Ms,    1.f, 1500.f, 150.f, 150.f, FMod) \
    F (spFDecay,   "sp_freeze_decay",    "Freeze Spectral Decay",      Unit::Ms,   10.f, 5000.f, 600.f, 500.f, FMod) \
    F (spFSmooth,  "sp_freeze_smoothing","Freeze Smoothing",           Unit::Pct,   0.f,   1.f,   0.3f,  0.f,  FMod) \
    F (spFPitch,   "sp_freeze_pitch",    "Freeze Pitch Shift",         Unit::Semi,-24.f,  24.f,   0.f,   0.f,  FMod) \
    F (spFMix,     "sp_freeze_mix",      "Freeze Mix",                 Unit::Pct,   0.f,   1.f,   0.5f,  0.f,  FMod) \
    C (toneOrder,  "tone_order",         "EQ / Spectral Order",        toneOrders, 0, FNone)
    // module 07: the STEREO FREQUENCY engine
    // module 08: one COMPRESSOR (4 in a pool; every place incl. MASTER OUTPUT, where LOOKAHEAD works)
#define FGE_CMP(F, B, C, n) \
    B (cmp##n##On,    "cmp" #n "_on",          "Comp " #n " On",              false, FNone) \
    C (cmp##n##Loc,   "cmp" #n "_location",    "Comp " #n " Location",        dynLocations, 0, FNone) \
    C (cmp##n##Pos,   "cmp" #n "_position",    "Comp " #n " Position",        m06Positions, 1, FNone) \
    C (cmp##n##Type,  "cmp" #n "_type",        "Comp " #n " Type",            cmpTypes, 0, FNone) \
    C (cmp##n##Det,   "cmp" #n "_detection",   "Comp " #n " Detection",       cmpDetections, 0, FNone) \
    F (cmp##n##Thr,   "cmp" #n "_threshold",   "Comp " #n " Threshold",       Unit::Db,  -60.f,   0.f, -18.f, -20.f, FMod) \
    F (cmp##n##Ratio, "cmp" #n "_ratio",       "Comp " #n " Ratio",           Unit::None,  1.f,  50.f,   4.f,   4.f, FMod) \
    F (cmp##n##Atk,   "cmp" #n "_attack",      "Comp " #n " Attack",          Unit::Ms,  0.01f, 500.f,  10.f,  10.f, FMod) \
    F (cmp##n##Rel,   "cmp" #n "_release",     "Comp " #n " Release",         Unit::Ms,    1.f, 5000.f, 120.f, 150.f, FMod) \
    C (cmp##n##ARel,  "cmp" #n "_auto_release","Comp " #n " Auto Release",    autoReleases, 0, FNone) \
    F (cmp##n##Knee,  "cmp" #n "_knee",        "Comp " #n " Knee",            Unit::Db,    0.f,  24.f,   6.f,   0.f, FMod) \
    F (cmp##n##In,    "cmp" #n "_input",       "Comp " #n " Input Gain",      Unit::Db,  -24.f,  24.f,   0.f,   0.f, FMod | FSmooth) \
    F (cmp##n##Out,   "cmp" #n "_output",      "Comp " #n " Output Gain",     Unit::Db,  -24.f,  24.f,   0.f,   0.f, FMod | FSmooth) \
    F (cmp##n##Mix,   "cmp" #n "_mix",         "Comp " #n " Mix",             Unit::Pct,   0.f,   1.f,   1.f,   0.f, FMod | FSmooth) \
    F (cmp##n##Dry,   "cmp" #n "_dry_level",   "Comp " #n " Parallel Dry",    Unit::Db,  -60.f,   6.f,   0.f,   0.f, FMod) \
    F (cmp##n##Wet,   "cmp" #n "_wet_level",   "Comp " #n " Parallel Wet",    Unit::Db,  -60.f,   6.f,   0.f,   0.f, FMod) \
    F (cmp##n##Look,  "cmp" #n "_lookahead",   "Comp " #n " Lookahead",       Unit::Ms,    0.f,  20.f,   0.f,   2.f, FNone) \
    F (cmp##n##Link,  "cmp" #n "_stereo_link", "Comp " #n " Stereo Link",     Unit::Pct,   0.f,   1.f,   1.f,   0.f, FMod) \
    C (cmp##n##ScSrc, "cmp" #n "_sc_source",   "Comp " #n " Sidechain Source", scSources, 0, FNone) \
    F (cmp##n##ScHp,  "cmp" #n "_sc_hpf",      "Comp " #n " Sidechain HPF",   Unit::Hz,   20.f, 2000.f,  20.f, 100.f, FMod) \
    F (cmp##n##ScLp,  "cmp" #n "_sc_lpf",      "Comp " #n " Sidechain LPF",   Unit::Hz,  200.f, 20000.f, 20000.f, 2000.f, FMod) \
    F (cmp##n##ScGain,"cmp" #n "_sc_gain",     "Comp " #n " Sidechain Gain",  Unit::Db,  -24.f,  24.f,   0.f,   0.f, FMod) \
    F (cmp##n##ScMix, "cmp" #n "_sc_mix",      "Comp " #n " Sidechain Mix",   Unit::Pct,   0.f,   1.f,   1.f,   0.f, FMod)
    // module 08: one TRANSIENT SHAPER (5, by default one per part / the texture)
#define FGE_TS(F, B, C, n, defLoc) \
    B (ts##n##On,     "ts" #n "_on",           "Transient " #n " On",         false, FNone) \
    C (ts##n##Loc,    "ts" #n "_location",     "Transient " #n " Location",   dynLocations, defLoc, FNone) \
    C (ts##n##Pos,    "ts" #n "_position",     "Transient " #n " Position",   m06Positions, 1, FNone) \
    C (ts##n##Det,    "ts" #n "_detection",    "Transient " #n " Detection",  tsDetections, 0, FNone) \
    C (ts##n##Mode,   "ts" #n "_mode",         "Transient " #n " Mode",       tsModes, 0, FNone) \
    F (ts##n##Atk,    "ts" #n "_attack",       "Transient " #n " Attack",     Unit::Bip,  -1.f,   1.f,   0.f,   0.f, FMod) \
    F (ts##n##Sus,    "ts" #n "_sustain",      "Transient " #n " Sustain",    Unit::Bip,  -1.f,   1.f,   0.f,   0.f, FMod) \
    F (ts##n##Sens,   "ts" #n "_sensitivity",  "Transient " #n " Sensitivity",Unit::Pct,   0.f,   1.f,   0.5f,  0.f, FMod) \
    F (ts##n##Time,   "ts" #n "_time",         "Transient " #n " Time",       Unit::Ms,    1.f, 500.f,  20.f,  30.f, FMod) \
    F (ts##n##Rel,    "ts" #n "_release",      "Transient " #n " Release",    Unit::Ms,    1.f, 2000.f, 100.f, 150.f, FMod) \
    F (ts##n##Mix,    "ts" #n "_mix",          "Transient " #n " Mix",        Unit::Pct,   0.f,   1.f,   1.f,   0.f, FMod) \
    F (ts##n##Out,    "ts" #n "_output",       "Transient " #n " Output",     Unit::Db,  -24.f,  12.f,   0.f,   0.f, FMod | FSmooth)
    // module 08: CLIPPER (2)
#define FGE_CLP(F, B, C, n) \
    B (clp##n##On,    "clp" #n "_on",          "Clipper " #n " On",           false, FNone) \
    C (clp##n##Loc,   "clp" #n "_location",    "Clipper " #n " Location",     dynLocations, 0, FNone) \
    C (clp##n##Pos,   "clp" #n "_position",    "Clipper " #n " Position",     m06Positions, 1, FNone) \
    C (clp##n##Type,  "clp" #n "_type",        "Clipper " #n " Type",         clipTypes, 0, FNone) \
    F (clp##n##In,    "clp" #n "_input",       "Clipper " #n " Input Gain",   Unit::Db,  -24.f,  24.f,   0.f,   0.f, FMod | FSmooth) \
    F (clp##n##Ceil,  "clp" #n "_ceiling",     "Clipper " #n " Ceiling",      Unit::Db,  -24.f,   0.f,  -1.f,   0.f, FMod) \
    F (clp##n##Drive, "clp" #n "_drive",       "Clipper " #n " Drive",        Unit::Pct,   0.f,   1.f,   0.3f,  0.f, FMod) \
    F (clp##n##Sym,   "clp" #n "_symmetry",    "Clipper " #n " Symmetry",     Unit::Bip,  -1.f,   1.f,   0.f,   0.f, FMod) \
    F (clp##n##Soft,  "clp" #n "_softness",    "Clipper " #n " Softness",     Unit::Pct,   0.f,   1.f,   0.3f,  0.f, FMod) \
    F (clp##n##Mix,   "clp" #n "_mix",         "Clipper " #n " Mix",          Unit::Pct,   0.f,   1.f,   1.f,   0.f, FMod | FSmooth) \
    F (clp##n##Out,   "clp" #n "_output",      "Clipper " #n " Output Gain",  Unit::Db,  -24.f,  12.f,   0.f,   0.f, FMod | FSmooth) \
    C (clp##n##Os,    "clp" #n "_oversampling","Clipper " #n " Oversampling", stageOversampling, 0, FNone)
    // module 08: LIMITER (2)
#define FGE_LIM(F, B, C, n) \
    B (lim##n##On,    "lim" #n "_on",          "Limiter " #n " On",           false, FNone) \
    C (lim##n##Loc,   "lim" #n "_location",    "Limiter " #n " Location",     dynLocations, n == 1 ? 15 : 0, FNone) \
    C (lim##n##Pos,   "lim" #n "_position",    "Limiter " #n " Position",     m06Positions, 1, FNone) \
    C (lim##n##Mode,  "lim" #n "_mode",        "Limiter " #n " Mode",         limModes, 0, FNone) \
    F (lim##n##Ceil,  "lim" #n "_ceiling",     "Limiter " #n " Ceiling",      Unit::Db,  -24.f,   0.f,  -0.3f,  0.f, FMod) \
    F (lim##n##In,    "lim" #n "_input",       "Limiter " #n " Input Gain",   Unit::Db,  -24.f,  24.f,   0.f,   0.f, FMod | FSmooth) \
    F (lim##n##Rel,   "lim" #n "_release",     "Limiter " #n " Release",      Unit::Ms,    1.f, 2000.f,  60.f, 100.f, FMod) \
    F (lim##n##Look,  "lim" #n "_lookahead",   "Limiter " #n " Lookahead",    Unit::Ms,    0.f,  20.f,   1.5f,  2.f, FNone) \
    F (lim##n##Atk,   "lim" #n "_attack",      "Limiter " #n " Attack",       Unit::Ms,    0.f, 100.f,   0.f,  5.f, FMod) \
    F (lim##n##Knee,  "lim" #n "_knee",        "Limiter " #n " Knee",         Unit::Db,    0.f,  12.f,   1.f,   0.f, FMod) \
    F (lim##n##Link,  "lim" #n "_stereo_link", "Limiter " #n " Stereo Link",  Unit::Pct,   0.f,   1.f,   1.f,   0.f, FMod) \
    B (lim##n##Tp,    "lim" #n "_true_peak",   "Limiter " #n " True Peak",    false, FNone) \
    C (lim##n##Os,    "lim" #n "_oversampling","Limiter " #n " Oversampling", limOversampling, 2, FNone) \
    F (lim##n##Mix,   "lim" #n "_mix",         "Limiter " #n " Mix",          Unit::Pct,   0.f,   1.f,   1.f,   0.f, FMod | FSmooth)
    // module 08: CREST FACTOR control, AUTO GAIN / LEVEL MATCH, order
#define FGE_DYNG(F, B, C) \
    B (crOn,       "crest_on",          "Crest Control On",        false, FNone) \
    C (crLoc,      "crest_location",    "Crest Control Location",  dynLocations, 0, FNone) \
    C (crPos,      "crest_position",    "Crest Control Position",  m06Positions, 1, FNone) \
    F (crTarget,   "crest_target",      "Target Crest",            Unit::Db,    0.f,  30.f,  12.f,  10.f, FMod) \
    F (crPunch,    "crest_punch",       "Crest Punch Control",     Unit::Bip,  -1.f,   1.f,   0.f,   0.f, FMod) \
    F (crBody,     "crest_body",        "Crest Body Control",      Unit::Bip,  -1.f,   1.f,   0.f,   0.f, FMod) \
    F (crTail,     "crest_tail",        "Crest Tail Control",      Unit::Bip,  -1.f,   1.f,   0.f,   0.f, FMod) \
    F (crSens,     "crest_sensitivity", "Crest Sensitivity",       Unit::Pct,   0.f,   1.f,   0.5f,  0.f, FMod) \
    F (crMix,      "crest_mix",         "Crest Mix",               Unit::Pct,   0.f,   1.f,   1.f,   0.f, FMod) \
    C (dynAuto,    "dyn_auto_gain",     "Dynamics Auto Gain",      autoGainModes, 0, FNone) \
    B (dynMatch,   "dyn_level_match",   "Dynamics Level Match (bypass)", false, FNone) \
    C (dynOrder,   "dyn_order",         "Dynamics Order",          dynOrders, 0, FNone) \
    C (mbLink,     "mb_link",           "Multiband Band Link",     mbLinks, 0, FNone)
#define FGE_STW(F, B, C) \
    B (stwOn,      "stw_on",             "Stereo Engine On",           false, FNone) \
    C (stwLoc,     "stw_location",       "Stereo Engine Location",     stwLocations, 0, FNone) \
    F (stwWidth,   "stw_width",          "Stereo Width",               Unit::Pct,   0.f,   2.f,   1.f,   0.f,  FMod | FSmooth) \
    F (stwLowW,    "stw_low_width",      "Low Width",                  Unit::Pct,   0.f,   2.f,   1.f,   0.f,  FMod | FSmooth) \
    F (stwMidW,    "stw_mid_width",      "Mid Width",                  Unit::Pct,   0.f,   2.f,   1.f,   0.f,  FMod | FSmooth) \
    F (stwHighW,   "stw_high_width",     "High Width",                 Unit::Pct,   0.f,   2.f,   1.f,   0.f,  FMod | FSmooth) \
    F (stwXLow,    "stw_xover_low",      "Stereo Split Low / Mid",     Unit::Hz,   40.f, 2000.f, 250.f, 250.f, FMod) \
    F (stwXHigh,   "stw_xover_high",     "Stereo Split Mid / High",    Unit::Hz,  300.f, 16000.f, 3000.f, 3000.f, FMod) \
    F (stwMono,    "stw_mono_below",     "Mono Below",                 Unit::Hz,   20.f,  500.f, 120.f, 120.f, FMod) \
    F (stwMix,     "stw_mix",            "Stereo Mix",                 Unit::Pct,   0.f,   1.f,   1.f,   0.f,  FMod | FSmooth) \
    F (stwLowMid,  "stw_low_mid_gain",   "Low Mid Gain",               Unit::Db,  -24.f,  12.f,   0.f,   0.f,  FMod) \
    F (stwLowSide, "stw_low_side_gain",  "Low Side Gain",              Unit::Db,  -24.f,  12.f,   0.f,   0.f,  FMod) \
    F (stwMidMid,  "stw_mid_mid_gain",   "Mid Mid Gain",               Unit::Db,  -24.f,  12.f,   0.f,   0.f,  FMod) \
    F (stwMidSide, "stw_mid_side_gain",  "Mid Side Gain",              Unit::Db,  -24.f,  12.f,   0.f,   0.f,  FMod) \
    F (stwHiMid,   "stw_high_mid_gain",  "High Mid Gain",              Unit::Db,  -24.f,  12.f,   0.f,   0.f,  FMod) \
    F (stwHiSide,  "stw_high_side_gain", "High Side Gain",             Unit::Db,  -24.f,  12.f,   0.f,   0.f,  FMod) \
    B (stwMonoLis, "stw_mono_listen",    "Mono Listen",                false, FNone)
#define FGE_SCR_FLT(F, B, C, n) \
    B (sf##n##On,     "scr_f" #n "_on",          "Screech Filter " #n " On",   n == 1, FNone) \
    C (sf##n##Type,   "scr_f" #n "_type",        "Screech Filter " #n " Type", m06FilterTypes, n == 1 ? 2 : 0, FNone) \
    F (sf##n##Cut,    "scr_f" #n "_cutoff",      "Screech Filter " #n " Cutoff", Unit::Hz, 20.f, 20000.f, n == 1 ? 3000.f : 9000.f, 1000.f, FMod) \
    F (sf##n##Res,    "scr_f" #n "_resonance",   "Screech Filter " #n " Resonance", Unit::Pct, 0.f, 1.f, 0.5f, 0.f, FMod) \
    F (sf##n##Drive,  "scr_f" #n "_drive",       "Screech Filter " #n " Drive", Unit::Pct,  0.f,   1.f,  0.f,   0.f,  FMod) \
    F (sf##n##Key,    "scr_f" #n "_key_track",   "Screech Filter " #n " Key Track", Unit::Pct, 0.f, 2.f, 1.f,  0.f,  FMod) \
    F (sf##n##Env,    "scr_f" #n "_env_amount",  "Screech Filter " #n " Env Amount", Unit::Bip, -1.f, 1.f, 0.f, 0.f,  FMod) \
    F (sf##n##Mix,    "scr_f" #n "_mix",         "Screech Filter " #n " Mix",  Unit::Pct,   0.f,   1.f,  1.f,   0.f,  FMod)
    // module 04: TRANSIENT engine (click generator + attack gain + transient shaper)
#define FGE_TRANSIENT(F, B, C) \
    B (trOn,        "tr_on",           "Transient On",          false, FNone) \
    C (trSource,    "tr_source",       "Transient Source",      trSources, 0, FNone) \
    F (trClickLvl,  "tr_click_level",  "Click Level",           Unit::Db,  -60.f,  12.f,  -6.f,   0.f,  FMod | FSmooth) \
    F (trClickLen,  "tr_click_length", "Click Length",          Unit::Ms,   0.1f, 100.f,   8.f,  10.f,  FMod) \
    F (trClickHz,   "tr_click_pitch",  "Click Pitch",           Unit::Hz,   20.f, 20000.f, 1800.f, 1500.f, FMod) \
    F (trClickTone, "tr_click_tone",   "Click Tone",            Unit::Pct,   0.f,   1.f,   0.6f,  0.f,  FMod) \
    F (trClickDrv,  "tr_click_drive",  "Click Drive",           Unit::Pct,   0.f,   1.f,   0.2f,  0.f,  FMod) \
    F (trClickMix,  "tr_click_mix",    "Click Mix",             Unit::Pct,   0.f,   1.f,   1.f,   0.f,  FMod) \
    F (trWidth,     "tr_width",        "Transient Width",       Unit::Pct,   0.f,   1.f,   0.f,   0.f,  FMod) \
    F (trPosition,  "tr_position",     "Transient Position",    Unit::Ms,    0.f, 250.f,   0.f,  30.f,  FMod) \
    C (trSync,      "tr_sync",         "Transient Sync To",     trSyncs, 0, FNone) \
    C (trOutput,    "tr_output",       "Transient Output",      busOutputs, 0, FNone) \
    F (trAtkLevel,  "tr_attack_level", "Attack Level",          Unit::Db,  -24.f,  24.f,   0.f,   0.f,  FMod) \
    F (trAtkTime,   "tr_attack_time",  "Attack Time",           Unit::Ms,    0.f,  50.f,   2.f,   5.f,  FMod) \
    F (trDecTime,   "tr_decay_time",   "Attack Decay Time",     Unit::Ms,    1.f, 200.f,  30.f,  40.f,  FMod) \
    F (trLow,       "tr_low",          "Low Transient",         Unit::Db,  -24.f,  24.f,   0.f,   0.f,  FMod) \
    F (trHigh,      "tr_high",         "High Transient",        Unit::Db,  -24.f,  24.f,   0.f,   0.f,  FMod) \
    B (shOn,        "shaper_on",       "Transient Shaper On",   false, FNone) \
    F (shAttack,    "shaper_attack",   "Shaper Attack",         Unit::Bip,  -1.f,   1.f,   0.f,   0.f,  FMod) \
    F (shSustain,   "shaper_sustain",  "Shaper Sustain",        Unit::Bip,  -1.f,   1.f,   0.f,   0.f,  FMod) \
    F (shSens,      "shaper_sensitivity","Shaper Sensitivity",  Unit::Pct,   0.f,   1.f,   0.5f,  0.f,  FMod) \
    F (shTime,      "shaper_time",     "Shaper Time",           Unit::Ms,    1.f, 500.f,  50.f,  60.f,  FMod) \
    F (shMix,       "shaper_mix",      "Shaper Mix",            Unit::Pct,   0.f,   1.f,   1.f,   0.f,  FMod)
    // module 04: LAYER (8 now, the engine is sized for 16)
#define FGE_LAYER(F, B, C, n) \
    B (layer##n##On,      "layer" #n "_on",          "Layer " #n " On",           false, FNone) \
    C (layer##n##Src,     "layer" #n "_source",      "Layer " #n " Source",       layerSources, 0, FNone) \
    C (layer##n##Group,   "layer" #n "_group",       "Layer " #n " Group",        layerGroups, 4, FNone) \
    F (layer##n##Level,   "layer" #n "_level",       "Layer " #n " Level",        Unit::Db,  -60.f,  12.f,  -6.f,   0.f,  FMod | FSmooth) \
    F (layer##n##Pan,     "layer" #n "_pan",         "Layer " #n " Pan",          Unit::Bip,  -1.f,   1.f,   0.f,   0.f,  FMod) \
    F (layer##n##Pitch,   "layer" #n "_pitch",       "Layer " #n " Pitch",        Unit::Semi,-48.f,  48.f,   0.f,   0.f,  FMod) \
    F (layer##n##Fine,    "layer" #n "_fine",        "Layer " #n " Fine",         Unit::Cents,-100.f,100.f,  0.f,   0.f,  FMod) \
    F (layer##n##Len,     "layer" #n "_length",      "Layer " #n " Length",       Unit::Ms,    1.f, 2500.f, 300.f, 300.f, FMod) \
    F (layer##n##Offset,  "layer" #n "_offset",      "Layer " #n " Start Offset", Unit::Ms,    0.f, 2500.f,  0.f,  100.f, FMod) \
    F (layer##n##Phase,   "layer" #n "_phase",       "Layer " #n " Phase",        Unit::Deg,   0.f, 360.f,   0.f,   0.f,  FNone) \
    B (layer##n##Inv,     "layer" #n "_invert",      "Layer " #n " Phase Invert", false, FNone) \
    F (layer##n##Width,   "layer" #n "_width",       "Layer " #n " Stereo Width", Unit::Pct,   0.f,   1.f,   0.f,   0.f,  FMod) \
    B (layer##n##FltOn,   "layer" #n "_filter_on",   "Layer " #n " Filter On",    false, FNone) \
    C (layer##n##FltType, "layer" #n "_filter_type", "Layer " #n " Filter Type",  filterTypes, 0, FNone) \
    F (layer##n##Cutoff,  "layer" #n "_cutoff",      "Layer " #n " Cutoff",       Unit::Hz,   20.f, 20000.f, 5000.f, 1000.f, FMod) \
    F (layer##n##Reso,    "layer" #n "_resonance",   "Layer " #n " Resonance",    Unit::Pct,   0.f,   1.f,   0.2f,  0.f,  FMod) \
    F (layer##n##Drive,   "layer" #n "_drive",       "Layer " #n " Drive",        Unit::Pct,   0.f,   1.f,   0.f,   0.f,  FMod) \
    C (layer##n##EnvMode, "layer" #n "_env_mode",    "Layer " #n " Env Mode",     layerEnvModes, 1, FNone) \
    F (layer##n##Atk,     "layer" #n "_attack",      "Layer " #n " Attack",       Unit::Ms,    0.f, 2500.f,  1.f,  20.f,  FMod) \
    F (layer##n##Dec,     "layer" #n "_decay",       "Layer " #n " Decay",        Unit::Ms,    1.f, 2500.f, 120.f, 150.f, FMod) \
    F (layer##n##Sus,     "layer" #n "_sustain",     "Layer " #n " Sustain",      Unit::Pct,   0.f,   1.f,   0.3f,  0.f,  FMod) \
    F (layer##n##Rel,     "layer" #n "_release",     "Layer " #n " Release",      Unit::Ms,    0.f, 2500.f,  30.f,  60.f,  FMod) \
    F (layer##n##Delay,   "layer" #n "_env_delay",   "Layer " #n " Env Delay",    Unit::Ms,    0.f, 2500.f,  0.f, 100.f,  FMod) \
    F (layer##n##EnvAmt,  "layer" #n "_env_amount",  "Layer " #n " Env Amount",   Unit::Pct,   0.f,   1.f,   1.f,   0.f,  FMod) \
    F (layer##n##TScale,  "layer" #n "_time_scale",  "Layer " #n " Time Scale",   Unit::Pct,  0.1f,   4.f,   1.f,   1.f,  FMod) \
    B (layer##n##Mute,    "layer" #n "_mute",        "Layer " #n " Mute",         false, FNone) \
    B (layer##n##Solo,    "layer" #n "_solo",        "Layer " #n " Solo",         false, FNone) \
    C (layer##n##Route,   "layer" #n "_route_mode",  "Layer " #n " Routing",      routeModes, 0, FNone) \
    B (layer##n##PreFdr,  "layer" #n "_send_pre",    "Layer " #n " Pre-Fader Sends", false, FNone) \
    F (layer##n##SPunch,  "layer" #n "_send_punch",  "Layer " #n " Send Punch",   Unit::Db,  -60.f,  12.f, -60.f,  0.f,  FMod | FSmooth) \
    F (layer##n##SBody,   "layer" #n "_send_body",   "Layer " #n " Send Body",    Unit::Db,  -60.f,  12.f, -60.f,  0.f,  FMod | FSmooth) \
    F (layer##n##STail,   "layer" #n "_send_tail",   "Layer " #n " Send Tail",    Unit::Db,  -60.f,  12.f, -60.f,  0.f,  FMod | FSmooth) \
    F (layer##n##SSub,    "layer" #n "_send_sub",    "Layer " #n " Send Sub",     Unit::Db,  -60.f,  12.f, -60.f,  0.f,  FMod | FSmooth) \
    F (layer##n##STex,    "layer" #n "_send_texture","Layer " #n " Send Texture", Unit::Db,  -60.f,  12.f, -60.f,  0.f,  FMod | FSmooth) \
    F (layer##n##SCust,   "layer" #n "_send_custom", "Layer " #n " Send Custom",  Unit::Db,  -60.f,  12.f, -60.f,  0.f,  FMod | FSmooth) \
    F (layer##n##SMaster, "layer" #n "_send_master", "Layer " #n " Send Master",  Unit::Db,  -60.f,  12.f, -60.f,  0.f,  FMod | FSmooth) \
    C (layer##n##LinkSrc, "layer" #n "_link_source", "Layer " #n " Link To",      layerLinks, 0, FNone) \
    B (layer##n##LinkLvl, "layer" #n "_link_level",  "Layer " #n " Link Level",   false, FNone) \
    B (layer##n##LinkPit, "layer" #n "_link_pitch",  "Layer " #n " Link Pitch",   false, FNone) \
    B (layer##n##LinkLen, "layer" #n "_link_length", "Layer " #n " Link Length",  false, FNone) \
    B (layer##n##LinkEnv, "layer" #n "_link_env",    "Layer " #n " Link Envelope",false, FNone)
    // module 10: a SAMPLE SLOT = the layer path (level, pan, width, pitch, envelope, filter, drive, group / sends) + the sample playback
#define FGE_SPC(F, B, C, T, t, N, wDef, lmDef) \
    B (spc##T##On,     "spc_" t "_on",           N " Stereo On",          false, FNone) \
    F (spc##T##Pan,    "spc_" t "_pan",          N " Stereo Pan",         Unit::Bip,  -1.f,  1.f,  0.f,   0.f,  FMod) \
    F (spc##T##Bal,    "spc_" t "_balance",      N " Balance",            Unit::Bip,  -1.f,  1.f,  0.f,   0.f,  FMod) \
    F (spc##T##Width,  "spc_" t "_width",        N " Stereo Width",       Unit::Pct,   0.f,  2.f,  wDef,  0.f,  FMod) \
    C (spc##T##Mode,   "spc_" t "_mode",         N " Width Mode",         spcModes, 0, FNone) \
    F (spc##T##Mix,    "spc_" t "_mix",          N " Stereo Mix",         Unit::Pct,   0.f,  1.f,  1.f,   0.f,  FMod) \
    F (spc##T##Gain,   "spc_" t "_gain",         N " Stereo Output",      Unit::Db,  -24.f, 12.f,  0.f,   0.f,  FMod) \
    B (spc##T##Swap,   "spc_" t "_swap",         N " Channel Swap",       false, FNone) \
    B (spc##T##MsOn,   "spc_" t "_ms_on",        N " M/S On",             false, FNone) \
    F (spc##T##Mid,    "spc_" t "_mid",          N " Mid Level",          Unit::Db,  -24.f, 12.f,  0.f,   0.f,  FMod) \
    F (spc##T##Side,   "spc_" t "_side",         N " Side Level",         Unit::Db,  -24.f, 12.f,  0.f,   0.f,  FMod) \
    F (spc##T##MsW,    "spc_" t "_ms_width",     N " M/S Width",          Unit::Pct,   0.f,  2.f,  1.f,   0.f,  FMod) \
    B (spc##T##MidSo,  "spc_" t "_mid_solo",     N " Mid Solo",           false, FNone) \
    B (spc##T##SideSo, "spc_" t "_side_solo",    N " Side Solo",          false, FNone) \
    B (spc##T##LoMono, "spc_" t "_low_mono",     N " Low Mono",           lmDef, FNone) \
    F (spc##T##Xover,  "spc_" t "_crossover",    N " Low Mono Crossover", Unit::Hz,   20.f, 300.f, 120.f, 120.f, FMod) \
    C (spc##T##Pol,    "spc_" t "_polarity",     N " Polarity Invert",    spcPolarity, 0, FNone) \
    F (spc##T##Delay,  "spc_" t "_delay",        N " Channel Delay",      Unit::Ms,  -10.f, 10.f,  0.f,   0.f,  FMod) \
    F (spc##T##HTime,  "spc_" t "_haas_time",    N " Haas Time",          Unit::Ms,    1.f, 40.f, 15.f,   0.f,  FMod) \
    C (spc##T##HCh,    "spc_" t "_haas_channel", N " Haas Channel",       spcHaasCh, 1, FNone)

#define FGE_SMP(F, B, C, n) \
    B (smp##n##On,      "smp" #n "_on",          "Sample " #n " On",           false, FNone) \
    C (smp##n##Group,   "smp" #n "_group",       "Sample " #n " Group",        layerGroups, 4, FNone) \
    F (smp##n##Level,   "smp" #n "_level",       "Sample " #n " Level",        Unit::Db,  -60.f,  12.f,  -6.f,   0.f,  FMod | FSmooth) \
    F (smp##n##Pan,     "smp" #n "_pan",         "Sample " #n " Pan",          Unit::Bip,  -1.f,   1.f,   0.f,   0.f,  FMod) \
    F (smp##n##Pitch,   "smp" #n "_pitch",       "Sample " #n " Pitch",        Unit::Semi,-48.f,  48.f,   0.f,   0.f,  FMod) \
    F (smp##n##Fine,    "smp" #n "_fine",        "Sample " #n " Fine",         Unit::Cents,-100.f,100.f,  0.f,   0.f,  FMod) \
    F (smp##n##Len,     "smp" #n "_length",      "Sample " #n " Length",       Unit::Ms,    1.f, 2500.f, 2500.f, 300.f, FMod) \
    F (smp##n##Offset,  "smp" #n "_offset",      "Sample " #n " Start Offset", Unit::Ms,    0.f, 2500.f,  0.f,  100.f, FMod) \
    F (smp##n##Phase,   "smp" #n "_phase",       "Sample " #n " Phase",        Unit::Deg,   0.f, 360.f,   0.f,   0.f,  FNone) \
    B (smp##n##Inv,     "smp" #n "_invert",      "Sample " #n " Phase Invert", false, FNone) \
    F (smp##n##Width,   "smp" #n "_width",       "Sample " #n " Stereo Width", Unit::Pct,   0.f,   1.f,   0.f,   0.f,  FMod) \
    B (smp##n##FltOn,   "smp" #n "_filter_on",   "Sample " #n " Filter On",    false, FNone) \
    C (smp##n##FltType, "smp" #n "_filter_type", "Sample " #n " Filter Type",  filterTypes, 0, FNone) \
    F (smp##n##Cutoff,  "smp" #n "_cutoff",      "Sample " #n " Cutoff",       Unit::Hz,   20.f, 20000.f, 5000.f, 1000.f, FMod) \
    F (smp##n##Reso,    "smp" #n "_resonance",   "Sample " #n " Resonance",    Unit::Pct,   0.f,   1.f,   0.2f,  0.f,  FMod) \
    F (smp##n##Drive,   "smp" #n "_drive",       "Sample " #n " Drive",        Unit::Pct,   0.f,   1.f,   0.f,   0.f,  FMod) \
    C (smp##n##EnvMode, "smp" #n "_env_mode",    "Sample " #n " Env Mode",     layerEnvModes, 1, FNone) \
    F (smp##n##Atk,     "smp" #n "_attack",      "Sample " #n " Attack",       Unit::Ms,    0.f, 2500.f,  1.f,  20.f,  FMod) \
    F (smp##n##Dec,     "smp" #n "_decay",       "Sample " #n " Decay",        Unit::Ms,    1.f, 2500.f, 120.f, 150.f, FMod) \
    F (smp##n##Sus,     "smp" #n "_sustain",     "Sample " #n " Sustain",      Unit::Pct,   0.f,   1.f,   0.3f,  0.f,  FMod) \
    F (smp##n##Rel,     "smp" #n "_release",     "Sample " #n " Release",      Unit::Ms,    0.f, 2500.f,  30.f,  60.f,  FMod) \
    F (smp##n##Delay,   "smp" #n "_env_delay",   "Sample " #n " Env Delay",    Unit::Ms,    0.f, 2500.f,  0.f, 100.f,  FMod) \
    F (smp##n##EnvAmt,  "smp" #n "_env_amount",  "Sample " #n " Env Amount",   Unit::Pct,   0.f,   1.f,   0.f,   0.f,  FMod) \
    F (smp##n##TScale,  "smp" #n "_time_scale",  "Sample " #n " Time Scale",   Unit::Pct,  0.1f,   4.f,   1.f,   1.f,  FMod) \
    B (smp##n##Mute,    "smp" #n "_mute",        "Sample " #n " Mute",         false, FNone) \
    B (smp##n##Solo,    "smp" #n "_solo",        "Sample " #n " Solo",         false, FNone) \
    C (smp##n##Route,   "smp" #n "_route_mode",  "Sample " #n " Routing",      routeModes, 0, FNone) \
    B (smp##n##PreFdr,  "smp" #n "_send_pre",    "Sample " #n " Pre-Fader Sends", false, FNone) \
    F (smp##n##SPunch,  "smp" #n "_send_punch",  "Sample " #n " Send Punch",   Unit::Db,  -60.f,  12.f, -60.f,  0.f,  FMod | FSmooth) \
    F (smp##n##SBody,   "smp" #n "_send_body",   "Sample " #n " Send Body",    Unit::Db,  -60.f,  12.f, -60.f,  0.f,  FMod | FSmooth) \
    F (smp##n##STail,   "smp" #n "_send_tail",   "Sample " #n " Send Tail",    Unit::Db,  -60.f,  12.f, -60.f,  0.f,  FMod | FSmooth) \
    F (smp##n##SSub,    "smp" #n "_send_sub",    "Sample " #n " Send Sub",     Unit::Db,  -60.f,  12.f, -60.f,  0.f,  FMod | FSmooth) \
    F (smp##n##STex,    "smp" #n "_send_texture","Sample " #n " Send Texture", Unit::Db,  -60.f,  12.f, -60.f,  0.f,  FMod | FSmooth) \
    F (smp##n##SCust,   "smp" #n "_send_custom", "Sample " #n " Send Custom",  Unit::Db,  -60.f,  12.f, -60.f,  0.f,  FMod | FSmooth) \
    F (smp##n##SMaster, "smp" #n "_send_master", "Sample " #n " Send Master",  Unit::Db,  -60.f,  12.f, -60.f,  0.f,  FMod | FSmooth) \
    C (smp##n##LinkSrc, "smp" #n "_link_source", "Sample " #n " Link To",      smpLinks, 0, FNone) \
    B (smp##n##LinkLvl, "smp" #n "_link_level",  "Sample " #n " Link Level",   false, FNone) \
    B (smp##n##LinkPit, "smp" #n "_link_pitch",  "Sample " #n " Link Pitch",   false, FNone) \
    B (smp##n##LinkLen, "smp" #n "_link_length", "Sample " #n " Link Length",  false, FNone) \
    B (smp##n##LinkEnv, "smp" #n "_link_env",    "Sample " #n " Link Envelope",false, FNone) \
    F (smp##n##Start,     "smp" #n "_start",         "Sample " #n " Start",       Unit::Pct,   0.f,   1.f,   0.f,   0.f,  FMod) \
    F (smp##n##End,       "smp" #n "_end",           "Sample " #n " End",         Unit::Pct,   0.f,   1.f,   1.f,   0.f,  FMod) \
    F (smp##n##FadeIn,    "smp" #n "_fade_in",       "Sample " #n " Fade In",     Unit::Ms,    0.f, 500.f,   0.f,  50.f,  FMod) \
    F (smp##n##FadeOut,   "smp" #n "_fade_out",      "Sample " #n " Fade Out",    Unit::Ms,    0.f, 500.f,   3.f,  50.f,  FMod) \
    F (smp##n##Rate,      "smp" #n "_rate",          "Sample " #n " Playback Rate", Unit::None, 0.25f, 4.f,  1.f,   1.f,  FMod) \
    B (smp##n##Rev,       "smp" #n "_reverse",       "Sample " #n " Reverse",     false, FNone) \
    C (smp##n##Mode,      "smp" #n "_play_mode",     "Sample " #n " Play Mode",   smpModes, 0, FNone) \
    F (smp##n##LStart,    "smp" #n "_loop_start",    "Sample " #n " Loop Start",  Unit::Pct,   0.f,   1.f,   0.25f, 0.f,  FMod) \
    F (smp##n##LEnd,      "smp" #n "_loop_end",      "Sample " #n " Loop End",    Unit::Pct,   0.f,   1.f,   0.75f, 0.f,  FMod) \
    F (smp##n##XFade,     "smp" #n "_loop_xfade",    "Sample " #n " Loop Crossfade", Unit::Ms, 0.f, 200.f,  10.f,  30.f,  FMod) \
    F (smp##n##Root,      "smp" #n "_root",          "Sample " #n " Root Note",   Unit::None,  0.f, 127.f,  31.f,  0.f,  FNone) \
    B (smp##n##Track,     "smp" #n "_tracking",      "Sample " #n " Pitch Tracking", false, FNone)
    // module 04: LAYER GROUP control
#define FGE_GROUP(F, B, C, X, id, nm, def) \
    B (grp##X##On,    "group_" id "_on",     nm " Group On",     true, FNone) \
    F (grp##X##Level, "group_" id "_level",  nm " Group Level",  Unit::Db,  -60.f,  12.f,   0.f,   0.f,  FMod | FSmooth) \
    F (grp##X##Pan,   "group_" id "_pan",    nm " Group Pan",    Unit::Bip,  -1.f,   1.f,   0.f,   0.f,  FMod) \
    F (grp##X##Width, "group_" id "_width",  nm " Group Width",  Unit::Pct,   0.f,   1.f,   1.f,   0.f,  FMod) \
    B (grp##X##Mute,  "group_" id "_mute",   nm " Group Mute",   false, FNone) \
    B (grp##X##Solo,  "group_" id "_solo",   nm " Group Solo",   false, FNone) \
    C (grp##X##Out,   "group_" id "_output", nm " Group Output", busOutputs, def, FNone)
    // FM MATRIX: modulator a -> carrier b (frequency modulation, the diagonal is each oscillator's FEEDBACK)
#define FGE_FM(F, a, b) \
    F (fm##a##to##b,     "fm_" #a "_to_" #b,     "FM Osc " #a " -> Osc " #b, Unit::Pct,    0.f,   1.f,   0.f,   0.f,   FMod)

    // module 09: a macro (0..1; a modulation SOURCE only - FINAL = BASE + mapping, RULES.md 1 / 2)
#define FGE_MACRO(F, e, id, nm) \
    F (macro_##e,    "macro_" id,       nm,                        Unit::Pct,   0.f,   1.f,   0.f,   0.f,   FGlobal)
    // module 09: a MIDI CC source (MIDI LEARN sets the number)
#define FGE_CC(F, n, defCc) \
    F (cc##n##Num,    "cc" #n "_number",    "MIDI CC " #n " Number",   Unit::None,  0.f, 127.f, defCc, 0.f, FNone) \
    F (cc##n##Smooth, "cc" #n "_smooth",    "MIDI CC " #n " Smoothing",Unit::Ms,    0.f, 500.f, 10.f, 50.f, FMod)
    // module 09: an LFO (a modulation signal, not audio)
#define FGE_LFO(F, B, C, n) \
    C (lfo##n##Wave,  "lfo" #n "_wave",     "LFO " #n " Wave",        lfoWaves, 0, FNone) \
    F (lfo##n##Rate,  "lfo" #n "_rate",     "LFO " #n " Rate",        Unit::Hz,    0.01f, 40.f,  2.f,   2.f,   FMod) \
    B (lfo##n##Sync,  "lfo" #n "_sync",     "LFO " #n " Host Sync",   false, FNone) \
    C (lfo##n##Div,   "lfo" #n "_division", "LFO " #n " Division",    modDivisions, 2, FNone) \
    F (lfo##n##Phase, "lfo" #n "_phase",    "LFO " #n " Phase",       Unit::Deg,   0.f,  360.f,  0.f,   0.f,   FMod) \
    C (lfo##n##Retrig,"lfo" #n "_retrigger","LFO " #n " Retrigger",   modRetrigs, 2, FNone) \
    C (lfo##n##Mode,  "lfo" #n "_mode",     "LFO " #n " Mode",        lfoModes, 0, FNone) \
    C (lfo##n##Pol,   "lfo" #n "_polarity", "LFO " #n " Polarity",    modPolarities, 0, FNone) \
    F (lfo##n##FadeIn,"lfo" #n "_fade_in",  "LFO " #n " Fade In",     Unit::Ms,    0.f, 5000.f,  0.f, 300.f,   FMod) \
    F (lfo##n##FadeOut,"lfo" #n "_fade_out","LFO " #n " Fade Out",    Unit::Ms,    0.f, 5000.f,  0.f, 300.f,   FMod) \
    F (lfo##n##Smooth,"lfo" #n "_smooth",   "LFO " #n " Smoothing",   Unit::Ms,    0.f,  200.f,  0.f,  20.f,   FMod) \
    F (lfo##n##Pw,    "lfo" #n "_pw",       "LFO " #n " Pulse Width", Unit::Pct,   0.02f, 0.98f, 0.5f,  0.f,   FMod)
    // module 09: the step sequencer (a modulation source; the steps are state data, not parameters)
#define FGE_SEQ(F, B, C) \
    F (seqLength,    "seq_length",      "Seq Length",              Unit::None,  1.f,   64.f,  16.f,  0.f,   FNone) \
    B (seqSync,      "seq_sync",        "Seq Host Sync",           true,  FNone) \
    F (seqRate,      "seq_rate",        "Seq Rate",                Unit::Hz,    0.1f,  64.f,  8.f,   8.f,   FMod) \
    C (seqDiv,       "seq_division",    "Seq Division",            modDivisions, 4, FNone) \
    C (seqDir,       "seq_direction",   "Seq Direction",           seqDirections, 0, FNone) \
    C (seqReset,     "seq_reset",       "Seq Reset",               modRetrigs, 0, FNone) \
    F (seqSwing,     "seq_swing",       "Seq Swing",               Unit::Pct,   0.f,   0.75f, 0.f,   0.f,   FMod) \
    F (seqHuman,     "seq_humanize",    "Seq Humanize",            Unit::Pct,   0.f,   1.f,   0.f,   0.f,   FMod) \
    C (seqSkip,      "seq_skip",        "Seq Skipped Step",        seqSkips, 0, FNone) \
    C (seqPol,       "seq_polarity",    "Seq Polarity",            modPolarities, 0, FNone) \
    F (seqSmooth,    "seq_smooth",      "Seq Smoothing",           Unit::Ms,    0.f,  200.f,  2.f,  20.f,   FMod) \
    F (seqAccent,    "seq_accent",      "Seq Accent",              Unit::Pct,   0.f,   1.f,   0.25f, 0.f,   FMod) \
    F (seqSeed,      "seq_seed",        "Seq Seed",                Unit::None,  0.f, 9999.f,  1.f,   0.f,   FNone)
    // module 09: a random source (deterministic with a SEED)
#define FGE_RND(F, B, C, n) \
    C (rnd##n##Mode,  "rnd" #n "_mode",     "Random " #n " Mode",     rndModes, 1, FNone) \
    F (rnd##n##Seed,  "rnd" #n "_seed",     "Random " #n " Seed",     Unit::None,  0.f, 9999.f, (float) n, 0.f, FNone) \
    F (rnd##n##Rate,  "rnd" #n "_rate",     "Random " #n " Rate",     Unit::Hz,    0.01f, 40.f,  2.f,   2.f,   FMod) \
    F (rnd##n##Smooth,"rnd" #n "_smooth",   "Random " #n " Smoothing",Unit::Ms,    0.f,  500.f,  0.f,  50.f,   FMod) \
    F (rnd##n##Amount,"rnd" #n "_amount",   "Random " #n " Amount",   Unit::Pct,   0.f,   1.f,   1.f,   0.f,   FMod) \
    F (rnd##n##Dev,   "rnd" #n "_deviation","Random " #n " Max Step", Unit::Pct,   0.01f, 1.f,  0.25f, 0.f,   FMod) \
    C (rnd##n##Pol,   "rnd" #n "_polarity", "Random " #n " Polarity", modPolarities, 0, FNone)

    // a modulation envelope (filter cutoff / drive / resonance)
#define FGE_MOD_SLOT(F, B, C, e, id, nm) \
    B (e##On,       id "_on",           nm " On",                false, FNone) \
    C (e##Mode,     id "_mode",         nm " Mode",              envModes, 0, FNone) \
    F (e##Attack,   id "_attack",       nm " Attack",            Unit::Ms,   0.f, 2500.f,  0.f,   20.f,  FMod) \
    F (e##Decay,    id "_decay",        nm " Decay",             Unit::Ms,   0.f, 2500.f, 120.f, 150.f,  FMod) \
    F (e##Sustain,  id "_sustain",      nm " Sustain",           Unit::Pct,  0.f,   1.f,   0.f,   0.f,   FMod) \
    F (e##Release,  id "_release",      nm " Release",           Unit::Ms,   0.f, 2500.f,  40.f,  80.f,  FMod) \
    F (e##Delay,    id "_delay",        nm " Delay",             Unit::Ms,   0.f, 2500.f,  0.f,  100.f,  FMod) \
    F (e##Curve,    id "_curve",        nm " Curve",             Unit::Pct,  0.f,   1.f,   0.5f,  0.f,   FMod) \
    F (e##Amount,   id "_amount",       nm " Amount",            Unit::Bip,  -1.f,  1.f,   0.5f,  0.f,   FMod) \
    C (e##Polarity, id "_polarity",     nm " Polarity",          polarities, 0, FNone) \
    C (e##Trig,     id "_trigger",      nm " Trigger",           triggers, 0, FNone) \
    B (e##Sync,     id "_sync",         nm " Sync",              false, FNone)

    namespace P
    {
#define FGE_ENUM_F(e, ...) e,
#define FGE_ENUM_B(e, ...) e,
#define FGE_ENUM_C(e, ...) e,
        enum Id : int { FGE_PARAMS (FGE_ENUM_F, FGE_ENUM_B, FGE_ENUM_C) count };
#undef FGE_ENUM_F
#undef FGE_ENUM_B
#undef FGE_ENUM_C
    }

    struct ParamDef
    {
        const char* id;
        const char* name;
        Kind kind;
        Unit unit;
        float min, max, def, centre;
        const juce::StringArray& (*choices)();
        uint32_t flags;
        bool has (uint32_t f) const { return (flags & f) != 0; }
    };

    // the whole table, index = P::Id
    const std::array<ParamDef, P::count>& registry();
    inline const ParamDef& def (int id) { return registry()[(size_t) id]; }

    // text for a value in the parameter's unit (GUI, DAW)
    juce::String formatValue (const ParamDef&, float v);
    float parseValue (const ParamDef&, const juce::String&);
    float noteToHz (const juce::String&);                          // "G4" -> 392 Hz (0 = not a note name)
    // a short tooltip text for each parameter (what it does to the sound)
    juce::String tooltip (int id);
}
