#pragma once
// =====================================================================
//  4GE v1.0 - the editor. KICK screen after the owner's mockup C2 (FourGE/Design/v1/4GE_v1_C2_split.png, approved 2026-12-20):
//  header (pages / preset / SAVE / NEW KICK / settings), WAVEFORM, LANE LIST, LANE DOCK, right column (MACROS / KICK PROCESSING /
//  MASTER), INFO LINE. A fixed 1456 x 942 canvas scaled to the window. GUI only: every action goes through the processor.
// =====================================================================
#include "LaneDock.h"
#include "SidePanels.h"
#include "VersionPanel.h"

namespace g4::ui
{
    // a header button: outline, or filled red (the one main action)
    class HeadButton : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        HeadButton (const juce::String& t, bool isRed, const juce::String& tip) : text (t), red (isRed) { setTooltip (tip); }
        std::function<void()> onClick;
        void paint (juce::Graphics& g) override
        {
            using namespace juce;
            auto b = getLocalBounds().toFloat().reduced (0.5f);
            if (red) { g.setColour (isMouseOver() ? C::red.brighter (0.1f) : C::red); g.fillRoundedRectangle (b, 6.f); }
            else { g.setColour (isMouseOver() ? C::faint : C::controlEdge); g.drawRoundedRectangle (b, 6.f, 1.f); }
            g.setFont (mi (9.5f)); g.setColour (red ? Colours::white : C::text2);
            g.drawText (text, b, Justification::centred, false);
        }
        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override { repaint(); }
        void mouseUp (const juce::MouseEvent& e) override { if (onClick && getLocalBounds().contains (e.getPosition())) onClick(); }
        juce::String text;
    private:
        bool red;
    };

    class Canvas : public juce::Component, public juce::FileDragAndDropTarget, private juce::Timer
    {
    public:
        static constexpr int W = 1456, H = 942;
        explicit Canvas (G4Processor&);
        ~Canvas() override;
        void paint (juce::Graphics&) override;
        void resized() override;
        void mouseDown (const juce::MouseEvent&) override;
        bool keyPressed (const juce::KeyPress&) override;
        bool isInterestedInFileDrag (const juce::StringArray&) override;
        void filesDropped (const juce::StringArray&, int x, int y) override;
        void loadSampleInto (int slot, const juce::File&);
        float uiScale = 0.75f;
        void pump() { timerCallback(); }        // (tests: one refresh now)
        void selectLane (int slot) { view.select (slot); }
        void dockTab (int t) { dock.showTab (t); }
        void lanesChanged() { structureChanged(); }
        void openVersions();
        void dockStage (int st) { dock.showStage (st); }
    private:
        void timerCallback() override;
        void structureChanged();
        void presetMenu();
        void addLaneMenu();
        void settingsMenu();
        void stepPreset (int dir);
        juce::Rectangle<int> presetBox() const { return { W - 16 - 42 - 8 - 132 - 8 - 92 - 12 - 372, 11, 372, 34 }; }
        juce::Rectangle<int> tabArea (int i) const { return { 232 + i * 102, 0, 102, 56 }; }

        G4Processor& proc;
        Look look;
        View view;
        WaveScope scope;
        LaneList lanes;
        LaneDock dock;
        MacroPanel macros;
        ProcPanel procPanel;
        MasterPanel master;
        HeadButton save { "SAVE", false, "SAVE|save the kick as a preset (.4ge)" }, newKick { "NEW KICK", true, "NEW KICK|a fresh kick: TOK (909) / PUNCH (BD) / BODY (HYBRID) / TAIL (909) / SUB (SINE) / CRACK (NOISE) - one undo step" },
                   gear { "SET", false, "SETTINGS|the keyboard octave, undo / redo" };
        std::unique_ptr<juce::FileChooser> chooser;
        juce::String sig, info, shownPreset, dockSig;
        int smpChanges = -1, modVersion = -1, curveVersion = -1, morphVersion = -1;
        std::vector<float> lastFrame;
        float meter[2] {};
    };
}

class G4Editor : public juce::AudioProcessorEditor
{
public:
    explicit G4Editor (G4Processor&);
    void resized() override;
    g4::ui::Canvas canvas;
};
