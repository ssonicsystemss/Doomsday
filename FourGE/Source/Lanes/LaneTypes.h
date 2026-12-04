#pragma once
// =====================================================================
//  4GE LANES (LANES_REWORK.md): the LANE TYPE table - pure data, shared by the DSP (which engine a lane runs), the state (which
//  parameters a lane stores) and the GUI (the 8 QUICK knobs). APPEND ONLY: the type is saved by index (ln*_type, choice laneTypes()).
//  A lane of a type = its own instance of that engine, reading the type's parameters (registry IDs, e.g. hc_*) from the lane's
//  own frame: the lane's stored values over the defaults, the 8 QUICK knobs (ln*_q1..q8, 0..1 of the target's range) on top.
// =====================================================================
#include "../Parameters/ParamRegistry.h"
#include "../DSP/Env/MultiEnv.h"
#include <array>
#include <map>
#include <vector>

namespace fge::lanes
{
    enum Type : int { Empty = 0, Sine, Noise, Click, Tok, Hardcore, ClassicPunch, RawTail, ZaagTail, ExpTail, PvcTail, ZaagPunch, RawPunch, SubPunch, Crack, ClassicKick, Crunch, PartPunch, PartBody, PartTail, PartSub, Screech, Samples, ReverseBass, Osc, NumTypes };
    inline constexpr int numSlots = 16, numQuick = 8, numGroups = 4;

    struct TypeDesc
    {
        const char* name;
        const char* prefixes[4];                // the registry IDs this type stores per lane (its own engine's parameters)
        const char* quick[numQuick];            // the 8 QUICK knobs (nullptr = none)
        float defLength;                        // a new lane's LENGTH (ms)
    };

    inline const std::array<TypeDesc, NumTypes>& types()
    {
        static const std::array<TypeDesc, NumTypes> t {{
            { "EMPTY",         { nullptr, nullptr, nullptr, nullptr }, { nullptr }, 400.f },
            { "SINE",          { "ls_", nullptr, nullptr, nullptr },   { "ls_start", "ls_time", "ls_curve", "ls_harm", "ls_wave", "ls_phase", nullptr, nullptr }, 400.f },
            { "NOISE",         { "lz_", nullptr, nullptr, nullptr },   { "lz_tone", "lz_width", "lz_grain", "lz_type", nullptr, nullptr, nullptr, nullptr }, 80.f },
            { "CLICK",         { "clk_", nullptr, nullptr, nullptr },  { "clk_type", "clk_pitch", "clk_length", "clk_decay", "clk_tone", "clk_drive", "clk_mix", nullptr }, 30.f },
            { "TOK",           { "tk_", nullptr, nullptr, nullptr },   { "tk_type", "tk_tune", "tk_length", "tk_peak", "tk_fade", "tk_tone", "tk_penv_start", "tk_drive" }, 80.f },
            { "HARDCORE",      { "hc_", nullptr, nullptr, nullptr },   { "hc_src", "hc_drop", "hc_time", "hc_d1", "hc_d2", "hc_ms_mix", "hc_pn_mix", "hc_rv_mix" }, 400.f },
            { "CLASSIC PUNCH", { "cp_", nullptr, nullptr, nullptr },   { "cp_shape", "cp_start", "cp_hit", "cp_drop", "cp_sat", "cp_trans", "cp_res", "cp_decay" }, 120.f },
            // the engines of the old fixed-part kick, each one a lane (owner 2026-11-29: "w lanes musi być możliwość wykręcenia wszystkich rzeczy")
            { "RAW TAIL",      { "rw_", "tl_", nullptr, nullptr }, { "rw_start", "rw_drop", "rw_d1_drive", "rw_d2_drive", "rw_growl_db", "tl_drive", "tl_tone", "tl_movement" }, 400.f },
            { "ZAAG TAIL",     { "zg_", nullptr, nullptr, nullptr }, { "zg_start", "zg_drop", "zg_zaag", "zg_grit", "zg_resonance", "zg_movement", "zg_character", "zg_crush" }, 400.f },
            { "EXP TAIL",      { "ex_", "tl_", nullptr, nullptr }, { "ex_osc", "ex_start", "ex_pitch_time", "ex_fm_amount", "ex_noise_level", "tl_drive", "tl_chaos", "tl_space" }, 400.f },
            { "PVC TAIL",      { "pt_", "gt_", nullptr, nullptr }, { "pt_source", "pt_start", "pt_drop_time", "pt_drive1", "pt_drive2", "pt_res_amount", "gt_gate", "gt_filter" }, 400.f },
            { "ZAAG PUNCH",    { "zg_", nullptr, nullptr, nullptr }, { "zg_click", "zg_piep", "zg_trask", "zg_pup", "zg_thump", "zg_verb", "zg_piep_hz", "zg_thump_hz" }, 150.f },
            { "RAW PUNCH",     { "rp_", "rc_", "rk_", "cn_" }, { "rp_type", "rc_snap", "rc_crack", "rc_start", "rc_drop", "rc_decay", "rc_drive", "rc_density" }, 150.f },
            { "SUB PUNCH",     { "spk_", nullptr, nullptr, nullptr }, { "spk_start", "spk_end", "spk_length", "spk_drive", "spk_tone", nullptr, nullptr, nullptr }, 120.f },
            { "CRACK",         { "cr_", nullptr, nullptr, nullptr }, { "cr_model", "cr_raw", "cr_width", "cr_pitch_off", "cr_ws", "cr_bp_freq", "cr_rv_mix", "cr_hi_gain" }, 60.f },
            // the whole old fixed-part kick (TOK / PUNCH / BODY / TAIL / SUB + SCREECH / SAMPLES / LAYERS / OSC / DIST / EQ / DYN pages) as ONE lane:
            // it plays the plugin's own classic parameters (edit it on those pages); no stored values, no QUICK knobs
            { "CLASSIC KICK",  { nullptr, nullptr, nullptr, nullptr }, { nullptr }, 500.f },
            { "CRUNCH",        { "cn_", "rp_", "rc_", nullptr }, { "cn_crunch", "cn_grit", "cn_tone", "cn_follow", "cn_offset", "cn_tube", "cn_attack", "cn_decay" }, 150.f },   // (the RAW crunch alone)
            // one part of the old kick each (the classic pages edit it): the old generators, SCREECH, the SAMPLE slots + LAYERS
            { "PUNCH (CLASSIC)", { nullptr, nullptr, nullptr, nullptr }, { nullptr }, 150.f },
            { "BODY (CLASSIC)",  { nullptr, nullptr, nullptr, nullptr }, { nullptr }, 250.f },
            { "TAIL (CLASSIC)",  { nullptr, nullptr, nullptr, nullptr }, { nullptr }, 500.f },
            { "SUB (CLASSIC)",   { nullptr, nullptr, nullptr, nullptr }, { nullptr }, 500.f },
            { "SCREECH",         { nullptr, nullptr, nullptr, nullptr }, { nullptr }, 500.f },
            { "SAMPLES + LAYERS",{ nullptr, nullptr, nullptr, nullptr }, { nullptr }, 500.f },
            // the RE4GE reverse bass (owner 2026-12-04): one beat after the kick on the BPM grid (rb_length), its own envelope / pitch / unison / drive / sub
            { "REVERSE BASS",  { "rb_", nullptr, nullptr, nullptr }, { "rb_delay", "rb_swell", "rb_curve", "rb_pitch_amt", "rb_drive", "rb_bite", "rb_sub", "rb_b_level" }, 400.f },
            // OSC (owner 2026-12-04 "zwykly osc do lane"): one plain oscillator - its chain = the lane FX rack (DSP/Lanes/OscLane.h)
            { "OSC",           { "lo_", nullptr, nullptr, nullptr }, { "lo_wave", "lo_start", "lo_time", "lo_curve", "lo_warp", "lo_fm", "lo_noise", "lo_detune" }, 400.f },
        }};
        return t;
    }
    inline const TypeDesc& type (int t) { return types()[(size_t) std::clamp (t, 0, NumTypes - 1)]; }

    // the ROLE of a lane type in the kick (the 8 MACROS and KICK VARIATION use it): 0 PUNCH 1 BODY 2 TAIL 3 WEIGHT 4 SCREECH, -1 none
    inline int roleOf (int type)
    {
        switch (type)
        {
            case ClassicPunch: case ZaagPunch: case RawPunch: case Tok: case Click: case Crack: case PartPunch: return 0;
            case Crunch: case PartBody: case Noise: return 1;
            case Hardcore: case RawTail: case ZaagTail: case ExpTail: case PvcTail: case PartTail: case Osc: return 2;
            case Sine: case SubPunch: case PartSub: return 3;
            case Screech: return 4;
            default: return -1;
        }
    }
    // the CLASSIC lane types: an inner engine of the old kick is the lane's source (the classic pages edit it), the lane's path is the same
    inline bool isClassic (int t) { return t == ClassicKick || (t >= PartPunch && t <= Samples); }
    // does a registry parameter belong to a type (its stored, per-lane parameters)?
    inline bool belongs (int type, const char* id)
    {
        for (auto* p : lanes::type (type).prefixes) if (p != nullptr && juce::String (id).startsWith (p)) return true;
        return false;
    }

    // the lane slot's parameter index: fields follow ln1_type in registry order, every slot the same stride
    enum Field : int { FType = 0, FMute, FSolo, FStart, FLength, FLevel, FPan, FAttack, FDecay, FSustain, FRelease, FPitch, FDrive,
                       FLowCut, FHighCut, FGroup, FQ1, NumFields = FQ1 + numQuick };
    inline int slotParam (int slot, int field) { return P::ln1Type + slot * (P::ln2Type - P::ln1Type) + field; }
    inline int fxParam (int slot, int fxSlot) { return P::ln1Fx1Type + slot * (P::ln2Fx1Type - P::ln1Fx1Type) + fxSlot * (P::ln1Fx2Type - P::ln1Fx1Type); }   // + 0 type 1 a 2 b 3 c 4 mix
    inline int stickParam (int slot, int field) { return P::ln1Stick + slot * (P::ln2Stick - P::ln1Stick) + field; }   // 0 STICK TO on 1 its NOTE (index + 12 = MIDI)
    inline constexpr int stickNoteBase = 12;
    inline int groupParam (int g, int field) { return P::lg1Drive + g * (P::lg2Drive - P::lg1Drive) + field; }   // 0 drive 1 shape 2 asym 3 tone 4 level

    // SHORT LABEL (owner 2026-12-04: "RAW CLASSIC SNAP" -> "SNAP"): a parameter's name without the words EVERY parameter of its group
    // (the ID part before the first '_', e.g. rc_) shares at the start and at the end ("Tail Drive (Zaag)" -> "DRIVE"). Upper case.
    inline juce::String shortName (int index)
    {
        static const std::vector<juce::String> table = []
        {
            std::map<juce::String, std::vector<int>> groups;
            for (int i = 0; i < P::count; ++i) groups[juce::String (def (i).id).upToFirstOccurrenceOf ("_", true, false)].push_back (i);
            std::vector<juce::String> t ((size_t) P::count);
            for (auto& [pre, ids] : groups)
            {
                std::vector<juce::StringArray> w;
                for (int i : ids) { juce::StringArray a; a.addTokens (def (i).name, " ", ""); a.removeEmptyStrings(); w.push_back (a); }
                // how many names of the group start / end with each word sequence (a prefix shared by most of the group = the engine's name)
                std::map<juce::String, int> heads, tails;
                for (auto& a : w)
                    for (int n = 1; n < a.size(); ++n)
                    {
                        juce::StringArray h, tl; for (int j = 0; j < n; ++j) { h.add (a[j].toLowerCase()); tl.add (a[a.size() - n + j].toLowerCase()); }
                        ++heads[h.joinIntoString (" ")]; ++tails[tl.joinIntoString (" ")];
                    }
                const int need = juce::jmax (2, (int) ids.size() * 2 / 5);
                for (size_t k = 0; k < ids.size(); ++k)
                {
                    const auto& a = w[k];
                    int lead = 0, trail = 0;
                    for (int n = 1; n < a.size(); ++n)
                    {
                        juce::StringArray h; for (int j = 0; j < n; ++j) h.add (a[j].toLowerCase());
                        if (heads[h.joinIntoString (" ")] >= need) lead = n;
                    }
                    for (int n = 1; n < a.size() - lead; ++n)
                    {
                        juce::StringArray tl; for (int j = 0; j < n; ++j) tl.add (a[a.size() - n + j].toLowerCase());
                        if (tails[tl.joinIntoString (" ")] >= need) trail = n;
                    }
                    if (ids.size() < 2) lead = trail = 0;
                    juce::StringArray rest; for (int j = lead; j < a.size() - trail; ++j) rest.add (a[j]);
                    t[(size_t) ids[k]] = (rest.isEmpty() ? juce::String (def (ids[k]).name) : rest.joinIntoString (" ")).toUpperCase();
                }
            }
            return t;
        }();
        return index >= 0 && index < (int) table.size() ? table[(size_t) index] : juce::String();
    }

    // QUICK knob <-> the target parameter (0..1 over its range)
    inline int idIndex (const juce::String& id)
    {
        static const std::map<juce::String, int> m = [] { std::map<juce::String, int> x; for (int i = 0; i < P::count; ++i) x[def (i).id] = i; return x; }();
        const auto it = m.find (id);
        return it == m.end() ? -1 : it->second;
    }
    // (built once - call quickTable() on the message thread first (the processor does), then it is a plain table read)
    inline const std::array<std::array<int, numQuick>, NumTypes>& quickTable()
    {
        static const auto t = [] { std::array<std::array<int, numQuick>, NumTypes> x {};
            for (int ty = 0; ty < NumTypes; ++ty) for (int k = 0; k < numQuick; ++k) { const char* id = types()[(size_t) ty].quick[(size_t) k]; x[(size_t) ty][(size_t) k] = id != nullptr ? idIndex (id) : -1; }
            return x; }();
        return t;
    }
    inline int quickTarget (int type, int k) { return quickTable()[(size_t) std::clamp (type, 0, NumTypes - 1)][(size_t) k]; }
    // the real range of a registry parameter (a CHOICE's table entry is 0..0: its range is 0..choices - 1)
    inline float rangeMin (int index) { return def (index).kind == Kind::Float ? def (index).min : 0.f; }
    inline float rangeMax (int index)
    {
        const auto& d = def (index);
        return d.kind == Kind::Choice ? (float) std::max (0, d.choices().size() - 1) : d.kind == Kind::Bool ? 1.f : d.max;
    }
    inline float clampTo (int index, float v)
    {
        v = std::clamp (v, rangeMin (index), rangeMax (index));
        return def (index).kind == Kind::Float ? v : std::round (v);
    }
    inline float quickToValue (int target, float q01)
    {
        const float lo = rangeMin (target), hi = rangeMax (target);
        return clampTo (target, lo + (hi - lo) * std::clamp (q01, 0.f, 1.f));
    }
    inline float valueToQuick (int target, float v)
    {
        const float lo = rangeMin (target), hi = rangeMax (target);
        return hi > lo ? std::clamp ((v - lo) / (hi - lo), 0.f, 1.f) : 0.f;
    }

    // what the audio side gets per slot (published by the processor, LANES state child): the lane's stored values, sparse
    struct SlotData
    {
        uint32_t version = 0;
        int n = 0;
        std::array<std::pair<int, float>, 256> v {};
        std::array<int, numQuick> qOv { -1, -1, -1, -1, -1, -1, -1, -1 };
        env::Shape amp, pitch; bool hasAmp = false, hasPitch = false;          // DRAWN lane envelopes (AMP 0..1 replaces the ADSR, PITCH -1..1 = +-24 st), lane time      // ASSIGN TO KNOB: this lane's own target of a QUICK knob (-1 = the type's)
    };
    struct Data { std::array<SlotData, numSlots> slot {}; };
}
