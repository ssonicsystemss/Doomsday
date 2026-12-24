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
    apvts.state.addListener (this);
    apvts.state.setProperty ("distFormat", 2, nullptr);
    rebuildMods(); rebuildCurves(); rebuildVersions();
}
G4Processor::~G4Processor() { apvts.state.removeListener (this); }

void G4Processor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, samplesPerBlock);
    runner = {};
    activeMidiNote = -1; activeMidiChannel = 0; activeEngineNote = -1;
    setLatencySamples (engine.latency());
}

void G4Processor::processBlock (AudioBuffer<float>& buffer, MidiBuffer& midi)
{
    ScopedNoDenormals nd;
    // Keep every published object alive for this entire callback, even if the UI
    // replaces it while a long render is in progress.
    const auto sampleRead = samples.readScope();
    const auto curveRead = curves.readScope();
    const auto modRead = mods.readScope();
    const auto morphRead = morphBank.readScope();
    for (size_t i = 0; i < ptr.size(); ++i) frame.v[i] = ptr[i]->load (std::memory_order_relaxed);
    if (frame.on (P::vsMorphOn))
        if (const auto* mb = morphBank.audio())
        {
            // MORPH: the blend of two stored versions replaces the knobs (the modulation runs on top of it)
            const float target = frame[P::vsMorph], a = 1.f - std::exp (-(float) buffer.getNumSamples() / (float) (getSampleRate() > 0.0 ? getSampleRate() : 48000.0) / 0.02f);
            morphT = morphInit ? morphT + a * (target - morphT) : target; morphInit = true;
            mb->apply (frame.idx (P::vsMorphA), frame.idx (P::vsMorphB), morphT, frame);
        }
    double bpm = frame[P::tempoLocal], ppq = 0.0; bool playing = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) bpm = *b;
            if (auto q = pos->getPpqPosition()) { ppq = *q; playing = pos->getIsPlaying(); }
        }
    engine.setTempo (bpm);
    for (int c = 2; c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, buffer.getNumSamples());
    for (int k = 0; k < lane::numSlots; ++k) engine.samples[(size_t) k] = samples.audio (k);
    engine.curves = curves.audio();
    const int shift = keyShift.load (std::memory_order_relaxed);
    // the LFOs (Runner) step the parameters every 32 samples around the engine calls
    const auto* ms = mods.audio();
    const double fs = getSampleRate() > 0.0 ? getSampleRate() : 48000.0;
    auto render = [&] (int from, int n)
    {
        runner.run (frame, ms, fs, bpm, ppq + from / fs * bpm / 60.0, playing, from, n,
                    [&] (const Frame& f, int s, int len) { engine.process (f, buffer, s, len); });
    };
    int pos = 0;
    for (const auto meta : midi)                                       // split the block at every note (sample-accurate hits)
    {
        const int at = jlimit (0, buffer.getNumSamples(), meta.samplePosition);
        if (at > pos) { render (pos, at - pos); pos = at; }
        const auto m = meta.getMessage();
        if (m.isNoteOn())
        {
            activeMidiNote = m.getNoteNumber();
            activeMidiChannel = m.getChannel();
            activeEngineNote = jlimit (0, 127, activeMidiNote - shift);
            engine.noteOn (activeEngineNote, m.getFloatVelocity());
            runner.hit();
        }
        else if (m.isNoteOff())
        {
            // A late NOTE OFF from the choked hit (or a different MIDI channel) must not
            // close the current hit's RISE window. Use the note mapping at NOTE ON.
            if (m.getNoteNumber() == activeMidiNote && m.getChannel() == activeMidiChannel)
            {
                engine.noteOff (activeEngineNote);
                runner.noteOff();
                activeMidiNote = -1; activeMidiChannel = 0; activeEngineNote = -1;
            }
        }
        else if (m.isAllNotesOff() || m.isAllSoundOff())
        {
            engine.allOff();
            runner.noteOff();
            activeMidiNote = -1; activeMidiChannel = 0; activeEngineNote = -1;
        }
    }
    if (pos < buffer.getNumSamples()) render (pos, buffer.getNumSamples() - pos);
    for (int c = 0; c < 2; ++c)
    {
        const float m = buffer.getMagnitude (c, 0, buffer.getNumSamples());
        if (m > outPeak[c].load (std::memory_order_relaxed)) outPeak[c].store (m, std::memory_order_relaxed);
    }
}

void G4Processor::laneLoadSample (int slot, const File& f, std::function<void (bool, String)> done)
{
    samples.loadAsync (slot, f, [this, slot, done] (bool ok, String err)
    {
        if (ok)
        {
            step ("Load sample");
            patch::setParam (apvts, lane::param (slot, lane::Source), (float) lane::Sample, &undo);
            if (patch::name (apvts, slot).startsWith ("LANE ")) patch::rename (apvts, slot, samples.name (slot).toUpperCase().substring (0, 12), &undo);
        }
        if (done) done (ok, err);
    });
}

ValueTree G4Processor::fullState()
{
    patch::syncTree (apvts);
    auto st = apvts.copyState();
    st.removeChild (st.getChildWithName ("SAMPLES"), nullptr);
    st.appendChild (samples.toTree(), nullptr);
    st.setProperty ("format", 1, nullptr);                                // the 4GE v1.0 state format (versioned separately from 4GE OLD)
    st.setProperty ("distFormat", 2, nullptr);                            // (the DISTORTION MODULE: Presets/DistState.h migrate)
    return st;
}
void G4Processor::restoreState (const ValueTree& in)
{
    auto t = in.createCopy();
    samples.fromTree (t.getChildWithName ("SAMPLES"));
    t.removeChild (t.getChildWithName ("SAMPLES"), nullptr);
    curves::migrate (t);                                                  // (an old state: its distortion -> STAGE 1; missing parameters = defaults)
    apvts.replaceState (t);
    rebuildMods(); rebuildCurves(); rebuildVersions();
    undo.clearUndoHistory();
    factoryIndex = -1;
}

bool G4Processor::savePreset (const File& f)
{
    auto st = fullState();
    st.removeProperty ("keyShift", nullptr); st.removeProperty ("presetName", nullptr);
    if (! presets::save (st, f)) return false;
    presetName = f.getFileNameWithoutExtension();
    factoryIndex = -1;
    return true;
}
bool G4Processor::loadPreset (const File& f)
{
    auto t = presets::load (f);
    if (! t.isValid() || ! t.hasType (apvts.state.getType())) return false;
    t.removeProperty ("keyShift", nullptr);                               // the keyboard is a user setting, never part of a preset
    restoreState (t);
    presetName = f.getFileNameWithoutExtension();
    factoryIndex = -1;
    return true;
}

void G4Processor::getStateInformation (MemoryBlock& dest)
{
    auto st = fullState();
    st.setProperty ("keyShift", keyShift.load(), nullptr);
    st.setProperty ("presetName", presetName, nullptr);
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
            restoreState (t);
        }
}

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new G4Processor(); }
