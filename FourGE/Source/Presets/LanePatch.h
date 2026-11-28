#pragma once
// =====================================================================
//  4GE LANES (LANES_REWORK.md 1 / 11 / 12 / 17): the KICK PATCH in the plugin state - message thread only (never the audio thread).
//    the slot's own knobs (TYPE / START / LENGTH / LEVEL / PAN / ADSR / PITCH / chain / GROUP / 8 QUICK) = automatable parameters ln<k>_*
//    the lane's engine values (its type's registry parameters, e.g. hc_*) = properties of state child LANES / LANE (slot = k)
//  ADD (a free slot, the type's defaults), DUPLICATE (a free slot, an exact copy), DELETE, CLEAR (INIT = an empty patch),
//  setValue / getValue by registry ID (a QUICK target goes to its knob, everything else to the stored values), toData() -> the audio side.
// =====================================================================
#include "../Lanes/LaneTypes.h"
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
    inline int quickOf (int type, int index) { for (int q = 0; q < numQuick; ++q) if (quickTarget (type, q) == index) return q; return -1; }

    // the slot's knobs back to the registry defaults + its stored values gone
    inline void resetSlot (juce::AudioProcessorValueTreeState& s, int slot, juce::UndoManager* um)
    {
        for (int f = 0; f < NumFields; ++f) setParam (s, slotParam (slot, f), def (slotParam (slot, f)).def);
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
        auto src = laneTree (s, from, false, um);
        auto dst = laneTree (s, k, true, um);
        if (src.isValid())
            for (int i = 0; i < src.getNumProperties(); ++i)
                if (const auto nm = src.getPropertyName (i); nm.toString() != "slot") dst.setProperty (nm, src.getProperty (nm), um);
        dst.setProperty ("name", src.getProperty ("name", lanes::type (typeOf (s, k)).name).toString() + " 2", um);
        return k;
    }
    inline void remove (juce::AudioProcessorValueTreeState& s, int slot, juce::UndoManager* um) { resetSlot (s, slot, um); }
    inline void clear (juce::AudioProcessorValueTreeState& s, juce::UndoManager* um) { for (int k = 0; k < numSlots; ++k) resetSlot (s, k, um); }

    // an engine value of the lane by registry ID (e.g. "hc_drop"): the QUICK knob when it is one, else the stored value
    inline bool setValue (juce::AudioProcessorValueTreeState& s, int slot, const juce::String& id, float v, juce::UndoManager* um)
    {
        const int type = typeOf (s, slot), index = idIndex (id);
        if (type == Empty || index < 0 || ! belongs (type, def (index).id)) return false;
        v = clampTo (index, v);                                                           // (like the parameter itself)
        if (const int q = quickOf (type, index); q >= 0) setParam (s, slotParam (slot, FQ1 + q), valueToQuick (index, v));
        else laneTree (s, slot, true, um).setProperty (juce::Identifier (id), v, um);
        return true;
    }
    inline float getValue (juce::AudioProcessorValueTreeState& s, int slot, const juce::String& id)
    {
        const int type = typeOf (s, slot), index = idIndex (id);
        if (index < 0) return 0.f;
        if (const int q = quickOf (type, index); q >= 0) return quickToValue (index, getParam (s, slotParam (slot, FQ1 + q)));
        if (auto t = laneTree (s, slot, false, nullptr); t.isValid() && t.hasProperty (juce::Identifier (id))) return (float) t.getProperty (juce::Identifier (id));
        return def (index).def;
    }

    // the state -> the audio side's sparse values (the version changes with every rebuild)
    inline void toData (const juce::ValueTree& lanesTree, Data& out, uint32_t version)
    {
        for (auto& sd : out.slot) { sd.n = 0; sd.version = version; }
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
                if (nm == "slot" || nm == "name") continue;
                if (const int index = idIndex (nm); index >= 0) sd.v[(size_t) sd.n++] = { index, (float) c.getProperty (c.getPropertyName (i)) };
            }
        }
    }
}
