#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "DoomsdayHost.h"
#include "Presets/FactoryPresets.h"

using namespace juce;

static constexpr int numFactory = (int) (sizeof (mk::factory::presets) / sizeof (mk::factory::presets[0]));

static AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout layout;
    for (const auto& p : mk::paramInfo)
    {
        const ParameterID id { p.id, 1 };
        const String name (CharPointer_UTF8 (p.name)), unit (CharPointer_UTF8 (p.unit));
        if (p.kind == mk::Kind::Bool)
            layout.add (std::make_unique<AudioParameterBool> (id, name, p.def > 0.5f, AudioParameterBoolAttributes().withAutomatable (p.automatable)));
        else if (p.kind == mk::Kind::Choice)
            layout.add (std::make_unique<AudioParameterChoice> (id, name, StringArray::fromTokens (p.options, "|", ""), (int) p.def, AudioParameterChoiceAttributes().withAutomatable (p.automatable)));
        else if (p.kind == mk::Kind::Int)
            layout.add (std::make_unique<AudioParameterInt> (id, name, (int) p.lo, (int) p.hi, (int) p.def,
                        AudioParameterIntAttributes().withAutomatable (p.automatable).withStringFromValueFunction ([unit] (int v, int) { return String (v) + (unit.isEmpty() ? String() : " " + unit); })));
        else
        {
            NormalisableRange<float> r (p.lo, p.hi);
            if (p.centre > p.lo && p.centre < p.hi) r.setSkewForCentre (p.centre);
            auto text = [unit] (float v, int) -> String
            {
                if (unit == "Hz" && v >= 1000.f) return String (v / 1000.f, 2) + " kHz";
                if (unit == "ms" && v >= 1000.f) return String (v / 1000.f, 2) + " s";
                const float a = std::abs (v);
                return (a >= 100.f ? String (roundToInt (v)) : String (v, a >= 10.f ? 1 : 2)) + " " + unit;
            };
            auto parse = [unit] (const String& t) { const float v = t.retainCharacters ("0123456789.-").getFloatValue(); const auto s = t.trim();
                return (unit == "Hz" && s.containsIgnoreCase ("k")) || (unit == "ms" && s.endsWithIgnoreCase ("s") && ! s.containsIgnoreCase ("ms")) ? v * 1000.f : v; };
            layout.add (std::make_unique<AudioParameterFloat> (id, name, r, p.def, AudioParameterFloatAttributes().withAutomatable (p.automatable).withStringFromValueFunction (text).withValueFromStringFunction (parse)));
        }
    }
    return layout;
}

MakinaProcessor::MakinaProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", AudioChannelSet::stereo(), true)), apvts (*this, &undo, "MAKINA", createLayout())
{
    for (size_t i = 0; i < raw.size(); ++i) { raw[i] = apvts.getRawParameterValue (mk::paramInfo[i].id); jassert (raw[i] != nullptr); }
    quality = apvts.getRawParameterValue ("quality");
    apvts.addParameterListener ("quality", this);
    setCurrentProgram (0);
    undo.clearUndoHistory();
}
MakinaProcessor::~MakinaProcessor() { apvts.removeParameterListener ("quality", this); cancelPendingUpdate(); }

// ------------------------------------------------------------ presety
int MakinaProcessor::getNumPrograms() { return numFactory; }
const String MakinaProcessor::getProgramName (int i)
{
    if (! isPositiveAndBelow (i, numFactory)) return {};
    const auto& p = mk::factory::presets[i];
    return String (CharPointer_UTF8 (p.category)) + " - " + String (CharPointer_UTF8 (p.name));
}
void MakinaProcessor::setCurrentProgram (int i)
{
    if (! isPositiveAndBelow (i, numFactory)) return;
    doomsday::PresetValues v;
    for (const auto& x : mk::factory::presets[i].values) if (x.id != nullptr) v.push_back ({ x.id, x.v });
    v.push_back ({ "quality", quality->load() });                     // ustawienie uzytkownika, nie presetu
    doomsday::PresetIO::apply (*this, apvts, v);
    currentProgram = i; presetName = getProgramName (i); presetChanged.store (true);
}
void MakinaProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
    {
        doomsday::host::sanitizeState (*xml);
        MemoryBlock clean; copyXmlToBinary (*xml, clean);
        doomsday::PresetIO::setState (*this, apvts, clean.getData(), (int) clean.getSize(), currentProgram, presetName);
        for (auto* q : getParameters())                               // przelacznik zostawiony przez hosta np. na 0.78 wraca na rowne 0 / 1
            if (auto* r = dynamic_cast<RangedAudioParameter*> (q))
                if (const float v = r->convertTo0to1 (r->convertFrom0to1 (r->getValue())); std::abs (v - r->getValue()) > 1.0e-4f) r->setValueNotifyingHost (v);
        presetChanged.store (true);
    }
}
bool MakinaProcessor::loadUserPresetFile (const File& f)
{
    undo.beginNewTransaction ("Preset");
    if (! doomsday::PresetIO::load (*this, apvts, f)) return false;
    presetName = f.getFileNameWithoutExtension(); currentProgram = -1; presetChanged.store (true);
    return true;
}
bool MakinaProcessor::saveUserPresetAs (const String& name)
{
    String clean;
    if (! io.save (apvts, name, clean)) return false;
    presetName = clean; currentProgram = -1;
    return true;
}

// ------------------------------------------------------------ audio
void MakinaProcessor::gather (mk::Settings& s) const
{
    for (size_t i = 0; i < raw.size(); ++i) s.*(mk::paramInfo[i].field) = raw[i]->load (std::memory_order_relaxed);
}
void MakinaProcessor::prepareToPlay (double sampleRate, int)
{
    rate = sampleRate; activeQuality = wantedQuality();
    gather (settings); engine.set (settings);
    engine.prepare (sampleRate, activeQuality);                       // konczy sie reset(): silnik startuje od razu na wlasciwych ustawieniach
    setLatencySamples (engine.latency());
    panicPending.store (false); presetChanged.store (false);
}
void MakinaProcessor::handleAsyncUpdate()                                  // zmiana QUALITY: bufory powstaja poza watkiem audio
{
    if (rate <= 0.0 || wantedQuality() == activeQuality) return;
    suspendProcessing (true);
    { const ScopedLock sl (getCallbackLock()); activeQuality = wantedQuality(); engine.prepare (rate, activeQuality); }
    suspendProcessing (false);
}
void MakinaProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer& midi)
{
    ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    for (int ch = 2; ch < buffer.getNumChannels(); ++ch) buffer.clear (ch, 0, n);
    if (buffer.getNumChannels() < 2 || rate <= 0.0) { buffer.clear(); return; }
    if (panicPending.exchange (false)) engine.reset();
    if (presetChanged.exchange (false)) engine.softStop();
    gather (settings); engine.set (settings);

    double bpm, ppq;
    doomsday::PresetIO::hostTime (getPlayHead(), bpm, ppq);
    bool playing = false;
    if (auto* ph = getPlayHead()) if (auto pos = ph->getPosition()) playing = pos->getIsPlaying() && pos->getPpqPosition().hasValue();
    if (! (bpm > 20.0 && bpm < 400.0)) bpm = 170.0;
    engine.transport (playing, ppq, bpm);

    auto* L = buffer.getWritePointer (0); auto* R = buffer.getWritePointer (1);
    int pos = 0;
    auto renderTo = [&] (int end) { if (end > pos) { engine.process (L + pos, R + pos, end - pos); pos = end; } };
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        renderTo (jlimit (0, n, meta.samplePosition));
        if (m.isNoteOn())            engine.noteOn (m.getNoteNumber(), m.getFloatVelocity());
        else if (m.isNoteOff())      engine.noteOff (m.getNoteNumber());
        else if (m.isPitchWheel())   engine.pitchBend ((float) (m.getPitchWheelValue() - 8192) / 8192.f);
        else if (m.isAllNotesOff() || m.isAllSoundOff()) engine.allNotesOff();
    }
    renderTo (n);
    const float pk = buffer.getMagnitude (0, n);
    if (pk > peak.load()) peak.store (pk);
    voices.store (engine.playingVoices());
}

AudioProcessorEditor* MakinaProcessor::createEditor() { return new MakinaEditor (*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new MakinaProcessor(); }
