#pragma once
// MAKINA - proste OKNO TESTOWE (v0.1). Docelowe GUI robi ChatGPT i zastapi te dwa pliki; kontakt z dzwiekiem tylko przez processor.apvts.
#include "PluginProcessor.h"
#include "DoomsdayFlat.h"

class MakinaEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit MakinaEditor (MakinaProcessor&);
    ~MakinaEditor() override;
    void resized() override;
    void paint (juce::Graphics& g) override { g.fillAll (doomsday::flat::tokens().ground); }

private:
    static constexpr int W = 1180, H = 760;
    struct Canvas;
    struct PresetList;
    void timerCallback() override;
    MakinaProcessor& proc;
    doomsday::flat::FlatLookAndFeel look;
    doomsday::ui::StageLookAndFeel barLook;                            // pasek presetow ma wlasny wyglad
    std::unique_ptr<Canvas> canvas;
    juce::TooltipWindow tips { this, 600 };
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MakinaEditor)
};
