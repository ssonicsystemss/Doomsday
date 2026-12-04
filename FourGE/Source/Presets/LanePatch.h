#pragma once
// =====================================================================
//  4GE LANES (LANES_REWORK.md 1 / 11 / 12 / 17): the KICK PATCH in the plugin state - message thread only (never the audio thread).
//    the slot's own knobs (TYPE / START / LENGTH / LEVEL / PAN / ADSR / PITCH / chain / GROUP / 8 QUICK) = automatable parameters ln<k>_*
//    the lane's engine values (its type's registry parameters, e.g. hc_*) = properties of state child LANES / LANE (slot = k)
//  ADD (a free slot, the type's defaults), DUPLICATE (a free slot, an exact copy), DELETE, CLEAR (INIT = an empty patch),
//  setValue / getValue by registry ID (a QUICK target goes to its knob, everything else to the stored values), toData() -> the audio side.
// =====================================================================
#include "../Lanes/LaneTypes.h"
#include "../DSP/Front/FrontProfiles.h"
#include <juce_audio_processors/juce_audio_processors.h>

namespace fge::lanepatch
{
    using namespace fge::lanes;
    inline constexpr const char* tag = "LANES";
    inline constexpr const char* laneTag = "LANE";

    inline juce::ValueTree root (juce::AudioProcessorValueTreeState& s, juce::UndoManager* um)
    {
        auto t = s.state.getChildWithName (tag);
        if (! t.isValid()) { t = juce::ValueTree (tag); s.state.appendChild (t, um); }
        return t;
    }
    inline juce::ValueTree laneTree (juce::AudioProcessorValueTreeState& s, int slot, bool create, juce::UndoManager* um)
    {
        auto r = create ? root (s, um) : s.state.getChildWithName (tag);
        if (! r.isValid()) return {};
        for (auto c : r) if (c.hasType (laneTag) && (int) c.getProperty ("slot", -1) == slot) return c;
        if (! create) return {};
        juce::ValueTree c (laneTag); c.setProperty ("slot", slot, nullptr); r.appendChild (c, um);
        return c;
    }
    inline void setParam (juce::AudioProcessorValueTreeState& s, int index, float value)
    {
        if (auto* p = s.getParameter (def (index).id)) p->setValueNotifyingHost (p->convertTo0to1 (value));
    }
    inline float getParam (juce::AudioProcessorValueTreeState& s, int index)
    {
        if (auto* p = s.getRawParameterValue (def (index).id)) return p->load();
        return def (index).def;
    }
    inline int typeOf (juce::AudioProcessorValueTreeState& s, int slot) { return (int) std::lround (getParam (s, slotParam (slot, FType))); }
    inline int freeSlot (juce::AudioProcessorValueTreeState& s)
    {
        for (int k = 0; k < numSlots; ++k) if (typeOf (s, k) == Empty) return k;
        return -1;
    }
    // ASSIGN TO KNOB (owner 2026-11-29 "spójne i logiczne"): a lane may put ANY of its engine values on one of its 8 knobs (stored "q<n>" = the ID)
    inline int laneQuickTarget (juce::AudioProcessorValueTreeState& s, int slot, int q)
    {
        if (auto t = laneTree (s, slot, false, nullptr); t.isValid())
            if (const auto ov = t.getProperty ("q" + juce::String (q + 1)).toString(); ov.isNotEmpty()) if (const int i = idIndex (ov); i >= 0) return i;
        return quickTarget (typeOf (s, slot), q);
    }
    inline int laneQuickOf (juce::AudioProcessorValueTreeState& s, int slot, int index) { for (int q = 0; q < numQuick; ++q) if (laneQuickTarget (s, slot, q) == index) return q; return -1; }
    inline int quickOf (int type, int index) { for (int q = 0; q < numQuick; ++q) if (quickTarget (type, q) == index) return q; return -1; }

    // the slot's knobs back to the registry defaults + its stored values gone
    inline void resetSlot (juce::AudioProcessorValueTreeState& s, int slot, juce::UndoManager* um)
    {
        for (int f = 0; f < NumFields; ++f) setParam (s, slotParam (slot, f), def (slotParam (slot, f)).def);
        for (int f = 0; f < 2; ++f) setParam (s, stickParam (slot, f), def (stickParam (slot, f)).def);              // STICK TO off
        for (int sl = 0; sl < 6; ++sl) for (int f = 0; f < 5; ++f) setParam (s, fxParam (slot, sl) + f, def (fxParam (slot, sl) + f).def);   // its FX rack empty
        if (auto t = laneTree (s, slot, false, um); t.isValid()) t.getParent().removeChild (t, um);
    }
    // ADD: the first free slot, the type's defaults (its QUICK knobs at their targets' defaults); -1 = all 16 used
    inline int add (juce::AudioProcessorValueTreeState& s, int type, juce::UndoManager* um)
    {
        const int k = freeSlot (s);
        if (k < 0 || type <= Empty || type >= NumTypes) return -1;
        resetSlot (s, k, um);
        setParam (s, slotParam (k, FType), (float) type);
        setParam (s, slotParam (k, FLength), lanes::type (type).defLength);
        for (int q = 0; q < numQuick; ++q) if (const int tgt = quickTarget (type, q); tgt >= 0) setParam (s, slotParam (k, FQ1 + q), valueToQuick (tgt, def (tgt).def));
        laneTree (s, k, true, um).setProperty ("name", juce::String (lanes::type (type).name), um);
        return k;
    }
    // DUPLICATE: an exact copy in a free slot
    inline int duplicate (juce::AudioProcessorValueTreeState& s, int from, juce::UndoManager* um)
    {
        if (typeOf (s, from) == Empty) return -1;
        const int k = freeSlot (s);
        if (k < 0) return -1;
        for (int f = 0; f < NumFields; ++f) setParam (s, slotParam (k, f), getParam (s, slotParam (from, f)));
        for (int f = 0; f < 2; ++f) setParam (s, stickParam (k, f), getParam (s, stickParam (from, f)));
        for (int sl = 0; sl < 6; ++sl) for (int f = 0; f < 5; ++f) setParam (s, fxParam (k, sl) + f, getParam (s, fxParam (from, sl) + f));     // + its FX rack
        auto src = laneTree (s, from, false, um);
        auto dst = laneTree (s, k, true, um);
        if (src.isValid())
            for (int i = 0; i < src.getNumProperties(); ++i)
                if (const auto nm = src.getPropertyName (i); nm.toString() != "slot") dst.setProperty (nm, src.getProperty (nm), um);
        dst.setProperty ("name", src.getProperty ("name", lanes::type (typeOf (s, k)).name).toString() + " 2", um);
        return k;
    }
    inline void remove (juce::AudioProcessorValueTreeState& s, int slot, juce::UndoManager* um) { resetSlot (s, slot, um); }
    // NAME + COLOUR of a lane (owner 2026-12-04): saved in the lane's tree (presets / projects), the colour as ARGB hex, none = the role's colour
    inline juce::String name (juce::AudioProcessorValueTreeState& s, int slot)
    {
        if (auto t = laneTree (s, slot, false, nullptr); t.isValid() && t.hasProperty ("name")) return t.getProperty ("name").toString();
        return lanes::type (typeOf (s, slot)).name;
    }
    inline void setName (juce::AudioProcessorValueTreeState& s, int slot, const juce::String& n, juce::UndoManager* um)
    {
        if (typeOf (s, slot) == Empty) return;
        const auto clean = n.trim().substring (0, 40);
        laneTree (s, slot, true, um).setProperty ("name", clean.isEmpty() ? juce::String (lanes::type (typeOf (s, slot)).name) : clean, um);
    }
    inline uint32_t colour (juce::AudioProcessorValueTreeState& s, int slot)                       // 0 = none (the role's colour)
    {
        if (auto t = laneTree (s, slot, false, nullptr); t.isValid() && t.hasProperty ("colour")) return (uint32_t) t.getProperty ("colour").toString().getHexValue64();
        return 0;
    }
    inline void setColour (juce::AudioProcessorValueTreeState& s, int slot, uint32_t argb, juce::UndoManager* um)
    {
        if (typeOf (s, slot) == Empty) return;
        auto t = laneTree (s, slot, true, um);
        if (argb == 0) t.removeProperty ("colour", um); else t.setProperty ("colour", juce::String::toHexString ((juce::int64) argb), um);
    }
    inline void clear (juce::AudioProcessorValueTreeState& s, juce::UndoManager* um) { for (int k = 0; k < numSlots; ++k) resetSlot (s, k, um); }

    // an engine value of the lane by registry ID (e.g. "hc_drop"): the QUICK knob when it is one, else the stored value
    inline bool setValue (juce::AudioProcessorValueTreeState& s, int slot, const juce::String& id, float v, juce::UndoManager* um)
    {
        const int type = typeOf (s, slot), index = idIndex (id);
        if (type == Empty || index < 0 || ! belongs (type, def (index).id)) return false;
        v = clampTo (index, v);                                                           // (like the parameter itself)
        if (const int q = laneQuickOf (s, slot, index); q >= 0) setParam (s, slotParam (slot, FQ1 + q), valueToQuick (index, v));
        else laneTree (s, slot, true, um).setProperty (juce::Identifier (id), v, um);
        return true;
    }
    inline float getValue (juce::AudioProcessorValueTreeState& s, int slot, const juce::String& id)
    {
        const int type = typeOf (s, slot), index = idIndex (id);
        if (index < 0) return 0.f;
        if (const int q = laneQuickOf (s, slot, index); q >= 0) return quickToValue (index, getParam (s, slotParam (slot, FQ1 + q)));
        if (auto t = laneTree (s, slot, false, nullptr); t.isValid() && t.hasProperty (juce::Identifier (id))) return (float) t.getProperty (juce::Identifier (id));
        return def (index).def;
    }

    // put engine value 'id' on knob q: the knob's old target keeps its current value (stored), the knob moves to the new value
    inline bool assignQuick (juce::AudioProcessorValueTreeState& s, int slot, int q, const juce::String& id, juce::UndoManager* um)
    {
        const int type = typeOf (s, slot), index = idIndex (id);
        if (type == Empty || index < 0 || ! belongs (type, def (index).id) || q < 0 || q >= numQuick) return false;
        const float now = getValue (s, slot, id);
        if (const int old = laneQuickTarget (s, slot, q); old >= 0) laneTree (s, slot, true, um).setProperty (juce::Identifier (def (old).id), getValue (s, slot, def (old).id), um);
        if (const int other = laneQuickOf (s, slot, index); other >= 0 && other != q)                 // (it was on another knob: that knob goes back to its type's target)
            laneTree (s, slot, true, um).removeProperty ("q" + juce::String (other + 1), um);
        laneTree (s, slot, true, um).setProperty ("q" + juce::String (q + 1), id, um);
        setParam (s, slotParam (slot, FQ1 + q), valueToQuick (index, now));
        return true;
    }

    // DRAWN lane envelopes: which 0 AMP (0..1, replaces the ADSR), 1 PITCH (-1..1 = +-24 st); an empty text = back to the ADSR / no pitch curve
    inline void setLaneEnv (juce::AudioProcessorValueTreeState& s, int slot, int which, const juce::String& shapeText, juce::UndoManager* um)
    {
        auto t = laneTree (s, slot, true, um);
        const juce::Identifier id (which == 0 ? "envAmp" : "envPitch");
        if (shapeText.isEmpty()) t.removeProperty (id, um); else t.setProperty (id, shapeText, um);
    }
    inline juce::String laneEnv (juce::AudioProcessorValueTreeState& s, int slot, int which)
    {
        auto t = laneTree (s, slot, false, nullptr);
        return t.isValid() ? t.getProperty (which == 0 ? "envAmp" : "envPitch").toString() : juce::String();
    }
    // the shape an editor shows: the drawn one, else AMP = the lane's ADSR as points / PITCH = flat (the lane panel's ENV tab, the ENVELOPES page)
    inline env::Shape laneEnvShape (juce::AudioProcessorValueTreeState& s, int slot, int which)
    {
        env::Shape sh;
        const auto txt = laneEnv (s, slot, which);
        if (txt.isNotEmpty() && env::Shape::fromString (txt, sh, which == 0 ? 0.f : -1.f, 1.f)) return sh;
        sh = env::Shape();
        if (which == 0)
        {
            auto raw = [&] (int field) { auto* a = s.getRawParameterValue (def (slotParam (slot, field)).id); return a != nullptr ? a->load() : 0.f; };
            const float len = juce::jmax (5.f, raw (FLength)), a = raw (FAttack), su = raw (FSustain);
            sh.n = 3; sh.p[0].t = 0.f; sh.p[0].v = a > 0.5f ? 0.f : 1.f; sh.p[1].t = juce::jlimit (0.001f, 0.9f, a / len); sh.p[1].v = 1.f; sh.p[2].t = 1.f; sh.p[2].v = su;
        }
        else { sh.n = 2; sh.p[0].t = 0.f; sh.p[0].v = 0.f; sh.p[1].t = 1.f; sh.p[1].v = 0.f; }
        return sh;
    }

    // ---- the effect PAGES on a lane (owner 2026-11-30): a free stage of DIST (16) / FILTER (8) / EQ (16) / COMP (4) placed at LANE k, switched on
    //      module 0 DIST 1 FILTER 2 EQ 3 COMP; -> the stage index (0-based), -1 = none free
    struct PageModule { const char* prefix; int count; int laneLoc1; const char* name; };
    inline const std::array<PageModule, 4>& pageModules()
    {
        static const std::array<PageModule, 4> m {{ { "dist", 16, 14, "DIST" }, { "flt", 8, 15, "FILTER" }, { "eq", 16, 15, "EQ" }, { "cmp", 4, 16, "COMP" } }};
        return m;
    }
    inline int addModuleToLane (juce::AudioProcessorValueTreeState& s, int module, int lane, juce::UndoManager*)
    {
        const auto& pm = pageModules()[(size_t) juce::jlimit (0, 3, module)];
        for (int n = 1; n <= pm.count; ++n)
        {
            const juce::String pre = juce::String (pm.prefix) + juce::String (n) + "_";
            const int on = idIndex (pre + "on"), loc = idIndex (pre + "location");
            if (on < 0 || loc < 0 || getParam (s, on) > 0.5f) continue;
            setParam (s, loc, (float) (pm.laneLoc1 + lane));
            setParam (s, on, 1.f);
            return n - 1;
        }
        return -1;
    }
    inline juce::String modulesOnLane (juce::AudioProcessorValueTreeState& s, int lane)            // e.g. "DIST 2, EQ 1"
    {
        juce::StringArray out;
        for (auto& pm : pageModules())
        {
            int c = 0;
            for (int n = 1; n <= pm.count; ++n)
            {
                const juce::String pre = juce::String (pm.prefix) + juce::String (n) + "_";
                if (getParam (s, idIndex (pre + "on")) > 0.5f && (int) std::lround (getParam (s, idIndex (pre + "location"))) == pm.laneLoc1 + lane) ++c;
            }
            if (c > 0) out.add (juce::String (pm.name) + " " + juce::String (c));
        }
        return out.joinIntoString (", ");
    }

    // ---- + ADD LANE by ROLE (owner 2026-11-29 "add lane musi mieć wszystkie opcje budowy kicka: punch, crunch, tok, click ..."):
    //      every lane type under the role it plays in the kick, plus ready starting points (a SINE as a sub / bass / body / punch hit, a NOISE as the "cz")
    struct LaneTemplate { const char* role; const char* label; int type; std::vector<std::pair<int, float>> core; std::vector<std::pair<const char*, float>> vals;
                         std::vector<std::array<float, 5>> fx {}; };   // fx = the FX rack from slot 1: { type, A, B, C, MIX } (LaneFx.h)
    inline const std::vector<LaneTemplate>& templates()
    {
        static const std::vector<LaneTemplate> t {
            { "PUNCH", "Punch hit (sine drop)", Sine, { { FLength, 70.f }, { FRelease, 10.f } }, { { "ls_start", 36.f }, { "ls_time", 12.f }, { "ls_harm", 0.4f } } },
            { "PUNCH", "Classic punch (EARLY)", ClassicPunch, {}, {} },
            { "PUNCH", "Raw punch", RawPunch, {}, {} },
            { "PUNCH", "Zaag punch", ZaagPunch, {}, {} },
            { "PUNCH", "Punch (classic generator)", PartPunch, {}, {} },
            { "PUNCH", "Sub punch", SubPunch, {}, {} },
            { "TOK", "Tok", Tok, {}, {} },
            { "CLICK", "Click", Click, {}, {} },
            { "CLICK", "Hard click (the \"T\")", Click, { { FLength, 12.f }, { FRelease, 3.f } }, { { "clk_type", 1.f }, { "clk_length", 8.f } } },
            { "CRACK", "Crack", Crack, {}, {} },
            { "CRUNCH", "Crunch (raw)", Crunch, {}, {} },
            { "CRUNCH", "CZ noise (dark, grainy)", Noise, { { FLength, 120.f }, { FRelease, 40.f } }, { { "lz_tone", 1500.f }, { "lz_grain", 0.3f } } },
            { "BODY", "Body (sine, an octave up)", Sine, { { FLength, 160.f }, { FRelease, 30.f } }, { { "ls_start", 12.f }, { "ls_time", 60.f } } },
            { "BODY", "Body (classic generator)", PartBody, {}, {} },
            { "TAIL", "Hardcore tail", Hardcore, {}, {} },
            { "TAIL", "Raw tail", RawTail, {}, {} },
            { "TAIL", "Zaag tail", ZaagTail, {}, {} },
            { "TAIL", "Experimental tail", ExpTail, {}, {} },
            { "TAIL", "PVC tail", PvcTail, {}, {} },
            { "TAIL", "Tail (classic generator)", PartTail, {}, {} },
            { "SUB", "Sub (clean sine)", Sine, { { FLength, 400.f }, { FAttack, 5.f } }, {} },
            { "SUB", "Sub (classic generator)", PartSub, {}, {} },
            { "BASS", "Bass under the tail (warm)", Sine, { { FStart, 60.f }, { FLength, 270.f }, { FAttack, 25.f }, { FLevel, -6.f } }, { { "ls_wave", 1.f }, { "ls_harm", 0.3f } } },
            { "REVERSE", "Reverse bass (RE4GE: one beat after the kick)", ReverseBass, {}, {} },
            { "REVERSE", "Reverse bass (later start, 38 %)", ReverseBass, {}, { { "rb_delay", 0.38f } } },
            { "REVERSE", "Reverse bass (clean: no warp, light drive)", ReverseBass, {}, { { "rb_warp_mode", 0.f }, { "rb_drive", 6.f }, { "rb_clip", 0.2f }, { "rb_bite", 3.f } } },
            { "SCREECH", "Screech", Screech, {}, {} },
            { "NOISE", "Noise", Noise, {}, {} },
            { "SAMPLE", "Samples + layers", Samples, {}, {} },
            { "FULL KICK", "Classic kick (the whole old kick)", ClassicKick, {}, {} },
            // OSC (owner 2026-12-04 "zwykly osc do lane, z niego wykrecic wszystko"): the engines as OSC + FX rack starting points
            { "OSC", "Osc (plain sine drop)", Osc, {}, {} },
            { "OSC", "Osc - HARDCORE (held tok, straight drop, 2 drives, clip)", Osc, { { FLength, 380.f }, { FRelease, 8.f }, { FAttack, 0.f }, { FLowCut, 30.f }, { FHighCut, 7000.f } },
              { { "lo_start", 64.f }, { "lo_time", 32.f }, { "lo_curve", 0.f }, { "lo_hold", 8.f }, { "lo_fm", 0.35f }, { "lo_fm_ratio", 12.f }, { "lo_fm_decay", 120.f },
                { "lo_noise", 0.15f }, { "lo_noise_hz", 2500.f }, { "lo_noise_decay", 25.f } },
              { { 1.f, 0.67f, 1.f, 0.2f, 1.f }, { 12.f, 0.6f, 0.6f, 0.f, 1.f }, { 2.f, 0.67f, 0.9f, 0.5f, 1.f }, { 9.f, 0.233f, 0.61f, 0.4f, 1.f }, { 6.f, 0.73f, 0.3f, 0.f, 1.f } } },
            { "OSC", "Osc - RAW (saw unison, drive, low-pass)", Osc, { { FLength, 400.f }, { FRelease, 10.f } },
              { { "lo_wave", 0.667f }, { "lo_start", 30.f }, { "lo_time", 50.f }, { "lo_voices", 1.f }, { "lo_detune", 14.f }, { "lo_sub", -8.f } },
              { { 1.f, 0.6f, 0.85f, 0.4f, 1.f }, { 6.f, 0.75f, 0.45f, 1.f, 1.f }, { 2.f, 0.5f, 0.95f, 0.5f, 1.f } } },
            { "OSC", "Osc - ZAAG (square, warp, fold)", Osc, { { FLength, 400.f }, { FRelease, 10.f } },
              { { "lo_wave", 1.f }, { "lo_pw", 0.35f }, { "lo_warp", 0.4f }, { "lo_start", 40.f }, { "lo_time", 45.f } },
              { { 4.f, 0.5f, 0.6f, 0.5f, 1.f }, { 2.f, 0.6f, 0.9f, 0.5f, 1.f } } },
            { "OSC", "Osc - SUB (clean, no drop)", Osc, { { FLength, 400.f }, { FAttack, 5.f } }, { { "lo_start", 0.f } } },
        };
        return t;
    }
    inline int addTemplate (juce::AudioProcessorValueTreeState& s, int index, juce::UndoManager* um)
    {
        if (index < 0 || index >= (int) templates().size()) return -1;
        const auto& t = templates()[(size_t) index];
        const int k = add (s, t.type, um);
        if (k < 0) return -1;
        for (auto& [f, v] : t.core) setParam (s, slotParam (k, f), v);
        for (auto& [id, v] : t.vals) setValue (s, k, id, v, um);
        for (size_t sl = 0; sl < t.fx.size() && sl < 6; ++sl) for (int f = 0; f < 5; ++f) setParam (s, fxParam (k, (int) sl) + f, t.fx[sl][(size_t) f]);
        laneTree (s, k, true, um).setProperty ("name", juce::String (t.label).toUpperCase(), um);
        return k;
    }

    // ---- CONVERT an old fixed-part kick into LANES (owner 2026-11-29 "stare presety przekonwertuj do lane mode"): every engine of the old kick
    //      becomes its own lane with its values (HARDCORE / RAW / ZAAG / EXP tail, CLASSIC / RAW / ZAAG punch, TOK, CLICK, SUB PUNCH, CRACK),
    //      the classic generators become PART lanes (PUNCH / BODY / TAIL / SUB (CLASSIC) - they keep their pages), SCREECH and the
    //      samples / layers their own lanes. Message thread; um = nullptr (a preset load) or the undo manager.
    inline void convertToLanes (juce::AudioProcessorValueTreeState& s, juce::UndoManager* um, bool partsOnly = false)   // partsOnly: the engines as PART lanes (1:1)
    {
        auto get = [&] (int id) { return getParam (s, id); };
        auto on = [&] (int id) { return get (id) > 0.5f; };
        auto idx = [&] (int id) { return (int) std::lround (get (id)); };
        const float kickMs = juce::jlimit (60.f, 2000.f, get (P::coreLength));
        const int te = idx (P::tailEngine), pm = idx (P::punchMode);
        const auto& pf = fge::dsp::front::profileFor (pm);
        clear (s, um);
        setParam (s, P::lanesOn, 1.f);
        auto lane = [&] (int type, float levelDb, std::initializer_list<std::pair<int, float>> extra = {}) -> int
        {
            const int k = add (s, type, um);
            if (k < 0) return -1;
            setParam (s, slotParam (k, FLength), kickMs); setParam (s, slotParam (k, FRelease), 5.f); setParam (s, slotParam (k, FAttack), 0.f);
            setParam (s, slotParam (k, FLevel), juce::jlimit (-60.f, 12.f, levelDb));
            for (int i = 0; i < P::count; ++i)                                                  // the engine's own values, as they are now
                if (belongs (type, def (i).id) && std::abs (get (i) - def (i).def) > 1.0e-6f) setValue (s, k, def (i).id, get (i), um);
            for (auto& [id, v] : extra) setValue (s, k, def (id).id, v, um);
            return k;
        };
        auto mixDb = [&] (int part) { static const int fad[4] { P::mixPunchLvl, P::mixBodyLvl, P::mixTailLvl, P::mixSubLvl }, lvl[4] { P::punchLevel, P::bodyLevel, P::tailLevel, P::subLevel };
                                      return get (fad[part]) + get (lvl[part]); };          // (the old CORE MIXER: generator LEVEL x fader)
        const bool engineTail = te == 5 || te == 3 || te == 2 || te == 4;
        // the PUNCH
        if (partsOnly && pm >= 4) lane (PartPunch, 0.f);                                      // (the engine punch with its crack / coupling, exactly)
        else if (pm == 5) lane (ClassicPunch, mixDb (0));
        else if (pm == 6) { lane (RawPunch, mixDb (0)); if (on (P::ckOn) && get (P::ckLevel) > -59.9f) lane (Crack, get (P::ckLevel)); }
        else if (pm == 4) lane (ZaagPunch, mixDb (0));
        else if (get (P::punchLevel) > -59.9f && ! (te == 5)) lane (PartPunch, 0.f);
        // BODY / SUB (the classic generators)
        if (get (P::bodyLevel) > -59.9f && te != 5) lane (PartBody, 0.f);
        if (get (P::subLevel) > -59.9f && te != 5) lane (PartSub, 0.f);
        // the TAIL
        if (partsOnly && te != 0) lane (PartTail, 0.f);                                       // (the engine tail with its send / rise / group FX, exactly)
        else if (te == 5) lane (Hardcore, mixDb (2));
        else if (te == 3) lane (RawTail, mixDb (2));
        else if (te == 2) lane (ZaagTail, mixDb (2));
        else if (te == 4) lane (ExpTail, mixDb (2));
        else if (get (P::tailLevel) > -59.9f) lane (PartTail, 0.f);                            // (CLASSIC / PVC: the PVC tail needs the classic BODY bus)
        // the FRONT (AUTO = on when the style wanted it and the punch type takes the global layers)
        auto frontOn = [&] (int mode, int autoOn, bool wants) { const int m = idx (mode); return m == 1 || (m == 0 && on (autoOn) && wants); };
        if (frontOn (P::tkMode, P::tkAuto, true) && get (P::tkLevel) > -59.9f) lane (Tok, get (P::tkLevel));
        if (frontOn (P::clkMode, P::clkAuto, pf.globalInAuto) && get (P::clkLevel) > -59.9f)
            lane (Click, get (P::clkLevel) + pf.clickDb, { { P::clkLength, get (P::clkLength) * pf.clickLenMul }, { P::clkTone, juce::jlimit (0.f, 1.f, get (P::clkTone) + pf.clickTone) },
                                                          { P::clkDrive, juce::jlimit (0.f, 1.f, get (P::clkDrive) + pf.clickDrive) } });
        if (frontOn (P::spkMode, P::spkAuto, pf.subInAuto) && get (P::spkLevel) > -59.9f)
            if (const int k = lane (SubPunch, get (P::spkLevel) + pf.subDb, { { P::spkLength, get (P::spkLength) * pf.subLenMul }, { P::spkDrive, juce::jlimit (0.f, 1.f, get (P::spkDrive) + pf.subDrive) },
                                                                               { P::spkTone, juce::jlimit (0.f, 1.f, get (P::spkTone) + pf.subTone) } }); k >= 0)
                setParam (s, slotParam (k, FStart), get (P::spkDelay));
        // SCREECH, the SAMPLES / LAYERS
        if (on (P::scrOn)) lane (Screech, 0.f);
        bool layers = false;
        for (int n = 0; n < 8; ++n) layers |= on (idIndex ("layer" + juce::String (n + 1) + "_on")) || on (idIndex ("smp" + juce::String (n + 1) + "_on"));
        if (layers) lane (Samples, 0.f);
        juce::ignoreUnused (engineTail);
    }

    // the state -> the audio side's sparse values (the version changes with every rebuild)
    inline void toData (const juce::ValueTree& lanesTree, Data& out, uint32_t version)
    {
        for (auto& sd : out.slot) { sd.n = 0; sd.version = version; sd.qOv.fill (-1); sd.hasAmp = sd.hasPitch = false; }
        if (! lanesTree.isValid()) return;
        for (auto c : lanesTree)
        {
            if (! c.hasType (laneTag)) continue;
            const int k = (int) c.getProperty ("slot", -1);
            if (k < 0 || k >= numSlots) continue;
            auto& sd = out.slot[(size_t) k];
            for (int i = 0; i < c.getNumProperties() && sd.n < (int) sd.v.size(); ++i)
            {
                const auto nm = c.getPropertyName (i).toString();
                if (nm == "slot" || nm == "name" || nm == "colour") continue;
                if (nm == "envAmp")   { sd.hasAmp = env::Shape::fromString (c.getProperty (c.getPropertyName (i)).toString(), sd.amp, 0.f, 1.f); continue; }
                if (nm == "envPitch") { sd.hasPitch = env::Shape::fromString (c.getProperty (c.getPropertyName (i)).toString(), sd.pitch, -1.f, 1.f); continue; }
                if (nm.length() == 2 && nm[0] == 'q' && juce::CharacterFunctions::isDigit (nm[1]))      // ASSIGN TO KNOB
                { const int q = nm.substring (1).getIntValue() - 1; if (q >= 0 && q < numQuick) sd.qOv[(size_t) q] = idIndex (c.getProperty (c.getPropertyName (i)).toString()); continue; }
                if (const int index = idIndex (nm); index >= 0) sd.v[(size_t) sd.n++] = { index, (float) c.getProperty (c.getPropertyName (i)) };
            }
        }
    }
}
