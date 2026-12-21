#pragma once
// =====================================================================
//  4GE v1.0 - CONTROL LANES / RISE (spec V2 4 "CONTROL LANE" + 13 "RISE SYSTEM", FourGE/CONTROL_LANES.md). Message thread only.
//  A lane of kind CONTROL makes no sound: its time window (START / LENGTH / SYNC FREE / BPM / NOTE / LANE) + CURVE + END give a value
//  0 -> 1 after each kick (DSP/Mod/Lfo.h controlValue) that moves its TARGETS - knobs of other lanes / KICK PROCESSING - from their own
//  setting towards MAX (or MIN with INVERT) by AMOUNT, exactly like a macro. The targets live in the state child
//  CTRLS { ASSIGN lane target min max amount invert on } (min / max = real values). Every change goes through the UndoManager.
//  A missing target is skipped, never redirected. A control lane never moves its own knobs.
// =====================================================================
#include "Macros.h"

namespace g4::controls
{
    using APVTS = juce::AudioProcessorValueTreeState;
    inline const juce::Identifier tCtrls { "CTRLS" };
    using macros::tAssign;

    inline bool isControl (const APVTS& s, int slot) { return slot >= 0 && slot < lane::numSlots && patch::kindOf (s, slot) == lane::Control; }
    inline std::vector<int> controlLanes (APVTS& s) { std::vector<int> r; for (int k : patch::ordered (s)) if (isControl (s, k)) r.push_back (k); return r; }
    // a knob a control lane can move: what a macro can move, but never one of the control lane's own knobs
    inline bool assignable (int slot, int index) { return macros::assignable (index) && ! juce::String (def (index).id).startsWith (macros::slotPrefix (slot)); }

    inline juce::ValueTree tree (APVTS& s, juce::UndoManager* um, bool create)
    {
        auto t = s.state.getChildWithName (tCtrls);
        if (! t.isValid() && create) { t = juce::ValueTree (tCtrls); s.state.appendChild (t, um); }
        return t;
    }
    inline std::vector<juce::ValueTree> assigns (APVTS& s, int slot = -1)         // -1 = all
    {
        std::vector<juce::ValueTree> r;
        for (auto c : tree (s, nullptr, false)) if (c.hasType (tAssign) && (slot < 0 || (int) c.getProperty ("lane", -1) == slot)) r.push_back (c);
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
    inline juce::ValueTree find (APVTS& s, int slot, int index)
    {
        for (auto& a : forTarget (s, index)) if ((int) a.getProperty ("lane", -1) == slot) return a;
        return {};
    }
    inline juce::ValueTree add (APVTS& s, int slot, int index, juce::UndoManager* um)
    {
        if (! isControl (s, slot) || ! assignable (slot, index)) return {};
        if (auto e = find (s, slot, index); e.isValid()) return e;                      // (one row per lane + knob)
        auto a = macros::makeAssign (s, 0, index);
        a.removeProperty ("macro", nullptr); a.removeProperty ("curve", nullptr);
        a.setProperty ("lane", slot, nullptr);
        tree (s, um, true).appendChild (a, um);
        return a;
    }
    inline void remove (APVTS& s, const juce::ValueTree& a, juce::UndoManager* um) { auto t = tree (s, um, false); if (t.isValid()) t.removeChild (a, um); }
    inline void clearAll (APVTS& s, juce::UndoManager* um) { auto t = tree (s, um, false); if (t.isValid()) t.removeAllChildren (um); }

    // lane slots: deleting a lane removes its targets (as the control lane) and the rows that move its knobs; duplicating copies both
    inline void removeSlot (APVTS& s, int slot, juce::UndoManager* um)
    {
        auto t = tree (s, um, false); if (! t.isValid()) return;
        for (int i = t.getNumChildren(); --i >= 0;)
        {
            const auto c = t.getChild (i);
            if ((int) c.getProperty ("lane", -1) == slot || c["target"].toString().startsWith (macros::slotPrefix (slot))) t.removeChild (i, um);
        }
    }
    inline void copySlot (APVTS& s, int from, int to, juce::UndoManager* um)
    {
        std::vector<juce::ValueTree> add;
        for (auto c : tree (s, nullptr, false))
        {
            if (! c.hasType (tAssign)) continue;
            if ((int) c.getProperty ("lane", -1) == from) { auto x = c.createCopy(); x.setProperty ("lane", to, nullptr); add.push_back (x); }
            else if (c["target"].toString().startsWith (macros::slotPrefix (from)))
            {
                auto x = c.createCopy(); x.setProperty ("target", macros::slotPrefix (to) + c["target"].toString().substring (macros::slotPrefix (from).length()), nullptr);
                add.push_back (x);
            }
        }
        for (auto& x : add) tree (s, um, true).appendChild (x, um);
    }

    // CTRLS -> the audio thread's set (valid, enabled rows; the DSP checks that the lane IS a control lane now - undo order never matters)
    inline void appendTo (dsp::mod::ModSet& set, APVTS& s, int onlyTarget = -1)
    {
        std::array<bool, lane::numSlots> used {};
        for (auto c : onlyTarget >= 0 ? forTarget (s, onlyTarget) : assigns (s))
        {
            const int k = (int) c.getProperty ("lane", -1), idx = macros::indexOf (c["target"].toString());
            if (k < 0 || k >= lane::numSlots || ! assignable (k, idx) || ! (bool) c.getProperty ("on", true)) continue;
            auto* prm = dynamic_cast<juce::RangedAudioParameter*> (s.getParameter (def (idx).id));
            if (prm == nullptr) continue;
            dsp::mod::MacroAssign a;
            a.macro = k; a.target = idx; a.range = prm->getNormalisableRange();
            auto nrm = [&] (float v) { return a.range.convertTo0to1 (juce::jlimit (a.range.start, a.range.end, v)); };
            a.nMin = nrm ((float) c.getProperty ("min", a.range.start)); a.nMax = nrm ((float) c.getProperty ("max", a.range.end));
            a.amount = juce::jlimit (0.f, 1.f, (float) c.getProperty ("amount", 1.f));
            a.invert = (bool) c.getProperty ("invert", false);
            set.ctrls.push_back (a);
            used[(size_t) k] = true;
        }
        std::stable_sort (set.ctrls.begin(), set.ctrls.end(), [] (auto& x, auto& y) { return x.target < y.target; });
        for (int k = 0; k < lane::numSlots; ++k) if (used[(size_t) k]) set.ctrlSlots.push_back (k);
    }

    // what the GUI shows on the knob: the control lanes that move it
    inline juce::StringArray namesFor (APVTS& s, int index)
    {
        juce::StringArray r;
        for (auto& a : forTarget (s, index)) { const int k = (int) a.getProperty ("lane", -1); if (isControl (s, k)) r.add (patch::name (s, k)); }
        return r;
    }
}
