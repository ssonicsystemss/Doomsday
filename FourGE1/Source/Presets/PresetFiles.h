#pragma once
// =====================================================================
//  4GE v1.0 - PRESET FILES (file management only: no DSP, no GUI). A preset = the plugin state (parameters + LANES) as XML in a
//  ".4ge" file in the user preset folder. Message thread only (never the audio thread).
// =====================================================================
#include <juce_data_structures/juce_data_structures.h>

namespace g4::presets
{
    inline juce::String ext() { return ".4ge"; }
    inline juce::File folder()
    {
        auto d = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("sonicsystems").getChildFile ("4GE v1").getChildFile ("Presets");
        d.createDirectory();
        return d;
    }
    inline juce::Array<juce::File> list()
    {
        auto a = folder().findChildFiles (juce::File::findFiles, true, "*" + ext());
        std::sort (a.begin(), a.end(), [] (const juce::File& x, const juce::File& y) { return x.getFileNameWithoutExtension().compareNatural (y.getFileNameWithoutExtension()) < 0; });
        return a;
    }
    inline bool save (const juce::ValueTree& state, const juce::File& f)
    {
        auto xml = state.createXml();
        return xml != nullptr && xml->writeTo (f.withFileExtension (ext()));
    }
    inline juce::ValueTree load (const juce::File& f)
    {
        if (auto xml = juce::XmlDocument::parse (f)) return juce::ValueTree::fromXml (*xml);
        return {};
    }
}
