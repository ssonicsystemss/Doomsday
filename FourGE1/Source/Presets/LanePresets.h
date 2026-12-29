#pragma once
// =====================================================================
//  4GE v1.0 - LANE PRESETS (stage 4 part 2, spec V2 3 / REBUILD_V1 4): one lane = its source + pitch + envelope + timing + its own
//  processing chain, saved on its own and inserted into any kick.
//  A lane preset = a ValueTree LANEPRESET { name, colour, <field>=value for every parameter of the slot without its "l<n>_" prefix }.
//  Files: ".4gl" (XML) in the user folder "Lane Presets".
//  Message thread only (never the audio thread). No DSP, no GUI.
// =====================================================================
#include "DistState.h"
#include "SampleBank.h"

namespace g4::lanepresets
{
    using APVTS = juce::AudioProcessorValueTreeState;
    inline juce::String ext() { return ".4gl"; }
    inline juce::File folder()
    {
        auto d = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("sonicsystems").getChildFile ("4GE v1").getChildFile ("Lane Presets");
        d.createDirectory();
        return d;
    }
    inline juce::Array<juce::File> list()
    {
        auto a = folder().findChildFiles (juce::File::findFiles, true, "*" + ext());
        std::sort (a.begin(), a.end(), [] (const juce::File& x, const juce::File& y) { return x.getFileNameWithoutExtension().compareNatural (y.getFileNameWithoutExtension()) < 0; });
        return a;
    }
    // "l12_pitch_start" -> "pitch_start"
    inline juce::String field (int slot, int i) { return juce::String (def (lane::paramAt (slot, i)).id).fromFirstOccurrenceOf ("_", false, false); }

    inline juce::ValueTree capture (APVTS& s, int slot, const std::shared_ptr<const samples::Data>& sample = {})
    {
        juce::ValueTree t ("LANEPRESET");
        t.setProperty ("name", patch::name (s, slot), nullptr);
        if (const auto c = patch::colour (s, slot); c != 0) t.setProperty ("colour", juce::String::toHexString ((juce::int64) c), nullptr);
        for (int i = 0; i < lane::numAll; ++i)
        {
            const int id = lane::paramAt (slot, i);
            if (i == lane::FKind) continue;
            const float v = patch::getParam (s, id);
            if (v != def (id).def) t.setProperty (juce::Identifier (field (slot, i)), v, nullptr);   // (only what differs: old files survive new fields)
        }
        for (auto& m : mods::ofSlot (s, slot)) t.appendChild (m, nullptr);                         // the lane's LFOs travel with it
        for (auto& c : curves::ofSlot (s, slot)) t.appendChild (c, nullptr);                       // + its drawn distortion curves
        if (sample != nullptr && (int) patch::getParam (s, lane::param (slot, lane::Source)) == lane::Sample)
            t.appendChild (samples::encodeSample (*sample), nullptr);
        return t;
    }
    // INSERT: a new AUDIO lane in the first free slot with the preset's values (one undo step - the caller starts it). -1 = full.
    inline int insert (APVTS& s, const juce::ValueTree& t, juce::UndoManager* um)
    {
        if (! t.hasType ("LANEPRESET")) return -1;
        const int k = patch::add (s, lane::Audio, (int) t.getProperty ("source", 0), t.getProperty ("name", "LANE").toString(), um);
        if (k < 0) return -1;
        for (int i = 0; i < lane::numAll; ++i)
        {
            if (i == lane::FKind) continue;
            const juce::Identifier f (field (k, i));
            if (t.hasProperty (f)) patch::setParam (s, lane::paramAt (k, i), (float) t.getProperty (f), um);
        }
        if (t.hasProperty ("colour")) patch::setColour (s, k, (uint32_t) t.getProperty ("colour").toString().getHexValue64(), um);
        mods::removeSlot (s, k, um);
        for (auto c : t) if (c.hasType (mods::tLfo)) mods::addToSlot (s, k, c, um);
        curves::removeSlot (s, k, um);
        for (auto c : t) if (c.hasType (curves::tCurve)) curves::addToSlot (s, k, c, um);
        // a lane preset saved before the DISTORTION MODULE: its one-knob distortion -> STAGE 1
        if (t.hasProperty ("d1_type") && ! t.hasProperty ("ds_s1_type"))
        {
            static const int map[] { dist::Soft, dist::Hard, dist::Tube, dist::SineFold, dist::Overdrive };
            patch::setParam (s, dist::stage (k, 0, dist::SType), (float) map[juce::jlimit (0, 4, (int) t.getProperty ("d1_type"))], um);
            if (t.hasProperty ("d1_drive")) patch::setParam (s, dist::stage (k, 0, dist::SDrive), (float) t.getProperty ("d1_drive"), um);
            if (t.hasProperty ("d1_mix"))   patch::setParam (s, dist::stage (k, 0, dist::SMix), (float) t.getProperty ("d1_mix"), um);
            if (t.hasProperty ("d1_out"))   patch::setParam (s, dist::stage (k, 0, dist::SOut), (float) t.getProperty ("d1_out"), um);
        }
        return k;
    }
    inline bool save (const juce::ValueTree& t, const juce::File& f) { auto x = t.createXml(); return x != nullptr && x->writeTo (f.withFileExtension (ext())); }
    inline juce::ValueTree load (const juce::File& f) { if (auto x = juce::XmlDocument::parse (f)) return juce::ValueTree::fromXml (*x); return {}; }
}
