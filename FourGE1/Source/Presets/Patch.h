#pragma once
// =====================================================================
//  4GE v1.0 - PRESET ENGINE part 1: the PATCH = the 32 lane slots (spec V2 3.1). Message thread only (never the audio thread).
//  A lane = its slot's parameters (automatable, stable IDs) + a LANE node in the state child LANES (name, colour, display order).
//  ADD takes the first EMPTY slot, DELETE resets the slot to its defaults (EMPTY), DUPLICATE copies every parameter of the slot
//  (+ name / colour) into a free slot, MOVE changes only the display ORDER - a lane never changes its slot, so FL automation
//  never shifts (owner 2026-12-20). Every action = one undo step (the caller starts the transaction).
// =====================================================================
#include "../Core/Params.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <vector>

namespace g4::patch
{
    using APVTS = juce::AudioProcessorValueTreeState;

    // a parameter change that is part of the open undo step: APVTS copies values into its tree only later (on a timer), so the tree's
    // PARAM node is written here too, with the undo manager (LESSONS "APVTS + UNDO: many parameter changes as ONE undo step")
    inline void setParam (APVTS& s, int index, float value, juce::UndoManager* um = nullptr)
    {
        auto* p = s.getParameter (def (index).id);
        if (p == nullptr) return;
        p->setValueNotifyingHost (p->convertTo0to1 (value));
        if (um != nullptr) if (auto n = s.state.getChildWithProperty ("id", juce::String (def (index).id)); n.isValid()) n.setProperty ("value", s.getRawParameterValue (def (index).id)->load(), um);
    }
    // before an undo step: the tree = the parameters as they are now (without undo), so "undo" returns exactly here
    inline void syncTree (APVTS& s)
    {
        for (int i = 0; i < P::count; ++i)
            if (auto n = s.state.getChildWithProperty ("id", juce::String (def (i).id)); n.isValid()) n.setProperty ("value", s.getRawParameterValue (def (i).id)->load(), nullptr);
    }
    inline float getParam (const APVTS& s, int index)
    {
        if (auto* p = s.getRawParameterValue (def (index).id)) return p->load();
        return def (index).def;
    }
    inline int kindOf (const APVTS& s, int slot) { return (int) std::lround (getParam (s, lane::param (slot, lane::FKind))); }
    inline bool used (const APVTS& s, int slot) { return kindOf (s, slot) != lane::Empty; }

    inline juce::ValueTree lanesTree (APVTS& s, juce::UndoManager* um)
    {
        auto t = s.state.getChildWithName ("LANES");
        if (! t.isValid()) { t = juce::ValueTree ("LANES"); s.state.appendChild (t, um); }
        return t;
    }
    inline juce::ValueTree laneNode (APVTS& s, int slot, bool create, juce::UndoManager* um)
    {
        auto t = lanesTree (s, um);
        for (auto c : t) if ((int) c.getProperty ("slot", -1) == slot) return c;
        if (! create) return {};
        juce::ValueTree c ("LANE"); c.setProperty ("slot", slot, nullptr);
        int maxOrder = -1; for (auto o : t) maxOrder = juce::jmax (maxOrder, (int) o.getProperty ("order", 0));
        c.setProperty ("order", maxOrder + 1, nullptr);
        t.appendChild (c, um);
        return c;
    }

    inline juce::String name (APVTS& s, int slot)
    {
        const auto n = laneNode (s, slot, false, nullptr);
        return n.isValid() && n.getProperty ("name").toString().isNotEmpty() ? n.getProperty ("name").toString() : "LANE " + juce::String (slot + 1);
    }
    inline void rename (APVTS& s, int slot, const juce::String& n, juce::UndoManager* um)
    {
        if (! used (s, slot)) return;
        laneNode (s, slot, true, um).setProperty ("name", n.trim().substring (0, 40), um);
    }
    inline uint32_t colour (APVTS& s, int slot) { const auto n = laneNode (s, slot, false, nullptr); return n.isValid() ? (uint32_t) n.getProperty ("colour", "0").toString().getHexValue64() : 0u; }
    inline void setColour (APVTS& s, int slot, uint32_t argb, juce::UndoManager* um)
    {
        if (! used (s, slot)) return;
        auto n = laneNode (s, slot, true, um);
        if (argb == 0) n.removeProperty ("colour", um); else n.setProperty ("colour", juce::String::toHexString ((juce::int64) argb), um);
    }

    inline void resetSlot (APVTS& s, int slot, juce::UndoManager* um)
    {
        for (int i = 0; i < lane::numAll; ++i) setParam (s, lane::paramAt (slot, i), def (lane::paramAt (slot, i)).def, um);
    }
    inline int firstFree (const APVTS& s) { for (int k = 0; k < lane::numSlots; ++k) if (! used (s, k)) return k; return -1; }

    // ADD: an AUDIO (or CONTROL) lane in the first free slot - returns the slot (-1 = all 32 used)
    inline int add (APVTS& s, int kind, int source, const juce::String& laneName, juce::UndoManager* um)
    {
        const int k = firstFree (s);
        if (k < 0) return -1;
        resetSlot (s, k, um);
        setParam (s, lane::param (k, lane::FKind), (float) kind, um);
        setParam (s, lane::param (k, lane::Source), (float) source, um);
        if (kind == lane::Control)
        {
            // a CONTROL lane starts as the spec's RISE: 1/4 note on the BPM grid, from 75 % of it (= 300 .. 400 ms at 150 BPM)
            setParam (s, lane::param (k, lane::Sync), (float) lane::Bpm, um);
            setParam (s, lane::param (k, lane::SyncDiv), 2.f, um);
            setParam (s, lane::param (k, lane::SyncStart), 0.75f, um);
        }
        laneNode (s, k, true, um).setProperty ("name", laneName.isNotEmpty() ? laneName : (kind == lane::Control ? "RISE " : "LANE ") + juce::String (k + 1), um);
        return k;
    }
    inline void remove (APVTS& s, int slot, juce::UndoManager* um)
    {
        resetSlot (s, slot, um);
        auto t = lanesTree (s, um);
        if (auto n = laneNode (s, slot, false, um); n.isValid()) t.removeChild (n, um);
    }
    inline int duplicate (APVTS& s, int from, juce::UndoManager* um)
    {
        if (! used (s, from)) return -1;
        const int k = firstFree (s);
        if (k < 0) return -1;
        for (int i = 0; i < lane::numAll; ++i) setParam (s, lane::paramAt (k, i), getParam (s, lane::paramAt (from, i)), um);
        auto src = laneNode (s, from, true, um);
        auto dst = laneNode (s, k, true, um);
        dst.setProperty ("name", src.getProperty ("name").toString() + " 2", um);
        if (src.hasProperty ("colour")) dst.setProperty ("colour", src.getProperty ("colour"), um);
        return k;
    }
    inline void clear (APVTS& s, juce::UndoManager* um) { for (int k = 0; k < lane::numSlots; ++k) if (used (s, k)) remove (s, k, um); }

    // the lanes in display ORDER (slots)
    inline std::vector<int> ordered (APVTS& s)
    {
        std::vector<std::pair<int, int>> v;
        for (int k = 0; k < lane::numSlots; ++k)
            if (used (s, k)) { const auto n = laneNode (s, k, false, nullptr); v.push_back ({ n.isValid() ? (int) n.getProperty ("order", 1000 + k) : 1000 + k, k }); }
        std::stable_sort (v.begin(), v.end());
        std::vector<int> r; for (auto& p : v) r.push_back (p.second);
        return r;
    }
    // MOVE: the lane goes to display position pos (0 = top); its slot (and automation) stays
    inline void move (APVTS& s, int slot, int pos, juce::UndoManager* um)
    {
        auto o = ordered (s);
        const auto it = std::find (o.begin(), o.end(), slot);
        if (it == o.end()) return;
        o.erase (it);
        o.insert (o.begin() + juce::jlimit (0, (int) o.size(), pos), slot);
        for (size_t i = 0; i < o.size(); ++i) laneNode (s, o[i], true, um).setProperty ("order", (int) i, um);
    }

    // NEW KICK (header button): a fresh starting kick from the BASIC GENERATORS only (owner 2026-12-20: basic generators + FX +
    // modulation, simple and logical; spec "4GE LANES SYSTEM" 4). TOK = TRIANGLE, PUNCH = SINE, TAIL = TRIANGLE + a light SOFT CLIP,
    // SUB = SINE, CRACK = a short band of WHITE noise through its own HARD CLIP (the RAW crack / crunch), the lows cut by its EQ.
    // None of them is mandatory. One undo step (the caller starts it).
    struct LaneInit { const char* name; uint32_t colour; int source; float level, start, length, pStart, pEnd, pTime, decay, sustain, release, drive; int dtype; float eqLow; };
    inline void newKick (APVTS& s, juce::UndoManager* um)
    {
        clear (s, um);
        static const LaneInit init[] {
            { "TOK",   0xffa0a5ad, lane::Triangle, -16.f, 0.f,  18.f, 84.f, 60.f,   4.f,   8.f, 0.0f,  6.f,  0.f, g4::dist::Soft,   0.f },
            { "PUNCH", 0xffe33135, lane::Sine,      -5.f, 0.f,  70.f, 60.f, 24.f,  22.f,  60.f, 0.0f, 20.f,  0.f, g4::dist::Soft,   0.f },
            { "TAIL",  0xff9b70d5, lane::Triangle, -13.f, 0.f, 420.f, 24.f,  0.f,  80.f, 360.f, 0.6f, 60.f, 10.f, g4::dist::Soft,   0.f },
            { "SUB",   0xff36a9d6, lane::Sine,     -14.f, 0.f, 460.f,  0.f,  0.f,  40.f, 500.f, 0.8f, 60.f,  0.f, g4::dist::Soft,   0.f },
            { "CRACK", 0xfff0605f, lane::Noise,    -22.f, 0.f,  25.f,  0.f,  0.f,  40.f,  12.f, 0.0f,  8.f, 18.f, g4::dist::Hard, -12.f } };
        int order = 0;
        for (auto& l : init)
        {
            const int k = add (s, lane::Audio, l.source, l.name, um);
            if (k < 0) break;
            auto set = [&] (int field, float v) { setParam (s, lane::param (k, field), v, um); };
            auto setS = [&] (int field, float v) { setParam (s, lane::src (k, field), v, um); };
            set (lane::Level, l.level); set (lane::Start, l.start); set (lane::Length, l.length);
            set (lane::PStart, l.pStart); set (lane::PEnd, l.pEnd); set (lane::PTime, l.pTime);
            set (lane::Decay, l.decay); set (lane::Sustain, l.sustain); set (lane::Release, l.release);
            if (l.drive > 0.f)
            {
                setParam (s, lane::proc (k, lane::D1On), 1.f, um);                                   // the DISTORTION MODULE, STAGE 1
                setParam (s, dist::stage (k, 0, dist::SType), (float) l.dtype, um);
                setParam (s, dist::stage (k, 0, dist::SDrive), l.drive, um);
                if (l.dtype == dist::Soft) setParam (s, dist::stage (k, 0, dist::SChar), 0.8f, um);    // (a round knee, close to tanh)
            }
            if (l.eqLow != 0.f) { setParam (s, lane::proc (k, lane::PeqOn), 1.f, um); setParam (s, lane::proc (k, lane::PeqLow), l.eqLow, um); }
            if (l.source == lane::Noise) { setS (lane::NoiseFreq, 6000.f); setS (lane::NoiseWidth, 0.3f); }
            setColour (s, k, l.colour, um);
            laneNode (s, k, true, um).setProperty ("order", order++, um);
            if (l.source == lane::Sine && juce::String (l.name) == "SUB") setParam (s, lane::sp (k, lane::Send), 0.f, um);   // (the sub never feeds the room)
        }
        // SPACE ready (on, MIX 0 = silent): the SPACE macro brings the room in
        setParam (s, P::spOn, 1.f, um); setParam (s, P::spMix, 0.f, um);
    }
}
