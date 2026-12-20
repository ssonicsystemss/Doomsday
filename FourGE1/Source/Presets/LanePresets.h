#pragma once
// =====================================================================
//  4GE v1.0 - LANE PRESETS (stage 4 part 2, spec V2 3 / REBUILD_V1 4): one lane = its source + pitch + envelope + timing + its own
//  processing chain, saved on its own and inserted into any kick (the old engines' sounds come back this way: "presety LANE").
//  A lane preset = a ValueTree LANEPRESET { name, colour, <field>=value for every parameter of the slot without its "l<n>_" prefix }.
//  Files: ".4gl" (XML) in the user folder "Lane Presets". FACTORY kicks / lanes = settings text (Presets/FactoryKicks.h, the same
//  format as RenderTest --render, fitted to the accepted old 4GE sounds by Tools/lane_fit.py).
//  Message thread only (never the audio thread). No DSP, no GUI.
// =====================================================================
#include "Patch.h"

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

    inline juce::ValueTree capture (APVTS& s, int slot)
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
        return k;
    }
    inline bool save (const juce::ValueTree& t, const juce::File& f) { auto x = t.createXml(); return x != nullptr && x->writeTo (f.withFileExtension (ext())); }
    inline juce::ValueTree load (const juce::File& f) { if (auto x = juce::XmlDocument::parse (f)) return juce::ValueTree::fromXml (*x); return {}; }

    // ---- settings text (RenderTest --render / Tools/lane_fit.py format): "lane <SOURCE> <NAME>" starts a lane, "field=value" lines
    // belong to it, a known global id (kp_*, master_gain ...) goes to the kick. -> LANEPRESET trees + the globals
    struct Kick { juce::String name; std::vector<juce::ValueTree> lanes; std::vector<std::pair<juce::String, float>> globals; };
    inline Kick parse (const juce::String& name, const juce::String& text, const std::array<uint32_t, 5>& colours = {})
    {
        Kick k; k.name = name;
        juce::StringArray lines; lines.addLines (text);
        juce::ValueTree cur;
        auto isLaneField = [] (const juce::String& f) { for (int i = 0; i < lane::numAll; ++i) if (field (0, i) == f) return true; return false; };
        for (auto l : lines)
        {
            l = l.trim();
            if (l.isEmpty() || l.startsWith ("#")) continue;
            if (l.startsWith ("lane "))
            {
                const auto parts = juce::StringArray::fromTokens (l.substring (5), " ", "");
                cur = juce::ValueTree ("LANEPRESET");
                cur.setProperty ("source", Choices::sources().indexOf (parts[0]), nullptr);
                cur.setProperty ("name", parts.size() > 1 ? parts[1] : parts[0], nullptr);
                const size_t n = k.lanes.size();
                if (n < colours.size() && colours[n] != 0) cur.setProperty ("colour", juce::String::toHexString ((juce::int64) colours[n]), nullptr);
                k.lanes.push_back (cur);
                continue;
            }
            const auto f = l.upToFirstOccurrenceOf ("=", false, false).trim();
            const float v = l.fromFirstOccurrenceOf ("=", false, false).getFloatValue();
            if (cur.isValid() && isLaneField (f)) cur.setProperty (juce::Identifier (f), v, nullptr);
            else k.globals.push_back ({ f, v });
        }
        return k;
    }
    // the lane colour by its usual name (TOK / PUNCH / BODY / TAIL / SUB / CRACK)
    inline uint32_t colourFor (const juce::String& laneName)
    {
        static const std::pair<const char*, uint32_t> c[] { { "TOK", 0xffa0a5ad }, { "PUNCH", 0xffe33135 }, { "BODY", 0xffe6a23c }, { "TAIL", 0xff9b70d5 },
                                                             { "SUB", 0xff36a9d6 }, { "CRACK", 0xfff0605f } };
        for (auto& [n, col] : c) if (laneName.startsWithIgnoreCase (n)) return col;
        return 0;
    }
    // LOAD a whole kick (factory): every lane cleared, the kick globals back to their defaults, then the kick's lanes + globals
    inline void applyKick (APVTS& s, const Kick& k, juce::UndoManager* um)
    {
        patch::clear (s, um);
        for (int id = P::kpEqOn; id <= P::kpClCeil; ++id) patch::setParam (s, id, def (id).def, um);
        patch::setParam (s, P::masterGain, def (P::masterGain).def, um);
        int order = 0;
        for (auto t : k.lanes)
        {
            if (! t.hasProperty ("colour")) if (const auto c = colourFor (t.getProperty ("name").toString()); c != 0) t = t.createCopy(), t.setProperty ("colour", juce::String::toHexString ((juce::int64) c), nullptr);
            const int slot = insert (s, t, um);
            if (slot >= 0) patch::laneNode (s, slot, true, um).setProperty ("order", order++, um);
        }
        for (auto& [id, v] : k.globals)
            for (int i = 0; i < P::count; ++i) if (id == def (i).id) { patch::setParam (s, i, v, um); break; }
    }
}
