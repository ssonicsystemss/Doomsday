// =====================================================================
//  4GE v1.0 - RenderTest: the checks of every stage (REBUILD_V1.md 6). Usage: RenderTest <outdir>
//  Stage 1 (CORE): frozen parameter IDs, 32 lane slots, ADD / DELETE / DUPLICATE / RENAME / MOVE (slots never move), MIDI on the
//  keyboard (+24), SINE lane timing / pitch / AHDSR, MUTE / SOLO / ENABLE, SYNC FREE / BPM / NOTE / LANE, block-size independence,
//  the choke, state save / load, every lane control moves the sound, the editor opens / closes (snapshot PNG).
// =====================================================================
#include "../Source/PluginProcessor.h"
#include "../Source/GUI/PluginEditor.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <cstdio>
#include <chrono>

using namespace juce;
using namespace g4;

static int failures = 0;
static File stabilityReport; // Set for CI runs, survive stdout capture problems.
static void check (bool ok, const String& what, const String& info = {})
{
    std::printf ("%-90s %s %s\n", what.toRawUTF8(), ok ? "OK" : "FAIL", info.toRawUTF8());
    std::fflush (stdout);
    if (stabilityReport != File())
        stabilityReport.appendText (what + ": " + (ok ? "OK" : "FAIL") + " " + info + "\n");
    if (! ok) ++failures;
}
static constexpr double SR = 44100.0;
using Events = std::vector<std::pair<int, MidiMessage>>;

static AudioBuffer<float> render (G4Processor& p, const Events& ev, double seconds, int block = 512)
{
    p.prepareToPlay (SR, block);
    const int total = (int) (seconds * SR);
    AudioBuffer<float> out (2, total), buf (2, block);
    for (int pos = 0; pos < total; pos += block)
    {
        const int n = std::min (block, total - pos);
        buf.setSize (2, n, false, false, true); buf.clear();
        MidiBuffer mb;
        for (auto& [at, m] : ev) if (at >= pos && at < pos + n) mb.addEvent (m, at - pos);
        p.processBlock (buf, mb);
        for (int c = 0; c < 2; ++c) out.copyFrom (c, pos, buf, c, 0, n);
    }
    return out;
}
static double rms (const AudioBuffer<float>& b, double fromMs, double lenMs)
{
    const int a = (int) (fromMs * SR / 1000.0), n = std::max (1, (int) (lenMs * SR / 1000.0));
    double s = 0; int c = 0;
    for (int i = a; i < std::min (b.getNumSamples(), a + n); ++i) { const double x = b.getSample (0, i); s += x * x; ++c; }
    return c > 0 ? std::sqrt (s / c) : 0.0;
}
static double diffDb (const AudioBuffer<float>& a, const AudioBuffer<float>& b)
{
    double d = 0, r = 0;
    for (int c = 0; c < 2; ++c) for (int i = 0; i < std::min (a.getNumSamples(), b.getNumSamples()); ++i) { const double x = a.getSample (c, i) - b.getSample (c, i); d += x * x; r += (double) b.getSample (c, i) * b.getSample (c, i); }
    return 10.0 * std::log10 ((d + 1e-30) / (r + 1e-30));
}
// pitch by zero crossings over a window (ms)
static double pitchAt (const AudioBuffer<float>& b, double fromMs, double lenMs)
{
    const int a = (int) (fromMs * SR / 1000.0), n = (int) (lenMs * SR / 1000.0);
    int first = -1, last = -1, cnt = 0;
    for (int i = a + 1; i < a + n && i < b.getNumSamples(); ++i)
        if (b.getSample (0, i - 1) < 0.f && b.getSample (0, i) >= 0.f) { if (first < 0) first = i; last = i; ++cnt; }
    return cnt > 1 ? (cnt - 1) * SR / (last - first) : 0.0;
}
static float peak (const AudioBuffer<float>& b) { return std::max (b.getMagnitude (0, 0, b.getNumSamples()), b.getMagnitude (1, 0, b.getNumSamples())); }
static String lid (int slot, const char* field) { return "l" + String (slot + 1) + "_" + field; }

// Targeted regressions for the first stabilization pass. These are also run by the full suite.
static void stabilityChecks()
{
    {
        namespace d = g4::dsp::dist;
        d::ModCook m; m.on = true; m.os = g4::dist::Os8;
        auto& c = m.st[0]; c.on = true; c.algo = g4::dist::Downsample;
        c.holdInc = 0.37f; c.preHp = d::svf (352800.0, 170.f, 0.4f, true);
        c.dc = true; m.dcA = 0.999f;
        d::ModState actual, reference;
        float difference = 0.f;
        for (int i = 0; i < 2048; ++i)
        {
            const float x = 0.7f * std::sin (0.13f * i) + 0.15f * std::cos (0.7f * i);
            float a, b;
            reference.up8.run (x, a, b);
            const float ya = d::runStages (m, reference, a);
            const float yb = d::runStages (m, reference, b);
            const float expected = reference.down8.run (ya, yb);
            difference = std::max (difference, std::abs (d::run (m, actual, x) - expected));
        }
        check (difference < 1.e-7f, "STABILITY: 8x distortion advances state in chronological order", String (difference, 9));
    }
    {
        namespace d = g4::dsp::dist;
        bool aligned = true;
        for (int mode : std::array<int, 5> { -1, g4::dist::OsOff, g4::dist::Os2, g4::dist::Os4, g4::dist::Os8 })
            for (int offset = 0; offset < 4; ++offset)
            {
                d::ModCook m; m.on = mode >= 0; m.os = mode;
                d::ModState state; d::Alignment delay;
                double sum = 0.0, moment = 0.0; int at = -1; float pk = 0.f;
                for (int i = 0; i < 512; ++i)
                {
                    const float x = i == offset ? 1.f : 0.f;
                    const float y = delay.run (m, m.on ? d::run (m, state, x) : x);
                    sum += y; moment += (i - offset) * y;
                    if (std::abs (y) > pk) { pk = std::abs (y); at = i - offset; }
                }
                aligned &= std::abs (sum - 1.0) < 1.e-5
                           && std::abs (moment / sum - d::alignedLatency) < 1.e-4
                           && at == d::alignedLatency;
            }
        check (aligned, "STABILITY: all distortion oversampling modes and bypass share the same impulse delay");
    }
    {
        auto pp = std::make_unique<G4Processor>(); auto& p = *pp;
        const int k = p.laneAdd (lane::Audio, lane::Sample, "Sample test");
        auto data = std::make_shared<samples::Data>();
        data->rate = 48000.0; data->name = "fixture"; data->x = { 0.f, 0.5f, -0.75f, 0.25f, 0.f };
        p.samples.set (k, data);
        const auto saved = lanepresets::capture (p.apvts, k, p.samples.get (k));
        auto xml = saved.createXml();
        const auto parsed = juce::ValueTree::fromXml (*xml);
        auto qq = std::make_unique<G4Processor>(); auto& q = *qq;
        q.laneAdd();
        const int inserted = q.laneInsertPreset (parsed);
        const auto recovered = inserted >= 0 ? q.samples.get (inserted) : nullptr;
        bool ok = inserted == 1 && recovered != nullptr && recovered->x == data->x
                  && recovered->rate == data->rate && recovered->name == data->name
                  && (int) patch::getParam (q.apvts, lane::param (inserted, lane::Source)) == lane::Sample;
        const auto project = p.samples.toTree();
        q.samples.fromTree (project);
        const auto restored = q.samples.get (k);
        ok &= restored != nullptr && restored->x == data->x && restored->rate == data->rate;
        auto corrupt = parsed.createCopy();
        corrupt.getChildWithName ("S").setProperty ("n", 2000000000, nullptr);
        const auto before = patch::ordered (q.apvts).size();
        ok &= q.laneInsertPreset (corrupt) < 0 && patch::ordered (q.apvts).size() == before;
        auto legacy = parsed.createCopy(); legacy.removeChild (legacy.getChildWithName ("S"), nullptr);
        const int old = q.laneInsertPreset (legacy);
        ok &= old >= 0 && q.samples.get (old) == nullptr;
        check (ok, "STABILITY: lane preset embeds sample, project format remains readable, invalid sample is rejected");
    }
    {
        auto pp = std::make_unique<G4Processor>(); auto& p = *pp;
        const int sound = p.laneAdd();
        p.setP (lid (sound, "sync"), (float) lane::Note);
        p.setP (lid (sound, "release"), 15.f);
        const int ctl = p.laneAdd (lane::Control);
        p.setP (lid (ctl, "sync"), (float) lane::Note);
        p.setP (lid (ctl, "length"), 400.f);
        p.setP (lid (ctl, "ctl_end"), (float) lane::EndDrop);
        auto a = p.ctrlAssign (ctl, mods::indexOf (lid (sound, "tune")));
        a.setProperty ("min", 0.f, nullptr); a.setProperty ("max", 24.f, nullptr);
        const Events baseline { { 0, MidiMessage::noteOn (1, 57, 1.f) },
                                { 4096, MidiMessage::noteOn (1, 60, 1.f) },
                                { 22016, MidiMessage::noteOff (1, 60) } };
        Events overlaps = baseline;
        overlaps.insert (overlaps.begin() + 2, { 8192, MidiMessage::noteOff (1, 57) });
        overlaps.insert (overlaps.begin() + 3, { 12288, MidiMessage::noteOff (2, 60) });
        const auto expected = render (p, baseline, 0.65);
        const auto actual = render (p, overlaps, 0.65);
        check (rms (expected, 320, 100) > 0.1 && rms (actual, 560, 60) < 0.01
               && diffDb (actual, expected) < -80.0,
               "STABILITY: old note-off and wrong channel cannot release the current NOTE/RISE hit",
               "difference " + String (diffDb (actual, expected), 1) + " dB, held RMS "
               + String (rms (expected, 320, 100), 5) + ", released RMS " + String (rms (actual, 560, 60), 5));
    }
    {
        auto pp = std::make_unique<G4Processor>(); auto& p = *pp; const int audible = p.laneAdd(), silent = p.laneAdd();
        p.setP (lid (audible, "length"), 300.f);
        p.setP (lid (silent, "solo"), 1.f);
        p.setP (lid (silent, "enable"), 0.f);
        const Events note { { 0, MidiMessage::noteOn (1, 57, 1.f) } };
        const auto disabled = render (p, note, 0.2);
        p.setP (lid (silent, "enable"), 1.f);
        p.setP (lid (silent, "mute"), 1.f);
        const auto muted = render (p, note, 0.2);
        check (rms (disabled, 20, 100) > 0.1 && diffDb (disabled, muted) < -80.0,
               "STABILITY: disabled or muted SOLO lane cannot silence other lanes",
               "RMS " + String (rms (disabled, 20, 100), 5) + ", difference " + String (diffDb (disabled, muted), 1) + " dB");
    }
    {
        auto pp = std::make_unique<G4Processor>(); auto& p = *pp;
        const int original = p.laneAdd (lane::Audio, lane::Sample, "Imported");
        auto data = std::make_shared<samples::Data>();
        data->x = { 0.f, 0.5f, -0.5f, 0.f }; data->rate = 44100.0; data->name = "fixture";
        p.samples.set (original, data);
        p.setP ("tempo_local", 173.f); p.setP ("master_gain", -19.f);
        p.setP ("kp_eq_on", 1.f); p.setP ("kp_eq_gain", 8.f);
        p.setP ("macro_4", 0.8f); p.keyShift = 12;
        p.loadFactory (factory::Style::Raw2016);
        const auto rows = patch::ordered (p.apvts);
        const auto val = [&] (int id) { return patch::getParam (p.apvts, id); };
        bool raw = rows.size() == 6 && p.presetName == "RAW 2016" && p.factoryIndex == 1;
        if (raw)
        {
            const int punch = rows[1], sub = rows[3], crack = rows[4], air = rows[5];
            raw &= patch::name (p.apvts, crack) == "CRACK" && patch::name (p.apvts, air) == "AIR"
                   && val (lane::param (crack, lane::Source)) == lane::Saw
                   && val (lane::param (air, lane::Source)) == lane::Noise
                   && val (lane::param (crack, lane::Sync)) == lane::LaneSync
                   && val (lane::param (crack, lane::SyncLane)) == punch
                   && val (dist::stage (crack, 2, dist::SOn)) > 0.5f
                   && val (lane::proc (sub, lane::D1On)) < 0.5f
                   && val (lane::sp (sub, lane::Send)) < 0.0001f;
        }
        raw &= val (P::kpEqOn) < 0.5f && std::abs (val (P::macro4)) < 0.0001f
               && std::abs (val (P::tempoLocal) - 173.f) < 0.001f
               && p.keyShift.load() == 12 && p.samples.get (original) == nullptr;
        check (raw, "FACTORY: RAW has tonal linked CRACK, independent AIR and clean SUB; no inherited FX");
        const bool undone = p.undo.undo();
        const auto back = patch::ordered (p.apvts);
        const auto recovered = p.samples.get (original);
        check (undone && back.size() == 1 && recovered == data && p.presetName == "INIT"
               && val (lane::param (original, lane::Source)) == lane::Sample
               && std::abs (val (P::masterGain) + 19.f) < 0.001f
               && std::abs (val (P::macro4) - 0.8f) < 0.001f,
               "FACTORY: undo restores previous sample, macro, master and preset selection");
        const bool redone = p.undo.redo();
        check (redone && p.presetName == "RAW 2016" && patch::ordered (p.apvts).size() == 6
               && p.samples.get (original) == nullptr, "FACTORY: redo returns to RAW without old sample");
        p.loadFactory (factory::Style::Euphoric2012);
        const auto euphoric = patch::ordered (p.apvts);
        bool clean = euphoric.size() == 5 && p.presetName == "EUPHORIC 2012";
        if (clean)
        {
            const int ck = euphoric[4];
            clean &= val (lane::param (ck, lane::Source)) == lane::Noise
                     && val (dist::stage (ck, 2, dist::SOn)) < 0.5f
                     && val (lane::param (ck, lane::Sync)) == lane::Free;
        }
        p.newKick();
        check (clean && p.factoryIndex == 0 && val (P::kpSatOn) < 0.5f && val (P::kpClOn) < 0.5f
               && std::abs (val (P::masterGain) - def (P::masterGain).def) < 0.001f,
               "FACTORY: EUPHORIC and NEW KICK replace RAW settings cleanly");
    }
    {
        AudioReaders readers;
        bool guarded = readers.idle();
        {
            const auto one = readers.enter();
            guarded &= ! readers.idle();
            { const auto two = readers.enter(); guarded &= ! readers.idle(); }
            guarded &= ! readers.idle();
        }
        check (guarded && readers.idle(), "STABILITY: read scopes retain snapshots until the final reader leaves");
    }
}

// Offline synthetic probes: compare the cached module against its original cooker
// sample for sample, including parameter and CUSTOM curve changes.
static void configureStressDist (Frame& f, int module)
{
    f[dist::onParam (module)] = 1.f;
    f[dist::param (module, dist::Auto)] = 1.f;
    f[dist::param (module, dist::Os)] = (float) dist::Os8;
    for (int s = 0; s < dist::numStages; ++s)
    {
        auto set = [&] (int field, float value) { f[dist::stage (module, s, field)] = value; };
        set (dist::SOn, 1.f); set (dist::SType, (float) (s == 0 ? dist::Soft : s == 1 ? dist::Tube : dist::Diode));
        set (dist::SDrive, 9.f + s); set (dist::SOut, -6.f); set (dist::SMix, 0.8f);
        set (dist::SPreHp, 60.f); set (dist::SPostLp, 18000.f);
    }
}

static void performanceChecks()
{
    namespace d = g4::dsp::dist;
    Frame f = Frame::defaults();
    auto curves = std::make_unique<d::CurveSet>();
    auto cached = std::make_unique<std::array<d::ModuleCookCache, dist::numModules>>();
    auto originalShapes = std::make_unique<std::array<d::ShapeCache, dist::numModules * dist::numStages>>();
    auto cachedShapes = std::make_unique<std::array<d::ShapeCache, dist::numModules * dist::numStages>>();
    bool identical = true;
    float worst = 0.f;
    for (int k = 0; k < dist::numModules; ++k)
    {
        configureStressDist (f, k);
        d::ModState a, b;
        const int shapeIndex = k * dist::numStages;
        for (int scenario = 0; scenario < 12; ++scenario)
        {
            if (scenario == 3) f[dist::stage (k, 0, dist::SDrive)] += 4.f;
            if (scenario == 4) f[dist::stage (k, 1, dist::SChar)] = 0.9f;
            if (scenario == 5) f[dist::param (k, dist::Os)] = (float) dist::Os2;
            if (scenario == 6) f[dist::stage (k, 0, dist::SType)] = (float) dist::Custom;
            if (scenario == 7 || scenario == 8)
            {
                curves->has[(size_t) shapeIndex] = true;
                curves->odd[(size_t) shapeIndex] = true;
                for (int i = 0; i <= d::Table::size; ++i)
                    curves->tables[(size_t) shapeIndex].y[(size_t) i] =
                        (2.f * i / d::Table::size - 1.f) * (scenario == 7 ? 0.25f : 0.75f);
            }
            if (scenario == 9) f[dist::onParam (k)] = 0.f;
            if (scenario == 10) f[dist::onParam (k)] = 1.f;
            if (scenario == 11) f[dist::stage (k, 0, dist::SType)] = (float) dist::Hard;
            const double fs = scenario == 2 ? 384000.0 : 192000.0;
            const auto ref = d::cookModule (f, k, fs, curves.get(), originalShapes->data() + shapeIndex);
            const auto opt = (*cached)[(size_t) k].get (f, k, fs, curves.get(), cachedShapes->data() + shapeIndex);
            for (int i = 0; i < 128; ++i)
            {
                const float x = i == 0 ? 0.7f : 0.f;
                const float y = ref.on ? d::run (ref, a, x) : x;
                const float z = opt.on ? d::run (opt, b, x) : x;
                identical &= std::isfinite (y) && std::isfinite (z) && y == z;
                worst = std::max (worst, std::abs (y - z));
            }
        }
    }
    check (identical, "PERF: cached distortion is sample-identical in all 33 modules across 12 scenarios",
           "max error " + String (worst, 9));

    // Exercise the real lane mixer at maximum lane count, 3 distortion stages each,
    // small control-rate buffers, changing one drive and overlapping two voices.
    // Report wall time, but don't fail on a slow shared CI runner.
    for (double sr : { 44100.0, 96000.0 })
    {
        Frame stress = Frame::defaults();
        for (int k = 0; k < lane::numSlots; ++k)
        {
            stress[lane::param (k, lane::FKind)] = (float) lane::Audio;
            stress[lane::param (k, lane::Enable)] = 1.f;
            stress[lane::param (k, lane::Mute)] = 0.f;
            stress[lane::param (k, lane::Source)] = (float) lane::Triangle;
            stress[lane::param (k, lane::Level)] = -36.f;
            stress[lane::param (k, lane::Length)] = 150.f;
            stress[lane::param (k, lane::PStart)] = 12.f;
            stress[lane::param (k, lane::PTime)] = 30.f;
            configureStressDist (stress, k);
        }
        configureStressDist (stress, dist::kickModule);
        auto engine = std::make_unique<g4::dsp::Engine>();
        constexpr int block = 32;
        engine->prepare (sr, block);
        engine->noteOn (33, 1.f);
        AudioBuffer<float> buffer (2, block);
        const int blocks = (int) (0.12 * sr / block);
        bool finite = true; float maximum = 0.f;
        const auto start = std::chrono::steady_clock::now();
        for (int i = 0; i < blocks; ++i)
        {
            if (i == blocks / 2) engine->noteOn (36, 1.f);
            stress[dist::stage (0, 0, dist::SDrive)] = 9.f + (i % 16) * 0.1f;
            engine->process (stress, buffer, 0, block);
            for (int channel = 0; channel < 2; ++channel)
                for (int n = 0; n < block; ++n)
                {
                    const float x = buffer.getSample (channel, n);
                    finite &= std::isfinite (x);
                    maximum = std::max (maximum, std::abs (x));
                }
        }
        const double elapsed = std::chrono::duration<double> (std::chrono::steady_clock::now() - start).count();
        const double audioSeconds = blocks * block / sr;
        check (finite && maximum > 0.001f, "PERF: 32 lanes, 3 stages, 8x + master @ " + String (sr, 0) + " Hz",
               "peak " + String (maximum, 4) + ", processing/audio time " + String (elapsed / audioSeconds, 3) + "x");
    }
}

static int runFullSuite (int argc, char** argv)
{
    const File outDir (argc > 1 ? argv[1] : "/tmp/g4test");
    outDir.createDirectory();
    const Events hit { { 0, MidiMessage::noteOn (1, 57, 1.f) } };
    // demo mode: RenderTest <outdir> --demo -> 4 bars of quarter kicks on D1 at 150 BPM per source + the NEW KICK (A/B for the owner)
    if (argc > 2 && String (argv[2]) == "--demo")
    {
        Events ev;
        const int beat = (int) (SR * 60.0 / 150.0);
        for (int i = 0; i < 16; ++i) { ev.push_back ({ i * beat, MidiMessage::noteOn (1, 26 + 24, 1.f) }); ev.push_back ({ i * beat + beat - 200, MidiMessage::noteOff (1, 26 + 24) }); }
        auto save = [&] (const String& name, G4Processor& q)
        {
            q.setP ("tempo_local", 150.f);
            auto o = render (q, ev, 16 * beat / SR + 0.5);
            const float pk = peak (o); if (pk > 0.89f) o.applyGain (0.89f / pk);
            const File f = outDir.getChildFile (name + ".wav"); f.deleteFile();
            WavAudioFormat wav;
            std::unique_ptr<AudioFormatWriter> w (wav.createWriterFor (new FileOutputStream (f), SR, 2, 24, {}, 0));
            w->writeFromAudioSampleBuffer (o, 0, o.getNumSamples());
            std::printf ("%s peak %.1f dB\n", f.getFullPathName().toRawUTF8(), Decibels::gainToDecibels (pk));
        };
        { G4Processor q; q.newKick(); save ("00_NEW_KICK", q); }
        {   // the same NEW KICK through the stage-4 chains: PUNCH pre EQ + hard clip, TAIL waveshape + asym + post EQ, KICK sat + clip
            G4Processor q; q.newKick();
            const auto r = patch::ordered (q.apvts);
            auto pp = [&] (int k, int fld, float v) { q.setP (def (lane::proc (k, fld)).id, v); };
            const int punch = r[1], tail = r[2];
            pp (punch, lane::PeqOn, 1.f); pp (punch, lane::PeqFreq, 180.f); pp (punch, lane::PeqGain, 4.f);
            pp (punch, lane::D1On, 1.f); q.setP (def (dist::stage (punch, 0, dist::SType)).id, (float) dist::Hard); q.setP (def (dist::stage (punch, 0, dist::SDrive)).id, 14.f); q.setP (def (dist::stage (punch, 0, dist::SOut)).id, -10.f);
            pp (tail, lane::D1On, 1.f); q.setP (def (dist::stage (tail, 0, dist::SDrive)).id, 18.f); q.setP (def (dist::stage (tail, 0, dist::SOut)).id, -12.f);
            pp (tail, lane::ClOn, 1.f); pp (tail, lane::ClCeil, -14.f); pp (tail, lane::ClSoft, 0.3f);
            q.setP ("kp_sat_on", 1.f); q.setP ("kp_sat", 0.3f); q.setP ("kp_cl_on", 1.f); q.setP ("kp_cl_ceil", -1.f);
            save ("00b_NEW_KICK_PROCESSED", q);
        }
        {   // NEW KICK + LFOs: TAIL DISTORTION DRIVE (SAW DOWN, 1/16, BPM SYNC) + TAIL TUNE (SINE 1/8, a light wobble)
            G4Processor q; q.newKick();
            const int tail = patch::ordered (q.apvts)[2];
            auto lf = [&] (const String& id, float amount, int shape, int div)
            {
                auto t = mods::makeDefault (mods::indexOf (id));
                t.setProperty ("amount", amount, nullptr); t.setProperty ("sync", true, nullptr); t.setProperty ("div", div, nullptr);
                t.setProperty ("points", mods::toText (g4::dsp::mod::preset (shape)), nullptr);
                mods::add (q.apvts, t, nullptr);
            };
            lf (def (dist::stage (tail, 0, dist::SDrive)).id, 0.4f, g4::dsp::mod::ShSawDown, 6);
            lf (lid (tail, "tune"), 0.03f, g4::dsp::mod::ShSine, 5);
            save ("00c_NEW_KICK_LFO", q);
        }
        {   // NEW KICK through the DISTORTION MODULE: TAIL = SOFT CLIP > ASYMMETRIC (bias) > POST low-pass; KICK = TUBE with a PRE high-pass
            // (the sub stays clean), 8x
            G4Processor q; q.newKick();
            const int tail = patch::ordered (q.apvts)[2];
            auto ds = [&] (int m, int st, int fld, float v) { q.setP (def (dist::stage (m, st, fld)).id, v); };
            ds (tail, 0, dist::SDrive, 16.f); ds (tail, 0, dist::SOut, -6.f);
            ds (tail, 1, dist::SOn, 1.f); ds (tail, 1, dist::SType, (float) dist::Asym); ds (tail, 1, dist::SDrive, 10.f); ds (tail, 1, dist::SBias, 0.35f);
            ds (tail, 1, dist::SPostLp, 7000.f); ds (tail, 1, dist::SOut, -6.f);
            q.setP (def (dist::param (tail, dist::Os)).id, 3.f);
            q.setP ("kp_d_on", 1.f); q.setP ("kd_os", 3.f);
            ds (dist::kickModule, 0, dist::SType, (float) dist::Tube); ds (dist::kickModule, 0, dist::SDrive, 9.f); ds (dist::kickModule, 0, dist::SPreHp, 150.f);
            ds (dist::kickModule, 0, dist::SMix, 0.6f); ds (dist::kickModule, 0, dist::SOut, -3.f);
            save ("00d_NEW_KICK_DISTORTION", q);
        }
        {   // NEW KICK + ENVs: TAIL DRIVE pushed hard at the hit and calmer after 250 ms (DECAY), the TAIL's TUNE a short drop (PLUCK)
            G4Processor q; q.newKick();
            const int tail = patch::ordered (q.apvts)[2];
            auto env = [&] (const String& id, float amount, float timeMs, int shape)
            {
                auto t = mods::makeDefault (mods::indexOf (id), true);
                t.setProperty ("amount", amount, nullptr); t.setProperty ("time", timeMs, nullptr);
                t.setProperty ("points", mods::toText (g4::dsp::mod::envPreset (shape)), nullptr);
                mods::add (q.apvts, t, nullptr);
            };
            env (def (dist::stage (tail, 0, dist::SDrive)).id, 0.35f, 250.f, g4::dsp::mod::EnvDecay);
            env (lid (tail, "tune"), 0.06f, 90.f, g4::dsp::mod::EnvPluck);
            save ("00e_NEW_KICK_ENV", q);
        }
        for (const auto& [name, m] : std::initializer_list<std::pair<const char*, int>> { { "00f_MACRO_GRIT_100", 3 }, { "00g_MACRO_PUNCH_100", 0 }, { "00h_MACRO_TAIL_100", 2 }, { "00i_MACRO_SCREAM_100", 4 } })
        {   // NEW KICK with one of its macros at 100 % (the MACRO SYSTEM)
            G4Processor q; q.newKick(); q.setP (def (macro::param (m)).id, 1.f);
            save (name, q);
        }
        {   // NEW KICK through SATURATION TAPE (AGE 60 %) / TUBE, and with the room (SPACE macro 100 % = REVERB POST + width on CRACK / TAIL), and PRE
            G4Processor a; a.newKick(); a.setP ("kp_sat_on", 1.f); a.setP ("ks_type", 0.f); a.setP ("ks_drive", 14.f); a.setP ("ks_char", 0.6f); save ("00j_SAT_TAPE", a);
            G4Processor b; b.newKick(); b.setP ("kp_sat_on", 1.f); b.setP ("ks_type", 1.f); b.setP ("ks_drive", 14.f); b.setP ("ks_char", 0.7f); save ("00k_SAT_TUBE", b);
            G4Processor c; c.newKick(); c.setP ("macro_8", 1.f); save ("00l_SPACE_POST", c);
            G4Processor d; d.newKick(); d.setP ("macro_8", 1.f); d.setP ("sp_pos", 0.f); d.setP ("kp_d_on", 1.f); d.setP ("kd_s1_drive", 14.f); save ("00m_SPACE_PRE_DIST", d);
        }
        {   // MORPH: version A = NEW KICK, B = NEW KICK with GRIT 100 %, SCREAM 80 %, TAIL 60 % - 16 kicks sweeping A -> B (0 .. 100 %)
            G4Processor q; q.newKick(); q.setP ("tempo_local", 150.f); q.versionStore (0);
            q.setP ("macro_4", 1.f); q.setP ("macro_5", 0.8f); q.setP ("macro_3", 0.6f); q.versionStore (1);
            q.setP ("vs_morph_on", 1.f);
            const int block = 256, total = (int) ((16 * beat) / 1 + 0.5 * SR);
            q.prepareToPlay (SR, block);
            AudioBuffer<float> o (2, total), buf (2, block);
            for (int pos = 0; pos < total; pos += block)
            {
                const int n = std::min (block, total - pos);
                q.setP ("vs_morph", jlimit (0.f, 1.f, (float) (pos / beat) / 15.f));          // one step per kick
                buf.setSize (2, n, false, false, true); buf.clear();
                MidiBuffer mb; for (auto& [at, m] : ev) if (at >= pos && at < pos + n) mb.addEvent (m, at - pos);
                q.processBlock (buf, mb);
                for (int c = 0; c < 2; ++c) o.copyFrom (c, pos, buf, c, 0, n);
            }
            const float pk = peak (o); if (pk > 0.89f) o.applyGain (0.89f / pk);
            const File f = outDir.getChildFile ("00p_MORPH_A_TO_B.wav"); f.deleteFile();
            WavAudioFormat wav;
            std::unique_ptr<AudioFormatWriter> w (wav.createWriterFor (new FileOutputStream (f), SR, 2, 24, {}, 0));
            w->writeFromAudioSampleBuffer (o, 0, o.getNumSamples());
            G4Processor b; b.newKick(); b.setP ("macro_4", 1.f); b.setP ("macro_5", 0.8f); b.setP ("macro_3", 0.6f); save ("00q_MORPH_VERSION_B", b);
        }
        {   // CONTROL lanes (owner 2026-12-21: the first RISE demo "sounds like a normal kick" -> audible ones):
            // a RISE over the second half of each beat (1/4 @ 50 % = 200 .. 400 ms at 150 BPM, EXP) on the TAIL:
            //  00n PITCH = TUNE +12 st (an uplift into the next kick), 00o SWELL = VOLUME up + brighter (EQ HIGH) + more DRIVE
            auto rise = [] (G4Processor& q) { const int c = q.laneAdd (lane::Control, lane::Sine); q.setP (lid (c, "sync_start"), 0.5f); q.setP (lid (c, "ctl_curve"), 1.f); return c; };
            G4Processor a; a.newKick(); { const auto o = patch::ordered (a.apvts); const int c = rise (a); a.ctrlAssign (c, lane::src (o[2], lane::Tune)).setProperty ("max", 12.f, nullptr); }
            save ("00n_RISE_TAIL_PITCH", a);
            G4Processor b; b.newKick(); { const auto o = patch::ordered (b.apvts); const int c = rise (b);
                                          b.setP (def (lane::proc (o[2], lane::PeqOn)).id, 1.f);
                                          b.ctrlAssign (c, lane::param (o[2], lane::Level)).setProperty ("max", -2.f, nullptr);
                                          b.ctrlAssign (c, lane::param (o[2], lane::Sustain)).setProperty ("max", 1.f, nullptr);
                                          b.ctrlAssign (c, lane::proc (o[2], lane::PeqHigh)).setProperty ("max", 12.f, nullptr);
                                          b.ctrlAssign (c, dist::stage (o[2], 0, dist::SDrive)).setProperty ("max", 30.f, nullptr); }
            save ("00o_RISE_TAIL_SWELL", b);
        }
        const char* names[] = { "01_SINE", "02_TRIANGLE", "03_SAW", "04_SQUARE", "05_NOISE" };
        const int types[] = { lane::Sine, lane::Triangle, lane::Saw, lane::Square, lane::Noise };
        for (int i = 0; i < 5; ++i)
        {
            G4Processor q; const int k = q.laneAdd (lane::Audio, types[i]);
            q.setP (lid (k, "length"), types[i] == lane::Noise ? 60.f : 350.f); q.setP (lid (k, "level"), -6.f);
            q.setP (lid (k, "pitch_start"), 36.f); q.setP (lid (k, "pitch_time"), 50.f);
            save (names[i], q);
        }
        return 0;
    }
      // 57 - 24 = MIDI 33 = A1 = 55 Hz

    stabilityChecks();

    // ---- frozen IDs (APPEND ONLY): every line of Tests/param_ids.txt must still be the parameter at that index
    {
        const File f = File (__FILE__).getSiblingFile ("param_ids.txt");
        StringArray ids; f.readLines (ids); ids.removeEmptyStrings();
        bool same = ids.size() <= P::count;
        for (int i = 0; i < ids.size() && same; ++i) same = ids[i] == def (i).id;
        if (same && ids.size() < P::count) { StringArray all; for (int i = 0; i < P::count; ++i) all.add (def (i).id); f.replaceWithText (all.joinIntoString ("\n") + "\n"); }
        check (same, "IDS: the parameter IDs are frozen (append only) - 32 lane slots x " + String (lane::NumFields) + " + globals", String (P::count) + " params");
    }
    // ---- INIT = silent; a SINE lane plays the note (keyboard +24), START / LENGTH / RELEASE on the kick's time
    {
        G4Processor p;
        check (peak (render (p, hit, 0.3)) < 1e-6f, "INIT: an empty patch is silent");
        const int k = p.laneAdd();
        p.setP (lid (k, "start"), 50.f); p.setP (lid (k, "length"), 150.f); p.setP (lid (k, "release"), 10.f);
        const auto o = render (p, hit, 0.5);
        const double f = pitchAt (o, 80, 100);
        const bool before = rms (o, 0, 48) < 1e-6, after = rms (o, 300, 150) < 1e-3, during = rms (o, 80, 100) > 0.3;
        check (k == 0 && std::abs (f - 55.0) < 1.0 && before && after && during, "LANE: SINE on the note (old C2 plays on C4), START / LENGTH / RELEASE",
               String (f, 2) + " Hz" + (before ? "" : " BEFORE!") + (after ? "" : " AFTER!") + (during ? "" : " QUIET!"));
    }
    // ---- PITCH: a drop from START to END over TIME; CONSTANT KEY ignores the played note; RANGE scales the drop
    {
        G4Processor p; const int k = p.laneAdd();
        p.setP (lid (k, "pitch_start"), 36.f); p.setP (lid (k, "pitch_time"), 60.f);
        const auto o = render (p, hit, 0.5);
        const double early = pitchAt (o, 2, 12), late = pitchAt (o, 300, 100);
        p.setP (lid (k, "pitch_range"), 0.f);
        const double flat = pitchAt (render (p, hit, 0.3), 2, 60);
        G4Processor q; const int kq = q.laneAdd(); q.setP (lid (kq, "pitch_mode"), 1.f); q.setP (lid (kq, "key"), 7.f + 12.f);   // G1 = 49 Hz
        const double key = pitchAt (render (q, { { 0, MidiMessage::noteOn (1, 70, 1.f) } }, 0.4), 100, 200);
        check (early > 3 * 55.0 && std::abs (late - 55.0) < 1.0 && std::abs (flat - 55.0) < 3.0 && std::abs (key - 49.0) < 1.0,
               "PITCH: START -> END drop, RANGE 0 = no drop, CONSTANT KEY plays its key",
               String (early, 0) + " -> " + String (late, 1) + " Hz, range 0: " + String (flat, 1) + ", key G1: " + String (key, 1));
    }
    // ---- AHDSR on the lane's time
    {
        G4Processor p; const int k = p.laneAdd();
        p.setP (lid (k, "start"), 20.f); p.setP (lid (k, "attack"), 40.f); p.setP (lid (k, "hold"), 30.f); p.setP (lid (k, "decay"), 60.f); p.setP (lid (k, "sustain"), 0.25f);
        const auto o = render (p, hit, 0.5);
        const double atk = rms (o, 25, 8), top = rms (o, 70, 15), sus = rms (o, 300, 50);
        check (atk < 0.5 * top && std::abs (sus / top - 0.25) < 0.05, "ENV: ATTACK from the lane's START, HOLD, DECAY to SUSTAIN", String (atk / top, 2) + " / 1 / " + String (sus / top, 2));
    }
    // ---- MUTE / SOLO / ENABLE / DUPLICATE / DELETE / MOVE / 32 slots
    {
        G4Processor p; const int a = p.laneAdd(); p.setP (lid (a, "pitch_start"), 12.f); p.setP ("master_gain", -12.f);
        const auto one = render (p, hit, 0.4);
        const int b = p.laneDuplicate (a);
        const auto two = render (p, hit, 0.4);
        AudioBuffer<float> half (two); half.applyGain (0.5f);
        const bool dup = b == 1 && diffDb (half, one) < -100.0 && patch::name (p.apvts, b).endsWith (" 2");
        if (! dup) { std::printf ("   dup: slot %d, %.1f dB, name %s rms %.4f %.4f\n", b, diffDb (half, one), patch::name (p.apvts, b).toRawUTF8(), rms (one, 10, 100), rms (two, 10, 100)); for (int f = 0; f < lane::NumFields; ++f) if (patch::getParam (p.apvts, lane::param (a, f)) != patch::getParam (p.apvts, lane::param (b, f))) std::printf ("   field %d %f %f\n", f, patch::getParam (p.apvts, lane::param (a, f)), patch::getParam (p.apvts, lane::param (b, f))); }
        p.setP (lid (b, "mute"), 1.f); const auto mu = render (p, hit, 0.4);
        p.setP (lid (b, "mute"), 0.f); p.setP (lid (b, "solo"), 1.f); const auto so = render (p, hit, 0.4);
        p.setP (lid (b, "solo"), 0.f); p.setP (lid (a, "enable"), 0.f); const auto en = render (p, hit, 0.4);
        const bool ms = diffDb (mu, one) < -100.0 && diffDb (so, one) < -100.0 && diffDb (en, one) < -100.0;
        p.laneRename (a, "PUNCH"); p.laneMove (b, 0);
        const auto ord = patch::ordered (p.apvts);
        const bool mv = ord.size() == 2 && ord[0] == b && ord[1] == a && patch::name (p.apvts, a) == "PUNCH";
        p.laneRemove (a);
        const bool del = ! patch::used (p.apvts, a) && std::abs (patch::getParam (p.apvts, lane::param (a, lane::PStart))) < 1e-3f;
        if (! del) std::printf ("   del: used %d pstart %.4f\n", (int) patch::used (p.apvts, a), patch::getParam (p.apvts, lane::param (a, lane::PStart)));
        p.undo.undo();
        const bool und = patch::used (p.apvts, a) && std::abs (patch::getParam (p.apvts, lane::param (a, lane::PStart)) - 12.f) < 1e-4f && patch::name (p.apvts, a) == "PUNCH";
        G4Processor f; int n = 0; while (f.laneAdd() >= 0) ++n;
        check (dup && ms && mv && del && und && n == 32, "PATCH: DUPLICATE = exact copy, MUTE / SOLO / ENABLE, RENAME, MOVE keeps the slot, DELETE + undo, 32 slots",
               String (dup ? "" : "DUP! ") + (ms ? "" : "M/S! ") + (mv ? "" : "MOVE! ") + (del ? "" : "DEL! ") + (und ? "" : "UNDO! ") + String (n) + " slots");
    }
    // ---- SYNC: BPM (1/4 @ 75 % at 150 BPM = 300..400 ms), NOTE (holds to the note-off, then RELEASE), LANE (another lane's window)
    {
        G4Processor p; const int k = p.laneAdd(); p.setP ("tempo_local", 150.f); p.setP (lid (k, "sync"), 1.f); p.setP (lid (k, "sync_div"), 2.f); p.setP (lid (k, "sync_start"), 0.75f); p.setP (lid (k, "release"), 5.f);
        const auto o = render (p, hit, 0.6);
        const bool bpm = rms (o, 0, 290) < 1e-6 && rms (o, 310, 80) > 0.3 && rms (o, 440, 100) < 1e-3;
        G4Processor q; const int kq = q.laneAdd(); q.setP (lid (kq, "sync"), 2.f); q.setP (lid (kq, "release"), 20.f);
        const auto on = render (q, { { 0, MidiMessage::noteOn (1, 57, 1.f) }, { (int) (0.5 * SR), MidiMessage::noteOff (1, 57) } }, 0.8);
        const bool note = rms (on, 400, 80) > 0.3 && rms (on, 650, 100) < 1e-3;
        G4Processor r; const int r1 = r.laneAdd(); r.setP (lid (r1, "start"), 100.f); r.setP (lid (r1, "length"), 100.f); r.setP (lid (r1, "mute"), 1.f);
        const int r2 = r.laneAdd(); r.setP (lid (r2, "sync"), 3.f); r.setP (lid (r2, "sync_lane"), (float) r1); r.setP (lid (r2, "release"), 5.f);
        const auto lo = render (r, hit, 0.5);
        const bool ln = rms (lo, 0, 95) < 1e-6 && rms (lo, 120, 60) > 0.3 && rms (lo, 260, 100) < 1e-3;
        check (bpm && note && ln, "SYNC: BPM grid + start %, NOTE holds until the note-off (FL sends it late), LANE follows another lane",
               String (bpm ? "" : "BPM! ") + (note ? "" : "NOTE! ") + (ln ? "" : "LANE! "));
    }
    // ---- block size never changes the sound; the CHOKE (a new hit) never clicks
    {
        G4Processor p; const int k = p.laneAdd(); p.setP (lid (k, "pitch_start"), 30.f); p.setP (lid (k, "length"), 300.f);
        const Events two { { 0, MidiMessage::noteOn (1, 57, 1.f) }, { (int) (0.123 * SR), MidiMessage::noteOn (1, 57, 1.f) } };
        const auto a = render (p, two, 0.5, 512), b = render (p, two, 0.5, 61);
        float jump = 0.f; const int at = (int) (0.123 * SR) + p.getLatencySamples();
        for (int i = at - 300; i < at + 300; ++i) jump = std::max (jump, std::abs (a.getSample (0, i) - a.getSample (0, i - 1)));
        float normal = 0.f; for (int i = 1; i < 300 + p.getLatencySamples(); ++i) normal = std::max (normal, std::abs (a.getSample (0, i) - a.getSample (0, i - 1)));
        check (diffDb (b, a) < -80.0 && jump < 2.5f * normal, "CORE: block size 512 vs 61 identical, a new hit chokes the old one without a click",
               String (diffDb (b, a), 1) + " dB, step " + String (jump / (normal + 1e-9f), 2) + " x");
    }
    // ---- every lane control moves the sound (min vs max, in the context where it matters)
    {
        StringArray dead;
        for (int fld = 0; fld < lane::NumFields; ++fld)
        {
            if (fld == lane::FKind || fld == lane::Source) continue;           // (KIND: structure; SOURCE: the SOURCES tests)
            const int idx = lane::param (0, fld);
            const auto& d = def (idx);
            float lo = d.kind == Kind::Float ? d.min : 0.f, hi = d.kind == Kind::Float ? d.max : d.kind == Kind::Bool ? 1.f : (float) d.choices().size() - 1;
            if (fld == lane::Phase) hi = 180.f;
            if (fld == lane::Sync) hi = 1.f;                                   // (FREE vs BPM; LANE needs a target, NOTE a note-off - SYNC test)
            auto make = [&] (G4Processor& q, float v)
            {
                q.laneAdd(); q.setP (lid (0, "pitch_start"), 24.f); q.setP (lid (0, "length"), 200.f); q.setP (lid (0, "sustain"), 0.5f); q.setP (lid (0, "decay"), 50.f);
                if (fld == lane::Key) q.setP (lid (0, "pitch_mode"), 1.f);
                if (fld == lane::SyncDiv || fld == lane::SyncStart) q.setP (lid (0, "sync"), 1.f);
                if (fld == lane::SyncLane) { q.laneAdd(); q.setP (lid (1, "start"), 80.f); q.setP (lid (1, "mute"), 1.f); q.setP (lid (0, "sync"), 3.f); if (v > 0.f) v = 1.f; }
                if (fld == lane::Solo) { q.laneAdd(); q.setP (lid (1, "pitch_start"), 0.f); }
                q.setP (d.id, v);
            };
            G4Processor a; make (a, lo); const auto ra = render (a, hit, 0.6);
            G4Processor b; make (b, hi); const auto rb = render (b, hit, 0.6);
            if (diffDb (ra, rb) < -30.0) dead.add (d.id);
        }
        check (dead.isEmpty(), "LANE: every lane control changes the sound (min vs max)", dead.joinIntoString (", "));
    }
    // ================= STAGE 3: SOUND ENGINES + PITCH ENGINE =================
    auto bandEnergy = [] (const AudioBuffer<float>& b, double fromMs, double lenMs, double loHz, double hiHz)
    {
        // energy in a band by a plain DFT over the window (fine for tests)
        const int a = (int) (fromMs * SR / 1000.0), n = (int) (lenMs * SR / 1000.0);
        double e = 0;
        for (double hz = loHz; hz <= hiHz; hz *= 1.06)
        {
            double re = 0, im = 0;
            for (int i = 0; i < n && a + i < b.getNumSamples(); ++i) { const double w = 0.5 - 0.5 * std::cos (6.283185307 * i / n), x = b.getSample (0, a + i) * w; re += x * std::cos (6.283185307 * hz * i / SR); im += x * std::sin (6.283185307 * hz * i / SR); }
            e += re * re + im * im;
        }
        return e;
    };
    auto srcLane = [] (G4Processor& q, int type, float len = 300.f)
    {
        const int k = q.laneAdd (lane::Audio, type);
        q.setP (lid (k, "length"), len); q.setP (lid (k, "level"), -6.f);
        return k;
    };
    // every generator sounds; the tonal ones sit on the note
    {
        String info; bool ok = true;
        for (int t = 0; t <= lane::Noise; ++t)
        {
            G4Processor q; srcLane (q, t);
            const auto o = render (q, hit, 0.4);
            const double r = rms (o, 20, 200), f = pitchAt (o, 60, 200);
            const bool tonal = t != lane::Noise;
            const bool good = r > 0.05 && (! tonal || std::abs (f - 55.0) < 2.0);
            if (! good) ok = false;
            info << Choices::sources()[t] << " " << String (r, 2) << (tonal ? " @" + String (f, 1) : String()) << "  ";
        }
        check (ok, "SOURCES: SINE / TRIANGLE / SAW / SQUARE / NOISE sound (the tonal ones on the note)", info);
    }
    // the waveforms are what they say: SINE = no harmonics, TRIANGLE / SQUARE = odd only, SAW = even too; SQUARE WIDTH adds even ones
    {
        auto h = [&] (int type, float tone)
        {
            G4Processor q; const int k = srcLane (q, type); q.setP (lid (k, "tone"), tone); q.setP (lid (k, "pitch_start"), 0.f);
            const auto o = render (q, hit, 0.3);
            return std::array<double, 3> { bandEnergy (o, 60, 200, 50, 60), bandEnergy (o, 60, 200, 105, 115), bandEnergy (o, 60, 200, 160, 170) };
        };
        const auto si = h (lane::Sine, 0.5f), tr = h (lane::Triangle, 0.5f), sw = h (lane::Saw, 0.5f), sq = h (lane::Square, 0.5f), pw = h (lane::Square, 0.15f);
        const bool ok = si[2] < si[0] * 1e-4 && tr[2] > tr[0] * 0.001 && tr[1] < tr[0] * 1e-3 && sw[1] > sw[0] * 0.1 && sq[1] < sq[0] * 1e-3
                     && sq[2] > sq[0] * 0.01 && pw[1] > pw[0] * 0.05;
        check (ok, "SOURCES: SINE pure, TRIANGLE / SQUARE odd harmonics, SAW all, SQUARE WIDTH = even ones",
               "tri 3rd " + String (tr[2] / tr[0], 3) + ", saw 2nd " + String (sw[1] / sw[0], 2) + ", sq 3rd " + String (sq[2] / sq[0], 2) + ", pw 2nd " + String (pw[1] / pw[0], 2));
    }
    // NOISE: WHITE is broad, a narrow WIDTH sits around FREQ
    {
        G4Processor a; { const int k = srcLane (a, lane::Noise); a.setP (lid (k, "noise_width"), 0.f); a.setP (lid (k, "noise_freq"), 18000.f); } const auto ra = render (a, hit, 0.3);
        G4Processor b; { const int k = srcLane (b, lane::Noise); b.setP (lid (k, "noise_width"), 1.f); b.setP (lid (k, "noise_freq"), 1000.f); } const auto rb = render (b, hit, 0.3);
        const double wLo = bandEnergy (ra, 50, 150, 200, 800), wHi = bandEnergy (ra, 50, 150, 3000, 12000);
        const double bOn = bandEnergy (rb, 50, 150, 900, 1100), bOff = bandEnergy (rb, 50, 150, 3000, 6000);
        check (wHi > wLo * 0.3 && wHi < wLo * 3.0 && bOn > bOff * 3.0, "SOURCES: NOISE WHITE is flat (broad), WIDTH narrows it around FREQ",
               "white hi/lo " + String (wHi / wLo, 2) + ", band 1 kHz vs 3-6 kHz x" + String (bOn / bOff, 0));
    }
    // the noise is the same every hit + block size independent (a fixed seed per lane)
    {
        G4Processor a; srcLane (a, lane::Noise); srcLane (a, lane::Saw);
        const Events two { { 0, MidiMessage::noteOn (1, 57, 1.f) }, { (int) (0.5 * SR), MidiMessage::noteOn (1, 57, 1.f) } };
        const auto r1 = render (a, two, 0.9, 512);
        G4Processor b; srcLane (b, lane::Noise); srcLane (b, lane::Saw);
        const auto r2 = render (b, two, 0.9, 61);
        AudioBuffer<float> h1 (2, (int) (0.3 * SR)), h2 (2, (int) (0.3 * SR));
        for (int c = 0; c < 2; ++c) { h1.copyFrom (c, 0, r1, c, 0, h1.getNumSamples()); h2.copyFrom (c, 0, r1, c, (int) (0.5 * SR), h2.getNumSamples()); }
        const double blk = diffDb (r1, r2), rep = diffDb (h1, h2);
        check (blk < -100.0 && rep < -60.0, "SOURCES: NOISE / SAW identical every hit and at any block size", "block " + String (blk, 0) + " dB, hit 2 vs 1 " + String (rep, 0) + " dB");
    }
    // SAMPLE: a generated WAV (a decaying 110 Hz sine): plays as recorded, TRACK follows the note from ROOT, REVERSE, START, saved in the state
    {
        const File wav = outDir.getChildFile ("smp_test.wav");
        {
            AudioBuffer<float> b (1, (int) (0.5 * SR));
            for (int i = 0; i < b.getNumSamples(); ++i) b.setSample (0, i, 0.8f * std::exp (-(float) i / (0.15f * (float) SR)) * (float) std::sin (6.283185307 * 110.0 * i / SR));
            wav.deleteFile();
            WavAudioFormat fmt; std::unique_ptr<AudioFormatWriter> w (fmt.createWriterFor (new FileOutputStream (wav), SR, 1, 24, {}, 0));
            w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
        }
        String err; auto d = samples::decode (wav, err);
        G4Processor q; const int k = srcLane (q, lane::Sample, 400.f); q.samples.set (k, d); q.setP (lid (k, "level"), 0.f);
        const auto r0 = render (q, hit, 0.45);
        const double f0 = pitchAt (r0, 20, 150);
        q.setP (lid (k, "smp_track"), 1.f); q.setP (lid (k, "smp_root"), (float) (45 - noteBase));   // root A2 = 110 Hz, the note A1 -> one octave down
        const auto r1 = render (q, hit, 0.45);
        const double f1 = pitchAt (r1, 20, 150);
        q.setP (lid (k, "smp_track"), 0.f); q.setP (lid (k, "smp_reverse"), 1.f);
        const auto r2 = render (q, hit, 0.45);
        const bool revOk = rms (r2, 300, 60) > rms (r2, 20, 60) * 2.0 && rms (r0, 20, 60) > rms (r0, 300, 60) * 2.0;
        q.setP (lid (k, "smp_reverse"), 0.f); q.setP (lid (k, "smp_start"), 0.5f);
        const auto r3 = render (q, hit, 0.45);
        const bool startOk = rms (r3, 20, 60) < rms (r0, 20, 60) * 0.5;
        MemoryBlock mb; q.getStateInformation (mb);
        G4Processor z; z.setStateInformation (mb.getData(), (int) mb.getSize());
        const auto zd = z.samples.get (k);
        const bool saved = zd != nullptr && zd->x.size() == d->x.size() && std::abs (zd->x[1000] - d->x[1000]) < 1e-6f;
        check (d != nullptr && std::abs (f0 - 110.0) < 3.0 && std::abs (f1 - 55.0) < 2.0 && revOk && startOk && saved,
               "SAMPLE: as recorded, TRACK from ROOT, REVERSE, START, saved inside the project",
               String (f0, 1) + " Hz / track " + String (f1, 1) + " Hz" + (revOk ? "" : " REV!") + (startOk ? "" : " START!") + (saved ? "" : " STATE!"));
        // the preview renders the sample lane too
        Frame f; for (int i = 0; i < P::count; ++i) f.v[(size_t) i] = q.apvts.getRawParameterValue (def (i).id)->load();
        const auto pv = preview::render (f, 26, q.samples.all());
        float mx = 0.f; for (float v : pv.lanePk[(size_t) k]) mx = std::max (mx, v);
        check (mx > 0.1f, "SAMPLE: the KICK PREVIEW plays the lane's sample", String (mx, 2));
    }
    // PITCH ENGINE: the 4 shapes differ, PITCH SYNC = LANE LENGTH stretches the fall with the lane
    {
        auto at = [&] (int shape, int psync, float len)
        {
            G4Processor q; const int k = srcLane (q, lane::Sine, len);
            q.setP (lid (k, "pitch_start"), 36.f); q.setP (lid (k, "pitch_time"), 60.f); q.setP (lid (k, "pitch_shape"), (float) shape); q.setP (lid (k, "pitch_sync"), (float) psync);
            const auto o = render (q, hit, 0.5);
            return pitchAt (o, 10, 30);
        };
        const double s0 = at (0, 0, 300), s1 = at (1, 0, 300), s2 = at (2, 0, 300), s3 = at (3, 0, 300);
        const double a = at (0, 1, 150), b = at (0, 1, 400);
        const bool shapes = std::abs (s0 - s1) > 10 && std::abs (s0 - s2) > 10 && std::abs (s0 - s3) > 10 && s2 > s0;
        check (shapes && b > a * 1.2, "PITCH: FALL / S-CURVE / SLOW START / TWO STAGE differ, TIME = LANE LENGTH follows the lane",
               String (s0, 0) + " / " + String (s1, 0) + " / " + String (s2, 0) + " / " + String (s3, 0) + " Hz, sync 150 vs 400 ms: " + String (a, 0) + " vs " + String (b, 0));
    }
    // every SOURCE / PITCH ENGINE control changes the sound (in its source)
    {
        String err; auto smp = samples::decode (outDir.getChildFile ("smp_test.wav"), err);
        StringArray dead;
        for (int fld = 0; fld < lane::NumSrcFields; ++fld)
        {
            const int idx = lane::src (0, fld);
            const auto& d = def (idx);
            float lo = d.kind == Kind::Float ? d.min : 0.f, hi = d.kind == Kind::Float ? d.max : d.kind == Kind::Bool ? 1.f : (float) d.choices().size() - 1;
            if (fld == lane::Click || fld == lane::HybA || fld == lane::HybB || fld == lane::HybMix) continue;   // (retired, not shown)
            int type = lane::Sine;
            switch (fld)
            {
                case lane::NoiseType: case lane::NoiseFreq: case lane::NoiseWidth: type = lane::Noise; break;
                case lane::SmpStart: case lane::SmpTrack: case lane::SmpReverse: case lane::SmpRoot: type = lane::Sample; break;
                default: break;
            }
            if (fld == lane::NoiseFreq) { lo = 200.f; hi = 8000.f; }
            auto make = [&] (G4Processor& q, float v)
            {
                const int k = srcLane (q, type, 250.f);
                q.setP (lid (k, "pitch_start"), 24.f);
                if (type == lane::Sample) q.samples.set (k, smp);
                if (fld == lane::SmpRoot) q.setP (lid (k, "smp_track"), 1.f);
                if (fld == lane::NoiseWidth) q.setP (lid (k, "noise_type"), 0.f);
                q.setP (d.id, v);
            };
            G4Processor a; make (a, lo); const auto ra = render (a, hit, 0.4);
            G4Processor b; make (b, hi); const auto rb = render (b, hit, 0.4);
            if (diffDb (ra, rb) < -30.0) dead.add (d.id);
        }
        check (dead.isEmpty(), "SOURCE: every source / pitch engine control changes the sound (min vs max)", dead.joinIntoString (", "));
    }

    // ======== STAGE 4: PROCESSING ========
    auto pid = [] (int slot, int fld) { return def (lane::proc (slot, fld)).id; };
    // all stages OFF (the default) = the chain does nothing; every chain control changes the sound when its stage is ON
    {
        StringArray dead;
        for (int fld = 0; fld < lane::NumProcFields; ++fld)
        {
            const int idx = lane::proc (0, fld);
            const auto& d = def (idx);
            if ((fld >= lane::PoqOn && fld <= lane::AsOut) || (fld > lane::D1On && fld <= lane::D1Out)) continue;   // (retired: POST EQ / DISTORTION 2 / ASYM / the one-knob DISTORTION -> the DISTORTION MODULE)
            float lo = d.kind == Kind::Float ? d.min : 0.f, hi = d.kind == Kind::Float ? d.max : d.kind == Kind::Bool ? 1.f : (float) d.choices().size() - 1;
            static const int onOf[] { lane::PeqOn, lane::PeqOn, lane::PeqOn, lane::PeqOn, lane::PeqOn, lane::PeqOn, lane::D1On, lane::D1On, lane::D1On, lane::D1On, lane::D1On,
                                      lane::PoqOn, lane::PoqOn, lane::PoqOn, lane::PoqOn, lane::PoqOn, lane::PoqOn, lane::D2On, lane::D2On, lane::D2On, lane::D2On, lane::D2On,
                                      lane::AsOn, lane::AsOn, lane::AsOn, lane::AsOn, lane::ClOn, lane::ClOn, lane::ClOn };
            auto make = [&] (G4Processor& q, float v)
            {
                const int k = srcLane (q, lane::Saw, 250.f);
                q.setP (lid (k, "level"), 0.f); q.setP (lid (k, "pitch_start"), 24.f);
                q.setP (pid (k, onOf[fld]), 1.f);
                if (fld == lane::PeqFreq || fld == lane::PeqQ) q.setP (pid (k, lane::PeqGain), 12.f);
                if (fld == lane::PoqFreq || fld == lane::PoqQ) q.setP (pid (k, lane::PoqGain), 12.f);
                if (fld == lane::PeqFreq || fld == lane::PoqFreq) { lo = 60.f; hi = 6000.f; }
                if (fld == lane::ClSoft || fld == lane::ClOn) q.setP (pid (k, lane::ClCeil), -6.f);
                if (fld == lane::PeqOn) q.setP (pid (k, lane::PeqLow), 6.f);
                if (fld == lane::PoqOn) q.setP (pid (k, lane::PoqLow), 6.f);
                q.setP (d.id, v);
            };
            G4Processor a; make (a, lo); const auto ra = render (a, hit, 0.4);
            G4Processor b; make (b, hi); const auto rb = render (b, hit, 0.4);
            if (diffDb (ra, rb) < -30.0) dead.add (d.id);
        }
        check (dead.isEmpty(), "PROC: every lane chain control changes the sound (min vs max, its stage ON)", dead.joinIntoString (", "));
        StringArray deadK;
        for (int id = P::kpEqOn; id <= P::kpClCeil; ++id)
        {
            if (id > P::kpDOn && id <= P::kpDOut) continue;               // (retired: the one-knob DISTORTION -> the DISTORTION MODULE kd_*)
            if (id == P::kpSat) continue;                                 // (retired: the one-knob SATURATION -> ks_drive)
            const auto& d = def (id);
            float lo = d.kind == Kind::Float ? d.min : 0.f, hi = d.kind == Kind::Float ? d.max : d.kind == Kind::Bool ? 1.f : (float) d.choices().size() - 1;
            auto make = [&] (G4Processor& q, float v)
            {
                const int k = srcLane (q, lane::Saw, 250.f); q.setP (lid (k, "pitch_start"), 24.f);
                for (int o : { P::kpEqOn, P::kpDOn, P::kpSatOn, P::kpClOn }) if (id > o && id < o + 6) q.setP (def (o).id, 1.f);
                if (id == P::kpEqFreq || id == P::kpEqQ) q.setP ("kp_eq_gain", 12.f);
                if (id == P::kpEqFreq) { lo = 60.f; hi = 6000.f; }
                if (id == P::kpEqOn) q.setP ("kp_eq_low", 6.f);
                if (id == P::kpClOn) q.setP ("kp_cl_ceil", -12.f);
                q.setP (d.id, v);
            };
            G4Processor a; make (a, lo); const auto ra = render (a, hit, 0.4);
            G4Processor b; make (b, hi); const auto rb = render (b, hit, 0.4);
            if (diffDb (ra, rb) < -30.0) deadK.add (d.id);
        }
        check (deadK.isEmpty(), "PROC: every KICK PROCESSING control changes the sound", deadK.joinIntoString (", "));
    }
    // ======== SATURATION (TAPE / TUBE / TRANSFORMER / SOFT) + SPACE (reverb + stereo) + lane SEND / WIDTH ========
    auto sideRms = [] (const AudioBuffer<float>& b, double fromMs, double lenMs)
    {
        const int a = (int) (fromMs * SR / 1000.0), n = std::max (1, (int) (lenMs * SR / 1000.0));
        double s2 = 0; int c = 0;
        for (int i = a; i < std::min (b.getNumSamples(), a + n); ++i) { const double x = 0.5 * (b.getSample (0, i) - b.getSample (1, i)); s2 += x * x; ++c; }
        return c > 0 ? std::sqrt (s2 / c) : 0.0;
    };
    auto harmAt = [] (const AudioBuffer<float>& b, double fromMs, double lenMs, double hz)
    {
        const int a = (int) (fromMs * SR / 1000.0), n = (int) (lenMs * SR / 1000.0);
        double re = 0, im = 0;
        for (int i = 0; i < n && a + i < b.getNumSamples(); ++i) { const double w = 0.5 - 0.5 * std::cos (6.283185307 * i / n), x = b.getSample (0, a + i) * w; re += x * std::cos (6.283185307 * hz * i / SR); im += x * std::sin (6.283185307 * hz * i / SR); }
        return std::sqrt (re * re + im * im) / n;
    };
    {
        // every SATURATION control changes the sound (CHARACTER for the 3 types that have one); the 4 types differ; TUBE BIAS = 2nd harmonic;
        // AUTO GAIN holds the level; an old project's kp_sat -> SOFT with the same drive
        auto make = [&] (G4Processor& q, int type) { const int k = srcLane (q, lane::Sine, 400.f); q.setP (lid (k, "pitch_start"), 0.f); q.setP (lid (k, "level"), 0.f); q.setP ("kp_sat_on", 1.f); q.setP ("ks_type", (float) type); return k; };
        StringArray dead;
        for (int id = P::ksType; id <= P::ksAuto; ++id)
        {
            const auto& d = def (id);
            for (int type = 0; type < 4; ++type)
            {
                if (id == P::ksType && type > 0) continue;
                if (id == P::ksChar && type == 3) continue;
                if (id != P::ksChar && type > 0) continue;
                const float lo = d.kind == Kind::Float ? d.min : 0.f, hi = d.kind == Kind::Float ? d.max : d.kind == Kind::Bool ? 1.f : (float) d.choices().size() - 1;
                G4Processor a; make (a, type); a.setP ("ks_drive", 18.f); a.setP (d.id, lo);
                G4Processor b; make (b, type); b.setP ("ks_drive", 18.f); b.setP (d.id, hi);
                if (diffDb (render (a, hit, 0.3), render (b, hit, 0.3)) > -30.0) {} else dead.add (String (d.id) + (id == P::ksChar ? "/" + Choices::satTypes()[type] : String()));
            }
        }
        std::array<AudioBuffer<float>, 4> rt;
        for (int t = 0; t < 4; ++t) { G4Processor q; make (q, t); q.setP ("ks_drive", 18.f); rt[(size_t) t] = render (q, hit, 0.3); }
        double closest = 0.0; for (int x = 0; x < 4; ++x) for (int y = x + 1; y < 4; ++y) closest = std::min (closest, diffDb (rt[(size_t) x], rt[(size_t) y]));
        G4Processor t0; make (t0, 1); t0.setP ("ks_drive", 12.f); t0.setP ("ks_char", 0.f);
        G4Processor t1; make (t1, 1); t1.setP ("ks_drive", 12.f); t1.setP ("ks_char", 1.f);
        const auto r0 = render (t0, hit, 0.3), r1 = render (t1, hit, 0.3);
        const double h0 = harmAt (r0, 50, 150, 110.0) / harmAt (r0, 50, 150, 55.0), h1 = harmAt (r1, 50, 150, 110.0) / harmAt (r1, 50, 150, 55.0);
        G4Processor g0; make (g0, 0); g0.setP (lid (0, "level"), -6.f); g0.setP ("ks_auto", 1.f); g0.setP ("ks_drive", 0.f);
        G4Processor g1; make (g1, 0); g1.setP (lid (0, "level"), -6.f); g1.setP ("ks_auto", 1.f); g1.setP ("ks_drive", 24.f);
        const double autoDb = 20.0 * std::log10 (rms (render (g1, hit, 0.3), 50, 150) / rms (render (g0, hit, 0.3), 50, 150));
        ValueTree old ("PARAMETERS"); { ValueTree pn ("PARAM"); pn.setProperty ("id", "kp_sat", nullptr); pn.setProperty ("value", 0.6f, nullptr); old.appendChild (pn, nullptr); }
        curves::migrate (old);
        float mig = -1.f; for (auto c : old) if (c["id"].toString() == "ks_drive") mig = (float) c["value"];
        check (dead.isEmpty() && closest > -25.0 && h1 > 3.0 * h0 && std::abs (autoDb) < 1.5 && std::abs (mig - 14.32f) < 0.02f,
               "SAT: every control works, TAPE / TUBE / TRANSFORMER / SOFT differ, TUBE BIAS = even harmonics, AUTO GAIN, old kp_sat -> SOFT",
               (dead.isEmpty() ? String() : "dead: " + dead.joinIntoString (", ") + "  ") + "closest pair " + String (closest, 1) + " dB, 2nd harm " + String (h0, 4) + " -> " + String (h1, 4)
                 + ", auto gain 0 vs 24 dB drive " + String (autoDb, 2) + " dB, migrated drive " + String (mig, 2));
    }
    {
        // SPACE: OFF / MIX 0 = nothing; a short lane gets a room tail (DECAY longer = more); LOW CUT keeps the sub out; SEND 0 = dry;
        // PRE (distorted with the kick) vs POST differ; every SPACE control changes the sound
        auto make = [&] (G4Processor& q, float hz = 400.f)
        {
            const int k = srcLane (q, hz < 100.f ? lane::Sine : lane::Saw, 80.f); q.setP (lid (k, "pitch_start"), 0.f);
            q.setP (lid (k, "tune"), (float) (12.0 * std::log2 (hz / 55.0))); q.setP ("sp_on", 1.f); q.setP ("sp_mix", 0.5f);
            return k;
        };
        G4Processor dry; { const int k = srcLane (dry, lane::Saw, 80.f); dry.setP (lid (k, "pitch_start"), 0.f); dry.setP (lid (k, "tune"), (float) (12.0 * std::log2 (400.0 / 55.0))); }
        const auto rd = render (dry, hit, 1.0);
        G4Processor m0; make (m0); m0.setP ("sp_mix", 0.f);
        const double dMix0 = diffDb (rd, render (m0, hit, 1.0));
        G4Processor on; make (on); const auto ro = render (on, hit, 1.0);
        G4Processor lg; make (lg); lg.setP ("sp_decay", 3000.f); const auto rl = render (lg, hit, 1.0);
        const double tailDry = rms (rd, 300, 200), tailOn = rms (ro, 300, 200), tailLong = rms (rl, 600, 200), tailShort = rms (ro, 600, 200);
        auto subTail = [&] (float cut) { G4Processor q; make (q, 55.f); q.setP ("sp_lowcut", cut); return rms (render (q, hit, 0.8), 250, 300); };
        const double sub20 = subTail (20.f), sub250 = subTail (250.f);
        G4Processor ns; { const int k = make (ns); ns.setP (lid (k, "send"), 0.f); }
        const double dSend0 = diffDb (rd, render (ns, hit, 1.0));
        auto prePost = [&] (int pos) { G4Processor q; make (q); q.setP ("kp_d_on", 1.f); q.setP ("kd_s1_drive", 30.f); q.setP ("sp_pos", (float) pos); return render (q, hit, 1.0); };
        const double dPos = diffDb (prePost (0), prePost (1));
        StringArray dead;
        for (int id = P::spOn; id <= P::spMono; ++id)
        {
            const auto& d = def (id);
            const float lo = d.kind == Kind::Float ? d.min : 0.f, hi = d.kind == Kind::Float ? d.max : d.kind == Kind::Bool ? 1.f : (float) d.choices().size() - 1;
            auto mk = [&] (G4Processor& q, float v) { const int k = make (q); q.setP (lid (k, "pan"), 0.6f); if (id == P::spPos) { q.setP ("kp_d_on", 1.f); q.setP ("kd_s1_drive", 30.f); } q.setP (d.id, v); };
            G4Processor a; mk (a, lo); G4Processor b; mk (b, hi);
            if (diffDb (render (a, hit, 1.0), render (b, hit, 1.0)) > -30.0) {} else dead.add (d.id);
        }
        check (dMix0 < -100.0 && tailDry < 1e-4 && tailOn > 0.002 && tailLong > 2.0 * tailShort && sub250 < 0.2 * sub20 && dSend0 < -100.0 && dPos > -20.0 && dead.isEmpty(),
               "SPACE: MIX 0 / SEND 0 = dry, a room tail after the kick, DECAY, LOW CUT keeps the sub out, PRE vs POST, every control works",
               "mix0 " + String (dMix0, 0) + " dB, tail " + String (tailDry, 5) + " -> " + String (tailOn, 4) + ", long " + String (tailLong, 4) + " vs " + String (tailShort, 4)
                 + ", sub into room " + String (sub20, 4) + " -> " + String (sub250, 4) + ", send0 " + String (dSend0, 0) + " dB, pre/post " + String (dPos, 1) + " dB"
                 + (dead.isEmpty() ? String() : ", dead: " + dead.joinIntoString (", ")));
    }
    {
        // STEREO: WIDTH 0 = mono, MONO BELOW keeps the lows of a panned lane in the middle; LANE WIDTH = a side above ~150 Hz, the mono
        // sum unchanged, no side on a 55 Hz lane; SEND / WIDTH travel with a duplicated lane
        auto lane1 = [&] (G4Processor& q, float hz, float pan, float width) { const int k = srcLane (q, hz < 100.f ? lane::Sine : lane::Saw, 300.f); q.setP (lid (k, "level"), -18.f); q.setP (lid (k, "pitch_start"), 0.f); q.setP (lid (k, "tune"), (float) (12.0 * std::log2 (hz / 55.0))); q.setP (lid (k, "pan"), pan); q.setP (lid (k, "width"), width); return k; };
        G4Processor w0; lane1 (w0, 400.f, 0.7f, 0.f); w0.setP ("sp_on", 1.f); w0.setP ("sp_width", 0.f);
        const double mono = sideRms (render (w0, hit, 0.3), 20, 200);
        G4Processor mb1; lane1 (mb1, 55.f, 0.7f, 0.f); mb1.setP ("sp_on", 1.f); mb1.setP ("sp_mono", 20.f);
        G4Processor mb2; lane1 (mb2, 55.f, 0.7f, 0.f); mb2.setP ("sp_on", 1.f); mb2.setP ("sp_mono", 300.f);
        const double side20 = sideRms (render (mb1, hit, 0.3), 50, 200), side300 = sideRms (render (mb2, hit, 0.3), 50, 200);
        G4Processor l0; lane1 (l0, 800.f, 0.f, 0.f); G4Processor l1; lane1 (l1, 800.f, 0.f, 1.f);
        const auto a0 = render (l0, hit, 0.3), a1 = render (l1, hit, 0.3);
        AudioBuffer<float> s0 (2, a0.getNumSamples()), s1 (2, a1.getNumSamples());
        for (int i = 0; i < a0.getNumSamples(); ++i) for (int c = 0; c < 2; ++c) { s0.setSample (c, i, a0.getSample (0, i) + a0.getSample (1, i)); s1.setSample (c, i, a1.getSample (0, i) + a1.getSample (1, i)); }
        const double monoSum = diffDb (s0, s1), sideW = sideRms (a1, 20, 200) / rms (a1, 20, 200);
        G4Processor lb; lane1 (lb, 55.f, 0.f, 1.f); const auto ab = render (lb, hit, 0.3);
        const double sideLow = sideRms (ab, 50, 200) / rms (ab, 50, 200);
        G4Processor dq; const int kd = lane1 (dq, 400.f, 0.f, 0.6f); dq.setP (lid (kd, "send"), 0.3f);
        const int kd2 = dq.laneDuplicate (kd);
        const bool dup = kd2 >= 0 && std::abs (patch::getParam (dq.apvts, lane::sp (kd2, lane::Width)) - 0.6f) < 1e-4f && std::abs (patch::getParam (dq.apvts, lane::sp (kd2, lane::Send)) - 0.3f) < 1e-4f;
        check (mono < 1e-6 && side300 < 0.1 * side20 && monoSum < -100.0 && sideW > 0.2 && sideLow < 0.15 && dup,
               "STEREO: WIDTH 0 = mono, MONO BELOW centres the lows, LANE WIDTH = side above ~150 Hz with the mono sum unchanged, duplicated lanes keep SEND / WIDTH",
               "width0 side " + String (mono, 7) + ", 55 Hz side " + String (side20, 4) + " -> " + String (side300, 4) + ", mono sum " + String (monoSum, 0) + " dB, lane side "
                 + String (sideW, 3) + " (55 Hz " + String (sideLow, 3) + ")" + (dup ? "" : ", DUP!"));
    }
    {
        // CPU: NEW KICK with the room on (SPACE macro 100 %) - the reverb at the 4x rate
        G4Processor q; q.newKick(); q.setP ("macro_8", 1.f);
        G4Processor plain; plain.newKick(); q.setP ("sp_on", 1.f); plain.setP ("sp_on", 0.f);
        const auto t0 = Time::getMillisecondCounterHiRes(); render (plain, hit, 3.0); const auto t1 = Time::getMillisecondCounterHiRes(); render (q, hit, 3.0); const auto t2 = Time::getMillisecondCounterHiRes();
        const double extra = ((t2 - t1) - (t1 - t0)) / 3000.0;
        check (extra < 0.15, "SPACE: the room costs little CPU", "extra " + String (extra * 100.0, 1) + " % of real time (one core)");
    }
    // HARD CLIP limits the lane, the CLIPPER holds its ceiling, KICK CLIPPER holds the whole kick
    {
        G4Processor a; { const int k = srcLane (a, lane::Sine, 300.f); a.setP (lid (k, "level"), 0.f); a.setP (pid (k, lane::D1On), 1.f); a.setP (def (dist::stage (k, 0, dist::SType)).id, (float) dist::Hard); a.setP (def (dist::stage (k, 0, dist::SDrive)).id, 30.f); a.setP (def (dist::param (k, dist::Os)).id, 3.f); }
        a.setP ("master_clip", 0.f);
        const float pa = peak (render (a, hit, 0.4));
        G4Processor b; { const int k = srcLane (b, lane::Triangle, 300.f); b.setP (lid (k, "level"), 0.f); b.setP (pid (k, lane::ClOn), 1.f); b.setP (pid (k, lane::ClCeil), -12.f); }   // (a clipped SAW overshoots ~3 dB in the down-sampler: only the master safety holds the output)
        b.setP ("master_clip", 0.f);
        const float pb = peak (render (b, hit, 0.4));
        G4Processor c; c.newKick(); c.setP ("kp_cl_on", 1.f); c.setP ("kp_cl_ceil", -9.f); c.setP ("master_clip", 0.f);
        const float pc = peak (render (c, hit, 0.6));
        check (pa < 1.08f && pa > 0.9f && pb < 0.27f && pc < 0.40f, "PROC: HARD CLIP / CLIPPER -12 dB / KICK CLIPPER -9 dB hold their ceilings",
               String (pa, 3) + " / " + String (pb, 3) + " (0.251) / " + String (pc, 3) + " (0.355)");
    }
    // ======== DISTORTION MODULE (owner spec FourGE/DISTORTION_MODULE.md): 3 stages x 13 algorithms, per lane + KICK PROCESSING ========
    auto dsId = [] (int module, int st, int fld) { return String (def (dist::stage (module, st, fld)).id); };
    auto dmId = [] (int module, int fld) { return String (def (dist::param (module, fld)).id); };
    // one SINE lane on a constant 55 Hz (or + tune), its DISTORTION module ON with stage 1 as given
    auto distLane = [&] (G4Processor& q, int algo, float drive, int source = lane::Sine, float tune = 0.f)
    {
        const int k = srcLane (q, source, 300.f);
        q.setP (lid (k, "level"), -3.f); q.setP (lid (k, "tune"), tune);
        q.setP (pid (k, lane::D1On), 1.f); q.setP (dsId (k, 0, dist::SType), (float) algo); q.setP (dsId (k, 0, dist::SDrive), drive);
        q.setP ("master_clip", 0.f);
        return k;
    };
    {
        // every algorithm sounds, differs from the clean lane and from every other algorithm; CHARACTER changes it where it is shown
        std::vector<AudioBuffer<float>> outs; StringArray bad, deadC, same;
        G4Processor dry; { const int k = distLane (dry, 0, 12.f); dry.setP (pid (k, lane::D1On), 0.f); }
        const auto rd = render (dry, hit, 0.35);
        for (int a = 0; a < dist::NumAlgos; ++a)
        {
            G4Processor q; distLane (q, a, 12.f);
            auto o = render (q, hit, 0.35);
            const float pk = peak (o);
            if (! std::isfinite (pk) || pk < 0.01f || pk > 4.f || diffDb (o, rd) < -20.0) bad.add (Choices::distAlgos()[a] + " " + String (pk, 2));
            outs.push_back (o);
            if (g4::dsp::dist::charName (a) != nullptr)
            {
                G4Processor c0; { const int k = distLane (c0, a, 12.f); c0.setP (dsId (k, 0, dist::SChar), 0.f); }
                G4Processor c1; { const int k = distLane (c1, a, 12.f); c1.setP (dsId (k, 0, dist::SChar), 1.f); }
                if (diffDb (render (c0, hit, 0.35), render (c1, hit, 0.35)) < -30.0) deadC.add (Choices::distAlgos()[a]);
            }
        }
        for (size_t a = 0; a < outs.size(); ++a) for (size_t b = a + 1; b < outs.size(); ++b)
            if (diffDb (outs[a], outs[b]) < -30.0) same.add (Choices::distAlgos()[(int) a] + "=" + Choices::distAlgos()[(int) b]);
        check (bad.isEmpty() && deadC.isEmpty() && same.isEmpty(), "DIST: all 13 algorithms sound, each its own; CHARACTER changes every algorithm that shows it",
               bad.joinIntoString (", ") + " " + deadC.joinIntoString (", ") + " " + same.joinIntoString (", "));
    }
    {
        // every control of the module changes the sound (min vs max, in a context where it matters) - a lane module and the KICK one
        StringArray dead;
        for (int module : { 0, (int) dist::kickModule })
            for (int i = 0; i < dist::blockSize; ++i)
            {
                const int idx = dist::base (module) + i;
                const auto& d = def (idx);
                const int st = i < dist::NumModFields ? 0 : (i - dist::NumModFields) / dist::NumStageFields;
                const int fld = i < dist::NumModFields ? -1 : (i - dist::NumModFields) % dist::NumStageFields;
                float lo = d.kind == Kind::Float ? d.min : 0.f, hi = d.kind == Kind::Float ? d.max : d.kind == Kind::Bool ? 1.f : (float) d.choices().size() - 1;
                auto make = [&] (G4Processor& q, float v)
                {
                    const int k = srcLane (q, lane::Saw, 300.f); q.setP (lid (k, "level"), -3.f); q.setP (lid (k, "pitch_start"), 12.f); q.setP ("master_clip", 0.f);
                    q.setP (def (dist::onParam (module)).id, 1.f);
                    for (int s2 = 0; s2 < dist::numStages; ++s2) q.setP (dsId (module, s2, dist::SOn), s2 == st ? 1.f : 0.f);
                    q.setP (dsId (module, st, dist::SType), (float) dist::Soft); q.setP (dsId (module, st, dist::SDrive), 18.f);
                    if (fld == dist::SPreRes) q.setP (dsId (module, st, dist::SPreHp), 400.f);
                    if (fld == dist::SPostRes) q.setP (dsId (module, st, dist::SPostLp), 1500.f);
                    if (fld == dist::SChar) q.setP (dsId (module, st, dist::SType), (float) dist::Foldback);
                    if (fld == dist::SType) { lo = (float) dist::Hard; hi = (float) dist::Rectify; }
                    if (i == dist::Dc) { q.setP (dsId (module, 0, dist::SType), (float) dist::Rectify); q.setP (dsId (module, 0, dist::SChar), 1.f); }
                    if (i == dist::Os) q.setP (dsId (module, 0, dist::SType), (float) dist::Hard);
                    if (i == dist::Auto) q.setP (dsId (module, 0, dist::SDrive), 40.f);
                    q.setP (d.id, v);
                };
                G4Processor a; make (a, lo); const auto ra = render (a, hit, 0.35);
                G4Processor b; make (b, hi); const auto rb = render (b, hit, 0.35);
                if (diffDb (ra, rb) < -30.0) dead.add (d.id);
            }
        check (dead.isEmpty(), "DIST: every control of the module changes the sound (lane 1 + KICK, 3 stages)", dead.joinIntoString (", "));
    }
    {
        // a stage OFF = bypassed (its settings do nothing); all stages OFF = the clean lane; MIX 0 = the clean lane
        G4Processor a; distLane (a, dist::Soft, 12.f);
        G4Processor b; { const int k = distLane (b, dist::Soft, 12.f); b.setP (dsId (k, 1, dist::SType), (float) dist::Foldback); b.setP (dsId (k, 1, dist::SDrive), 40.f); b.setP (dsId (k, 1, dist::SPreHp), 900.f); }
        G4Processor c; { const int k = distLane (c, dist::Soft, 12.f); c.setP (dsId (k, 0, dist::SOn), 0.f); }
        G4Processor d; { const int k = distLane (d, dist::Soft, 12.f); d.setP (pid (k, lane::D1On), 0.f); }
        G4Processor e; { const int k = distLane (e, dist::Hard, 30.f); e.setP (dsId (k, 0, dist::SMix), 0.f); }
        G4Processor f3; { const int k = distLane (f3, dist::Soft, 12.f); f3.setP (dsId (k, 1, dist::SOn), 1.f); f3.setP (dsId (k, 2, dist::SOn), 1.f); }
        const auto ra = render (a, hit, 0.35), rb = render (b, hit, 0.35), rc = render (c, hit, 0.35), rdd = render (d, hit, 0.35), re = render (e, hit, 0.35), rf = render (f3, hit, 0.35);
        check (diffDb (ra, rb) < -100.0 && diffDb (rc, rdd) < -100.0 && diffDb (re, rdd) < -100.0 && diffDb (rf, ra) > -20.0,
               "DIST: a stage OFF is bypassed, all OFF / MIX 0 = the clean lane, 3 stages in series change it",
               String (diffDb (ra, rb), 0) + " / " + String (diffDb (rc, rdd), 0) + " / " + String (diffDb (re, rdd), 0) + " / " + String (diffDb (rf, ra), 0) + " dB");
    }
    // the level of harmonic h of 55 Hz (Goertzel, 100 .. 300 ms)
    auto harm = [] (const AudioBuffer<float>& b, double hz)
    {
        const int a = (int) (0.1 * SR), n = (int) (0.2 * SR);
        const double w = 2.0 * MathConstants<double>::pi * hz / SR, cw = 2.0 * std::cos (w);
        double s1 = 0, s2 = 0;
        for (int i = 0; i < n; ++i) { const double s0 = b.getSample (0, a + i) + cw * s1 - s2; s2 = s1; s1 = s0; }
        return std::sqrt (s1 * s1 + s2 * s2 - cw * s1 * s2) / n * 2.0;
    };
    auto meanOf = [] (const AudioBuffer<float>& b) { double m = 0; const int a = (int) (0.1 * SR), n = (int) (0.2 * SR); for (int i = 0; i < n; ++i) m += b.getSample (0, a + i); return m / n; };
    {
        // SYMMETRY and BIAS: separate knobs, both make EVEN harmonics (2nd) on a symmetric clip; the DC blocker takes the DC out
        G4Processor s0; distLane (s0, dist::Soft, 12.f);
        G4Processor sy; { const int k = distLane (sy, dist::Soft, 12.f); sy.setP (dsId (k, 0, dist::SSym), 0.6f); }
        G4Processor bi; { const int k = distLane (bi, dist::Soft, 12.f); bi.setP (dsId (k, 0, dist::SBias), 0.6f); }
        G4Processor dcOff; { const int k = distLane (dcOff, dist::Rectify, 6.f); dcOff.setP (dsId (k, 0, dist::SChar), 1.f); dcOff.setP (dmId (k, dist::Dc), 0.f); }
        G4Processor dcOn;  { const int k = distLane (dcOn, dist::Rectify, 6.f); dcOn.setP (dsId (k, 0, dist::SChar), 1.f); }
        const auto r0 = render (s0, hit, 0.35), ry = render (sy, hit, 0.35), rb = render (bi, hit, 0.35), rOff = render (dcOff, hit, 0.35), rOn = render (dcOn, hit, 0.35);
        const double h0 = harm (r0, 110.0), hy = harm (ry, 110.0), hb = harm (rb, 110.0);
        const double mOff = std::abs (meanOf (rOff)) / (rms (rOff, 100, 200) + 1e-9), mOn = std::abs (meanOf (rOn)) / (rms (rOn, 100, 200) + 1e-9);
        check (hy > 10.0 * h0 + 0.01 && hb > 10.0 * h0 + 0.01 && diffDb (ry, rb) > -20.0 && mOff > 0.3 && mOn < 0.08,
               "DIST: SYMMETRY / BIAS = even harmonics (separate), DC BLOCKER removes the rectifier's DC",
               "2nd " + String (h0, 4) + " / " + String (hy, 3) + " / " + String (hb, 3) + ", DC " + String (mOff, 2) + " -> " + String (mOn, 3));
    }
    {
        // PRE FILTER: a 2 kHz high-pass in front = the sub never reaches the shaper (the user decides, no automatic low cut)
        G4Processor a; distLane (a, dist::Hard, 24.f);
        G4Processor b; { const int k = distLane (b, dist::Hard, 24.f); b.setP (dsId (k, 0, dist::SPreHp), 2000.f); }
        G4Processor c; { const int k = distLane (c, dist::Hard, 24.f); c.setP (dsId (k, 0, dist::SPostLp), 200.f); }
        const auto ra = render (a, hit, 0.35), rb = render (b, hit, 0.35), rc = render (c, hit, 0.35);
        const double fa = harm (ra, 55.0), fb = harm (rb, 55.0), h7a = harm (ra, 385.0), h7c = harm (rc, 385.0);
        check (fb < fa * 0.05 && h7c < h7a * 0.3 && fa > 0.3, "DIST: PRE high-pass keeps the sub out of the shaper, POST low-pass darkens it (no automatic low cut)",
               "55 Hz " + String (fa, 3) + " -> " + String (fb, 4) + ", 7th " + String (h7a, 3) + " -> " + String (h7c, 3));
    }
    {
        // OVERSAMPLING: aliasing (energy away from the harmonics of a 1.76 kHz hard clip) OFF > 2x > 4x >= 8x; CPU of 8x
        auto alias = [&] (int os, double& ms)
        {
            G4Processor q; { const int k = distLane (q, dist::Hard, 30.f, lane::Sine, 48.f); q.setP (dmId (k, dist::Os), (float) os); }
            const double t0 = Time::getMillisecondCounterHiRes();
            const auto o = render (q, hit, 0.35);
            ms = Time::getMillisecondCounterHiRes() - t0;
            constexpr int order = 13, N = 1 << order;
            juce::dsp::FFT fft (order); std::vector<float> buf (2 * N, 0.f);
            const int a = (int) (0.1 * SR);
            for (int i = 0; i < N; ++i) buf[(size_t) i] = o.getSample (0, a + i) * (0.5f - 0.5f * std::cos (6.2831853f * i / N));
            fft.performFrequencyOnlyForwardTransform (buf.data());
            const double f0 = 55.0 * 16.0;
            double al = 0, all = 0;
            for (int i = 2; i < N / 2; ++i)
            {
                const double hz = i * SR / N, e = (double) buf[(size_t) i] * buf[(size_t) i];
                const double h = hz / f0, d = std::abs (h - std::round (h)) * f0;
                all += e; if (d > 30.0) al += e;
            }
            return 10.0 * std::log10 (al / all + 1e-20);
        };
        double t[4] {}; double a[4];
        for (int os = 0; os < 4; ++os) a[os] = alias (os, t[os]);
        check (a[0] > a[1] + 3.0 && a[1] > a[2] + 3.0 && a[3] <= a[2] + 1.0 && a[2] < -40.0,
               "DIST: OVERSAMPLING OFF / 2x / 4x / 8x - less aliasing each step (4x = the engine's own rate)",
               String (a[0], 1) + " / " + String (a[1], 1) + " / " + String (a[2], 1) + " / " + String (a[3], 1) + " dB, render " + String (t[2], 0) + " / " + String (t[3], 0) + " ms");
    }
    {
        // AUTO GAIN: DRIVE 0 vs 40 dB much closer in level; CPU: 32 lanes x 3 stages at 8x stays real time
        auto lvl = [&] (float drive, bool ag)
        {
            G4Processor q; { const int k = distLane (q, dist::Soft, drive); q.setP (lid (k, "level"), -12.f); q.setP (dmId (k, dist::Auto), ag ? 1.f : 0.f); }
            return Decibels::gainToDecibels ((float) rms (render (q, hit, 0.35), 50, 200));
        };
        const float l0 = lvl (0.f, false), l40 = lvl (40.f, false), a0 = lvl (0.f, true), a40 = lvl (40.f, true);
        const float off = std::abs (l40 - l0), on = std::abs (a40 - a0);
        G4Processor heavy;
        for (int i = 0; i < 32; ++i)
        {
            const int k = srcLane (heavy, lane::Saw, 400.f);
            heavy.setP (pid (k, lane::D1On), 1.f); heavy.setP (dmId (k, dist::Os), 3.f);
            for (int s2 = 0; s2 < 3; ++s2) { heavy.setP (dsId (k, s2, dist::SOn), 1.f); heavy.setP (dsId (k, s2, dist::SPreHp), 100.f); heavy.setP (dsId (k, s2, dist::SPostLp), 8000.f); }
        }
        const double t0 = Time::getMillisecondCounterHiRes();
        render (heavy, hit, 0.4);
        const double rt = (Time::getMillisecondCounterHiRes() - t0) / 400.0;
        check (on < off * 0.4f && rt < 1.0, "DIST: AUTO GAIN keeps DRIVE 0 vs 40 dB close; 32 lanes x 3 stages x 8x renders faster than real time",
               String (l0, 1) + " / " + String (l40, 1) + " / " + String (a0, 1) + " / " + String (a40, 1) + ": " + String (off, 1) + " dB -> " + String (on, 1) + " dB, CPU x" + String (rt, 2) + " of real time");
    }
    {
        // CUSTOM: the drawn curve is the DSP (INVERT = the lane upside down), SYM mirrors the right half; it goes with undo / duplicate / lane presets
        G4Processor dry; { const int k = distLane (dry, dist::Custom, 0.f); dry.setP (pid (k, lane::D1On), 0.f); dry.setP (lid (k, "polarity"), 1.f); }
        G4Processor q; const int k = distLane (q, dist::Custom, 0.f);
        q.setCurve (k, 0, { curves::preset (7), false }, true);
        const auto rd = render (dry, hit, 0.35), rq = render (q, hit, 0.35);
        G4Processor h; const int kh = distLane (h, dist::Custom, 6.f); h.setCurve (kh, 0, { curves::preset (2), false }, true);
        G4Processor hs; const int ks = distLane (hs, dist::Custom, 6.f); hs.setCurve (ks, 0, { curves::preset (4), true }, true);
        G4Processor ha; const int ka = distLane (ha, dist::Custom, 6.f); ha.setCurve (ka, 0, { curves::preset (4), false }, true);
        const auto rs = render (hs, hit, 0.35), ra = render (ha, hit, 0.35);
        const bool symOk = harm (rs, 110.0) < 0.2 * harm (ra, 110.0);
        q.setCurve (k, 0, { curves::preset (0), false }, true);
        const auto rLin = render (q, hit, 0.35);
        q.undo.undo();
        const auto rUndo = render (q, hit, 0.35);
        const int k2 = q.laneDuplicate (k);
        q.setP (lid (k, "mute"), 1.f);
        const auto rDup = render (q, hit, 0.35);
        G4Processor lp; lp.laneInsertPreset (lanepresets::capture (q.apvts, k2)); lp.setP ("master_clip", 0.f);
        const auto rLp = render (lp, hit, 0.35);
        check (diffDb (rq, rd) < -40.0 && diffDb (rLin, rq) > -6.0 && diffDb (rUndo, rq) < -100.0 && diffDb (rDup, rq) < -100.0 && diffDb (rLp, rq) < -100.0 && symOk,
               "DIST: CUSTOM curve = the DSP (INVERT), SYM mirrors, undo / duplicate / lane preset carry it",
               String (diffDb (rq, rd), 0) + " / " + String (diffDb (rUndo, rq), 0) + " / " + String (diffDb (rDup, rq), 0) + " / " + String (diffDb (rLp, rq), 0) + " dB, sym " + String ((int) symOk));
    }
    {
        // KICK PROCESSING DISTORTION = the same 3-stage module, independent from the lanes'
        G4Processor a; a.newKick(); a.setP ("master_clip", 0.f);
        G4Processor b; b.newKick(); b.setP ("master_clip", 0.f); b.setP ("kp_d_on", 1.f); b.setP ("kd_s1_type", (float) dist::Foldback); b.setP ("kd_s2_on", 1.f); b.setP ("kd_s2_drive", 6.f);
        const auto ra = render (a, hit, 0.5), rb = render (b, hit, 0.5);
        const int tail = patch::ordered (b.apvts)[2];
        check (diffDb (ra, rb) > -10.0 && patch::getParam (b.apvts, dist::stage (tail, 0, dist::SType)) == (float) dist::Soft,
               "DIST: KICK PROCESSING DISTORTION (3 stages) works on the sum, the lanes keep their own", String (diffDb (ra, rb), 1) + " dB");
    }
    {
        // an old state (the one-knob DISTORTION) loads into STAGE 1 with the same type / drive; a parameter missing in a state = its default
        G4Processor q; const int k = distLane (q, dist::Hard, 20.f);
        q.setP (dmId (k, dist::Os), 3.f);
        auto st = q.fullState();
        st.removeProperty ("distFormat", nullptr);
        for (int i = st.getNumChildren(); --i >= 0;) if (st.getChild (i)["id"].toString().contains ("_ds_") || st.getChild (i)["id"].toString().startsWith ("kd_")) st.removeChild (i, nullptr);
        st.getChildWithProperty ("id", String (def (lane::proc (k, lane::D1Type)).id)).setProperty ("value", 1.f, nullptr);    // HARD CLIP (old list)
        st.getChildWithProperty ("id", String (def (lane::proc (k, lane::D1Drive)).id)).setProperty ("value", 20.f, nullptr);
        G4Processor r; r.setP (dmId (k, dist::Os), 1.f); r.setP ("kd_s1_drive", 33.f);
        r.restoreState (st);
        const bool moved = patch::getParam (r.apvts, dist::stage (k, 0, dist::SType)) == (float) dist::Hard && std::abs (patch::getParam (r.apvts, dist::stage (k, 0, dist::SDrive)) - 20.f) < 0.01f;
        const bool defs = patch::getParam (r.apvts, dist::param (k, dist::Os)) == (float) dist::Os4 && std::abs (patch::getParam (r.apvts, P::kdS1Drive) - 12.f) < 0.01f;
        check (moved && defs, "DIST: an old project's distortion -> STAGE 1; parameters missing in a saved state get their defaults", String ((int) moved) + String ((int) defs));
    }
    {
        // no clicks: OUTPUT -24 dB in the middle of a note glides (5 ms) - the biggest sample step stays like the steady wave's
        G4Processor q; const int k = distLane (q, dist::Soft, 6.f);
        q.prepareToPlay (SR, 256);
        AudioBuffer<float> buf (2, 256); std::vector<float> o;
        for (int b = 0; b < 40; ++b)
        {
            MidiBuffer mb; if (b == 0) mb.addEvent (MidiMessage::noteOn (1, 57, 1.f), 0);
            if (b == 20) q.setP (dsId (k, 0, dist::SOut), -24.f);
            buf.clear(); q.processBlock (buf, mb);
            for (int i = 0; i < 256; ++i) o.push_back (buf.getSample (0, i));
        }
        float stepBefore = 0.f, stepAt = 0.f;
        for (int i = 1; i < (int) o.size(); ++i)
        {
            const float d = std::abs (o[(size_t) i] - o[(size_t) i - 1]);
            if (i > 2000 && i < 20 * 256) stepBefore = std::max (stepBefore, d);
            if (i >= 20 * 256 && i < 21 * 256) stepAt = std::max (stepAt, d);
        }
        check (stepAt <= stepBefore * 1.05f, "DIST: a jump of OUTPUT is smoothed (no click)", String (stepBefore, 4) + " vs " + String (stepAt, 4));
    }
    // the retired stages (POST EQ / DISTORTION 2 / ASYM) never run, even when an old project has them ON
    {
        G4Processor a; srcLane (a, lane::Sine, 300.f);
        G4Processor b; { const int k = srcLane (b, lane::Sine, 300.f); b.setP (pid (k, lane::PoqOn), 1.f); b.setP (pid (k, lane::PoqLow), 12.f);
                         b.setP (pid (k, lane::D2On), 1.f); b.setP (pid (k, lane::D2Drive), 30.f); b.setP (pid (k, lane::AsOn), 1.f); b.setP (pid (k, lane::AsBias), 0.8f); }
        const double d = diffDb (render (a, hit, 0.4), render (b, hit, 0.4));
        check (d < -100.0, "PROC: lane FX = EQ / DISTORTION / CLIP only (retired stages never run)", String (d, 0) + " dB");
    }
    // PRE EQ bell +12 dB at 2 kHz on WHITE noise: the band comes up ~12 dB, 200 Hz stays
    {
        auto make = [&] (bool on)
        {
            G4Processor q; const int k = srcLane (q, lane::Noise, 400.f); q.setP (lid (k, "noise_width"), 0.f); q.setP (lid (k, "noise_freq"), 18000.f);
            q.setP (pid (k, lane::PeqOn), on ? 1.f : 0.f); q.setP (pid (k, lane::PeqFreq), 2000.f); q.setP (pid (k, lane::PeqGain), 12.f); q.setP (pid (k, lane::PeqQ), 2.f);
            q.setP (lid (k, "sustain"), 1.f);
            return render (q, hit, 0.4);
        };
        const auto a = make (false), b = make (true);
        const double up = 10 * std::log10 (bandEnergy (b, 20, 300, 1900, 2100) / bandEnergy (a, 20, 300, 1900, 2100));
        const double low = 10 * std::log10 (bandEnergy (b, 20, 300, 180, 220) / bandEnergy (a, 20, 300, 180, 220));
        check (std::abs (up - 12.0) < 2.0 && std::abs (low) < 1.0, "PROC: PRE EQ bell +12 dB at 2 kHz", String (up, 1) + " dB at 2 kHz, " + String (low, 1) + " dB at 200 Hz");
    }
    // the chain never depends on the block size
    {
        auto make = [&] (G4Processor& q)
        {
            q.newKick();
            for (int k : patch::ordered (q.apvts))
            {
                q.setP (pid (k, lane::D1On), 1.f); q.setP (pid (k, lane::PoqOn), 1.f); q.setP (pid (k, lane::PoqGain), -6.f);
                q.setP (pid (k, lane::AsOn), 1.f); q.setP (pid (k, lane::ClOn), 1.f);
            }
            q.setP ("kp_eq_on", 1.f); q.setP ("kp_eq_low", 4.f); q.setP ("kp_d_on", 1.f); q.setP ("kp_sat_on", 1.f); q.setP ("kp_cl_on", 1.f);
        };
        G4Processor a; make (a); const auto ra = render (a, hit, 0.6, 512);
        G4Processor b; make (b); const auto rb = render (b, hit, 0.6, 37);
        check (diffDb (ra, rb) < -100.0, "PROC: the full chain sounds the same with any block size", String (diffDb (ra, rb), 0) + " dB");
    }
    {
        // PITCH HOLD keeps the start pitch, then the drop; LINEAR drops straight
        G4Processor q; const int k = srcLane (q, lane::Sine, 300.f);
        q.setP (lid (k, "pitch_start"), 24.f); q.setP (lid (k, "pitch_hold"), 30.f); q.setP (lid (k, "pitch_time"), 40.f); q.setP (lid (k, "pitch_shape"), 4.f);
        const auto o = render (q, hit, 0.3);
        const double held = pitchAt (o, 5, 20), mid = pitchAt (o, 42, 14), end = pitchAt (o, 120, 100);
        check (std::abs (held - 220.0) < 8.0 && mid > 70.0 && mid < 170.0 && std::abs (end - 55.0) < 1.5, "PITCH: HOLD keeps the start pitch, LINEAR drops straight",
               String (held, 0) + " Hz held, " + String (mid, 0) + " Hz mid-drop, " + String (end, 1) + " Hz end");
        G4Processor r; const int kr = srcLane (r, lane::Sine, 300.f); r.setP (lid (kr, "pitch_start"), 24.f); r.setP (lid (kr, "pitch_shape"), 4.f);
        check (diffDb (render (r, hit, 0.3), o) > -10.0, "PITCH: the HOLD control changes the sound");
    }
    // ---- LANE PRESETS: save a lane (+ its chain) and insert it = the same sound; a file round trip too
    {
        G4Processor a; a.newKick();
        const int k = patch::ordered (a.apvts)[2];
        a.setP (def (lane::proc (k, lane::D1On)).id, 1.f); a.setP (def (dist::stage (k, 0, dist::SDrive)).id, 20.f); a.setP (def (lane::src (k, lane::Tone)).id, 0.9f);
        const auto t = lanepresets::capture (a.apvts, k);
        const File f = outDir.getChildFile ("lane_test.4gl");
        lanepresets::save (t, f);
        G4Processor b; const int kb = b.laneInsertPreset (lanepresets::load (f));
        a.setP (def (lane::param (k, lane::Solo)).id, 1.f);
        const double d = diffDb (render (a, hit, 0.6), render (b, hit, 0.6));
        check (kb >= 0 && d < -100.0 && patch::name (b.apvts, kb) == "TAIL", "LANE PRESET: save -> file -> insert = the same lane (sound, name)", String (d, 0) + " dB");
    }
    // ======== LFO MODULATION (owner spec FourGE/LFO_MODULATION.md) ========
    auto addLfo = [] (G4Processor& q, const String& id, float amount, float rate, int shape, bool retrig = true, float delayMs = 0.f, bool sync = false, int div = 5)
    {
        auto t = mods::makeDefault (mods::indexOf (id));
        t.setProperty ("amount", amount, nullptr); t.setProperty ("rate", rate, nullptr); t.setProperty ("retrig", retrig, nullptr);
        t.setProperty ("delay", delayMs, nullptr); t.setProperty ("sync", sync, nullptr); t.setProperty ("div", div, nullptr);
        t.setProperty ("points", mods::toText (g4::dsp::mod::preset (shape)), nullptr);
        q.step ("Assign LFO"); mods::add (q.apvts, t, &q.undo);
        return t;
    };
    {
        // a SQUARE LFO (10 Hz, -100 %) on the lane VOLUME: on / off every 50 ms; amount 0 = no change at all
        auto make = [&] (G4Processor& q, float amount) { const int k = srcLane (q, lane::Sine, 400.f); q.setP (lid (k, "pitch_start"), 0.f); addLfo (q, lid (k, "level"), amount, 10.f, g4::dsp::mod::ShSquare); };
        G4Processor a; srcLane (a, lane::Sine, 400.f); a.setP (lid (0, "pitch_start"), 0.f);
        G4Processor b; make (b, 0.f);
        G4Processor c; make (c, -1.f);
        const auto ra = render (a, hit, 0.4), rb = render (b, hit, 0.4), rc = render (c, hit, 0.4);
        // (the square = +1 for 50 ms then -1; AMOUNT -100 % turns it upside down: first silent, then the knob at its top)
        const double first = rms (rc, 10, 30), second = rms (rc, 60, 30), ref = rms (ra, 60, 30);
        check (diffDb (ra, rb) < -100.0 && first < 0.05 * ref && second > 0.99 * ref && ref > 0.1,
               "LFO: SQUARE on VOLUME switches the lane off / up every 50 ms; AMOUNT 0 = no change",
               "first half " + String (first, 4) + ", second half " + String (second, 3) + " (no LFO " + String (ref, 3) + ")");
    }
    {
        // RETRIG: every kick the same; FREE (no retrig): the LFO runs on, two kicks differ. DELAY: nothing for the first 100 ms
        const Events two { { 0, MidiMessage::noteOn (1, 57, 1.f) }, { (int) (0.5 * SR), MidiMessage::noteOn (1, 57, 1.f) } };
        auto make = [&] (G4Processor& q, bool retrig, float delayMs) { const int k = srcLane (q, lane::Saw, 300.f); addLfo (q, lid (k, "tune"), 0.3f, 7.3f, g4::dsp::mod::ShSine, retrig, delayMs); };
        auto halves = [&] (const AudioBuffer<float>& r) { AudioBuffer<float> h1 (2, (int) (0.3 * SR)), h2 (2, (int) (0.3 * SR)); for (int c = 0; c < 2; ++c) { h1.copyFrom (c, 0, r, c, 0, h1.getNumSamples()); h2.copyFrom (c, 0, r, c, (int) (0.5 * SR), h2.getNumSamples()); } return diffDb (h1, h2); };
        G4Processor a; make (a, true, 0.f); G4Processor b; make (b, false, 0.f);
        const double dRe = halves (render (a, two, 0.9)), dFree = halves (render (b, two, 0.9));
        G4Processor c; make (c, true, 100.f); G4Processor d; srcLane (d, lane::Saw, 300.f);
        const auto rc = render (c, hit, 0.3), rd = render (d, hit, 0.3);
        AudioBuffer<float> c1 (2, (int) (0.09 * SR)), d1 (2, (int) (0.09 * SR));
        for (int ch = 0; ch < 2; ++ch) { c1.copyFrom (ch, 0, rc, ch, 0, c1.getNumSamples()); d1.copyFrom (ch, 0, rd, ch, 0, d1.getNumSamples()); }
        check (dRe < -60.0 && dFree > -20.0 && diffDb (c1, d1) < -100.0 && diffDb (rc, rd) > -20.0, "LFO: RETRIG = every kick the same, FREE runs on, DELAY holds it off",
               "retrig " + String (dRe, 0) + " dB, free " + String (dFree, 0) + " dB, delay first 90 ms " + String (diffDb (c1, d1), 0) + " dB");
    }
    {
        // the pitch really moves: TUNE +/- (square, +100 %) -> high, then low
        G4Processor q; const int k = srcLane (q, lane::Sine, 400.f); q.setP (lid (k, "pitch_start"), 0.f); q.setP (lid (k, "tune"), 12.f);
        addLfo (q, lid (k, "tune"), 0.125f, 5.f, g4::dsp::mod::ShSquare);      // (TUNE +12 st, 12.5 % of 96 st = 12 st up, then 12 st down)
        const auto o = render (q, hit, 0.4);
        const double hi = pitchAt (o, 20, 60), lo = pitchAt (o, 120, 60);
        check (std::abs (hi - 220.0) < 6.0 && std::abs (lo - 55.0) < 2.0, "LFO: on TUNE the pitch jumps an octave up / down", String (hi, 1) + " / " + String (lo, 1) + " Hz");
    }
    {
        // any knob: lane FX, KICK PROCESSING, MASTER; BPM SYNC; any block size; the KICK PREVIEW hears it too
        auto base = [&] (G4Processor& q) { q.newKick(); q.setP ("kp_d_on", 1.f); q.setP ("kp_eq_on", 1.f); q.setP (pid (patch::ordered (q.apvts)[1], lane::D1On), 1.f); };
        G4Processor a; base (a);
        StringArray dead;
        const String ids[] { def (dist::stage (patch::ordered (a.apvts)[1], 0, dist::SDrive)).id, "kd_s1_drive", "kp_eq_low", "master_gain", lid (patch::ordered (a.apvts)[2], "decay") };
        const auto ra = render (a, hit, 0.6);
        for (auto& id : ids) { G4Processor q; base (q); addLfo (q, id, 0.6f, 9.f, g4::dsp::mod::ShTriangle); if (diffDb (render (q, hit, 0.6), ra) < -40.0) dead.add (id); }
        G4Processor s1; base (s1); addLfo (s1, "kd_s1_drive", 0.6f, 1.f, g4::dsp::mod::ShSawUp, true, 0.f, true, 6);
        G4Processor s2; base (s2); addLfo (s2, "kd_s1_drive", 0.6f, 1.f, g4::dsp::mod::ShSawUp, true, 0.f, true, 3);
        const double dSync = diffDb (render (s1, hit, 0.6), render (s2, hit, 0.6));
        G4Processor b1; base (b1); addLfo (b1, "kd_s1_drive", 0.6f, 9.f, g4::dsp::mod::ShTriangle);
        G4Processor b2; base (b2); addLfo (b2, "kd_s1_drive", 0.6f, 9.f, g4::dsp::mod::ShTriangle);
        const double dBlk = diffDb (render (b1, hit, 0.6, 512), render (b2, hit, 0.6, 61));
        Frame f; for (int i = 0; i < P::count; ++i) f.v[(size_t) i] = patch::getParam (b1.apvts, i);
        const auto pNo = preview::render (f, 26), pYes = preview::render (f, 26, {}, 48000.0, b1.mods.shared());
        float dv = 0.f; for (size_t i = 0; i < pNo.hi.size(); ++i) dv = std::max (dv, std::abs (pNo.hi[i] - pYes.hi[i]));
        check (dead.isEmpty() && dSync > -20.0 && dBlk < -100.0 && dv > 0.01f, "LFO: works on lane FX / KICK PROCESSING / MASTER / AMP knobs, BPM SYNC, any block size, in the PREVIEW",
               (dead.isEmpty() ? String() : "dead: " + dead.joinIntoString (", ") + "  ") + "sync 1/16 vs 1/2 " + String (dSync, 0) + " dB, block " + String (dBlk, 0) + " dB, preview " + String (dv, 3));
    }
    {
        // two LFOs on one knob (own AMOUNT each); undo removes an assignment; delete / duplicate a lane takes its LFOs along;
        // saved in the project; a lane preset carries them
        G4Processor q; q.newKick();
        const auto o = patch::ordered (q.apvts);
        addLfo (q, lid (o[2], "level"), 0.3f, 3.f, g4::dsp::mod::ShSine); addLfo (q, lid (o[2], "level"), -0.2f, 11.f, g4::dsp::mod::ShSawDown);
        const bool two = mods::count (q.apvts, mods::indexOf (lid (o[2], "level"))) == 2 && q.mods.audio() != nullptr && q.mods.audio()->lfos.size() == 2;
        q.undo.undo();
        const bool undone = mods::count (q.apvts, mods::indexOf (lid (o[2], "level"))) == 1 && q.mods.audio()->lfos.size() == 1;
        const int d = q.laneDuplicate (o[2]);
        const bool dup = d >= 0 && mods::count (q.apvts, mods::indexOf (lid (d, "level"))) == 1;
        MemoryBlock mb; q.getStateInformation (mb);
        G4Processor r; r.setStateInformation (mb.getData(), (int) mb.getSize());
        const bool saved = mods::count (r.apvts, mods::indexOf (lid (o[2], "level"))) == 1 && r.mods.audio()->lfos.size() == 2
                        && diffDb (render (q, hit, 0.6), render (r, hit, 0.6)) < -100.0;
        const auto t = lanepresets::capture (q.apvts, o[2]);
        G4Processor s; const int ks = s.laneInsertPreset (t);
        const bool preset = ks >= 0 && mods::count (s.apvts, mods::indexOf (lid (ks, "level"))) == 1;
        q.laneRemove (d);
        const bool gone = mods::count (q.apvts, mods::indexOf (lid (d, "level"))) == 0 && q.mods.audio()->lfos.size() == 1;
        q.newKick();
        const bool fresh = q.mods.audio()->lfos.empty();
        check (two && undone && dup && saved && preset && gone && fresh, "LFO: 2 on one knob, undo, duplicate / delete lane, saved in the project, in lane presets, NEW KICK starts clean",
               String ((int) two) + String ((int) undone) + String ((int) dup) + String ((int) saved) + String ((int) preset) + String ((int) gone) + String ((int) fresh));
    }
    // ENV = a modulation source beside the LFOs (one drawn pass over TIME after each kick, unipolar 0..1, then it holds the end)
    auto addEnv = [] (G4Processor& q, const String& id, float amount, float timeMs, int shape, bool sync = false, int div = 4)
    {
        auto t = mods::makeDefault (mods::indexOf (id), true);
        t.setProperty ("amount", amount, nullptr); t.setProperty ("time", timeMs, nullptr); t.setProperty ("sync", sync, nullptr); t.setProperty ("div", div, nullptr);
        t.setProperty ("points", mods::toText (g4::dsp::mod::envPreset (shape)), nullptr);
        q.step ("Assign ENV"); mods::add (q.apvts, t, &q.undo);
        return t;
    };
    {
        // DECAY, AMOUNT -100 % on VOLUME: the lane starts silent and comes up to the knob after TIME (100 ms); AMOUNT 0 = no change
        auto make = [&] (G4Processor& q, float amount) { const int k = srcLane (q, lane::Sine, 400.f); q.setP (lid (k, "pitch_start"), 0.f); addEnv (q, lid (k, "level"), amount, 100.f, g4::dsp::mod::EnvDecay); };
        G4Processor a; srcLane (a, lane::Sine, 400.f); a.setP (lid (0, "pitch_start"), 0.f);
        G4Processor b; make (b, 0.f);
        G4Processor c; make (c, -1.f);
        const auto ra = render (a, hit, 0.4), rb = render (b, hit, 0.4), rc = render (c, hit, 0.4);
        const double first = rms (rc, 0, 6), late = rms (rc, 150, 60), ref = rms (ra, 150, 60), refFirst = rms (ra, 0, 6);
        check (diffDb (ra, rb) < -100.0 && first < 0.25 * refFirst && std::abs (late / ref - 1.0) < 0.01 && ref > 0.1,
               "ENV: DECAY on VOLUME (-100 %) = silent start, the knob's level after TIME; AMOUNT 0 = no change",
               "first 6 ms " + String (first, 4) + " (no ENV " + String (refFirst, 3) + "), after TIME " + String (late, 3) + " / " + String (ref, 3));
    }
    {
        // HOLD-DROP on TUNE (+12 st over 200 ms): an octave up at the start, the knob's pitch after TIME
        G4Processor q; const int k = srcLane (q, lane::Sine, 400.f); q.setP (lid (k, "pitch_start"), 0.f); q.setP (lid (k, "tune"), 12.f);
        addEnv (q, lid (k, "tune"), 0.125f, 200.f, g4::dsp::mod::EnvHoldDrop);
        const auto o = render (q, hit, 0.5);
        const double hi = pitchAt (o, 10, 60), lo = pitchAt (o, 250, 80);
        check (std::abs (hi - 220.0) < 6.0 && std::abs (lo - 110.0) < 3.0, "ENV: HOLD-DROP on TUNE = an octave up at the start, then the knob's pitch", String (hi, 1) + " / " + String (lo, 1) + " Hz");
    }
    {
        // every kick the same (it always restarts), any block size, SYNC length (1/4 vs 1/2) differs, TIME changes it,
        // saved in the project + undo, the knob tag says ENV
        const Events two { { 0, MidiMessage::noteOn (1, 57, 1.f) }, { (int) (0.5 * SR), MidiMessage::noteOn (1, 57, 1.f) } };
        auto make = [&] (G4Processor& q, float timeMs, bool sync = false, int div = 4) { q.newKick(); addEnv (q, "kd_s1_drive", 0.7f, timeMs, g4::dsp::mod::EnvPluck, sync, div); q.setP ("kp_d_on", 1.f); };
        G4Processor a; make (a, 150.f);
        G4Processor h; { const int k = srcLane (h, lane::Saw, 300.f); addEnv (h, lid (k, "tune"), 0.2f, 150.f, g4::dsp::mod::EnvPluck); }   // (NEW KICK has noise: two hits differ anyway)
        const auto r2 = render (h, two, 0.95);
        AudioBuffer<float> h1 (2, (int) (0.4 * SR)), h2 (2, (int) (0.4 * SR));
        for (int c = 0; c < 2; ++c) { h1.copyFrom (c, 0, r2, c, 0, h1.getNumSamples()); h2.copyFrom (c, 0, r2, c, (int) (0.5 * SR), h2.getNumSamples()); }
        const double dHits = diffDb (h1, h2);
        G4Processor b; make (b, 150.f);
        const double dBlk = diffDb (render (a, hit, 0.6, 512), render (b, hit, 0.6, 61));
        G4Processor s1; make (s1, 150.f, true, 4); G4Processor s2; make (s2, 150.f, true, 3);
        const double dSync = diffDb (render (s1, hit, 0.6), render (s2, hit, 0.6));
        G4Processor t2; make (t2, 600.f);
        G4Processor none; none.newKick(); none.setP ("kp_d_on", 1.f);
        const auto rNone = render (none, hit, 0.6), rA = render (a, hit, 0.6);
        const double dTime = diffDb (rA, render (t2, hit, 0.6)), dOn = diffDb (rA, rNone);
        MemoryBlock mb; a.getStateInformation (mb);
        G4Processor r; r.setStateInformation (mb.getData(), (int) mb.getSize());
        const auto all = mods::forTarget (r.apvts, mods::indexOf ("kd_s1_drive"));
        const bool saved = all.size() == 1 && mods::isEnv (all[0]) && r.mods.audio()->lfos.size() == 1 && r.mods.audio()->lfos[0].env
                        && diffDb (rA, render (r, hit, 0.6)) < -100.0;
        a.undo.undo(); a.undo.undo();
        const bool undone = mods::count (a.apvts, mods::indexOf ("kd_s1_drive")) == 0;
        check (dHits < -100.0 && dBlk < -100.0 && dSync > -40.0 && dTime > -40.0 && dOn > -40.0 && saved && undone,
               "ENV: every kick the same, any block size, SYNC length, TIME, saved in the project, undo",
               "hits " + String (dHits, 0) + " dB, block " + String (dBlk, 0) + " dB, sync " + String (dSync, 0) + " dB, time " + String (dTime, 0)
                 + " dB, vs none " + String (dOn, 0) + " dB, saved " + String ((int) saved) + ", undo " + String ((int) undone));
    }
    // ---- MACRO SYSTEM (owner spec FourGE/MACRO_SYSTEM.md)
    auto addMacro = [] (G4Processor& q, int m, const String& id, float mn, float mx, float amount = 1.f, int curve = 0, bool invert = false)
    {
        auto a = q.macroAssign (m, mods::indexOf (id));
        a.setProperty ("min", mn, nullptr); a.setProperty ("max", mx, nullptr); a.setProperty ("amount", amount, nullptr);
        a.setProperty ("curve", curve, nullptr); a.setProperty ("invert", invert, nullptr);
        return a;
    };
    auto tuneLane = [&] (G4Processor& q) { const int k = srcLane (q, lane::Sine, 400.f); q.setP (lid (k, "pitch_start"), 0.f); q.setP (lid (k, "tune"), 12.f); return k; };
    auto hzWith = [&] (G4Processor& q) { return pitchAt (render (q, hit, 0.3), 30, 150); };
    {
        // TUNE (own setting +12 st = 110 Hz), MAX +24 st: the macro at 0 = the knob's own setting, 100 % = MAX; the 4 CURVES at 50 % / 25 %
        G4Processor none; tuneLane (none);
        G4Processor z; { const int k = tuneLane (z); addMacro (z, 0, lid (k, "tune"), 0.f, 24.f); }
        const double d0 = diffDb (render (none, hit, 0.3), render (z, hit, 0.3));
        auto at = [&] (float v, int curve, bool inv = false) { G4Processor q; const int k = tuneLane (q); addMacro (q, 0, lid (k, "tune"), 0.f, 24.f, 1.f, curve, inv); q.setP ("macro_1", v); return hzWith (q); };
        const double full = at (1.f, 0), lin = at (0.5f, 0), ex = at (0.5f, 1), lg = at (0.5f, 2), sc = at (0.25f, 3), l25 = at (0.25f, 0), inv = at (1.f, 0, true);
        const float baseAfter = patch::getParam (z.apvts, mods::indexOf (lid (patch::ordered (z.apvts)[0], "tune")));
        auto near = [] (double a, double b) { return std::abs (a / b - 1.0) < 0.015; };
        check (d0 < -100.0 && near (full, 220.0) && near (lin, 155.56) && near (ex, 123.5) && near (lg, 194.5) && near (sc, 122.6) && near (l25, 130.8) && near (inv, 55.0) && baseAfter == 12.f,
               "MACRO: 0 = the knob's own value, 100 % = MAX, LINEAR / EXP / LOG / S-CURVE, INVERT = towards MIN, the knob itself never changes",
               "neutral " + String (d0, 0) + " dB, " + String (full, 1) + " / lin " + String (lin, 1) + " exp " + String (ex, 1) + " log " + String (lg, 1) + " s(25%) " + String (sc, 1)
                 + " lin(25%) " + String (l25, 1) + " inv " + String (inv, 1) + " Hz, knob " + String (baseAfter, 1));
    }
    {
        // BIPOLAR: 50 % = neutral, 0 = MIN, 100 % = MAX; two macros on one knob add up (in any order); AMOUNT; OFF assignment / OFF macro = nothing
        auto bip = [&] (float v) { G4Processor q; const int k = tuneLane (q); addMacro (q, 2, lid (k, "tune"), 0.f, 24.f); q.step ("b"); macros::setBipolar (q.apvts, 2, true, &q.undo); if (v >= 0.f) q.setP ("macro_3", v); return hzWith (q); };
        const double bMid = bip (-1.f), bLo = bip (0.f), bHi = bip (1.f);
        G4Processor a; { const int k = tuneLane (a); addMacro (a, 0, lid (k, "tune"), 0.f, 24.f); addMacro (a, 1, lid (k, "tune"), 0.f, 24.f, 0.5f); a.setP ("macro_1", 0.5f); a.setP ("macro_2", 1.f); }
        G4Processor b; { const int k = tuneLane (b); addMacro (b, 1, lid (k, "tune"), 0.f, 24.f, 0.5f); addMacro (b, 0, lid (k, "tune"), 0.f, 24.f); b.setP ("macro_1", 0.5f); b.setP ("macro_2", 1.f); }
        const auto ra = render (a, hit, 0.3);
        const double sum = pitchAt (ra, 30, 150), order = diffDb (ra, render (b, hit, 0.3));
        G4Processor none; tuneLane (none); const auto rn = render (none, hit, 0.3);
        G4Processor c; { const int k = tuneLane (c); auto x = addMacro (c, 0, lid (k, "tune"), 0.f, 24.f); x.setProperty ("on", false, nullptr); c.setP ("macro_1", 1.f); }
        G4Processor d; { const int k = tuneLane (d); addMacro (d, 0, lid (k, "tune"), 0.f, 24.f); macros::setEnabled (d.apvts, 0, false, nullptr); d.setP ("macro_1", 1.f); }
        const double offA = diffDb (rn, render (c, hit, 0.3)), offM = diffDb (rn, render (d, hit, 0.3));
        auto near = [] (double x, double y) { return std::abs (x / y - 1.0) < 0.015; };
        check (near (bMid, 110.0) && near (bLo, 55.0) && near (bHi, 220.0) && near (sum, 220.0) && order < -100.0 && offA < -100.0 && offM < -100.0,
               "MACRO: BIPOLAR (50 % = neutral), 2 macros on one knob add up in any order, AMOUNT, assignment / macro OFF = nothing",
               "bip " + String (bLo, 1) + " / " + String (bMid, 1) + " / " + String (bHi, 1) + " Hz, sum " + String (sum, 1) + " Hz, order " + String (order, 0) + " dB, off " + String (offA, 0) + " / " + String (offM, 0) + " dB");
    }
    {
        // no zipper / click: the macro jumps 0 -> 100 % (VOLUME towards -60 dB) between two host blocks = a smooth ~15 ms fade
        G4Processor q; const int k = srcLane (q, lane::Sine, 400.f); q.setP (lid (k, "pitch_start"), 0.f);
        addMacro (q, 0, lid (k, "level"), -60.f, -60.f);
        const int block = 441; q.prepareToPlay (SR, block);
        AudioBuffer<float> out (2, (int) (0.3 * SR)), buf (2, block);
        for (int pos = 0; pos < out.getNumSamples(); pos += block)
        {
            if (pos == (int) (0.1 * SR)) q.setP ("macro_1", 1.f);
            buf.clear(); MidiBuffer mb; if (pos == 0) mb.addEvent (MidiMessage::noteOn (1, 57, 1.f), 0);
            q.processBlock (buf, mb);
            for (int c = 0; c < 2; ++c) out.copyFrom (c, pos, buf, c, 0, std::min (block, out.getNumSamples() - pos));
        }
        const double before = rms (out, 90, 10), r1 = rms (out, 100, 1), r10 = rms (out, 110, 5), late = rms (out, 200, 20);
        double maxStep = 0.0; for (int i = (int) (0.1 * SR) - 64; i < (int) (0.1 * SR) + 64; ++i) maxStep = std::max (maxStep, (double) std::abs (out.getSample (0, i + 1) - out.getSample (0, i)));
        double maxStepBefore = 0.0; for (int i = (int) (0.08 * SR); i < (int) (0.09 * SR); ++i) maxStepBefore = std::max (maxStepBefore, (double) std::abs (out.getSample (0, i + 1) - out.getSample (0, i)));
        check (r1 > 0.1 * before && r1 < 0.97 * before && r10 < r1 && late < 0.01 * before && maxStep <= maxStepBefore * 1.5,
               "MACRO: a jump of the macro = a smooth fade (no click / zipper)",
               "before " + String (before, 3) + ", +1 ms " + String (r1, 3) + ", +10 ms " + String (r10, 3) + ", +100 ms " + String (late, 4) + ", max step " + String (maxStep, 4) + " / " + String (maxStepBefore, 4));
    }
    {
        // saved (names, BIPOLAR, assignments, values), undo, lanes take their assignments along, a missing target is ignored,
        // switches / lists cannot be assigned, renaming keeps the automation ID, NEW KICK: macros 1-7 move the sound, at 0 = the plain kick
        G4Processor q; q.newKick();
        const auto o = patch::ordered (q.apvts);
        const int nNew = (int) macros::assigns (q.apvts).size();
        G4Processor plain; plain.newKick(); macros::clearAssigns (plain.apvts, nullptr);
        const double neutral = diffDb (render (plain, hit, 0.6), render (q, hit, 0.6));
        StringArray dead;
        for (int m = 0; m < 8; ++m) { G4Processor r; r.newKick(); r.setP (def (macro::param (m)).id, 1.f); if (diffDb (render (r, hit, 0.6), render (plain, hit, 0.6)) > -30.0) {} else dead.add (macros::name (r.apvts, m)); }
        q.step ("n"); macros::setName (q.apvts, 3, "dirt", &q.undo); macros::setBipolar (q.apvts, 5, true, &q.undo); q.setP ("macro_4", 0.7f);
        MemoryBlock mb; q.getStateInformation (mb);
        G4Processor r; r.setStateInformation (mb.getData(), (int) mb.getSize());
        const bool saved = macros::name (r.apvts, 3) == "DIRT" && macros::bipolar (r.apvts, 5) && (int) macros::assigns (r.apvts).size() == nNew
                        && diffDb (render (q, hit, 0.6), render (r, hit, 0.6)) < -100.0 && String (def (P::macro4).id) == "macro_4";
        const int before = (int) macros::assigns (q.apvts).size();
        addMacro (q, 7, lid (o[1], "pan"), -1.f, 1.f);
        q.undo.undo();
        const bool undone = (int) macros::assigns (q.apvts).size() == before;
        const int nTail = (int) macros::forTarget (q.apvts, mods::indexOf (lid (o[2], "decay"))).size();
        const int d = q.laneDuplicate (o[2]);
        const bool dup = d >= 0 && (int) macros::forTarget (q.apvts, mods::indexOf (lid (d, "decay"))).size() == nTail && nTail > 0;
        q.laneRemove (d);
        const bool gone = macros::forTarget (q.apvts, mods::indexOf (lid (d, "decay"))).empty();
        auto bad = macros::makeAssign (q.apvts, 0, P::masterGain); bad.setProperty ("target", "no_such_knob", nullptr); macros::tree (q.apvts, nullptr, true).appendChild (bad, nullptr);
        const bool missing = q.mods.audio() != nullptr && (int) q.mods.audio()->macros.size() == (int) macros::assigns (q.apvts).size() - 1;
        const bool noSwitch = ! q.macroAssign (0, mods::indexOf (lid (o[1], "mute"))).isValid() && ! q.macroAssign (0, mods::indexOf (lid (o[1], "source"))).isValid();
        check (nNew > 10 && neutral < -100.0 && dead.isEmpty() && saved && undone && dup && gone && missing && noSwitch,
               "MACRO: NEW KICK map (all 8 macros move it, 0 = plain), saved, undo, duplicate / delete lane, missing target ignored, switches not assignable",
               String (nNew) + " assignments, neutral " + String (neutral, 0) + " dB" + (dead.isEmpty() ? String() : ", dead: " + dead.joinIntoString (", "))
                 + "  " + String ((int) saved) + String ((int) undone) + String ((int) dup) + String ((int) gone) + String ((int) missing) + String ((int) noSwitch));
    }
    {
        // CPU: 200 assignments over 32 lanes' knobs move with 8 macros - still far below real time
        G4Processor q; q.newKick();
        const auto o = patch::ordered (q.apvts);
        int n = 0;
        for (int m = 0; m < 8; ++m) for (int k : o) for (const char* f : { "level", "decay", "tune", "pitch_time", "attack" }) { if (q.macroAssign (m, mods::indexOf (lid (k, f))).isValid()) ++n; }
        for (int m = 0; m < 8; ++m) q.setP (def (macro::param (m)).id, 0.3f);
        G4Processor plain; plain.newKick();
        const auto t0 = Time::getMillisecondCounterHiRes(); render (plain, hit, 2.0); const auto t1 = Time::getMillisecondCounterHiRes(); render (q, hit, 2.0); const auto t2 = Time::getMillisecondCounterHiRes();
        const double extra = ((t2 - t1) - (t1 - t0)) / 2000.0;
        check (n >= 150 && extra < 0.05, "MACRO: 8 macros x many knobs cost almost nothing", String (n) + " assignments, extra " + String (extra * 100.0, 1) + " % of real time");
    }

    // ---- CONTROL LANES / RISE (FourGE/CONTROL_LANES.md): a silent lane that rises in its window and moves knobs of other lanes
    {
        // the tune lane: own +12 st (110 Hz); a RISE lane moves its TUNE to +24 st (220 Hz)
        auto riseKick = [&] (G4Processor& q, float bpm = 150.f) { q.setP ("tempo_local", bpm); const int k = tuneLane (q); q.setP (lid (k, "length"), 900.f); return k; };
        auto addCtl = [&] (G4Processor& q, int target) { const int c = q.laneAdd (lane::Control, lane::Sine); auto a = q.ctrlAssign (c, mods::indexOf (lid (target, "tune"))); a.setProperty ("min", 0.f, nullptr); a.setProperty ("max", 24.f, nullptr); return c; };
        auto near = [] (double a, double b, double tol = 0.03) { return std::abs (a / b - 1.0) < tol; };
        {
            // FREE 100 .. 200 ms, LINEAR: 110 Hz before, rising inside, 220 Hz after (HOLD); a control lane alone is silent
            G4Processor q; const int k = riseKick (q); const int c = addCtl (q, k);
            q.setP (lid (c, "sync"), 0.f); q.setP (lid (c, "start"), 100.f); q.setP (lid (c, "length"), 100.f);
            const auto r = render (q, hit, 0.5);
            const double before = pitchAt (r, 30, 60), mid = pitchAt (r, 135, 30), after = pitchAt (r, 250, 150);
            G4Processor solo; solo.setP ("tempo_local", 150.f); const int c2 = solo.laneAdd (lane::Control, lane::Sine); juce::ignoreUnused (c2);
            const double silent = rms (render (solo, hit, 0.5), 0, 500);
            check (near (before, 110.0) && mid > 125.0 && mid < 200.0 && near (after, 220.0) && silent < 1.0e-6,
                   "CONTROL: FREE window - the knob's own value before START, a rise inside, MAX after (HOLD); the control lane makes no sound",
                   String (before, 1) + " -> " + String (mid, 1) + " -> " + String (after, 1) + " Hz, alone rms " + String (silent, 7));
        }
        {
            // the default RISE = 1/4 @ 75 %: 300 .. 400 ms at 150 BPM, 375 .. 500 ms at 120 BPM (follows the tempo)
            G4Processor a; { const int k = riseKick (a, 150.f); addCtl (a, k); }
            G4Processor b; { const int k = riseKick (b, 120.f); addCtl (b, k); }
            const auto ra = render (a, hit, 0.7), rb = render (b, hit, 0.7);
            const double a1 = pitchAt (ra, 200, 90), a2 = pitchAt (ra, 420, 150), b2 = pitchAt (rb, 420, 60), b3 = pitchAt (rb, 520, 150);
            check (near (a1, 110.0) && near (a2, 220.0) && b2 < 200.0 && b2 > 115.0 && near (b3, 220.0),
                   "CONTROL: RISE 1/4 @ 75 % on the BPM grid (300 .. 400 ms at 150 BPM, later at 120 BPM)",
                   "150: " + String (a1, 1) + " / " + String (a2, 1) + " Hz, 120: " + String (b2, 1) + " / " + String (b3, 1) + " Hz");
        }
        {
            // END: DROP = back at once, RELEASE = falls back over RELEASE; CURVE EXP rises later than LOG
            auto endWith = [&] (int end, float rel = 100.f) { G4Processor q; const int k = riseKick (q); const int c = addCtl (q, k); q.setP (lid (c, "ctl_end"), (float) end); q.setP (lid (c, "release"), rel); return render (q, hit, 0.8); };
            const auto rd = endWith (lane::EndDrop), rr = endWith (lane::EndRelease, 200.f);
            const double drop = pitchAt (rd, 450, 150), relMid = pitchAt (rr, 470, 50), relEnd = pitchAt (rr, 650, 120);
            auto curveAt = [&] (int curve) { G4Processor q; const int k = riseKick (q); const int c = addCtl (q, k); q.setP (lid (c, "ctl_curve"), (float) curve); return pitchAt (render (q, hit, 0.5), 340, 25); };
            const double ex = curveAt (1), lg = curveAt (2);
            check (near (drop, 110.0) && relMid > 125.0 && relMid < 205.0 && near (relEnd, 110.0) && lg > ex * 1.15,
                   "CONTROL: END DROP / RELEASE, CURVE (EXP rises late, LOG early)",
                   "drop " + String (drop, 1) + ", release " + String (relMid, 1) + " -> " + String (relEnd, 1) + " Hz, at 340 ms exp " + String (ex, 1) + " log " + String (lg, 1));
        }
        {
            // NOTE: rises over LENGTH from START, the note-off is the END (DROP -> back); LANE: the window of another lane (TAIL SYNC)
            const Events held { { 0, MidiMessage::noteOn (1, 57, 1.f) }, { (int) (0.3 * SR), MidiMessage::noteOff (1, 57) } };
            G4Processor q; const int k = riseKick (q); const int c = addCtl (q, k);
            q.setP (lid (c, "sync"), (float) lane::Note); q.setP (lid (c, "start"), 0.f); q.setP (lid (c, "length"), 80.f); q.setP (lid (c, "ctl_end"), (float) lane::EndDrop);
            const auto r = render (q, held, 0.6);
            const double up = pitchAt (r, 120, 150), down = pitchAt (r, 380, 150);
            G4Processor l; const int lk = riseKick (l); const int lc = addCtl (l, lk);
            const int tail = l.laneAdd (lane::Audio, lane::Sine); l.setP (lid (tail, "level"), -60.f); l.setP (lid (tail, "start"), 50.f); l.setP (lid (tail, "length"), 150.f);
            l.setP (lid (lc, "sync"), (float) lane::LaneSync); l.setP (lid (lc, "sync_lane"), (float) tail);
            const auto rl = render (l, hit, 0.5);
            const double l0 = pitchAt (rl, 0, 45), l1 = pitchAt (rl, 230, 150);
            check (near (up, 220.0) && near (down, 110.0) && near (l0, 110.0, 0.05) && near (l1, 220.0),
                   "CONTROL: NOTE (rise, note-off = END) and LANE sync (follows another lane's window)",
                   "note " + String (up, 1) + " / after off " + String (down, 1) + " Hz, lane " + String (l0, 1) + " -> " + String (l1, 1) + " Hz");
        }
        {
            // AMOUNT 0 / lane OFF / MUTE / target OFF = the plain kick; AMOUNT 50 % = half way; same with any host block size
            G4Processor none; riseKick (none); const auto rn = render (none, hit, 0.6);
            auto variant = [&] (int what) { G4Processor q; const int k = riseKick (q); const int c = addCtl (q, k);
                                            if (what == 0) q.setP (lid (c, "ctl_amount"), 0.f); if (what == 1) q.setP (lid (c, "enable"), 0.f); if (what == 2) q.setP (lid (c, "mute"), 1.f);
                                            if (what == 3) controls::assigns (q.apvts, c)[0].setProperty ("on", false, nullptr); if (what == 4) q.setP (lid (c, "ctl_amount"), 0.5f);
                                            return render (q, hit, 0.6); };
            double worst = -400.0; for (int w = 0; w < 4; ++w) worst = std::max (worst, diffDb (rn, variant (w)));
            const double half = pitchAt (variant (4), 420, 150);
            G4Processor a; { const int k = riseKick (a); addCtl (a, k); }
            G4Processor b; { const int k = riseKick (b); addCtl (b, k); }
            const double blk = diffDb (render (a, hit, 0.6, 512), render (b, hit, 0.6, 64));
            check (worst < -100.0 && near (half, 155.56) && blk < -100.0,
                   "CONTROL: AMOUNT 0 / lane OFF / MUTE / target OFF = nothing, AMOUNT 50 % = half way, any block size",
                   "off " + String (worst, 0) + " dB, half " + String (half, 1) + " Hz, block " + String (blk, 0) + " dB");
        }
        {
            // saved in the project, undo, duplicate / delete lane takes the targets along, missing target ignored, own knobs / switches refused
            G4Processor q; const int k = riseKick (q); const int c = addCtl (q, k);
            MemoryBlock mb; q.getStateInformation (mb);
            G4Processor r; r.setStateInformation (mb.getData(), (int) mb.getSize());
            const bool saved = controls::assigns (r.apvts, c).size() == 1 && diffDb (render (q, hit, 0.6), render (r, hit, 0.6)) < -100.0;
            q.ctrlAssign (c, mods::indexOf (lid (k, "decay"))); q.undo.undo();
            const bool undone = controls::assigns (q.apvts, c).size() == 1;
            const int d = q.laneDuplicate (c);
            const bool dup = d >= 0 && controls::assigns (q.apvts, d).size() == 1;
            const int dk = q.laneDuplicate (k);
            const bool dupT = dk >= 0 && controls::forTarget (q.apvts, mods::indexOf (lid (dk, "tune"))).size() == 2;
            q.laneRemove (d);
            const bool gone = controls::assigns (q.apvts, d).empty() && controls::forTarget (q.apvts, mods::indexOf (lid (dk, "tune"))).size() == 1;
            auto bad = macros::makeAssign (q.apvts, 0, P::masterGain); bad.setProperty ("lane", c, nullptr); bad.setProperty ("target", "no_such_knob", nullptr); controls::tree (q.apvts, nullptr, true).appendChild (bad, nullptr);
            const bool missing = q.mods.audio() != nullptr && (int) q.mods.audio()->ctrls.size() == (int) controls::assigns (q.apvts).size() - 1;
            const bool refused = ! q.ctrlAssign (c, mods::indexOf (lid (c, "start"))).isValid() && ! q.ctrlAssign (c, mods::indexOf (lid (k, "source"))).isValid()
                              && ! q.ctrlAssign (k, mods::indexOf (lid (c, "start"))).isValid();
            check (saved && undone && dup && dupT && gone && missing && refused,
                   "CONTROL: saved, undo, duplicate / delete lane (as source and target), missing target ignored, own knobs / switches / audio lanes refused",
                   String ((int) saved) + String ((int) undone) + String ((int) dup) + String ((int) dupT) + String ((int) gone) + String ((int) missing) + String ((int) refused));
        }
    }

    // ---- VERSIONS + MORPH (FourGE/VERSIONS.md)
    {
        // A = NEW KICK, B = TAIL +7 st + a 6th lane + an LFO; RECALL brings each back exactly; undo; saved with the project; NEW KICK clears
        G4Processor q; q.newKick();
        const auto o = patch::ordered (q.apvts);
        const auto rA = render (q, hit, 0.6);
        q.versionStore (0);
        q.setP (lid (o[2], "tune"), 7.f);
        const int extra = srcLane (q, lane::Saw, 200.f);
        addLfo (q, lid (o[1], "level"), 0.3f, 8.f, g4::dsp::mod::ShSine);
        const auto rB = render (q, hit, 0.6);
        q.versionStore (1);
        q.versionRecall (0);
        const double backA = diffDb (rA, render (q, hit, 0.6));
        const bool laneGone = ! patch::used (q.apvts, extra) && mods::count (q.apvts, mods::indexOf (lid (o[1], "level"))) == 0;
        q.versionRecall (1);
        const double backB = diffDb (rB, render (q, hit, 0.6));
        q.versionRecall (0); q.undo.undo();
        const double undoB = diffDb (rB, render (q, hit, 0.6));
        MemoryBlock mb; q.getStateInformation (mb);
        G4Processor r; r.setStateInformation (mb.getData(), (int) mb.getSize());
        r.versionRecall (0);
        const double savedA = diffDb (rA, render (r, hit, 0.6));
        r.newKick();
        const bool cleared = ! versions::has (r.apvts, 0) && ! versions::has (r.apvts, 1);
        check (backA < -100.0 && backB < -100.0 && laneGone && undoB < -100.0 && savedA < -100.0 && cleared,
               "VERSIONS: STORE / RECALL bring every version back exactly (lanes, LFOs), undo, saved with the project, NEW KICK clears",
               "A " + String (backA, 0) + " dB, B " + String (backB, 0) + " dB, undo " + String (undoB, 0) + " dB, saved " + String (savedA, 0) + " dB, lane " + String ((int) laneGone) + String ((int) cleared));
    }
    {
        // MORPH: 0 % = A, 100 % = B, 50 % = half way (TUNE 12 -> 24 st: 110 -> 155.6 -> 220 Hz); a lane only in B fades in; APPLY = the knobs; missing version = nothing
        auto mk = [&] (G4Processor& q) { const int k = tuneLane (q); q.versionStore (0); q.setP (lid (k, "tune"), 24.f); q.versionStore (1); q.setP (lid (k, "tune"), 0.f); return k; };
        auto at = [&] (float t) { G4Processor q; mk (q); q.setP ("vs_morph_on", 1.f); q.setP ("vs_morph", t); return render (q, hit, 0.3); };
        const double h0 = pitchAt (at (0.f), 30, 150), h5 = pitchAt (at (0.5f), 30, 150), h1 = pitchAt (at (1.f), 30, 150);
        auto near = [] (double a, double b) { return std::abs (a / b - 1.0) < 0.015; };
        // a lane only in B (a saw at 0 dB)
        auto fade = [&] (float t) { G4Processor q; q.versionStore (0); const int k = srcLane (q, lane::Saw, 200.f); q.setP (lid (k, "level"), 0.f); q.versionStore (1); q.lanesClear();
                                    q.setP ("vs_morph_on", 1.f); q.setP ("vs_morph", t); return rms (render (q, hit, 0.3), 20, 100); };
        const double f0 = fade (0.f), f3 = fade (0.3f), f7 = fade (0.7f), f1 = fade (1.f);
        G4Processor ap; mk (ap); ap.setP ("vs_morph_on", 1.f); ap.setP ("vs_morph", 0.5f);
        const auto rm = render (ap, hit, 0.3);
        ap.morphApply();
        const double applied = diffDb (rm, render (ap, hit, 0.3));
        const bool off = patch::getParam (ap.apvts, P::vsMorphOn) < 0.5f;
        G4Processor miss; tuneLane (miss); miss.versionStore (0); const auto rn = render (miss, hit, 0.3); miss.setP ("vs_morph_on", 1.f); miss.setP ("vs_morph_b", 5.f);
        const double missing = diffDb (rn, render (miss, hit, 0.3));
        check (near (h0, 110.0) && near (h5, 155.56) && near (h1, 220.0) && f0 < 1.0e-6 && f3 < f7 && f7 < f1 * 1.01 && f3 > 1.0e-4 && applied < -60.0 && off && missing < -100.0,
               "MORPH: 0 % = A, 50 % = half way, 100 % = B; a lane only in B fades in; APPLY writes the blend into the knobs; an empty slot = nothing",
               String (h0, 1) + " / " + String (h5, 1) + " / " + String (h1, 1) + " Hz, fade " + String (f0, 5) + " " + String (f3, 4) + " " + String (f7, 4) + " " + String (f1, 4)
                 + ", apply " + String (applied, 0) + " dB, missing " + String (missing, 0) + " dB");
    }

    // ---- state: save / load keeps the lanes (parameters + names + order + keyboard)
    {
        G4Processor p; const int a = p.laneAdd (lane::Audio, lane::Sine, "SUB"); p.setP (lid (a, "level"), -6.f); p.laneAdd (lane::Audio, lane::Sine, "TAIL"); p.laneMove (1, 0);
        MemoryBlock mb; p.getStateInformation (mb);
        G4Processor q; q.setStateInformation (mb.getData(), (int) mb.getSize());
        const auto o = patch::ordered (q.apvts);
        check (o.size() == 2 && o[0] == 1 && patch::name (q.apvts, 0) == "SUB" && std::abs (patch::getParam (q.apvts, lane::param (0, lane::Level)) + 6.f) < 1e-4f && q.keyShift.load() == 24,
               "STATE: save / load keeps lanes, names, order, the keyboard shift");
    }
    // ---- NEW KICK (one undo step) + the KICK PREVIEW (background renderer of the KICK screen)
    {
        G4Processor p;
        p.newKick();
        const auto rows = patch::ordered (p.apvts);
        check (rows.size() == 5 && patch::name (p.apvts, rows[1]) == "PUNCH", "NEW KICK: TOK / PUNCH / TAIL / SUB / CRACK lanes", String ((int) rows.size()) + " lanes");
        p.undo.undo();
        check (patch::ordered (p.apvts).empty(), "NEW KICK: one undo step");
        p.undo.redo();
        Frame f; for (int i = 0; i < P::count; ++i) f.v[(size_t) i] = p.apvts.getRawParameterValue (def (i).id)->load();
        const auto r = preview::render (f, 26);
        int lanesWithWave = 0; for (int k : rows) if (! r.lanePk[(size_t) k].empty()) ++lanesWithWave;
        auto ownerAt = [&] (float ms) { const int c = (int) (ms / r.viewMs * preview::cols); return c >= 0 && c < preview::cols ? (int) r.owner[(size_t) c] : -1; };
        const int early = ownerAt (3.f), late = ownerAt (300.f);
        check (lanesWithWave == 5 && r.lengthMs > 300.f && r.lengthMs < 1500.f && r.viewMs >= r.lengthMs, "PREVIEW: every lane rendered alone, the length of the hit",
               String (lanesWithWave) + " lanes, " + String (r.lengthMs, 0) + " ms (view " + String (r.viewMs, 0) + ")");
        check (early >= 0 && late >= 0 && early != late && (late == rows[2] || late == rows[3]), "PREVIEW: the waveform colour = the loudest lane (front vs tail)",
               (early >= 0 ? patch::name (p.apvts, early) : String ("-")) + " / " + (late >= 0 ? patch::name (p.apvts, late) : String ("-")));
        check (r.lufs > -40.f && r.lufs < 6.f && r.peakDb > -30.f && r.peakDb < 1.f && r.spectrum.size() == (size_t) preview::specPoints, "PREVIEW: LUFS / peak / spectrum of the hit",
               String (r.lufs, 1) + " LUFS, peak " + String (r.peakDb, 1) + " dB");
        // the spectrum peak sits low (the kick's fundamental, below 200 Hz)
        int top = 0; for (int i = 1; i < preview::specPoints; ++i) if (r.spectrum[(size_t) i] > r.spectrum[(size_t) top]) top = i;
        const double topHz = 20.0 * std::pow (1000.0, (top + 0.5) / preview::specPoints);
        check (topHz < 200.0, "PREVIEW: the spectrum's loudest band is the low end", String (topHz, 0) + " Hz");
        // the worker thread delivers
        p.previewer.request (f, 26);
        preview::Result got; bool ok = false;
        for (int i = 0; i < 200 && ! ok; ++i) { Thread::sleep (25); ok = p.previewer.fetch (got, -1); }
        check (ok && std::abs (got.lengthMs - r.lengthMs) < 1.f, "PREVIEW: the background thread renders the same", ok ? String (got.lengthMs, 0) + " ms" : String ("no result"));
    }

    // ---- editor opens / closes 3x (the FL close crash lesson) + snapshot of the KICK screen
    {
        G4Processor p; p.newKick();
        p.setP (def (lane::param (patch::ordered (p.apvts)[4], lane::Mute)).id, 1.f);
        for (int i = 0; i < 3; ++i)
        {
            std::unique_ptr<AudioProcessorEditor> e (p.createEditor());
            if (i < 2) continue;
            auto* ed = dynamic_cast<G4Editor*> (e.get());
            ed->setSize (ui::Canvas::W, ui::Canvas::H);
            addLfo (p, lid (patch::ordered (p.apvts)[2], "tune"), 0.1f, 6.f, g4::dsp::mod::ShSine);
            ed->canvas.selectLane (patch::ordered (p.apvts)[2]);
            for (int t = 0; t < 120; ++t) { ed->canvas.pump(); Thread::sleep (25); }
            ed->canvas.pump();
            auto img = e->createComponentSnapshot (e->getLocalBounds(), true, 2.f);
            FileOutputStream os (outDir.getChildFile ("gui_kick.png")); os.setPosition (0); os.truncate(); PNGImageFormat().writeImageToStream (img, os);
            {   // the AMP tab of TAIL with the TAIL macro at 50 %: the amber MACRO tags + the dots = the value the macro makes (gui_amp_macro.png)
                p.setP ("macro_3", 0.5f);
                ed->canvas.selectLane (patch::ordered (p.apvts)[2]); ed->canvas.dockTab (3);
                for (int t = 0; t < 40; ++t) { ed->canvas.pump(); Thread::sleep (25); }
                auto im3 = e->createComponentSnapshot (e->getLocalBounds(), true, 2.f);
                FileOutputStream o3 (outDir.getChildFile ("gui_amp_macro.png")); o3.setPosition (0); o3.truncate(); PNGImageFormat().writeImageToStream (im3, o3);
                p.setP ("macro_3", 0.f);
            }
            {   // a CONTROL lane (RISE 1/4 @ 75 %) moving TAIL's DIST DRIVE + PUNCH TUNE: the lane row, the dock panel, the CTL badges (gui_control.png)
                const auto o = patch::ordered (p.apvts);
                const int c = p.laneAdd (lane::Control, lane::Sine);
                auto a = p.ctrlAssign (c, dist::stage (o[2], 0, dist::SDrive)); a.setProperty ("max", 30.f, nullptr);
                auto b = p.ctrlAssign (c, lane::src (o[1], lane::Tune)); b.setProperty ("max", 7.f, nullptr);
                p.ctrlAssign (c, P::spMix).setProperty ("max", 0.4f, nullptr);
                ed->canvas.lanesChanged(); ed->canvas.selectLane (c);
                for (int t = 0; t < 40; ++t) { ed->canvas.pump(); Thread::sleep (25); }
                auto imc = e->createComponentSnapshot (e->getLocalBounds(), true, 2.f);
                FileOutputStream oc (outDir.getChildFile ("gui_control.png")); oc.setPosition (0); oc.truncate(); PNGImageFormat().writeImageToStream (imc, oc);
                p.laneRemove (c); ed->canvas.lanesChanged();
                ed->canvas.selectLane (patch::ordered (p.apvts)[2]);
            }
            {   // the FX tab with a few stages on
                const int k = patch::ordered (p.apvts)[1];
                p.setP (def (lane::proc (k, lane::D1On)).id, 1.f); p.setP (def (lane::proc (k, lane::PeqOn)).id, 1.f); p.setP (def (lane::proc (k, lane::PeqLow)).id, 3.f);
                p.setP (def (lane::proc (k, lane::ClOn)).id, 1.f); p.setP ("kp_cl_on", 1.f); p.setP ("kp_sat_on", 1.f);
                ed->canvas.selectLane (k); ed->canvas.dockTab (4);
                for (int t = 0; t < 40; ++t) { ed->canvas.pump(); Thread::sleep (25); }
                auto im2 = e->createComponentSnapshot (e->getLocalBounds(), true, 2.f);
                FileOutputStream o2 (outDir.getChildFile ("gui_fx.png")); o2.setPosition (0); o2.truncate(); PNGImageFormat().writeImageToStream (im2, o2);
            }
        }
        {   // the LFO EDITOR (snapshot gui_lfo.png)
            ui::LfoEditor le (p, mods::indexOf (lid (patch::ordered (p.apvts)[2], "tune")));
            auto im = le.createComponentSnapshot (le.getLocalBounds(), true, 2.f);
            FileOutputStream o3 (outDir.getChildFile ("gui_lfo.png")); o3.setPosition (0); o3.truncate(); PNGImageFormat().writeImageToStream (im, o3);
        }
        {   // the same editor with an ENV on a knob (gui_env.png)
            const String id = lid (patch::ordered (p.apvts)[1], "decay");
            auto t = mods::makeDefault (mods::indexOf (id), true); t.setProperty ("amount", 0.6f, nullptr); t.setProperty ("time", 180.f, nullptr);
            t.setProperty ("points", mods::toText (g4::dsp::mod::envPreset (g4::dsp::mod::EnvAttackDecay)), nullptr);
            p.step ("Assign ENV"); mods::add (p.apvts, t, &p.undo);
            ui::LfoEditor le (p, mods::indexOf (id));
            auto im = le.createComponentSnapshot (le.getLocalBounds(), true, 2.f);
            FileOutputStream o4 (outDir.getChildFile ("gui_env.png")); o4.setPosition (0); o4.truncate(); PNGImageFormat().writeImageToStream (im, o4);
            p.undo.undo();
        }
        {   // the VERSIONS panel: A / B / D stored, C empty, MORPH A -> B at 35 % on (gui_versions.png)
            G4Processor pv; pv.newKick(); pv.versionStore (0); pv.versionStore (1); pv.versionStore (3);
            versions::rename (pv.apvts, 0, "clean", nullptr); versions::rename (pv.apvts, 1, "dirty tail", nullptr); versions::rename (pv.apvts, 3, "festival", nullptr);
            pv.versionRecall (1); pv.setP ("vs_morph_on", 1.f); pv.setP ("vs_morph", 0.35f);
            ui::VersionPanel vp (pv);
            auto im = vp.createComponentSnapshot (vp.getLocalBounds(), true, 2.f);
            FileOutputStream o (outDir.getChildFile ("gui_versions.png")); o.setPosition (0); o.truncate(); PNGImageFormat().writeImageToStream (im, o);
        }
        {   // KICK PROCESSING: the SATURATION (TAPE) and SPACE editors (gui_sat.png, gui_space.png)
            G4Processor ps; ps.newKick(); ps.setP ("kp_sat_on", 1.f); ps.setP ("ks_type", 0.f);
            ui::View v (ps); for (int i = 0; i < P::count; ++i) v.frame.v[(size_t) i] = patch::getParam (ps.apvts, i);
            for (int stage : { 2, 4 })
            {
                ui::ProcEditor pe (v, stage);
                auto im = pe.createComponentSnapshot (pe.getLocalBounds(), true, 2.f);
                FileOutputStream o (outDir.getChildFile (stage == 2 ? "gui_sat.png" : "gui_space.png")); o.setPosition (0); o.truncate(); PNGImageFormat().writeImageToStream (im, o);
            }
        }
        {   // the MACRO EDITOR on NEW KICK's GRIT (gui_macro.png)
            G4Processor pm; pm.newKick(); pm.setP ("macro_4", 0.6f); pm.setP ("macro_1", 0.3f);
            ui::MacroEditor me (pm, 3);
            auto im = me.createComponentSnapshot (me.getLocalBounds(), true, 2.f);
            FileOutputStream o5 (outDir.getChildFile ("gui_macro.png")); o5.setPosition (0); o5.truncate(); PNGImageFormat().writeImageToStream (im, o5);
        }
        {   // the DISTORTION EDITOR: a lane's module with 2 stages + a drawn CUSTOM stage 3 (gui_dist.png, gui_dist_custom.png), the KICK one
            const int k = patch::ordered (p.apvts)[2];
            p.setP (def (lane::proc (k, lane::D1On)).id, 1.f);
            p.setP (def (dist::stage (k, 1, dist::SOn)).id, 1.f); p.setP (def (dist::stage (k, 1, dist::SType)).id, (float) dist::Asym); p.setP (def (dist::stage (k, 1, dist::SBias)).id, 0.3f);
            p.setP (def (dist::stage (k, 2, dist::SOn)).id, 1.f); p.setP (def (dist::stage (k, 2, dist::SType)).id, (float) dist::Custom);
            p.setCurve (k, 2, { curves::preset (4), false }, true);
            {
                ui::DistEditor de (p, k, Colour (0xff9b70d5), "TAIL");
                de.mouseDown (MouseEvent (Desktop::getInstance().getMainMouseSource(), de.tab (1).getCentre().toFloat(), ModifierKeys(), 0.f, 0.f, 0.f, 0.f, 0.f, &de, &de, Time(), de.tab (1).getCentre().toFloat(), Time(), 1, false));
                auto im = de.createComponentSnapshot (de.getLocalBounds(), true, 2.f);
                FileOutputStream o4 (outDir.getChildFile ("gui_dist.png")); o4.setPosition (0); o4.truncate(); PNGImageFormat().writeImageToStream (im, o4);
                de.mouseDown (MouseEvent (Desktop::getInstance().getMainMouseSource(), de.tab (2).getCentre().toFloat(), ModifierKeys(), 0.f, 0.f, 0.f, 0.f, 0.f, &de, &de, Time(), de.tab (2).getCentre().toFloat(), Time(), 1, false));
                auto im2 = de.createComponentSnapshot (de.getLocalBounds(), true, 2.f);
                FileOutputStream o5 (outDir.getChildFile ("gui_dist_custom.png")); o5.setPosition (0); o5.truncate(); PNGImageFormat().writeImageToStream (im2, o5);
            }
            { ui::DistEditor dk (p, dist::kickModule, Colour (0xffe33135), "KICK PROCESSING"); dk.createComponentSnapshot (dk.getLocalBounds(), true, 1.f); }
            {   // the FX tab with the DISTORTION row selected
                std::unique_ptr<AudioProcessorEditor> e (p.createEditor());
                auto* ed = dynamic_cast<G4Editor*> (e.get());
                if (ed != nullptr)
                {
                    ed->setSize (ui::Canvas::W, ui::Canvas::H);
                    ed->canvas.selectLane (k); ed->canvas.dockTab (4); ed->canvas.dockStage (1);
                    for (int t = 0; t < 40; ++t) { ed->canvas.pump(); Thread::sleep (25); }
                    auto im3 = e->createComponentSnapshot (e->getLocalBounds(), true, 2.f);
                    FileOutputStream o6 (outDir.getChildFile ("gui_fx_dist.png")); o6.setPosition (0); o6.truncate(); PNGImageFormat().writeImageToStream (im3, o6);
                }
            }
        }
        check (true, "GUI: the editor opens and closes (snapshot gui_kick.png)");
    }
    // ---- opening must stay light (owner 2026-12-03: "przy otwieraniu kolejnych 4ge mocno zacina calego fl")
    {
        const double t0 = Time::getMillisecondCounterHiRes();
        G4Processor p; p.prepareToPlay (48000.0, 512);
        const double t1 = Time::getMillisecondCounterHiRes();
        { std::unique_ptr<AudioProcessorEditor> e (p.createEditor()); }
        const double t2 = Time::getMillisecondCounterHiRes();
        check (t1 - t0 < 250.0 && t2 - t1 < 250.0, "OPEN: a new instance + prepare and the editor open fast", String (t1 - t0, 0) + " ms + " + String (t2 - t1, 0) + " ms");
    }
    std::printf (failures == 0 ? "ALL OK\n" : "SOMETHING FAILED (%d)\n", failures);
    return failures == 0 ? 0 : 1;
}

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI gui;
    if (argc > 2 && String (argv[2]) == "--stability")
    {
        const File outDir (argv[1]);
        if (outDir.createDirectory().failed()) { std::fprintf (stderr, "Cannot create stability output directory\n"); return 2; }
        stabilityReport = outDir.getChildFile ("stability.log");
        if (! stabilityReport.replaceWithText ("4GE stability checks\n")) return 2;
        stabilityChecks();
        performanceChecks();
        stabilityReport.appendText ("Failures: " + String (failures) + "\n");
        return failures == 0 ? 0 : 1;
    }
    return runFullSuite (argc, argv);
}
