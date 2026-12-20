#include "PluginProcessor.h"
#include "GUI/PluginEditor.h"

using namespace juce;
using namespace g4;

AudioProcessorValueTreeState::ParameterLayout G4Processor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout l;
    for (int i = 0; i < P::count; ++i)
    {
        const auto& d = def (i);
        switch (d.kind)
        {
            case Kind::Float:
            {
                NormalisableRange<float> r (d.min, d.max);
                if (d.centre != 0.f && d.centre > d.min && d.centre < d.max) r.setSkewForCentre (d.centre);     // (centre 0 = linear, as the registry says)
                auto attr = AudioParameterFloatAttributes().withAutomatable (! d.has (FNoAuto))
                                .withStringFromValueFunction ([i] (float v, int) { return formatValue (def (i), v); })
                                .withValueFromStringFunction ([i] (const String& t) { return parseValue (def (i), t); });
                l.add (std::make_unique<AudioParameterFloat> (ParameterID { d.id, 1 }, d.name, r, d.def, attr));
                break;
            }
            case Kind::Bool:   l.add (std::make_unique<AudioParameterBool> (ParameterID { d.id, 1 }, d.name, d.def > 0.5f, AudioParameterBoolAttributes().withAutomatable (! d.has (FNoAuto)))); break;
            case Kind::Choice: l.add (std::make_unique<AudioParameterChoice> (ParameterID { d.id, 1 }, d.name, d.choices(), (int) d.def, AudioParameterChoiceAttributes().withAutomatable (! d.has (FNoAuto)))); break;
        }
    }
    return l;
}

G4Processor::G4Processor()
    : AudioProcessor (BusesProperties().withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, &undo, "FOURGE1", createLayout())
{
    for (int i = 0; i < P::count; ++i) ptr[(size_t) i] = apvts.getRawParameterValue (def (i).id);
    frame = Frame::defaults();
}

void G4Processor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, samplesPerBlock);
    setLatencySamples (engine.latency());
}

void G4Processor::processBlock (AudioBuffer<float>& buffer, MidiBuffer& midi)
{
    ScopedNoDenormals nd;
    for (size_t i = 0; i < ptr.size(); ++i) frame.v[i] = ptr[i]->load (std::memory_order_relaxed);
    double bpm = frame[P::tempoLocal];
    if (auto* ph = getPlayHead()) if (auto pos = ph->getPosition()) if (auto b = pos->getBpm()) bpm = *b;
    engine.setTempo (bpm);
    for (int c = 2; c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, buffer.getNumSamples());
    const int shift = keyShift.load (std::memory_order_relaxed);
    int pos = 0;
    for (const auto meta : midi)                                       // split the block at every note (sample-accurate hits)
    {
        const int at = jlimit (0, buffer.getNumSamples(), meta.samplePosition);
        if (at > pos) { engine.process (frame, buffer, pos, at - pos); pos = at; }
        const auto m = meta.getMessage();
        const int note = jlimit (0, 127, m.getNoteNumber() - shift);
        if (m.isNoteOn()) engine.noteOn (note, m.getFloatVelocity());
        else if (m.isNoteOff()) engine.noteOff (note);
        else if (m.isAllNotesOff() || m.isAllSoundOff()) engine.allOff();
    }
    if (pos < buffer.getNumSamples()) engine.process (frame, buffer, pos, buffer.getNumSamples() - pos);
    for (int c = 0; c < 2; ++c)
    {
        const float m = buffer.getMagnitude (c, 0, buffer.getNumSamples());
        if (m > outPeak[c].load (std::memory_order_relaxed)) outPeak[c].store (m, std::memory_order_relaxed);
    }
}

bool G4Processor::savePreset (const File& f)
{
    patch::syncTree (apvts);
    auto st = apvts.copyState();
    st.setProperty ("format", 1, nullptr);
    if (! presets::save (st, f)) return false;
    presetName = f.getFileNameWithoutExtension();
    return true;
}
bool G4Processor::loadPreset (const File& f)
{
    auto t = presets::load (f);
    if (! t.isValid() || ! t.hasType (apvts.state.getType())) return false;
    t.removeProperty ("keyShift", nullptr);                               // the keyboard is a user setting, never part of a preset
    apvts.replaceState (t);
    undo.clearUndoHistory();
    presetName = f.getFileNameWithoutExtension();
    return true;
}

void G4Processor::getStateInformation (MemoryBlock& dest)
{
    auto st = apvts.copyState();
    st.setProperty ("keyShift", keyShift.load(), nullptr);
    st.setProperty ("presetName", presetName, nullptr);
    st.setProperty ("format", 1, nullptr);                                // the 4GE v1.0 state format (versioned separately from 4GE OLD)
    if (auto xml = st.createXml()) copyXmlToBinary (*xml, dest);
}
void G4Processor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto t = ValueTree::fromXml (*xml);
            keyShift.store (jlimit (-48, 48, (int) t.getProperty ("keyShift", 24)));
            presetName = t.getProperty ("presetName", "INIT").toString();
            apvts.replaceState (t);
            undo.clearUndoHistory();
        }
}

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new G4Processor(); }
