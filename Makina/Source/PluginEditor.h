#pragma once
#include "PluginProcessor.h"

class MakinaEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit MakinaEditor (MakinaProcessor&);
    ~MakinaEditor() override;
    void resized() override;
    void paint (juce::Graphics&) override;

private:
    static constexpr int W = 1180, H = 760;
    struct Canvas;
    void timerCallback() override;
    std::unique_ptr<Canvas> canvas;
    juce::TooltipWindow tips { this, 550 };
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MakinaEditor)
};
