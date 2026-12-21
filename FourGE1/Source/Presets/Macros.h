#pragma once
// =====================================================================
//  4GE v1.0 - the MACRO SYSTEM state (owner spec FourGE/MACRO_SYSTEM.md). Message thread only; no DSP, no GUI.
//  The 8 macro VALUES are plug-in parameters macro_1 .. macro_8 (automation / MIDI, IDs never change). Everything else lives in
//  the state child  MACROS { MACRO index name bipolar on ... ; ASSIGN macro target min max amount invert curve on ... }
//  (min / max = real values of the target knob). Every change goes through the UndoManager (the caller starts the undo step).
//  appendTo(): MACROS -> the audio thread's ModSet (only valid, enabled assignments; a missing target is skipped, never redirected).
// =====================================================================
#include "Patch.h"
#include "../DSP/Mod/Lfo.h"
#include <juce_data_structures/juce_data_structures.h>
#include <unordered_map>

namespace g4::macros
{
    using APVTS = juce::AudioProcessorValueTreeState;
    inline const juce::Identifier tMacros { "MACROS" }, tMacro { "MACRO" }, tAssign { "ASSIGN" };
    inline constexpr int count = macro::count;
    inline const juce::StringArray& defaultNames() { static const juce::StringArray a { "PUNCH", "BODY", "TAIL", "GRIT", "SCREAM", "MOVEMENT", "DENSITY", "SPACE" }; return a; }
    inline const juce::StringArray& curveNames() { static const juce::StringArray a { "LINEAR", "EXPONENTIAL", "LOGARITHMIC", "S-CURVE" }; return a; }

    inline int indexOf (const juce::String& id)
    {
        static const std::unordered_map<std::string, int> m = [] { std::unordered_map<std::string, int> r; for (int i = 0; i < P::count; ++i) r[def (i).id] = i; return r; }();
        const auto it = m.find (id.toStdString());
        return it == m.end() ? -1 : it->second;
    }
    // a knob a macro can move: FLOAT parameters (switches / lists are never interpolated), not the macros themselves, not BPM
    inline bool assignable (int index)
    {
        return index >= 0 && index < P::count && def (index).kind == Kind::Float && index != P::tempoLocal && ! (index >= P::macro1 && index <= P::macro8);
    }

    inline juce::ValueTree tree (APVTS& s, juce::UndoManager* um, bool create)
    {
        auto t = s.state.getChildWithName (tMacros);
        if (! t.isValid() && create) { t = juce::ValueTree (tMacros); s.state.appendChild (t, um); }
        return t;
    }
    inline juce::ValueTree macroNode (APVTS& s, int m, juce::UndoManager* um, bool create)
    {
        auto t = tree (s, um, create);
        if (! t.isValid()) return {};
        for (auto c : t) if (c.hasType (tMacro) && (int) c.getProperty ("index", -1) == m) return c;
        if (! create) return {};
        juce::ValueTree c (tMacro); c.setProperty ("index", m, nullptr);
        t.appendChild (c, um);
        return c;
    }
    inline juce::String name (APVTS& s, int m)
    {
        const auto n = macroNode (s, m, nullptr, false);
        const auto v = n.isValid() ? n.getProperty ("name").toString() : juce::String();
        return v.isNotEmpty() ? v : defaultNames()[m];
    }
    inline void setName (APVTS& s, int m, const juce::String& n, juce::UndoManager* um) { macroNode (s, m, um, true).setProperty ("name", n.trim().toUpperCase().substring (0, 16), um); }
    inline bool bipolar (APVTS& s, int m) { const auto n = macroNode (s, m, nullptr, false); return n.isValid() && (bool) n.getProperty ("bipolar", false); }
    inline bool enabled (APVTS& s, int m) { const auto n = macroNode (s, m, nullptr, false); return ! n.isValid() || (bool) n.getProperty ("on", true); }
    inline void setEnabled (APVTS& s, int m, bool on, juce::UndoManager* um) { macroNode (s, m, um, true).setProperty ("on", on, um); }
    // BIPOLAR: the neutral point moves to 50 % - the macro knob goes there, so switching never changes the sound
    inline void setBipolar (APVTS& s, int m, bool b, juce::UndoManager* um)
    {
        macroNode (s, m, um, true).setProperty ("bipolar", b, um);
        if (auto* p = s.getParameter (def (macro::param (m)).id)) p->setValueNotifyingHost (b ? 0.5f : 0.f);
    }
    inline float neutral (APVTS& s, int m) { return bipolar (s, m) ? 0.5f : 0.f; }

    // ---- assignments
    inline juce::ValueTree makeAssign (APVTS& s, int m, int index)
    {
        juce::ValueTree a (tAssign);
        const auto& d = def (index);
        juce::ignoreUnused (s);
        a.setProperty ("macro", m, nullptr); a.setProperty ("target", juce::String (d.id), nullptr);
        a.setProperty ("min", d.min, nullptr); a.setProperty ("max", d.max, nullptr);
        a.setProperty ("amount", 1.f, nullptr); a.setProperty ("invert", false, nullptr);
        a.setProperty ("curve", 0, nullptr); a.setProperty ("on", true, nullptr);
        return a;
    }
    inline void resetAssign (juce::ValueTree a, juce::UndoManager* um)
    {
        const int idx = indexOf (a["target"].toString());
        if (idx < 0) return;
        a.setProperty ("min", def (idx).min, um); a.setProperty ("max", def (idx).max, um);
        a.setProperty ("amount", 1.f, um); a.setProperty ("invert", false, um); a.setProperty ("curve", 0, um); a.setProperty ("on", true, um);
    }
    inline std::vector<juce::ValueTree> assigns (APVTS& s, int m = -1)              // -1 = all
    {
        std::vector<juce::ValueTree> r;
        for (auto c : tree (s, nullptr, false)) if (c.hasType (tAssign) && (m < 0 || (int) c.getProperty ("macro", -1) == m)) r.push_back (c);
        return r;
    }
    inline std::vector<juce::ValueTree> forTarget (APVTS& s, int index)
    {
        std::vector<juce::ValueTree> r;
        if (index < 0) return r;
        const juce::String id (def (index).id);
        for (auto c : tree (s, nullptr, false)) if (c.hasType (tAssign) && c["target"].toString() == id) r.push_back (c);
        return r;
    }
    inline juce::ValueTree find (APVTS& s, int m, int index)
    {
        for (auto& a : forTarget (s, index)) if ((int) a.getProperty ("macro", -1) == m) return a;
        return {};
    }
    inline int numAssigns (APVTS& s, int m) { return (int) assigns (s, m).size(); }
    inline juce::ValueTree add (APVTS& s, int m, int index, juce::UndoManager* um)
    {
        if (! assignable (index) || m < 0 || m >= count) return {};
        if (auto e = find (s, m, index); e.isValid()) return e;                       // (one row per macro + knob)
        auto a = makeAssign (s, m, index);
        tree (s, um, true).appendChild (a, um);
        return a;
    }
    inline void remove (APVTS& s, const juce::ValueTree& a, juce::UndoManager* um) { auto t = tree (s, um, false); if (t.isValid()) t.removeChild (a, um); }
    inline void clearAssigns (APVTS& s, juce::UndoManager* um)
    {
        auto t = tree (s, um, false); if (! t.isValid()) return;
        for (int i = t.getNumChildren(); --i >= 0;) if (t.getChild (i).hasType (tAssign)) t.removeChild (i, um);
    }
    // everything back to the start: no assignments, default names, unipolar, on, the knobs at 0
    inline void clearAll (APVTS& s, juce::UndoManager* um)
    {
        auto t = tree (s, um, false); if (t.isValid()) t.removeAllChildren (um);
        for (int m = 0; m < count; ++m) if (auto* p = s.getParameter (def (macro::param (m)).id)) p->setValueNotifyingHost (0.f);
    }

    // lane slots: assignments on "l<n>_..." knobs go with the lane (delete / duplicate)
    inline juce::String slotPrefix (int slot) { return "l" + juce::String (slot + 1) + "_"; }
    inline void removeSlot (APVTS& s, int slot, juce::UndoManager* um)
    {
        auto t = tree (s, um, false); if (! t.isValid()) return;
        for (int i = t.getNumChildren(); --i >= 0;)
            if (t.getChild (i).hasType (tAssign) && t.getChild (i)["target"].toString().startsWith (slotPrefix (slot))) t.removeChild (i, um);
    }
    inline void copySlot (APVTS& s, int from, int to, juce::UndoManager* um)
    {
        std::vector<juce::ValueTree> add;
        for (auto c : tree (s, nullptr, false))
            if (c.hasType (tAssign) && c["target"].toString().startsWith (slotPrefix (from)))
            {
                auto x = c.createCopy(); x.setProperty ("target", slotPrefix (to) + c["target"].toString().substring (slotPrefix (from).length()), nullptr);
                add.push_back (x);
            }
        for (auto& x : add) tree (s, um, true).appendChild (x, um);
    }

    // ---- what the editor shows: WHERE (lane name / KICK / MASTER), MODULE, PARAMETER
    struct Where { juce::String lane, module, param; int slot = -1; };
    inline Where describe (APVTS& s, int index)
    {
        Where w;
        if (index < 0) return w;
        const juce::String id (def (index).id), nm (def (index).name);
        if (id.startsWith ("l") && id.containsChar ('_') && id.substring (1, id.indexOfChar ('_')).containsOnly ("0123456789"))
        {
            w.slot = id.substring (1, id.indexOfChar ('_')).getIntValue() - 1;
            w.lane = patch::name (s, w.slot);
            const auto f = id.fromFirstOccurrenceOf ("_", false, false);
            w.module = f.startsWith ("ds_") ? "DISTORTION " + f.substring (4, 5) : f.startsWith ("peq") ? "EQ" : f.startsWith ("cl_") ? "CLIP"
                     : f.startsWith ("pitch") || f == "tune" || f == "fine" ? "PITCH"
                     : (f == "level" || f == "pan" || f == "attack" || f == "hold" || f == "decay" || f == "sustain" || f == "release") ? "AMP"
                     : (f == "start" || f == "length" || f.startsWith ("sync")) ? "TIME" : f == "send" ? "SPACE" : f == "width" ? "STEREO" : f.startsWith ("ctl_") ? "CONTROL" : "SOURCE";
            w.param = nm.fromFirstOccurrenceOf (" ", false, false).fromFirstOccurrenceOf (" ", false, false);
            if (w.module.startsWith ("DISTORTION")) w.param = w.param.fromFirstOccurrenceOf ("Dist ", false, false).fromFirstOccurrenceOf (" ", false, false);
            w.param = w.param.toUpperCase();
            return w;
        }
        w.lane = id.startsWith ("master") ? "MASTER" : "KICK";
        w.module = id.startsWith ("kd_") ? "DISTORTION " + id.substring (4, 5) : id.startsWith ("kp_eq") ? "EQ" : id.startsWith ("kp_sat") ? "SATURATION"
                 : id.startsWith ("kp_cl") ? "CLIPPER" : id.startsWith ("ks_") ? "SATURATION" : id.startsWith ("sp_") ? "SPACE" : "OUTPUT";
        w.param = (id.startsWith ("kd_") ? nm.fromFirstOccurrenceOf ("Kick Dist ", false, false).fromFirstOccurrenceOf (" ", false, false)
                                         : id.startsWith ("ks_") ? nm.fromFirstOccurrenceOf ("Saturation ", false, false)
                                         : id.startsWith ("sp_") ? nm.fromFirstOccurrenceOf ("Space ", false, false)
                                         : nm.fromFirstOccurrenceOf ("Kick ", false, false)).toUpperCase();
        if (w.param.isEmpty()) w.param = nm.toUpperCase();
        return w;
    }

    // ---- MACROS -> the audio thread's set (appended to the LFO set built in Mods.h)
    inline void appendTo (dsp::mod::ModSet& set, APVTS& s, int onlyTarget = -1)
    {
        set.macroParam0 = P::macro1;
        for (int m = 0; m < count; ++m) set.bipolar[(size_t) m] = bipolar (s, m);
        for (auto c : onlyTarget >= 0 ? forTarget (s, onlyTarget) : assigns (s))
        {
            const int m = (int) c.getProperty ("macro", -1), idx = indexOf (c["target"].toString());
            if (m < 0 || m >= count || ! assignable (idx) || ! (bool) c.getProperty ("on", true) || ! enabled (s, m)) continue;
            auto* prm = dynamic_cast<juce::RangedAudioParameter*> (s.getParameter (def (idx).id));
            if (prm == nullptr) continue;
            dsp::mod::MacroAssign a;
            a.macro = m; a.target = idx; a.range = prm->getNormalisableRange();
            auto nrm = [&] (float v) { return a.range.convertTo0to1 (juce::jlimit (a.range.start, a.range.end, v)); };
            a.nMin = nrm ((float) c.getProperty ("min", a.range.start)); a.nMax = nrm ((float) c.getProperty ("max", a.range.end));
            a.amount = juce::jlimit (0.f, 1.f, (float) c.getProperty ("amount", 1.f));
            a.invert = (bool) c.getProperty ("invert", false);
            a.curve = juce::jlimit (0, 3, (int) c.getProperty ("curve", 0));
            set.macros.push_back (a);
        }
        std::stable_sort (set.macros.begin(), set.macros.end(), [] (auto& x, auto& y) { return x.target < y.target; });
    }

    // the knob's value with the macros applied (no smoothing, no LFOs) - the GUI's "effective value" mark
    inline float effective (APVTS& s, int index)
    {
        auto* prm = dynamic_cast<juce::RangedAudioParameter*> (s.getParameter (def (index).id));
        if (prm == nullptr) return 0.f;
        const float base = prm->convertFrom0to1 (prm->getValue());
        dsp::mod::ModSet set; appendTo (set, s, index);
        if (set.macros.empty()) return base;
        Frame f; f[index] = base; Frame out = f;
        std::array<float, count> mv {};
        for (int m = 0; m < count; ++m) mv[(size_t) m] = patch::getParam (s, macro::param (m));
        set.applyMacros (f, mv, out);
        return out[index];
    }

    // NEW KICK's starting map (owner spec 9: the names are ideas, the preset decides) - TOK, PUNCH, TAIL, SUB, CRACK = lanes[0..4]
    inline void newKickDefaults (APVTS& s, const std::vector<int>& lanes, juce::UndoManager* um)
    {
        if (lanes.size() < 5) return;
        const int tok = lanes[0], punch = lanes[1], tail = lanes[2], sub = lanes[3], crack = lanes[4];
        auto as = [&] (int m, int index, float mn, float mx, int curve = dsp::mod::McLinear)
        {
            auto a = add (s, m, index, um);
            if (! a.isValid()) return;
            a.setProperty ("min", mn, um); a.setProperty ("max", mx, um); a.setProperty ("curve", curve, um);
        };
        using namespace lane;
        as (0, param (punch, Level), -60.f, 0.f);  as (0, param (tok, Level), -60.f, -8.f);  as (0, param (crack, Level), -60.f, -12.f);   // PUNCH
        as (1, param (punch, Decay), 1.f, 160.f);  as (1, param (tail, Level), -60.f, -8.f);                                                 // BODY
        as (2, param (tail, Decay), 1.f, 400.f);   as (2, param (tail, Sustain), 0.f, 1.f);                                                  // TAIL
        as (3, dist::stage (tail, 0, dist::SDrive), 0.f, 30.f, dsp::mod::McExp); as (3, dist::stage (crack, 0, dist::SDrive), 0.f, 36.f);   // GRIT
        as (4, dist::stage (tail, 0, dist::SBias), -1.f, 0.6f);  as (4, dist::stage (tail, 0, dist::SChar), 0.f, 0.f);                      // SCREAM
        as (5, param (punch, PTime), 1.f, 80.f);   as (5, param (tail, PTime), 1.f, 220.f);                                                  // MOVEMENT
        as (6, param (sub, Level), -60.f, -8.f);   as (6, param (tok, Level), -60.f, -10.f);                                                 // DENSITY
        as (7, P::spMix, 0.f, 0.45f); as (7, P::spDecay, 50.f, 1600.f); as (7, lane::sp (crack, lane::Width), 0.f, 1.f); as (7, lane::sp (tail, lane::Width), 0.f, 0.5f);   // SPACE
    }
}
