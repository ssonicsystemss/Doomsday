#pragma once
// =====================================================================
//  4GE v1.0 - the processor: parameters (Core/Params), the PATCH (Presets/Patch.h) and the ENGINE (DSP/Engine.h) - kept apart
//  (owner 2026-11-01: DSP, GUI and files never in one component). Lane actions = one undo step each.
// =====================================================================
#include "Core/Params.h"
#include "DSP/Engine.h"
#include "Presets/Patch.h"
#include "Presets/FactoryPresets.h"
#include "Presets/KickPreview.h"
#include "Presets/PresetFiles.h"
#include "Presets/SampleBank.h"
#include "Presets/LanePresets.h"
#include "Presets/Versions.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>

class G4Processor : public juce::AudioProcessor, private juce::ValueTree::Listener
{
public:
    G4Processor();
    ~G4Processor() override;
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& l) const override { return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo(); }
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override
    {
       #ifdef JucePlugin_Name
        return JucePlugin_Name; // follows the VST3 product name (4GE or 4GE BETA)
       #else
        return "4GE"; // offline RenderTest has no plugin wrapper definitions
       #endif
    }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "INIT"; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- lane actions (message thread, one undo step each)
    int laneAdd (int kind = g4::lane::Audio, int source = g4::lane::Sine, const juce::String& name = {})
    {
        step ("Add lane");
        const int k = g4::patch::add (apvts, kind, source, name, &undo);
        if (k >= 0) samples.clear (k);                                      // (a fresh lane never inherits an old sample of its slot)
        return k;
    }
    void laneRemove (int slot)                       { step ("Delete lane"); samples.cancelPendingLoad (slot); g4::mods::removeSlot (apvts, slot, &undo); g4::macros::removeSlot (apvts, slot, &undo); g4::controls::removeSlot (apvts, slot, &undo); g4::curves::removeSlot (apvts, slot, &undo); g4::patch::remove (apvts, slot, &undo); }   // (the sample stays: undo brings it back)
    int laneDuplicate (int slot)
    {
        step ("Duplicate lane");
        const int k = g4::patch::duplicate (apvts, slot, &undo);
        if (k >= 0) { g4::mods::removeSlot (apvts, k, &undo); g4::mods::copySlot (apvts, slot, k, &undo); g4::macros::removeSlot (apvts, k, &undo); g4::macros::copySlot (apvts, slot, k, &undo); g4::controls::removeSlot (apvts, k, &undo); g4::controls::copySlot (apvts, slot, k, &undo); g4::curves::removeSlot (apvts, k, &undo); g4::curves::copySlot (apvts, slot, k, &undo); }
        if (k >= 0) samples.set (k, std::const_pointer_cast<g4::samples::Data> (samples.get (slot)));
        return k;
    }
    void laneRename (int slot, const juce::String& n){ step ("Rename lane"); g4::patch::rename (apvts, slot, n, &undo); }
    void laneMove (int slot, int pos)                { step ("Move lane"); g4::patch::move (apvts, slot, pos, &undo); }
    void laneSetColour (int slot, uint32_t argb)     { step ("Lane colour"); g4::patch::setColour (apvts, slot, argb, &undo); }
    void lanesClear()                                { step ("Clear lanes"); g4::mods::clearAll (apvts, &undo); for (int k = 0; k < g4::lane::numSlots; ++k) g4::macros::removeSlot (apvts, k, &undo); g4::controls::clearAll (apvts, &undo); g4::curves::clearAll (apvts, &undo); g4::patch::clear (apvts, &undo); samples.clearAll(); }
    void loadFactory (g4::factory::Style style)
    {
        step ("Load " + juce::String (g4::factory::name (style)));
        g4::mods::clearAll (apvts, &undo); g4::macros::clearAll (apvts, &undo); g4::controls::clearAll (apvts, &undo); g4::curves::clearAll (apvts, &undo);
        if (auto vt = g4::versions::tree (apvts, &undo, false); vt.isValid()) { vt.removeAllChildren (&undo); vt.setProperty ("current", -1, &undo); }
        g4::factory::build (apvts, style, &undo);
        g4::samples::clearUndoable (samples, undo);
        struct Selection : juce::UndoableAction
        {
            G4Processor& owner;
            juce::String previous, next;
            int previousIndex, nextIndex;
            Selection (G4Processor& p, g4::factory::Style st)
                : owner (p), previous (p.presetName), next (g4::factory::name (st)),
                  previousIndex (p.factoryIndex), nextIndex ((int) st) {}
            bool perform() override { owner.presetName = next; owner.factoryIndex = nextIndex; return true; }
            bool undo() override { owner.presetName = previous; owner.factoryIndex = previousIndex; return true; }
        };
        undo.perform (new Selection (*this, style));
    }
    void newKick() { loadFactory (g4::factory::Style::NewKick); }
    // LFO MODULATION (owner spec FourGE/LFO_MODULATION.md): the assignments live in the state child MODS (Presets/Mods.h), every
    // change is an undo step; the audio thread reads the published set
    g4::mods::Publisher mods;
    // MACRO SYSTEM (owner spec FourGE/MACRO_SYSTEM.md): values = params macro_1..8, names / assignments = state child MACROS
    // (Presets/Macros.h), built into the same published set; one gesture = one undo step
    juce::ValueTree macroAssign (int m, int index) { step ("Assign to macro"); return g4::macros::add (apvts, m, index, &undo); }
    void macroUnassign (const juce::ValueTree& a) { step ("Remove macro assignment"); g4::macros::remove (apvts, a, &undo); }
    // CONTROL lanes (RISE, FourGE/CONTROL_LANES.md): their targets = state child CTRLS (Presets/Controls.h), same published set
    juce::ValueTree ctrlAssign (int slot, int index) { step ("Assign to control lane"); return g4::controls::add (apvts, slot, index, &undo); }
    void ctrlUnassign (const juce::ValueTree& a) { step ("Remove control target"); g4::controls::remove (apvts, a, &undo); }
    void rebuildMods() { mods.publish (g4::mods::build (apvts)); }
    // VERSIONS + MORPH (FourGE/VERSIONS.md): the stored versions in the state child VERSIONS, a bank of them for the audio thread
    g4::mods::PublisherOf<g4::dsp::mod::MorphBank> morphBank;
    void rebuildVersions() { morphBank.publish (g4::versions::bank (apvts)); }
    void versionStore (int v)  { step ("Store version " + g4::versions::letter (v)); g4::versions::store (apvts, v, &undo); }
    bool versionRecall (int v) { step ("Recall version " + g4::versions::letter (v)); return g4::versions::recall (apvts, v, &undo); }
    void versionRemove (int v) { step ("Delete version " + g4::versions::letter (v)); g4::versions::remove (apvts, v, &undo); }
    void morphApply()          { step ("Apply morph"); g4::versions::applyMorph (apvts, &undo); }
    // DISTORTION MODULE: the drawn CUSTOM curves (state child CURVES, Presets/DistState.h) -> the audio thread
    g4::mods::PublisherOf<g4::dsp::dist::CurveSet> curves;
    void rebuildCurves() { curves.publish (g4::curves::build (apvts)); }
    void setCurve (int module, int stage, const g4::curves::Curve& c, bool newStep)
    {
        if (newStep) step ("Draw distortion curve");
        g4::curves::set (apvts, module, stage, c, &undo);
    }
    // LANE PRESETS (stage 4 part 2): insert one lane / load a factory kick - one undo step each
    int laneInsertPreset (const juce::ValueTree& t)
    {
        // Decode first: a broken embedded sample must not leave a partially inserted lane.
        const auto embedded = t.getChildWithName ("S");
        auto sample = embedded.isValid() ? g4::samples::decodeSample (embedded) : nullptr;
        if (embedded.isValid() && sample == nullptr) return -1;
        step ("Add lane preset");
        const int k = g4::lanepresets::insert (apvts, t, &undo);
        if (k >= 0) samples.set (k, std::move (sample));
        return k;
    }
    // a sample file -> the lane (decoded in the background; the lane's SOURCE becomes SAMPLE when it is in)
    void laneLoadSample (int slot, const juce::File& f, std::function<void (bool, juce::String)> done = {});
    juce::ValueTree fullState();                                         // parameters + lanes + samples (project / preset)
    void restoreState (const juce::ValueTree&);
    // ---- presets (message thread; the file work is in Presets/PresetFiles.h)
    bool savePreset (const juce::File& f);
    bool loadPreset (const juce::File& f);
    juce::String presetName { "INIT" };
    int factoryIndex = -1; // menu/navigation identity; a saved user preset can have the same name
    void setP (const juce::String& id, float realValue)
    {
        if (auto* p = apvts.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (realValue));
    }

    void step (const juce::String& what) { g4::patch::syncTree (apvts); undo.beginNewTransaction (what); }   // one undo step per lane action
    juce::UndoManager undo;
    juce::AudioProcessorValueTreeState apvts;
    // KEYBOARD (owner 2026-12-04, kept from 4GE v0.6): the old C2 plays on C4 = incoming notes 24 lower. Saved with the project.
    std::atomic<int> keyShift { 24 };
    // the output peaks since the GUI last looked (the meters), and the KICK PREVIEW renderer (a background thread)
    std::atomic<float> outPeak[2] { { 0.f }, { 0.f } };
    g4::samples::Bank samples;
    g4::preview::Worker previewer;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    std::array<std::atomic<float>*, g4::P::count> ptr {};
    g4::Frame frame;
    g4::dsp::Engine engine;
    g4::dsp::mod::Runner runner;
    float morphT = 0.f; bool morphInit = false;          // the smoothed MORPH position (per block, ~20 ms)
    // Only the most recent (monophonic) hit may release the engine and its CONTROL lanes.
    int activeMidiNote = -1, activeMidiChannel = 0, activeEngineNote = -1;
    void valueTreePropertyChanged (juce::ValueTree& t, const juce::Identifier&) override
    {
        if (t.hasType (g4::mods::tLfo) || t.hasType (g4::mods::tMods) || t.hasType (g4::macros::tMacros) || t.hasType (g4::macros::tMacro) || t.hasType (g4::macros::tAssign) || t.hasType (g4::controls::tCtrls)) rebuildMods();
        if (t.hasType (g4::curves::tCurve) || t.hasType (g4::curves::tCurves)) rebuildCurves();
        if (t.hasType (g4::versions::tVersion)) rebuildVersions();
    }
    void valueTreeChildAdded (juce::ValueTree& p, juce::ValueTree& c) override
    {
        if (p.hasType (g4::mods::tMods) || c.hasType (g4::mods::tMods) || p.hasType (g4::macros::tMacros) || c.hasType (g4::macros::tMacros) || p.hasType (g4::controls::tCtrls) || c.hasType (g4::controls::tCtrls)) rebuildMods();
        if (p.hasType (g4::curves::tCurves) || c.hasType (g4::curves::tCurves)) rebuildCurves();
        if (p.hasType (g4::versions::tVersions) || c.hasType (g4::versions::tVersions)) rebuildVersions();
    }
    void valueTreeChildRemoved (juce::ValueTree& p, juce::ValueTree& c, int) override
    {
        if (p.hasType (g4::mods::tMods) || c.hasType (g4::mods::tMods) || p.hasType (g4::macros::tMacros) || c.hasType (g4::macros::tMacros) || p.hasType (g4::controls::tCtrls) || c.hasType (g4::controls::tCtrls)) rebuildMods();
        if (p.hasType (g4::curves::tCurves) || c.hasType (g4::curves::tCurves)) rebuildCurves();
        if (p.hasType (g4::versions::tVersions) || c.hasType (g4::versions::tVersions)) rebuildVersions();
    }
    void valueTreeRedirected (juce::ValueTree&) override { rebuildMods(); rebuildCurves(); rebuildVersions(); }
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (G4Processor)
};
