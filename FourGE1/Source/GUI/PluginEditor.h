#pragma once
// =====================================================================
//  4GE v1.0 - the editor. STAGE 1 = a plain lane list (ADD / DUPLICATE / DELETE, the lane's source and volume) so the core can be
//  played; the real screens (KICK / LANE / MASTER / VERSIONS / LIBRARY) follow the mockup the owner picks (FourGE/Design/v1).
//  GUI only: every action goes through the processor (no DSP, no files here).
// =====================================================================
#include "../PluginProcessor.h"
#include <juce_gui_basics/juce_gui_basics.h>

class G4Editor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit G4Editor (G4Processor&);
    ~G4Editor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

    static constexpr int canvasW = 1456, canvasH = 942;
private:
    float scale() const { return (float) getWidth() / (float) canvasW; }
    void timerCallback() override;
    void rebuild();
    juce::Rectangle<int> rowBounds (int row) const { return { 24, 210 + row * 30, 900, 26 }; }

    G4Processor& proc;
    juce::TextButton addBtn { "+ Add lane" }, dupBtn { "Duplicate" }, delBtn { "Delete" };
    std::vector<int> rows;
    int selected = -1;
    juce::String lastSig;
};
