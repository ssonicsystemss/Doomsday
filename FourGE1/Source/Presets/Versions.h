#pragma once
// =====================================================================
//  4GE v1.0 - VERSIONS (spec V2 14.1, FourGE/VERSIONS.md): up to 8 versions A..H of the same kick inside the project.
//  State child VERSIONS { current ; VERSION slot name { PARAMS (id = value, only the ones that differ from the default)
//  + copies of LANES / MODS / MACROS / CTRLS / CURVES } }. Message thread only; no DSP, no GUI.
//  STORE = the kick as it is now -> a slot. RECALL = the slot -> the kick (one undo step; samples stay as they are: a version
//  remembers which lane plays a sample, not the audio). bank() = the stored versions for MORPH (DSP/Mod/Morph.h).
// =====================================================================
#include "Patch.h"
#include "Macros.h"
#include "Controls.h"
#include "Mods.h"
#include "DistState.h"
#include "../DSP/Mod/Morph.h"

namespace g4::versions
{
    using APVTS = juce::AudioProcessorValueTreeState;
    inline const juce::Identifier tVersions { "VERSIONS" }, tVersion { "VERSION" }, tParams { "PARAMS" };
    inline constexpr int count = dsp::mod::MorphBank::numVersions;
    inline juce::String letter (int v) { return Choices::versionSlots()[v]; }
    // the state children a version carries along (everything that makes the sound, not the samples)
    inline const std::vector<juce::Identifier>& kept()
    {
        static const std::vector<juce::Identifier> k { juce::Identifier ("LANES"), mods::tMods, macros::tMacros, controls::tCtrls, curves::tCurves };
        return k;
    }
    // parameters that are never part of a version: the morph's own controls, the local BPM (the song's tempo)
    inline bool skipped (int i) { return (i >= P::vsMorphOn && i <= P::vsMorph) || i == P::tempoLocal; }

    inline juce::ValueTree tree (APVTS& s, juce::UndoManager* um, bool create)
    {
        auto t = s.state.getChildWithName (tVersions);
        if (! t.isValid() && create) { t = juce::ValueTree (tVersions); s.state.appendChild (t, um); }
        return t;
    }
    inline juce::ValueTree node (APVTS& s, int v)
    {
        for (auto c : tree (s, nullptr, false)) if (c.hasType (tVersion) && (int) c.getProperty ("slot", -1) == v) return c;
        return {};
    }
    inline bool has (APVTS& s, int v) { return node (s, v).isValid(); }
    inline juce::String name (APVTS& s, int v)
    {
        const auto n = node (s, v);
        const auto t = n.isValid() ? n.getProperty ("name").toString() : juce::String();
        return t.isNotEmpty() ? t : "VERSION " + letter (v);
    }
    inline int current (APVTS& s) { const auto t = tree (s, nullptr, false); return t.isValid() ? (int) t.getProperty ("current", -1) : -1; }

    // the kick as it is now (parameters + the kept children)
    inline juce::ValueTree capture (APVTS& s, int v, const juce::String& nm)
    {
        patch::syncTree (s);
        juce::ValueTree n (tVersion);
        n.setProperty ("slot", v, nullptr); n.setProperty ("name", nm, nullptr);
        juce::ValueTree p (tParams);
        for (int i = 0; i < P::count; ++i)
        {
            if (skipped (i)) continue;
            const float x = patch::getParam (s, i);
            if (x != def (i).def) p.setProperty (def (i).id, x, nullptr);
        }
        n.appendChild (p, nullptr);
        for (auto& id : kept()) if (auto c = s.state.getChildWithName (id); c.isValid()) n.appendChild (c.createCopy(), nullptr);
        return n;
    }
    inline void store (APVTS& s, int v, juce::UndoManager* um)
    {
        auto t = tree (s, um, true);
        const auto old = node (s, v);
        const auto nm = old.isValid() ? old.getProperty ("name").toString() : juce::String();
        if (old.isValid()) t.removeChild (old, um);
        t.appendChild (capture (s, v, nm), um);
        t.setProperty ("current", v, um);
    }
    inline void remove (APVTS& s, int v, juce::UndoManager* um)
    {
        auto t = tree (s, um, false); if (! t.isValid()) return;
        if (auto n = node (s, v); n.isValid()) t.removeChild (n, um);
        if (current (s) == v) t.setProperty ("current", -1, um);
    }
    inline void rename (APVTS& s, int v, const juce::String& nm, juce::UndoManager* um)
    {
        if (auto n = node (s, v); n.isValid()) n.setProperty ("name", nm.trim().toUpperCase().substring (0, 20), um);
    }
    inline void copy (APVTS& s, int from, int to, juce::UndoManager* um)
    {
        const auto src = node (s, from);
        if (! src.isValid() || from == to) return;
        auto t = tree (s, um, true);
        if (auto old = node (s, to); old.isValid()) t.removeChild (old, um);
        auto x = src.createCopy(); x.setProperty ("slot", to, nullptr);
        t.appendChild (x, um);
    }
    // a stored version's real parameter values (missing = default; skipped = as the kick has them now)
    inline Frame frameOf (APVTS& s, const juce::ValueTree& n)
    {
        Frame f = Frame::defaults();
        const auto p = n.getChildWithName (tParams);
        for (int i = 0; i < P::count; ++i)
        {
            if (skipped (i)) { f[i] = patch::getParam (s, i); continue; }
            if (p.hasProperty (def (i).id)) f[i] = (float) p.getProperty (def (i).id);
        }
        return f;
    }
    // RECALL: the version -> the kick (the caller starts the undo step)
    inline bool recall (APVTS& s, int v, juce::UndoManager* um)
    {
        const auto n = node (s, v);
        if (! n.isValid()) return false;
        const auto f = frameOf (s, n);
        for (int i = 0; i < P::count; ++i) if (! skipped (i) && patch::getParam (s, i) != f[i]) patch::setParam (s, i, f[i], um);
        for (auto& id : kept())
        {
            if (auto c = s.state.getChildWithName (id); c.isValid()) s.state.removeChild (c, um);
            if (auto c = n.getChildWithName (id); c.isValid()) s.state.appendChild (c.createCopy(), um);
        }
        tree (s, um, true).setProperty ("current", v, um);
        return true;
    }

    // ---- MORPH: the stored versions for the audio thread
    inline std::shared_ptr<dsp::mod::MorphBank> bank (APVTS& s)
    {
        auto b = std::make_shared<dsp::mod::MorphBank>();
        b->range.resize ((size_t) P::count); b->mode.resize ((size_t) P::count); b->slotOf.assign ((size_t) P::count, -1);
        for (int i = 0; i < P::count; ++i)
        {
            auto* prm = dynamic_cast<juce::RangedAudioParameter*> (s.getParameter (def (i).id));
            b->range[(size_t) i] = prm != nullptr ? prm->getNormalisableRange() : juce::NormalisableRange<float> (def (i).min, def (i).max);
            b->mode[(size_t) i] = (uint8_t) (skipped (i) ? dsp::mod::MorphBank::Skip : def (i).kind == Kind::Float ? dsp::mod::MorphBank::Float : dsp::mod::MorphBank::Snap);
        }
        for (int k = 0; k < lane::numSlots; ++k)
        {
            for (int j = 0; j < lane::numAll; ++j) b->slotOf[(size_t) lane::paramAt (k, j)] = (int8_t) k;
            b->kindN[(size_t) k] = lane::param (k, lane::FKind); b->levelN[(size_t) k] = lane::param (k, lane::Level);
        }
        for (int v = 0; v < count; ++v)
        {
            const auto n = node (s, v);
            if (! n.isValid()) continue;
            const auto f = frameOf (s, n);
            auto& x = b->n[(size_t) v]; x.resize ((size_t) P::count);
            for (int i = 0; i < P::count; ++i) x[(size_t) i] = b->range[(size_t) i].convertTo0to1 (juce::jlimit (b->range[(size_t) i].start, b->range[(size_t) i].end, f[i]));
            b->has[(size_t) v] = true;
        }
        return b;
    }
    // APPLY the morph: the blend -> the knobs (the caller starts the undo step); MORPH turns off
    inline void applyMorph (APVTS& s, juce::UndoManager* um)
    {
        const auto b = bank (s);
        Frame f; for (int i = 0; i < P::count; ++i) f[i] = patch::getParam (s, i);
        const int a = (int) patch::getParam (s, P::vsMorphA), c = (int) patch::getParam (s, P::vsMorphB);
        if (! b->apply (a, c, patch::getParam (s, P::vsMorph), f)) return;
        for (int i = 0; i < P::count; ++i) if (! skipped (i) && patch::getParam (s, i) != f[i]) patch::setParam (s, i, f[i], um);
        // the lanes' names / colours / order and the modulation: from the closer version
        const bool nearA = patch::getParam (s, P::vsMorph) < 0.5f;
        const auto n = node (s, nearA ? a : c), other = node (s, nearA ? c : a);
        auto lanes = n.getChildWithName ("LANES").createCopy();
        if (! lanes.isValid()) lanes = juce::ValueTree ("LANES");
        for (auto o : other.getChildWithName ("LANES"))                 // (+ the lanes only the other version has)
        {
            bool found = false; for (auto x : lanes) if (x["slot"] == o["slot"]) found = true;
            if (! found) lanes.appendChild (o.createCopy(), nullptr);
        }
        if (auto cur = s.state.getChildWithName ("LANES"); cur.isValid()) s.state.removeChild (cur, um);
        s.state.appendChild (lanes, um);
        patch::setParam (s, P::vsMorphOn, 0.f, um);
    }
}
