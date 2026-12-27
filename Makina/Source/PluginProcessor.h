#pragma once
// MAKINA - procesor: host, parametry, presety. Dzwiek jest w DSP/Engine.h, okno w PluginEditor (wymienne: GUI zna tylko apvts + metody ponizej).
#include <juce_audio_processors/juce_audio_processors.h>
#include "DoomsdayParams.h"
#include "DoomsdayUI.h"
#include "Parameters/ParamInfo.h"
#include <atomic>

class MakinaProcessor : public juce::AudioProcessor, public doomsday::ui::PresetHost,
                        private juce::AudioProcessorValueTreeState::Listener, private juce::AsyncUpdater
{
public:
    MakinaProcessor();
    ~MakinaProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override { panicPending.store (true); }
    void reset() override { panicPending.store (true); }
    bool isBusesLayoutSupported (const BusesLayout& l) const override { return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo(); }
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "MAKINA"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return juce::jmax (0, currentProgram); }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock& d) override { doomsday::PresetIO::getState (apvts, d, currentProgram, presetName); }
    void setStateInformation (const void*, int) override;

    // PresetHost
    int numFactoryPresets() override { return getNumPrograms(); }
    juce::String factoryPresetName (int i) override { return getProgramName (i); }
    void loadFactoryPreset (int i) override { undo.beginNewTransaction ("Preset"); setCurrentProgram (i); }
    juce::Array<juce::File> userPresetFiles() override { return io.list(); }
    bool loadUserPresetFile (const juce::File&) override;
    bool saveUserPresetAs (const juce::String&) override;
    void randomizeSound() override {}                                 // brak RANDOM w tej wersji (przycisk ukryty)
    juce::String currentPresetName() override { return presetName; }
    juce::String presetFolderText() override { return "Documents / MAKINA / Presets"; }
    juce::File userPresetFolder() override { return io.folder(); }
    juce::UndoManager* undoManager() override { return &undo; }

    juce::UndoManager undo { 300000, 50 };                            // przed apvts
    juce::AudioProcessorValueTreeState apvts;
    float outputPeak() { return peak.exchange (0.f); }                // GUI
    int voicesPlaying() const { return voices.load(); }
    const doomsday::PresetIO io { "MAKINA", "mkn" };

private:
    void gather (mk::Settings&) const;
    void parameterChanged (const juce::String&, float) override { triggerAsyncUpdate(); }     // tylko QUALITY
    void handleAsyncUpdate() override;
    int wantedQuality() const { return juce::jlimit (0, 2, (int) std::lround (quality->load())); }
    std::array<std::atomic<float>*, (size_t) mk::numParams> raw {};
    std::atomic<float>* quality = nullptr;
    mk::Engine engine;
    mk::Settings settings;
    double rate = 0.0;
    int activeQuality = -1, currentProgram = 0;
    juce::String presetName;
    std::atomic<bool> panicPending { false }, presetChanged { false };
    std::atomic<float> peak { 0.f };
    std::atomic<int> voices { 0 };
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MakinaProcessor)
};
