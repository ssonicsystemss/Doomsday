// 4GE offline checks (rebuild, module 01 Core Kick Engine - its acceptance list 14.1-14.12 + the registry / GUI)
//   RenderTest <outdir>                                   tests, renders of the factory presets, GUI snapshot
//   RenderTest <outdir> --render <settings.txt> <out.wav> one kick: lines "note N", "seconds S", "<param id> <value>"
#if JUCE_LINUX || defined (__linux__)
 #include <sys/resource.h>
 #include <unistd.h>
#endif
#include "../Source/Presets/PunchSubtypes.h"
#include "../Source/PluginProcessor.h"
#include "../Source/GUI/PluginEditor.h"
#include "../Source/Presets/LayerTools.h"
#include "../Source/Presets/DistTools.h"
#include "../Source/Presets/M06Tools.h"
#include "../Source/Presets/M07Tools.h"
#include "../Source/Presets/M08Tools.h"
#include "../Source/Presets/ModState.h"
#include "../Source/Presets/VariantRandomizer.h"
#include "../Source/Presets/PageRandomizer.h"
#include "../Source/DSP/Analysis/LiveTap.h"
#include "../Source/Presets/StyleEngine.h"
#include "../Source/Presets/LengthEngine.h"
#include "../Source/Presets/AnalysisTools.h"
#include "../Source/GUI/DistScope.h"
#include "../Source/Presets/FactoryPresets.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <cmath>
#include <set>

using namespace juce;
using namespace fge;
namespace juce::detail { bool dispatchNextMessageOnSystemQueue (bool returnIfNoPendingMessages); }   // (pumps callAsync in the tests)
static int progIdx (juce::AudioProcessor& p, const juce::String& name) { for (int k = 0; k < p.getNumPrograms(); ++k) if (p.getProgramName (k) == name) return k; return 0; }
static bool ok = true;
static void check (bool c, const char* what, const String& extra = {}) { printf ("%-62s %s %s\n", what, c ? "OK" : "FAIL", extra.toRawUTF8()); fflush (stdout); ok &= c; }
static double sr = 44100.0;

static void writeWav (const File& f, const AudioBuffer<float>& b, double rate = 44100.0)
{
    f.deleteFile();
    WavAudioFormat wav;
    std::unique_ptr<AudioFormatWriter> w (wav.createWriterFor (new FileOutputStream (f), rate, (unsigned) b.getNumChannels(), 24, {}, 0));
    if (w) w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
}
static float peak (const AudioBuffer<float>& b, int a = 0, int n = -1)
{
    if (n < 0) n = b.getNumSamples() - a;
    float p = 0.f;
    for (int ch = 0; ch < b.getNumChannels(); ++ch) for (int i = a; i < a + n && i < b.getNumSamples(); ++i) p = jmax (p, std::abs (b.getSample (ch, i)));
    return p;
}
static double rms (const AudioBuffer<float>& b, int a = 0, int n = -1, int ch = 0)
{
    if (n < 0) n = b.getNumSamples() - a;
    double s = 0; int c = 0;
    for (int i = a; i < a + n && i < b.getNumSamples(); ++i) { s += (double) b.getSample (ch, i) * b.getSample (ch, i); ++c; }
    return c > 0 ? std::sqrt (s / c) : 0.0;
}
static double diff (const AudioBuffer<float>& x, const AudioBuffer<float>& y)
{
    double s = 0;
    const int n = jmin (x.getNumSamples(), y.getNumSamples());
    for (int ch = 0; ch < 2; ++ch) for (int i = 0; i < n; ++i) { const double d = x.getSample (ch, i) - y.getSample (ch, i); s += d * d; }
    return std::sqrt (s / (2.0 * n));
}
// fundamental by autocorrelation in a window (rate-aware)
static double pitchAt (const AudioBuffer<float>& b, double rate, double fromS, double lenS)
{
    const int a = (int) (fromS * rate), n = (int) (lenS * rate);
    const float* x = b.getReadPointer (0);
    const int lo = (int) (rate / 1000), hi = (int) (rate / 25);
    if (a + n + hi >= b.getNumSamples()) return 0.0;
    std::vector<double> ac ((size_t) hi + 2, 0.0);
    for (int lag = lo - 1; lag <= hi + 1; ++lag) { double s = 0; for (int i = 0; i < n; ++i) s += x[a + i] * x[a + i + lag]; ac[(size_t) lag] = s; }
    double best = 0; int bestLag = 0;
    for (int lag = lo; lag <= hi; ++lag) if (ac[(size_t) lag] > best) { best = ac[(size_t) lag]; bestLag = lag; }
    for (int lag = lo; lag < bestLag; ++lag)
        if (ac[(size_t) lag] > 0.9 * best && ac[(size_t) lag] >= ac[(size_t) lag - 1] && ac[(size_t) lag] >= ac[(size_t) lag + 1]) { bestLag = lag; break; }
    if (bestLag <= lo) return 0.0;
    // parabolic refinement
    const double y0 = ac[(size_t) bestLag - 1], y1 = ac[(size_t) bestLag], y2 = ac[(size_t) bestLag + 1];
    const double d = (y0 - y2) / (2.0 * (y0 - 2.0 * y1 + y2));
    return rate / (bestLag + (std::isfinite (d) ? d : 0.0));
}
static double noteHz (int n) { return 440.0 * std::pow (2.0, (n - 69) / 12.0); }
// render through the processor (MIDI path)
static AudioBuffer<float> hitProc (GeProcessor& p, std::vector<std::pair<int, MidiMessage>> events, double seconds, double rate = 44100.0, int block = 512)
{
    p.prepareToPlay (rate, block);
    const int total = (int) (rate * seconds);
    AudioBuffer<float> out (2, total); out.clear();
    for (int pos = 0; pos < total; pos += block)
    {
        const int n = jmin (block, total - pos);
        AudioBuffer<float> b (2, n); b.clear();
        MidiBuffer m;
        for (auto& [at, msg] : events) if (at >= pos && at < pos + n) m.addEvent (msg, at - pos);
        p.processBlock (b, m);
        for (int ch = 0; ch < 2; ++ch) out.copyFrom (ch, pos, b, ch, 0, n);
    }
    return out;
}
static void setP (GeProcessor& p, const char* id, float v) { if (auto* a = p.apvts.getParameter (id)) a->setValueNotifyingHost (a->convertTo0to1 (v)); }
static int idOf (const String& s) { for (int i = 0; i < P::count; ++i) if (s == def (i).id) return i; return -1; }

static int renderMode (const File& settings, const File& outFile)
{
    ParamFrame f = ParamFrame::defaults();
    int note = 31; double seconds = 1.0;
    StringArray lines; lines.addLines (settings.loadFileAsString());
    for (auto& l : lines)
    {
        auto t = StringArray::fromTokens (l.trim(), " \t", "");
        if (t.size() < 2) continue;
        if (t[0] == "note") note = t[1].getIntValue();
        else if (t[0] == "seconds") seconds = t[1].getDoubleValue();
        else if (int id = idOf (t[0]); id >= 0) f[id] = (float) t[1].getDoubleValue();
        else printf ("unknown parameter %s\n", t[0].toRawUTF8());
    }
    writeWav (outFile, renderKick (f, note, sr, seconds));
    return 0;
}

// module 10: a test sample (stereo saw 110 Hz with a decay + a click, 1 s at the engine rate) in all 8 slots
static const Engine::SamplePtrs& testSamples()
{
    static std::shared_ptr<fge::dsp::SampleData> d = []
    {
        auto x = std::make_shared<fge::dsp::SampleData>();
        x->channels = 2; x->rate = 44100.0 * 4.0; x->n = (int64_t) x->rate; x->l.resize ((size_t) x->n); x->r.resize ((size_t) x->n);
        for (int64_t i = 0; i < x->n; ++i)
        {
            const double t = (double) i / x->rate, ph = std::fmod (t * 110.0, 1.0), ph2 = std::fmod (t * 110.7, 1.0);
            const float e = (float) std::exp (-t * 2.5) * (t < 0.005 ? 1.5f : 1.f);
            x->l[(size_t) i] = 0.7f * e * (float) (2.0 * ph - 1.0); x->r[(size_t) i] = 0.7f * e * (float) (2.0 * ph2 - 1.0);
        }
        return x;
    }();
    static Engine::SamplePtrs ptrs;
    for (auto& q : ptrs) q.store (d.get());
    return ptrs;
}

// module 05: all 16 distortion stages (4 x 16x oversampling, parallel, multiband, pre / post, modulation) - CPU test + --bench
static void cpuStress (GeProcessor& p)
{
    for (int st = 0; st < 16; ++st)
    {
        const String o = "dist" + String (st + 1) + "_";
        setP (p, (o + "on").toRawUTF8(), 1.f); setP (p, (o + "location").toRawUTF8(), (float) (st / 4 == 0 ? 0 : st / 4 == 1 ? 3 : st / 4 == 2 ? 2 : 1));
        setP (p, (o + "type").toRawUTF8(), (float) (st % 10)); setP (p, (o + "drive").toRawUTF8(), 0.6f);
        if (st < 4) setP (p, (o + "oversampling").toRawUTF8(), 2.f);
        if (st / 4 == 2) setP (p, (o + "path").toRawUTF8(), (float) (st % 3 + 1));
        if (st / 4 == 3) setP (p, (o + "band").toRawUTF8(), (float) (st % 3 + 1));
        setP (p, (o + "pre_on").toRawUTF8(), 1.f); setP (p, (o + "post_on").toRawUTF8(), 1.f); setP (p, (o + "mod_drive").toRawUTF8(), 0.3f);
    }
}
static double cpuTime (GeProcessor& pp, double seconds)
{
    pp.prepareToPlay (sr, 512);
    const auto t0 = Time::getMillisecondCounterHiRes();
    for (int blk = 0; blk < (int) (seconds * sr / 512); ++blk)
    {
        AudioBuffer<float> bb (2, 512); bb.clear(); MidiBuffer m;
        if (blk % 40 == 0) m.addEvent (MidiMessage::noteOn (1, 31, 1.f), 0);
        pp.processBlock (bb, m);
    }
    return (Time::getMillisecondCounterHiRes() - t0) / (1000.0 * seconds);      // seconds of CPU per second of audio
}

static int __attribute__ ((noinline)) realMain (int argc, char** argv)
{
    if (std::getenv ("FGE_SIZES")) { printf ("sizeof GeProcessor %d, Engine %d, ParamFrame %d\n", (int) sizeof (GeProcessor), (int) sizeof (fge::Engine), (int) sizeof (ParamFrame)); return 0; }
    GeProcessor::autoLaneMode = false;                                       // (the classic pages are tested on the classic kick; ONLY LANE MODE has its own test)
    ScopedJuceInitialiser_GUI init;
    const File outDir (argc > 1 ? File::getCurrentWorkingDirectory().getChildFile (argv[1]) : File::getCurrentWorkingDirectory().getChildFile ("4ge_out"));
    outDir.createDirectory();
    if (argc > 2 && String (argv[2]) == "--rndcheck")                          // RANDOMIZE in every style: how many settings move, how much the kick changes
    {
        for (int st = 0; st < fge::style::NumStyles; ++st)
        {
            GeProcessor p; p.prepareToPlay (44100.0, 512);
            fge::style::apply (p, st, false);
            p.apvts.state.setProperty ("vrStyle", st, nullptr);
            auto render = [&p] { return renderKick (p.frame(), 31, 44100.0, 0.6, -1, 1.f, &p.shapes(), 0.0, -1.0, nullptr, &p.oscData(), &p.distData(), nullptr, &p.modAudioCopy(), &p.samples().ptrs); };
            auto a = render(); const auto f0 = p.frame();
            for (int k = 0; k < 3; ++k)
            {
                p.randomizeSound();
                auto b = render(); const auto f1 = p.frame();
                int moved = 0; for (int i = 0; i < P::count; ++i) if (std::abs (f1[i] - f0[i]) > 1e-4f) ++moved;
                double d = 0, r = 0; for (int i = 0; i < a.getNumSamples(); ++i) { const double x = a.getSample (0, i) - b.getSample (0, i); d += x * x; r += (double) a.getSample (0, i) * a.getSample (0, i); }
                printf ("%-13s try %d: %3d settings moved, kick change %.3f, vrStyle %d\n", fge::style::names()[st].toRawUTF8(), k + 1, moved, std::sqrt (d / std::max (1e-12, r)), (int) p.apvts.state.getProperty ("vrStyle"));
            }
        }
        // a preset of a style -> RANDOMIZE stays in that style (the header shows it)
        for (int i = 0; i < (int) factoryPresets().size(); ++i)
        {
            GeProcessor p; p.setCurrentProgram (i);
            const int st = p.currentStyle(), vr = (int) p.apvts.state.getProperty ("vrStyle", -1);
            if (st >= 0 && st != vr) printf ("!! preset %s: style %d but RANDOMIZE in %d\n", factoryPresets()[(size_t) i].name.toRawUTF8(), st, vr);
        }
        printf ("preset -> RANDOMIZE style check done\n");
        return 0;
    }
    if (argc > 3 && String (argv[2]) == "--blind")                            // RenderTest <out> --blind <dir> [n]: n brand-new kicks (random style + seed +
    {                                                                          // amount + note, RANDOMIZE 1-3x) for a blind DOOMSCOPE test; the recipe goes to _SECRET.txt
        const File dir (File::getCurrentWorkingDirectory().getChildFile (argv[3])); dir.createDirectory();
        const int n = argc > 4 ? String (argv[4]).getIntValue() : 6;
        Random rng (Time::currentTimeMillis());
        String secret;
        for (int k = 0; k < n; ++k)
        {
            GeProcessor p; p.prepareToPlay (44100.0, 512);
            const int st = rng.nextInt (fge::style::NumStyles);
            fge::style::apply (p, st, false);
            p.apvts.state.setProperty ("vrStyle", st, nullptr);
            const auto f0 = p.frame();
            const int rounds = 1 + rng.nextInt (3);
            const double amount = 0.6 + 0.4 * rng.nextDouble();
            p.apvts.state.setProperty ("vrAmount", amount, nullptr);
            for (int r = 0; r < rounds; ++r) { p.apvts.state.setProperty ("vrSeed", 1 + rng.nextInt (9998), nullptr); p.randomizeSound(); }
            const int note = 28 + rng.nextInt (7);
            const auto x = renderKick (p.frame(), note, 44100.0, 0.8, -1, 1.f, &p.shapes(), 0.0, -1.0, nullptr, &p.oscData(), &p.distData(), nullptr, &p.modAudioCopy(), &p.samples().ptrs);
            const String name = String ("blind_") + String::charToString ((juce_wchar) ('A' + k));
            writeWav (dir.getChildFile (name + ".wav"), x);
            const auto f1 = p.frame();
            secret << name << ": style " << fge::style::names()[st] << ", MIDI note " << note << ", RANDOMIZE x" << rounds << ", amount " << String (amount, 2) << "\n  ";
            for (int i = 0; i < P::count; ++i) if (std::abs (f1[i] - f0[i]) > 1e-4f) secret << def (i).id << " " << String (f0[i], 3) << "->" << String (f1[i], 3) << ", ";
            secret << "\n\n";
        }
        dir.getChildFile ("_SECRET.txt").replaceWithText (secret);
        printf ("%d kicks written to %s (recipe in _SECRET.txt - do not read before the blind analysis)\n", n, dir.getFullPathName().toRawUTF8());
        return 0;
    }
    if (argc > 2 && String (argv[2]) == "--bench") { GeProcessor p; cpuStress (p); printf ("%.1f %% of one core\n", 100.0 * cpuTime (p, argc > 3 ? String (argv[3]).getDoubleValue() : 2.0)); return 0; }
    if (argc > 2 && String (argv[2]) == "--cookbench")                         // how long one full cook takes (module 09 decides per-block re-cooking)
    {
        for (int prog : { 0, 1, 2 })
        {
            GeProcessor p; p.setCurrentProgram (prog); p.prepareToPlay (44100.0, 512);
            auto& e = p.getEngine(); ParamFrame f = p.frame();
            const auto t0 = Time::getHighResolutionTicks();
            f[P::eq1On] = 1.f; f[P::eq2On] = 1.f; f[P::dist1On] = 1.f; f[P::cmp1On] = 1.f; f[P::flt1On] = 1.f; f[P::scrOn] = 1.f;
            for (int i = 0; i < 2000; ++i) { f[P::tailTone] = 3000.f + (float) (i % 50); f[P::eq1Freq] = 300.f + (float) (i % 50); f[P::dist1Drive] = 0.2f + 0.001f * (float) (i % 50);
                                             f[P::cmp1Thr] = -20.f + 0.1f * (float) (i % 50); f[P::flt1Cut] = 2000.f + (float) (i % 50); e.cookOnly (f); }
            const double us = Time::highResolutionTicksToSeconds (Time::getHighResolutionTicks() - t0) / 2000.0 * 1.0e6;
            printf ("program %d: one cook = %.1f us -> every 32 samples at 44.1 kHz = %.1f %% CPU\n", prog, us, us * 1.0e-6 * 44100.0 / 32.0 * 100.0);
        }
        return 0;
    }
    if (argc > 3 && String (argv[2]) == "--smpdemo")                           // module 10 listening file: synth / synth + sample punch / the sample alone
    {
        const File ref = File::getCurrentWorkingDirectory().getChildFile (argv[3]);
        const int prog = argc > 4 ? String (argv[4]).getIntValue() : 1;
        AudioBuffer<float> out (2, (int) (44100.0 * 3 * 0.75)); out.clear();
        for (int v = 0; v < 3; ++v)
        {
            GeProcessor p; p.setCurrentProgram (prog);
            if (v > 0)
            {
                String err; if (! p.importSampleNow (0, ref, &err)) { printf ("cannot load: %s\n", err.toRawUTF8()); return 1; }
                p.samples().setTargetRate (44100.0 * 4.0); p.samples().waitIdle();
                const double len = (double) p.sampleInfo (0).sourceLen / p.sampleInfo (0).sourceRate;
                setP (p, "smp1_on", 1.f); setP (p, "smp1_group", 0.f); setP (p, "smp1_end", (float) jmin (1.0, 0.045 / len)); setP (p, "smp1_fade_out", 12.f); setP (p, "smp1_level", -3.f);
                if (v == 2) { setP (p, "smp1_group", 4.f); for (auto* id : { "mix_punch_mute", "mix_body_mute", "mix_tail_mute", "mix_sub_mute" }) setP (p, id, 1.f); }
            }
            auto b = renderKick (p.frame(), 31, 44100.0, 0.6, -1, 1.f, &p.shapes(), 0.0, -1.0, nullptr, &p.oscData(), &p.distData(), nullptr, &p.modAudioCopy(), &p.samples().ptrs);
            for (int c = 0; c < 2; ++c) out.addFrom (c, (int) (44100.0 * 0.75 * v), b, c, 0, b.getNumSamples());
        }
        writeWav (outDir.getChildFile ("m10_listen.wav"), out);
        printf ("%s\n", outDir.getChildFile ("m10_listen.wav").getFullPathName().toRawUTF8());
        return 0;
    }
    if (argc > 2 && String (argv[2]) == "--guistress")                        // crash hunt (owner's FL crash 2026-11-24): the editor open while presets /
    {                                                                          //  RANDOMIZE / STYLE change every parameter (run it in an ASan build)
        GeProcessor p; std::unique_ptr<AudioProcessorEditor> ed (p.createEditor()); auto* ge = dynamic_cast<GeEditor*> (ed.get());
        ed->setSize (GeCanvas::W, GeCanvas::H);
        auto pump = [] (int n) { for (int i = 0; i < n; ++i) { juce::detail::dispatchNextMessageOnSystemQueue (true); Thread::sleep (1); } };
        AudioBuffer<float> buf (2, 512); MidiBuffer midi;
        p.prepareToPlay (44100.0, 512);
        auto play = [&] { midi.clear(); midi.addEvent (MidiMessage::noteOn (1, 31, 1.f), 0); for (int b = 0; b < 4; ++b) { buf.clear(); p.processBlock (buf, midi); midi.clear(); } };
        const int rounds = argc > 3 ? String (argv[3]).getIntValue() : 1;
        for (int r = 0; r < rounds; ++r)
            for (int i = 0; i < p.getNumPrograms(); ++i)
            {
                ge->canvas.showPage (i % 3 == 0 ? 0 : (i % 16)); ge->canvas.selectPart (i % 4 == 3 ? 3 : 2); ge->canvas.setMainView (i % 5 == 0 ? 1 : 0);
                pump (5);
                p.setCurrentProgram (i); pump (20); play();
                p.randomizeSound(); pump (20); play();
                fge::style::apply (p, i % fge::style::names().size(), (i & 1) != 0); pump (20); play();
                ge->canvas.showPage (0); ge->canvas.selectPart (2); pump (20);
                printf ("%d %s\n", i, p.getProgramName (i).toRawUTF8()); fflush (stdout);
            }
        ed.reset();
        printf ("GUISTRESS OK\n");
        return 0;
    }
    if (argc > 2 && String (argv[2]) == "--openbench")                        // (owner 2026-12-03: opening another 4GE stalls FL) - what an instance costs
    {
        auto ms = [] (double t0) { return Time::getMillisecondCounterHiRes() - t0; };
        for (int run = 0; run < 3; ++run)
        {
            double t = Time::getMillisecondCounterHiRes();
            auto p = std::make_unique<GeProcessor>();                       const double tCtor = ms (t); t = Time::getMillisecondCounterHiRes();
            p->setPlayConfigDetails (0, 2, 48000.0, 512); p->prepareToPlay (48000.0, 512);   const double tPrep = ms (t); t = Time::getMillisecondCounterHiRes();
            std::unique_ptr<AudioProcessorEditor> ed (p->createEditor()); ed->setSize (GeCanvas::W, GeCanvas::H); const double tEd = ms (t); t = Time::getMillisecondCounterHiRes();
            double worst = 0.0;
            for (int i = 0; i < 60; ++i) { const double a = Time::getMillisecondCounterHiRes(); juce::detail::dispatchNextMessageOnSystemQueue (true); worst = jmax (worst, ms (a)); Thread::sleep (5); }
            const double tPump = ms (t); t = Time::getMillisecondCounterHiRes();
            ed.reset(); p.reset();                                          const double tDel = ms (t);
            printf ("run %d: ctor %.1f ms, prepare %.1f ms, editor %.1f ms, first 60 messages %.1f ms (worst one %.1f ms), delete %.1f ms\n", run, tCtor, tPrep, tEd, tPump, worst, tDel);
            fflush (stdout);
        }
        return 0;
    }
    if (argc > 2 && String (argv[2]) == "--guisnap")                          // module 17: a PNG of every page (look at them)
    {
        GeProcessor p; std::unique_ptr<AudioProcessorEditor> ed (p.createEditor()); auto* ge = dynamic_cast<GeEditor*> (ed.get());
        ed->setSize (GeCanvas::W, GeCanvas::H);
        ge->canvas.waveView().update (p.frame(), p.auditionNote);
        for (int i = 0; i < 300 && ! ge->canvas.waveView().hasRender(); ++i) { juce::detail::dispatchNextMessageOnSystemQueue (true); Thread::sleep (10); }
        { auto q = fge::kv::makeRequest (p, false); fge::kv::accept (p, fge::kv::VariationWorker::process (*q)); p.kvWork.locked[4] = true; }   // KICK VARIATION page with versions + a padlock
        for (int pg = 0; pg <= 15; ++pg)
        {
            ge->canvas.showPage (pg);
            for (int i = 0; i < 30; ++i) { juce::detail::dispatchNextMessageOnSystemQueue (true); Thread::sleep (5); }
            PNGImageFormat png; auto img = ge->canvas.createComponentSnapshot (ge->canvas.getLocalBounds());
            FileOutputStream os (File (argv[1]).getChildFile ("page" + String (pg).paddedLeft ('0', 2) + ".png")); if (os.openedOk()) { os.setPosition (0); os.truncate(); png.writeImageToStream (img, os); }
        }
        {                                                                                   // HELP (owner 2026-11-20)
            ge->canvas.openHelp();
            PNGImageFormat png; auto img = ge->canvas.createComponentSnapshot (ge->canvas.getLocalBounds());
            FileOutputStream os (File (argv[1]).getChildFile ("help.png")); if (os.openedOk()) { os.setPosition (0); os.truncate(); png.writeImageToStream (img, os); }
            ge->canvas.helpPanel()->setVisible (false);
        }
        {                                                                                   // GUI v2: the LANES view of MAIN
            ge->canvas.setMainView (1); ge->canvas.selectLane (2);
            for (int i = 0; i < 30; ++i) { juce::detail::dispatchNextMessageOnSystemQueue (true); Thread::sleep (5); }
            PNGImageFormat png; auto img = ge->canvas.createComponentSnapshot (ge->canvas.getLocalBounds());
            FileOutputStream os (File (argv[1]).getChildFile ("page00_lanes.png")); if (os.openedOk()) { os.setPosition (0); os.truncate(); png.writeImageToStream (img, os); }
            ge->canvas.setMainView (0);
        }
        {                                                                                   // LANES mode (LANES_REWORK.md): the lane patch on MAIN
            p.setCurrentProgram (progIdx (p, "MILLENNIUM - Lanes T"));
            ge->canvas.showPage (0);
            for (int v : { 1, 0 })
            {
                ge->canvas.setMainView (v);
                for (int i = 0; i < 200; ++i) { juce::detail::dispatchNextMessageOnSystemQueue (true); Thread::sleep (10); }   // (the waveform renders the lanes)
                PNGImageFormat png; auto img = ge->canvas.createComponentSnapshot (ge->canvas.getLocalBounds());
                FileOutputStream os (File (argv[1]).getChildFile (v == 1 ? "lanes_timeline.png" : "lanes_console.png")); if (os.openedOk()) { os.setPosition (0); os.truncate(); png.writeImageToStream (img, os); }
            }
            if (auto* lv = ge->canvas.lanePatchView())
            {
                ge->canvas.setMainView (1); lv->showAllSettings (true);
                for (int i = 0; i < 40; ++i) { juce::detail::dispatchNextMessageOnSystemQueue (true); Thread::sleep (5); }
                PNGImageFormat png; auto img = ge->canvas.createComponentSnapshot (ge->canvas.getLocalBounds());
                FileOutputStream os (File (argv[1]).getChildFile ("lanes_all_settings.png")); if (os.openedOk()) { os.setPosition (0); os.truncate(); png.writeImageToStream (img, os); }
                lv->showAllSettings (false);
                setP (p, "ln1_fx1_type", 1.f); setP (p, "ln1_fx2_type", 6.f); setP (p, "ln1_fx2_a", 0.75f); setP (p, "ln1_fx3_type", 11.f); setP (p, "ln1_fx3_mix", 0.3f);
                lv->showTab (1);
                for (int i = 0; i < 40; ++i) { juce::detail::dispatchNextMessageOnSystemQueue (true); Thread::sleep (5); }
                { PNGImageFormat png2; auto im = ge->canvas.createComponentSnapshot (ge->canvas.getLocalBounds()); FileOutputStream o2 (File (argv[1]).getChildFile ("lanes_fx.png")); if (o2.openedOk()) { o2.setPosition (0); o2.truncate(); png2.writeImageToStream (im, o2); } }
                p.laneSetEnv (0, 1, "3;0,0.6;0.2,0.1;1,0");
                lv->showTab (3);
                for (int i = 0; i < 40; ++i) { juce::detail::dispatchNextMessageOnSystemQueue (true); Thread::sleep (5); }
                { PNGImageFormat png2; auto im = ge->canvas.createComponentSnapshot (ge->canvas.getLocalBounds()); FileOutputStream o2 (File (argv[1]).getChildFile ("lanes_env.png")); if (o2.openedOk()) { o2.setPosition (0); o2.truncate(); png2.writeImageToStream (im, o2); } }
                lv->showTab (0);
            }
        }
        ge->canvas.showPage (0); ge->canvas.selectPart (0);
        { PNGImageFormat png; auto img = ge->canvas.createComponentSnapshot (ge->canvas.getLocalBounds());
          FileOutputStream os (File (argv[1]).getChildFile ("page00_punch.png")); if (os.openedOk()) { os.setPosition (0); os.truncate(); png.writeImageToStream (img, os); } }
        {                                                                                   // PUNCH TYPE RAW (both architectures) + TAIL RISE tab (2026-11-21)
            auto setv = [&] (const char* id, float v) { if (auto* a = p.apvts.getParameter (id)) a->setValueNotifyingHost (a->convertTo0to1 (v)); };
            auto shot = [&] (const char* name) { for (int i = 0; i < 30; ++i) { juce::detail::dispatchNextMessageOnSystemQueue (true); Thread::sleep (5); }
                                                 PNGImageFormat png; auto im = ge->canvas.createComponentSnapshot (ge->canvas.getLocalBounds());
                                                 FileOutputStream o2 (File (argv[1]).getChildFile (name)); if (o2.openedOk()) { o2.setPosition (0); o2.truncate(); png.writeImageToStream (im, o2); } };
            setv ("punch_mode", 6.f); setv ("rp_type", 0.f); ge->canvas.selectPart (0); ge->canvas.tailTab (7); shot ("page00_rawpunch_classic.png");
            setv ("rp_type", 1.f); ge->canvas.tailTab (7); shot ("page00_rawpunch_cracking.png");
            ge->canvas.tailTab (8); shot ("page00_rawcrack.png");
            setv ("rp_type", 0.f); setv ("punch_mode", 0.f);
            setv ("rs_on", 1.f); ge->canvas.selectPart (2); ge->canvas.tailTab (16); shot ("page00_rise.png");
            setv ("tail_engine", 5.f); ge->canvas.selectPart (2);                     // TAIL TYPE HARDCORE: its 3 tabs + the ANALYSIS line
            ge->canvas.tailTab (17); shot ("page00_hc_source.png"); ge->canvas.tailTab (18); shot ("page00_hc_crunch.png"); ge->canvas.tailTab (19); shot ("page00_hc_dist.png");
            setv ("tail_engine", 0.f);
            setv ("rs_on", 0.f);
        }
        {                                                                                   // PUNCH: the SHAPED tab (punch mode SHAPED)
            if (auto* pm = p.apvts.getParameter ("punch_mode")) pm->setValueNotifyingHost (pm->convertTo0to1 (2.f));
            ge->canvas.selectPart (0); ge->canvas.tailTab (1);
            for (int i = 0; i < 30; ++i) { juce::detail::dispatchNextMessageOnSystemQueue (true); Thread::sleep (5); }
            PNGImageFormat png; auto img = ge->canvas.createComponentSnapshot (ge->canvas.getLocalBounds());
            FileOutputStream os (File (argv[1]).getChildFile ("page00_shaped.png")); if (os.openedOk()) { os.setPosition (0); os.truncate(); png.writeImageToStream (img, os); }
            if (auto* pm = p.apvts.getParameter ("punch_mode")) pm->setValueNotifyingHost (pm->convertTo0to1 (3.f));   // + the PVC tab
            ge->canvas.tailTab (2);
            for (int i = 0; i < 30; ++i) { juce::detail::dispatchNextMessageOnSystemQueue (true); Thread::sleep (5); }
            { auto im = ge->canvas.createComponentSnapshot (ge->canvas.getLocalBounds());
              FileOutputStream o2 (File (argv[1]).getChildFile ("page00_pvc.png")); if (o2.openedOk()) { o2.setPosition (0); o2.truncate(); png.writeImageToStream (im, o2); } }
            if (auto* te = p.apvts.getParameter ("tail_engine")) te->setValueNotifyingHost (te->convertTo0to1 (1.f));    // + the PVC tail tabs
            ge->canvas.selectPart (2); ge->canvas.tailTab (2);
            for (int i = 0; i < 30; ++i) { juce::detail::dispatchNextMessageOnSystemQueue (true); Thread::sleep (5); }
            { auto im = ge->canvas.createComponentSnapshot (ge->canvas.getLocalBounds());
              FileOutputStream o2 (File (argv[1]).getChildFile ("page00_pvctail.png")); if (o2.openedOk()) { o2.setPosition (0); o2.truncate(); png.writeImageToStream (im, o2); } }
            if (auto* te = p.apvts.getParameter ("tail_engine")) te->setValueNotifyingHost (te->convertTo0to1 (2.f));    // + the ZAAG ENGINE tabs
            for (int t : { 4, 5, 6 })
            {
                ge->canvas.selectPart (2); ge->canvas.tailTab (t);
                for (int i = 0; i < 30; ++i) { juce::detail::dispatchNextMessageOnSystemQueue (true); Thread::sleep (5); }
                auto im = ge->canvas.createComponentSnapshot (ge->canvas.getLocalBounds());
                FileOutputStream o2 (File (argv[1]).getChildFile ("page00_zaag" + String (t - 3) + ".png")); if (o2.openedOk()) { o2.setPosition (0); o2.truncate(); png.writeImageToStream (im, o2); }
            }
            ge->canvas.tailTab (3);
            for (int i = 0; i < 30; ++i) { juce::detail::dispatchNextMessageOnSystemQueue (true); Thread::sleep (5); }
            { auto im = ge->canvas.createComponentSnapshot (ge->canvas.getLocalBounds());
              FileOutputStream o2 (File (argv[1]).getChildFile ("page00_pvcshape.png")); if (o2.openedOk()) { o2.setPosition (0); o2.truncate(); png.writeImageToStream (im, o2); } }
            if (auto* te = p.apvts.getParameter ("tail_engine")) te->setValueNotifyingHost (te->convertTo0to1 (0.f));
            if (auto* pm = p.apvts.getParameter ("punch_mode")) pm->setValueNotifyingHost (pm->convertTo0to1 (0.f));
        }
        for (int t = 0; t < 2; ++t)                                                         // TAIL: the TONE and ROOM / COLOR tabs
        {
            ge->canvas.selectPart (2); ge->canvas.tailTab (t);
            PNGImageFormat png; auto img = ge->canvas.createComponentSnapshot (ge->canvas.getLocalBounds());
            FileOutputStream os (File (argv[1]).getChildFile ("page00_tail" + String (t) + ".png")); if (os.openedOk()) { os.setPosition (0); os.truncate(); png.writeImageToStream (img, os); }
        }
        return 0;
    }
    if (argc > 3 && String (argv[2]) == "--energy")                            // RenderTest <out.txt> --energy <preset.4gp | - | factory:<name>> [note] [k=v ...]:
    {                                                                          //  LAYER ENERGY (ARCH_DECISIONS.md): every layer's energy + 5 bands
        GeProcessor p;
        if (String (argv[3]).startsWith ("factory:"))
        {
            const String nm = String (argv[3]).fromFirstOccurrenceOf (":", false, false); int k = -1;
            for (int i = 0; i < p.getNumPrograms(); ++i) if (p.getProgramName (i) == nm) k = i;
            if (k < 0) { printf ("!! factory preset not found\n"); return 1; }
            p.setCurrentProgram (k);
        }
        else if (String (argv[3]) != "-" && ! p.loadUserPresetFile (File (argv[3]))) { printf ("!! preset not loaded\n"); return 1; }
        const int note = argc > 4 && String (argv[4]).containsOnly ("0123456789") ? String (argv[4]).getIntValue() : 31;
        for (int i = 4; i < argc; ++i) { const String kv (argv[i]); if (kv.contains ("=")) setP (p, kv.upToFirstOccurrenceOf ("=", false, false).toRawUTF8(), kv.fromFirstOccurrenceOf ("=", false, false).getFloatValue()); }
        fge::dsp::energy::LayerTap tap;
        const auto full = fge::renderKick (p.frame(), note, 44100.0, 1.0, -1, 1.f, &p.shapes(), 150.0, -1.0, nullptr, &p.oscData(), &p.distData(), nullptr, &p.modAudioCopy(), nullptr, &tap);
        const auto r = fge::dsp::energy::analyse (tap);
        String txt; txt << "LAYER        TOTAL   PEAK |    LOW  LOW-MID    MID HIGH-MID   HIGH  (dB, energy over the 1 s render)\n";
        for (int l = 0; l < fge::dsp::energy::NumLayers; ++l)
        {
            const auto& o = r.l[(size_t) l]; if (! o.active) continue;
            txt << String (fge::dsp::energy::layerName (l)).paddedRight (' ', 9) << String (o.db, 1).paddedLeft (' ', 8) << String (o.peakDb, 1).paddedLeft (' ', 7) << " |";
            for (float b : o.bandDb) txt << String (b, 1).paddedLeft (' ', 8);
            txt << "\n";
        }
        double e = 0; float pk = 0; for (int i = 0; i < full.getNumSamples(); ++i) { const float v = 0.5f * (full.getSample (0, i) + full.getSample (1, i)); e += v * v; pk = jmax (pk, std::abs (v)); }
        txt << "FULL KICK" << String (10.0 * std::log10 (e / full.getNumSamples() + 1e-12), 1).paddedLeft (' ', 8) << String (20.0 * std::log10 (pk + 1e-9), 1).paddedLeft (' ', 7) << "\n";
        printf ("%s", txt.toRawUTF8()); File (argv[1]).replaceWithText (txt);
        return 0;
    }
    if (argc > 4 && String (argv[2]) == "--midi")                              // RenderTest <out.wav> --midi <preset.4gp | -> <file.mid> [bpm] [k=v ...]: a MIDI line through the plugin
    {                                                                          // (the owner's test MIDI: the bass line = the kicks; the tempo is given, FL writes a broken one)
        GeProcessor p;
        if (String (argv[3]).startsWith ("factory:"))                          // a factory preset by name ("factory:RAW PUNCH - 2016 Standard")
        {
            const String nm = String (argv[3]).fromFirstOccurrenceOf (":", false, false); int k = -1;
            for (int i = 0; i < p.getNumPrograms(); ++i) if (p.getProgramName (i) == nm) k = i;
            if (k < 0) { printf ("!! factory preset not found\n"); return 1; }
            p.setCurrentProgram (k);
        }
        else if (String (argv[3]) != "-" && ! p.loadUserPresetFile (File (argv[3]))) { printf ("!! preset not loaded\n"); return 1; }
        p.keyShift.store (std::getenv ("FGE_KEYSHIFT") ? String (std::getenv ("FGE_KEYSHIFT")).getIntValue() : 24);   // as a new instance in FL (the test MIDIs are written for it)
        const double bpm = argc > 5 ? String (argv[5]).getDoubleValue() : 150.0;
        for (int i = 6; i < argc; ++i)                                         // LANES: "+TYPE" adds a lane, "L<k>.<id>=v" sets the k-th lane's engine value (k from 1)
        {
            const String kv (argv[i]);
            if (kv.startsWith ("+")) { const int ty = fge::Choices::laneTypes().indexOf (kv.substring (1).replaceCharacter ('_', ' ')); if (ty <= 0 || p.laneAdd (ty) < 0) { printf ("!! lane type %s\n", kv.toRawUTF8()); return 1; } continue; }
            if (kv.startsWith ("L") && kv.containsChar ('.') && kv.substring (1, 2).containsOnly ("0123456789"))
            {
                const int k = kv.substring (1).upToFirstOccurrenceOf (".", false, false).getIntValue() - 1;
                const String id = kv.fromFirstOccurrenceOf (".", false, false).upToFirstOccurrenceOf ("=", false, false);
                if (! p.laneSet (k, id, kv.fromFirstOccurrenceOf ("=", false, false).getFloatValue())) { printf ("!! lane value %s\n", kv.toRawUTF8()); return 1; }
                continue;
            }
    { const String kv (argv[i]); setP (p, kv.upToFirstOccurrenceOf ("=", false, false).toRawUTF8(), kv.fromFirstOccurrenceOf ("=", false, false).getFloatValue()); }
        }
        FileInputStream in ((File (argv[4]))); MidiFile mf; if (! in.openedOk() || ! mf.readFrom (in)) { printf ("!! midi not read\n"); return 1; }
        const double tpq = (double) mf.getTimeFormat(), sr = 44100.0;
        std::vector<std::pair<int, MidiMessage>> ev; double endS = 0;
        for (int t = 0; t < mf.getNumTracks(); ++t)
            for (auto* e : *mf.getTrack (t))
                if (e->message.isNoteOnOrOff())
                {
                    const double sec = e->message.getTimeStamp() / tpq * 60.0 / bpm;
                    ev.push_back ({ (int) (sec * sr), e->message }); endS = std::max (endS, sec);
                }
        std::stable_sort (ev.begin(), ev.end(), [] (auto& a, auto& b) { return a.first < b.first; });
        if (const int loops = String (std::getenv ("FGE_LOOPS") ? std::getenv ("FGE_LOOPS") : "1").getIntValue(); loops > 1)   // (a stress run: the line looped)
        {
            const int len = (int) (std::ceil (endS * bpm / 60.0 / 4.0) * 4.0 * 60.0 / bpm * sr); const auto one = ev;
            for (int l = 1; l < loops; ++l) for (auto e : one) { e.first += l * len; ev.push_back (e); }
            endS = (double) (loops * len) / sr;
        }
        AudioBuffer<float> out;
        if (std::getenv ("FGE_RANDBLOCK"))                                    // host-like: a random block size every call (FL changes it)
        {
            p.prepareToPlay (sr, 1024); Random rnd (7);
            const int total = (int) ((endS + 1.0) * sr); out.setSize (2, total); out.clear();
            for (int pos = 0; pos < total;)
            {
                const int nb = jmin (total - pos, 16 + rnd.nextInt (1009)); AudioBuffer<float> b (2, nb); b.clear(); MidiBuffer m;
                for (auto& [at, msg] : ev) if (at >= pos && at < pos + nb) m.addEvent (msg, at - pos);
                p.processBlock (b, m); for (int ch = 0; ch < 2; ++ch) out.copyFrom (ch, pos, b, ch, 0, nb); pos += nb;
            }
        }
        else out = hitProc (p, ev, endS + 1.0, sr);
        { int bad = 0; for (int ch = 0; ch < 2; ++ch) for (int i = 0; i < out.getNumSamples(); ++i) if (! std::isfinite (out.getSample (ch, i))) ++bad; if (bad) printf ("!! %d non-finite samples\n", bad); }
        writeWav (File (argv[1]), out, sr);
        printf ("rendered %d events, %.1f s at %.0f BPM\n", (int) ev.size(), endS + 1.0, bpm);
        return 0;
    }
    if (argc > 3 && String (argv[2]) == "--presetlab")                        // factory preset work: render + analyse + compare + C++ line
    {
        namespace ka = fge::dsp::analysis;
        // spec: "preset <name>" starts one; "style <0-3>", "note <midi>", "ref <wav>", "<param id> <value>"; "#" = comment
        StringArray lines; lines.addLines (File (argv[3]).loadFileAsString());
        struct Spec { String name, ref; int style = -1, note = 31, factory = -1, sub = -1; std::vector<std::pair<String, float>> v; };
        std::vector<Spec> specs;
        for (auto l : lines)
        {
            l = l.upToFirstOccurrenceOf ("#", false, false).trim();
            if (l.isEmpty()) continue;
            const String k = l.upToFirstOccurrenceOf (" ", false, false), rest = l.fromFirstOccurrenceOf (" ", false, false).trim();
            if (k == "preset") { specs.push_back ({}); specs.back().name = rest; continue; }
            if (specs.empty()) continue;
            auto& sp = specs.back();
            if (k == "style") sp.style = rest.getIntValue();
            else if (k == "note") sp.note = rest.getIntValue();
            else if (k == "ref") sp.ref = rest;
            else if (k == "factory") sp.factory = rest.getIntValue();
            else if (k == "subtype") sp.sub = rest.getIntValue();
            else sp.v.push_back ({ k, rest.getFloatValue() });
        }
        const String only = argc > 4 ? String (argv[4]) : String();
        String cpp;
        for (auto& sp : specs)
        {
            if (only.isNotEmpty() && ! sp.name.containsIgnoreCase (only)) continue;
            GeProcessor p;
            if (sp.factory >= 0) p.setCurrentProgram (sp.factory);
            if (sp.style >= 0) fge::style::apply (p, sp.style, false);
            if (sp.sub >= 0) fge::punchsub::apply (p, sp.sub);              // PUNCH SUBTYPE (a profile of the family)
            for (auto& [id, x] : sp.v)
            {
                auto* prm = p.apvts.getParameter (id);
                if (prm == nullptr) { printf ("!! unknown parameter %s in %s\n", id.toRawUTF8(), sp.name.toRawUTF8()); continue; }
                prm->setValueNotifyingHost (prm->convertTo0to1 (x));
            }
            auto audio = fge::analysis::renderMine (p.exportSnapshot(), sp.note, 150.0);
            const auto M = ka::analyse (audio, 44100.0);
            writeWav (File (argv[1]).getChildFile (File::createLegalFileName (sp.name) + ".wav"), audio);
            printf ("== %-28s %4.0f ms start %4.0f end %5.1f %-10s drop %3.0f tok %3.0f att %4.1f tr %5.1f | bands", sp.name.toRawUTF8(), M.lengthMs, M.startHz, M.endHz,
                    ka::noteText (M.endHz).toRawUTF8(), M.dropMs, M.tokMs, M.attackMs, M.transientDb);
            for (int b = 0; b < 6; ++b) printf (" %5.1f", M.bandDb[b]);
            printf (" | pk %5.1f rms %5.1f lufs %5.1f crest %4.1f corr %.2f side %5.1f clip %d\n", M.m.samplePeakDb, M.m.rmsDb, M.m.lufs, M.crestDb, M.corr, M.sideDb, M.clipped);
            if (std::getenv ("FGE_LABPITCH")) { printf ("   pitch"); for (size_t k = 0; k < M.pitch.size() && k < 60; k += 2) printf (" %.0f%s", M.pitch[k], M.pitchConf[k] < 0.6f ? "?" : ""); printf ("\n"); }
            if (sp.ref.isNotEmpty())
            {
                AudioBuffer<float> rb; double rr = 0; String err;
                if (fge::analysis::loadReference (File (sp.ref), rb, rr, err))
                {
                    const auto R = ka::analyse (rb, rr);
                    printf ("   ref %-24s %4.0f ms start %4.0f end %5.1f drop %3.0f tok %3.0f tr %5.1f | bands", File (sp.ref).getFileName().substring (0, 24).toRawUTF8(), R.lengthMs, R.startHz, R.endHz, R.dropMs, R.tokMs, R.transientDb);
                    for (int b = 0; b < 6; ++b) printf (" %5.1f", R.bandDb[b]);
                    printf (" | rms %5.1f crest %4.1f corr %.2f side %5.1f\n", R.m.rmsDb, R.crestDb, R.corr, R.sideDb);
                    for (auto& x : fge::analysis::suggest (R, M, p.frame())) if (! x.text.startsWith ("Tail note") && ! x.text.startsWith ("The reference sits")) printf ("     -> %s\n", x.text.toRawUTF8());
                }
            }
            // the C++ line: every parameter that differs from its default
            String line = "            { \"" + sp.name + "\", { ";
            int n = 0;
            for (int i = 0; i < P::count; ++i)
            {
                const float x = p.apvts.getRawParameterValue (def (i).id)->load();
                if (std::abs (x - def (i).def) > 1.0e-5f * jmax (1.f, std::abs (def (i).def))) { line << (n++ ? ", " : "") << "{ \"" << def (i).id << "\", " << String (x, 4) << "f }"; }
            }
            cpp << line << " } },\n";
        }
        File (argv[1]).getChildFile ("presets_cpp.txt").replaceWithText (cpp);
        return 0;
    }
    if (argc > 3 && String (argv[2]) == "--analyse")                           // module 16: report of a WAV (+ suggestions vs a 4GE style: --analyse <wav> [style])
    {
        namespace ka = fge::dsp::analysis;
        AudioBuffer<float> ref; double rate = 0; String err;
        if (! fge::analysis::loadReference (File (argv[3]), ref, rate, err)) { printf ("%s\n", err.toRawUTF8()); return 1; }
        auto show = [] (const char* name, const ka::Report& r)
        {
            printf ("== %s: %.0f ms, start %.0f Hz end %.1f Hz (%s) drop %.0f ms tok %.0f ms, attack %.1f ms trans %.1f dB click %.0f Hz\n   bands", name, r.lengthMs, r.startHz, r.endHz,
                    ka::noteName (r.endNote).toRawUTF8(), r.dropMs, r.tokMs, r.attackMs, r.transientDb, r.clickHz);
            for (int b = 0; b < 6; ++b) printf (" %.1f", r.bandDb[b]);
            printf ("  sub %.0f %%  peak %.1f rms %.1f lufs %.1f crest %.1f  corr %.2f side %.1f\n", r.subShare, r.m.samplePeakDb, r.m.rmsDb, r.m.lufs, r.crestDb, r.corr, r.sideDb);
            for (auto& x : r.features) printf ("   * %s\n", x.toRawUTF8());
        };
        const auto R = ka::analyse (ref, rate); show ("REF", R);
        GeProcessor p; if (argc > 4) fge::style::apply (p, String (argv[4]).getIntValue(), false);
        const int note = R.endNote > 0 ? jlimit (24, 47, R.endNote) : 31;
        auto b = renderKick (p.frame(), note, 44100.0, 2.5, -1, 1.f, &p.shapes(), 150.0, -1.0, nullptr, &p.oscData(), &p.distData(), nullptr, &p.modAudioCopy());
        const auto M = ka::analyse (b, 44100.0); show ("4GE", M);
        const auto sg = fge::analysis::suggest (R, M, p.frame());
        for (auto& s : sg) printf ("  -> %s  [%d]\n", s.text.toRawUTF8(), (int) s.changes.size());
        if (std::getenv ("FGE_UNDOCHK"))
        {
            std::vector<float> before; for (int i = 0; i < P::count; ++i) before.push_back (p.apvts.getParameter (def (i).id)->getValue());
            fge::analysis::apply (p, sg); p.undo.undo();
            for (int i = 0; i < P::count; ++i) if (std::abs (p.apvts.getParameter (def (i).id)->getValue() - before[(size_t) i]) > 1e-6f) printf ("NOT UNDONE %s\n", def (i).id);
        }
        return 0;
    }
    if (argc > 2 && String (argv[2]) == "--lengthdemo")                        // module 14 listening file: RAW and EARLY at SHORT / MEDIUM / LONG / EXTRA LONG
    {
        AudioBuffer<float> out (2, (int) (44100.0 * 16)); out.clear(); int at = 0;
        for (int st : { 2, 0 })
            for (int pr = 0; pr < 4; ++pr)
            {
                GeProcessor p; fge::style::apply (p, st, false); fge::length::applyProfile (p, pr);
                auto b = renderKick (p.frame(), 31, 44100.0, fge::length::profileMs (pr) / 1000.0 + 0.2, -1, 1.f, &p.shapes(), 150.0, -1.0, nullptr, &p.oscData(), &p.distData(), nullptr, &p.modAudioCopy());
                for (int c = 0; c < 2; ++c) out.addFrom (c, at, b, c, 0, jmin (b.getNumSamples(), out.getNumSamples() - at));
                at += b.getNumSamples() + 17640;
            }
        out.setSize (2, jmin (at, out.getNumSamples()), true);
        writeWav (outDir.getChildFile ("m14_lengths.wav"), out);
        return 0;
    }
    if (argc > 2 && String (argv[2]) == "--styledemo")                         // module 13 listening file: the 4 styles + EARLY long / MODERN short
    {
        const std::vector<std::pair<int, float>> list { { 0, 600 }, { 1, 600 }, { 2, 600 }, { 3, 600 } };
        AudioBuffer<float> out (2, (int) (44100.0 * 9.5)); out.clear(); int at = 0;
        for (auto [st, len] : list)
        {
            GeProcessor p; fge::style::apply (p, st, false); setP (p, "core_auto_length", 0.f); setP (p, "core_length", len);
            auto b = renderKick (p.frame(), 31, 44100.0, len / 1000.0 + 0.25, -1, 1.f, &p.shapes(), 0.0, -1.0, nullptr, &p.oscData(), &p.distData(), nullptr, &p.modAudioCopy());
            for (int c = 0; c < 2; ++c) out.addFrom (c, at, b, c, 0, jmin (b.getNumSamples(), out.getNumSamples() - at));
            at += b.getNumSamples() + 22050;
        }
        out.setSize (2, at, true);
        writeWav (outDir.getChildFile ("m13_styles.wav"), out);
        return 0;
    }
    if (argc > 2 && String (argv[2]) == "--stdemo")                            // module 11 listening file: as it is / wider tail / the wide one in mono
    {
        const int prog = argc > 3 ? String (argv[3]).getIntValue() : 1;
        AudioBuffer<float> out (2, (int) (44100.0 * 3 * 1.1)); out.clear();
        for (int v = 0; v < 3; ++v)
        {
            GeProcessor p; p.setCurrentProgram (prog);
            if (v > 0)
                for (auto& [id, x] : std::vector<std::pair<const char*, float>> { { "spc_tail_on", 1 }, { "spc_tail_mode", 1 }, { "spc_tail_width", 1.7f }, { "spc_tail_low_mono", 1 }, { "spc_tail_crossover", 160 },
                                                                                 { "spc_texture_on", 1 }, { "spc_texture_mode", 1 }, { "spc_texture_width", 1.6f } })
                    setP (p, id, x);
            auto b = renderKick (p.frame(), 31, 44100.0, 1.0, -1, 1.f, &p.shapes(), 0.0, -1.0, nullptr, &p.oscData(), &p.distData(), nullptr, &p.modAudioCopy());
            if (v == 2) for (int i = 0; i < b.getNumSamples(); ++i) { const float m = 0.5f * (b.getSample (0, i) + b.getSample (1, i)); b.setSample (0, i, m); b.setSample (1, i, m); }
            for (int c = 0; c < 2; ++c) out.addFrom (c, (int) (44100.0 * 1.1 * v), b, c, 0, b.getNumSamples());
        }
        writeWav (outDir.getChildFile ("m11_listen.wav"), out);
        return 0;
    }
    if (argc > 4 && String (argv[2]) == "--cmp")                               // a preset file vs a factory program: the params that differ
    {
        GeProcessor a; a.loadUserPresetFile (File::getCurrentWorkingDirectory().getChildFile (argv[3]));
        GeProcessor b; b.setCurrentProgram (String (argv[4]).getIntValue());
        for (int i = 0; i < P::count; ++i) if (std::abs (a.frame()[i] - b.frame()[i]) > 1.0e-6f) printf ("%s file %g program %g\n", def (i).id, a.frame()[i], b.frame()[i]);
        for (auto* q : { &a, &b }) { auto st = q->apvts.copyState(); for (int i = st.getNumChildren(); --i >= 0;) if (st.getChild (i).hasType ("PARAM")) st.removeChild (i, nullptr);
                                     printf ("---\n%s\n", st.toXmlString().toRawUTF8()); }
        return 0;
    }
    if (argc > 3 && String (argv[2]) == "--diff")                              // a .4gp as factory-preset pairs (only what differs from the defaults)
    {
        const auto d = ParamFrame::defaults();
        for (int a = 3; a < argc; ++a)
        {
            GeProcessor p; if (! p.loadUserPresetFile (File::getCurrentWorkingDirectory().getChildFile (argv[a]))) continue;
            String o; for (int i = 0; i < P::count; ++i) if (std::abs (p.frame()[i] - d[i]) > 1.0e-6f * jmax (1.f, std::abs (d[i]))) o << "{ \"" << def (i).id << "\", " << String (p.frame()[i], 9) << "f }, ";
            printf ("%s\n%s\n", argv[a], o.toRawUTF8());
        }
        return 0;
    }
    if (argc > 4 && String (argv[2]) == "--presets")                           // user preset files (.4gp) -> <dir>/<file>.wav (note 31)
    {
        const File dir = File::getCurrentWorkingDirectory().getChildFile (argv[3]); dir.createDirectory();
        for (int a = 4; a < argc; ++a)
        {
            const File in (File::getCurrentWorkingDirectory().getChildFile (argv[a]));
            GeProcessor p; if (! p.loadUserPresetFile (in)) { printf ("cannot load %s\n", argv[a]); continue; }
            const auto x = renderKick (p.frame(), 31, sr, 0.8, -1, 1.f, &p.shapes(), 0.0, -1.0, nullptr, nullptr, &p.distData());
            writeWav (dir.getChildFile (in.getFileNameWithoutExtension() + ".wav"), x);
        }
        return 0;
    }
    if (argc > 3 && String (argv[2]) == "--programs")                          // every factory program (as FL loads it) -> <dir>/NN name.wav
    {
        const File dir = File::getCurrentWorkingDirectory().getChildFile (argv[3]); dir.createDirectory();
        const int note = argc > 4 ? String (argv[4]).getIntValue() : 31;
        GeProcessor p0;
        for (int i = 0; i < p0.getNumPrograms(); ++i)
        {
            GeProcessor p; p.setCurrentProgram (i);
            const auto x = renderKick (p.frame(), note, sr, 0.8, -1, 1.f, &p.shapes(), 0.0, -1.0, nullptr, nullptr, &p.distData());
            writeWav (dir.getChildFile (String (i).paddedLeft ('0', 2) + " " + p.getProgramName (i).replaceCharacters ("/\\:", "___") + ".wav"), x);
        }
        return 0;
    }
    if (argc > 4 && String (argv[2]) == "--render") return renderMode (File::getCurrentWorkingDirectory().getChildFile (argv[3]), File::getCurrentWorkingDirectory().getChildFile (argv[4]));

    const ParamFrame base = ParamFrame::defaults();
    const int G1 = 31;

    // ---------------------------------------------------------------- 0. registry / frozen IDs
    {
        const File ids = File (__FILE__).getSiblingFile ("param_ids.txt");
        StringArray frozen; frozen.addLines (ids.loadFileAsString()); frozen.removeEmptyStrings();
        bool same = true;
        for (int i = 0; i < frozen.size(); ++i) same &= i < P::count && frozen[i] == def (i).id;
        StringArray all; for (int i = 0; i < P::count; ++i) all.add (def (i).id);
        std::set<std::string> uniq; for (auto& s : all) uniq.insert (s.toStdString());
        check (same && (int) uniq.size() == P::count, "REGISTRY: frozen IDs unchanged, only appended, unique",
               String (frozen.size()) + " frozen / " + String (P::count) + " now");
        if (frozen.size() < P::count) ids.replaceWithText (all.joinIntoString ("\n") + "\n");      // append the new ones
        GeProcessor p;
        check ((int) p.getParameters().size() == P::count, "REGISTRY: the APVTS has every parameter, in registry order",
               String (p.getParameters().size()));
    }

    // ---------------------------------------------------------------- KEYBOARD SHIFT (owner 2026-12-04: "aktualne C2 powinno grac na C4")
    {
        GeProcessor a, b; a.keyShift.store (24); b.keyShift.store (0);
        const auto oa = hitProc (a, { { 0, MidiMessage::noteOn (1, 31 + 24, 1.f) } }, 0.5);
        const auto ob = hitProc (b, { { 0, MidiMessage::noteOn (1, 31, 1.f) } }, 0.5);
        const double d = diff (oa, ob) / (rms (ob) + 1.0e-12);
        MemoryBlock mb; a.getStateInformation (mb);
        GeProcessor c; c.keyShift.store (0); c.setStateInformation (mb.getData(), (int) mb.getSize());     // a new project keeps its shift
        auto tree = ValueTree::fromXml (*AudioProcessor::getXmlFromBinary (mb.getData(), (int) mb.getSize()));
        tree.removeProperty ("keyShift", nullptr);                                                       // a project saved before the shift
        MemoryBlock old; AudioProcessor::copyXmlToBinary (*tree.createXml(), old);
        GeProcessor o; o.keyShift.store (24); o.setStateInformation (old.getData(), (int) old.getSize());
        check (peak (ob) > 0.01f && d < 1.0e-3 && c.keyShift.load() == 24 && o.keyShift.load() == 0,
               "KEYBOARD SHIFT: a key 2 octaves up plays the old note, saved with the project, old projects keep their pitch",
               String (d, 6) + " " + String (c.keyShift.load()) + " " + String (o.keyShift.load()));
    }

    // ---------------------------------------------------------------- LANES (owner 2026-11-28, LANES_REWORK.md): the patch = independent lanes
    {
        const std::vector<std::pair<int, MidiMessage>> hit { { 0, MidiMessage::noteOn (1, 33, 1.f) } };
        auto fresh = [] (GeProcessor& q) { q.lanesClear(); setP (q, "lanes_on", 1.f); setP (q, "core_master", 0.f); setP (q, "master_clip_drive", 0.f); };
        auto msRms = [] (const AudioBuffer<float>& b, float a, float len) { return rms (b, (int) (a * 44.1f), (int) (len * 44.1f)); };
        auto rel = [] (const AudioBuffer<float>& x, const AudioBuffer<float>& y) { return 20.0 * std::log10 (diff (x, y) / (rms (y) + 1.0e-12) + 1.0e-12); };   // (dB under y)
        {   // INIT = empty: nothing plays (the old fixed parts stay silent in LANES mode)
            GeProcessor q; fresh (q);
            const auto o = hitProc (q, hit, 0.5);
            check (peak (o) < 1.0e-6f, "LANES: an empty patch (INIT) is silent - the fixed parts never play", String (peak (o), 6));
        }
        {   // a SINE lane: on the MIDI note, START / LENGTH / RELEASE on the kick's time, the ADSR on the LANE's time
            GeProcessor q; fresh (q);
            const int k = q.laneAdd (fge::lanes::Sine);
            setP (q, "ln1_start", 50.f); setP (q, "ln1_length", 150.f); setP (q, "ln1_release", 10.f); setP (q, "ln1_attack", 20.f);
            const auto o = hitProc (q, hit, 0.6);
            const double f = pitchAt (o, 44100.0, 0.1, 0.08);
            const bool before = msRms (o, 0, 48) < 1.0e-6, after = msRms (o, 300, 200) < 0.01 * peak (o);   // (after: only the master DC filter settling)
            const bool atk = msRms (o, 52, 4) < 0.5 * msRms (o, 90, 10);                 // the ATTACK starts at the LANE's start
            check (k == 0 && std::abs (f - noteHz (33)) < 2.0 && before && after && atk, "LANES: SINE on the note, START / LENGTH / ATTACK relative to the lane",
                   String (f, 1) + " Hz, before " + String (before ? "silent" : "SOUND!") + ", after " + String (after ? "silent" : "SOUND!") + (atk ? "" : " ATTACK!"));
        }
        {   // every type plays; DUPLICATE = an exact copy (+6 dB, the same shape); MUTE / SOLO; a GROUP drives the lanes together
            bool all = true; String quiet;
            for (int ty = 1; ty < fge::lanes::NumTypes; ++ty)
            {
                if (ty == fge::lanes::Samples) continue;                          // (no sample / layer loaded by default: silent by design)
                GeProcessor q; fresh (q); q.laneAdd (ty);
                const auto o = hitProc (q, hit, 0.4);
                if (peak (o) < 0.01f || ! std::isfinite (peak (o))) { all = false; quiet << fge::lanes::type (ty).name << " "; }
            }
            check (all, "LANES: every lane type plays", quiet);
            GeProcessor q; fresh (q); q.laneAdd (fge::lanes::Hardcore); q.laneSet (0, "hc_drop", 18.f); q.laneSet (0, "hc_eq_low_db", 3.f);
            setP (q, "core_master", -18.f);
            const auto one = hitProc (q, hit, 0.4);
            const int k2 = q.laneDuplicate (0);
            const auto two = hitProc (q, hit, 0.4);
            AudioBuffer<float> half (two); half.applyGain (0.5f);
            const bool dup = k2 == 1 && rel (half, one) < -40.0 && std::abs (q.laneGet (1, "hc_eq_low_db") - 3.f) < 1.0e-4f;
            setP (q, "ln2_mute", 1.f); const auto muted = hitProc (q, hit, 0.4);
            setP (q, "ln2_mute", 0.f); setP (q, "ln2_solo", 1.f); const auto solo = hitProc (q, hit, 0.4);
            const bool ms = rel (muted, one) < -40.0 && rel (solo, one) < -40.0;
            check (dup && ms, "LANES: DUPLICATE = an exact copy (stored values too), MUTE / SOLO", "dup " + String (rel (half, one), 1) + " dB, mute " + String (rel (muted, one), 1) + ", solo " + String (rel (solo, one), 1));
            setP (q, "ln2_solo", 0.f); q.laneRemove (1);
            GeProcessor g; fresh (g); g.laneAdd (fge::lanes::Sine); g.laneAdd (fge::lanes::Noise);
            setP (g, "core_master", -18.f);
            const auto direct = hitProc (g, hit, 0.4);
            setP (g, "ln1_group", 1.f); setP (g, "ln2_group", 1.f); setP (g, "lg1_drive", 24.f); setP (g, "lg1_level", -18.f);
            const auto grouped = hitProc (g, hit, 0.4);
            check (rel (grouped, direct) > -20.0 && peak (grouped) > 0.01f, "LANES: a GROUP distorts its lanes together (one shared drive)", String (rel (grouped, direct), 1) + " dB");
        }
        {   // a HARDCORE lane = the same engine as TAIL TYPE HARDCORE (one engine instance per lane, the same hc_* mapping)
            const std::vector<std::pair<const char*, float>> hcv { { "hc_src", 2.f }, { "hc_drop", 20.f }, { "hc_time", 100.f }, { "hc_d1", 9.f }, { "hc_ms_mix", 1.3f },
                                                                  { "hc_ms_track", 2.f }, { "hc_ms_harm", 2.f }, { "hc_ms_click", 1.f }, { "hc_cr_on", 0.f }, { "hc_post_crunch", 6.5f } };
            GeProcessor o; setP (o, "core_master", -12.f); setP (o, "master_clip_drive", 0.f); setP (o, "tail_engine", 5.f);
            for (auto* id : { "punch_level", "body_level", "sub_level", "spk_level" }) setP (o, id, -60.f);
            setP (o, "tail_level", 0.f); setP (o, "core_length", 290.f);
            for (auto& [id, v] : hcv) setP (o, id, v);
            const auto old = hitProc (o, hit, 0.3);
            GeProcessor q; fresh (q); setP (q, "core_master", -12.f); setP (q, "core_length", 290.f);
            q.laneAdd (fge::lanes::Hardcore); setP (q, "ln1_length", 290.f); setP (q, "ln1_release", 1.f); setP (q, "ln1_attack", 0.f);
            for (auto& [id, v] : hcv) q.laneSet (0, id, v);
            const auto lane = hitProc (q, hit, 0.3);
            check (rel (lane, old) < -28.0, "LANES: a HARDCORE lane = the TAIL TYPE HARDCORE engine (null)", String (rel (lane, old), 1) + " dB");
        }
        {   // LANE FX RACK (owner 2026-11-29): every FX type changes the lane, stays finite; the slot order matters; MOD moves a lane knob
            bool all = true; String dead;
            GeProcessor q0; fresh (q0); q0.laneAdd (fge::lanes::Hardcore); setP (q0, "core_master", -12.f);
            const auto dry = hitProc (q0, hit, 0.4);
            for (int t = 1; t < fge::dsp::lanes::NumFxTypes; ++t)
            {
                GeProcessor q; fresh (q); q.laneAdd (fge::lanes::Hardcore); setP (q, "core_master", -12.f);
                setP (q, "ln1_fx1_type", (float) t); setP (q, "ln1_fx1_a", 0.6f); setP (q, "ln1_fx1_b", 0.9f); setP (q, "ln1_fx1_c", 0.7f);
                const auto w = hitProc (q, hit, 0.4);
                const bool good = std::isfinite (peak (w)) && rel (w, dry) > -30.0;
                if (! good) { all = false; dead << fge::Choices::lfxTypes()[t] << " "; }
            }
            GeProcessor o1; fresh (o1); o1.laneAdd (fge::lanes::Hardcore); setP (o1, "core_master", -12.f);
            setP (o1, "ln1_fx1_type", (float) fge::dsp::lanes::FxDrive); setP (o1, "ln1_fx1_a", 0.9f); setP (o1, "ln1_fx2_type", (float) fge::dsp::lanes::FxLowPass); setP (o1, "ln1_fx2_a", 0.35f);
            const auto ab = hitProc (o1, hit, 0.4);
            setP (o1, "ln1_fx1_type", (float) fge::dsp::lanes::FxLowPass); setP (o1, "ln1_fx1_a", 0.35f); setP (o1, "ln1_fx2_type", (float) fge::dsp::lanes::FxDrive); setP (o1, "ln1_fx2_a", 0.9f);
            const auto ba = hitProc (o1, hit, 0.4);
            const bool order = rel (ab, ba) > -30.0;
            GeProcessor m; fresh (m); m.laneAdd (fge::lanes::Sine); setP (m, "core_master", -12.f);
            const auto still = hitProc (m, hit, 0.4);
            fge::modstate::SlotDesc sd; sd.on = true; sd.src = fge::dsp::mod::SLfo1; sd.dst = "ln1_level"; sd.depth = -1.f;
            int freeSlot = 0; for (int i = 0; i < fge::dsp::mod::numSlots; ++i) if (m.modDesc().slot[(size_t) i].empty()) { freeSlot = i; break; }
            m.setModSlot (freeSlot, sd);
            const auto moved = hitProc (m, hit, 0.4);
            bool mod = rel (moved, still) > -30.0;
            String modInfo;
            for (auto [dst, src] : { std::pair<const char*, int> { "ln1_q2", fge::dsp::mod::SLfo1 }, { "ln1_fx1_a", fge::dsp::mod::SLfo1 }, { "ln1_pitch", fge::dsp::mod::SLfo1 } })
            {   // (the lane's engine knob, its FX knob, its pitch - through the plugin's own processBlock)
                GeProcessor h; fresh (h); h.laneAdd (fge::lanes::Hardcore); setP (h, "core_master", -12.f); setP (h, "ln1_fx1_type", (float) fge::dsp::lanes::FxLowPass);
                const auto a0 = hitProc (h, hit, 0.4);
                int fs2 = 0; for (int i = 0; i < fge::dsp::mod::numSlots; ++i) if (h.modDesc().slot[(size_t) i].empty()) { fs2 = i; break; }
                fge::modstate::SlotDesc d2; d2.on = true; d2.src = src; d2.dst = dst; d2.depth = 0.8f; h.setModSlot (fs2, d2);
                const auto a1 = hitProc (h, hit, 0.4);
                const double r = rel (a1, a0);
                modInfo << dst << " " << String (r, 1) << " ";
                mod &= r > -30.0 && h.modUnknownTargets() == 0;
            }
            check (all && order && mod, "LANES FX RACK: every FX type changes the lane, the slot ORDER matters, MOD moves a lane's knob",
                   dead + (order ? "" : "ORDER! ") + (mod ? "" : "MOD! ") + "order " + String (rel (ab, ba), 1) + " dB, mod " + String (rel (moved, still), 1) + " dB, " + modInfo);
        }
        {   // LANE STEREO (owner 2026-11-30 "wszystko responsywne z lanes"): the FX type STEREO widens a mono lane, MONO BELOW keeps the low end mono
            auto sideOf = [] (const juce::AudioBuffer<float>& b, float lpHz)
            {   double s2 = 0.0, m2 = 0.0; float lp = 0.f; const float a = 1.f - std::exp (-6.2831853f * lpHz / 44100.f);
                for (int i = 0; i < b.getNumSamples(); ++i) { const float sd = 0.5f * (b.getSample (0, i) - b.getSample (1, i)); lp += a * (sd - lp);
                    const float x = lpHz > 0.f ? lp : sd; s2 += x * x; m2 += 0.25 * std::pow (b.getSample (0, i) + b.getSample (1, i), 2.0); }
                return 10.0 * std::log10 ((s2 + 1e-12) / (m2 + 1e-12)); };
            GeProcessor q; fresh (q); q.laneAdd (fge::lanes::Hardcore); setP (q, "core_master", -12.f);
            const auto mono = hitProc (q, hit, 0.4);
            setP (q, "ln1_fx1_type", (float) fge::dsp::lanes::FxStereo); setP (q, "ln1_fx1_a", 1.f); setP (q, "ln1_fx1_b", 0.5f); setP (q, "ln1_fx1_c", 0.f); setP (q, "ln1_fx1_mix", 1.f);
            const auto wide = hitProc (q, hit, 0.4);
            setP (q, "ln1_fx1_c", 1.f);
            const auto lowMono = hitProc (q, hit, 0.4);
            const double s0 = sideOf (mono, 0.f), s1 = sideOf (wide, 0.f), lo1 = sideOf (wide, 150.f), lo2 = sideOf (lowMono, 150.f);
            check (s1 > s0 + 10.0 && lo2 < lo1 - 3.0, "LANES STEREO: the STEREO FX widens a lane, MONO BELOW keeps its low end mono",
                   "side/mid " + String (s0, 1) + " -> " + String (s1, 1) + " dB, low side " + String (lo1, 1) + " -> " + String (lo2, 1) + " dB");
        }
        {   // owner 2026-11-30 "zrób żeby wszystko działało na lanes": a CLASSIC lane has the lane's whole path (FX rack, drawn AMP),
            // the STEREO page works on a lane by its ROLE, the SAMPLES + LAYERS lane plays the OSC page
            auto chE = [] (const juce::AudioBuffer<float>& b, int ch) { double e = 0.0; for (int i = 0; i < b.getNumSamples(); ++i) e += (double) b.getSample (ch, i) * b.getSample (ch, i); return 10.0 * std::log10 (e + 1e-12); };
            GeProcessor c1; fresh (c1); c1.laneAdd (fge::lanes::PartTail); setP (c1, "core_master", -12.f);
            const auto cDry = hitProc (c1, hit, 0.4);
            setP (c1, "ln1_fx1_type", (float) fge::dsp::lanes::FxLowPass); setP (c1, "ln1_fx1_a", 0.15f); setP (c1, "ln1_fx1_mix", 1.f);
            const auto cFx = hitProc (c1, hit, 0.4);
            setP (c1, "ln1_fx1_type", 0.f);
            c1.laneSetEnv (0, 0, env::Shape::make ({ { 0.f, 1.f }, { 0.1f, 1.f }, { 0.12f, 0.f }, { 1.f, 0.f } }).toString());
            const auto cEnv = hitProc (c1, hit, 0.4);
            const double rFx = rel (cFx, cDry), rEnv = rel (cEnv, cDry);
            GeProcessor s1; fresh (s1); s1.laneAdd (fge::lanes::Hardcore); setP (s1, "core_master", -12.f);
            const auto sMid = hitProc (s1, hit, 0.4);
            setP (s1, "spc_tail_on", 1.f); setP (s1, "spc_tail_pan", 1.f);
            const auto sPan = hitProc (s1, hit, 0.4);
            const double lr0 = chE (sMid, 0) - chE (sMid, 1), lr1 = chE (sPan, 0) - chE (sPan, 1);
            GeProcessor o1; fresh (o1); o1.laneAdd (fge::lanes::PartTail); setP (o1, "core_master", -12.f); setP (o1, "tail_level", -30.f);
            const auto oOff = hitProc (o1, hit, 0.4);
            setP (o1, "osc1_on", 1.f); setP (o1, "osc1_to_tail", 12.f);
            const auto oOn = hitProc (o1, hit, 0.4);
            const double oLvl = rel (oOn, oOff);                          // (the osc goes INTO the tail's chain: it changes it, the drive keeps the level)
            check (rFx > -30.0 && rEnv > -30.0 && lr1 < lr0 - 10.0 && oLvl > -20.0,
                   "LANES: a CLASSIC lane has the FX rack + drawn AMP, the STEREO page works on lanes by role, a TAIL (CLASSIC) lane plays the OSC page",
                   "classic fx " + String (rFx, 1) + " env " + String (rEnv, 1) + " dB, L-R " + String (lr0, 1) + " -> " + String (lr1, 1) + " dB, osc " + String (oLvl, 1) + " dB");
        }
        {   // CLASSIC KICK lane: the whole old kick (its own parameters, the classic pages) inside LANE MODE = the old kick (null), START delays it
            GeProcessor o; setP (o, "core_master", -6.f);
            const auto old = hitProc (o, hit, 0.6);
            GeProcessor q; setP (q, "core_master", -6.f); setP (q, "lanes_on", 1.f); q.lanesClear(); q.laneAdd (fge::lanes::ClassicKick);
            setP (q, "ln1_length", 2000.f); setP (q, "ln1_attack", 0.f);
            const auto lane = hitProc (q, hit, 0.6);
            setP (q, "ln1_start", 50.f);
            const auto late = hitProc (q, hit, 0.6);
            const bool delayed = rms (late, 0, (int) (0.045 * 44100)) < 1.0e-4 && peak (late) > 0.05f;
            check (rel (lane, old) < -20.0 && delayed, "LANES: a CLASSIC KICK lane = the old kick (all its pages), START delays it",   // (the 5 Hz DC blocker runs twice: inner + master)
                   String (rel (lane, old), 1) + " dB" + (delayed ? "" : " START!"));
        }
        {   // KICK VARIATION in LANE MODE (owner 2026-11-29 "variation nie działa na lane mode"): the versions move the lanes' knobs and sound different
            GeProcessor q; fresh (q); q.laneAdd (fge::lanes::Hardcore); q.laneAdd (fge::lanes::Sine); setP (q, "core_master", -12.f);
            fge::kv::Settings ks; ks.variation = 0.7f;
            const auto base = q.frame();
            int moved = 0; double far = -200.0;
            const auto b0 = renderKick (base, 33, 44100.0, 0.4, -1, 1.f, nullptr, 0.0, -1.0, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, &q.laneDataNow());
            for (uint32_t sd = 1; sd <= 3; ++sd)
            {
                const auto v = fge::kv::mutateOne (base, ks, 0, sd);
                for (int i = P::ln1Type; i < P::lg4Level + 1; ++i) if (std::abs (v[i] - base[i]) > 1.0e-5f) { ++moved; }
                const auto b1 = renderKick (v, 33, 44100.0, 0.4, -1, 1.f, nullptr, 0.0, -1.0, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, &q.laneDataNow());
                far = jmax (far, rel (b1, b0));
            }
            check (moved > 6 && far > -20.0, "LANES: KICK VARIATION moves the lanes' knobs (the versions sound different)", String (moved) + " knobs moved, " + String (far, 1) + " dB");
        }
        {   // OLD PRESETS -> LANES (owner 2026-11-29): every factory preset converted to its lanes sounds like the old kick
            GeProcessor q; StringArray bad; int good = 0, n = 0, asLanes = 0, asClassic = 0; String worst;
            double worstDb = -300.0;
            for (int i = 0; i < q.getNumPrograms(); ++i)
            {
                q.setCurrentProgram (i);
                if (q.apvts.getRawParameterValue ("lanes_on")->load() > 0.5f) continue;                // (already a lane patch)
                const auto old = renderKick (q.frame(), 31, 44100.0, 0.6, -1, 1.f, &q.shapes(), 0.0, -1.0, nullptr, &q.oscData(), &q.distData());
                q.convertOldKick();
                const auto lane = renderKick (q.frame(), 31, 44100.0, 0.6, -1, 1.f, &q.shapes(), 0.0, -1.0, nullptr, &q.oscData(), &q.distData(), nullptr, nullptr, nullptr, nullptr, &q.laneDataNow());
                int lanesN = 0; bool classicOnly = false;
                for (int k = 0; k < fge::lanes::numSlots; ++k) { const int ty = (int) std::lround (q.apvts.getRawParameterValue (def (fge::lanes::slotParam (k, fge::lanes::FType)).id)->load()); if (ty != 0) ++lanesN; if (ty == fge::lanes::ClassicKick) classicOnly = true; }
                if (classicOnly) ++asClassic; else ++asLanes;
                const double r = rel (lane, old);
                ++n; if (r < -20.0) ++good; else bad.add (q.getProgramName (i) + " " + String (r, 1));
                if (r > worstDb) { worstDb = r; worst = q.getProgramName (i); }
                if (std::getenv ("FGE_CONV")) printf ("   %-36s %6.1f dB  %d lanes%s\n", q.getProgramName (i).toRawUTF8(), r, lanesN, classicOnly ? " (CLASSIC KICK)" : "");
            }
            check (good == n, "LANES: every old factory preset converted to lanes sounds like the old kick (null < -20 dB)",
                   String (good) + " / " + String (n) + ", " + String (asLanes) + " as lanes, " + String (asClassic) + " as one CLASSIC KICK lane" + (bad.isEmpty() ? "" : ", off: " + bad.joinIntoString (", ").substring (0, 400)));
        }
        {   // ASSIGN TO KNOB: any engine value of a lane onto one of its 8 knobs - then the knob (automatable / modulatable) moves it
            GeProcessor q; fresh (q); q.laneAdd (fge::lanes::Hardcore); setP (q, "core_master", -12.f); q.laneSet (0, "hc_eq_low_db", 3.f);
            const bool ok1 = fge::lanepatch::assignQuick (q.apvts, 0, 0, "hc_eq_low_db", nullptr);
            const bool kept = std::abs (q.laneGet (0, "hc_eq_low_db") - 3.f) < 0.05f && fge::lanepatch::laneQuickTarget (q.apvts, 0, 0) == fge::lanes::idIndex ("hc_eq_low_db");
            const auto a0 = hitProc (q, hit, 0.4);
            setP (q, "ln1_q1", 1.f);                                                                 // the knob -> +12 dB
            const auto a1 = hitProc (q, hit, 0.4);
            const bool moves = rel (a1, a0) > -30.0 && std::abs (q.laneGet (0, "hc_eq_low_db") - 12.f) < 0.05f;
            check (ok1 && kept && moves, "LANES: ASSIGN TO KNOB puts any engine value on a lane knob (kept value, the knob moves the sound)",
                   String (rel (a1, a0), 1) + " dB" + (kept ? "" : " KEPT!") + (moves ? "" : " MOVE!"));
        }
        {   // + ADD LANE by role: every template adds a lane that plays (SAMPLES: nothing loaded = silent by design)
            StringArray dead;
            for (int t = 0; t < (int) fge::lanepatch::templates().size(); ++t)
            {
                if (fge::lanepatch::templates()[(size_t) t].type == fge::lanes::Samples) continue;
                GeProcessor q; fresh (q);
                const int k = q.laneAddTemplate (t);
                const auto o = hitProc (q, hit, 0.4);
                if (k < 0 || peak (o) < 0.01f || ! std::isfinite (peak (o))) dead.add (fge::lanepatch::templates()[(size_t) t].label);
            }
            check (dead.isEmpty(), "LANES: + ADD LANE - every role template adds a lane that plays", dead.joinIntoString (", "));
        }
        {   // LANE MODE = the old kick's controls: MACROS (IMPACT = the punch lanes, GRIT = every drive, PITCH), KICK END = NOTE, RANDOMIZE
            auto make = [&] (GeProcessor& q) { fresh (q); q.laneAdd (fge::lanes::ClassicPunch); q.laneAdd (fge::lanes::Sine); setP (q, "core_master", -12.f); };
            GeProcessor a0; make (a0); const auto base = hitProc (a0, hit, 0.4);
            GeProcessor a1; make (a1); setP (a1, "macro_grit", 1.f); const auto grit = hitProc (a1, hit, 0.4);
            GeProcessor a2; make (a2); setP (a2, "macro_impact", 1.f); const auto imp = hitProc (a2, hit, 0.4);
            GeProcessor a3; make (a3); setP (a3, "macro_pitch", 1.f); const auto pit = hitProc (a3, hit, 0.6);
            GeProcessor a4; make (a4); const auto cut = hitProc (a4, { { 0, MidiMessage::noteOn (1, 33, 1.f) }, { (int) (0.1 * 44100), MidiMessage::noteOff (1, 33) } }, 0.4);
            const bool macros = rel (grit, base) > -30.0 && rms (imp, 0, 2000) > rms (base, 0, 2000) * 1.2 && pitchAt (pit, 44100.0, 0.25, 0.1) > noteHz (33) * 1.8;
            const bool kickEnd = rms (cut, (int) (0.2 * 44100), 4000) < 0.05 * rms (base, (int) (0.2 * 44100), 4000);
            GeProcessor a5; make (a5); const auto r0 = a5.frame(); a5.randomizeSound();
            int movedR = 0; for (int i = P::ln1Type; i <= P::lg4Level; ++i) if (std::abs (a5.frame()[i] - r0[i]) > 1.0e-6f) ++movedR;
            check (macros && kickEnd && movedR > 3, "LANE MODE: MACROS (GRIT / IMPACT / PITCH), KICK END = NOTE and RANDOMIZE work on the lanes",
                   String (macros ? "" : "MACROS! ") + (kickEnd ? "" : "KICK END! ") + "randomize moved " + String (movedR));
        }
        {   // the EFFECT PAGES on a lane (owner 2026-11-30 "wszystko ma być responsywne z lanes"): DIST / FILTER / EQ / COMP placed at LANE 1 change lane 1 only
            auto base = [&] (GeProcessor& q) { fresh (q); q.laneAdd (fge::lanes::Hardcore); q.laneAdd (fge::lanes::Sine); setP (q, "core_master", -12.f); };
            GeProcessor q0; base (q0); const auto dry = hitProc (q0, hit, 0.4);
            String res; bool all = true;
            for (int which = 0; which < 4; ++which)
            {
                GeProcessor q; base (q);
                if (which == 0) { setP (q, "dist1_on", 1.f); setP (q, "dist1_location", (float) fge::dsp::dist::LocLane1); setP (q, "dist1_type", 4.f); setP (q, "dist1_drive", 0.9f); }
                if (which == 1) { setP (q, "flt1_on", 1.f); setP (q, "flt1_location", (float) fge::dsp::m06::LLane1); }
                if (which == 2) { setP (q, "eq1_on", 1.f); setP (q, "eq1_location", (float) fge::dsp::m06::LLane1); setP (q, "eq1_gain", 18.f); setP (q, "eq1_freq", 400.f); }
                if (which == 3) { setP (q, "cmp1_on", 1.f); setP (q, "cmp1_location", (float) fge::dsp::dyn::LLane1); setP (q, "cmp1_threshold", -40.f); setP (q, "cmp1_ratio", 20.f); }
                const auto wet = hitProc (q, hit, 0.4);
                const double r = rel (wet, dry);
                res << (which == 0 ? "DIST " : which == 1 ? "FILTER " : which == 2 ? "EQ " : "COMP ") << String (r, 1) << " ";
                all &= r > -30.0 && std::isfinite (peak (wet));
            }
            check (all, "LANES: the effect pages (DIST / FILTER / EQ / COMP) work on a lane (location LANE 1)", res + "dB");
        }
        {   // DRAWN lane envelopes: AMP replaces the ADSR (a gap in the middle), PITCH moves the lane's note (+12 st = 2x)
            GeProcessor q; fresh (q); q.laneAdd (fge::lanes::Sine); setP (q, "ln1_length", 300.f); setP (q, "core_master", -12.f);
            const auto plain = hitProc (q, hit, 0.4);
            q.laneSetEnv (0, 0, "4;0,1;0.3,1;0.31,0;1,0");                                   // full for 90 ms, then silent
            const auto gated = hitProc (q, hit, 0.4);
            const bool amp = rms (gated, (int) (0.15 * 44100), 4000) < 0.05 * rms (plain, (int) (0.15 * 44100), 4000) && rms (gated, 2000, 1500) > 0.5 * rms (plain, 2000, 1500);
            q.laneSetEnv (0, 0, {}); q.laneSetEnv (0, 1, "2;0,0.5;1,0.5");                    // +12 st over the lane
            const auto up = hitProc (q, hit, 0.4);
            const bool pit = std::abs (pitchAt (up, 44100.0, 0.1, 0.08) / noteHz (33) - 2.0) < 0.05;
            check (amp && pit, "LANES: DRAWN lane envelopes - AMP replaces the ADSR, PITCH moves the lane's note", String (amp ? "" : "AMP! ") + (pit ? "" : "PITCH! ") + String (pitchAt (up, 44100.0, 0.1, 0.08), 1) + " Hz");
        }
        {   // STICK TO (owner 2026-12-01): a stuck lane plays its NOTE whatever note plays the kick; OFF = it follows the note; its PITCH moves it;
            // a CLASSIC lane sticks too; DELETE / DUPLICATE take the STICK TO (and the FX rack) along
            GeProcessor q; fresh (q); q.laneAdd (fge::lanes::Sine); setP (q, "ln1_length", 300.f); setP (q, "core_master", -12.f);
            auto at = [&] (int note) { return pitchAt (hitProc (q, { { 0, MidiMessage::noteOn (1, note, 1.f) } }, 0.4), 44100.0, 0.1, 0.08); };
            const double free1 = at (33), free2 = at (38);
            setP (q, "ln1_stick", 1.f); setP (q, "ln1_stick_note", 36.f - 12.f);              // C2 = 65.4 Hz
            const double st1 = at (33), st2 = at (38);
            setP (q, "ln1_pitch", 12.f);
            const double stUp = at (38);
            setP (q, "ln1_pitch", 0.f);
            const bool follows = std::abs (free2 / free1 - std::exp2 (5.0 / 12.0)) < 0.03;
            const bool sticks = std::abs (st1 / noteHz (36) - 1.0) < 0.03 && std::abs (st2 / noteHz (36) - 1.0) < 0.03 && std::abs (stUp / noteHz (48) - 1.0) < 0.03;
            const int d = q.laneDuplicate (0);
            const bool dupOk = d == 1 && q.apvts.getRawParameterValue ("ln2_stick")->load() > 0.5f && (int) q.apvts.getRawParameterValue ("ln2_stick_note")->load() == 24;
            setP (q, "ln1_fx1_type", 6.f);
            q.laneRemove (0);
            const bool remOk = q.apvts.getRawParameterValue ("ln1_stick")->load() < 0.5f && q.apvts.getRawParameterValue ("ln1_fx1_type")->load() < 0.5f;
            check (follows && sticks && dupOk && remOk, "LANES: STICK TO - a stuck lane plays its NOTE whatever note plays, PITCH moves it, DUPLICATE / DELETE carry / clear it",
                   "free " + String (free1, 1) + " / " + String (free2, 1) + " Hz, stuck " + String (st1, 1) + " / " + String (st2, 1) + " (+12: " + String (stUp, 1) + ") Hz"
                   + (dupOk ? "" : " DUP!") + (remOk ? "" : " DELETE!"));
        }
        {   // OSC lane (owner 2026-12-04 "zwykly osc do lane, z niego wykrecic wszystko"): ends on the note after its drop, every lo_ control
            // moves the sound (on a patch where each one matters: SQUARE, FM, NOISE, 3 voices, SUB), the OSC templates play (FX rack set)
            GeProcessor q; fresh (q); q.laneAdd (fge::lanes::Osc); setP (q, "core_master", -12.f);
            const auto o = hitProc (q, hit, 0.5);
            const double fEnd = pitchAt (o, 44100.0, 0.25, 0.1), fStart = pitchAt (o, 44100.0, 0.004, 0.006);
            auto make = [&] (GeProcessor& a) { fresh (a); a.laneAdd (fge::lanes::Osc); setP (a, "core_master", -12.f);
                                               for (auto& [id, v] : std::initializer_list<std::pair<const char*, float>> { { "lo_wave", 1.f }, { "lo_fm", 0.5f }, { "lo_noise", 0.5f }, { "lo_voices", 1.f }, { "lo_sub", -6.f } })
                                                   a.laneSet (0, id, v); };
            StringArray dead;
            for (int i = 0; i < P::count; ++i)
            {
                const String id (def (i).id);
                if (! id.startsWith ("lo_")) continue;
                const float hiV = id == "lo_phase" ? 180.f : fge::lanes::rangeMax (i);
                GeProcessor a; make (a); a.laneSet (0, id, fge::lanes::rangeMin (i)); const auto lo = hitProc (a, hit, 0.4);
                GeProcessor b; make (b); b.laneSet (0, id, hiV); const auto hi = hitProc (b, hit, 0.4);
                if (! (rel (hi, lo) > -30.0) || ! std::isfinite (peak (hi)) || ! std::isfinite (peak (lo))) dead.add (id + " (" + String (rel (hi, lo), 1) + ")");
            }
            bool tpl = true; String tq;
            for (int t = 0; t < (int) fge::lanepatch::templates().size(); ++t)
            {
                if (fge::lanepatch::templates()[(size_t) t].type != fge::lanes::Osc) continue;
                GeProcessor a; fresh (a); setP (a, "core_master", -12.f);
                const int k = a.laneAddTemplate (t);
                const auto x = hitProc (a, hit, 0.4);
                if (k < 0 || peak (x) < 0.01f || ! std::isfinite (peak (x))) { tpl = false; tq << fge::lanepatch::templates()[(size_t) t].label << "; "; }
            }
            check (std::abs (fEnd - noteHz (33)) < 2.0 && fStart > 1.5 * noteHz (33) && dead.isEmpty() && tpl,
                   "LANES: OSC - drops onto the note, every lo_ control moves the sound, the OSC templates play",
                   String (fStart, 0) + " -> " + String (fEnd, 1) + " Hz" + (dead.isEmpty() ? "" : " dead: " + dead.joinIntoString (", ")) + (tpl ? "" : " silent: " + tq));
            // listening files (A/B): every OSC template + the HARDCORE lane it stands in for, 4 kicks at 150 BPM
            {
                const std::vector<std::pair<int, MidiMessage>> b4 { { 0, MidiMessage::noteOn (1, 33, 1.f) }, { (int) (0.4 * 44100), MidiMessage::noteOn (1, 33, 1.f) },
                                                                    { (int) (0.8 * 44100), MidiMessage::noteOn (1, 33, 1.f) }, { (int) (1.2 * 44100), MidiMessage::noteOn (1, 33, 1.f) } };
                int n = 0;
                for (int t = 0; t < (int) fge::lanepatch::templates().size(); ++t)
                {
                    const auto& tp = fge::lanepatch::templates()[(size_t) t];
                    if (tp.type != fge::lanes::Osc && tp.type != fge::lanes::Hardcore) continue;
                    GeProcessor a; fresh (a); setP (a, "core_master", -6.f); setP (a, "master_clip_drive", 0.f); a.laneAddTemplate (t);
                    writeWav (outDir.getChildFile ("lanes_osc_" + String (++n) + "_" + String (tp.label).retainCharacters ("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz -").replaceCharacter (' ', '_').substring (0, 40) + ".wav"), hitProc (a, b4, 1.6));
                }
            }
        }
        {   // REVERSE BASS lane (owner 2026-12-04: the RE4GE reverse bass in 4GE): one beat on the BPM grid - silent at the start of the beat
            // (DELAY 28 %), grows, quiet again before the next kick (GAP); the low end mono (width only above 350 Hz); the length follows the tempo;
            // the end of the note cuts it; every rb_ control changes the sound (min vs max)
            auto make = [&] (GeProcessor& q, float bpm) { fresh (q); q.laneAdd (fge::lanes::ReverseBass); setP (q, "core_master", -12.f); setP (q, "env_local_bpm", bpm); };
            const int S = 44100 / 1000;                                                               // samples per ms (44.1 -> 44)
            GeProcessor q; make (q, 150.f);
            const auto o = hitProc (q, hit, 0.45);
            const double early = rms (o, 5 * S, 70 * S), grow = rms (o, 130 * S, 40 * S), full = rms (o, 240 * S, 60 * S), gap = rms (o, 392 * S, 6 * S);
            const bool shape = early < 0.02 * full && grow < full && gap < 0.1 * full && full > 0.01;
            // the low end mono: the side (L - R) low-passed at ~100 Hz is tiny next to the mid; the side above is there (WIDTH)
            double sLo = 0, mLo = 0, sAll = 0, mAll = 0; float a1 = 0, a2 = 0, b1 = 0, b2 = 0; const float c = 1.f - std::exp (-6.2831853f * 100.f / 44100.f);
            for (int i = 200 * S; i < 380 * S; ++i)
            {
                const float m = 0.5f * (o.getSample (0, i) + o.getSample (1, i)), sd = 0.5f * (o.getSample (0, i) - o.getSample (1, i));
                a1 += c * (sd - a1); a2 += c * (a1 - a2); b1 += c * (m - b1); b2 += c * (b1 - b2);
                sLo += a2 * a2; mLo += b2 * b2; sAll += sd * sd; mAll += m * m;
            }
            const bool mono = sLo < 0.01 * mLo && sAll > 0.001 * mAll;
            GeProcessor q2; make (q2, 120.f);
            const auto o2 = hitProc (q2, hit, 0.55);
            const bool tempo = rms (o2, 420 * S, 40 * S) > 5.0 * rms (o, 405 * S, 40 * S);            // 120 BPM = a 500 ms beat: still playing at 420 ms
            // the END OF THE NOTE cuts it (owner 2026-12-04 "reverse nie ucina sie przy koncu dzwieku w piano rollu"), whatever KICK END is:
            // the same up to the note-off, silent one lane RELEASE (50 ms) after it
            bool noCut = true;
            for (float cut : { 0.f, 1.f })
            {
                GeProcessor q3; make (q3, 150.f); setP (q3, "core_note_cut", cut);
                const auto o3 = hitProc (q3, { { 0, MidiMessage::noteOn (1, 33, 1.f) }, { 200 * S, MidiMessage::noteOff (1, 33) } }, 0.45);
                const double before = rms (o3, 120 * S, 70 * S) / (rms (o, 120 * S, 70 * S) + 1.0e-12), after = rms (o3, 290 * S, 60 * S) / (rms (o, 290 * S, 60 * S) + 1.0e-12);
                noCut &= std::abs (before - 1.0) < 0.05 && after < 0.03;
                if (! noCut) printf ("   note end (KICK END %d): before %.3f after %.4f\n", (int) cut, before, after);
            }
            StringArray dead;
            for (int i = 0; i < P::count; ++i)
            {
                const String id (def (i).id);
                if (! id.startsWith ("rb_")) continue;
                GeProcessor a; make (a, 150.f); a.laneSet (0, id, fge::lanes::rangeMin (i)); const auto lo = hitProc (a, hit, 0.42);
                GeProcessor b; make (b, 150.f); b.laneSet (0, id, fge::lanes::rangeMax (i)); const auto hi = hitProc (b, hit, 0.42);
                if (! (rel (hi, lo) > -30.0) || ! std::isfinite (peak (hi)) || ! std::isfinite (peak (lo))) dead.add (id);
            }
            check (shape && mono && tempo && noCut && dead.isEmpty(), "LANES: REVERSE BASS - one beat on the tempo (silent start, swell, gap before the kick), mono low end, the END OF THE NOTE cuts it, every rb_ control moves the sound",
                   "early " + String (early / (full + 1e-12), 3) + " grow " + String (grow / (full + 1e-12), 2) + " gap " + String (gap / (full + 1e-12), 3) + " full " + String (full, 3)
                   + " side lo " + String (sLo / (mLo + 1e-12), 4) + " side " + String (sAll / (mAll + 1e-12), 3)
                   + (tempo ? "" : " TEMPO!") + (noCut ? "" : " CUT!") + (dead.isEmpty() ? "" : " dead: " + dead.joinIntoString (", ")));
            // a listening file: a HARDCORE kick + the reverse bass, 4 beats at 150 BPM
            // (the kick short under a reverse bass: ~180 ms, LESSONS "krótki kick (~170 ms) pod reverse bassem")
            const std::vector<std::pair<int, MidiMessage>> beats4 { { 0, MidiMessage::noteOn (1, 33, 1.f) }, { (int) (0.4 * 44100), MidiMessage::noteOn (1, 33, 1.f) },
                                                                    { (int) (0.8 * 44100), MidiMessage::noteOn (1, 33, 1.f) }, { (int) (1.2 * 44100), MidiMessage::noteOn (1, 33, 1.f) } };
            GeProcessor d; make (d, 150.f); d.laneAdd (fge::lanes::Hardcore); setP (d, "ln2_length", 160.f); setP (d, "ln2_release", 25.f);
            writeWav (outDir.getChildFile ("lanes_reverse_bass_150bpm.wav"), hitProc (d, beats4, 1.6));
            GeProcessor d2; make (d2, 150.f);
            writeWav (outDir.getChildFile ("lanes_reverse_bass_150bpm_solo.wav"), hitProc (d2, beats4, 1.6));
        }
        {   // the patch is saved: state round trip + undo of ADD
            GeProcessor q; fresh (q); q.laneAdd (fge::lanes::Hardcore); q.laneSet (0, "hc_eq_low_db", 5.f); q.laneAdd (fge::lanes::Sine); setP (q, "ln2_start", 33.f);
            MemoryBlock mb; q.getStateInformation (mb);
            GeProcessor r; r.setStateInformation (mb.getData(), (int) mb.getSize());
            const bool same = std::abs (r.laneGet (0, "hc_eq_low_db") - 5.f) < 1.0e-4f && (int) std::lround (r.apvts.getRawParameterValue ("ln2_type")->load()) == fge::lanes::Sine
                              && std::abs (r.apvts.getRawParameterValue ("ln2_start")->load() - 33.f) < 0.01f;
            q.undoManager()->undo();          // (the last step: ADD SINE)
            const bool undone = (int) std::lround (q.apvts.getRawParameterValue ("ln2_type")->load()) == fge::lanes::Empty;
            check (same && undone, "LANES: the patch is saved with the state (lanes + their values), ADD = one undo step", String (same ? "" : "STATE! ") + (undone ? "" : "UNDO!"));
        }
    }

    // ---------------------------------------------------------------- 14.1 a complete kick from synthesis only
    const auto kick = renderKick (base, G1, sr, 1.0);
    {
        const float pk = peak (kick);
        int last = kick.getNumSamples() - 1; while (last > 0 && std::abs (kick.getSample (0, last)) < 1.0e-3f) --last;
        const double lenMs = last * 1000.0 / sr;
        check (pk > 0.5f && pk < 1.4f && lenMs > 400.0 && lenMs < 460.0, "14.1 INIT = a complete kick from synthesis (no sample)",
               "peak " + String (pk, 2) + ", " + String (lenMs, 0) + " ms");
        writeWav (outDir.getChildFile ("00_INIT.wav"), kick);
    }
    // ---------------------------------------------------------------- 14.2 the four parts are independent (full = sum of the solos)
    {
        AudioBuffer<float> sum (2, kick.getNumSamples()); sum.clear();
        String e;
        bool each = true;
        for (int p = 0; p < 4; ++p)
        {
            auto s = renderKick (base, G1, sr, 1.0, p);
            each &= rms (s) > 1.0e-3;
            e << String (Decibels::gainToDecibels ((float) rms (s)), 1) << " ";
            for (int ch = 0; ch < 2; ++ch) sum.addFrom (ch, 0, s, ch, 0, s.getNumSamples());
        }
        const double d = diff (sum, kick) / jmax (1.0e-9, rms (kick));
        check (each && d < 1.0e-3, "14.2 PUNCH / BODY / TAIL / SUB each sound alone, full = their sum", "rms dB " + e + " rel diff " + String (d, 6));
    }
    // ---------------------------------------------------------------- 14.3 SOLO / MUTE per part
    {
        bool good = true; String e;
        const int mute[4] { P::mixPunchMute, P::mixBodyMute, P::mixTailMute, P::mixSubMute };
        const int solo[4] { P::mixPunchSolo, P::mixBodySolo, P::mixTailSolo, P::mixSubSolo };
        for (int p = 0; p < 4; ++p)
        {
            ParamFrame m = base; m[mute[p]] = 1.f;
            auto muted = renderKick (m, G1, sr, 1.0);
            auto alone = renderKick (base, G1, sr, 1.0, p);
            AudioBuffer<float> rest (kick); for (int ch = 0; ch < 2; ++ch) rest.addFrom (ch, 0, alone, ch, 0, alone.getNumSamples(), -1.f);
            const double dm = diff (muted, rest) / jmax (1.0e-9, rms (kick));
            ParamFrame s = base; s[solo[p]] = 1.f;
            const double ds = diff (renderKick (s, G1, sr, 1.0), alone) / jmax (1.0e-9, rms (alone));
            good &= dm < 1.0e-3 && ds < 1.0e-3;
            e << String (dm, 5) << "/" << String (ds, 5) << " ";
        }
        ParamFrame all = base; for (int p = 0; p < 4; ++p) all[mute[p]] = 1.f;
        good &= peak (renderKick (all, G1, sr, 0.5)) < 1.0e-6f;
        check (good, "14.3 MUTE removes exactly that part, SOLO plays only it, all muted = silence", e);
    }
    // ---------------------------------------------------------------- 14.4 LENGTH does not stretch the PUNCH
    {
        ParamFrame a = base, b = base; a[P::coreLength] = 250.f; b[P::coreLength] = 1500.f;
        const double dp = diff (renderKick (a, G1, sr, 2.0, 0), renderKick (b, G1, sr, 2.0, 0));
        auto ta = renderKick (a, G1, sr, 2.0, 2), tb = renderKick (b, G1, sr, 2.0, 2);
        auto end = [] (const AudioBuffer<float>& x) { int l = x.getNumSamples() - 1; while (l > 0 && std::abs (x.getSample (0, l)) < 1.0e-3f) --l; return l * 1000.0 / sr; };
        ParamFrame off = b; off[P::coreAutoLen] = 0.f;
        const double tOff = end (renderKick (off, G1, sr, 2.0, 2));
        check (dp < 1.0e-6 && end (tb) > 3.0 * end (ta) && std::abs (tOff - 420.0) < 15.0,
               "14.4 LENGTH: punch untouched, tail follows (AUTO), AUTO OFF keeps own length",
               "punch diff " + String (dp, 8) + ", tail " + String (end (ta), 0) + " -> " + String (end (tb), 0) + " ms, AUTO OFF " + String (tOff, 0) + " ms");
    }
    // ---------------------------------------------------------------- 14.5 every part has a working envelope
    {
        bool good = true; String e;
        const int dec[4] { P::punchDecay, P::bodyDecay, P::tailDecay, P::subDecay };
        const int att[4] { P::punchAttack, P::bodyAttack, P::tailAttack, P::subAttack };
        for (int p = 0; p < 4; ++p)
        {
            ParamFrame s = base, l = base;
            s[P::punchSustain] = s[P::bodySustain] = s[P::tailSustain] = s[P::subSustain] = 0.05f;
            s[P::punchLen] = 150.f; s[P::coreAutoLen] = 0.f; s[P::coreLength] = 2000.f;
            l = s;
            s[dec[p]] = def (dec[p]).min + 4.f; l[dec[p]] = def (dec[p]).max * 0.3f;
            auto xs = renderKick (s, G1, sr, 1.0, p), xl = renderKick (l, G1, sr, 1.0, p);
            const int w = (int) ((p == 0 ? 0.012 : 0.06) * sr);
            const double rS = rms (xs, w, w), rL = rms (xl, w, w);
            ParamFrame a = base; a[att[p]] = def (att[p]).max; a[P::punchLen] = 150.f;
            auto xa = renderKick (a, G1, sr, 1.0, p), x0 = renderKick (base, G1, sr, 1.0, p);
            const int w2 = (int) (0.0015 * sr);
            const double aSlow = rms (xa, 0, w2), aFast = rms (x0, 0, w2);
            good &= rL > rS * 1.5 && aFast > aSlow * 1.5;
            e << String (rL / jmax (1.0e-9, rS), 1) << "x/" << String (aFast / jmax (1.0e-9, aSlow), 1) << "x ";
        }
        check (good, "14.5 DECAY and ATTACK change every part's envelope", e);
    }

    // ---------------------------------------------------------------- 14.6 the pitch engine really moves the pitch (and lands on the note)
    {
        ParamFrame f = base; f[P::tailChar] = 0.f; f[P::tailDrive] = 0.f; f[P::tailTone] = 20000.f; f[P::tailReso] = 0.f;
        f[P::coreLength] = 900.f; f[P::peTime] = 120.f;
        auto x = renderKick (f, G1, sr, 1.2, 2);
        const double early = pitchAt (x, sr, 0.004, 0.012), late = pitchAt (x, sr, 0.45, 0.12);
        auto xa = renderKick (f, 33, sr, 1.2, 2);
        const double lateA = pitchAt (xa, sr, 0.45, 0.12);
        ParamFrame st = f; st[P::peMode] = 5.f;
        const double stable = pitchAt (renderKick (st, G1, sr, 1.2, 2), sr, 0.004, 0.03);
        ParamFrame rise = f; rise[P::peMode] = 4.f; rise[P::peStart] = 98.f; rise[P::peTime] = 300.f;
        auto xr = renderKick (rise, G1, sr, 1.2, 2);
        const double r0 = pitchAt (xr, sr, 0.01, 0.06), r1 = pitchAt (xr, sr, 0.45, 0.1);
        check (early > 120.0 && std::abs (late - noteHz (G1)) < 1.0 && std::abs (lateA - noteHz (33)) < 1.2 && std::abs (stable - noteHz (G1)) < 1.5 && r1 > r0 * 1.6,
               "14.6 PITCH: drops START -> note (G1 / A1), STABLE stays, RISE rises",
               String (early, 0) + " -> " + String (late, 1) + " Hz (G1 " + String (noteHz (G1), 1) + "), A1 " + String (lateA, 1)
               + ", stable " + String (stable, 1) + ", rise " + String (r0, 0) + " -> " + String (r1, 0));
        // the modes are different curves
        String e; bool differ = true;
        std::vector<AudioBuffer<float>> m;
        for (int i = 0; i < 6; ++i) { ParamFrame q = f; q[P::peMode] = (float) i; m.push_back (renderKick (q, G1, sr, 0.5, 2)); }
        for (int i = 0; i < 6; ++i) for (int j = i + 1; j < 6; ++j) { const double d = diff (m[(size_t) i], m[(size_t) j]); differ &= d > 1.0e-3; }
        check (differ, "14.6 the 6 pitch modes are 6 different movements");
        // tracking off: fixed Hz, the note does not matter
        ParamFrame fx = f; fx[P::coreKeyTrack] = 0.f; fx[P::peEnd] = 55.f;
        const double fixedLate = pitchAt (renderKick (fx, 40, sr, 1.2, 2), sr, 0.45, 0.12);
        check (std::abs (fixedLate - 55.0) < 1.2, "PITCH TRACKING off = END PITCH in Hz on any note", String (fixedLate, 1) + " Hz");
        // the sub sits on the note
        const double subP = pitchAt (renderKick (base, 33, sr, 1.0, 3), sr, 0.1, 0.12);
        check (std::abs (subP - noteHz (33)) < 1.0, "SUB on the played note (tracking)", String (subP, 1) + " Hz");
    }
    // ---------------------------------------------------------------- tail CHARACTER: 7 different algorithms
    {
        std::vector<std::vector<double>> prof;
        for (int c = 0; c < 7; ++c)
        {
            ParamFrame f = base; f[P::tailChar] = (float) c; f[P::tailDrive] = 0.7f;
            auto x = renderKick (f, G1, sr, 0.5, 2);
            // harmonic profile 1..12 at 0.15-0.35 s (Goertzel on the note)
            std::vector<double> h;
            const int a = (int) (0.15 * sr), n = (int) (0.2 * sr);
            for (int k = 1; k <= 12; ++k)
            {
                const double w = 2.0 * MathConstants<double>::pi * noteHz (G1) * k / sr;
                double re = 0, im = 0;
                for (int i = 0; i < n; ++i) { re += x.getSample (0, a + i) * std::cos (w * i); im += x.getSample (0, a + i) * std::sin (w * i); }
                h.push_back (10.0 * std::log10 (re * re + im * im + 1.0e-12));
            }
            const double h0 = h[0];
            for (auto& v : h) v -= h0;
            prof.push_back (h);
        }
        double minD = 1e9; String pair;
        for (size_t i = 0; i < prof.size(); ++i) for (size_t j = i + 1; j < prof.size(); ++j)
        {
            double d = 0; for (size_t k = 1; k < 12; ++k) d += std::abs (prof[i][k] - prof[j][k]);
            if (d / 11.0 < minD) { minD = d / 11.0; pair = Choices::tailCharacters()[(int) i] + "/" + Choices::tailCharacters()[(int) j]; }
        }
        check (minD > 1.5, "TAIL CHARACTER: 7 modes have 7 different harmonic profiles", "closest " + pair + " " + String (minD, 1) + " dB / harmonic");
    }
    // ---------------------------------------------------------------- 14.7 MIDI Note On triggers, Note Off does not cut (KICK END = LENGTH; NOTE is the default since 2026-11-15)
    {
        GeProcessor p;
        p.apvts.getParameter ("core_note_cut")->setValueNotifyingHost (0.f);
        auto silent = hitProc (p, {}, 0.3);
        auto hit = hitProc (p, { { 100, MidiMessage::noteOn (1, G1, 1.f) } }, 0.6);
        auto off = hitProc (p, { { 100, MidiMessage::noteOn (1, G1, 1.f) }, { 2300, MidiMessage::noteOff (1, G1) } }, 0.6);
        check (peak (silent) == 0.f && peak (hit) > 0.2f && diff (hit, off) < 1.0e-7, "14.7 Note On plays the kick, Note Off never cuts it (KICK END = LENGTH)",
               "peak " + String (peak (hit), 2) + ", off diff " + String (diff (hit, off), 9));
        // velocity sensitivity
        setP (p, "core_velocity", 1.f);
        auto soft = hitProc (p, { { 0, MidiMessage::noteOn (1, G1, 0.5f) } }, 0.4);
        auto hard = hitProc (p, { { 0, MidiMessage::noteOn (1, G1, 1.f) } }, 0.4);
        check (std::abs (peak (soft) / peak (hard) - 0.5f) < 0.05f, "VELOCITY sensitivity scales the kick", String (peak (soft) / peak (hard), 3));
    }
    // ---------------------------------------------------------------- 14.8 overlapping triggers: CHOKE and POLY, no errors, no runaway
    {
        GeProcessor p;
        std::vector<std::pair<int, MidiMessage>> ev;
        for (int i = 0; i < 12; ++i) ev.push_back ({ i * 1500 + (i % 3) * 7, MidiMessage::noteOn (1, G1 + (i % 3) * 2, 1.f) });
        auto choke = hitProc (p, ev, 1.2);
        setP (p, "core_voice_mode", 1.f);
        auto poly = hitProc (p, ev, 1.2);
        bool finite = true;
        for (auto* b : { &choke, &poly }) for (int ch = 0; ch < 2; ++ch) for (int i = 0; i < b->getNumSamples(); ++i) finite &= std::isfinite (b->getSample (ch, i));
        // the choke fade is smooth: no sample jump bigger than the kick's own steepest slope x 1.5
        double maxStep = 0, maxStepSingle = 0;
        for (int i = 1; i < choke.getNumSamples(); ++i) maxStep = jmax (maxStep, (double) std::abs (choke.getSample (0, i) - choke.getSample (0, i - 1)));
        for (int i = 1; i < kick.getNumSamples(); ++i) maxStepSingle = jmax (maxStepSingle, (double) std::abs (kick.getSample (0, i) - kick.getSample (0, i - 1)));
        check (finite && peak (choke) < 3.f && peak (poly) < 8.f && peak (poly) > peak (choke) * 1.05f && maxStep < maxStepSingle * 1.6,
               "14.8 12 fast overlapping kicks: CHOKE / POLY stable, choke without jumps",
               "peaks " + String (peak (choke), 2) + " / " + String (peak (poly), 2) + ", step " + String (maxStep / maxStepSingle, 2) + "x");
    }
    // ---------------------------------------------------------------- 14.9 sample rates
    {
        String e; bool good = true;
        double ref = 0; float refPk = 0.f;
        for (double rate : { 44100.0, 48000.0, 88200.0, 96000.0 })
        {
            ParamFrame f = base;
            auto x = renderKick (f, G1, rate, 0.8);
            const double pl = pitchAt (renderKick (f, G1, rate, 0.8, 2), rate, 0.25, 0.1);
            const float pk = peak (x);
            if (ref == 0) { ref = pl; refPk = pk; }
            good &= std::abs (pl - ref) < 0.5 && std::abs (Decibels::gainToDecibels (pk / refPk)) < 0.6f;
            e << String (rate / 1000.0, 1) << "k: " << String (pl, 1) << " Hz " << String (Decibels::gainToDecibels (pk), 1) << " dB  ";
        }
        check (good, "14.9 44.1 / 48 / 88.2 / 96 kHz: same pitch, same level", e);
    }
    // ---------------------------------------------------------------- 14.10 no clicks: start, end of the kick, end of each part
    {
        // the slope right at the very end (last 3 ms before silence) must be tiny vs the peak
        int last = kick.getNumSamples() - 1; while (last > 0 && std::abs (kick.getSample (0, last)) < 1.0e-5f) --last;
        double endStep = 0;
        for (int i = last - (int) (0.003 * sr); i <= last; ++i) endStep = jmax (endStep, (double) std::abs (kick.getSample (0, i)));
        double startJump = std::abs (kick.getSample (0, 0)) + std::abs (kick.getSample (1, 0));
        // short parts with abrupt settings: attack 0, release 0
        ParamFrame f = base; f[P::punchRelease] = 0.f; f[P::bodyRelease] = 0.f; f[P::tailRelease] = 0.f; f[P::subRelease] = 0.f;
        f[P::punchAttack] = 0.f; f[P::tailAttack] = 0.f; f[P::coreAutoLen] = 0.f;
        auto x = renderKick (f, G1, sr, 1.0);
        // energy above 8 kHz in a 5 ms window around each part's end vs the same window 20 ms earlier
        bool good = true; String e;
        for (int p = 0; p < 4; ++p)
        {
            const float endMs = p == 0 ? f[P::punchLen] : p == 1 ? f[P::bodyLen] : p == 2 ? f[P::tailLen] : f[P::subLen];
            auto s = renderKick (f, G1, sr, 1.0, p);
            const int at = (int) (endMs * 0.001 * sr);
            // 4th-order high-pass at 3 kHz: what a click adds
            doomsday::dsp::Svf h1, h2;
            const auto c3 = doomsday::dsp::svfCoefs (3000.f, 1.414f, sr);
            double hfEnd = 0, hfBefore = 0;
            for (int i = 0; i < at + 400 && i < s.getNumSamples(); ++i)
            {
                const float y = h2.hp (h1.hp (s.getSample (0, i), c3), c3);
                if (i > at - 200) hfEnd = jmax (hfEnd, (double) std::abs (y));
                else if (i > at - 1400 && i < at - 600) hfBefore = jmax (hfBefore, (double) std::abs (y));
            }
            // a click = more highs at the end than the part had just before (or, for a clean part, highs at all)
            const double rel = hfEnd / jmax (1.0e-9, (double) peak (s));
            good &= hfEnd < hfBefore * 1.2 + 0.003 * peak (s);
            e << String (Decibels::gainToDecibels ((float) rel), 0) << " dB ";
        }
        check (endStep < 0.01 * peak (kick) && startJump < 0.05 && good, "14.10 no clicks at the start, the end, the end of each part (release 0)",
               "end " + String (endStep, 5) + ", start " + String (startJump, 4) + ", part ends " + e);
    }
    // ---------------------------------------------------------------- 14.11 every visible parameter changes the sound
    {
        StringArray dead;
        int tested = 0;
        const bool quick = std::getenv ("FGE_QUICK") != nullptr;          // (developer runs: skip this long check)
        const StringArray only = StringArray::fromTokens (String (std::getenv ("FGE_ONLY") != nullptr ? std::getenv ("FGE_ONLY") : ""), ",", "");   // (developer runs: these prefixes only)
        for (int id = quick ? P::count : 0; id < P::count; ++id)
        {
            const auto& d = def (id);
            if (! only.isEmpty() && [&] { for (auto& o : only) if (String (d.id).startsWith (o)) return false; return true; }()) continue;
            ParamFrame a = base, b = base;
            // context: parameters that only work in a mode get that mode (the GUI greys them out otherwise)
            if (id == P::tailPw) { a[P::tailSrc] = b[P::tailSrc] = 4.f; }
            if (id == P::subPitch) { a[P::coreKeyTrack] = b[P::coreKeyTrack] = 0.f; }
            if (id == P::bodyReso || id == P::tailReso) { a[id - 1] = b[id - 1] = 1500.f; }
            if (id == P::bodyMix || id == P::punchMix) { a[id - 1] = b[id - 1] = 0.8f; }
            if (id == P::tailMix) { a[P::tailDrive] = b[P::tailDrive] = 0.8f; }
            if (id == P::corePhaseRst) { /* needs two kicks: checked below */ continue; }
            bool retired = false;
            // RETIRED by the ZAAG ENGINE (owner's tutorial 2026-11-15): kept for old projects, not on any page, no sound (ZAAG_ENGINE.md)
            for (auto* r : { "zg_saw", "zg_sawb_oct", "zg_sawb_detune", "zg_s2_low", "zg_s2_low_mid", "zg_s2_mid", "zg_s2_hi_mid", "zg_bits", "zg_fold", "zg_tone", "zg_focus",
                             "cn_density", "cn_source", "cn_pitch", "zg_flt_type", "zg_flt_start", "zg_flt_end", "zg_flt_time", "zg_flt_curve", "zg_flt_reso", "zg_flt_lfo", "zg_flt_lfo_rate" })
                if (String (d.id) == r) { retired = true; break; }
            if (retired) continue;
            if (id == P::coreVoice || id == P::coreVelocity) continue;                 // MIDI behaviour, checked above
            if (id == P::coreAutoLen) { a[P::coreLength] = b[P::coreLength] = 1200.f; }
            if (id == P::peEnd || id == P::subPitch) { a[P::coreKeyTrack] = b[P::coreKeyTrack] = 0.f; }
            // module 02 contexts: an envelope slot's settings work when the slot is ON; FOLLOW settings when the link is FOLLOW;
            // the sub's own pitch envelope when it has a DEPTH; SYNC / LOCAL BPM with the global SYNC on (tempo != 150)
            const String sid (d.id);
            auto slotBase = [&] (const String& pre) { for (int k = 0; k < P::count; ++k) if (String (def (k).id) == pre + "_on") return k; return -1; };
            for (auto* pre : { "punch_filter_env", "body_filter_env", "tail_filter_env", "punch_drive_env", "body_drive_env", "tail_drive_env",
                               "sub_drive_env", "body_reso_env", "tail_reso_env" })
                if (sid.startsWith (pre) && ! sid.endsWith ("_on")) { const int on = slotBase (pre); a[on] = b[on] = 1.f; a[on + 1] = b[on + 1] = 0.f;
                                                                        if (sid.contains ("filter")) { a[id - 0] = a[id]; } }
            if (sid.contains ("drive_env")) { a[P::tailChar] = b[P::tailChar] = 1.f; a[P::punchDrive] = b[P::punchDrive] = a[P::bodyDrive] = b[P::bodyDrive] = a[P::tailDrive] = b[P::tailDrive] = a[P::subDrive] = b[P::subDrive] = 0.3f; }
            if (sid.contains ("filter_env") || sid.contains ("reso_env")) { a[P::punchTone] = b[P::punchTone] = a[P::bodyTone] = b[P::bodyTone] = a[P::tailTone] = b[P::tailTone] = 2000.f; a[P::bodyReso] = b[P::bodyReso] = a[P::tailReso] = b[P::tailReso] = 0.4f;
                                                                            a[P::bodySrc] = b[P::bodySrc] = 2.f; a[P::bodyLevel] = b[P::bodyLevel] = 0.f; }
            if (sid.endsWith ("_env_mode") && ! sid.contains ("amp")) {}                       // DRAWN vs ADSR differ with the default shapes
            if (sid.endsWith ("_follow_depth") || sid.endsWith ("_follow_offset") || sid.endsWith ("_follow_time") || sid.endsWith ("_link_source"))
            {
                const String part = sid.upToFirstOccurrenceOf ("_", false, false);
                const int lk = idOf (part + "_link");
                a[lk] = b[lk] = 1.f;                                                                 // FOLLOW
                const int srcId = idOf (part + "_link_source");
                if (! sid.endsWith ("_link_source")) a[srcId] = b[srcId] = part == "tail" ? 0.f : 2.f;
                a[P::subPDepth] = b[P::subPDepth] = -12.f;                                            // the sub moves too (a source with a movement)
            }
            // LANES (LANES_REWORK.md): a slot's knobs work in LANES mode on a lane (HARDCORE: a rich sound - every filter / knob is heard);
            // SOLO with a second lane; the lane types' own values (ls_ / lz_) live in the lane's stored values (LANES tests), not in the frame
            if (sid.startsWith ("ls_") || sid.startsWith ("lz_")) continue;
            if (sid.startsWith ("ln") && sid.substring (2, 3).containsOnly ("0123456789"))
            {
                const String pre = sid.upToFirstOccurrenceOf ("_", true, false);
                a[P::lanesOn] = b[P::lanesOn] = 1.f;
                if (! sid.endsWith ("_type")) { a[idOf (pre + "type")] = b[idOf (pre + "type")] = (float) fge::lanes::Hardcore; }
                if (sid.endsWith ("_solo")) { const String other = pre == "ln1_" ? "ln2_" : "ln1_"; a[idOf (other + "type")] = b[idOf (other + "type")] = (float) fge::lanes::Sine; }
                if (sid.endsWith ("_sustain")) { a[idOf (pre + "decay")] = b[idOf (pre + "decay")] = 20.f; }
                if (sid.endsWith ("_decay")) { a[idOf (pre + "sustain")] = b[idOf (pre + "sustain")] = 0.2f; }
                if (sid.endsWith ("_release")) { a[idOf (pre + "length")] = b[idOf (pre + "length")] = 80.f; }
                if (sid.endsWith ("_q3")) { a[idOf (pre + "q2")] = b[idOf (pre + "q2")] = 0.6f; }      // (HARDCORE: PITCH TIME needs a DROP)
                if (sid.endsWith ("_q8")) { a[idOf (pre + "q7")] = b[idOf (pre + "q7")] = 0.5f; }      // (CZ ROOM needs the PRE NOISE it sends)
            }
            if (sid.startsWith ("lg") && sid.substring (2, 3).containsOnly ("0123456789"))
            {
                a[P::lanesOn] = b[P::lanesOn] = 1.f; a[P::ln1Type] = b[P::ln1Type] = (float) fge::lanes::Hardcore;
                a[P::ln1Group] = b[P::ln1Group] = (float) sid.substring (2, 3).getIntValue();
                if (! sid.endsWith ("_drive")) { a[idOf (sid.upToFirstOccurrenceOf ("_", true, false) + "drive")] = b[idOf (sid.upToFirstOccurrenceOf ("_", true, false) + "drive")] = 6.f; }
            }
            if (sid == "tail_link") { a[P::tailLinkSrc] = b[P::tailLinkSrc] = 0.f; }
            if (sid.startsWith ("sub_penv") || sid == "sub_link") { a[P::subPDepth] = b[P::subPDepth] = -12.f; if (sid == "sub_penv_depth") { a[id] = 0.f; } }
            if (sid == "sub_link") { a[P::subLinkSrc] = b[P::subLinkSrc] = 1.f; }
            if (sid.endsWith ("_sync") || sid == "env_local_bpm")
            {
                a[P::envSync] = b[P::envSync] = 1.f; a[P::envLocalBpm] = b[P::envLocalBpm] = 100.f;
                if (sid.endsWith ("_sync") && sid != "env_sync") { const String pre = sid.dropLastCharacters (5); const int on = idOf (pre + "_on"); if (on >= 0) a[on] = b[on] = 1.f; }
                if (sid == "env_sync") { for (auto* q : { "tail_amp_env_sync" }) a[idOf (q)] = b[idOf (q)] = 1.f; }
                if (sid == "env_local_bpm") { a[idOf ("tail_amp_env_sync")] = b[idOf ("tail_amp_env_sync")] = 1.f; }
            }
            if (sid.startsWith ("tail_st2_") && sid != "tail_st2_type") { a[P::tailSt2Type] = b[P::tailSt2Type] = 3.f; }
            if (sid == "tail_mid_hz" || sid == "tail_mid_q") { a[P::tailMidGain] = b[P::tailMidGain] = 9.f; }
            if (sid == "tail_hold_level") { a[P::tailPOffset] = b[P::tailPOffset] = 100.f; a[id] = -12.f; }
            if (sid == "master_clip_soft") { a[P::clipDrive] = b[P::clipDrive] = 12.f; }
            // module 03 contexts: the oscillator is ON (routed to the tail by default) and in the mode the control belongs to
            if (sid.startsWith ("osc") || sid.startsWith ("fm_"))
            {
                auto set2 = [&] (const String& pid, float v) { const int k = idOf (pid); if (k >= 0 && k != id) { a[k] = v; b[k] = v; } };
                const String n = sid.substring (3, 4);          // osc N / FM modulator N
                const String o = "osc" + n + "_";
                const String other = "osc" + String (n == "1" ? 2 : 1) + "_";
                set2 (o + "on", 1.f);
                const String k = sid.fromFirstOccurrenceOf ("_", false, false);
                if (k == "noise") set2 (o + "wave", 5.f);
                if (k == "solo") set2 (other + "on", 1.f);
                if (k == "freq") set2 (o + "track", 4.f);
                if (k == "pw") set2 (o + "wave", 4.f);
                if (k == "phase_random") set2 (o + "phase_mode", 1.f);
                if (k == "phase_source") { set2 (o + "phase_mode", 3.f); set2 ("osc2_on", 1.f); set2 ("osc2_phase", 90.f); set2 ("osc3_on", 1.f); set2 ("osc3_phase", 200.f); }
                if (k == "detune" || k == "spread" || k == "blend" || k == "unison_mode" || k == "unison_phase" || k == "seed") set2 (o + "unison", 5.f);
                if (k == "fm_env") set2 (o + "fm_feedback", 0.6f);
                if (k == "mod_decay") { set2 (o + "fm_feedback", 0.6f); set2 (o + "fm_env", 1.f); }
                if (k.startsWith ("ring_") && k != "ring_source") set2 (o + "ring_source", 5.f);
                if (k == "ring_source") set2 (other + "on", 1.f);
                if (k.startsWith ("sync_")) { set2 (other + "on", 1.f); set2 (other + "wave", 0.f); if (k != "sync_source") set2 (o + "sync_source", (float) (n == "1" ? 2 : 1)); }
                if (k.startsWith ("wt_")) { set2 (o + "wave", 7.f); if (k == "wt_start" || k == "wt_end" || k == "wt_scan") set2 (o + "wt_mode", 1.f);
                                            if (k == "wt_morph") set2 (o + "wt_position", 0.4f); }
                if (k.startsWith ("h_")) set2 (o + "wave", 8.f);
                if (sid.startsWith ("fm_")) { const String c = "osc" + sid.substring (8, 9) + "_"; set2 (c + "on", 1.f); set2 (o + "to_tail", -60.f); set2 (o + "wave", 0.f); }
                a[P::tailChar] = b[P::tailChar] = 0.f;                              // clean tail: the oscillator itself is heard
            }
            // module 04 contexts
            {
                auto set2 = [&] (const String& pid, float v) { const int k = idOf (pid); if (k >= 0 && k != id) { a[k] = v; b[k] = v; } };
                if (sid.startsWith ("noise"))
                {
                    const String o = sid.substring (0, 7);                          // "noiseA_" / "noiseB_"
                    const String k = sid.substring (7);
                    set2 (o + "on", 1.f);
                    if (k.startsWith ("res_") || k == "metal") set2 (o + "type", 5.f);
                    if (k == "bits" || k == "sr_reduce" || k == "quant") set2 (o + "type", 6.f);
                    if (k == "resonance" || k == "mod_cutoff" || k == "mod_resonance") set2 (o + "cutoff", 2000.f);
                    if (k == "mix") set2 (o + "drive", 0.8f);
                    if (k.startsWith ("mod_")) { set2 (o + "mod_on", 1.f); if (k == "mod_on" || k == "mod_mode" || k == "mod_attack" || k == "mod_decay") set2 (o + "mod_level", 1.f); }
                    if (k == "track") continue;                                      // tracking is identity at G1: checked on another note below
                }
                if (sid.startsWith ("tr_") || sid.startsWith ("shaper_"))
                {
                    set2 ("tr_on", 1.f);
                    if (sid == "tr_sync") set2 ("tail_penv_offset", 60.f);
                    if (sid == "tr_attack_time" || sid == "tr_decay_time") set2 ("tr_attack_level", 12.f);
                    if (sid.startsWith ("shaper_")) { set2 ("shaper_on", 1.f); if (sid != "shaper_attack") set2 ("shaper_attack", 0.8f); }
                }
                if (sid.startsWith ("layer") && sid != "layer_solo_mode")
                {
                    const String o = sid.upToFirstOccurrenceOf ("_", true, false);  // "layerN_"
                    const String k = sid.fromFirstOccurrenceOf ("_", false, false);
                    const String other = o == "layer1_" ? "layer2_" : "layer1_";
                    set2 (o + "on", 1.f);
                    if (k == "filter_type" || k == "cutoff" || k == "resonance") set2 (o + "filter_on", 1.f);
                    if (k == "sustain" || k == "release") set2 (o + "env_mode", 0.f);
                    if (k == "solo") set2 (other + "on", 1.f);
                    if (k.startsWith ("send_")) set2 (o + "route_mode", 1.f);
                    if (k == "send_pre") { set2 (o + "send_texture", 0.f); }
                    if (k.startsWith ("link_"))
                    {
                        if (k != "link_source") set2 (o + "link_source", (float) (o == "layer1_" ? 2 : 1));
                        else set2 (o + "link_level", 1.f);
                        set2 (other + "level", -20.f); set2 (other + "pitch", 12.f); set2 (other + "length", 100.f); set2 (other + "env_mode", 0.f);
                    }
                }
                if (sid.startsWith ("group_"))
                {
                    const String g = sid.fromFirstOccurrenceOf ("_", false, false).upToFirstOccurrenceOf ("_", false, false);
                    const int gi = Choices::layerGroups().indexOf (g.toUpperCase());
                    set2 ("layer1_on", 1.f); set2 ("layer1_group", (float) gi);
                    if (sid.endsWith ("_width")) set2 ("layer1_width", 0.8f);
                    if (sid.endsWith ("_solo")) { set2 ("layer2_on", 1.f); set2 ("layer2_group", (float) (gi == 4 ? 5 : 4)); }
                }
                if (sid == "bus_texture_level") set2 ("layer1_on", 1.f);
                if (sid == "bus_custom_level") { set2 ("layer1_on", 1.f); set2 ("layer1_group", 5.f); }
                if (sid == "layer_solo_mode") { set2 ("layer1_on", 1.f); set2 ("layer1_solo", 1.f); set2 ("layer1_filter_on", 1.f); set2 ("layer1_drive", 0.6f); }
            }
            // module 05 contexts: the stage is ON (GLOBAL, drive up) and set to the type / mode the control belongs to
            {
                auto set2 = [&] (const String& pid, float v) { const int k = idOf (pid); if (k >= 0 && k != id) { a[k] = v; b[k] = v; } };
                if (sid.startsWith ("dist") && ! sid.startsWith ("dist_"))
                {
                    const String o = sid.upToFirstOccurrenceOf ("_", true, false);      // "distN_"
                    const String k = sid.fromFirstOccurrenceOf ("_", false, false);
                    const String other = o == "dist1_" ? "dist2_" : "dist1_";
                    set2 (o + "on", 1.f); set2 (o + "drive", 0.7f);
                    auto type = [&] (int t) { set2 (o + "type", (float) t); };
                    if (k == "ceiling") type (1);
                    if (k == "even" || k == "odd") type (2);
                    if (k == "fold_stages") { type (4); set2 (o + "drive", 1.f); set2 (o + "shape", 1.f); }
                    if (k == "bits" || k == "sr_reduce" || k == "dither") { type (5); if (k == "dither") set2 (o + "bits", 4.f); }
                    if (k == "rect_mode") type (6);
                    if (k == "neg_drive" || k == "neg_threshold") type (7);
                    if (k == "curve_interp") type (10);
                    if (k == "morph_type") set2 (o + "morph", 0.5f);
                    if (k == "path") { set2 (other + "on", 1.f); set2 (other + "type", 4.f); set2 (other + "drive", 0.8f); set2 (other + "path", 2.f); }   // the other in PARALLEL B
                    if (k == "order") { type (1); set2 (other + "on", 1.f); set2 (other + "type", 4.f); set2 (other + "drive", 0.8f); set2 (other + "order", 8.f); }
                    if (k.startsWith ("pre_") && k != "pre_on") set2 (o + "pre_on", 1.f);
                    if (k == "pre_resonance" || k == "pre_drive" || k == "pre_slope") set2 (o + "pre_cutoff", 1500.f);
                    if (k.startsWith ("post_") && k != "post_on") set2 (o + "post_on", 1.f);
                    if (k == "post_resonance" || k == "post_drive" || k == "post_slope" || k == "post_mix") set2 (o + "post_cutoff", 1500.f);
                    if (k == "mod_source" || k == "mod_attack" || k == "mod_decay") set2 (o + "mod_drive", 0.8f);
                    if (k == "mod_cutoff") { set2 (o + "post_on", 1.f); set2 (o + "post_cutoff", 1500.f); }
                    if (k == "mod_fold") type (4);
                    if (k == "mod_mix") set2 (o + "mix", 0.5f);
                    if (k == "oversampling") { type (1); set2 (o + "drive", 1.f); }
                }
                if (sid == "dist_xover_low" || sid == "dist_xover_high" || sid == "dist_band_solo")
                { set2 ("dist1_on", 1.f); set2 ("dist1_drive", 1.f); set2 ("dist1_band", sid == "dist_xover_high" ? 3.f : 1.f);
                  if (sid == "dist_band_solo") { set2 ("dist2_on", 1.f); set2 ("dist2_band", 3.f); } }
                if (sid == "dist_global_position" || sid == "dist_offline_quality") { set2 ("dist1_on", 1.f); set2 ("dist1_type", 1.f); set2 ("dist1_drive", 1.f); }
            }
            // module 06 contexts: the filter / resonator / screech is ON and in the mode the control belongs to
            {
                auto set2 = [&] (const String& pid, float v) { const int k = idOf (pid); if (k >= 0 && k != id) { a[k] = v; b[k] = v; } };
                const bool isFlt = sid.startsWith ("flt") && sid.containsChar ('_') && sid.substring (3, 4).containsOnly ("12345678");
                const bool isRes = sid.startsWith ("res") && sid.substring (3, 4).containsOnly ("12") && sid.containsChar ('_');
                if (isFlt || isRes)
                {
                    const String o = sid.upToFirstOccurrenceOf ("_", true, false);
                    const String k = sid.fromFirstOccurrenceOf ("_", false, false);
                    const String other = isFlt ? (o == "flt1_" ? "flt2_" : "flt1_") : (o == "res1_" ? "res2_" : "res1_");
                    set2 (o + "on", 1.f);
                    if (k == "position") { set2 ("dist1_on", 1.f); set2 ("dist1_location", 3.f); set2 ("dist1_drive", 0.9f); set2 ("dist1_type", 1.f); }
                    if (isFlt)
                    {
                        if (k == "svf_mode") set2 (o + "type", 6.f);
                        if (k == "vowel") set2 (o + "type", 8.f);
                        if (k == "key_track") continue;                               // identity on G1: checked on another note below
                        if (k.startsWith ("env_") && k != "env_amount" && k != "env_to_reso" && k != "env_to_drive") set2 (o + "env_amount", 0.8f);
                        if (k == "env_release") set2 (o + "env_sustain", 0.6f);
                        if (k == "env_sync") set2 ("core_length", 900.f);
                        if (k == "order") { set2 (o + "drive", 0.8f); set2 (other + "on", 1.f); set2 (other + "type", 1.f); set2 (other + "drive", 0.8f); set2 (other + "order", 4.f); }
                        if (k == "path") { set2 (other + "on", 1.f); set2 (other + "type", 1.f); set2 (other + "path", 2.f); }
                    }
                    else
                    {
                        if (k == "pitch_track") continue;                             // identity on G1: checked below
                        if (k.startsWith ("penv_") && k != "penv_amount") set2 (o + "penv_amount", 0.8f);
                        if (k == "penv_release") set2 (o + "penv_sustain", 0.5f);
                    }
                }
                if (sid == "filter_xover_low" || sid == "filter_xover_high") { set2 ("flt1_on", 1.f); set2 ("flt1_band", sid == "filter_xover_high" ? 3.f : 1.f); set2 ("flt1_type", 1.f); set2 ("flt1_cutoff", 20000.f); }
                const bool isScr = sid.startsWith ("scr_");
                if (isScr)
                {
                    set2 ("scr_on", 1.f);
                    const String k = sid.substring (4);
                    auto mode = [&] (int m) { set2 ("scr_mode", (float) m); };
                    if (k.startsWith ("fm_") || k == "mod_fm") mode (3);
                    if (k.startsWith ("metal")) mode (1);
                    if (k.startsWith ("noise_")) mode (4);
                    if (k.startsWith ("vowel") || k.startsWith ("formant_") || k == "mod_formant") { mode (2); if (k == "vowel_end") set2 ("scr_vowel_auto", 1.f); }
                    if (k.startsWith ("fb_") || k == "mod_feedback") mode (5);
                    if (k.startsWith ("mix_")) mode (7);
                    if (k == "base_hz") set2 ("scr_pitch_mode", 2.f);
                    if (k == "mod_attack" || k == "mod_decay" || k == "mod_curve") set2 ("scr_mod_pitch", 12.f);
                    if (k.startsWith ("pitch_") && k != "pitch_amount" && k != "pitch_mode") set2 ("scr_pitch_amount", 1.f);
                    if (k == "offset") set2 ("scr_start_mode", 2.f);
                    if (k == "sync_tail" || k == "auto_length") set2 ("scr_length", 50.f);
                    if (k == "release") set2 ("scr_length", 80.f);                       // (INSIDE the tail: the release must end before the tail does)
                    if (k == "quantize") set2 ("scr_start", 183.3f);
                    if (k == "follow_body") { set2 ("scr_start_mode", 1.f); set2 ("body_amp_env_delay", 40.f); }
                    if (k == "width") set2 ("scr_osc1_pan", 0.7f);
                    if (k.startsWith ("osc"))
                    {
                        const String o = k.upToFirstOccurrenceOf ("_", true, false), kk = k.fromFirstOccurrenceOf ("_", false, false);
                        const String other = o == "osc1_" ? "osc2_" : "osc1_";
                        set2 ("scr_" + o + "on", 1.f);
                        if (kk == "pw") set2 ("scr_" + o + "wave", 4.f);
                        if (kk == "fm_amount" || kk == "fm_source") { set2 ("scr_" + other + "on", 1.f); if (kk == "fm_amount") set2 ("scr_" + o + "fm_source", o == "osc1_" ? 2.f : 1.f); else set2 ("scr_" + o + "fm_amount", 0.8f); }
                        if (kk == "ring" || kk == "ring_source") { set2 ("scr_" + other + "on", 1.f); if (kk == "ring") set2 ("scr_" + o + "ring_source", o == "osc1_" ? 2.f : 1.f); else set2 ("scr_" + o + "ring", 0.8f); }
                    }
                    if (k.startsWith ("f1_") || k.startsWith ("f2_"))
                    {
                        set2 ("scr_" + k.substring (0, 3) + "on", 1.f);
                        if (k.endsWith ("key_track")) { set2 ("scr_pitch_mode", 2.f); set2 ("scr_base_hz", 2000.f); }
                    }
                }
            }
            // module 07 contexts: the processor is ON and doing something the control can change
            {
                auto set2 = [&] (const String& pid, float v) { const int k = idOf (pid); if (k >= 0 && k != id) { a[k] = v; b[k] = v; } };
                auto isN = [&] (const char* pre) { const String p (pre); return sid.startsWith (p) && sid.length() > p.length() && CharacterFunctions::isDigit (sid[p.length()]); };
                if (isN ("eq"))
                {
                    const String o = sid.upToFirstOccurrenceOf ("_", true, false), k = sid.fromFirstOccurrenceOf ("_", false, false);
                    set2 (o + "on", 1.f); set2 (o + "gain", 9.f); set2 (o + "freq", 900.f);
                    if (k == "slope") { set2 (o + "type", 3.f); set2 (o + "freq", 300.f); }
                    if (k == "position") { set2 ("dist1_on", 1.f); set2 ("dist1_type", 1.f); set2 ("dist1_drive", 0.8f); }
                }
                if (isN ("deq"))
                {
                    const String o = sid.upToFirstOccurrenceOf ("_", true, false), k = sid.fromFirstOccurrenceOf ("_", false, false);
                    set2 (o + "on", 1.f); set2 (o + "threshold", -40.f); set2 (o + "range", 12.f); set2 (o + "freq", 900.f);
                    if (k == "window") set2 (o + "detector", 1.f);
                    if (k == "position") { set2 ("dist1_on", 1.f); set2 ("dist1_type", 1.f); set2 ("dist1_drive", 0.8f); }
                    if (k == "threshold") set2 (o + "ratio", 8.f);
                }
                if (sid.startsWith ("mb"))
                {
                    set2 ("mb_on", 1.f); set2 ("tail_width_from", 80.f); set2 ("tail_width", 1.f);
                    const String k = sid.fromFirstOccurrenceOf ("_", false, false);
                    const String o = sid.upToFirstOccurrenceOf ("_", true, false);
                    if (o != "mb_")
                    {
                        if (k == "threshold" || k == "ratio" || k == "attack" || k == "release" || k == "knee" || k == "makeup" || k == "mix")
                        { set2 (o + "dynamics", 1.f); set2 (o + "threshold", -40.f); }
                        if (k == "tr_attack" || k == "tr_sustain") set2 (o + "dynamics", 5.f);
                        if (k == "solo") set2 ("mb1_gain", -6.f);
                    }
                    else
                    {
                        if (k == "listen") set2 ("mb2_gain", -12.f);
                        if (k == "xover1") set2 ("mb1_gain", -12.f);
                        if (k == "xover2") set2 ("mb2_gain", -12.f);
                        if (k == "xover3") set2 ("mb3_gain", -12.f);
                        if (k == "crossover") set2 ("mb2_gain", -12.f);
                        if (k == "position") { set2 ("mb2_gain", -12.f); set2 ("mb2_dynamics", 1.f); set2 ("mb2_threshold", -40.f); set2 ("dist1_on", 1.f); set2 ("dist1_type", 1.f); set2 ("dist1_drive", 0.8f); }
                        if (k == "location" || k == "on") set2 ("mb2_gain", -12.f);
                    }
                }
                if (sid.startsWith ("sp_") || sid == "tone_order")
                {
                    set2 ("sp_on", 1.f);
                    const String k = sid.substring (3);
                    if (k.startsWith ("tilt") || k == "on" || k == "location" || k == "position") set2 ("sp_tilt", 0.6f);
                    if (k.startsWith ("tilt_")) set2 ("sp_tilt_intensity", k == "tilt_intensity" ? 0.5f : 1.f);
                    if (k.startsWith ("harm")) { set2 ("sp_harm_on", 1.f); set2 ("sp_harm_drive", 0.6f); }
                    if (k.startsWith ("exc")) { set2 ("sp_exc_on", 1.f); set2 ("sp_exc_amount", 0.8f); }
                    if (k.startsWith ("comp")) { set2 ("sp_comp_on", 1.f); set2 ("sp_comp_threshold", 0.f); set2 ("sp_comp_reduction", 18.f); set2 ("sp_comp_sensitivity", 1.f); }
                    if (k.startsWith ("freeze")) { set2 ("sp_freeze", 1.f); set2 ("sp_freeze_mix", 1.f); set2 ("sp_freeze_capture", 60.f); }
                    if (k == "position") { set2 ("dist1_on", 1.f); set2 ("dist1_type", 1.f); set2 ("dist1_drive", 0.8f); }
                    if (sid == "tone_order") { set2 ("sp_harm_on", 1.f); set2 ("sp_harm_drive", 0.8f); set2 ("eq1_on", 1.f); set2 ("eq1_gain", 12.f); set2 ("eq1_freq", 300.f);
                                               set2 ("mb_on", 1.f); set2 ("mb2_dynamics", 1.f); set2 ("mb2_threshold", -40.f); }
                }
                if (sid.startsWith ("stw_"))
                {
                    set2 ("stw_on", 1.f); set2 ("tail_width_from", 80.f); set2 ("tail_width", 1.f);
                    const String k = sid.substring (4);
                    if (k == "on" || k == "location" || k == "mix" || k == "mono_listen") set2 ("stw_width", 2.f);
                    if (k == "xover_low" || k == "xover_high") { set2 ("stw_low_width", 0.f); set2 ("stw_mid_width", 1.f); set2 ("stw_high_width", 2.f); set2 ("stw_mono_below", 20.f); }
                    if (k.endsWith ("_width")) set2 ("stw_mono_below", 20.f);
                }
            }
            // module 08 contexts: the processor is ON and working on the kick
            {
                auto set2 = [&] (const String& pid, float v) { const int k = idOf (pid); if (k >= 0 && k != id) { a[k] = v; b[k] = v; } };
                auto isN = [&] (const char* pre) { const String p (pre); return sid.startsWith (p) && sid.length() > p.length() && CharacterFunctions::isDigit (sid[p.length()]); };
                auto distOn = [&] { set2 ("dist1_on", 1.f); set2 ("dist1_type", 1.f); set2 ("dist1_drive", 0.8f); };
                if (isN ("cmp"))
                {
                    const String o = sid.upToFirstOccurrenceOf ("_", true, false), k = sid.fromFirstOccurrenceOf ("_", false, false);
                    set2 (o + "on", 1.f); set2 (o + "threshold", k == "knee" ? -12.f : -40.f); set2 (o + "ratio", 8.f);
                    if (k == "dry_level" || k == "wet_level") set2 (o + "type", 6.f);
                    if (k == "lookahead") set2 (o + "location", 15.f);
                    if (k == "sc_gain" || k == "sc_mix") set2 (o + "sc_source", 1.f);
                    if (k == "position") distOn();
                }
                if (isN ("ts"))
                {
                    const String o = sid.upToFirstOccurrenceOf ("_", true, false), k = sid.fromFirstOccurrenceOf ("_", false, false);
                    set2 (o + "on", 1.f); set2 (o + "attack", 0.8f); set2 (o + "sustain", 0.5f);
                    const int dl = (int) def (idOf (o + "location")).def;                      // its default place (PUNCH .. TEXTURE)
                    if (k == "position") { distOn(); set2 ("dist1_location", (float) dl); }
                    if (k == "sustain") set2 (o + "mode", 1.f);
                    if (dl == 5 || k == "location") { set2 ("layer1_on", 1.f); set2 ("layer1_group", 4.f); }   // something on the TEXTURE bus
                }
                if (isN ("clp"))
                {
                    const String o = sid.upToFirstOccurrenceOf ("_", true, false), k = sid.fromFirstOccurrenceOf ("_", false, false);
                    set2 (o + "on", 1.f);
                    if (k == "position") distOn();
                }
                if (isN ("lim"))
                {
                    const String o = sid.upToFirstOccurrenceOf ("_", true, false), k = sid.fromFirstOccurrenceOf ("_", false, false);
                    set2 (o + "on", 1.f); set2 (o + "input", 6.f);
                    if (k == "oversampling" || k == "true_peak") { set2 (o + "true_peak", 1.f); set2 (o + "location", 15.f); }
                    if (k == "stereo_link") { set2 ("mix_body_pan", -1.f); set2 ("mix_tail_pan", 1.f); set2 (o + "input", 12.f); }   // (L and R really differ)
                    if (k == "position") { set2 (o + "location", 0.f); distOn(); }
                    if (k == "lookahead") set2 (o + "location", 15.f);
                }
                if (sid.startsWith ("crest_")) { set2 ("crest_on", 1.f); if (sid == "crest_position") distOn(); }
                if (sid == "dyn_auto_gain" || sid == "dyn_level_match" || sid == "dyn_order")
                { set2 ("cmp1_on", 1.f); set2 ("cmp1_threshold", -40.f); set2 ("cmp1_ratio", 8.f); set2 ("ts1_on", 1.f); set2 ("ts1_attack", 0.8f); set2 ("ts1_location", 0.f);
                  if (sid == "dyn_order") { set2 ("clp1_on", 1.f); set2 ("clp1_drive", 0.8f); } }
                if (sid == "mb_link") { set2 ("mb_on", 1.f); for (auto* bnd : { "mb1_", "mb2_", "mb3_", "mb4_" }) { set2 (String (bnd) + "dynamics", 1.f); set2 (String (bnd) + "threshold", -40.f); set2 (String (bnd) + "ratio", 10.f); } }
            }
            if (sid.endsWith ("_trigger")) continue;                                                // MIDI behaviour (note-off / legato): checked below
            // module 09 contexts: a source works when a matrix slot uses it (-> TAIL TONE, a clearly audible target)
            std::unique_ptr<fge::dsp::mod::Data> md;
            double offAt = -1.0;
            {
                namespace mo = fge::dsp::mod;
                auto route = [&] (int src, std::array<mo::Step, mo::maxSteps> steps = {}, int extraSrc = 0)
                {
                    fge::modstate::Desc dd = fge::modstate::defaults();
                    for (auto& sl : dd.slot) sl = {};
                    auto& sl = dd.slot[0]; sl.on = true; sl.src = src; sl.dst = "tail_tone"; sl.depth = 0.5f; sl.pol = mo::PBipolar;
                    if (extraSrc > 0) { auto& s2 = dd.slot[1]; s2 = sl; s2.src = extraSrc; s2.dst = "tail_drive"; }
                    dd.step = steps;
                    md = std::make_unique<mo::Data>(); int unk = 0; fge::modstate::resolve (dd, *md, unk, 1);
                    if (id != P::tailTone) a[P::tailTone] = b[P::tailTone] = 2000.f;               // (room to move both ways)
                };
                auto set2 = [&] (const String& pid, float v) { const int k = idOf (pid); if (k >= 0 && k != id) { a[k] = v; b[k] = v; } };
                if (sid.startsWith ("macro_"))
                {
                    const int m = id - P::macro_impact;
                    if (m < 8) { md = std::make_unique<mo::Data>(); int unk = 0; fge::modstate::resolve (fge::modstate::defaults(), *md, unk, 1);
                                 if (m == 7) { set2 ("tail_uni_voices", 3.f); } if (m == 5) set2 ("scr_on", 1.f); }
                    else route (mo::SMacro1 + m);
                }
                if (sid.startsWith ("lfo"))
                {
                    const int n = sid.substring (3, 4).getIntValue();
                    const String o = "lfo" + String (n) + "_", k = sid.fromFirstOccurrenceOf ("_", false, false);
                    route (mo::SLfo1 + n - 1);
                    if (k == "retrigger") continue;                                                 // (needs several kicks: the M09 retrigger check)
                    if (k == "division") set2 (o + "sync", 1.f);
                    if (k == "mode") set2 (o + "rate", 5.f);
                    if (k == "smooth" || k == "pw") set2 (o + "wave", 4.f);
                    if (k == "fade_out") offAt = 0.05;
                }
                if (sid.startsWith ("seq_"))
                {
                    std::array<mo::Step, mo::maxSteps> st {};
                    for (int k = 0; k < mo::maxSteps; ++k) { st[(size_t) k].value = -1.f + 2.f * (float) (k % 5) / 4.f; st[(size_t) k].accent = k % 2 == 0; st[(size_t) k].prob = k % 2 ? 0.5f : 1.f; }
                    route (mo::SSeq, st);
                    if (sid == "seq_reset") continue;                                               // (the M09 sequencer check)
                    if (sid == "seq_rate") set2 ("seq_sync", 0.f);
                    if (sid == "seq_division" || sid == "seq_swing" || sid == "seq_humanize") set2 ("seq_sync", 1.f);
                }
                if (sid.startsWith ("rnd"))
                {
                    const int n = sid.substring (3, 4).getIntValue();
                    const String o = "rnd" + String (n) + "_", k = sid.fromFirstOccurrenceOf ("_", false, false);
                    route (mo::SRnd1 + n - 1);
                    if (k == "rate" || k == "smooth") set2 (o + "mode", 2.f);
                    if (k == "deviation") set2 (o + "mode", 4.f);
                }
                if (sid == "mod_movement") route (mo::SLfo1);
                if (sid.startsWith ("len_follow_")) set2 ("core_length", 1200.f);
                if (sid == "pe_start_mode") set2 ("pe_end", 30.f);
                if (sid.startsWith ("psh_")) set2 ("punch_mode", 2.f);
                if (sid.startsWith ("pvc_")) set2 ("punch_mode", 3.f);                                          // PVC (owner 2026-11-14)
                if (sid == "pvc_ring_ratio") set2 ("pvc_material", 0.f);
                if (sid.startsWith ("gt_")) set2 ("tail_engine", 1.f);                                          // TAIL ENGINE GATED
                if (sid == "gt_gate_div") set2 ("gt_gate", 1.f);
                if (sid.startsWith ("pt_")) set2 ("tail_engine", 1.f);
                if (sid.startsWith ("zg_"))                                                                       // ZAAG: the punch params need PUNCH TYPE ZAAG, the rest TAIL TYPE ZAAG
                {
                    if (sid.startsWith ("zg_click") || sid.startsWith ("zg_piep") || sid.startsWith ("zg_trask") || sid.startsWith ("zg_verb") || sid.startsWith ("zg_thump") || sid.startsWith ("zg_pup")) set2 ("punch_mode", 4.f);
                    if (sid == "zg_thump_hz" || sid == "zg_thump_ms" || sid == "zg_thump_drive") set2 ("zg_thump", 1.f);
                    else set2 ("tail_engine", 2.f);
                }
                if (sid == "zg_piep_hz" || sid == "zg_piep_ms") set2 ("zg_piep", 0.8f);
                if (sid == "zg_length") set2 ("zg_len_follow", 0.f);
                if (sid.startsWith ("zg_pup_")) set2 ("zg_pup", 1.5f);
                if (sid.startsWith ("tk_")) { set2 ("tk_level", 0.f); set2 ("tk_mode", 1.f); if (sid == "tk_mode") set2 ("tk_auto", 1.f); if (sid == "tk_auto") set2 ("tk_mode", 0.f); }
                if (sid == "tk_tune") set2 ("tk_pitch_mode", 0.f);
                if (sid == "tk_pitch_mode") set2 ("tk_tune", 5.f);
                if (sid.startsWith ("cp_"))                                                                    // PUNCH TYPE CLASSIC (EARLY REWORK)
                {
                    set2 ("punch_mode", 5.f); set2 ("punch_level", 0.f);
                    if (sid == "cp_trans_ms" || sid == "cp_trans_hz") set2 ("cp_trans", 1.5f);
                    if (sid == "cp_res_hz" || sid == "cp_res_q") set2 ("cp_res", 1.f);
                    if (sid == "cp_noise_hz") set2 ("cp_noise", 0.6f);
                }
                if (sid.startsWith ("hc_"))                                                                    // TAIL TYPE HARDCORE (owner spec 2026-11-24)
                {
                    set2 ("tail_engine", 5.f); set2 ("punch_level", -60.f); set2 ("body_level", -60.f); set2 ("sub_level", -60.f);
                    if (sid == "hc_src_mix") set2 ("hc_src", 4.f);
                    if (sid == "hc_curve_amt") set2 ("hc_curve", 4.f);
                    if (sid == "hc_root_note") set2 ("hc_key_mode", 1.f);
                    if (sid == "hc_key_mode") set2 ("hc_root_note", 45.f);
                    if (sid == "hc_tx_type" || sid == "hc_tx_len") set2 ("hc_tx_mix", 0.3f);
                    if (sid == "hc_grid" || sid == "hc_fill") set2 ("hc_len_mode", 1.f);
                    if (sid == "hc_bias" || sid == "hc_asym_pos" || sid == "hc_asym_neg") set2 ("hc_asym", 0.8f);
                    if (sid.startsWith ("hc_ms_") && sid != "hc_ms_mix") set2 ("hc_ms_mix", 0.4f);         // MID SCREAM: on
                    if (sid == "hc_ms_harm") set2 ("hc_ms_track", 1.f);
                    if (sid == "hc_ms_rate") set2 ("hc_ms_motion", 1.f);
                    if (sid == "hc_ms_dip_at" || sid == "hc_ms_dip_len") set2 ("hc_ms_dip", 1.f);
                    if (sid.startsWith ("hc_fd"))                                                       // FAST DIST: on, pushed, a clean chain after it
                    {
                        set2 ("hc_d1", 0.f); set2 ("hc_d2", 0.f); set2 ("hc_clip", 0.f); set2 ("hc_stages", 0.f); set2 ("hc_clip_mode", 1.f);
                        const bool two = sid.startsWith ("hc_fd2");
                        if (sid != "hc_fd1_on" && sid != "hc_fd2_on") set2 (two ? "hc_fd2_on" : "hc_fd1_on", 1.f);
                        if (! sid.endsWith ("_pre")) set2 (two ? "hc_fd2_pre" : "hc_fd1_pre", 0.8f);
                        if (! sid.endsWith ("_thres")) set2 (two ? "hc_fd2_thres" : "hc_fd1_thres", 0.4f);
                        if (sid == "hc_fd_pos" || sid == "hc_fd_neg" || sid == "hc_fd_bias") set2 ("hc_fd_asym", 1.f);
                    }
                    if (sid == "hc_harm_n") set2 ("hc_harm_db", 18.f);
                    if (sid == "hc_comp_atk" || sid == "hc_comp_rel") set2 ("hc_comp", 1.f);
                    if (sid == "hc_harm_db" || sid == "hc_harm_n" || sid == "hc_comp" || sid == "hc_comp_atk" || sid == "hc_comp_rel") { set2 ("hc_d1", 6.f); set2 ("hc_d2", 0.f); set2 ("hc_clip", 0.f); }
                    if (sid == "hc_ms_post") { set2 ("hc_ms_mix", 0.6f); set2 ("hc_d1", 18.f); }
                    if (sid == "hc_ms_own") { set2 ("hc_ms_mix", 0.6f); set2 ("hc_punch_db", -20.f); set2 ("hc_body_db", -10.f); }
                    if (sid == "hc_click_len" || sid == "hc_click_noise" || sid == "hc_click_bal") { set2 ("hc_ms_click", 1.f); set2 ("hc_ms_mix", 1.f); set2 ("hc_ms_track", 1.f); set2 ("hc_ms_harm", 2.f); }
                    if (sid == "hc_ms_click") { set2 ("hc_ms_mix", 1.f); set2 ("hc_ms_track", 1.f); set2 ("hc_ms_harm", 2.f); }
                    if (sid == "hc_btw_hz") set2 ("hc_btw_db", 12.f);
                    if (sid.startsWith ("hc_rv_")) { set2 ("hc_pn_mix", 1.f); set2 ("hc_pn_len", 60.f); if (sid != "hc_rv_mix") set2 ("hc_rv_mix", 1.f); if (sid != "hc_rv_src") set2 ("hc_rv_src", 0.f); set2 ("hc_d1", 6.f); set2 ("hc_d2", 0.f); set2 ("hc_clip", 0.f); }
                    if (sid.startsWith ("hc_pn_") && sid != "hc_pn_mix") { set2 ("hc_pn_mix", 1.f); set2 ("hc_d1", 6.f); set2 ("hc_d2", 0.f); set2 ("hc_clip", 0.f); }
                    if (sid == "hc_post_crunch_hz") set2 ("hc_post_crunch", 12.f);
                    if (sid.startsWith ("hc_eq_") && sid.endsWith ("_hz")) set2 (sid.replace ("_hz", "_db"), 12.f);
                    if (sid.startsWith ("hc_eq_") || sid.startsWith ("hc_post") || sid == "hc_btw_db" || sid == "hc_btw_hz") { set2 ("hc_d1", 0.f); set2 ("hc_d2", 0.f); set2 ("hc_clip", 0.f); set2 ("hc_stages", 0.f); set2 ("hc_clip_mode", 1.f); }
                }
                if (sid.startsWith ("cn_"))                                                                    // DYNAMIC DISTORTED CRUNCH: RAW punch, crunch on, into the body
                {
                    set2 ("punch_mode", 6.f); set2 ("punch_level", 0.f);
                    if (sid != "cn_on") set2 ("cn_on", 1.f);
                    if (sid != "cn_crunch") set2 ("cn_crunch", 1.f);
                    if (sid == "cn_follow") set2 ("body_length", 300.f);
                    if (sid == "cn_src_mix") set2 ("cn_src", 3.f);
                    if (sid == "cn_decay" || sid == "cn_follow") set2 ("cn_offset", 0.f);
                    if (sid == "cn_low_cut" || sid == "cn_mid_boost" || sid == "cn_high_cut" || sid == "cn_dist_mix") { set2 ("cn_ws", 0.f); set2 ("cn_clip", 0.f); }
                }
                if (sid.startsWith ("cr_"))                                                                    // RAW PUNCH EXTENSION (owner 2026-11-21): RAW punch, crack on
                {
                    set2 ("punch_mode", 6.f);
                    if (sid != "cr_on") set2 ("cr_on", 1.f);
                    static const StringArray tcIds { "cr_on", "cr_level", "cr_model", "cr_listen", "cr_source", "cr_raw", "cr_position", "cr_width", "cr_pitch_off",
                        "cr_pitch_env", "cr_ws", "cr_asym", "cr_bp_freq", "cr_bp_width", "cr_bp_res", "cr_cbody", "cr_hi_gain", "cr_hi_freq" };
                    if (sid == "cr_hi_freq") set2 ("cr_hi_gain", 12.f);
                    if (! tcIds.contains (sid) && ! sid.startsWith ("cr_rv_") && ! sid.startsWith ("cr_mv_")) set2 ("cr_model", 1.f);                 // the CLASSIC LAYER's own knobs
                    if (sid.startsWith ("cr_mv_"))                                                                   // MOVEMENT: heard on the wet, reverb up
                    {
                        set2 ("cr_listen", 3.f); set2 ("cr_rv_mix", 1.f); set2 ("cr_rv_gate", 0.f); set2 ("cr_rv_decay", 300.f);
                        if (sid == "cr_mv_rate") { set2 ("cr_mv_flange", 1.f); set2 ("cr_mv_phaser", 1.f); }
                        if (sid == "cr_mv_time") { set2 ("cr_mv_sweep", -1.f); set2 ("cr_mv_pitch", -12.f); }
                    }
                    if (sid.startsWith ("cr_rv_")) { set2 ("cr_rv_mix", sid == "cr_rv_mix" ? 0.f : 1.f); set2 ("cr_rv_drive", sid == "cr_rv_drive" ? 0.f : 0.6f); }
                    if (sid == "cr_rv_hp" || sid == "cr_rv_lp" || sid == "cr_rv_res" || sid == "cr_rv_late" || sid == "cr_rv_diff" || sid == "cr_rv_damp" || sid == "cr_rv_decay")
                    { set2 ("cr_rv_drive", 0.f); set2 ("cr_rv_route", 2.f); set2 ("cr_listen", 3.f); set2 ("cr_rv_gate", 0.f); }   // (heard in SOLO WET)
                    if (sid == "cr_rv_gate") { set2 ("cr_listen", 3.f); set2 ("cr_rv_decay", 300.f); }
                    if (sid == "cr_pitch") set2 ("cr_pitch_mode", 0.f);
                    if (sid == "cr_tone_hz") set2 ("cr_pitch_mode", 1.f);
                    if (sid != "cr_level") set2 ("cr_level", 0.f);
                    if (sid == "cr_sustain" || sid == "cr_release") { set2 ("cr_crack", 1.f); set2 ("cr_sustain", 0.3f); set2 ("cr_length", 30.f); }
                    if (sid.startsWith ("cr_snap_")) { set2 ("cr_snap", 1.f); set2 ("cr_crack", 0.f); }
                }
                if (sid.startsWith ("rs_"))                                                                    // TAIL RISE (owner 2026-11-21): on, strong, in the kick (TAIL sync)
                {
                    if (sid != "rs_on") set2 ("rs_on", 1.f);
                    set2 ("rs_amount", 1.f); set2 ("rs_start", 0.4f);
                    if (sid != "rs_sync") set2 ("rs_sync", 1.f);
                    if (sid == "rs_grid" || sid == "rs_release") { set2 ("rs_sync", 0.f); set2 ("rs_grid", 1.f); }   // (BPM: 1/8 = the window ends inside the kick)
                    if (sid == "rs_gain" || sid == "rs_pitch" || sid == "rs_drive" || sid == "rs_harm" || sid == "rs_filter" || sid == "rs_noise") set2 ("rs_mode", 4.f);
                    if (sid == "rs_pitch_range") set2 ("rs_mode", 2.f);
                    if (sid == "rs_amount") set2 ("rs_mode", 1.f);
                }
                if (sid.startsWith ("rc_") || sid.startsWith ("rk_") || sid == "rp_type")                       // PUNCH TYPE RAW (owner 2026-11-21): each architecture its own knobs
                {
                    set2 ("punch_mode", 6.f); set2 ("punch_level", 0.f);
                    if (sid.startsWith ("rk_")) set2 ("rp_type", 1.f);
                }
                if (sid.startsWith ("ex_"))                                                                    // TAIL TYPE EXPERIMENTAL (owner 2026-11-16)
                {
                    set2 ("tail_engine", 4.f);
                    if (sid.startsWith ("ex_s") && ! sid.endsWith ("_type"))
                    {
                        const String pre = sid.upToFirstOccurrenceOf ("_", true, false) + sid.fromFirstOccurrenceOf ("_", false, false).upToFirstOccurrenceOf ("_", true, false);   // "ex_sN_"
                        set2 (pre + "type", 1.f);                                                         // FORMANT (uses AMOUNT + PARAM)
                        if (sid.endsWith ("_mod")) set2 (pre + "depth", 0.8f);
                        if (sid.endsWith ("_depth")) set2 (pre + "mod", 2.f);
                    }
                    if (sid == "ex_wt_pos") set2 ("ex_osc", 4.f);
                    if (sid == "ex_fm_amount" || sid == "ex_fm_ratio" || sid == "ex_fm_mod") { set2 ("ex_fm_level", 1.f); set2 ("ex_fm_amount", 4.f); }
                    if (sid == "ex_noise") set2 ("ex_noise_level", 0.5f);
                    if (sid == "ex_ring_ratio") set2 ("ex_s1_type", 3.f);
                    if (sid == "ex_mid") set2 ("ex_pitch_curve", 7.f);
                    if (sid == "ex_pm_rate") set2 ("ex_pm_depth", 6.f);
                    const String modOf = sid == "ex_lfo1_rate" ? "2" : sid == "ex_lfo2_rate" ? "3" : (sid == "ex_rnd_rate" || sid == "ex_seed") ? "4" : sid.startsWith ("ex_curve_") ? "6" : "";
                    if (modOf.isNotEmpty()) { set2 ("ex_s1_type", 1.f); set2 ("ex_s1_mod", (float) modOf.getIntValue()); set2 ("ex_s1_depth", 0.9f); set2 ("ex_s1_amount", 0.4f); }
                    if (sid == "ex_fs_mod") set2 ("ex_s1_type", 2.f);
                    if (sid == "ex_width") { set2 ("ex_s1_type", 7.f); set2 ("ex_s1_amount", 0.8f); }                // (a stereo phaser: something on the side)
                }
                if (sid.startsWith ("rw_") || sid.startsWith ("tl_"))                                         // TAIL TYPE RAW (owner 2026-11-16)
                {
                    set2 ("tail_engine", 3.f);
                    if (sid == "rw_flt_mid") set2 ("rw_flt_shape", 4.f);
                    if (sid == "rw_flt_time") set2 ("rw_sync", 1.f);
                    if (sid == "rw_osc2_level" || sid == "rw_osc2_tune") set2 ("rw_osc2", 0.f);
                    if (sid == "rw_noise_level") set2 ("rw_noise", 0.f);
                    if (sid.startsWith ("rw_verb_")) set2 ("rw_verb", 0.3f);
                }                                          // (on a G the tok register = G3: FIXED 0 = FOLLOW)                       // THE FRONT (owner 2026-11-16): a module wakes with its LEVEL
                if (sid.startsWith ("clk_")) { set2 ("clk_level", 0.f); set2 ("clk_mode", 1.f); if (sid == "clk_mode") set2 ("clk_auto", 1.f); if (sid == "clk_auto") set2 ("clk_mode", 0.f); }
                if (sid.startsWith ("spk_")) { set2 ("spk_level", 0.f); set2 ("spk_mode", 1.f); if (sid == "spk_mode") set2 ("spk_auto", 1.f); if (sid == "spk_auto") set2 ("spk_mode", 0.f); }
                if (sid == "zg_side_boost_hz") set2 ("zg_side_boost", 9.f);                                 // ZAAG ENGINE (ZAAG_ENGINE.md)
                if (sid == "zg_sw_reopen" || sid == "zg_sw_end" || sid == "zg_sw_hold") set2 ("zg_peak", 15.f);                                          // TAIL ENGINE PVC (owner 2026-11-14)
                if (sid == "pt_movement") set2 ("gt_gate", 1.f);
                if (sid == "pt_start" || sid == "pt_hold" || sid == "pt_drop_time" || sid == "pt_root" || sid == "pt_slide") set2 ("pt_source", 1.f);
                if (sid == "pt_res_freq" || sid == "pt_res_q") set2 ("pt_res_amount", 0.7f);
                for (auto* k : { "pvc_source", "pvc_pitch", "pvc_res_freq", "pvc_res_q", "pvc_res_amount", "pvc_material", "pvc_mix", "pvc_ring_ratio", "pvc_comp", "pvc_sat", "pvc_asym" })
                    if (sid == k) set2 ("pvc_model", 0.f);                                                     // the KLOENK model
                if (sid == "pvc_ph_rate") set2 ("pvc_ph_mode", 1.f);                                           // SHAPED PUNCH (owner 2026-11-14)
                if (sid == "punch_note_mode" || sid == "punch_overlap") { set2 ("punch_mode", 1.f); set2 ("pe_end", 30.f); }
                if (sid == "punch_tok_decay" || sid == "punch_tok_bend" || sid == "tail_start_mode" || sid == "tail_start" || sid == "punch_note_offset")
                    { set2 ("punch_mode", 1.f); set2 ("pe_end", 30.f); set2 ("punch_length", 110.f); set2 ("punch_sustain", 1.f); }
                if (sid == "tail_start") set2 ("tail_start_mode", 1.f);
                if (sid == "tail_room_decay" || sid == "tail_room_tone" || sid == "tail_room_delay" || sid == "tail_room_input") set2 ("tail_room", 0.6f);
                if (sid == "tail_color_freq" || sid == "tail_color_q" || sid == "tail_color_track" || sid == "tail_color_harm") { set2 ("tail_color_gain", 12.f); set2 ("tail_drive", 0.7f); }
                if (sid == "tail_color_harm") set2 ("tail_color_track", 1.f);
                if (sid == "tail_room_input") { set2 ("punch_mode", 1.f); set2 ("punch_length", 60.f); set2 ("punch_sustain", 1.f); }
                if (sid == "punch_note_offset") set2 ("punch_note_mode", 2.f);
                if (sid == "punch_transient_len" || sid == "punch_transient_tone") set2 ("punch_transient", 1.f);                                  // (FIXED = FOLLOW when the note is END)                  // module 14: the parts only follow a changed LENGTH
                if (sid == "core_note_cut") { offAt = 0.1; set2 ("spc_master_on", 1.f); set2 ("spc_master_delay", 10.f); set2 ("spc_master_mode", 3.f); }
                if (sid == "master_bypass") set2 ("master_clip_drive", 9.f);                       // module 12: something on the master to bypass
                if (sid == "master_safety_clip" || sid == "master_safety_limiter") set2 ("core_master", 6.f);
                if (sid == "group_sub_pan" || sid == "group_sub_width") set2 ("spc_sub_mono_lock", 0.f);   // (SUB MONO LOCK keeps the SUB group centred on purpose)
                if (sid.startsWith ("spc_"))                                                        // module 11: a stereo source in that group, the unit ON
                {
                    const String key = sid.fromFirstOccurrenceOf ("_", false, false).fromFirstOccurrenceOf ("_", false, false);
                    const String o = "spc_" + sid.fromFirstOccurrenceOf ("_", false, false).upToFirstOccurrenceOf ("_", true, false);   // "spc_<target>_"
                    const String tgt = o.fromFirstOccurrenceOf ("_", false, false).upToFirstOccurrenceOf ("_", false, false);
                    const int grp = tgt == "punch" ? 0 : tgt == "body" ? 1 : tgt == "sub" ? 3 : tgt == "texture" ? 4 : tgt == "custom" ? 5 : 2;
                    set2 ("layer1_on", 1.f); set2 ("layer1_group", (float) grp); set2 ("layer1_pan", -0.8f); set2 ("layer1_level", 0.f); set2 ("layer1_source", 2.f);
                    set2 ("spc_sub_mono_lock", 0.f);
                    if (sid == "spc_sub_mono_lock") { set2 ("layer1_group", 3.f); set2 ("layer1_pitch", 24.f); }
                    else
                    {
                        set2 (o + "on", 1.f);
                        if (key != "low_mono" && key != "crossover") set2 (o + "low_mono", 0.f); else { set2 (o + "low_mono", 1.f); set2 ("layer1_pitch", 12.f); set2 (o + "crossover", 300.f); }
                        if (key == "mix" || key == "on") set2 (o + "width", 0.f);
                        if (tgt == "sub" && key != "polarity") { set2 (o + "polarity", 1.f); set2 ("layer1_pitch", 36.f); if (key != "width" && key != "mix" && key != "on") set2 (o + "width", 1.f); }   // (SUB layers are mono and low: a flipped channel = a side, higher up)
                        if (key == "mode") set2 (o + "width", 1.6f);
                        if (key == "mid" || key == "side" || key == "ms_width" || key == "mid_solo" || key == "side_solo") set2 (o + "ms_on", 1.f);
                        if (key == "ms_on") set2 (o + "side", -12.f);
                        if (key == "haas_time" || key == "haas_channel") { set2 (o + "mode", 2.f); set2 (o + "width", 1.f); }
                    }
                }
                if (sid.startsWith ("smp"))                                                         // module 10: the slot ON, playing the test sample
                {
                    const String o = sid.upToFirstOccurrenceOf ("_", true, false), k = sid.fromFirstOccurrenceOf ("_", false, false);
                    const String other = o == "smp1_" ? "smp2_" : "smp1_";
                    set2 (o + "on", 1.f); set2 (o + "level", 0.f);
                    if (k == "filter_type" || k == "cutoff" || k == "resonance") set2 (o + "filter_on", 1.f);
                    for (auto* e : { "attack", "decay", "sustain", "release", "env_delay", "env_mode", "time_scale" }) if (k == e) set2 (o + "env_amount", 1.f);
                    if (k == "sustain" || k == "release") { set2 (o + "env_mode", 0.f); set2 (o + "length", 150.f); }
                    if (k == "time_scale") set2 (o + "length", 200.f);
                    if (k == "solo") set2 (other + "on", 1.f);
                    if (k.startsWith ("send_")) set2 (o + "route_mode", 1.f);
                    if (k == "send_pre") { set2 (o + "send_texture", 0.f); set2 (o + "level", -12.f); }
                    if (k.startsWith ("link_"))
                    {
                        if (k != "link_source") set2 (o + "link_source", (float) (o == "smp1_" ? 2 : 1));
                        else set2 (o + "link_level", 1.f);
                        set2 (other + "level", -20.f); set2 (other + "pitch", 12.f); set2 (other + "length", 100.f); set2 (other + "env_mode", 0.f); set2 (other + "env_amount", 1.f);
                        if (k == "link_env") set2 (o + "env_amount", 1.f);
                    }
                    if (k == "loop_start" || k == "loop_end" || k == "loop_xfade") { set2 (o + "play_mode", 2.f); set2 (o + "end", 0.3f); }
                    if (k == "loop_xfade") { set2 (o + "loop_start", 0.1f); set2 (o + "loop_end", 0.9f); }
                    if (k == "fade_out") set2 (o + "end", 0.3f);
                    if (k == "tracking") set2 (o + "root", 43.f);
                    if (k == "root") set2 (o + "tracking", 1.f);
                    if (k == "play_mode") { set2 (o + "end", 0.25f); offAt = 0.1; }
                    if (k == "phase") set2 (o + "pitch", -24.f);
                }
                if (sid.startsWith ("cc") && (sid.endsWith ("_number") || sid.endsWith ("_smooth"))) continue;       // (needs MIDI CC: the M09 MIDI check)
                if (sid.startsWith ("fol_")) { route (mo::SFollower); if (sid == "fol_threshold") set2 ("fol_range", 10.f);
                                               if (sid == "fol_detect" || sid == "fol_sensitivity") { set2 ("fol_threshold", sid == "fol_detect" ? -60.f : -40.f); set2 ("fol_range", 60.f); if (sid == "fol_sensitivity") set2 ("fol_gain", -24.f); } }
                if (sid.endsWith ("_interp")) { const int n = sid.substring (3, 4).getIntValue(); route (mo::SLfo1 + n - 1); set2 ("lfo" + String (n) + "_wave", 8.f); }
                if (sid == "macro_morph_on" || sid == "macro_morph")
                {
                    fge::modstate::Desc dd = fge::modstate::defaults(); dd.hasA = dd.hasB = true; dd.morphA.fill (0.f); dd.morphB.fill (1.f);
                    md = std::make_unique<mo::Data>(); int unk = 0; fge::modstate::resolve (dd, *md, unk, 1);
                    if (sid == "macro_morph") set2 ("macro_morph_on", 1.f); else set2 ("macro_morph", 1.f);
                }
            }
            auto rk = [&] (const ParamFrame& pf) { return renderKick (pf, G1, sr, 0.6, -1, 1.f, nullptr, 0.0, offAt, nullptr, nullptr, nullptr, nullptr, md.get(), &testSamples()); };
            if (d.kind == Kind::Choice)
            {
                bool any = false;
                for (int c = 0; c < d.choices().size() && ! any; ++c) { if (c == (int) d.def) continue; b[id] = (float) c; any |= diff (rk (a), rk (b)) > 1.0e-4; }
                ++tested; if (! any) dead.add (d.id);
                continue;
            }
            a[id] = d.min; b[id] = d.kind == Kind::Bool ? 1.f - d.def : d.max;
            if (d.unit == Unit::Deg) b[id] = 90.f;                                   // 0 and 360 degrees are the same phase
            if (d.kind == Kind::Bool) a[id] = d.def;
            ++tested;
            if (diff (rk (a), rk (b)) < 1.0e-4) dead.add (d.id);
        }
        // PHASE RESET: two kicks in a row differ when it is off
        {
            GeProcessor p; setP (p, "core_voice_mode", 1.f);
            std::vector<std::pair<int, MidiMessage>> ev { { 0, MidiMessage::noteOn (1, G1, 1.f) }, { 7777, MidiMessage::noteOn (1, G1, 1.f) } };
            auto on = hitProc (p, ev, 0.5);
            setP (p, "core_phase_reset", 0.f);
            auto off = hitProc (p, ev, 0.5);
            if (diff (on, off) < 1.0e-4) dead.add ("core_phase_reset");
        }
        check (dead.isEmpty(), "14.11 every parameter changes the sound (min vs max / every choice)",
               String (tested) + " tested" + (dead.isEmpty() ? String() : ", DEAD: " + dead.joinIntoString (" ")));
    }
    // ---------------------------------------------------------------- 14.12 the state round trip restores everything
    {
        GeProcessor a;
        Random rnd (7);
        for (auto* prm : a.getParameters()) prm->setValueNotifyingHost (rnd.nextFloat());
        MemoryBlock mb; a.getStateInformation (mb);
        GeProcessor b; b.setStateInformation (mb.getData(), (int) mb.getSize());
        int bad = 0;
        for (int i = 0; i < P::count; ++i)
        {
            auto* pa = dynamic_cast<RangedAudioParameter*> (a.getParameters()[i]);
            auto* pb = dynamic_cast<RangedAudioParameter*> (b.getParameters()[i]);
            if (std::abs (pa->convertFrom0to1 (pa->getValue()) - pb->convertFrom0to1 (pb->getValue())) > 1.0e-3f * jmax (1.f, std::abs (pa->convertFrom0to1 (pa->getValue())))) ++bad;
        }
        check (bad == 0, "14.12 save / load of the state restores every parameter", String (bad) + " differ");
    }
    // ---------------------------------------------------------------- MODULE02 section 14: acceptance tests of the envelope engine
    {
        ParamFrame f = base; f[P::tailChar] = 0.f; f[P::tailDrive] = 0.f; f[P::tailTone] = 20000.f; f[P::tailReso] = 0.f; f[P::coreLength] = 900.f;
        f[P::tailUniVoices] = 1.f; f[P::peTime] = 200.f; f[P::peStart] = 400.f;
        // 2. every interpolation type is a different movement in the DSP (TAIL PITCH = CUSTOM, one segment, 8 curves)
        {
            ParamFrame q = f; q[P::peMode] = 8.f;
            std::vector<AudioBuffer<float>> outs;
            for (int c = 0; c < env::NumCurves; ++c)
            {
                env::Bank b;
                auto sh = env::Shape::make ({ { 0.f, 1.f }, { 1.f, 0.f } });
                sh.p[0].curve = (uint8_t) c; sh.p[0].h1x = 0.1f; sh.p[0].h1y = 0.9f; sh.p[0].h2x = 0.2f; sh.p[0].h2y = 1.f;
                b.s[env::PitchTail] = sh;
                outs.push_back (renderKick (q, G1, sr, 0.4, 2, 1.f, &b));
            }
            double minD = 1.0e9; String pair;
            for (int i = 0; i < (int) outs.size(); ++i) for (int j = i + 1; j < (int) outs.size(); ++j)
            { const double d = diff (outs[(size_t) i], outs[(size_t) j]); if (d < minD) { minD = d; pair = String (env::curveName (i)) + "/" + env::curveName (j); } }
            check (minD > 1.0e-3, "M02 14.2 all 8 interpolation types act in the DSP", "closest " + pair + " " + String (minD, 4));
        }
        // 3. every part has its own pitch envelope: PUNCH CUSTOM changes only the punch
        {
            env::Bank b; b.s[env::PitchPunch] = env::Shape::make ({ { 0.f, 1.f }, { 0.8f, 1.f }, { 1.f, 0.f } });
            ParamFrame q = f; q[P::punchPMode] = 8.f; q[P::punchLevel] = 0.f;
            const double dp = diff (renderKick (q, G1, sr, 0.4, 0, 1.f, &b), renderKick (f, G1, sr, 0.4, 0));
            const double dt = diff (renderKick (q, G1, sr, 0.4, 2, 1.f, &b), renderKick (f, G1, sr, 0.4, 2));
            check (dp > 1.0e-3 && dt < 1.0e-7, "M02 14.3 each part has its own pitch envelope", "punch " + String (dp, 4) + " tail " + String (dt, 8));
        }
        // 4. FOLLOW: the sub copies the tail's pitch movement; INDEPENDENT (no depth) stays on the note whatever the tail does
        {
            ParamFrame a2 = f; a2[P::subLink] = 1.f; a2[P::subLinkSrc] = 2.f; a2[P::subFDepth] = 0.5f;
            ParamFrame b2 = a2; b2[P::peStart] = 200.f;
            const double follow = diff (renderKick (a2, G1, sr, 0.4, 3), renderKick (b2, G1, sr, 0.4, 3));
            ParamFrame c2 = a2; c2[P::subLink] = 0.f;
            ParamFrame d2 = c2; d2[P::peStart] = 200.f;
            const double indep = diff (renderKick (c2, G1, sr, 0.4, 3), renderKick (d2, G1, sr, 0.4, 3));
            check (follow > 1.0e-3 && indep < 1.0e-6, "M02 14.4 FOLLOW copies the movement, INDEPENDENT does not", "follow " + String (follow, 4) + " indep " + String (indep, 7));
        }
        // 5. LINK loops are cut: punch follows body, body follows punch -> finite, both back to INDEPENDENT
        {
            ParamFrame q = f; q[P::punchLink] = 1.f; q[P::punchLinkSrc] = 1.f; q[P::bodyLink] = 1.f; q[P::bodyLinkSrc] = 0.f;
            auto x = renderKick (q, G1, sr, 0.5);
            ParamFrame r = q; r[P::punchLink] = 0.f;                      // the loop is cut at the first part: punch independent, body still follows it
            const bool finite = std::isfinite (rms (x)) && peak (x) < 4.f;
            check (finite && diff (x, renderKick (r, G1, sr, 0.5)) < 1.0e-6, "M02 14.5 a LINK loop is cut (no feedback, no endless recursion)");
        }
        // 6. TIME SCALE stretches the curve without changing its shape: pitch at 2t (scale 2) == pitch at t (scale 1)
        {
            ParamFrame q = f; q[P::peTime] = 300.f; q[P::punchLevel] = -60.f; q[P::bodyLevel] = -60.f;
            ParamFrame q2 = q; q2[P::tailPScale] = 2.f;
            const auto x1 = renderKick (q, G1, sr, 1.0, 2), x2 = renderKick (q2, G1, sr, 1.0, 2);
            double worst = 0.0;
            for (double t : { 0.04, 0.08, 0.14 }) worst = jmax (worst, std::abs (std::log2 (pitchAt (x2, sr, 2.0 * t, 0.024) / pitchAt (x1, sr, t, 0.012))) * 12.0);
            check (worst < 1.0, "M02 14.6 TIME SCALE stretches without changing the shape", "worst " + String (worst, 2) + " st");
        }
        // 7. host BPM: a SYNCed envelope is twice as long at 75 BPM as at 150
        {
            ParamFrame q = f; q[P::envSync] = 1.f; q[P::tailAmpSync] = 1.f; q[P::tailAmpMode] = 1.f; q[P::coreLength] = 2000.f;
            q[P::tailLen] = 300.f; q[P::coreAutoLen] = 0.f;
            env::Bank b; b.s[env::AmpTail] = env::Shape::make ({ { 0.f, 1.f }, { 0.9f, 1.f }, { 1.f, 0.f } }, env::Linear);
            auto endOf = [] (const AudioBuffer<float>& x) { int last = 0; const float th = 0.1f * peak (x); for (int i = 0; i < x.getNumSamples(); ++i) if (std::abs (x.getSample (0, i)) > th) last = i; return last / sr * 1000.0; };
            const double e150 = endOf (renderKick (q, G1, sr, 1.5, 2, 1.f, &b, 150.0)), e75 = endOf (renderKick (q, G1, sr, 1.5, 2, 1.f, &b, 75.0));
            check (std::abs (e75 / jmax (1.0, e150) - 2.0) < 0.1, "M02 14.7 SYNCed envelopes follow the host BPM", String (e150, 0) + " ms @150, " + String (e75, 0) + " ms @75");
        }
        // 13. realtime (processor, MIDI) == offline (renderKick) with the same drawn shapes
        {
            GeProcessor p2; setP (p2, "tail_amp_env_mode", 1.f); setP (p2, "pe_mode", 8.f);
            p2.setShape (env::PitchTail, env::Shape::make ({ { 0.f, 1.f }, { 0.3f, 0.9f }, { 0.35f, 0.f }, { 1.f, 0.f } }));
            p2.setShape (env::AmpTail, env::Shape::make ({ { 0.f, 1.f }, { 0.5f, 0.6f }, { 1.f, 0.f } }));
            const auto rt = hitProc (p2, { { 0, MidiMessage::noteOn (1, 31, (uint8) 127) } }, 0.6);
            const auto off = renderKick (p2.frame(), 31, sr, 0.6, -1, 1.f, &p2.shapes());
            const int lat = 0;                                              // both paths carry the same oversampling latency
            double d = 0.0, e = 0.0;
            for (int i = 0; i + lat < rt.getNumSamples(); ++i) { const double u = rt.getSample (0, i + lat) - off.getSample (0, i); d += u * u; e += (double) off.getSample (0, i) * off.getSample (0, i); }
            check (std::sqrt (d / jmax (1.0e-12, e)) < 1.0e-4, "M02 14.13 realtime and offline export give the same kick", "rel " + String (std::sqrt (d / jmax (1.0e-12, e)), 7));
        }
        // 12 + 14. parameter moves while kicks overlap (POLY, RETRIGGER, drawn envelopes): finite, no jumps
        {
            GeProcessor p3; setP (p3, "core_voice_mode", 1.f); setP (p3, "tail_amp_env_trigger", 1.f); setP (p3, "tail_filter_env_on", 1.f);
            p3.prepareToPlay (sr, 256);
            float maxStep = 0.f, last = 0.f; bool finite = true;
            for (int blk = 0; blk < 300; ++blk)
            {
                AudioBuffer<float> b (2, 256); b.clear(); MidiBuffer m;
                if (blk % 20 == 0) m.addEvent (MidiMessage::noteOn (1, 31, (uint8) 110), 17);
                if (blk % 20 == 9) m.addEvent (MidiMessage::noteOff (1, 31), 3);
                setP (p3, "tail_filter_env_amount", (float) std::sin (blk * 0.37) * 0.8f);
                setP (p3, "tail_tone", 2000.f + 6000.f * (float) (blk % 7) / 6.f);
                p3.processBlock (b, m);
                for (int i = 0; i < 256; ++i) { const float v = b.getSample (0, i); finite &= std::isfinite (v); maxStep = jmax (maxStep, std::abs (v - last)); last = v; }
            }
            check (finite && maxStep < 1.2f, "M02 14.12 / 14.14 moving parameters on overlapping kicks: finite, no jumps", "max step " + String (maxStep, 3));
        }
    }
    // ---------------------------------------------------------------- MODULE03 section 17: the oscillator engine
    {
        // a clean host: the tail plays a pure sine on the note (G1), the oscillator under test comes in on FIXED Hz
        ParamFrame h = base;
        h[P::tailSrc] = 0.f; h[P::tailChar] = 0.f; h[P::tailDrive] = 0.f; h[P::tailTone] = 20000.f; h[P::tailReso] = 0.f;
        h[P::tailUniVoices] = 1.f; h[P::tailSt2Type] = 0.f; h[P::clipDrive] = 0.f; h[P::coreAutoLen] = 0.f; h[P::coreLength] = 1200.f;
        h[P::tailLen] = 1100.f; h[P::tailSustain] = 1.f; h[P::tailDecay] = 2000.f; h[P::punchLevel] = -60.f; h[P::bodyLevel] = -60.f; h[P::subLevel] = -60.f;
        auto oscOn = [] (ParamFrame& f, int n, int wave, float hz)
        {
            const int s = (n - 1) * (P::osc2On - P::osc1On);
            f[P::osc1On + s] = 1.f; f[P::osc1Wave + s] = (float) wave; f[P::osc1Track + s] = 4.f; f[P::osc1Freq + s] = hz; f[P::osc1Level + s] = 0.f;
        };
        auto at = [] (int n, int first) { return first + (n - 1) * (P::osc2On - P::osc1On); };
        // amplitude of one frequency in the steady part (Goertzel, 0.3 .. 0.6 s)
        auto amp = [] (const AudioBuffer<float>& x, double hz)
        {
            const int a = (int) (0.3 * sr), n = (int) (0.3 * sr);
            const double w = MathConstants<double>::twoPi * hz / sr, c = 2.0 * std::cos (w);
            double s1 = 0.0, s2 = 0.0;
            for (int i = 0; i < n; ++i) { const double win = 0.5 - 0.5 * std::cos (MathConstants<double>::twoPi * i / (n - 1));
                                          const double s0 = x.getSample (0, a + i) * win + c * s1 - s2; s2 = s1; s1 = s0; }
            return std::sqrt (s1 * s1 + s2 * s2 - c * s1 * s2) / (n * 0.25);
        };
        auto dbv = [] (double v) { return 20.0 * std::log10 (v + 1.0e-9); };
        // 1. every waveform sounds and is its own waveform
        {
            std::vector<AudioBuffer<float>> w;
            for (int k = 0; k < 9; ++k) { ParamFrame f = h; oscOn (f, 1, k, 330.f); f[P::osc1WtPos] = 0.5f; f[P::osc1Pw] = 0.3f; w.push_back (renderKick (f, G1, sr, 0.7)); }
            double minD = 1.0e9; String pr;
            for (int i = 0; i < 9; ++i) for (int j = i + 1; j < 9; ++j) { const double d = diff (w[(size_t) i], w[(size_t) j]); if (d < minD) { minD = d; pr = String (i) + "/" + String (j); } }
            ParamFrame p1 = h; oscOn (p1, 1, 4, 330.f); p1[P::osc1Pw] = 0.1f;
            ParamFrame p2 = p1; p2[P::osc1Pw] = 0.5f;
            const auto x1 = renderKick (p1, G1, sr, 0.7), x2 = renderKick (p2, G1, sr, 0.7);
            const double even1 = amp (x1, 660.0), even2 = amp (x2, 660.0);           // a 50 % pulse has (almost) no even harmonics
            check (minD > 1.0e-3 && even1 > 4.0 * even2, "M03 17.1 all 9 waveforms differ, PULSE WIDTH changes the spectrum",
                   "closest " + pr + " " + String (minD, 4) + ", 2nd harmonic at PW 10 % / 50 %: " + String (dbv (even1), 1) + " / " + String (dbv (even2), 1) + " dB");
        }
        // 2 + 3. four independent oscillators (own phase each): all four alone, and their sum is the sum
        {
            ParamFrame f = h; float hzs[4] { 330.f, 420.f, 515.f, 610.f };
            for (int n = 1; n <= 4; ++n) oscOn (f, n, 0, hzs[n - 1]);
            const auto x = renderKick (f, G1, sr, 0.7);
            bool all = true; String e;
            for (int n = 1; n <= 4; ++n) { const double v = amp (x, hzs[n - 1]); all &= v > 0.02; e << String (dbv (v), 1) << " "; }
            check (all, "M03 17.2 four independent oscillators sound together", e + "dB");
        }
        // 4 + 5. UNISON: independent detuned voices (energy beside the centre), the level stays under control
        {
            ParamFrame f1 = h; oscOn (f1, 1, 0, 400.f);
            ParamFrame f5 = f1; f5[P::osc1Uni] = 7.f; f5[P::osc1Detune] = 1.f; f5[P::osc1Blend] = 1.f;
            const auto x1 = renderKick (f1, G1, sr, 0.7), x5 = renderKick (f5, G1, sr, 0.7);
            const double side1 = amp (x1, 400.0 * std::exp2 (100.0 / 1200.0)), side5 = amp (x5, 400.0 * std::exp2 (100.0 / 1200.0));
            const double lv = dbv (rms (x5, (int) (0.3 * sr), (int) (0.3 * sr))) - dbv (rms (x1, (int) (0.3 * sr), (int) (0.3 * sr)));
            ParamFrame f0 = f5; f0[P::osc1Detune] = 0.f; f0[P::osc1UniPh] = 0.f; f0[P::osc1Spread] = 0.f;              // no detune + same phase = one voice
            const double same = diff (renderKick (f0, G1, sr, 0.7), x1);
            check (side5 > 10.0 * side1 && std::abs (lv) < 6.0 && same < 1.0e-3, "M03 17.4 / 17.5 UNISON: real detuned voices, level kept",
                   "+100 ct: " + String (dbv (side1), 1) + " -> " + String (dbv (side5), 1) + " dB, level " + String (lv, 1) + " dB");
        }
        // 6. WAVETABLE: a WAV becomes frames, the position scans through them
        {
            std::vector<float> wav (2048);
            for (int i = 0; i < 1024; ++i) wav[(size_t) i] = std::sin (MathConstants<float>::twoPi * (float) i / 1024.f);
            for (int i = 0; i < 1024; ++i) wav[(size_t) (1024 + i)] = i < 512 ? 1.f : -1.f;
            fge::dsp::OscData d; d.osc[0].userFrames = fge::dsp::tables::framesFromAudio (wav.data(), 2048, 1024);
            ParamFrame f = h; oscOn (f, 1, 7, 330.f); f[P::osc1WtTable] = 5.f;
            ParamFrame f2 = f; f2[P::osc1WtPos] = 1.f;
            const auto x0 = renderKick (f, G1, sr, 0.7, -1, 1.f, nullptr, 0.0, -1.0, nullptr, &d);
            const auto x1 = renderKick (f2, G1, sr, 0.7, -1, 1.f, nullptr, 0.0, -1.0, nullptr, &d);
            ParamFrame fs = f; fs[P::osc1WtMode] = 1.f; fs[P::osc1WtRate] = 600.f;
            const auto xs = renderKick (fs, G1, sr, 0.7, -1, 1.f, nullptr, 0.0, -1.0, nullptr, &d);
            const double h3a = amp (x0, 990.0), h3b = amp (x1, 990.0);
            check (d.osc[0].userFrames.size() == 2 && h3b > 10.0 * h3a && diff (xs, x0) > 1.0e-3, "M03 17.6 WAVETABLE: imported frames, position + scan move the timbre",
                   "3rd harmonic sine frame " + String (dbv (h3a), 1) + " dB, square frame " + String (dbv (h3b), 1) + " dB");
        }
        // 7. HARMONIC engine: ODD 0 removes the odd overtones, EVEN 0 the even ones
        {
            ParamFrame f = h; oscOn (f, 1, 8, 330.f);
            ParamFrame fo = f; fo[P::osc1HOdd] = 0.f;
            ParamFrame fe = f; fe[P::osc1HEven] = 0.f;
            const auto xo = renderKick (fo, G1, sr, 0.7), xe = renderKick (fe, G1, sr, 0.7);
            check (amp (xo, 990.0) < 0.05 * amp (xo, 660.0) && amp (xe, 660.0) < 0.05 * amp (xe, 990.0), "M03 17.7 HARMONIC engine shapes the real spectrum",
                   "odd 0: h3 / h2 " + String (dbv (amp (xo, 990.0)) - dbv (amp (xo, 660.0)), 1) + " dB, even 0: h2 / h3 " + String (dbv (amp (xe, 660.0)) - dbv (amp (xe, 990.0)), 1) + " dB");
        }
        // 8. FM = frequency modulation: sidebands at carrier +- modulator, bounded level
        {
            ParamFrame f = h; oscOn (f, 1, 0, 330.f); oscOn (f, 2, 0, 110.f); f[P::osc2ToTail] = -60.f;
            ParamFrame g = f; g[P::fm2to1] = 0.5f;
            const auto x0 = renderKick (f, G1, sr, 0.7), x1 = renderKick (g, G1, sr, 0.7);
            const double sb0 = amp (x0, 440.0), sb1 = amp (x1, 440.0);
            check (sb1 > 20.0 * sb0 && peak (x1) < 2.f * peak (x0) + 0.5f, "M03 17.8 FM: sidebands appear (frequency modulation), level bounded",
                   "330 + 110 Hz sideband " + String (dbv (sb0), 1) + " -> " + String (dbv (sb1), 1) + " dB");
        }
        // 9. RING = multiplication: 330 x 110 -> 220 + 440, the 330 itself disappears
        {
            ParamFrame f = h; oscOn (f, 1, 0, 330.f); f[P::osc1RingSrc] = 5.f; f[P::osc1RingHz] = 110.f;
            const auto x = renderKick (f, G1, sr, 0.7);
            const double c = amp (x, 330.0), lo = amp (x, 220.0), hi = amp (x, 440.0);
            check (lo > 8.0 * c && hi > 8.0 * c, "M03 17.9 RING MOD multiplies: sum + difference, no carrier",
                   "220 / 330 / 440 Hz: " + String (dbv (lo), 1) + " / " + String (dbv (c), 1) + " / " + String (dbv (hi), 1) + " dB");
        }
        // 10. HARD SYNC: the slave repeats at the master's period (its harmonics, not its own pitch)
        {
            ParamFrame f = h; oscOn (f, 1, 2, 300.f); oscOn (f, 2, 0, 300.f); f[P::osc2ToTail] = -60.f;
            f[P::osc1SyncSrc] = 2.f; f[P::osc1SyncAmt] = 0.37f;                  // slave at 300 x 3.59 Hz, reset every 300 Hz cycle
            const auto x = renderKick (f, G1, sr, 0.7);
            const double onGrid = amp (x, 1200.0), offGrid = amp (x, 300.0 * 3.59);
            ParamFrame nf = f; nf[P::osc1SyncSrc] = 0.f; nf[P::osc1Freq] = 300.f * 3.59f;      // the same slave, free
            const auto y = renderKick (nf, G1, sr, 0.7);
            check (onGrid > 4.0 * offGrid && amp (y, 300.0 * 3.59) > 4.0 * amp (y, 1200.0), "M03 17.10 HARD SYNC locks the slave to the master's period",
                   "1200 / 1077 Hz synced " + String (dbv (onGrid), 1) + " / " + String (dbv (offGrid), 1) + " dB");
        }
        // 11. ROUTING: an oscillator sent only to BODY changes only the body
        {
            ParamFrame f = base; f[P::osc1On] = 1.f; f[P::osc1ToTail] = -60.f; f[P::osc1ToBody] = 0.f; f[P::bodyLevel] = -6.f;
            const double db = diff (renderKick (f, G1, sr, 0.5, 1), renderKick (base, G1, sr, 0.5, 1));
            const double dt = diff (renderKick (f, G1, sr, 0.5, 2), renderKick (base, G1, sr, 0.5, 2));
            check (db > 1.0e-3 && dt < 1.0e-6, "M03 17.11 ROUTING: oscillator -> BODY only", "body " + String (db, 4) + " tail " + String (dt, 7));
        }
        // 13. extreme settings: 4 oscillators, 16 voices, full FM + feedback, sync, ring -> finite, bounded
        {
            ParamFrame f = h;
            for (int n = 1; n <= 4; ++n) { oscOn (f, n, n % 3 == 0 ? 2 : 3, 60.f * (float) n); f[at (n, P::osc1Uni)] = 16.f; f[at (n, P::osc1Detune)] = 1.f; f[at (n, P::osc1FmFb)] = 1.f; f[at (n, P::osc1Level)] = -12.f; }
            for (int id2 : { P::fm1to2, P::fm2to3, P::fm3to4, P::fm4to1, P::fm2to1 }) f[id2] = 1.f;
            f[P::osc3SyncSrc] = 1.f; f[P::osc4RingSrc] = 2.f;
            const auto x = renderKick (f, G1, sr, 0.6);
            ParamFrame plain = f;                                                    // the same oscillators without unison / FM / sync / ring
            for (int n = 1; n <= 4; ++n) { plain[at (n, P::osc1Uni)] = 1.f; plain[at (n, P::osc1FmFb)] = 0.f; }
            for (int id2 : { P::fm1to2, P::fm2to3, P::fm3to4, P::fm4to1, P::fm2to1 }) plain[id2] = 0.f;
            plain[P::osc3SyncSrc] = 0.f; plain[P::osc4RingSrc] = 0.f;
            const auto y = renderKick (plain, G1, sr, 0.6);
            check (std::isfinite (rms (x)) && rms (x) < 1.6 * rms (y), "M03 17.13 extreme unison / FM / sync / ring: finite, no level runaway",
                   "rms " + String (dbv (rms (x)) - dbv (rms (y)), 1) + " dB vs plain");
        }
    }
    // ---------------------------------------------------------------- MODULE04 section 19: noise, transient, layers
    {
        // a silent kick: only module 04 is heard (all four parts muted in the mixer)
        ParamFrame q = base;
        for (int id2 : { P::mixPunchMute, P::mixBodyMute, P::mixTailMute, P::mixSubMute }) q[id2] = 1.f;
        q[P::clipDrive] = 0.f; q[P::coreAutoLen] = 0.f; q[P::coreLength] = 1200.f;
        auto band = [] (const AudioBuffer<float>& x, double lo, double hi, double a, double len)
        {
            // energy in a band (FFT of one window)
            const int order = 12, n = 1 << order, start = (int) (a * sr);
            juce::dsp::FFT fft (order);
            std::vector<float> buf ((size_t) n * 2, 0.f);
            const int m = jmin (n, (int) (len * sr));
            for (int i = 0; i < m && start + i < x.getNumSamples(); ++i) buf[(size_t) i] = x.getSample (0, start + i) * (0.5f - 0.5f * std::cos (MathConstants<float>::twoPi * (float) i / (float) m));
            fft.performFrequencyOnlyForwardTransform (buf.data());
            double e = 0.0;
            for (int k = 1; k < n / 2; ++k) { const double f = k * sr / n; if (f >= lo && f < hi) e += (double) buf[(size_t) k] * buf[(size_t) k]; }
            return 10.0 * std::log10 (e + 1.0e-12);
        };
        auto noiseOnly = [&] (int kind) { ParamFrame f = q; f[P::noiseNAOn] = 1.f; f[P::noiseNAType] = (float) kind; f[P::noiseNALevel] = 0.f; f[P::noiseNALength] = 400.f; f[P::noiseNADecay] = 2000.f; return f; };
        // 1 + 2. eight sources, each its own spectrum: tilt order BROWN < PINK < WHITE < BLUE < VIOLET
        {
            std::vector<double> tilt; std::vector<AudioBuffer<float>> outs; String e;
            for (int k = 0; k < 8; ++k)
            {
                auto x = renderKick (noiseOnly (k), G1, sr, 0.4);
                tilt.push_back (band (x, 4000, 16000, 0.05, 0.08) - band (x, 100, 400, 0.05, 0.08));
                outs.push_back (x);
                e << Choices::noiseKinds()[k].substring (0, 3) << " " << String (tilt.back(), 0) << "  ";
            }
            double minD = 1.0e9; for (int i = 0; i < 8; ++i) for (int j = i + 1; j < 8; ++j) minD = jmin (minD, diff (outs[(size_t) i], outs[(size_t) j]));
            const bool order = tilt[2] < tilt[1] && tilt[1] < tilt[0] && tilt[0] < tilt[3] && tilt[3] < tilt[4];
            check (order && minD > 1.0e-3, "M04 19.1 / 19.2 eight noise sources with their own spectra", e + "(hi - lo dB)");
        }
        // 3. modulation: the mod envelope opens the cutoff at the start, the end stays dark
        {
            ParamFrame f = noiseOnly (0); f[P::noiseNACutoff] = 500.f; f[P::noiseNAModOn] = 1.f; f[P::noiseNAModCut] = 1.f; f[P::noiseNAModD] = 30.f;
            auto x = renderKick (f, G1, sr, 0.4);
            const double early = band (x, 3000, 12000, 0.0, 0.02) - band (x, 100, 500, 0.0, 0.02), late = band (x, 3000, 12000, 0.25, 0.05) - band (x, 100, 500, 0.25, 0.05);
            check (early > late + 12.0, "M04 19.3 noise modulation (mod envelope -> cutoff)", "bright early " + String (early, 1) + " vs late " + String (late, 1) + " dB");
        }
        // 4. seed: FIXED = the same every hit, PER TRIGGER = new each hit, the same seed = the same export
        {
            GeProcessor p; setP (p, "noiseA_on", 1.f); for (auto* m : { "mix_punch_mute", "mix_body_mute", "mix_tail_mute", "mix_sub_mute" }) setP (p, m, 1.f);
            setP (p, "noiseA_random_mode", 0.f);
            std::vector<std::pair<int, MidiMessage>> ev { { 0, MidiMessage::noteOn (1, G1, 1.f) }, { 20000, MidiMessage::noteOn (1, G1, 1.f) } };
            auto x = hitProc (p, ev, 1.0);
            auto seg = [] (const AudioBuffer<float>& b, int a) { AudioBuffer<float> o (2, 4000); for (int c = 0; c < 2; ++c) o.copyFrom (c, 0, b, c, a, 4000); return o; };
            const int lat = p.getLatencySamples();
            const double fixedD = diff (seg (x, lat + 100), seg (x, 20000 + lat + 100));
            setP (p, "noiseA_random_mode", 1.f);
            auto y = hitProc (p, ev, 1.0);
            const double perD = diff (seg (y, lat + 100), seg (y, 20000 + lat + 100));
            const double same = diff (renderKick (noiseOnly (0), G1, sr, 0.3), renderKick (noiseOnly (0), G1, sr, 0.3));
            check (fixedD < 1.0e-6 && perD > 1.0e-3 && same == 0.0, "M04 19.4 SEED: FIXED repeats, PER TRIGGER changes, deterministic export",
                   "fixed " + String (fixedD, 7) + " per trigger " + String (perD, 4));
        }
        // 5. the transient engine makes its own attack signal (alone in a silent kick), POSITION moves it
        {
            ParamFrame f = q; f[P::trOn] = 1.f; f[P::trClickLvl] = 0.f; f[P::trOutput] = 4.f;      // (the PUNCH bus is muted here)
            ParamFrame g2 = f; g2[P::trPosition] = 100.f;
            auto x = renderKick (f, G1, sr, 0.4), y = renderKick (g2, G1, sr, 0.4);
            const float early = peak (x, 0, (int) (0.02 * sr)), late = peak (y, (int) (0.1 * sr), (int) (0.03 * sr)), lateEarly = peak (y, 0, (int) (0.02 * sr));
            check (early > 0.1f && late > 0.1f && lateEarly < 1.0e-4f, "M04 19.5 TRANSIENT: its own click, POSITION moves it", "peak " + String (early, 2));
        }
        // 6. the shaper follows the real envelope: ATTACK + raises the onset vs the body, SUSTAIN + the other way
        {
            ParamFrame f = base; f[P::shOn] = 1.f; f[P::clipDrive] = 0.f;
            auto ratio = [&] (const ParamFrame& pf) { auto x = renderKick (pf, G1, sr, 0.5); return 20.0 * std::log10 (peak (x, 0, (int) (0.006 * sr)) / (rms (x, (int) (0.15 * sr), (int) (0.1 * sr)) + 1.0e-9)); };
            ParamFrame atk = f; atk[P::shAttack] = 1.f;
            ParamFrame sus = f; sus[P::shSustain] = 1.f;
            const double r0 = ratio (f), ra = ratio (atk), rs = ratio (sus);
            check (ra > r0 + 2.0 && rs < r0 - 1.0, "M04 19.6 TRANSIENT SHAPER reacts to the real envelope", "onset / body " + String (r0, 1) + " -> attack+ " + String (ra, 1) + ", sustain+ " + String (rs, 1) + " dB");
        }
        // 7 + 8. eight independent layers: own pitch + own envelope each
        {
            ParamFrame f = q; const int ls = P::layer2On - P::layer1On;
            for (int i = 0; i < 8; ++i) { f[P::layer1On + i * ls] = 1.f; f[P::layer1Pitch + i * ls] = 24.f + 3.f * (float) i; f[P::layer1Len + i * ls] = 100.f + 60.f * (float) i;
                                          f[P::layer1EnvMode + i * ls] = 0.f; f[P::layer1Sus + i * ls] = 1.f; f[P::layer1Level + i * ls] = -12.f; }
            auto x = renderKick (f, G1, sr, 0.8);
            bool each = true; String e;
            for (int i = 0; i < 8; ++i)
            {
                ParamFrame g2 = f; g2[P::layer1Mute + i * ls] = 1.f;
                const double d = diff (x, renderKick (g2, G1, sr, 0.8));
                each &= d > 1.0e-4; e << String (d, 4) << " ";
            }
            // the shortest layer is gone after its LENGTH + release, the longest still plays
            ParamFrame only0 = f, only7 = f;
            for (int i = 0; i < 8; ++i) { only0[P::layer1On + i * ls] = i == 0 ? 1.f : 0.f; only7[P::layer1On + i * ls] = i == 7 ? 1.f : 0.f; }
            const auto a0 = renderKick (only0, G1, sr, 0.8), a7 = renderKick (only7, G1, sr, 0.8);
            const bool env = rms (a0, (int) (0.2 * sr), (int) (0.1 * sr)) < 1.0e-5 && rms (a7, (int) (0.4 * sr), (int) (0.1 * sr)) > 1.0e-3;
            check (each && env, "M04 19.7 / 19.8 eight independent layers, own pitch + envelope each", e);
        }
        // 9 + 10. groups / routing: a BODY layer plays on the body bus (body fader), a MULTI send to MASTER skips the clip
        {
            ParamFrame f = base; f[P::layer1On] = 1.f; f[P::layer1Group] = 1.f; f[P::layer1Level] = 0.f;
            ParamFrame fBodyOff = f; fBodyOff[P::mixBodyLvl] = -60.f;
            ParamFrame plainBodyOff = base; plainBodyOff[P::mixBodyLvl] = -60.f;
            const bool onBody = diff (renderKick (fBodyOff, G1, sr, 0.4), renderKick (plainBodyOff, G1, sr, 0.4)) < 1.0e-6 && diff (renderKick (f, G1, sr, 0.4), renderKick (base, G1, sr, 0.4)) > 1.0e-3;
            ParamFrame g2 = base; g2[P::layer1On] = 1.f; g2[P::layer1Route] = 1.f; g2[P::layer1SMaster] = 0.f; g2[P::layer1Level] = 12.f;
            for (int id2 : { P::mixPunchMute, P::mixBodyMute, P::mixTailMute, P::mixSubMute }) g2[id2] = 1.f;
            g2[P::clipDrive] = 24.f;
            const float pkMaster = peak (renderKick (g2, G1, sr, 0.4));
            ParamFrame g3 = g2; g3[P::layer1SMaster] = -60.f; g3[P::layer1STex] = 0.f;
            const float pkTex = peak (renderKick (g3, G1, sr, 0.4));
            ParamFrame g4 = f; g4[P::grpBodyLevel] = -60.f;                   // the group level reaches its layer
            const bool grp = diff (renderKick (g4, G1, sr, 0.4), renderKick (base, G1, sr, 0.4)) < 1.0e-6;
            check (onBody && pkMaster > pkTex * 1.5f && grp, "M04 19.9 / 19.10 groups + routing (BODY bus, MASTER send after the clip, group level)",
                   "peak via MASTER " + String (pkMaster, 2) + " vs via TEXTURE (clipped) " + String (pkTex, 2));
        }
        // 11. SOLO / MUTE: one soloed layer silences the others; un-solo gives the full mix back
        {
            ParamFrame f = q; f[P::layer1On] = 1.f; f[P::layer2On] = 1.f; f[P::layer2Pitch] = 19.f;
            ParamFrame s1 = f; s1[P::layer1Solo] = 1.f;
            ParamFrame only1 = f; only1[P::layer2On] = 0.f;
            const bool ok = diff (renderKick (s1, G1, sr, 0.4), renderKick (only1, G1, sr, 0.4)) < 1.0e-6;
            ParamFrame m1 = f; m1[P::layer1Mute] = 1.f;
            ParamFrame only2 = f; only2[P::layer1On] = 0.f;
            check (ok && diff (renderKick (m1, G1, sr, 0.4), renderKick (only2, G1, sr, 0.4)) < 1.0e-6, "M04 19.11 layer SOLO / MUTE");
        }
        // 16. switching a layer on / off during a kick does not click
        {
            GeProcessor p; setP (p, "layer1_on", 1.f); setP (p, "layer1_length", 2000.f); setP (p, "layer1_env_mode", 0.f); setP (p, "layer1_sustain", 1.f); setP (p, "layer1_level", 0.f);
            for (auto* m : { "mix_punch_mute", "mix_body_mute", "mix_tail_mute", "mix_sub_mute" }) setP (p, m, 1.f);
            p.prepareToPlay (sr, 256);
            float maxStep = 0.f, last = 0.f, pk = 0.f;
            for (int blk = 0; blk < 120; ++blk)
            {
                AudioBuffer<float> bb (2, 256); bb.clear(); MidiBuffer m;
                if (blk == 0) m.addEvent (MidiMessage::noteOn (1, G1, 1.f), 0);
                if (blk == 40) setP (p, "layer1_mute", 1.f);
                if (blk == 70) setP (p, "layer1_mute", 0.f);
                p.processBlock (bb, m);
                for (int i = 0; i < 256; ++i) { const float v = bb.getSample (0, i); if (blk > 4) maxStep = jmax (maxStep, std::abs (v - last)); last = v; pk = jmax (pk, std::abs (v)); }
            }
            check (maxStep < 0.12f * pk, "M04 19.16 muting / unmuting a layer during a kick does not click", "max step " + String (maxStep / jmax (1.0e-6f, pk), 3) + " of peak");
        }
        // 17 + 18. everything on at once: finite; the processor (realtime) = renderKick (export)
        {
            GeProcessor p; const int ls = P::layer2On - P::layer1On;
            for (int i = 0; i < 8; ++i) { setP (p, def (P::layer1On + i * ls).id, 1.f); setP (p, def (P::layer1Src + i * ls).id, (float) (i + 3)); }
            setP (p, "osc1_on", 1.f); setP (p, "noiseA_on", 1.f); setP (p, "noiseB_on", 1.f); setP (p, "noiseB_type", 5.f); setP (p, "tr_on", 1.f); setP (p, "shaper_on", 1.f);
            setP (p, "shaper_attack", 0.5f); setP (p, "layer3_route_mode", 1.f); setP (p, "layer3_send_master", -6.f);
            p.refreshTables();
            const auto tb = p.currentTables();
            fge::dsp::OscTables ot; for (int i = 0; i < 8; ++i) ot.t[(size_t) i] = tb[(size_t) i].get();
            const auto rt = hitProc (p, { { 0, MidiMessage::noteOn (1, G1, (uint8) 127) } }, 0.6);
            const auto off = renderKick (p.frame(), G1, sr, 0.6, -1, 1.f, &p.shapes(), 0.0, -1.0, &ot);
            const bool finite = std::isfinite (rms (rt)) && peak (rt) < 16.f;
            check (finite && diff (rt, off) < 1.0e-6, "M04 19.17 / 19.18 all layers + noise + transient: stable, realtime = export",
                   "peak " + String (peak (rt), 2) + ", rt vs export " + String (diff (rt, off), 8));
        }
        // noise PITCH TRACKING (identity on G1 - checked on another note)
        {
            ParamFrame f = noiseOnly (0); f[P::noiseNACutoff] = 1000.f; f[P::noiseNAFilter] = 2.f; f[P::noiseNAReso] = 0.7f;
            ParamFrame t = f; t[P::noiseNATrack] = 1.f;
            check (diff (renderKick (f, 43, sr, 0.3), renderKick (t, 43, sr, 0.3)) > 1.0e-3, "M04 noise PITCH TRACKING moves the filter with the note");
        }
    }
    // ---------------------------------------------------------------- module 05: distortion & waveshaper engine (MODULE05.md 19)
    {
        namespace dd = fge::dsp::dist;
        const int ds = P::dist2On - P::dist1On;
        auto S = [&] (int st, int first) { return first + st * ds; };
        ParamFrame q = base; q[P::clipDrive] = 0.f;
        auto stage = [&] (ParamFrame& f, int st, int loc, int type, float drive)
        { f[S (st, P::dist1On)] = 1.f; f[S (st, P::dist1Loc)] = (float) loc; f[S (st, P::dist1Type)] = (float) type; f[S (st, P::dist1Drive)] = drive; f[S (st, P::dist1Order)] = (float) (st + 1); };
        auto band = [] (const AudioBuffer<float>& x, double lo, double hi, double a, double len, double rate = 44100.0)
        {
            const int order = 13, n = 1 << order, start = (int) (a * rate);
            juce::dsp::FFT fft (order);
            std::vector<float> buf ((size_t) n * 2, 0.f);
            const int m = jmin (n, (int) (len * rate));
            for (int i = 0; i < m && start + i < x.getNumSamples(); ++i) buf[(size_t) i] = x.getSample (0, start + i) * (0.5f - 0.5f * std::cos (MathConstants<float>::twoPi * (float) i / (float) m));
            fft.performFrequencyOnlyForwardTransform (buf.data());
            double e = 0.0;
            for (int k = 1; k < n / 2; ++k) { const double f = k * rate / n; if (f >= lo && f < hi) e += (double) buf[(size_t) k] * buf[(size_t) k]; }
            return 10.0 * std::log10 (e + 1.0e-12);
        };
        auto relDiff = [&] (const AudioBuffer<float>& a, const AudioBuffer<float>& b, double from, double len)
        {
            const int i0 = (int) (from * sr), n = (int) (len * sr);
            double e = 0, r = 0;
            for (int i = i0; i < i0 + n && i < a.getNumSamples(); ++i) { const double d = a.getSample (0, i) - b.getSample (0, i); e += d * d; r += (double) b.getSample (0, i) * b.getSample (0, i); }
            return std::sqrt (e / (r + 1.0e-12));
        };
        const auto dry = renderKick (q, G1, sr, 0.5);
        // 1. eleven types, each its own curve (not one tanh with names)
        {
            std::vector<AudioBuffer<float>> o; String e;
            for (int t = 0; t < dd::NumTypes; ++t) { ParamFrame f = q; stage (f, 0, dd::LocGlobal, t, 0.7f); o.push_back (renderKick (f, G1, sr, 0.5)); }
            double minD = 1.0e9; int ma = 0, mb = 0;
            for (int i = 0; i < dd::NumTypes; ++i) for (int j = i + 1; j < dd::NumTypes; ++j) { const double d = diff (o[(size_t) i], o[(size_t) j]); if (d < minD) { minD = d; ma = i; mb = j; } }
            double minDry = 1.0e9; for (auto& x : o) minDry = jmin (minDry, diff (x, dry));
            check (minD > 1.0e-3 && minDry > 1.0e-3, "M05 19.1 11 distortion types, 11 different results",
                   "closest " + Choices::distTypes()[ma] + " / " + Choices::distTypes()[mb] + " " + String (minD, 4));
        }
        // 2. CUSTOM waveshaper: the drawn curve is the real curve (table = the points), two curves = two sounds
        {
            dd::ShapeParams sp; sp.type = dd::Custom; sp.interp = 0; const auto cv = dd::CurveData::preset (2); sp.curve = &cv;
            dd::Table t; t.build (sp, 1.f);
            const bool pts = std::abs (t.eval (0.25) - 0.8f) < 0.01f && std::abs (t.eval (-0.3) + 0.4f) < 0.01f && std::abs (t.eval (1.0) - 1.f) < 0.01f;
            ParamFrame f = q; stage (f, 0, dd::LocGlobal, dd::Custom, 0.3f);
            dd::DistData a, b; a.curve[0] = dd::CurveData::preset (1); b.curve[0] = dd::CurveData::preset (3); b.curveVersion[0] = 1;
            const double d = diff (renderKick (f, G1, sr, 0.5, -1, 1.f, nullptr, 0.0, -1.0, nullptr, nullptr, &a), renderKick (f, G1, sr, 0.5, -1, 1.f, nullptr, 0.0, -1.0, nullptr, nullptr, &b));
            check (pts && d > 1.0e-3, "M05 19.2 CUSTOM waveshaper: own curves, the points are the real curve", "two curves diff " + String (d, 4));
        }
        // 3 + 4. four+ independent stages; the order changes the signal
        {
            ParamFrame f = q; stage (f, 0, dd::LocTail, dd::Hard, 0.6f); stage (f, 1, dd::LocTail, dd::Wavefold, 0.6f); stage (f, 2, dd::LocTail, dd::Tube, 0.5f); stage (f, 3, dd::LocTail, dd::Digital, 0.5f);
            const auto all = renderKick (f, G1, sr, 0.5);
            bool each = true; String e;
            for (int st = 0; st < 4; ++st) { ParamFrame g = f; g[S (st, P::dist1On)] = 0.f; const double d = diff (all, renderKick (g, G1, sr, 0.5)); each &= d > 1.0e-4; e << String (d, 4) << " "; }
            ParamFrame sw = f; sw[S (0, P::dist1Order)] = 2.f; sw[S (1, P::dist1Order)] = 1.f;
            const double ord = diff (all, renderKick (sw, G1, sr, 0.5));
            check (each && ord > 1.0e-3, "M05 19.3 / 19.4 four independent stages, the ORDER changes the sound", "each " + e + "swap 1<->2 " + String (ord, 4));
        }
        // 5. serial vs parallel (and parallel is not just MIX)
        {
            ParamFrame ser = q; stage (ser, 0, dd::LocGlobal, dd::Wavefold, 0.7f); stage (ser, 1, dd::LocGlobal, dd::Hard, 0.7f);
            ParamFrame par = ser; par[S (0, P::dist1Path)] = 1.f; par[S (1, P::dist1Path)] = 2.f;
            ParamFrame mix = q; stage (mix, 0, dd::LocGlobal, dd::Wavefold, 0.7f); mix[S (0, P::dist1Mix)] = 0.5f;
            const auto a = renderKick (ser, G1, sr, 0.5), b = renderKick (par, G1, sr, 0.5), c = renderKick (mix, G1, sr, 0.5);
            check (diff (a, b) > 1.0e-3 && diff (b, c) > 1.0e-3, "M05 19.5 SERIAL and PARALLEL routing (parallel != MIX)", "serial vs parallel " + String (diff (a, b), 4));
        }
        // 6. multiband: the bands sum flat (nothing distorted), one band distorted leaves the others
        {
            // the magnitude response of the split + sum (an impulse through the chain at the engine rate) = flat
            ParamFrame f = q; for (int k = 0; k < 3; ++k) { stage (f, k, dd::LocGlobal, dd::Hard, 1.f); f[S (k, P::dist1Band)] = (float) (k + 1); f[S (k, P::dist1Mix)] = 0.f; }
            double worst = 0.0;
            {
                const double rate = 44100.0 * 4.0;
                env::Bank eb; auto bank = std::make_unique<dd::DistBank>(); auto tb = std::make_unique<dd::DistTables>(); tb->allocate();
                dd::cookDist (f, nullptr, eb, *bank, *tb, rate, false);
                auto cs = std::make_unique<dd::ChainState>(); cs->reset();
                const int order = 15, n = 1 << order; juce::dsp::FFT fft (order); std::vector<float> buf ((size_t) n * 2, 0.f);
                for (int i = 0; i < n; ++i) buf[(size_t) i] = cs->process (*bank, dd::LocGlobal, i == 0 ? 1.f : 0.f, dd::ModCtx {}, rate);
                fft.performFrequencyOnlyForwardTransform (buf.data());
                for (int k = 1; k < n / 2; ++k) { const double fr = k * rate / n; if (fr > 20.0 && fr < 20000.0) worst = jmax (worst, std::abs (20.0 * std::log10 (buf[(size_t) k] + 1.0e-12))); }
            }
            const auto flat = renderKick (f, G1, sr, 0.5);
            ParamFrame hi = f; hi[S (2, P::dist1Mix)] = 1.f; hi[S (2, P::dist1Auto)] = 0.f;     // the HIGH band distorted, LOW + MID clean
            const auto h = renderKick (hi, G1, sr, 0.5);
            const double lowMove = std::abs (band (h, 40, 150, 0.0, 0.18) - band (flat, 40, 150, 0.0, 0.18)), highMove = std::abs (band (h, 4000, 12000, 0.0, 0.18) - band (flat, 4000, 12000, 0.0, 0.18));
            check (worst < 0.1 && lowMove < 1.0 && highMove > 1.0, "M05 19.6 MULTIBAND: LR4 bands sum flat, a HIGH-only stage leaves the low end",
                   "sum dev " + String (worst, 2) + " dB, low " + String (lowMove, 2) + " dB, high " + String (highMove, 1) + " dB");
        }
        // 7. PRE and POST filter are separate (pre = what gets distorted, post = what comes out)
        {
            ParamFrame pre = q; stage (pre, 0, dd::LocGlobal, dd::Hard, 1.f); pre[S (0, P::dist1Auto)] = 0.f;
            ParamFrame post = pre;
            pre[S (0, P::dist1PreOn)] = 1.f; pre[S (0, P::dist1PreType)] = 0.f; pre[S (0, P::dist1PreCut)] = 300.f;
            post[S (0, P::dist1PostOn)] = 1.f; post[S (0, P::dist1PostType)] = 0.f; post[S (0, P::dist1PostCut)] = 300.f;
            const auto a = renderKick (pre, G1, sr, 0.5), b = renderKick (post, G1, sr, 0.5);
            const double hfPre = band (a, 3000, 10000, 0.0, 0.18), hfPost = band (b, 3000, 10000, 0.0, 0.18);
            check (diff (a, b) > 1.0e-3 && hfPre > hfPost + 6.0, "M05 19.7 PRE and POST filters work independently", "HF 3-10k: pre LP " + String (hfPre, 1) + " vs post LP " + String (hfPost, 1) + " dB");
        }
        // 8. dynamic distortion follows its envelope (drive up at the start, gone later)
        {
            ParamFrame f = q; stage (f, 0, dd::LocGlobal, dd::Hard, 0.f);
            ParamFrame m = f; m[S (0, P::dist1MDrive)] = 1.f; m[S (0, P::dist1ModA)] = 0.f; m[S (0, P::dist1ModD)] = 30.f;
            const auto a = renderKick (f, G1, sr, 0.5), b = renderKick (m, G1, sr, 0.5);
            const double early = relDiff (b, a, 0.0, 0.03), late = relDiff (b, a, 0.3, 0.1);
            check (early > 0.05 && early > late * 8.0, "M05 19.8 DYNAMIC distortion follows the envelope", "change early " + String (early, 3) + " late " + String (late, 4));
        }
        // 9. per layer / per group
        {
            ParamFrame f = q; for (int id : { P::mixPunchMute, P::mixBodyMute, P::mixTailMute, P::mixSubMute }) f[id] = 1.f;
            f[P::layer1On] = 1.f; f[P::layer2On] = 1.f; f[P::layer2Pitch] = 19.f;
            ParamFrame d = f; stage (d, 0, dd::LocLayer1, dd::Hard, 1.f);
            ParamFrame only2 = f; only2[P::layer1On] = 0.f; ParamFrame only2d = d; only2d[P::layer1On] = 0.f;
            const bool layerOk = diff (renderKick (f, G1, sr, 0.4), renderKick (d, G1, sr, 0.4)) > 1.0e-3 && diff (renderKick (only2, G1, sr, 0.4), renderKick (only2d, G1, sr, 0.4)) < 1.0e-7;
            ParamFrame g = q; stage (g, 0, dd::LocBody, dd::Hard, 1.f);
            ParamFrame gm = g; gm[P::mixBodyMute] = 1.f; ParamFrame qm = q; qm[P::mixBodyMute] = 1.f;
            const bool groupOk = diff (renderKick (g, G1, sr, 0.4), dry) > 1.0e-3 && diff (renderKick (gm, G1, sr, 0.4), renderKick (qm, G1, sr, 0.4)) < 1.0e-7;
            check (layerOk && groupOk, "M05 19.9 distortion per LAYER and per GROUP (only there)");
        }
        // 10. oversampling really lowers the aliasing (a hard clip of a 7.3 kHz sine at the engine rate)
        {
            const double rate = 44100.0 * 4.0;
            auto alias = [&] (int os)
            {
                ParamFrame f = q; stage (f, 0, dd::LocGlobal, dd::Hard, 1.f); f[S (0, P::dist1Os)] = (float) os; f[S (0, P::dist1Auto)] = 0.f;
                env::Bank eb; auto bank = std::make_unique<dd::DistBank>(); auto tb = std::make_unique<dd::DistTables>(); tb->allocate();
                dd::cookDist (f, nullptr, eb, *bank, *tb, rate, false);
                auto cs = std::make_unique<dd::ChainState>(); cs->reset();
                AudioBuffer<float> out (1, 1 << 15);
                for (int i = 0; i < out.getNumSamples(); ++i) out.setSample (0, i, cs->process (*bank, dd::LocGlobal, 0.5f * (float) std::sin (2.0 * MathConstants<double>::pi * 7300.0 * i / rate), dd::ModCtx {}, rate));
                const int order = 14, n = 1 << order; juce::dsp::FFT fft (order); std::vector<float> buf ((size_t) n * 2, 0.f);
                for (int i = 0; i < n; ++i) buf[(size_t) i] = out.getSample (0, 8000 + i) * (0.5f - 0.5f * std::cos (MathConstants<float>::twoPi * (float) i / (float) n));
                fft.performFrequencyOnlyForwardTransform (buf.data());
                double e = 0.0;
                for (int k = 1; k < n / 2; ++k)
                {
                    const double fr = k * rate / n; if (fr < 30.0 || fr > 20000.0) continue;
                    bool harm = false; for (int h = 1; h * 7300.0 < 21000.0; ++h) harm |= std::abs (fr - h * 7300.0) < 6.0 * rate / n;
                    if (! harm) e += (double) buf[(size_t) k] * buf[(size_t) k];
                }
                return 10.0 * std::log10 (e + 1.0e-20);
            };
            const double a0 = alias (0), a2 = alias (2);
            check (a2 < a0 - 6.0, "M05 19.10 OVERSAMPLING lowers the aliasing (0..20 kHz, non-harmonic)", "4x " + String (a0, 1) + " dB -> 16x " + String (a2, 1) + " dB");
        }
        // 11 + 12. the visualizer is real: the transfer curve = the measured stage, the spectrum = the real kick's
        {
            ParamFrame f = q; stage (f, 0, dd::LocGlobal, dd::Soft, 0.5f); f[S (0, P::dist1Auto)] = 0.f; f[S (0, P::dist1Bias)] = 0.f;
            fge::gui::DistScope::Request rq; rq.f = f; rq.stage = 0;
            const auto r = fge::gui::DistScope::analyse (rq);
            const double rate = 44100.0 * 4.0;
            env::Bank eb; auto bank = std::make_unique<dd::DistBank>(); auto tb = std::make_unique<dd::DistTables>(); tb->allocate();
            dd::cookDist (f, nullptr, eb, *bank, *tb, rate, false);
            auto cs = std::make_unique<dd::ChainState>(); cs->reset();
            auto curveAt = [&] (float x) { const float pos = (x + 1.5f) / 3.f * (float) (r.curveX.size() - 1); const int i = jlimit (0, (int) r.curveX.size() - 2, (int) pos); const float fr = pos - (float) i;
                                            return r.curveY[(size_t) i] + fr * (r.curveY[(size_t) i + 1] - r.curveY[(size_t) i]); };
            float worst = 0.f, pk = 0.f, xPrev = 0.f;
            for (int i = 0; i < 40000; ++i)
            {
                const float x = 1.4f * (float) std::sin (2.0 * MathConstants<double>::pi * 1000.0 * i / rate);
                const float y = cs->process (*bank, dd::LocGlobal, x, dd::ModCtx {}, rate);
                if (i > 20000) { worst = jmax (worst, std::abs (y - curveAt (0.5f * (x + xPrev)))); pk = jmax (pk, std::abs (y)); }
                xPrev = x;
            }
            ParamFrame g = f; g[S (0, P::dist1Drive)] = 0.9f; rq.f = g;
            const auto r2 = fge::gui::DistScope::analyse (rq);
            const bool moves = std::abs (r2.curveY[155] - r.curveY[155]) > 0.02f;           // (x = 0.05: drive moves the curve)
            // spectrum: a hard clip adds highs to the 'after' spectrum; MIX 0 = the same spectrum
            ParamFrame h = q; stage (h, 0, dd::LocGlobal, dd::Hard, 1.f); rq.f = h;
            const auto s1 = fge::gui::DistScope::analyse (rq);
            auto hf = [] (const std::vector<float>& sp) { double e = 0; int n = 0; for (int k = 0; k < fge::gui::DistScope::bins; ++k) if (fge::gui::DistScope::binHz (k) > 4000.f) { e += sp[(size_t) k]; ++n; } return e / jmax (1, n); };
            ParamFrame h0 = h; h0[S (0, P::dist1Mix)] = 0.f; rq.f = h0;
            const auto s0 = fge::gui::DistScope::analyse (rq);
            double same = 0; for (int k = 0; k < fge::gui::DistScope::bins; ++k) same = jmax (same, (double) std::abs (s0.specA[(size_t) k] - s0.specB[(size_t) k]));
            check (worst < 0.03f * pk && moves && hf (s1.specA) > hf (s1.specB) + 3.0 && same < 0.1,
                   "M05 19.11 / 19.12 TRANSFER CURVE = the measured stage, SPECTRUM = the real kick",
                   "curve error " + String (worst / jmax (1.0e-6f, pk), 4) + ", HF after - before " + String (hf (s1.specA) - hf (s1.specB), 1) + " dB, mix 0 " + String (same, 3) + " dB");
        }
        // 13. MORPH moves smoothly (11 steps: no step much bigger than the others)
        {
            ParamFrame f = q; stage (f, 0, dd::LocGlobal, dd::Soft, 0.7f); f[S (0, P::dist1MorphT)] = (float) dd::Wavefold;
            std::vector<AudioBuffer<float>> o;
            for (int k = 0; k <= 10; ++k) { ParamFrame g = f; g[S (0, P::dist1Morph)] = (float) k / 10.f; o.push_back (renderKick (g, G1, sr, 0.4)); }
            double mx = 0, sum = 0, mn = 1.0e9;
            for (int k = 0; k < 10; ++k) { const double d = diff (o[(size_t) k], o[(size_t) k + 1]); mx = jmax (mx, d); mn = jmin (mn, d); sum += d; }
            check (mn > 1.0e-5 && mx < 2.5 * sum / 10.0, "M05 19.13 MORPH is continuous (both algorithms run, the outputs blend)", "max step / mean " + String (mx / (sum / 10.0), 2));
        }
        // 14. presets / files keep the whole configuration (+ every factory preset makes a sound)
        {
            GeProcessor p;
            distt::apply (p, distt::presets()[12]);                                // DIGITAL CHAOS (multiband)
            dd::CurveData cv = dd::CurveData::preset (3); p.setDistCurve (5, cv);
            setP (p, "dist6_on", 1.f); setP (p, "dist6_type", (float) dd::Custom); setP (p, "dist6_location", 1.f); setP (p, "dist_xover_low", 333.f);
            const auto before = p.frame(); const auto curveBefore = p.distData().curve[5].toString();
            auto x = distt::save (p, distt::ScFull, 0, 0);
            distt::resetAll (p);
            const bool reset = p.apvts.getRawParameterValue ("dist1_on")->load() < 0.5f;
            distt::load (p, *x, 0, 0);
            bool same = p.distData().curve[5].toString() == curveBefore;
            for (int i = 0; i < P::count; ++i) if (String (def (i).id).startsWith ("dist")) same &= std::abs (p.frame()[i] - before[i]) < 1.0e-4f;
            // a chain file into another location
            auto ch = distt::save (p, distt::ScChain, 0, dd::LocTail);
            distt::load (p, *ch, 0, dd::LocPunch);
            const bool chain = distt::chain (p, dd::LocPunch).size() == 3;
            bool allSound = true; String e;
            for (auto& pr : distt::presets())
            {
                GeProcessor pp; distt::apply (pp, pr);
                ParamFrame pf = pp.frame(), ref = base; pf[P::layer1On] = ref[P::layer1On] = 1.f; pf[P::layer1Group] = ref[P::layer1Group] = 4.f;   // something on TEXTURE too
                const auto k = renderKick (pf, G1, sr, 0.4, -1, 1.f, nullptr, 0.0, -1.0, nullptr, nullptr, &pp.distData());
                const bool good = std::isfinite (rms (k)) && peak (k) < 4.f && diff (k, renderKick (ref, G1, sr, 0.4)) > 1.0e-4;
                if (! good) e << pr.name << " ";
                allSound &= good;
            }
            check (reset && same && chain && allSound, "M05 19.14 presets / files restore the full configuration (stage, chain, multiband, parallel, full)", e);
        }
        // 15. no uncontrolled level: every type at full drive with AUTO GAIN stays near the input level
        {
            const double r0 = rms (dry); double worst = 0; String e;
            for (int t = 0; t < dd::NumTypes; ++t)
            {
                ParamFrame f = q; stage (f, 0, dd::LocGlobal, t, 1.f);
                const auto x = renderKick (f, G1, sr, 0.5);
                const double dB = 20.0 * std::log10 (rms (x) / r0);
                worst = jmax (worst, std::abs (dB)); e << String (dB, 1) << " ";
            }
            check (worst < 6.0, "M05 19.15 AUTO GAIN: no level jumps (every type at full drive within 6 dB)", e + "dB");
        }
        // 16. switching the type / moving DRIVE during a kick does not click
        {
            auto run = [&] (bool sw)
            {
                GeProcessor p; setP (p, "dist1_on", 1.f); setP (p, "dist1_location", 3.f); setP (p, "dist1_drive", 0.7f);
                p.prepareToPlay (sr, 256);
                float maxStep = 0.f, last = 0.f, pk = 0.f;
                for (int blk = 0; blk < 60; ++blk)
                {
                    AudioBuffer<float> bb (2, 256); bb.clear(); MidiBuffer m;
                    if (blk == 0) m.addEvent (MidiMessage::noteOn (1, G1, 1.f), 0);
                    if (sw && blk > 4 && blk % 4 == 0) { setP (p, "dist1_type", (float) ((blk / 4) % dd::NumTypes)); setP (p, "dist1_drive", (blk / 4) % 2 ? 0.2f : 0.9f); }
                    p.processBlock (bb, m);
                    for (int i = 0; i < 256; ++i) { const float v = bb.getSample (0, i); if (blk > 4) maxStep = jmax (maxStep, std::abs (v - last)); last = v; pk = jmax (pk, std::abs (v)); }
                }
                return maxStep / jmax (1.0e-6f, pk);
            };
            float worstType = 0.f;
            for (int t = 0; t < dd::NumTypes; ++t)
            {
                GeProcessor p; setP (p, "dist1_on", 1.f); setP (p, "dist1_location", 3.f); setP (p, "dist1_type", (float) t); setP (p, "dist1_drive", 0.9f);
                auto x = hitProc (p, { { 0, MidiMessage::noteOn (1, G1, 1.f) } }, 0.35);
                float ms = 0.f, pk = peak (x); for (int i = 2000; i < x.getNumSamples(); ++i) ms = jmax (ms, std::abs (x.getSample (0, i) - x.getSample (0, i - 1)));
                worstType = jmax (worstType, ms / jmax (1.0e-6f, pk));
            }
            const float s = run (true);
            check (s < worstType * 1.3f + 0.02f, "M05 19.16 switching TYPE / DRIVE during a kick does not click", "max step " + String (s, 3) + " vs steady types " + String (worstType, 3));
        }
        // 17. CPU with all 16 stages (4 x 16x oversampling, parallel, multiband, layer)
        {
            GeProcessor p; cpuStress (p);
            GeProcessor plain;
            GeProcessor typical; distt::apply (typical, distt::presets()[5]);    // DENSE DISTORTION (3 tail stages) + a 8x global hard clip
            setP (typical, "dist4_on", 1.f); setP (typical, "dist4_type", 1.f); setP (typical, "dist4_oversampling", 1.f);
            const double base0 = cpuTime (plain, 2.0), typ = cpuTime (typical, 2.0), full = cpuTime (p, 2.0);
                        // (measured against the plain kick on the same machine: cloud machines differ in speed from run to run)
            check (full < 16.0 * base0 && typ < 4.0 * base0, "M05 19.17 CPU: 16 stages (4 at 16x) bounded, a usual chain light",
                   "no dist " + String (100.0 * base0, 1) + " %, 4 stages " + String (100.0 * typ, 1) + " %, 16 stages " + String (100.0 * full, 1) + " % of one core");
        }
        // the owner's listening file: the MODERN factory kick, one bar (4 kicks at 150 BPM, cut on the beat, 6 ms fade) per distortion preset
        {
            const char* names[] { "(dry)", "MODERN HARD CLIP", "CLEAN AGGRESSION", "DENSE DISTORTION", "RAW ASYMMETRIC", "BRUTAL FOLD", "HARD DIGITAL", "CRUSHED TAIL", "CLASSIC SATURATION", "METALLIC FOLD" };
            const int beat = (int) (0.4 * sr), fade = (int) (0.006 * sr);
            AudioBuffer<float> demo (2, beat * 4 * (int) std::size (names)); demo.clear();
            String order;
            for (int k = 0; k < (int) std::size (names); ++k)
            {
                GeProcessor pp; pp.setCurrentProgram (1);
                for (auto& pr : distt::presets()) if (String (pr.name) == names[k]) distt::apply (pp, pr);
                auto x = renderKick (pp.frame(), G1, sr, 0.4, -1, 1.f, &pp.shapes(), 0.0, -1.0, nullptr, nullptr, &pp.distData());
                for (int i = 0; i < fade; ++i) for (int c = 0; c < 2; ++c) x.setSample (c, beat - fade + i, x.getSample (c, beat - fade + i) * (1.f - (float) i / (float) fade));
                for (int b = 0; b < 4; ++b) for (int c = 0; c < 2; ++c) demo.copyFrom (c, (k * 4 + b) * beat, x, c, 0, beat);
                order << String (k * 1.6, 1) << " s " << names[k] << "\n";
            }
            demo.applyGain (0.5f / jmax (1.0e-6f, peak (demo)) * 1.4f);
            writeWav (outDir.getChildFile ("4ge_m05_distortion_presets.wav"), demo);
            outDir.getChildFile ("4ge_m05_distortion_presets.txt").replaceWithText (order);
        }
        // 18. realtime = export (stages everywhere, a custom curve, a layer stage, multiband, parallel)
        {
            GeProcessor p;
            distt::apply (p, distt::presets()[13]);                                // COMPLEX HARMONICS (parallel)
            setP (p, "dist4_on", 1.f); setP (p, "dist4_type", (float) dd::Custom); setP (p, "dist4_location", 0.f); setP (p, "dist4_band", 2.f);
            p.setDistCurve (3, dd::CurveData::preset (2));
            setP (p, "layer1_on", 1.f); setP (p, "dist5_on", 1.f); setP (p, "dist5_location", (float) dd::LocLayer1); setP (p, "dist5_type", (float) dd::Foldback); setP (p, "dist5_oversampling", 1.f);
            setP (p, "dist5_mod_source", 3.f); setP (p, "dist5_mod_drive", 0.5f);
            const auto rt = hitProc (p, { { 0, MidiMessage::noteOn (1, G1, (uint8) 127) } }, 0.5);
            const auto off = renderKick (p.frame(), G1, sr, 0.5, -1, 1.f, &p.shapes(), 0.0, -1.0, nullptr, nullptr, &p.distData());
            const bool finite = std::isfinite (rms (rt)) && peak (rt) < 8.f;
            check (finite && diff (rt, off) < 1.0e-6, "M05 19.18 realtime = export (+ stable)", "rt vs export " + String (diff (rt, off), 8));
        }
    }
    // ---------------------------------------------------------------- module 06: filter, resonance & screech engine (MODULE06.md 13)
    {
        namespace m6 = fge::dsp::m06;
        const int fs = P::flt2On - P::flt1On;
        auto F = [&] (int i, int first) { return first + i * fs; };
        ParamFrame q = base; q[P::clipDrive] = 0.f;
        const double rate = 44100.0 * 4.0;
        // the magnitude response (dB per log bin, 30 Hz .. 20 kHz) of one filter setting: an impulse through the real filter code
        auto response = [&] (const ParamFrame& f, int idx, float vel = 1.f)
        {
            env::Bank eb; auto bank = std::make_unique<m6::Bank>(); m6::cookBank (f, eb, *bank, rate);
            auto st = std::make_unique<m6::State>(); st->reset();
            const int order = 15, n = 1 << order; juce::dsp::FFT fft (order); std::vector<float> buf ((size_t) n * 2, 0.f);
            m6::Ctx cx; cx.vel = vel; cx.ms = 1.0e6f; cx.lengthMs = 1.0e7f;
            for (int i = 0; i < n; ++i) { float l = i == 0 ? 1.f : 0.f, r = l; st->process (*bank, bank->f[(size_t) idx].loc, bank->f[(size_t) idx].pos, l, r, cx, rate); buf[(size_t) i] = l; }
            fft.performFrequencyOnlyForwardTransform (buf.data());
            std::vector<double> db;
            for (int k = 0; k < 120; ++k) { const double hz = 30.0 * std::pow (20000.0 / 30.0, k / 119.0); db.push_back (20.0 * std::log10 (buf[(size_t) jlimit (1, n / 2 - 1, (int) (hz * n / rate))] + 1.0e-9)); }
            return db;
        };
        auto filt = [&] (int type, float cut, float res)
        { ParamFrame f = q; f[P::flt1On] = 1.f; f[P::flt1Type] = (float) type; f[P::flt1Cut] = cut; f[P::flt1Res] = res; return f; };
        auto binOf = [] (double hz) { return jlimit (0, 119, (int) std::lround (119.0 * std::log (hz / 30.0) / std::log (20000.0 / 30.0))); };
        // 1. cutoff: a real, smooth change of colour (the response moves with it)
        {
            const auto a = response (filt (0, 500.f, 0.f), 0), b = response (filt (0, 5000.f, 0.f), 0);
            const double at2k = b[(size_t) binOf (2000)] - a[(size_t) binOf (2000)];
            // automating the cutoff during a kick does not click
            GeProcessor p; setP (p, "flt1_on", 1.f); setP (p, "flt1_location", 0.f); p.prepareToPlay (sr, 256);
            float maxStep = 0.f, last = 0.f, pk = 0.f;
            for (int blk = 0; blk < 60; ++blk)
            {
                AudioBuffer<float> bb (2, 256); bb.clear(); MidiBuffer m;
                if (blk == 0) m.addEvent (MidiMessage::noteOn (1, G1, 1.f), 0);
                if (blk > 4) setP (p, "flt1_cutoff", blk % 2 ? 300.f : 12000.f);
                p.processBlock (bb, m);
                for (int i = 0; i < 256; ++i) { const float v = bb.getSample (0, i); if (blk > 4) maxStep = jmax (maxStep, std::abs (v - last)); last = v; pk = jmax (pk, std::abs (v)); }
            }
            GeProcessor p0; setP (p0, "flt1_on", 1.f); setP (p0, "flt1_location", 0.f); setP (p0, "flt1_cutoff", 12000.f);
            auto x = hitProc (p0, { { 0, MidiMessage::noteOn (1, G1, 1.f) } }, 0.35);
            float base0 = 0.f; for (int i = 2000; i < x.getNumSamples(); ++i) base0 = jmax (base0, std::abs (x.getSample (0, i) - x.getSample (0, i - 1)));
            check (at2k > 15.0 && maxStep < base0 * 1.5f + 0.02f * pk, "M06 cutoff: a real change of colour, automation does not click",
                   "2 kHz: " + String (at2k, 1) + " dB louder at 5 kHz cutoff, step " + String (maxStep, 3) + " vs " + String (base0, 3));
        }
        // 2. resonance really rises at the cutoff
        {
            const auto a = response (filt (0, 2000.f, 0.f), 0), b = response (filt (0, 2000.f, 0.9f), 0);
            const double rise = b[(size_t) binOf (2000)] - a[(size_t) binOf (2000)];
            check (rise > 10.0, "M06 resonance: a real peak at the cutoff", "+" + String (rise, 1) + " dB");
        }
        // 3. ten filter types, ten different responses
        {
            std::vector<std::vector<double>> r;
            for (int t = 0; t < m6::NumFTypes; ++t) { auto f = filt (t, 1500.f, 0.5f); f[P::flt1Vowel] = 1.f; f[P::flt1SvfMode] = 0.3f; r.push_back (response (f, 0)); }
            double minD = 1.0e9; int ma = 0, mb = 0;
            for (int i = 0; i < m6::NumFTypes; ++i) for (int j = i + 1; j < m6::NumFTypes; ++j)
            {
                double d = 0; for (size_t k = 0; k < r[(size_t) i].size(); ++k) d = jmax (d, std::abs (r[(size_t) i][k] - r[(size_t) j][k]));
                if (d < minD) { minD = d; ma = i; mb = j; }
            }
            // (ALL PASS: flat magnitude by design - its difference is the phase; with MIX 50 % it makes notches)
            check (minD > 3.0, "M06 10 filter types with their own response", "closest " + Choices::m06FilterTypes()[ma] + " / " + Choices::m06FilterTypes()[mb] + " " + String (minD, 1) + " dB");
        }
        // 4. extreme Q: stable (noise through every type at full resonance and drive)
        {
            bool stable = true; String e;
            for (int t = 0; t < m6::NumFTypes; ++t)
            {
                auto f = filt (t, 3000.f, 1.f); f[P::flt1Drive] = 1.f;
                env::Bank eb; auto bank = std::make_unique<m6::Bank>(); m6::cookBank (f, eb, *bank, rate);
                auto st = std::make_unique<m6::State>(); st->reset();
                Random rnd (3); float pk = 0.f; bool fin = true; m6::Ctx cx;
                for (int i = 0; i < 200000; ++i) { float l = rnd.nextFloat() * 2.f - 1.f, r = l; st->process (*bank, 3, 0, l, r, cx, rate); fin &= std::isfinite (l); pk = jmax (pk, std::abs (l)); }
                if (! fin || pk > 30.f) { stable = false; e << Choices::m06FilterTypes()[t] << " " << String (pk, 1) << " "; }
            }
            check (stable, "M06 extreme resonance + drive: every type stays stable", e);
        }
        // the screech alone (on TEXTURE, the kick muted) for the next checks
        auto screechOnly = [&] (ParamFrame f, double secs = 0.9)
        {
            f[P::scrOn] = 1.f; f[P::scrOutput] = 1.f; for (int id : { P::mixPunchMute, P::mixBodyMute, P::mixTailMute, P::mixSubMute }) f[id] = 1.f;
            f[P::coreLength] = 1500.f; f[P::coreAutoLen] = 0.f;
            return renderKick (f, G1, sr, secs);
        };
        auto centroid = [&] (const AudioBuffer<float>& x, double a, double len)
        {
            const int order = 12, n = 1 << order, st = (int) (a * sr); juce::dsp::FFT fft (order); std::vector<float> buf ((size_t) n * 2, 0.f);
            const int m = jmin (n, (int) (len * sr));
            for (int i = 0; i < m && st + i < x.getNumSamples(); ++i) buf[(size_t) i] = x.getSample (0, st + i) * (0.5f - 0.5f * std::cos (MathConstants<float>::twoPi * (float) i / (float) m));
            fft.performFrequencyOnlyForwardTransform (buf.data());
            double s1 = 0, s0 = 0; for (int k = 1; k < n / 2; ++k) { s1 += k * sr / n * buf[(size_t) k]; s0 += buf[(size_t) k]; }
            return s1 / jmax (1.0e-9, s0);
        };
        // 5. eight screech modes, eight different sounds (no sample: synthesis only)
        {
            std::vector<AudioBuffer<float>> o; String e;
            for (int m = 0; m < 8; ++m) { ParamFrame f = q; f[P::scrMode] = (float) m; o.push_back (screechOnly (f)); e << roundToInt (20.0 * std::log10 (rms (o.back(), (int) (0.2 * sr), (int) (0.3 * sr)) + 1.0e-9)) << " "; }
            double minD = 1.0e9; for (int i = 0; i < 8; ++i) for (int j = i + 1; j < 8; ++j) minD = jmin (minD, diff (o[(size_t) i], o[(size_t) j]));
            bool loud = true; for (auto& x : o) loud &= rms (x, (int) (0.2 * sr), (int) (0.3 * sr)) > 0.003;
            check (minD > 1.0e-3 && loud, "M06 SCREECH: 8 synthesis modes, all sound, all different", "rms dB " + e);
        }
        // 6. FM SCREECH: the index really modulates (brighter, more partials)
        {
            ParamFrame a = q; a[P::scrMode] = 3.f; a[P::scrFmIndex] = 0.f; a[P::sf1On] = 0.f;
            ParamFrame b = a; b[P::scrFmIndex] = 1.f;
            const double c0 = centroid (screechOnly (a), 0.25, 0.1), c1 = centroid (screechOnly (b), 0.25, 0.1);
            check (c1 > c0 * 1.5, "M06 FM SCREECH: audible frequency modulation", "centroid " + String (c0, 0) + " -> " + String (c1, 0) + " Hz");
        }
        // 7. FORMANT MORPH is continuous (vowel 0..4 in 16 steps: no jump)
        {
            std::vector<std::vector<double>> r;
            for (int k = 0; k <= 16; ++k) { auto f = filt (m6::FFormant, 1000.f, 0.5f); f[P::flt1Vowel] = 4.f * (float) k / 16.f; r.push_back (response (f, 0)); }
            double mx = 0, sum = 0;
            for (int k = 0; k < 16; ++k) { double d = 0; for (size_t i = 0; i < r[0].size(); ++i) d += std::abs (r[(size_t) k][i] - r[(size_t) k + 1][i]); mx = jmax (mx, d); sum += d; }
            check (mx < 3.0 * sum / 16.0 && sum > 1.0, "M06 FORMANT MORPH: smooth A -> E -> I -> O -> U", "max step / mean " + String (mx / (sum / 16.0), 2));
        }
        // 8. FEEDBACK: aggressive but never runs away (95 %, full drive, stability 0)
        {
            ParamFrame f = q; f[P::scrMode] = 5.f; f[P::scrFbAmt] = 0.95f; f[P::scrFbDrive] = 1.f; f[P::scrFbStab] = 0.f; f[P::scrLevel] = 0.f; f[P::scrLength] = 1200.f;
            const auto x = screechOnly (f, 1.4);
            double mean = 0; for (int i = 0; i < x.getNumSamples(); ++i) mean += x.getSample (0, i); mean /= x.getNumSamples();
            ParamFrame g = f; g[P::scrFbAmt] = 0.f;
            const bool differs = diff (x, screechOnly (g, 1.4)) > 1.0e-3;
            check (std::isfinite (rms (x)) && peak (x) < 6.f && std::abs (mean) < 0.01 && differs, "M06 FEEDBACK at 95 %: no runaway, no DC",
                   "peak " + String (peak (x), 2) + ", DC " + String (mean, 4));
        }
        // 9. PITCH ENVELOPE: the screech falls from START to END
        {
            ParamFrame f = q; f[P::scrMode] = 0.f; f[P::sf1On] = 0.f; f[P::so1Wave] = 0.f; f[P::scrPitchMode] = 2.f; f[P::scrBaseHz] = 200.f;
            f[P::scrPAmt] = 1.f; f[P::scrPStart] = 24.f; f[P::scrPEnd] = 0.f; f[P::scrPD] = 150.f; f[P::scrStart] = 100.f;
            const auto x = screechOnly (f);
            const double early = pitchAt (x, sr, 0.11, 0.02), late = pitchAt (x, sr, 0.45, 0.05);
            check (early > late * 2.0 && std::abs (late - 200.0) < 10.0, "M06 PITCH ENVELOPE: START -> END", String (early, 0) + " Hz -> " + String (late, 0) + " Hz");
        }
        // 10. SCREECH TIMING: BODY END follows the real body (200 / 400 / 700 ms), OFFSET, TAIL does not move it, MANUAL keeps START
        {
            auto onset = [&] (const AudioBuffer<float>& x) { for (int i = 0; i < x.getNumSamples(); ++i) if (std::abs (x.getSample (0, i)) > 1.0e-4f) return 1000.0 * i / sr; return -1.0; };
            auto withBody = [&] (float bodyMs, int mode, float offset, float tailLen = 568.f, float start = 180.f)
            {
                ParamFrame f = q; f[P::bodyLen] = bodyMs; f[P::scrStartMode] = (float) mode; f[P::scrOffset] = offset; f[P::tailLen] = tailLen; f[P::scrStart] = start;
                f[P::scrFadeIn] = 0.f; f[P::scrAtk] = 0.f;
                return onset (screechOnly (f, 1.2));
            };
            const double b2 = withBody (200.f, 1, 0.f), b4 = withBody (400.f, 1, 0.f), b7 = withBody (700.f, 1, 0.f), off = withBody (400.f, 2, 100.f);
            const double tail = withBody (400.f, 1, 0.f, 1200.f), man = withBody (700.f, 0, 0.f, 568.f, 250.f);
            const bool ok6 = std::abs (b2 - 200) < 2 && std::abs (b4 - 400) < 2 && std::abs (b7 - 700) < 2 && std::abs (off - 500) < 2 && std::abs (tail - b4) < 0.5 && std::abs (man - 250) < 2;
            check (ok6, "M06 SCREECH START MODE: BODY END / + OFFSET / TAIL / MANUAL",
                   String (b2, 1) + " " + String (b4, 1) + " " + String (b7, 1) + " ms, +100: " + String (off, 1) + ", tail 1200: " + String (tail, 1) + ", manual 250: " + String (man, 1));
        }
        // 11. routing: a filter on LAYER 1 only there; on BODY only the body; BEFORE / AFTER the distortion differ
        {
            ParamFrame f = q; for (int id : { P::mixPunchMute, P::mixBodyMute, P::mixTailMute, P::mixSubMute }) f[id] = 1.f;
            f[P::layer1On] = 1.f; f[P::layer2On] = 1.f; f[P::layer2Pitch] = 19.f; f[P::layer1Src] = 1.f; f[P::layer2Src] = 1.f;
            ParamFrame d = f; d[P::flt1On] = 1.f; d[P::flt1Loc] = (float) m6::LLayer1; d[P::flt1Cut] = 300.f;
            ParamFrame o2 = f; o2[P::layer1On] = 0.f; ParamFrame o2d = d; o2d[P::layer1On] = 0.f;
            const bool layer = diff (renderKick (f, G1, sr, 0.4), renderKick (d, G1, sr, 0.4)) > 1.0e-3 && diff (renderKick (o2, G1, sr, 0.4), renderKick (o2d, G1, sr, 0.4)) < 1.0e-7;
            ParamFrame g = q; g[P::flt1On] = 1.f; g[P::flt1Loc] = (float) m6::LBody; g[P::flt1Cut] = 200.f;
            ParamFrame gm = g; gm[P::mixBodyMute] = 1.f; ParamFrame qm = q; qm[P::mixBodyMute] = 1.f;
            const bool group = diff (renderKick (g, G1, sr, 0.4), renderKick (q, G1, sr, 0.4)) > 1.0e-3 && diff (renderKick (gm, G1, sr, 0.4), renderKick (qm, G1, sr, 0.4)) < 1.0e-7;
            ParamFrame pre = q; pre[P::flt1On] = 1.f; pre[P::flt1Cut] = 400.f; pre[P::dist1On] = 1.f; pre[P::dist1Loc] = 3.f; pre[P::dist1Type] = 1.f; pre[P::dist1Drive] = 1.f;
            ParamFrame post = pre; post[P::flt1Pos] = 1.f;
            ParamFrame preNo = pre, postNo = post; preNo[P::dist1On] = postNo[P::dist1On] = 0.f;
            const bool dist = diff (renderKick (pre, G1, sr, 0.4), renderKick (post, G1, sr, 0.4)) > 1.0e-3 && diff (renderKick (preNo, G1, sr, 0.4), renderKick (postNo, G1, sr, 0.4)) < 1.0e-6;
            check (layer && group && dist, "M06 routing: per LAYER, per GROUP, BEFORE / AFTER the module 05 distortion",
                   String (layer ? "" : "layer! ") + (group ? "" : "group! ") + (dist ? "" : "dist!"));
        }
        // 12. presets / files restore everything; RANDOMIZE never touches a LOCKED engine; A / B
        {
            GeProcessor p;
            m06t::apply (p, m06t::presets()[4]);                                  // AGGRESSIVE METAL
            const auto before = p.frame();
            auto x = m06t::moduleToXml (p);
            m06t::reset (p, m06t::moduleIds());
            m06t::load (p, *x, 0, 0);
            bool same = true; for (auto& id : m06t::moduleIds()) same &= std::abs (p.frame()[idOf (id)] - before[idOf (id)]) < 1.0e-4f;
            std::array<bool, 3> lock { true, false, true };
            const auto pre = p.frame();
            m06t::randomize (p, lock, 7, 1.f);
            bool lockOk = true, moved = false;
            for (auto& id : m06t::engineIds (m06t::EFilter)) lockOk &= p.frame()[idOf (id)] == pre[idOf (id)];
            for (auto& id : m06t::engineIds (m06t::EScreech)) lockOk &= p.frame()[idOf (id)] == pre[idOf (id)];
            for (auto& id : m06t::engineIds (m06t::EResonance)) moved |= p.frame()[idOf (id)] != pre[idOf (id)];
            p.undo.undo();
            bool undone = true; for (auto& id : m06t::moduleIds()) undone &= std::abs (p.frame()[idOf (id)] - pre[idOf (id)]) < 1.0e-4f;
            m06t::Compare ab; ab.toggle (p); setP (p, "res1_freq", 5000.f); ab.toggle (p);
            const bool abOk = std::abs (p.apvts.getRawParameterValue ("res1_freq")->load() - pre[P::res1Freq]) < 0.5f;
            bool allSound = true; String e;
            for (auto& pr : m06t::presets())
            {
                GeProcessor pp; m06t::apply (pp, pr);
                const auto k = renderKick (pp.frame(), G1, sr, 0.6);
                const bool good = std::isfinite (rms (k)) && peak (k) < 4.f && diff (k, renderKick (base, G1, sr, 0.6)) > 1.0e-4;
                if (! good) e << pr.name << " "; allSound &= good;
            }
            check (same && lockOk && moved && undone && abOk && allSound, "M06 presets / files recall, RANDOMIZE respects LOCK (+ undo), A / B",
                   String (same ? "" : "recall! ") + (lockOk ? "" : "lock! ") + (moved ? "" : "no move! ") + (undone ? "" : "undo! ") + (abOk ? "" : "ab! ") + e);
        }
        // the owner's listening file: the MODERN kick, one bar (4 kicks at 150 BPM, 6 ms fade) per module 06 preset, then each screech mode
        {
            const int beat = (int) (0.4 * sr), fade = (int) (0.006 * sr);
            const int nPre = (int) m06t::presets().size(), total = 1 + nPre + 8;
            AudioBuffer<float> demo (2, beat * 4 * total); demo.clear();
            String order;
            for (int k = 0; k < total; ++k)
            {
                GeProcessor pp; pp.setCurrentProgram (1);
                String name = "(dry)";
                if (k >= 1 && k <= nPre) { m06t::apply (pp, m06t::presets()[(size_t) k - 1]); name = m06t::presets()[(size_t) k - 1].name; }
                if (k > nPre) { const int m = k - nPre - 1; setP (pp, "scr_on", 1.f); setP (pp, "scr_mode", (float) m); setP (pp, "scr_start_mode", 1.f);
                                name = "SCREECH " + Choices::scrModes()[m]; }
                auto x = renderKick (pp.frame(), G1, sr, 0.4, -1, 1.f, &pp.shapes());
                for (int i = 0; i < fade; ++i) for (int c = 0; c < 2; ++c) x.setSample (c, beat - fade + i, x.getSample (c, beat - fade + i) * (1.f - (float) i / (float) fade));
                for (int b = 0; b < 4; ++b) for (int c = 0; c < 2; ++c) demo.copyFrom (c, (k * 4 + b) * beat, x, c, 0, beat);
                order << String (k * 1.6, 1) << " s " << name << "\n";
            }
            demo.applyGain (0.7f / jmax (1.0e-6f, peak (demo)));
            writeWav (outDir.getChildFile ("4ge_m06_screech.wav"), demo);
            outDir.getChildFile ("4ge_m06_screech.txt").replaceWithText (order);
        }
        // 13. key / pitch tracking (identity on G1: checked on another note) + velocity
        {
            ParamFrame f = q; f[P::flt1On] = 1.f; f[P::flt1Cut] = 800.f; f[P::flt1Res] = 0.6f;
            ParamFrame t = f; t[P::flt1Key] = 2.f;
            ParamFrame r = q; r[P::res1On] = 1.f; ParamFrame rt = r; rt[P::res1Track] = 2.f;
            check (diff (renderKick (f, 43, sr, 0.3), renderKick (t, 43, sr, 0.3)) > 1.0e-3 && diff (renderKick (r, 43, sr, 0.3), renderKick (rt, 43, sr, 0.3)) > 1.0e-3,
                   "M06 KEY TRACK / PITCH TRACK follow the note");
        }
        // 14. offline render = realtime (filters everywhere, resonators, screech HYBRID with a layer filter) + CPU with everything on
        {
            GeProcessor p;
            m06t::apply (p, m06t::presets()[6]);                                  // FORMANT MACHINE
            setP (p, "res1_on", 1.f); setP (p, "res1_source", 6.f); setP (p, "res1_location", 0.f);
            setP (p, "layer1_on", 1.f); setP (p, "flt2_on", 1.f); setP (p, "flt2_location", 6.f); setP (p, "flt2_type", 7.f);
            setP (p, "flt3_on", 1.f); setP (p, "flt3_location", 14.f); setP (p, "flt3_type", 4.f);
            const auto rt = hitProc (p, { { 0, MidiMessage::noteOn (1, G1, (uint8) 127) } }, 0.6);
            const auto off = renderKick (p.frame(), G1, sr, 0.6, -1, 1.f, &p.shapes());
            GeProcessor full;
            for (int i = 0; i < 8; ++i) { setP (full, ("flt" + String (i + 1) + "_on").toRawUTF8(), 1.f); setP (full, ("flt" + String (i + 1) + "_type").toRawUTF8(), (float) (i + 2)); }
            setP (full, "res1_on", 1.f); setP (full, "res2_on", 1.f); setP (full, "res2_mode", 2.f); setP (full, "scr_on", 1.f); setP (full, "scr_mode", 7.f);
            for (auto* k : { "scr_mix_metal", "scr_mix_formant", "scr_mix_noise", "scr_mix_feedback" }) setP (full, k, 0.5f);
            for (int o = 2; o <= 4; ++o) setP (full, ("scr_osc" + String (o) + "_on").toRawUTF8(), 1.f);
            GeProcessor plain;
            const double c0 = cpuTime (plain, 2.0), c1 = cpuTime (full, 2.0);
            check (diff (rt, off) < 1.0e-6 && std::isfinite (rms (rt)) && c1 < 0.6, "M06 realtime = export, CPU with 8 filters + 2 resonators + full screech",
                   "rt vs export " + String (diff (rt, off), 8) + ", CPU " + String (100.0 * c0, 1) + " % -> " + String (100.0 * c1, 1) + " %");
        }
    }
    // ---------------------------------------------------------------- module 07: EQ, multiband & spectral shaping (MODULE07.md 13)
    {
        namespace tn = fge::dsp::tone;
        const double rate = 44100.0 * 4.0;
        ParamFrame q = base; q[P::clipDrive] = 0.f;
        const int es = P::eq2On - P::eq1On;
        // run the real module 07 state on a test signal at the engine rate (GLOBAL, AFTER)
        auto runTone = [&] (const ParamFrame& f, const std::function<void (int, float&, float&)>& gen, int n, int loc = 0, int pos = 1)
        {
            auto bank = std::make_unique<tn::Bank>(); tn::cookBank (f, *bank, rate);
            auto st = std::make_unique<tn::State>();
            AudioBuffer<float> out (2, n);
            for (int i = 0; i < n; ++i)
            {
                float l, r; gen (i, l, r);
                fge::dsp::m06::Ctx cx; cx.ms = (float) (i * 1000.0 / rate);
                st->process (*bank, loc, pos, l, r, cx, rate);
                out.setSample (0, i, l); out.setSample (1, i, r);
            }
            return out;
        };
        auto sine = [&] (double hz, float a) { return [=] (int i, float& l, float& r) { l = r = a * (float) std::sin (2.0 * MathConstants<double>::pi * hz * i / rate); }; };
        auto levelAt = [&] (const AudioBuffer<float>& x, double hz, int ch = 0, int from = 0)
        {
            const int order = 15, n = 1 << order; juce::dsp::FFT fft (order); std::vector<float> buf ((size_t) n * 2, 0.f);
            for (int i = 0; i < n && from + i < x.getNumSamples(); ++i) buf[(size_t) i] = x.getSample (ch, from + i) * (0.5f - 0.5f * std::cos (MathConstants<float>::twoPi * (float) i / (float) n));
            fft.performFrequencyOnlyForwardTransform (buf.data());
            const int k = (int) std::round (hz * n / rate); float m = 0.f; for (int j = k - 3; j <= k + 3; ++j) m = jmax (m, buf[(size_t) jlimit (0, n / 2 - 1, j)]);
            return (double) Decibels::gainToDecibels (m * 4.f / (float) n, -160.f);
        };
        auto impulseDb = [&] (const ParamFrame& f, std::initializer_list<double> hzs, int loc = 0)
        {
            auto y = runTone (f, [] (int i, float& l, float& r) { l = r = i == 0 ? 1.f : 0.f; }, 1 << 16, loc);
            const int order = 16, n = 1 << order; juce::dsp::FFT fft (order); std::vector<float> buf ((size_t) n * 2, 0.f);
            for (int i = 0; i < n; ++i) buf[(size_t) i] = y.getSample (0, i);
            fft.performFrequencyOnlyForwardTransform (buf.data());
            std::vector<double> o; for (double hz : hzs) o.push_back (Decibels::gainToDecibels (buf[(size_t) jlimit (1, n / 2 - 1, (int) std::round (hz * n / rate))], -160.f));
            return o;
        };
        // 1 + 2. 16 independent bands, each type its own response
        {
            ParamFrame f = q;
            for (int i = 0; i < 16; ++i) { f[P::eq1On + i * es] = 1.f; f[P::eq1Freq + i * es] = 40.f * std::pow (2.f, (float) i * 0.58f); f[P::eq1Gain + i * es] = (i % 2 ? 6.f : -6.f); f[P::eq1Q + i * es] = 2.f; }
            const auto all = renderKick (f, G1, sr, 0.4);
            bool each = true;
            for (int i = 0; i < 16; ++i) { ParamFrame g = f; g[P::eq1On + i * es] = 0.f; each &= diff (all, renderKick (g, G1, sr, 0.4)) > 1.0e-4; }
            // types: bell +12 at 1 kHz = +12; low cut 24 dB at 200: -24 dB at 50 Hz; high shelf +6 at 4k: +6 at 16k; notch at 1k: deep; tilt +12: lows down, highs up
            auto one = [&] (int type, float hz, float gain, float qv, int slope) { ParamFrame g = q; g[P::eq1On] = 1.f; g[P::eq1Type] = (float) type; g[P::eq1Freq] = hz; g[P::eq1Gain] = gain; g[P::eq1Q] = qv; g[P::eq1Slope] = (float) slope; return g; };
            const auto bell = impulseDb (one (tn::Bell, 1000, 12, 1, 1), { 1000, 100 });
            const auto cut = impulseDb (one (tn::LowCut, 200, 0, 0.707f, 2), { 50, 2000 });
            const auto shelf = impulseDb (one (tn::HighShelf, 4000, 6, 0.707f, 1), { 16000, 200 });
            const auto notch = impulseDb (one (tn::Notch, 1000, 0, 2, 1), { 1000, 3000 });
            const auto tilt = impulseDb (one (tn::Tilt, 1000, 12, 1, 1), { 40, 15000 });
            const bool types = std::abs (bell[0] - 12) < 0.3 && std::abs (bell[1]) < 0.5 && cut[0] < -22 && std::abs (cut[1]) < 0.3 && std::abs (shelf[0] - 6) < 0.5
                            && std::abs (shelf[1]) < 0.3 && notch[0] < -30 && tilt[0] < -4.5 && tilt[1] > 4.5;
            check (each && types, "M07 16 EQ bands independent, every type its real response",
                   "bell " + String (bell[0], 1) + " cut@50 " + String (cut[0], 1) + " shelf " + String (shelf[0], 1) + " notch " + String (notch[0], 1) + " tilt " + String (tilt[0], 1) + " / " + String (tilt[1], 1));
        }
        // 3. dynamic EQ reacts to the real level: loud 2 kHz is cut, quiet 2 kHz is not
        {
            ParamFrame f = q; f[P::deq1On] = 1.f; f[P::deq1Freq] = 2000.f; f[P::deq1Q] = 1.f; f[P::deq1Thr] = -24.f; f[P::deq1Range] = 12.f; f[P::deq1Ratio] = 20.f; f[P::deq1Knee] = 0.f;
            const double refL = levelAt (runTone (q, sine (2000, 0.5f), 60000), 2000, 0, 20000), refQ = levelAt (runTone (q, sine (2000, 0.01f), 60000), 2000, 0, 20000);
            const double loud = levelAt (runTone (f, sine (2000, 0.5f), 60000), 2000, 0, 20000) - refL;
            const double quiet = levelAt (runTone (f, sine (2000, 0.01f), 60000), 2000, 0, 20000) - refQ;
            ParamFrame up = f; up[P::deq1Mode] = 2.f;                              // UPWARD: quiet is lifted
            const double qUp = levelAt (runTone (up, sine (2000, 0.01f), 60000), 2000, 0, 20000) - refQ;
            check (loud < -9 && std::abs (quiet) < 1 && qUp > 9, "M07 DYNAMIC EQ follows the real level (cut loud / lift quiet)",
                   "loud " + String (loud, 1) + " dB, quiet " + String (quiet, 1) + " dB, upward quiet " + String (qUp, 1) + " dB");
        }
        // 4 + 5. multiband: the bands sum flat (LR 12 / 24 / 48), SOLO plays one band
        {
            String e; double worst = 0;
            for (int xt : { 0, 1, 2 })
            {
                ParamFrame f = q; f[P::mbOn] = 1.f; f[P::mbXType] = (float) xt;
                for (double v : impulseDb (f, { 30, 80, 150, 250, 600, 2500, 5000, 12000 })) worst = jmax (worst, std::abs (v));
            }
            ParamFrame s = q; s[P::mbOn] = 1.f; s[P::mb2Solo] = 1.f;
            const auto so = impulseDb (s, { 140, 6000, 30 });
            check (worst < 0.1 && so[0] > -2.5 && so[1] < -30 && so[2] < -12, "M07 MULTIBAND: 4 bands sum flat (LR12/24/48), SOLO isolates a band",
                   "sum dev " + String (worst, 3) + " dB, solo LOW: 140 Hz " + String (so[0], 1) + ", 6 kHz " + String (so[1], 1) + " dB");
        }
        // 6. multiband dynamics on a real envelope: a loud low band is compressed, the transient mode lifts the attack
        {
            ParamFrame f = q; f[P::mbOn] = 1.f; f[P::mb2Dyn] = (float) tn::MdComp; f[P::mb2Thr] = -30.f; f[P::mb2Ratio] = 10.f;
            const double c = levelAt (runTone (f, sine (150, 0.5f), 60000), 150, 0, 20000) - Decibels::gainToDecibels (0.5f);
            ParamFrame t = q; t[P::mbOn] = 1.f; t[P::mb4Dyn] = (float) tn::MdTransient; t[P::mb4TrA] = 12.f;
            const auto plain = renderKick (q, G1, sr, 0.3), tr = renderKick ([&] { ParamFrame g = q; g[P::mbOn] = 1.f; g[P::mb4Dyn] = (float) tn::MdTransient; g[P::mb4TrA] = 12.f; return g; }(), G1, sr, 0.3);
            const float atk0 = peak (plain, 0, (int) (0.01 * sr)), atk1 = peak (tr, 0, (int) (0.01 * sr));
            check (c < -10 && atk1 > atk0 * 1.15f, "M07 MULTIBAND DYNAMICS: compressor on the real band level, TRANSIENT lifts the attack",
                   "comp " + String (c, 1) + " dB, attack peak " + String (atk0, 2) + " -> " + String (atk1, 2));
        }
        // 7. harmonic shaper makes real harmonics (even -> 2nd, odd -> 3rd)
        {
            ParamFrame f = q; f[P::spOn] = 1.f; f[P::spHOn] = 1.f; f[P::spHMix] = 1.f; f[P::spHDrive] = 0.6f; f[P::spHLow] = 1.f; f[P::spHHigh] = 1.f;
            ParamFrame ev = f; ev[P::spHEven] = 1.f; ev[P::spHOdd] = 0.f; ParamFrame od = f; od[P::spHEven] = 0.f; od[P::spHOdd] = 1.f;
            const auto a = runTone (ev, sine (300, 0.5f), 60000), b = runTone (od, sine (300, 0.5f), 60000);
            const double e2 = levelAt (a, 600, 0, 20000) - levelAt (a, 900, 0, 20000), o3 = levelAt (b, 900, 0, 20000) - levelAt (b, 600, 0, 20000);
            check (e2 > 15 && o3 > 15, "M07 HARMONIC SHAPER: EVEN -> 2nd harmonic, ODD -> 3rd", "even: h2-h3 " + String (e2, 1) + " dB, odd: h3-h2 " + String (o3, 1) + " dB");
        }
        // 8. exciter: new content only in its range (a 3 kHz sine gets 6 / 9 kHz; 0 excitation = nothing)
        {
            ParamFrame f = q; f[P::spOn] = 1.f; f[P::spXOn] = 1.f; f[P::spXAmt] = 1.f; f[P::spXLo] = 2000.f; f[P::spXHi] = 16000.f; f[P::spXHarm] = 2.f;
            const auto a = runTone (f, sine (3000, 0.3f), 60000);
            ParamFrame z = f; z[P::spXAmt] = 0.f;
            const auto b = runTone (z, sine (3000, 0.3f), 60000);
            const double newC = jmax (levelAt (a, 6000, 0, 20000), levelAt (a, 9000, 0, 20000)) - levelAt (a, 3000, 0, 20000);
            const double none = jmax (levelAt (b, 6000, 0, 20000), levelAt (b, 9000, 0, 20000)) - levelAt (b, 3000, 0, 20000);
            check (newC > -40 && none < -90, "M07 EXCITER generates new harmonics (not a shelf)", "new " + String (newC, 1) + " dB, off " + String (none, 1) + " dB");
        }
        // 9. spectral compression pulls down what sticks out (loud 1 kHz vs soft 4 kHz)
        {
            ParamFrame f = q; f[P::spOn] = 1.f; f[P::spCOn] = 1.f; f[P::spCThr] = 3.f; f[P::spCRed] = 18.f; f[P::spCSens] = 1.f; f[P::spCLo] = 200.f; f[P::spCHi] = 12000.f;
            auto two = [&] (int i, float& l, float& r) { l = r = 0.5f * (float) std::sin (2.0 * MathConstants<double>::pi * 1000.0 * i / rate) + 0.05f * (float) std::sin (2.0 * MathConstants<double>::pi * 4000.0 * i / rate); };
            const auto y = runTone (f, two, 80000);
            const double before = Decibels::gainToDecibels (0.5f) - Decibels::gainToDecibels (0.05f);
            const double after = levelAt (y, 1000, 0, 40000) - levelAt (y, 4000, 0, 40000);
            check (after < before - 3.0, "M07 SPECTRAL COMPRESSION: the loud peak comes down, the rest stays", "1k vs 4k " + String (before, 1) + " -> " + String (after, 1) + " dB");
        }
        // 10. mid / side: a MID band leaves a pure side signal alone, a SIDE band changes it
        {
            ParamFrame f = q; f[P::eq1On] = 1.f; f[P::eq1Freq] = 1000.f; f[P::eq1Gain] = 12.f; f[P::eq1Stereo] = (float) tn::EsMid;
            auto side = [&] (int i, float& l, float& r) { l = 0.3f * (float) std::sin (2.0 * MathConstants<double>::pi * 1000.0 * i / rate); r = -l; };
            const double m = levelAt (runTone (f, side, 60000), 1000, 0, 20000);
            ParamFrame g = f; g[P::eq1Stereo] = (float) tn::EsSide;
            const double sd = levelAt (runTone (g, side, 60000), 1000, 0, 20000);
            const double ref = levelAt (runTone (q, side, 60000), 1000, 0, 20000);
            check (std::abs (m - ref) < 0.3 && sd - ref > 11, "M07 MID / SIDE: MID band ignores the side, SIDE band changes it", "mid " + String (m - ref, 2) + " dB, side +" + String (sd - ref, 1) + " dB");
        }
        // 11. mono compatibility: MONO BELOW takes the side out of the lows, WIDTH 200 % never widens the sub
        {
            ParamFrame f = q; f[P::stwOn] = 1.f; f[P::stwMono] = 150.f; f[P::stwWidth] = 2.f;
            auto sig = [&] (int i, float& l, float& r)
            {
                const float s60 = 0.3f * (float) std::sin (2.0 * MathConstants<double>::pi * 60.0 * i / rate), s3k = 0.1f * (float) std::sin (2.0 * MathConstants<double>::pi * 3000.0 * i / rate);
                l = s60 + s3k; r = -s60 - s3k;                                        // both only in the side
            };
            auto y = runTone (f, sig, 80000);
            AudioBuffer<float> sideOut (1, y.getNumSamples());
            for (int i = 0; i < y.getNumSamples(); ++i) sideOut.setSample (0, i, 0.5f * (y.getSample (0, i) - y.getSample (1, i)));
            const double lo = levelAt (sideOut, 60, 0, 30000) - Decibels::gainToDecibels (0.3f), hi = levelAt (sideOut, 3000, 0, 30000) - Decibels::gainToDecibels (0.1f);
            check (lo < -20 && hi > 5, "M07 MONO COMPATIBILITY: no side below MONO BELOW, WIDTH only widens above", "side 60 Hz " + String (lo, 1) + " dB, side 3 kHz " + String (hi, 1) + " dB");
        }
        // 12. spectral freeze: after the capture the frozen texture plays on (decaying), before it the signal is untouched
        {
            ParamFrame f = q; f[P::spOn] = 1.f; f[P::spFOn] = 1.f; f[P::spFMix] = 1.f; f[P::spFCap] = 80.f; f[P::spFDecay] = 2000.f; f[P::spCLo] = 100.f; f[P::spCHi] = 10000.f;
            const auto dry = renderKick (q, G1, sr, 0.6), frz = renderKick (f, G1, sr, 0.6);
            AudioBuffer<float> a (2, (int) (0.07 * sr)), b (2, (int) (0.07 * sr));
            for (int c = 0; c < 2; ++c) { a.copyFrom (c, 0, dry, c, 0, a.getNumSamples()); b.copyFrom (c, 0, frz, c, 0, b.getNumSamples()); }
            const double early = diff (a, b);
            const double late = rms (frz, (int) (0.3 * sr), (int) (0.2 * sr));
            check (early < 1.0e-3 && late > 1.0e-3 && diff (dry, frz) > 1.0e-2, "M07 SPECTRAL FREEZE: captures at the set time and holds the texture", "after capture rms " + String (late, 4));
        }
        // 13. per layer / per group / before - after the distortion
        {
            ParamFrame f = q; for (int id : { P::mixPunchMute, P::mixBodyMute, P::mixTailMute, P::mixSubMute }) f[id] = 1.f;
            f[P::layer1On] = 1.f; f[P::layer2On] = 1.f; f[P::layer2Pitch] = 19.f;
            ParamFrame d = f; d[P::eq1On] = 1.f; d[P::eq1Loc] = (float) fge::dsp::m06::LLayer1; d[P::eq1Gain] = 12.f; d[P::eq1Freq] = 300.f;
            ParamFrame only2 = f; only2[P::layer1On] = 0.f; ParamFrame only2d = d; only2d[P::layer1On] = 0.f;
            const bool layerOk = diff (renderKick (f, G1, sr, 0.4), renderKick (d, G1, sr, 0.4)) > 1.0e-3 && diff (renderKick (only2, G1, sr, 0.4), renderKick (only2d, G1, sr, 0.4)) < 1.0e-7;
            ParamFrame g = q; g[P::eq1On] = 1.f; g[P::eq1Loc] = 2.f; g[P::eq1Gain] = 12.f; g[P::eq1Freq] = 500.f;
            ParamFrame gm = g; gm[P::mixBodyMute] = 1.f; ParamFrame qm = q; qm[P::mixBodyMute] = 1.f;
            const bool groupOk = diff (renderKick (g, G1, sr, 0.4), renderKick (q, G1, sr, 0.4)) > 1.0e-3 && diff (renderKick (gm, G1, sr, 0.4), renderKick (qm, G1, sr, 0.4)) < 1.0e-7;
            ParamFrame pre = q; pre[P::dist1On] = 1.f; pre[P::dist1Type] = 1.f; pre[P::dist1Drive] = 0.9f; pre[P::eq1On] = 1.f; pre[P::eq1Gain] = 12.f; pre[P::eq1Freq] = 800.f; pre[P::eq1Pos] = 0.f;
            ParamFrame post = pre; post[P::eq1Pos] = 1.f;
            const bool posOk = diff (renderKick (pre, G1, sr, 0.4), renderKick (post, G1, sr, 0.4)) > 1.0e-3;
            check (layerOk && groupOk && posOk, "M07 routing: per LAYER, per GROUP, BEFORE / AFTER the distortion");
        }
        // 14. automation: sweeping a band's gain / frequency during a kick does not click
        {
            auto run = [&] (bool sw)
            {
                GeProcessor p; setP (p, "eq1_on", 1.f); setP (p, "eq1_freq", 500.f); setP (p, "eq1_gain", 0.f);
                p.prepareToPlay (sr, 128);
                float maxStep = 0.f, last = 0.f, pk = 0.f;
                for (int blk = 0; blk < 120; ++blk)
                {
                    AudioBuffer<float> bb (2, 128); bb.clear(); MidiBuffer m;
                    if (blk == 0) m.addEvent (MidiMessage::noteOn (1, G1, 1.f), 0);
                    if (sw) { setP (p, "eq1_gain", 12.f * (float) std::sin (blk * 0.4)); setP (p, "eq1_freq", 300.f + 3000.f * (float) (blk % 10) / 10.f); }
                    p.processBlock (bb, m);
                    for (int i = 0; i < 128; ++i) { const float v = bb.getSample (0, i); if (blk > 4) maxStep = jmax (maxStep, std::abs (v - last)); last = v; pk = jmax (pk, std::abs (v)); }
                }
                return maxStep / jmax (1.0e-6f, pk);
            };
            const float a = run (false), b = run (true);
            check (b < a * 1.6f + 0.02f, "M07 automation of gain / frequency is smooth (no clicks)", "max step " + String (b, 3) + " vs steady " + String (a, 3));
        }
        // 15 + 16. presets / files / randomize with LOCK + realtime = export + CPU with everything on
        {
            GeProcessor p;
            m07t::apply (p, m07t::presets()[2]);
            const auto before = p.frame();
            auto x = m07t::moduleToXml (p);
            m06t::reset (p, m07t::moduleIds());
            m07t::load (p, *x, 0);
            bool same = true; for (int i = P::eq1On; i < P::count; ++i) same &= std::abs (p.frame()[i] - before[i]) < 1.0e-4f;
            std::array<bool, m07t::NumEngines> lk {}; lk[m07t::EEq] = true;
            const float g0 = p.apvts.getRawParameterValue ("eq2_gain")->load(), t0 = p.apvts.getRawParameterValue ("deq1_threshold")->load();
            m07t::randomize (p, lk, 7, 1.f);
            const bool lockOk = p.apvts.getRawParameterValue ("eq2_gain")->load() == g0 && p.apvts.getRawParameterValue ("deq1_threshold")->load() != t0;
            p.undo.undo();
            const bool undone = p.apvts.getRawParameterValue ("deq1_threshold")->load() == t0;
            bool allSound = true; String e;
            for (auto& pr : m07t::presets())
            {
                GeProcessor pp; m07t::apply (pp, pr);
                const auto k = renderKick (pp.frame(), G1, sr, 0.4);
                const bool good = std::isfinite (rms (k)) && peak (k) < 6.f && diff (k, renderKick (base, G1, sr, 0.4)) > 1.0e-4;
                if (! good) e << pr.name << " ";
                allSound &= good;
            }
            // everything on: realtime = export
            GeProcessor full;
            for (int i = 0; i < 16; ++i) { setP (full, ("eq" + String (i + 1) + "_on").toRawUTF8(), 1.f); setP (full, ("eq" + String (i + 1) + "_gain").toRawUTF8(), i % 2 ? 2.f : -2.f); }
            for (int i = 0; i < 4; ++i) setP (full, ("deq" + String (i + 1) + "_on").toRawUTF8(), 1.f);
            for (auto* id : { "mb_on", "sp_on", "sp_harm_on", "sp_exc_on", "sp_comp_on", "sp_freeze", "stw_on" }) setP (full, id, 1.f);
            setP (full, "mb2_dynamics", 1.f); setP (full, "mb4_dynamics", 5.f); setP (full, "sp_tilt", 0.3f);
            const auto rt = hitProc (full, { { 0, MidiMessage::noteOn (1, G1, (uint8) 127) } }, 0.5);
            const auto off = renderKick (full.frame(), G1, sr, 0.5, -1, 1.f, &full.shapes(), 0.0, -1.0, nullptr, nullptr, &full.distData());
            GeProcessor plain; const double c0 = cpuTime (plain, 1.0), c1 = cpuTime (full, 1.0);
            check (same && lockOk && undone && allSound && diff (rt, off) < 1.0e-6 && std::isfinite (rms (rt)) && c1 < 12.0 * c0,
                   "M07 presets / files recall, RANDOMIZE + LOCK (+ undo), realtime = export, CPU with everything on",
                   e + "rt vs export " + String (diff (rt, off), 8) + ", CPU " + String (100.0 * c0, 1) + " % -> " + String (100.0 * c1, 1) + " %"
                   + (same ? "" : " recall!") + (lockOk ? "" : " lock!") + (undone ? "" : " undo!"));
        }
        // the owner's listening file: the MODERN kick, one bar per module 07 preset
        {
            const int beat = (int) (0.4 * sr), fade = (int) (0.006 * sr);
            const auto& pl = m07t::presets();
            AudioBuffer<float> demo (2, beat * 4 * (int) (pl.size() + 1)); demo.clear();
            String order;
            for (int k = 0; k <= (int) pl.size(); ++k)
            {
                GeProcessor pp; pp.setCurrentProgram (1);
                if (k > 0) for (auto& [id, v] : pl[(size_t) k - 1].v) setP (pp, id, v);
                auto x = renderKick (pp.frame(), G1, sr, 0.4, -1, 1.f, &pp.shapes(), 0.0, -1.0, nullptr, nullptr, &pp.distData());
                for (int i = 0; i < fade; ++i) for (int c = 0; c < 2; ++c) x.setSample (c, beat - fade + i, x.getSample (c, beat - fade + i) * (1.f - (float) i / (float) fade));
                for (int b = 0; b < 4; ++b) for (int c = 0; c < 2; ++c) demo.copyFrom (c, (k * 4 + b) * beat, x, c, 0, beat);
                order << String (k * 1.6, 1) << " s " << (k == 0 ? String ("(dry)") : String (pl[(size_t) k - 1].name)) << "\n";
            }
            demo.applyGain (0.7f / jmax (1.0e-6f, peak (demo)));
            writeWav (outDir.getChildFile ("4ge_m07_eq_presets.wav"), demo);
            outDir.getChildFile ("4ge_m07_eq_presets.txt").replaceWithText (order);
        }
    }
    // ---------------------------------------------------------------- module 09: modulation matrix, LFO, sequencer, random, macros (MODULE09.md 13)
    {
        namespace mo = fge::dsp::mod;
        using fge::modstate::SlotDesc;
        auto slot = [] (int src, const char* dst, float depth, int pol = mo::PBipolar, int mode = mo::MAdd, float offset = 0.f)
        { SlotDesc s; s.on = true; s.src = src; s.dst = dst; s.depth = depth; s.pol = pol; s.mode = mode; s.offset = offset; return s; };
        auto dataOf = [] (std::vector<SlotDesc> sl, std::array<mo::Step, mo::maxSteps> st = {})
        {
            fge::modstate::Desc d; for (size_t i = 0; i < sl.size(); ++i) d.slot[i] = sl[i]; d.step = st;
            auto x = std::make_unique<mo::Data>(); int unk = 0; fge::modstate::resolve (d, *x, unk, 7); return x;
        };
        auto rk = [&] (const ParamFrame& f, const mo::Data* md, double secs = 0.5) { return renderKick (f, G1, sr, secs, -1, 1.f, nullptr, 150.0, -1.0, nullptr, nullptr, nullptr, nullptr, md); };
        const auto& R = mo::Ranges::get();
        auto norm = [&] (int id, float v) { return R.r[(size_t) id].convertTo0to1 (v); };
        // 0. the default macro mapping: every target exists, macros at 0 leave the sound bit-exact
        {
            GeProcessor p;
            const auto plain = rk (base, nullptr), mapped = rk (base, &p.modAudioCopy());
            check (p.modUnknownTargets() == 0 && p.modAudioCopy().active >= 24 && diff (plain, mapped) < 1.0e-8, "M09 default MACRO MAPPING: 8 macros x 3-4 targets, macros at 0 = no change (< -160 dB)",
                   String (p.modAudioCopy().active) + " slots, unknown targets " + String (p.modUnknownTargets()));
        }
        // 1. matrix routing: a slot changes its DSP parameter; switching it OFF removes the effect (bit-exact)
        {
            auto on = dataOf ({ slot (mo::SLfo1, "tail_tone", 0.6f) });
            auto offS = slot (mo::SLfo1, "tail_tone", 0.6f); offS.on = false;
            auto off = dataOf ({ offS });
            check (diff (rk (base, on.get()), rk (base, nullptr)) > 1.0e-3 && diff (rk (base, off.get()), rk (base, nullptr)) == 0.0, "M09 MATRIX routing: the source moves the DSP parameter, OFF = no effect");
        }
        // 2. several sources on one target: ADD / MULTIPLY / MAX / MIN / REPLACE (macros = constant sources)
        {
            ParamFrame f = base; f[P::macro_impact] = 1.f; f[P::macro_body] = 0.5f;
            const int id = P::tailTone; const float b = norm (id, f[id]);
            auto run = [&] (std::vector<SlotDesc> sl) { auto d = dataOf (sl); mo::Engine e; e.reset (44100.0); e.scan (*d); ParamFrame out; mo::Ctx cx; e.setMatrixFrame (f);
                                                        for (int k = 0; k < 4; ++k) e.tick (*d, f, out, cx, 32); return R.r[(size_t) id].convertTo0to1 (out[id]); };
            const float add = run ({ slot (mo::SMacro1, "tail_tone", 0.05f, mo::PUniPos), slot (mo::SMacro1 + 1, "tail_tone", 0.1f, mo::PUniPos) });
            const float mul = run ({ slot (mo::SMacro1, "tail_tone", -0.5f, mo::PUniPos, mo::MMultiply) });
            const float mx = run ({ slot (mo::SMacro1, "tail_tone", 0.05f, mo::PUniPos, mo::MMax), slot (mo::SMacro1 + 1, "tail_tone", 0.2f, mo::PUniPos, mo::MMax) });
            const float mn = run ({ slot (mo::SMacro1, "tail_tone", -0.05f, mo::PUniPos, mo::MMin), slot (mo::SMacro1 + 1, "tail_tone", -0.2f, mo::PUniPos, mo::MMin) });
            const float rep = run ({ slot (mo::SMacro1, "tail_tone", 0.3f, mo::PUniPos), slot (mo::SMacro1, "tail_tone", 0.f, mo::PUniPos, mo::MReplace, 0.25f) });
            const bool ok = std::abs (add - (b + 0.1f)) < 1e-4f && std::abs (mul - b * 0.5f) < 1e-4f && std::abs (mx - (b + 0.1f)) < 1e-4f && std::abs (mn - (b - 0.1f)) < 1e-4f && std::abs (rep - 0.25f) < 1e-4f;
            check (ok, "M09 several sources: ADD / MULTIPLY / MAX / MIN / REPLACE give the predictable result",
                   "base " + String (b, 3) + ": add " + String (add, 3) + " mul " + String (mul, 3) + " max " + String (mx, 3) + " min " + String (mn, 3) + " replace " + String (rep, 3));
        }
        // 3. LFO HOST SYNC: the phase follows the song position, also after a BPM change and a jump of the transport
        {
            ParamFrame f = base; f[P::lfo1Sync] = 1.f; f[P::lfo1Div] = 2.f; f[P::lfo1Retrig] = 0.f;      // 1/4, free (follows the song)
            auto d = dataOf ({ slot (mo::SLfo1, "tail_tone", 0.5f) });
            mo::Engine e; e.reset (44100.0); e.scan (*d); e.setMatrixFrame (f); ParamFrame out;
            float err = 0.f;
            for (auto [bpm, ppq] : std::vector<std::pair<double, double>> { { 150.0, 0.0 }, { 150.0, 0.30 }, { 128.0, 0.30 }, { 175.0, 7.85 }, { 90.0, 123.4 } })
            {
                mo::Ctx cx; cx.bpm = bpm; cx.ppq = ppq; cx.playing = true;
                e.tick (*d, f, out, cx, 32); e.tick (*d, f, out, cx, 32);
                err = jmax (err, std::abs (e.source (mo::SLfo1) - (float) std::sin (MathConstants<double>::twoPi * (ppq - std::floor (ppq)))));
            }
            check (err < 1.0e-3f, "M09 LFO HOST SYNC holds the song position (BPM change, transport jump)", "max error " + String (err, 5));
        }
        // 4. LFO RETRIGGER: ON KICK TRIGGER = every kick starts the same, FREE = they differ, ON NOTE = only the first of held notes resets
        {
            auto rtOf = [&] (int retr, bool overlap)
            {
                GeProcessor p; p.setModSlot (0, slot (mo::SLfo1, "tail_tone", 0.7f)); p.clearModMatrix(); p.setModSlot (0, slot (mo::SLfo1, "tail_tone", 0.7f));
                setP (p, "lfo1_retrigger", (float) retr); setP (p, "lfo1_rate", 3.3f); setP (p, "core_voice_mode", 1.f);
                std::vector<std::pair<int, MidiMessage>> ev { { 0, MidiMessage::noteOn (1, G1, 1.f) } };
                if (! overlap) ev.push_back ({ 13000, MidiMessage::noteOff (1, G1) });
                ev.push_back ({ 26000, MidiMessage::noteOn (1, G1, 1.f) });
                auto y = hitProc (p, ev, 1.2);
                AudioBuffer<float> a (2, 12000), b (2, 12000);
                for (int c = 0; c < 2; ++c) { a.copyFrom (c, 0, y, c, 0, 12000); b.copyFrom (c, 0, y, c, 26000, 12000); }
                return diff (a, b);
            };
            const double kick = rtOf (2, false), free = rtOf (0, false), note = rtOf (1, true), kickOv = rtOf (2, true);
            check (kick < 1.0e-5 && kickOv < 1.0e-5 && free > 1.0e-3 && note > 1.0e-3, "M09 LFO RETRIGGER: ON KICK TRIGGER / FREE RUN / ON NOTE behave differently",
                   "two kicks differ: kick " + String (kick, 5) + ", free " + String (free, 5) + ", note (held) " + String (note, 5));
        }
        // 5. STEP SEQUENCER: steps, probability, ratchet, swing, directions
        {
            ParamFrame f = base; f[P::seqSync] = 0.f; f[P::seqRate] = 10.f; f[P::seqLength] = 4.f; f[P::seqSmooth] = 0.f;
            std::array<mo::Step, mo::maxSteps> st {}; const float vals[4] { -1.f, -0.2f, 0.4f, 1.f };
            for (int k = 0; k < 4; ++k) st[(size_t) k].value = vals[k];
            auto valuesOver = [&] (const ParamFrame& pf, const std::array<mo::Step, mo::maxSteps>& steps, int ticks)
            {
                auto d = dataOf ({ slot (mo::SSeq, "tail_tone", 0.5f) }, steps);
                mo::Engine e; e.reset (44100.0); e.scan (*d); e.setMatrixFrame (pf); ParamFrame out; mo::Ctx cx;
                std::vector<float> v; for (int t = 0; t < ticks; ++t) { e.tick (*d, pf, out, cx, 32); v.push_back (e.source (mo::SSeq)); } return v;
            };
            const int perStep = (int) (44100.0 / 10.0 / 32.0);                        // ticks per step
            const auto fwd = valuesOver (f, st, perStep * 8);
            bool steps = true; for (int k = 0; k < 8; ++k) steps &= std::abs (fwd[(size_t) (k * perStep + perStep / 2)] - vals[k % 4]) < 1e-4f;
            ParamFrame bw = f; bw[P::seqDir] = 1.f; const auto back = valuesOver (bw, st, perStep * 4);
            bool rev = true; for (int k = 0; k < 4; ++k) rev &= std::abs (back[(size_t) (k * perStep + perStep / 2)] - vals[3 - k]) < 1e-4f;
            auto pr = st; for (int k = 0; k < 4; ++k) pr[(size_t) k].prob = 0.5f;
            const auto p1 = valuesOver (f, pr, perStep * 32), p2 = valuesOver (f, pr, perStep * 32);
            int zeros = 0; for (int k = 0; k < 32; ++k) zeros += std::abs (p1[(size_t) (k * perStep + perStep / 2)]) < 1e-6f;
            auto ra = st; ra[0].ratchet = 4; ra[0].value = 1.f;
            const auto rt = valuesOver (f, ra, perStep);
            int edges = 0; for (size_t k = 1; k < rt.size(); ++k) edges += (rt[k] > 0.5f) != (rt[k - 1] > 0.5f);
            ParamFrame sw = f; sw[P::seqSwing] = 0.6f; const auto swung = valuesOver (sw, st, perStep * 4);
            int firstOf2 = -1; for (int t = 0; t < (int) swung.size(); ++t) if (std::abs (swung[(size_t) t] - vals[1]) < 1e-4f) { firstOf2 = t; break; }
            check (steps && rev && p1 == p2 && zeros > 6 && zeros < 26 && edges >= 6 && firstOf2 > perStep + 2, "M09 STEP SEQUENCER: steps, directions, probability (seeded), ratchet, swing",
                   String ("skipped ") + String (zeros) + "/32, ratchet edges " + String (edges) + ", swung step 2 at tick " + String (firstOf2) + " (straight " + String (perStep) + ")");
        }
        // 6. RANDOM: the same seed = the same kick; another seed = another; PER TRIGGER = every kick new
        {
            auto run = [&] (float seed, bool two)
            {
                GeProcessor p; p.clearModMatrix(); p.setModSlot (0, slot (mo::SRnd1, "pe_start", 0.3f));
                setP (p, "rnd1_seed", seed); setP (p, "rnd1_mode", 1.f);
                std::vector<std::pair<int, MidiMessage>> ev { { 0, MidiMessage::noteOn (1, G1, 1.f) } };
                if (two) ev.push_back ({ 20000, MidiMessage::noteOn (1, G1, 1.f) });
                return hitProc (p, ev, 0.9);
            };
            const auto a = run (5.f, true), b = run (5.f, true), c = run (6.f, true);
            AudioBuffer<float> h1 (2, 15000), h2 (2, 15000);
            for (int ch = 0; ch < 2; ++ch) { h1.copyFrom (ch, 0, a, ch, 0, 15000); h2.copyFrom (ch, 0, a, ch, 20000, 15000); }
            check (diff (a, b) == 0.0 && diff (a, c) > 1.0e-3 && diff (h1, h2) > 1.0e-3, "M09 RANDOMIZER: seed = repeatable, PER TRIGGER = a new value every kick");
        }
        // 7. one macro drives parameters in several modules (GRIT -> M01 drives + M05 distortion), BASE untouched
        {
            GeProcessor p; setP (p, "macro_grit", 1.f); setP (p, "dist1_on", 1.f);
            hitProc (p, { { 0, MidiMessage::noteOn (1, G1, 1.f) } }, 0.1);
            const auto& fin = p.getEngine().finalFrame(); const auto bs = p.frame();
            check (fin[P::tailDrive] > bs[P::tailDrive] + 0.05f && fin[P::dist1Drive] > bs[P::dist1Drive] + 0.05f && fin[P::bodyDrive] > bs[P::bodyDrive] + 0.05f
                   && std::abs (bs[P::tailDrive] - def (P::tailDrive).def) < 1e-6f,
                   "M09 MACRO MAPPING: GRIT moves drives in 2 modules, the base values stay", "tail drive " + String (bs[P::tailDrive], 2) + " -> " + String (fin[P::tailDrive], 2)
                   + ", dist 1 drive " + String (bs[P::dist1Drive], 1) + " -> " + String (fin[P::dist1Drive], 1));
        }
        // 9. safety: a safety level (master, limiter ceiling) only goes DOWN; no slot leaves the legal range; lookahead is not a target
        {
            ParamFrame f = base; f[P::macro_impact] = 1.f;
            auto d = dataOf ({ slot (mo::SMacro1, "core_master", 1.f, mo::PUniPos), slot (mo::SMacro1, "lim1_ceiling", 1.f, mo::PUniPos), slot (mo::SMacro1, "tail_tone", 5.f, mo::PUniPos),
                               slot (mo::SMacro1, "cmp1_lookahead", 1.f, mo::PUniPos) });
            mo::Engine e; e.reset (44100.0); e.scan (*d); e.setMatrixFrame (f); ParamFrame out; mo::Ctx cx; e.tick (*d, f, out, cx, 32);
            fge::modstate::Desc dd; dd.slot[0] = slot (mo::SMacro1, "cmp1_lookahead", 1.f); mo::Data dx; int unk = 0; fge::modstate::resolve (dd, dx, unk, 1);
            check (out[P::coreMaster] <= f[P::coreMaster] && out[P::lim1Ceil] <= f[P::lim1Ceil] && out[P::tailTone] <= def (P::tailTone).max && unk == 1 && d->slot[3].dst < 0,
                   "M09 SAFETY: master / ceiling never raised, ranges clamped, lookahead is no target");
        }
        // 10. presets / project: identical routing after save + load (state and user preset file), unknown targets reported
        {
            GeProcessor a; a.clearModMatrix(); a.setModSlot (3, slot (mo::SLfo1 + 2, "body_tone", -0.4f, mo::PUniNeg, mo::MMax, 0.1f));
            std::array<mo::Step, mo::maxSteps> st {}; st[2].value = 0.7f; st[2].ratchet = 3; a.setModSteps (st);
            MemoryBlock mb; a.getStateInformation (mb);
            GeProcessor b; b.setStateInformation (mb.getData(), (int) mb.getSize());
            const bool same = b.modDesc().slot[3] == a.modDesc().slot[3] && b.modDesc().slot[0].empty() && b.modDesc().step[2].ratchet == 3;
            auto xml = std::unique_ptr<XmlElement> (b.apvts.copyState().createXml());
            xml->getChildByName ("MODM")->setAttribute ("s5", slot (mo::SLfo1, "no_such_param", 0.3f).toText());
            const File tf = File::getSpecialLocation (File::tempDirectory).getChildFile ("m09test.4gp"); xml->writeTo (tf);
            GeProcessor c; c.loadUserPresetFile (tf); tf.deleteFile();
            check (same && c.modDesc().slot[3] == a.modDesc().slot[3] && c.modUnknownTargets() == 1, "M09 PRESET / PROJECT keep the matrix, unknown targets stay off and are counted");
        }
        // 11 + 12. audio stability (fast square LFOs on filters / drive / pitch) and realtime = export
        {
            GeProcessor p; p.clearModMatrix();
            p.setModSlot (0, slot (mo::SLfo1, "tail_tone", 0.8f)); p.setModSlot (1, slot (mo::SLfo1 + 1, "tail_drive", 0.8f)); p.setModSlot (2, slot (mo::SSeq, "pe_start", 0.5f));
            p.setModSlot (3, slot (mo::SRnd1, "body_tone", 0.5f)); p.setModSlot (4, slot (mo::SAmpTail, "tail_resonance", 0.6f)); p.setModSlot (5, slot (mo::SPitchEnv, "tail_tone", 0.3f));
            setP (p, "lfo1_wave", 4.f); setP (p, "lfo1_rate", 40.f); setP (p, "lfo2_wave", 6.f); setP (p, "lfo2_rate", 37.f);
            const auto rt = hitProc (p, { { 0, MidiMessage::noteOn (1, G1, (uint8) 127) } }, 0.6);
            const auto off = renderKick (p.frame(), G1, sr, 0.6, -1, 1.f, &p.shapes(), 0.0, -1.0, nullptr, nullptr, &p.distData(), nullptr, &p.modAudioCopy());
            bool finite = true; for (int c = 0; c < 2; ++c) for (int i = 0; i < rt.getNumSamples(); ++i) finite &= std::isfinite (rt.getSample (c, i));
            check (finite && peak (rt) < 4.f && diff (rt, off) < 1.0e-6, "M09 audio stability (40 Hz square LFO, random, envelopes) + realtime = export", "rt vs export " + String (diff (rt, off), 8));
        }
        // 13. the engine re-cooks only what moved: identical to re-cooking everything (every modulatable parameter, LFO on it)
        if (std::getenv ("FGE_QUICK") == nullptr)
        {
            ParamFrame f = base;
            for (auto* on : { "eq1_on", "dist1_on", "flt1_on", "res1_on", "cmp1_on", "ts1_on", "clp1_on", "lim1_on", "scr_on", "layer1_on", "noise_na_on", "tr_on", "osc1_on", "mb_on", "deq1_on" })
                if (idOf (on) >= 0) f[idOf (on)] = 1.f;
            StringArray bad; int n = 0;
            for (int id = 0; id < P::count; ++id)
            {
                if (! mo::modulatable (id) || mo::groupOf (id) == mo::GMod) continue;
                auto d = dataOf ({ slot (mo::SLfo1, def (id).id, 0.4f) });
                ParamFrame g = f; g[P::lfo1Rate] = 23.f;
                auto run = [&] (bool full)
                {
                    auto e = std::make_unique<Engine>(); e->prepare (sr, 256); e->setModData (d.get()); e->setHostBpm (150.0); e->modFullCook = full;
                    AudioBuffer<float> o (2, 6000); o.clear();
                    for (int pos = 0; pos < 6000; pos += 256)
                    { AudioBuffer<float> t (2, jmin (256, 6000 - pos)); t.clear(); MidiBuffer m; if (pos == 0) m.addEvent (MidiMessage::noteOn (1, G1, 1.f), 0);
                      e->process (t, m, g); for (int c = 0; c < 2; ++c) o.copyFrom (c, pos, t, c, 0, t.getNumSamples()); }
                    return o;
                };
                ++n;
                if (diff (run (false), run (true)) > 1.0e-7) bad.add (def (id).id);
            }
            check (bad.isEmpty(), "M09 partial re-cook = full re-cook for every modulatable parameter", String (n) + " parameters" + (bad.isEmpty() ? String() : ", WRONG GROUP: " + bad.joinIntoString (" ")));
        }
        // the owner's listening file: the MODERN kick, 4 hits per setting - dry, each MASTER MACRO at 100 %, then an LFO on the tail filter and a rhythmic sequencer
        {
            const int beat = (int) (0.4 * sr), fade = (int) (0.006 * sr);
            struct Demo { const char* name; std::function<void (GeProcessor&)> set; };
            const std::vector<Demo> demos {
                { "dry", [] (GeProcessor&) {} },
                { "IMPACT 100 %", [] (GeProcessor& q) { setP (q, "macro_impact", 1.f); } }, { "BODY 100 %", [] (GeProcessor& q) { setP (q, "macro_body", 1.f); } },
                { "TAIL 100 %", [] (GeProcessor& q) { setP (q, "macro_tail", 1.f); } }, { "PITCH 100 %", [] (GeProcessor& q) { setP (q, "macro_pitch", 1.f); } },
                { "GRIT 100 %", [] (GeProcessor& q) { setP (q, "macro_grit", 1.f); } }, { "SCREAM 100 %", [] (GeProcessor& q) { setP (q, "macro_scream", 1.f); } },
                { "WEIGHT 100 %", [] (GeProcessor& q) { setP (q, "macro_weight", 1.f); } }, { "CHAOS 100 %", [&] (GeProcessor& q) { setP (q, "macro_chaos", 1.f); } },
                { "LFO 1 (1/16, on every kick) > tail tone", [&] (GeProcessor& q) { q.setModSlot (30, slot (mo::SLfo1, "tail_tone", -0.35f)); setP (q, "lfo1_sync", 1.f); setP (q, "lfo1_division", 4.f); } },
                { "STEP SEQ (1/32) > tail drive + tone", [&] (GeProcessor& q) { q.setModSlot (30, slot (mo::SSeq, "tail_drive", 0.3f)); q.setModSlot (31, slot (mo::SSeq, "tail_tone", 0.25f));
                    std::array<mo::Step, mo::maxSteps> st {}; const float v[8] { 1.f, -1.f, 0.5f, -1.f, 1.f, 1.f, -0.5f, -1.f }; for (int k = 0; k < 8; ++k) st[(size_t) k].value = v[k];
                    q.setModSteps (st); setP (q, "seq_length", 8.f); setP (q, "seq_division", 5.f); setP (q, "seq_reset", 2.f); } } };
            AudioBuffer<float> demo (2, beat * 4 * (int) demos.size()); demo.clear();
            String order;
            for (size_t k = 0; k < demos.size(); ++k)
            {
                GeProcessor pp; pp.setCurrentProgram (1); demos[k].set (pp);
                std::vector<std::pair<int, MidiMessage>> ev; for (int b = 0; b < 4; ++b) ev.push_back ({ b * beat, MidiMessage::noteOn (1, G1, (uint8) 127) });
                auto x = hitProc (pp, ev, 4 * 0.4);
                for (int b = 0; b < 4; ++b) for (int i = 0; i < fade; ++i) for (int c = 0; c < 2; ++c) x.setSample (c, (b + 1) * beat - fade + i, x.getSample (c, (b + 1) * beat - fade + i) * (1.f - (float) i / (float) fade));
                for (int c = 0; c < 2; ++c) demo.copyFrom (c, (int) k * 4 * beat, x, c, 0, 4 * beat);
                order << String ((double) k * 1.6, 1) << " s  " << demos[k].name << "\n";
            }
            demo.applyGain (0.95f / jmax (1.0e-6f, peak (demo)));
            writeWav (outDir.getChildFile ("4ge_m09_macros_modulation.wav"), demo);
            outDir.getChildFile ("4ge_m09_macros_modulation.txt").replaceWithText (order);
        }
        // part 2 - MIDI LEARN: a CC source and a macro learn their controller; the CC moves the sound, the macro knob follows it
        {
            GeProcessor p; p.clearModMatrix(); p.setModSlot (0, slot (mo::SCc1 + 1, "tail_tone", 0.6f, mo::PUniPos));
            auto blockWith = [&] (std::vector<MidiMessage> msgs) { AudioBuffer<float> b (2, 512); b.clear(); MidiBuffer m; for (auto& x : msgs) m.addEvent (x, 0); p.processBlock (b, m); return b; };
            p.prepareToPlay (sr, 512);
            p.startMidiLearn (1); blockWith ({ MidiMessage::controllerEvent (1, 20, 64) }); p.serviceMidi();
            p.startMidiLearn (100 + 4); blockWith ({ MidiMessage::controllerEvent (1, 21, 10) }); p.serviceMidi();
            const bool learned = (int) p.frame()[P::cc2Num] == 20 && (int) p.modDesc().ccMacro[4] == 21;
            blockWith ({ MidiMessage::controllerEvent (1, 21, 127) }); p.serviceMidi();
            const bool macroMoved = p.frame()[P::macro_grit] > 0.99f;
            auto kick = [&] (int ccVal) { GeProcessor q; q.clearModMatrix(); q.setModSlot (0, slot (mo::SCc1 + 1, "tail_tone", 0.6f, mo::PUniPos)); setP (q, "cc2_number", 20.f);
                                          return hitProc (q, { { 0, MidiMessage::controllerEvent (1, 20, ccVal) }, { 0, MidiMessage::noteOn (1, G1, 1.f) } }, 0.4); };
            check (learned && macroMoved && diff (kick (0), kick (127)) > 1.0e-3, "M09 MIDI LEARN: CC source + macro learn, the CC moves the sound, the macro knob follows (one value for GUI / host / DSP)");
        }
        // part 2 - AUDIO FOLLOWER: high while the tail plays, 0 in silence (the gate), no NaN
        {
            GeProcessor p; p.clearModMatrix(); p.setModSlot (0, slot (mo::SFollower, "body_tone", 0.3f, mo::PUniPos)); setP (p, "fol_source", 3.f);
            p.prepareToPlay (sr, 512);
            float during = 0.f, after = 1.f;
            for (int blk = 0; blk < 200; ++blk)
            {
                AudioBuffer<float> b (2, 512); b.clear(); MidiBuffer m; if (blk == 0) m.addEvent (MidiMessage::noteOn (1, G1, 1.f), 0);
                p.processBlock (b, m);
                const float v = p.getEngine().srcMon[(size_t) mo::SFollower].load();
                if (blk == 10) during = v;
                if (blk == 199) after = v;
            }
            check (during > 0.3f && after == 0.f, "M09 AUDIO FOLLOWER: follows the tail, 0 in silence (gate)", "during " + String (during, 2) + ", after " + String (after, 3));
        }
        // part 2 - CUSTOM LFO through the drawn points + MACRO MORPH between two sets
        {
            mo::LfoShape sh; sh.n = 3; sh.x = { 0.f, 0.5f, 0.75f }; sh.y = { -1.f, 1.f, 0.f };
            const float a = mo::Engine::customAt (sh, 0.25f, false), b = mo::Engine::customAt (sh, 0.875f, false), c = mo::Engine::customAt (sh, 0.5f, true);
            GeProcessor p; p.storeMorph (false); setP (p, "macro_grit", 1.f); setP (p, "macro_body", 0.4f); p.storeMorph (true);
            setP (p, "macro_grit", 0.f); setP (p, "macro_body", 0.f); setP (p, "macro_morph_on", 1.f); setP (p, "macro_morph", 0.5f);
            hitProc (p, { { 0, MidiMessage::noteOn (1, G1, 1.f) } }, 0.1);
            const float g = p.getEngine().srcMon[(size_t) (mo::SMacro1 + 4)].load(), bo = p.getEngine().srcMon[(size_t) (mo::SMacro1 + 1)].load();
            check (std::abs (a) < 1e-4f && std::abs (b + 0.5f) < 1e-4f && std::abs (c - 1.f) < 1e-4f && std::abs (g - 0.5f) < 1e-3f && std::abs (bo - 0.2f) < 1e-3f,
                   "M09 CUSTOM LFO (points, linear / cubic) + MACRO MORPH (A -> B)", "custom " + String (a, 2) + " / " + String (b, 2) + " / " + String (c, 2) + ", morph GRIT " + String (g, 2) + " BODY " + String (bo, 2));
        }
        // PUNCH TYPE RAW (owner 2026-11-21, RAW_PUNCH.md): two architectures; SNAP != CRACK; DENSITY never raises the level; BODY COUPLING fills
        // the gap; the 4 acceptance presets keep PITCH -> PUNCH -> BODY -> TAIL readable (the crack is a short event, never a continuous noise)
        {
            auto punchOnly = [&] (std::initializer_list<std::pair<const char*, float>> kv)
            {
                auto f = ParamFrame::defaults();
                f[P::punchMode] = 6.f; f[P::mixBodyMute] = 1.f; f[P::mixTailMute] = 1.f; f[P::mixSubMute] = 1.f; f[P::tkMode] = 2.f; f[P::clkMode] = 2.f; f[P::spkMode] = 2.f;
                f[P::cnOn] = 0.f; f[P::ckOn] = 0.f;                                   // (the punch's own crack here; CRUNCH / CRACK have their own tests)
                for (auto& [id, x] : kv) f[fge::modstate::indexOf (id)] = x;
                return renderKick (f, 31, 44100.0, 0.4);
            };
            auto bandDb = [] (const AudioBuffer<float>& b, float fromMs, float toMs, float lo, float hi)
            {
                AudioBuffer<float> x (1, b.getNumSamples()); x.copyFrom (0, 0, b, 0, 0, b.getNumSamples());
                fge::dsp::bq::Biquad h1, h2, l1, l2; h1.hp (44100.0, lo, 0.7071); h2.hp (44100.0, lo, 0.7071); l1.lp (44100.0, hi, 0.7071); l2.lp (44100.0, hi, 0.7071);
                double e = 0.0; const int a = (int) (fromMs * 44.1f), z = jmin (b.getNumSamples(), (int) (toMs * 44.1f));
                for (int i = 0; i < b.getNumSamples(); ++i) { const float y = l2.tick (l1.tick (h2.tick (h1.tick (x.getSample (0, i))))); if (i >= a && i < z) e += (double) y * y; }
                return 10.f * std::log10 ((float) (e / jmax (1, z - a)) + 1.0e-12f);
            };
            auto peakDb = [] (const AudioBuffer<float>& b, float toMs) { float m = 0.f; for (int i = 0; i < jmin (b.getNumSamples(), (int) (toMs * 44.1f)); ++i) m = jmax (m, std::abs (b.getSample (0, i))); return Decibels::gainToDecibels (m, -120.f); };
            auto rmsDb = [] (const AudioBuffer<float>& b) { return Decibels::gainToDecibels (b.getRMSLevel (0, 0, b.getNumSamples()), -120.f); };
            // SNAP vs CRACK (both types): SNAP moves the first 3 ms more than the crack band at 5-40 ms; CRACK the other way
            bool independent = true; String ind;
            for (int t = 0; t < 2; ++t)
            {
                const char* snap = t == 0 ? "rc_snap" : "rk_snap"; const char* crack = t == 0 ? "rc_crack" : "rk_crack";
                const auto lo = punchOnly ({ { "rp_type", (float) t }, { snap, 0.1f }, { crack, 0.5f } }), hiS = punchOnly ({ { "rp_type", (float) t }, { snap, 1.f }, { crack, 0.5f } });
                const auto loC = punchOnly ({ { "rp_type", (float) t }, { snap, 0.5f }, { crack, 0.f } }), hiC = punchOnly ({ { "rp_type", (float) t }, { snap, 0.5f }, { crack, 1.f } });
                const float sTr = bandDb (hiS, 0, 2, 2000, 12000) - bandDb (lo, 0, 2, 2000, 12000), sCr = bandDb (hiS, 5, 40, 1000, 6000) - bandDb (lo, 5, 40, 1000, 6000);
                const float cTr = bandDb (hiC, 0, 2, 2000, 12000) - bandDb (loC, 0, 2, 2000, 12000), cCr = bandDb (hiC, 5, 40, 1000, 6000) - bandDb (loC, 5, 40, 1000, 6000);
                independent &= sTr > sCr + 1.f && cCr > cTr + 1.f && cCr > 3.f;
                ind << (t == 0 ? "CLASSIC" : " CRACKING") << " snap " << String (sTr, 1) << "/" << String (sCr, 1) << " crack " << String (cTr, 1) << "/" << String (cCr, 1);
            }
            // DENSITY (CRACKING): more harmonics at 5-40 ms, the punch level within 2 dB
            const auto d0 = punchOnly ({ { "rp_type", 1.f }, { "rk_density", 0.f } }), d1 = punchOnly ({ { "rp_type", 1.f }, { "rk_density", 1.f } });
            const bool density = std::abs (rmsDb (d1) - rmsDb (d0)) < 2.f && bandDb (d1, 5, 40, 3000, 12000) > bandDb (d0, 5, 40, 3000, 12000) + 1.f;
            // BODY COUPLING: more energy in the gap after the crack (40-90 ms, 150-1500 Hz) at 100 % than at 0 %
            bool coupling = true;
            for (int t = 0; t < 2; ++t)
            {
                const char* cp = t == 0 ? "rc_coupling" : "rk_coupling";
                coupling &= bandDb (punchOnly ({ { "rp_type", (float) t }, { cp, 1.f } }), 40, 90, 150, 1500) > bandDb (punchOnly ({ { "rp_type", (float) t }, { cp, 0.f } }), 40, 90, 150, 1500) + 3.f;
            }
            // the 4 acceptance presets (whole kicks): readable, the crack short (5-40 ms presence >> 200-350 ms presence), the note at the end
            bool presets = true; String pr;
            const auto& fp = fge::factoryPresets();
            for (auto* nm : { "RAW PUNCH - Classic Clean", "RAW PUNCH - Classic Crack", "RAW PUNCH - 2016 Standard", "RAW PUNCH - 2016 Extreme" })
            {
                auto it = std::find_if (fp.begin(), fp.end(), [nm] (auto& x) { return x.name == nm; });
                if (it == fp.end()) { presets = false; pr << nm << " missing "; continue; }
                auto f = ParamFrame::defaults(); for (auto& [id, x] : it->values) if (const int k = fge::modstate::indexOf (id); k >= 0) f[k] = x;
                f[P::cnOn] = 0.f; f[P::ckOn] = 0.f;                                  // (the punch's own crack; the CRUNCH runs into the body by design)
                const auto b = renderKick (f, 31, 44100.0, 0.6);
                auto fm = f; fm[P::mixPunchMute] = 1.f;
                const auto bm = renderKick (fm, 31, 44100.0, 0.6);
                const auto r = fge::dsp::analysis::analyse (b, 44100.0);
                // the RAW punch adds its crack at 5-40 ms and (almost) nothing at 150-350 ms: a short event, never a continuous noise
                const float early = bandDb (b, 5, 40, 1500, 6000) - bandDb (bm, 5, 40, 1500, 6000), late = bandDb (b, 150, 350, 1500, 6000) - bandDb (bm, 150, 350, 1500, 6000);
                const bool ok = early > 1.5f && late < 1.f && r.endHz > 40.f && r.endHz < 60.f && peakDb (b, 600) < 0.5f;
                presets &= ok;
                pr << String (nm).fromFirstOccurrenceOf ("- ", false, false) << " +" << String (early, 1) << " / +" << String (late, 1) << " dB, " << String (r.endHz, 0) << " Hz, peak " << String (peakDb (b, 600), 1) << (ok ? "; " : " FAIL; ");
            }
            check (independent && density && coupling && presets,
                   "PUNCH TYPE RAW: CLASSIC + CRACKING, SNAP and CRACK independent, DENSITY keeps the level, BODY COUPLING fills the gap, 4 presets readable",
                   ind + (density ? "" : " DENSITY!") + (coupling ? "" : " COUPLING!") + " | " + pr);
        }
        // DYNAMIC DISTORTED CRUNCH (owner 2026-11-21, RAW_CRUNCH.md): a held grind (not a click), no bass, its length from the PUNCH END +
        // BODY DURATION x BODY FOLLOW (the real envelopes), no level step at the punch / body boundary, OFF = as before
        {
            auto kick = [&] (std::initializer_list<std::pair<const char*, float>> kv)
            {
                auto f = ParamFrame::defaults(); f[P::punchMode] = 6.f; f[P::ckOn] = 0.f; f[P::cnOn] = 1.f;
                for (auto& [id, x] : kv) f[fge::modstate::indexOf (id)] = x;
                return renderKick (f, 31, 44100.0, 0.5);
            };
            auto layer = [&] (std::initializer_list<std::pair<const char*, float>> kv)
            {
                auto on = kick (kv); std::vector<std::pair<const char*, float>> v (kv); v.push_back ({ "cn_on", 0.f });
                auto f = ParamFrame::defaults(); f[P::punchMode] = 6.f; f[P::ckOn] = 0.f; f[P::cnOn] = 1.f; for (auto& [id, x] : v) f[fge::modstate::indexOf (id)] = x;
                const auto off = renderKick (f, 31, 44100.0, 0.5);
                for (int c = 0; c < on.getNumChannels(); ++c) on.addFrom (c, 0, off, c, 0, on.getNumSamples(), -1.f);
                return on;
            };
            auto bandDb = [] (const AudioBuffer<float>& b, float fromMs, float toMs, float lo, float hi)
            {
                fge::dsp::bq::Biquad h1, h2, l1, l2; h1.hp (44100.0, lo, 0.7071); h2.hp (44100.0, lo, 0.7071); l1.lp (44100.0, hi, 0.7071); l2.lp (44100.0, hi, 0.7071);
                double e = 0.0; const int a = (int) (fromMs * 44.1f), z = jmin (b.getNumSamples(), (int) (toMs * 44.1f));
                for (int i = 0; i < b.getNumSamples(); ++i) { const float y = l2.tick (l1.tick (h2.tick (h1.tick (b.getSample (0, i))))); if (i >= a && i < z) e += (double) y * y; }
                return 10.f * std::log10 ((float) (e / jmax (1, z - a)) + 1.0e-14f);
            };
            const auto l0 = layer ({ { "cn_follow", 0.4f } });
            const float pEnd = def (P::rcDecay).def;                                      // (RAW CLASSIC punch decay = the PUNCH END)
            // rework #2 (owner 2026-11-21): a TONAL crunch - the first hit the strongest, then a held dirty CZZ (never silence, never a 2nd punch),
            // its energy in the mids (200 Hz - 3 kHz, like the owner's 4 RAW references), not a noise (low spectral flatness)
            // (the owner's 4 RAW references: the level HELD ~150 ms, near square; the hit = a bright first 0-5 ms, then the top goes)
            const float hit = bandDb (l0, 20, 30, 200, 3000), tail = bandDb (l0, 50, 90, 200, 3000);   // (CRUNCH DELAY 20 ms: PUNCH -> CRUNCH)
            const float bright = bandDb (l0, 20, 25, 4000, 16000) - bandDb (l0, 50, 90, 4000, 16000);
            const bool shaped = hit > tail - 1.f && tail > hit - 12.f && tail > -50.f;          // (the bright 0-5 ms = the SNAP / CRACK layer, not the crunch)
            const bool mids = bandDb (l0, 0, 90, 200, 3000) > bandDb (l0, 0, 90, 3000, 16000) + 6.f;
            float flat = 1.f;
            {
                constexpr int order = 12, N = 1 << order; ::juce::dsp::FFT fft (order); std::vector<float> d (2 * N, 0.f);
                const int st = (int) (20 * 44.1f), n = jmin (N, (int) (60 * 44.1f));
                for (int i = 0; i < n; ++i) d[(size_t) i] = l0.getSample (0, st + i) * (0.5f - 0.5f * std::cos (6.2831853f * (float) i / (float) n));
                fft.performFrequencyOnlyForwardTransform (d.data());
                double lg = 0.0, ar = 0.0; int m = 0;
                for (int k = (int) (200.0 * N / 44100.0); k < (int) (3000.0 * N / 44100.0); ++k) { const double pw = (double) d[(size_t) k] * d[(size_t) k] + 1.0e-20; lg += std::log (pw); ar += pw; ++m; }
                flat = (float) (std::exp (lg / m) / (ar / m));
            }
            const bool tonal = flat < 0.2f;
            const bool noBass = bandDb (l0, 0, 150, 20, 120) < bandDb (l0, 0, 150, 200, 3000) - 15.f;
            const auto f0 = layer ({ { "cn_follow", 0.f }, { "cn_decay", 5.f } });
            const bool endsWithPunch = bandDb (f0, pEnd + 40.f, pEnd + 80.f, 200, 12000) < bandDb (f0, 25, 60, 200, 12000) - 30.f;
            const auto b1 = layer ({ { "cn_follow", 1.f }, { "body_length", 300.f }, { "cn_decay", 5.f } }), b2 = layer ({ { "cn_follow", 1.f }, { "body_length", 100.f }, { "cn_decay", 5.f } });
            const bool followsBody = bandDb (b1, pEnd + 120.f, pEnd + 200.f, 200, 12000) > bandDb (b2, pEnd + 120.f, pEnd + 200.f, 200, 12000) + 10.f;
            check (shaped && mids && tonal && noBass && endsWithPunch && followsBody,
                   "RAW CRUNCH = a TONAL layer (own sine below the punch -> tube -> asym -> hard clip): a hit + a dirty CZZ, mids, not a noise, no bass, BODY FOLLOW from the real phases",
                   String ("hit-tail ") + String (hit - tail, 1) + " dB, bright hit +" + String (bright, 1) + " dB, flatness " + String (flat, 2) + (shaped ? "" : " SHAPE!") + (mids ? "" : " MIDS!") + (tonal ? "" : " NOISE!")
                       + (noBass ? "" : " BASS!") + (endsWithPunch ? "" : " END!") + (followsBody ? "" : " FOLLOW!"));
        }
        // RAW PUNCH EXTENSION - CRACK / SNAP / BODY COUPLING (owner 2026-11-21, RAW_CRACK.md): tests A-G, OFF = the RAW punch as before, never with other punch types
        {
            auto kickWith = [&] (std::initializer_list<std::pair<const char*, float>> kv, std::initializer_list<std::pair<const char*, float>> more = {})
            {
                auto f = ParamFrame::defaults(); f[P::punchMode] = 6.f; f[P::ckModel] = 1.f;          // (the CLASSIC LAYER model)
                for (auto& [id, x] : kv) f[fge::modstate::indexOf (id)] = x;
                for (auto& [id, x] : more) f[fge::modstate::indexOf (id)] = x;
                return renderKick (f, 31, 44100.0, 0.4);
            };
            auto layer = [&] (std::initializer_list<std::pair<const char*, float>> kv)        // the crack layer alone = ON - OFF (it is added after everything that bends)
            {
                auto on = kickWith (kv, { { "cr_on", 1.f } }); const auto off = kickWith (kv, { { "cr_on", 0.f } });
                for (int c = 0; c < on.getNumChannels(); ++c) on.addFrom (c, 0, off, c, 0, on.getNumSamples(), -1.f);
                return on;
            };
            auto bandDb = [] (const AudioBuffer<float>& b, float fromMs, float toMs, float lo, float hi)
            {
                fge::dsp::bq::Biquad h1, h2, l1, l2; h1.hp (44100.0, lo, 0.7071); h2.hp (44100.0, lo, 0.7071); l1.lp (44100.0, hi, 0.7071); l2.lp (44100.0, hi, 0.7071);
                double e = 0.0; const int a = (int) (fromMs * 44.1f), z = jmin (b.getNumSamples(), (int) (toMs * 44.1f));
                for (int i = 0; i < b.getNumSamples(); ++i) { const float y = l2.tick (l1.tick (h2.tick (h1.tick (b.getSample (0, i))))); if (i >= a && i < z) e += (double) y * y; }
                return 10.f * std::log10 ((float) (e / jmax (1, z - a)) + 1.0e-14f);
            };
            auto flatness = [] (const float* x, int n)                                        // spectral flatness (geometric / arithmetic mean of the power), 1 = white noise
            {
                constexpr int order = 11, N = 1 << order; ::juce::dsp::FFT fft (order); std::vector<float> d (2 * N, 0.f);
                for (int i = 0; i < jmin (n, N); ++i) d[(size_t) i] = x[i] * (0.5f - 0.5f * std::cos (6.2831853f * (float) i / (float) jmin (n, N)));
                fft.performFrequencyOnlyForwardTransform (d.data());
                double lg = 0.0, ar = 0.0; int m = 0;
                for (int k = 10; k < N / 2 - 10; ++k) { const double pw = (double) d[(size_t) k] * d[(size_t) k] + 1.0e-20; lg += std::log (pw); ar += pw; ++m; }
                return (float) (std::exp (lg / m) / (ar / m));
            };
            // OFF = the RAW punch as before; other punch types never get it; ON with PUNCH TYPE RAW = there
            auto same = [] (const AudioBuffer<float>& a, const AudioBuffer<float>& b) { double d = 0.0; for (int i = 0; i < a.getNumSamples(); ++i) d += std::abs (a.getSample (0, i) - b.getSample (0, i)); return d < 1.0e-9; };
            const bool off = same (kickWith ({ { "punch_mode", 0.f }, { "cr_on", 1.f } }), kickWith ({ { "punch_mode", 0.f }, { "cr_on", 0.f } })) && ! same (kickWith ({ { "cr_on", 1.f } }), kickWith ({ { "cr_on", 0.f } }));
            const auto all = layer ({}), snapOnly = layer ({ { "cr_crack", 0.f } }), crackOnly = layer ({ { "cr_snap", 0.f } });
            // A SNAP ONLY: a hit with a low/mid part, never a bare click
            const bool a = bandDb (snapOnly, 0, 15, 100, 600) > bandDb (snapOnly, 0, 15, 2000, 12000) - 12.f && bandDb (snapOnly, 0, 15, 100, 12000) > -60.f;
            // B CRACK ONLY: harmonic, not noise (flatter = noise)
            AudioBuffer<float> wn (1, 1400); { Random r (3); for (int i = 0; i < 1400; ++i) wn.setSample (0, i, r.nextFloat() * 2.f - 1.f); }
            const float fCrack = flatness (crackOnly.getReadPointer (0) + (int) (5 * 44.1f), 1323), fNoise = flatness (wn.getReadPointer (0), 1323);
            const bool b = fCrack < 0.6f * fNoise;
            // C SNAP + CRACK: the crack band well above the snap alone
            const bool c = bandDb (all, 5, 40, 1000, 6000) > bandDb (snapOnly, 5, 40, 1000, 6000) + 6.f;
            // D BODY COUPLING: one shared hit - more energy at 20-60 ms in the body's band at 100 % than at 0 %
            const bool d = bandDb (layer ({ { "cr_coupling", 1.f } }), 20, 60, 200, 1500) > bandDb (layer ({ { "cr_coupling", 0.f } }), 20, 60, 200, 1500) + 3.f;
            // E HIGH CRACK: the body keeps its mass (60-200 ms, 150-400 Hz within 0.5 dB) and the crack has no sustain
            const auto k3 = kickWith ({ { "cr_on", 1.f }, { "cr_crack", 0.3f } }), k1 = kickWith ({ { "cr_on", 1.f }, { "cr_crack", 1.f } }), l1 = layer ({ { "cr_crack", 1.f } });
            const float bodyMove = std::abs (bandDb (k1, 60, 200, 150, 400) - bandDb (k3, 60, 200, 150, 400));
            const bool e = bodyMove < 0.5f && bandDb (l1, 100, 200, 1000, 6000) < bandDb (l1, 5, 40, 1000, 6000) - 20.f;
            // F RAW CLASSIC vs RAW CRACKING: clearly different
            const auto v0 = layer ({ { "rp_type", 0.f } }), v1 = layer ({ { "rp_type", 1.f } });
            float fd = 0.f; for (auto [lo, hi] : { std::pair<float, float> { 1000, 3000 }, { 3000, 6000 }, { 6000, 14000 } }) fd += std::abs (bandDb (v1, 5, 40, lo, hi) - bandDb (v0, 5, 40, lo, hi));
            const bool fv = fd > 3.f;
            // G DISTORTION SEPARATION: the kick's master clip / tail drive never change the crack
            const auto g0 = layer ({ { "master_clip_drive", 0.f } }), g1 = layer ({ { "master_clip_drive", def (fge::modstate::indexOf ("master_clip_drive")).max }, { "tail_drive", 1.f } });
            double gd = 0.0, ge = 0.0; for (int i = 0; i < g0.getNumSamples(); ++i) { gd += std::abs (g1.getSample (0, i) - g0.getSample (0, i)); ge += std::abs (g0.getSample (0, i)); }
            const bool g = gd < 1.0e-3 * ge;
            // peaks: the RAW ATTACK BUS ceiling at the top of everything
            const auto hot = layer ({ { "cr_level", 6.f }, { "cr_crack", 1.f }, { "cr_snap", 1.f }, { "cr_drive", 36.f }, { "cr_high", 12.f } });
            const bool peaks = hot.getMagnitude (0, 0, hot.getNumSamples()) <= 2.01f;
            check (off && a && b && c && d && e && fv && g && peaks,
                   "RAW PUNCH + CRACK: OFF = as before (never other punch types), A snap = a hit, B crack = harmonic (not noise), C, D coupling, E no mud, F CLASSIC != CRACKING, G main drive never touches the crack",
                   String ("flatness ") + String (fCrack, 2) + " vs noise " + String (fNoise, 2) + ", body move " + String (bodyMove, 2) + " dB, variants " + String (fd, 1) + " dB"
                       + (off ? "" : " OFF!") + (a ? "" : " A!") + (b ? "" : " B!") + (c ? "" : " C!") + (d ? "" : " D!") + (e ? "" : " E!") + (fv ? "" : " F!") + (g ? "" : " G!") + (peaks ? "" : " PEAK!"));
        }
        // TRANSIENT CRACK + CRACK REVERB (owner 2026-11-21 REWORK): one short event (2-25 ms), a high peak, the PUNCH scales it,
        // CRACK REVERB routing PRE / POST / PARALLEL each its own sound, MIX 0 = the dry crack exactly, SOLO plays only the crack
        {
            auto solo = [&] (std::initializer_list<std::pair<const char*, float>> kv)
            {
                auto f = ParamFrame::defaults(); f[P::punchMode] = 6.f; f[P::ckOn] = 1.f; f[P::ckModel] = 0.f; f[P::ckListen] = 5.f;   // SOLO FINAL
                for (auto& [id, x] : kv) f[fge::modstate::indexOf (id)] = x;
                return renderKick (f, 31, 44100.0, 0.4);
            };
            auto rmsDb = [] (const AudioBuffer<float>& b, float fromMs, float toMs)
            {
                double e = 0.0; const int a = (int) (fromMs * 44.1f), z = jmin (b.getNumSamples(), (int) (toMs * 44.1f));
                for (int i = a; i < z; ++i) e += (double) b.getSample (0, i) * b.getSample (0, i);
                return 10.f * std::log10 ((float) (e / jmax (1, z - a)) + 1.0e-14f);
            };
            auto diffDb = [&] (const AudioBuffer<float>& x, const AudioBuffer<float>& y)
            {
                AudioBuffer<float> d (x); d.addFrom (0, 0, y, 0, 0, d.getNumSamples(), -1.f);
                return rmsDb (d, 0, 300) - rmsDb (x, 0, 300);
            };
            // the DRY crack (reverb off): short - its energy is gone ~5 ms after its width (WIDTH 50 % ~ 10 ms), a high crest
            const auto dry = solo ({ { "cr_rv_on", 0.f }, { "cr_cbody", 0.f } });
            int pk = 0; float pv = 0.f; for (int i = 0; i < dry.getNumSamples(); ++i) if (std::abs (dry.getSample (0, i)) > pv) { pv = std::abs (dry.getSample (0, i)); pk = i; }
            const float pkMs = (float) pk / 44.1f;
            const bool shortEv = rmsDb (dry, pkMs + 16.f, pkMs + 60.f) < rmsDb (dry, pkMs - 1.f, pkMs + 6.f) - 40.f;
            const bool punchScales = solo ({ { "punch_level", -60.f } }).getMagnitude (0, 0, 4000) < 1.0e-5f;
            const auto mix0 = solo ({ { "cr_rv_mix", 0.f }, { "cr_cbody", 0.f } });
            AudioBuffer<float> dm (dry); dm.addFrom (0, 0, mix0, 0, 0, dm.getNumSamples(), -1.f);
            const auto dry2 = solo ({ { "cr_rv_on", 0.f }, { "cr_cbody", 0.f } });
            AudioBuffer<float> dd (dry); dd.addFrom (0, 0, dry2, 0, 0, dd.getNumSamples(), -1.f);
            const bool mixZeroDry = rmsDb (dm, 0, 300) < jmax (-150.f, rmsDb (dd, 0, 300) + 1.f);     // (as close as two renders of the same dry crack)
            const auto pre = solo ({ { "cr_rv_route", 0.f }, { "cr_rv_mix", 0.6f } }), post = solo ({ { "cr_rv_route", 1.f }, { "cr_rv_mix", 0.6f } }),
                       par = solo ({ { "cr_rv_route", 2.f }, { "cr_rv_mix", 0.6f } });
            const float dPrePost = diffDb (pre, post), dPrePar = diffDb (pre, par), dPostPar = diffDb (post, par);
            const bool routes = dPrePost > -12.f && dPrePar > -12.f && dPostPar > -20.f;
            // never a long noise: with the GATE the wet is gone after its DECAY; no sub from the crack
            const auto wet = solo ({ { "cr_listen", 3.f }, { "cr_rv_mix", 1.f }, { "cr_rv_decay", 300.f } });
            const bool gated = rmsDb (wet, 130.f, 260.f) < rmsDb (wet, 0.f, 30.f) - 45.f;          // (the output DC blocker leaves a far, harmless residue)
            fge::dsp::bq::Biquad l1, l2; l1.lp (44100.0, 100.0, 0.7071); l2.lp (44100.0, 100.0, 0.7071);
            AudioBuffer<float> lo (pre); for (int i = 0; i < lo.getNumSamples(); ++i) lo.setSample (0, i, l2.tick (l1.tick (lo.getSample (0, i))));
            const bool noSub = rmsDb (lo, 0, 200) < rmsDb (pre, 0, 200) - 20.f;
            check (shortEv && punchScales && mixZeroDry && routes && gated && noSub,
                   "TRANSIENT CRACK + CRACK REVERB: a short event, PUNCH 0 = no crack, MIX 0 = the dry crack, PRE / POST / PARALLEL differ, GATE ends the wet, no sub",
                   String ("peak at ") + String (pkMs, 1) + " ms, mix0 " + String (rmsDb (dm, 0, 300), 1) + " / same " + String (rmsDb (dd, 0, 300), 1) + " dB" + ", dry " + String (rmsDb (dry, 0, 30), 1) + " ms, routes PRE-POST " + String (dPrePost, 1) + " PRE-PAR " + String (dPrePar, 1) + " POST-PAR " + String (dPostPar, 1) + " dB"
                       + (shortEv ? "" : " LONG!") + (punchScales ? "" : " PUNCH!") + (mixZeroDry ? "" : " MIX0!") + (routes ? "" : " ROUTES!") + (gated ? "" : " GATE!") + (noSub ? "" : " SUB!"));
        }
        // TAIL TYPE HARDCORE (owner spec 2026-11-24): the 4 profiles = one engine; each plays, UPTEMPO is the shortest (BPM grid), GABBER the
        // longest, the tail lands on the note (KICK = BASSLINE), 1 / 2 / 3 STAGES and ASYMMETRY each change the kick, PUNCH 0 dB = the engine only
        {
            auto styleKick = [&] (int st, std::initializer_list<std::pair<const char*, float>> kv)
            {
                auto f = fge::style::onFrame (ParamFrame::defaults(), st);
                for (auto& [id, x] : kv) f[fge::modstate::indexOf (id)] = x;
                return renderKick (f, 31, 44100.0, 0.6, -1, 1.f, nullptr, 180.0);
            };
            auto endMs = [] (const AudioBuffer<float>& b)
            {
                for (int i = b.getNumSamples() - 1; i > 0; --i) if (std::abs (b.getSample (0, i)) > 0.01f * b.getMagnitude (0, 0, b.getNumSamples())) return (float) i / 44.1f;
                return 0.f;
            };
            auto f0 = [] (const AudioBuffer<float>& src, float fromMs, float toMs)
            {
                // (zero crossings of the FUNDAMENTAL: 4 one-pole low-passes at 90 Hz first - the GABBER profile's odd harmonics
                //  (MID SCREAM FOLLOW PITCH, the owner's kick-8 rebuild 2026-11-28) cross zero more often than the note)
                AudioBuffer<float> b (src); float z[4] {}; const float c = 1.f - std::exp (-2.f * 3.14159265f * 90.f / 44100.f);
                for (int i = 0; i < b.getNumSamples(); ++i) { float x = b.getSample (0, i); for (auto& zz : z) { zz += c * (x - zz); x = zz; } b.setSample (0, i, x); }
                int n = 0, first = -1, last = -1;
                for (int i = (int) (fromMs * 44.1f); i < (int) (toMs * 44.1f) - 1; ++i)
                    if (b.getSample (0, i) < 0.f && b.getSample (0, i + 1) >= 0.f) { if (first < 0) first = i; last = i; ++n; }
                return n > 1 ? 44100.f * (float) (n - 1) / (float) (last - first) : 0.f;
            };
            const auto g = styleKick (fge::style::Gabber, {}), m = styleKick (fge::style::Millennium, {}), h = styleKick (fge::style::Hardcore, {}), u = styleKick (fge::style::Uptempo, {});
            bool plays = true; for (auto* b : { &g, &m, &h, &u }) plays = plays && b->getMagnitude (0, 0, b->getNumSamples()) > 0.05f && ! std::isnan (b->getSample (0, 1000));
            const float eg = endMs (g), eu = endMs (u);
            const float fg = f0 (g, 150.f, 250.f), note = 440.f * std::exp2 ((31.f - 69.f) / 12.f);
            const bool onNote = std::abs (fg - note) / note < 0.08f;
            auto diff = [] (const AudioBuffer<float>& x, const AudioBuffer<float>& y)
            { double e = 0, d = 0; for (int i = 0; i < jmin (x.getNumSamples(), y.getNumSamples()); ++i) { e += (double) x.getSample (0, i) * x.getSample (0, i); d += std::pow ((double) x.getSample (0, i) - y.getSample (0, i), 2.0); } return (float) (10.0 * std::log10 (d / jmax (1.0e-12, e))); };
            // (STAGES / ASYMMETRY compared at a moderate drive: at full drive every stage ends in a square anyway)
            //  (the engine is tested, not the profile: the HARDCORE profile itself runs 2 stages without asymmetry since the OPS 31 rebuild)
            const auto s1 = styleKick (fge::style::Hardcore, { { "hc_stages", 0.f }, { "hc_d1", 6.f }, { "hc_clip", 0.f }, { "hc_asym", 0.6f }, { "hc_bias", 0.3f } }),
                       s2 = styleKick (fge::style::Hardcore, { { "hc_stages", 1.f }, { "hc_d1", 6.f }, { "hc_clip", 0.f }, { "hc_asym", 0.6f }, { "hc_bias", 0.3f } }),
                       s3 = styleKick (fge::style::Hardcore, { { "hc_stages", 2.f }, { "hc_d1", 6.f }, { "hc_clip", 0.f }, { "hc_asym", 0.6f }, { "hc_bias", 0.3f } });
            const auto a0 = styleKick (fge::style::Hardcore, { { "hc_stages", 2.f }, { "hc_asym", 0.f } }), a1 = styleKick (fge::style::Hardcore, { { "hc_stages", 2.f }, { "hc_asym", 0.7f }, { "hc_bias", 0.3f } });
            const float d12 = diff (s1, s2), d23 = diff (s2, s3), dA = diff (a1, a0);
            const bool stages = d12 > -30.f && d23 > -30.f, asym = dA > -30.f;
            check (plays && eu < eg - 60.f && onNote && stages && asym,
                   "TAIL TYPE HARDCORE: GABBER / MILLENNIUM / HARDCORE / UPTEMPO play from one engine; UPTEMPO short, GABBER long, the tail on the note, STAGES / ASYMMETRY change it",
                   String ("end GABBER ") + String (eg, 0) + " / UPTEMPO " + String (eu, 0) + " ms, tail " + String (fg, 1) + " Hz (note " + String (note, 1) + "), stages 1-2 " + String (d12, 1) + " / 2-3 " + String (d23, 1) + " dB, asym " + String (dA, 1) + " dB"
                       + (plays ? "" : " SILENT!") + (onNote ? "" : " PITCH!") + (stages ? "" : " STAGES!") + (asym ? "" : " ASYM!"));
        }
        // TAIL RISE (owner 2026-11-21, TAIL_RISE.md): BPM grid sync (the window follows the tempo), peaks controlled, PITCH goes up, style defaults
        {
            auto kick = [&] (std::initializer_list<std::pair<const char*, float>> kv, double bpm)
            {
                auto f = ParamFrame::defaults(); f[P::coreLength] = 700.f; f[P::coreAutoLen] = 0.f;
                for (auto& [id, x] : kv) f[fge::modstate::indexOf (id)] = x;
                return renderKick (f, 31, 44100.0, 0.75, -1, 1.f, nullptr, bpm);
            };
            auto win = [] (const AudioBuffer<float>& b, float a, float z) { const int i0 = (int) (a * 44.1f), n = jmin (b.getNumSamples(), (int) (z * 44.1f)) - i0; return Decibels::gainToDecibels (b.getRMSLevel (0, i0, n), -120.f); };
            auto pk = [] (const AudioBuffer<float>& b) { return Decibels::gainToDecibels (b.getMagnitude (0, 0, b.getNumSamples()), -120.f); };
            const std::initializer_list<std::pair<const char*, float>> power { { "rs_on", 1.f }, { "rs_mode", 0.f }, { "rs_amount", 1.f }, { "rs_start", 0.75f } };
            const auto off150 = kick ({}, 150.0), on150 = kick (power, 150.0), off200 = kick ({}, 200.0), on200 = kick (power, 200.0);
            // 150 BPM, 1/4 = 400 ms: the rise lives at 300-400 ms; at 200 BPM (300 ms) at 225-300 ms, gone (FADE 30 ms) by 340
            const float g150 = win (on150, 340, 400) - win (off150, 340, 400), pre150 = std::abs (win (on150, 100, 290) - win (off150, 100, 290));
            const float g200 = win (on200, 260, 300) - win (off200, 260, 300), after200 = std::abs (win (on200, 345, 400) - win (off200, 345, 400));
            const bool sync = g150 > 3.f && pre150 < 0.1f && g200 > 1.5f && after200 < 0.1f;
            const bool peaks = pk (on150) <= pk (off150) + 1.f;
            // PITCH: the tail goes up inside the window
            const auto pf = kick ({ { "rs_on", 1.f }, { "rs_mode", 2.f }, { "rs_amount", 1.f }, { "rs_start", 0.5f }, { "rs_pitch_range", 12.f } }, 150.0);
            const auto ra = fge::dsp::analysis::analyse (pf, 44100.0);
            auto pitchAt = [&] (float ms) { const int k = (int) (ms / 5.f); return k < (int) ra.pitch.size() ? ra.pitch[(size_t) k] : 0.f; };
            const bool pitch = pitchAt (380) > pitchAt (180) * 1.25f;
            // the style defaults (TAIL_RISE.md 9)
            bool styles = false;
            { float mode = -1, amt = -1, on = -1; for (auto& [i, x] : fge::style::values (fge::style::Raw)) { if (i == P::rsMode) mode = x; if (i == P::rsAmount) amt = x; if (i == P::rsOn) on = x; }
              float eon = -1; for (auto& [i, x] : fge::style::values (fge::style::Early)) if (i == P::rsOn) eon = x;
              styles = on == 1.f && mode == 1.f && std::abs (amt - 0.55f) < 0.01f && eon == 0.f; }
            check (sync && peaks && pitch && styles, "TAIL RISE: synced to the BPM grid (150 vs 200 BPM), nothing before the window, peaks controlled, PITCH goes up, style defaults",
                   "150: +" + String (g150, 1) + " dB (before " + String (pre150, 2) + "), 200: +" + String (g200, 1) + " dB (after " + String (after200, 2) + "), peak " + String (pk (on150) - pk (off150), 2)
                       + " dB, pitch " + String (pitchAt (180), 0) + " -> " + String (pitchAt (380), 0) + " Hz" + (styles ? "" : " STYLES!"));
        }
        // KICK VARIATION (owner 2026-11-20/21, VARIATION_DNA.md): KEEP stays (knobs AND measured), versions repeatable / different,
        // every version rendered + measured + checked (the note never moves), directions measured, 7 different picks, pick / undo / morph / back,
        // NEW KICK IN STYLE, HUMANIZE per hit (never a knob)
        {
            namespace kv = fge::kv;
            GeProcessor p;
            fge::style::apply (p, fge::variant::Euphoric, false);
            auto s = kv::load (p);
            s.mode.fill (kv::Free); s.mode[kv::GPitch] = kv::Keep; s.mode[kv::GLength] = kv::Keep;
            s.mode[kv::GTail] = kv::Evolve; s.dir[kv::GTail] = 1; s.mode[kv::GDirt] = kv::Evolve; s.dir[kv::GDirt] = 0;
            s.variation = 0.6f; kv::save (p, s);
            const auto base = p.frame();
            const auto v1 = kv::mutateOne (base, s, fge::variant::Euphoric, 11), v1b = kv::mutateOne (base, s, fge::variant::Euphoric, 11), v2 = kv::mutateOne (base, s, fge::variant::Euphoric, 12);
            bool keep = true; for (int k : kv::geneIds()[kv::GPitch]) keep &= v1[k] == base[k];
            const bool same = v1.v == v1b.v, differ = v1.v != v2.v;
            // the whole pipeline offline
            auto q = kv::makeRequest (p, false);
            bool anyDealt = true; { int up = 0, dn = 0; for (auto& sg : q->signs) { up += sg[kv::GDirt] > 0; dn += sg[kv::GDirt] < 0; } anyDealt = up >= 5 && dn >= 5; }
            const auto t0 = Time::getMillisecondCounterHiRes();
            const auto r = kv::VariationWorker::process (*q);
            const double ms = Time::getMillisecondCounterHiRes() - t0;
            kv::accept (p, r);
            // re-measure every pick: the note, KEEP PITCH, BRIGHTER reached
            bool noteOk = true, keepOk = true, brighter = true, notCopies = true;
            {
                auto meas = [&] (const ParamFrame& f) { kv::Probe x; x.r = fge::dsp::analysis::analyse (renderKick (f, q->note, 44100.0, q->seconds, -1, 1.f, &q->bank), 44100.0); return x; };
                const auto B = meas (base);
                std::vector<kv::Probe> ps;
                for (auto& v : p.kvWork.versions)
                {
                    const auto P = meas (v); ps.push_back (P);
                    noteOk &= kv::hardRule (P, B) != "note moved";
                    keepOk &= std::abs (kv::partMetric (kv::GPitch, P, B)) <= kv::keepTolerance[kv::GPitch] * (r.relaxed ? 2.f : 1.f);
                    brighter &= kv::partMetric (kv::GTail, P, B) >= kv::dirThreshold[kv::GTail] / (r.relaxed ? 2.f : 1.f);
                }
                for (size_t i = 0; i < ps.size(); ++i) for (size_t j = i + 1; j < ps.size(); ++j) notCopies &= kv::heardDistance (ps[i], ps[j]) > 0.05f;
            }
            const bool seven = p.kvWork.versions.size() == 7 && p.frame().v == base.v && p.kvWork.waveHi.size() == 8;
            kv::select (p, 2); const bool picked = p.frame().v != base.v;
            p.undo.undo(); const bool undone = p.frame().v == base.v;
            kv::select (p, 2); kv::commit (p, p.frame(), kv::morphFrame (p.kvWork.base, p.kvWork.versions[2], 0.5f), "Morph");
            const auto half = p.frame();
            kv::select (p, -1); const bool back = p.frame().v == base.v;
            bool between = false; for (int k = 0; k < P::count; ++k) between |= def (k).kind == Kind::Float && half[k] != base[k] && half[k] != p.kvWork.versions[2][k];
            // NEW KICK IN STYLE: from scratch within ZAAG - the ZAAG tail type, the BASE not used, still the note
            kv::setStyle (p, fge::variant::Zaag);
            auto qf = kv::makeRequest (p, true);
            const auto rf = kv::VariationWorker::process (*qf);
            kv::accept (p, rf);
            int zaag = 0; { std::set<int> eng; for (auto& v : p.kvWork.versions) eng.insert (v.idx (P::tailEngine)); zaag = (int) eng.size(); }   // ALL STYLES: the new kicks come from different styles (tail types)
            // LOCK (owner 2026-12-04): V5 locked -> the next NEW KICK keeps V5 at its place, the other 6 are new
            bool lockOk = false;
            {
                const auto before = p.kvWork.versions; p.kvWork.locked[4] = true;
                auto ql = kv::makeRequest (p, true); const bool sent = ql->locked.size() == 1;
                kv::accept (p, kv::VariationWorker::process (*ql));
                int fresh = 0; for (size_t i = 0; i < p.kvWork.versions.size(); ++i) if (i != 4) fresh += p.kvWork.versions[i].v != before[i].v ? 1 : 0;
                lockOk = sent && p.kvWork.versions.size() == 7 && p.kvWork.versions[4].v == before[4].v && p.kvWork.locked[4] && fresh == 6 && p.kvWork.waveHi.size() == 8;
                p.kvWork.locked[4] = false;
            }
            // SAVE (the disk): V3 -> a user preset, the sound now unchanged, loading it gives V3's knobs
            {
                const auto now = p.frame();
                const auto nm = kv::saveVersion (p, 2);
                const auto file = p.io.folder().getChildFile (nm + ".4gp");
                GeProcessor l; const bool loaded = nm.isNotEmpty() && l.loadUserPresetFile (file);
                int off = 0; for (int k = 0; k < P::count; ++k) off += std::abs (l.frame()[k] - p.kvWork.versions[2][k]) > 1.0e-3f * (1.f + std::abs (p.kvWork.versions[2][k])) ? 1 : 0;
                lockOk &= loaded && off == 0 && p.frame().v == now.v;
                if (! (loaded && off == 0)) printf ("   save: loaded %d, %d params differ\n", (int) loaded, off);
                file.deleteFile();
            }
            // HUMANIZE: two hits differ, 0 = identical (the engine, per hit)
            auto hits = [&] (float h)
            {
                auto f = ParamFrame::defaults(); f[P::kvHumanize] = h;
                auto e = std::make_unique<Engine>(); e->prepare (44100.0, 512);
                AudioBuffer<float> b (2, 44544); b.clear();
                for (int pos = 0; pos < b.getNumSamples(); pos += 512)
                {
                    AudioBuffer<float> blk (b.getArrayOfWritePointers(), 2, pos, 512); MidiBuffer m;
                    if (pos == 0 || pos == 22016) m.addEvent (MidiMessage::noteOn (1, 31, 1.f), 0);
                    e->process (blk, m, f);
                }
                double d = 0.0; for (int i = 0; i < 8000; ++i) d += std::abs (b.getSample (0, i) - b.getSample (0, 22016 + i));
                return d;
            };
            const double h0 = hits (0.f), h1 = hits (1.f);
            check (keep && same && differ && anyDealt && seven && noteOk && keepOk && brighter && notCopies && picked && undone && back && between
                       && rf.picked.size() == 7 && zaag >= 3 && h1 > h0 * 2.0 + 1.0e-3 && lockOk,
                   "KICK VARIATION: KEEP (knobs + measured), the note locked, TAIL BRIGHTER measured, ANY dealt both ways, 7 different picks, pick / undo / morph / back, NEW KICK from every style, a LOCKED version stays, SAVE a version as a preset, HUMANIZE per hit",
                   String (r.passed) + " of " + String (r.tried) + " passed" + (r.relaxed ? " (relaxed)" : "") + ", " + String (ms / 1000.0, 1) + " s; rejects: "
                       + r.rejects.joinIntoString (", ").substring (0, 160) + "; tail types " + String (zaag) + "; humanize " + String (h0, 4) + " -> " + String (h1, 3)
                       + (noteOk ? "" : " NOTE!") + (keepOk ? "" : " KEEP!") + (brighter ? "" : " BRIGHT!") + (notCopies ? "" : " COPIES!") + (anyDealt ? "" : " ANY!") + (lockOk ? "" : " LOCK!"));
        }
        // part 2 - VARIANT RANDOMIZER: styles keep their ranges, seed repeatable, locks, level matched, one undo step, regenerate
        {
            auto run = [&] (int style, int seed, uint32_t locks = 0) { GeProcessor p; fge::variant::Settings v; v.style = style; v.seed = seed; v.locks = locks; fge::variant::save (p, v); fge::variant::apply (p, v); return p.frame(); };
            bool early = true, raw = true;
            for (int sd = 1; sd <= 6; ++sd)
            {
                const auto e = run (fge::variant::Early, sd), r = run (fge::variant::Raw, sd), eu = run (fge::variant::Euphoric, sd);
                // EARLY 2004-08: a PUNCH, little drive, a room / EUPHORIC (the owner's kick 2026-11-13): low punch, high BODY, tail from ~760 Hz
                early &= e.idx (P::tailChar) <= 2 && ! e.on (P::scrOn) && e.idx (P::punchMode) == 0 && e[P::tailDrive] <= 0.501f && e[P::tailRoom] >= 0.199f
                         && ! eu.on (P::scrOn) && eu.idx (P::punchMode) == 2 && eu[P::pshMidFreq] >= 799.f && eu[P::bodyPitch] >= 949.f && eu[P::peStart] >= 649.f && eu[P::tailDrive] <= 0.751f;
                raw &= r.idx (P::tailChar) >= 3 && r[P::tailDrive] >= 0.649f;
            }
            const auto a = run (fge::variant::Modern, 42), b = run (fge::variant::Modern, 42), c = run (fge::variant::Modern, 43);
            bool same = true, other = false; for (int i = 0; i < P::count; ++i) { same &= a[i] == b[i]; other |= a[i] != c[i]; }
            const auto lk = run (fge::variant::Raw, 5, 1u << fge::variant::ATail); const auto d0 = ParamFrame::defaults();
            const bool locked = std::abs (lk[P::tailDrive] - d0[P::tailDrive]) < 1e-4f && std::abs (lk[P::tailTone] - d0[P::tailTone]) < 0.1f && std::abs (lk[P::peStart] - d0[P::peStart]) > 1.f;
            GeProcessor p; const double r0 = fge::variant::kickRms (p);
            fge::variant::Settings v; v.style = fge::variant::Raw; v.seed = 9; fge::variant::save (p, v); fge::variant::apply (p, v);
            const double r1 = fge::variant::kickRms (p); const auto f1 = p.frame();
            fge::variant::apply (p, v, true); const auto f2 = p.frame();
            bool regen = true; for (int i = 0; i < P::count; ++i) regen &= std::abs (f1[i] - f2[i]) < 1e-4f;
            p.undo.undo(); p.undo.undo();
            const bool undone = std::abs (p.frame()[P::tailDrive] - d0[P::tailDrive]) < 1e-5f;
            const double lvl = 20.0 * std::log10 (r1 / r0);
            check (early && raw && same && other && locked && std::abs (lvl) < 1.5 && regen && undone, "M09 VARIANT RANDOMIZER: style ranges, seed, locks, level matched, regenerate, undo",
                   String (early ? "" : "EARLY range! ") + (raw ? "" : "RAW range! ") + (same ? "" : "seed! ") + (locked ? "" : "lock! ") + (regen ? "" : "regenerate! ") + (undone ? "" : "undo! ")
                   + "level " + String (lvl, 2) + " dB");
        }
        // 14. CPU: 32 slots of LFO / sequencer / random / envelopes
        {
            GeProcessor full; full.clearModMatrix();
            const char* tg[8] { "tail_tone", "body_tone", "tail_drive", "pe_start", "tail_resonance", "punch_drive", "body_drive", "sub_drive" };
            for (int k = 0; k < 32; ++k) full.setModSlot (k, slot (k < 8 ? mo::SLfo1 + k : k < 16 ? mo::SSeq : k < 24 ? mo::SRnd1 + (k & 1) : mo::SAmpPunch + (k % 5), tg[k % 8], 0.1f));
            GeProcessor plain; const double c0 = cpuTime (plain, 1.0), c1 = cpuTime (full, 1.0);
            check (c1 < 2.0 * c0 + 0.01, "M09 CPU with 32 active slots", String (100.0 * c0, 1) + " % -> " + String (100.0 * c1, 1) + " %");
        }
    }
    // ---------------------------------------------------------------- module 10: advanced sample engine (MODULE10.md 13)
    {
        using fge::dsp::SampleData; using fge::dsp::SampleSettings; using fge::dsp::SamplePlayer;
        const double er = 44100.0 * 4.0;                                                  // the engine rate
        const File dir = File::getSpecialLocation (File::tempDirectory).getChildFile ("fge_m10_" + String (Time::currentTimeMillis())); dir.deleteRecursively(); dir.createDirectory();
        auto sine = [] (int ch, double rate, double secs, double hz, float amp = 0.5f, float dc = 0.f)
        {
            AudioBuffer<float> b (ch, (int) (rate * secs));
            for (int c = 0; c < ch; ++c) for (int i = 0; i < b.getNumSamples(); ++i) b.setSample (c, i, dc + amp * (float) std::sin (2.0 * MathConstants<double>::pi * hz * i / rate + c * 0.3));
            return b;
        };
        auto mkData = [&] (const AudioBuffer<float>& b, double rate) { return fge::smp::prepare (b, rate, er, 1); };
        // plays one SamplePlayer (mid only) for n samples at the engine rate
        auto play = [&] (const SampleSettings& st, const SampleData* d, int n, float pitch = 1.f, float note = 49.f, const SampleData* swapTo = nullptr, int swapAt = -1)
        {
            SamplePlayer sp; sp.start (st, d); std::vector<float> y ((size_t) n); float side;
            for (int i = 0; i < n; ++i) y[(size_t) i] = sp.tick (st, (swapAt >= 0 && i >= swapAt) ? swapTo : d, pitch, note, er, side);
            return y;
        };
        auto maxJump = [] (const std::vector<float>& y, int from = 1, int to = -1)
        { float m = 0.f; if (to < 0) to = (int) y.size(); for (int i = juce::jmax (1, from); i < to; ++i) m = juce::jmax (m, std::abs (y[(size_t) i] - y[(size_t) i - 1])); return m; };
        auto toBuf = [] (const std::vector<float>& y) { AudioBuffer<float> b (1, (int) y.size()); for (size_t i = 0; i < y.size(); ++i) b.setSample (0, (int) i, y[i]); return b; };
        auto writeFmt = [] (AudioFormat& fmt, const File& f, const AudioBuffer<float>& b, double rate, int bits)
        {
            f.deleteFile();
            std::unique_ptr<AudioFormatWriter> w (fmt.createWriterFor (new FileOutputStream (f), rate, (unsigned) b.getNumChannels(), bits, {}, 0));
            if (w) w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
        };
        WavAudioFormat wavF; AiffAudioFormat aiffF; FlacAudioFormat flacF;
        // 1. import WAV / AIFF / FLAC, mono and stereo, other rates (resampled to the engine rate), > 2 channels -> the first two
        {
            const File wm = dir.getChildFile ("mono.wav"), ws = dir.getChildFile ("stereo48.wav"), ai = dir.getChildFile ("stereo.aif"), fl = dir.getChildFile ("mono.flac"), w4 = dir.getChildFile ("quad.wav");
            writeFmt (wavF, wm, sine (1, 44100.0, 0.5, 220.0), 44100.0, 24); writeFmt (wavF, ws, sine (2, 48000.0, 0.5, 220.0), 48000.0, 24);
            writeFmt (aiffF, ai, sine (2, 44100.0, 0.5, 220.0), 44100.0, 16); writeFmt (flacF, fl, sine (1, 96000.0, 0.5, 220.0), 96000.0, 24);
            writeFmt (wavF, w4, sine (4, 44100.0, 0.3, 220.0), 44100.0, 24);
            GeProcessor p; bool all = true; String info;
            const File fs[5] { wm, ws, ai, fl, w4 }; const int chs[5] { 1, 2, 2, 1, 2 };
            for (int k = 0; k < 5; ++k)
            {
                String err; const bool okI = p.importSampleNow (k, fs[k], &err); p.samples().waitIdle();
                const auto in = p.sampleInfo (k); const auto d = p.samples().data (k);
                const bool good = okI && in.status == fge::smp::SReady && in.channels == chs[k] && d != nullptr && std::abs ((double) d->n / er - (k == 4 ? 0.3 : 0.5)) < 0.002
                                  && (k != 4 || err.contains ("4 channels"));
                // the pitch survives the resampling (220 Hz at the engine rate)
                AudioBuffer<float> b (1, (int) d->n); if (d != nullptr) for (int i = 0; i < (int) d->n; ++i) b.setSample (0, i, d->l[(size_t) i]);
                const double hz = d != nullptr ? pitchAt (b, er, 0.05, 0.1) : 0.0;
                all &= good && std::abs (hz - 220.0) < 1.0;
                info << fs[k].getFileExtension() << " " << in.channels << "ch " << String (hz, 1) << " Hz  ";
            }
            check (all, "M10 import WAV / AIFF / FLAC, mono / stereo, 44.1-96 kHz, 4 ch -> first 2", info);
        }
        // 2. START / END without clicks (a start inside a cycle gets >= 1 ms fade, the end FADE OUT)
        {
            auto d = mkData (sine (1, er, 0.5, 100.0, 0.8f), er);
            SampleSettings st; st.slot = 0; st.start = 0.3123f; st.end = 0.4371f; st.fadeInMs = 0.f; st.fadeOutMs = 3.f; st.rootHz = 100.f;
            const auto y = play (st, d.get(), (int) (0.2 * er));
            const float natural = (float) (2.0 * MathConstants<double>::pi * 100.0 / er * 0.8);           // the sine's own largest step
            const float j = maxJump (y);
            float tailAbs = 0.f; for (size_t i = (size_t) (0.13 * er); i < y.size(); ++i) tailAbs = juce::jmax (tailAbs, std::abs (y[i]));
            check (j < 2.5f * natural && std::abs (y[0]) < 1.0e-3f && tailAbs == 0.f, "M10 START / END without clicks (inner start fade, end fade out)",
                   "max step " + String (j / natural, 2) + "x the sine, first " + String (y[0], 5));
        }
        // 3. REVERSE = the same audio backwards (non destructive)
        {
            AudioBuffer<float> src (1, (int) (0.2 * er));
            for (int i = 0; i < src.getNumSamples(); ++i) src.setSample (0, i, (float) std::exp (-i / (0.03 * er)) * (float) std::sin (2.0 * MathConstants<double>::pi * 150.0 * i / er));
            auto d = mkData (src, er);
            SampleSettings st; st.slot = 0; st.fadeOutMs = 0.f;
            const auto f = play (st, d.get(), src.getNumSamples());
            st.reverse = true; const auto r = play (st, d.get(), src.getNumSamples());
            double e = 0.0, s2 = 0.0; const int n = src.getNumSamples();
            for (int i = 2; i < n - 2; ++i) { const double x = r[(size_t) i] - f[(size_t) (n - 1 - i)]; e += x * x; s2 += (double) f[(size_t) i] * f[(size_t) i]; }
            const double early = rms (toBuf (r), 0, n / 4), late = rms (toBuf (r), 3 * n / 4, n / 4);
            check (std::sqrt (e / s2) < 0.01 && late > 5.0 * early && d->l[100] == src.getSample (0, 100), "M10 REVERSE plays the region backwards, the data stays untouched",
                   "error " + String (std::sqrt (e / s2), 5) + ", swell " + String (late / early, 1) + "x");
        }
        // 4. LOOP without gaps (a loop length that is no whole number of periods: the crossfade hides the seam) + PING-PONG
        {
            auto d = mkData (sine (1, er, 0.4, 97.3, 0.7f), er);
            SampleSettings st; st.slot = 0; st.mode = fge::dsp::SmLoop; st.loopStart = 0.21f; st.loopEnd = 0.6377f; st.xfadeMs = 10.f; st.rootHz = 97.3f;
            const int n = (int) (1.5 * er);
            const auto y = play (st, d.get(), n);
            float minWin = 9.f; const int w = (int) (0.005 * er);
            for (int a = w; a + w < n; a += w) { double q = 0; for (int i = a; i < a + w; ++i) q += (double) y[(size_t) i] * y[(size_t) i]; minWin = juce::jmin (minWin, (float) std::sqrt (q / w)); }
            const float natural = (float) (2.0 * MathConstants<double>::pi * 97.3 / er * 0.7);
            st.xfadeMs = 0.f; const float jHard = maxJump (play (st, d.get(), n), 10);
            st.xfadeMs = 10.f; const float jX = maxJump (y, 10);
            st.mode = fge::dsp::SmPingPong; const auto pp = play (st, d.get(), n);
            float ppMin = 9.f; for (int a = w; a + w < n; a += w) { double q = 0; for (int i = a; i < a + w; ++i) q += (double) pp[(size_t) i] * pp[(size_t) i]; ppMin = juce::jmin (ppMin, (float) std::sqrt (q / w)); }
            check (minWin > 0.3f && ppMin > 0.3f && jX < 3.f * natural && jX < jHard, "M10 LOOP without gaps (1.5 s from a 0.4 s sample), crossfade smooths the seam, PING-PONG",
                   "min rms " + String (minWin, 2) + " / " + String (ppMin, 2) + ", seam " + String (jX / natural, 2) + "x (hard " + String (jHard / natural, 2) + "x)");
        }
        // 5. PLAYBACK RATE x PITCH x KEY TRACKING (ROOT NOTE)
        {
            auto d = mkData (sine (1, 44100.0, 1.0, 100.0, 0.7f), 44100.0);
            SampleSettings st; st.slot = 0; st.rootHz = 49.f;
            auto hzOf = [&] (float rate, float pitch, bool track, float note) { st.rate = rate; st.track = track; const auto y = play (st, d.get(), (int) (0.25 * er), pitch, note); return pitchAt (toBuf (y), er, 0.05, 0.1); };
            const double h1 = hzOf (1.f, 1.f, false, 49.f), h2 = hzOf (2.f, 1.f, false, 49.f), h3 = hzOf (1.f, std::exp2 (7.f / 12.f), false, 49.f), h4 = hzOf (1.f, 1.f, true, 98.f), h5 = hzOf (1.f, 1.f, false, 98.f);
            check (std::abs (h1 - 100) < 0.5 && std::abs (h2 - 200) < 1 && std::abs (h3 - 149.83) < 1 && std::abs (h4 - 200) < 1 && std::abs (h5 - 100) < 0.5,
                   "M10 PLAYBACK RATE / PITCH / KEY TRACKING", String (h1, 1) + " / x2 " + String (h2, 1) + " / +7 st " + String (h3, 1) + " / tracked octave " + String (h4, 1) + " / untracked " + String (h5, 1));
        }
        // 6. replacing the sample while it plays = a 3 ms crossfade (no click)
        {
            auto d1 = mkData (sine (1, er, 0.3, 80.0, 0.8f), er), d2 = mkData (sine (1, er, 0.3, 80.0, -0.8f), er);   // opposite polarity = the worst case
            SampleSettings st; st.slot = 0; st.rootHz = 80.f;
            const auto y = play (st, d1.get(), (int) (0.2 * er), 1.f, 49.f, d2.get(), (int) (0.1 * er) + 37);
            const float natural = (float) (2.0 * MathConstants<double>::pi * 80.0 / er * 0.8);
            check (maxJump (y) < 4.f * natural, "M10 sample replaced while playing: crossfade, no click", String (maxJump (y) / natural, 2) + "x the sine's step");
        }
        // 7. a MISSING file does not crash: status MISSING, the slot is silent, the synthesis plays on
        {
            GeProcessor p; setP (p, "smp1_on", 1.f);
            p.apvts.state.getOrCreateChildWithName (fge::smp::tag, nullptr).setProperty ("s1path", dir.getChildFile ("gone.wav").getFullPathName(), nullptr);
            p.apvts.state.getOrCreateChildWithName (fge::smp::tag, nullptr).setProperty ("s1name", "gone.wav", nullptr);
            p.samples().waitIdle();
            const auto rt = hitProc (p, { { 0, MidiMessage::noteOn (1, G1, (uint8) 127) } }, 0.4);
            GeProcessor q; const auto ref = hitProc (q, { { 0, MidiMessage::noteOn (1, G1, (uint8) 127) } }, 0.4);
            check (p.sampleInfo (0).status == fge::smp::SMissing && p.samples().ptrs[0].load() == nullptr && diff (rt, ref) < 1.0e-6 && peak (rt) > 0.3f,
                   "M10 missing file: no crash, status MISSING (RELINK), the synthesis plays", fge::smp::statusText (p.sampleInfo (0).status));
        }
        // 8. samples combine with synthesis (layer on the TAIL group); group MUTE / slot OFF remove exactly the sample
        {
            const File f = dir.getChildFile ("hit.wav"); writeFmt (wavF, f, sine (2, 44100.0, 0.4, 330.0, 0.6f), 44100.0, 24);
            GeProcessor p; p.importSampleNow (0, f); p.samples().waitIdle();
            auto rk = [&] (GeProcessor& x) { return renderKick (x.frame(), G1, sr, 0.5, -1, 1.f, &x.shapes(), 0.0, -1.0, nullptr, nullptr, &x.distData(), nullptr, &x.modAudioCopy(), &x.samples().ptrs); };
            const auto synth = rk (p);
            setP (p, "smp1_on", 1.f); setP (p, "smp1_group", 2.f);
            const auto both = rk (p);
            setP (p, "smp1_mute", 1.f); const auto muted = rk (p);
            const double hz = pitchAt (both, sr, 0.25, 0.08);
            check (diff (synth, both) > 1.0e-3 && diff (synth, muted) < 1.0e-7, "M10 samples combine with synthesis, MUTE removes exactly the sample", "diff " + String (diff (synth, both), 4) + ", mix f0 " + String (hz, 1));
        }
        // 9. slots save and restore (project state + user preset), embedded audio, CLEAR + UNDO
        {
            const File f = dir.getChildFile ("keep.wav"); writeFmt (wavF, f, sine (2, 48000.0, 0.3, 140.0, 0.5f), 48000.0, 24);
            GeProcessor a; a.importSampleNow (2, f); a.samples().waitIdle(); setP (a, "smp3_on", 1.f); setP (a, "smp3_reverse", 1.f); setP (a, "smp3_start", 0.1f);
            MemoryBlock mb; a.getStateInformation (mb);
            f.deleteFile();                                                                 // the file is gone: the embedded copy must be used
            GeProcessor b; b.setStateInformation (mb.getData(), (int) mb.getSize()); b.samples().waitIdle();
            auto rk = [&] (GeProcessor& x) { return renderKick (x.frame(), G1, sr, 0.5, -1, 1.f, &x.shapes(), 0.0, -1.0, nullptr, nullptr, &x.distData(), nullptr, &x.modAudioCopy(), &x.samples().ptrs); };
            const auto ra = rk (a), rb = rk (b);
            const bool restored = b.sampleInfo (2).status == fge::smp::SReady && b.sampleInfo (2).name == "keep" && diff (ra, rb) < 2.0e-5;
            // user preset file
            auto xml = std::unique_ptr<XmlElement> (a.apvts.copyState().createXml());
            const File pf = dir.getChildFile ("smp.4gp"); xml->writeTo (pf);
            GeProcessor c; c.loadUserPresetFile (pf); c.samples().waitIdle();
            const bool preset = c.sampleInfo (2).status == fge::smp::SReady && diff (rk (c), ra) < 2.0e-5;
            b.clearSample (2); b.samples().waitIdle(); const bool cleared = b.sampleInfo (2).status == fge::smp::SEmpty && b.samples().ptrs[2].load() == nullptr;
            b.undo.undo(); b.samples().waitIdle();
            const bool undone = b.sampleInfo (2).status == fge::smp::SReady && diff (rk (b), ra) < 2.0e-5;
            check (restored && preset && cleared && undone, "M10 slots save / restore (state, user preset, embedded audio), CLEAR + UNDO",
                   String (restored ? "" : "state! ") + (preset ? "" : "preset! ") + (cleared ? "" : "clear! ") + (undone ? "" : "undo! ") + "diff " + String (diff (ra, rb), 7));
        }
        // 10. the working-copy tools (NORMALIZE / DC OFFSET / TRIM SILENCE) change the slot, never the file
        {
            AudioBuffer<float> src (1, 44100); src.clear();
            auto s1 = sine (1, 44100.0, 0.5, 200.0, 0.25f, 0.1f); src.copyFrom (0, 11025, s1, 0, 0, 22050);
            const File f = dir.getChildFile ("tools.wav"); writeFmt (wavF, f, src, 44100.0, 24);
            const auto before = f.getSize(); const auto mt = f.getLastModificationTime();
            GeProcessor p; p.importSampleNow (0, f); p.samples().waitIdle();
            AudioBuffer<float> w; double rate;
            p.applySampleTool (0, fge::smp::TTrimSilence); p.samples().waitIdle(); p.samples().workingCopy (0, w, rate); const int trimmed = w.getNumSamples();
            p.applySampleTool (0, fge::smp::TDcOffset); p.samples().waitIdle(); p.samples().workingCopy (0, w, rate);
            double mean = 0; for (int i = 0; i < w.getNumSamples(); ++i) mean += w.getSample (0, i); mean /= w.getNumSamples();
            p.applySampleTool (0, fge::smp::TNormalize); p.samples().waitIdle(); p.samples().workingCopy (0, w, rate); const float pk = w.getMagnitude (0, w.getNumSamples());
            p.undo.undo(); p.samples().waitIdle(); p.samples().workingCopy (0, w, rate);
            check (std::abs (mean) < 1.0e-4 && trimmed < 30000 && trimmed > 15000 && std::abs (pk - 0.98f) < 0.01f && w.getMagnitude (0, w.getNumSamples()) < 0.9f
                   && f.getSize() == before && f.getLastModificationTime() == mt, "M10 tools: DC OFFSET, TRIM SILENCE, NORMALIZE on the working copy (undo, file untouched)",
                   "mean " + String (mean, 6) + ", trimmed to " + String (trimmed) + ", peak " + String (pk, 3));
        }
        // 11. no blocking of the audio thread: process blocks while a long file is imported in the background
        {
            const File f = dir.getChildFile ("long.wav"); writeFmt (wavF, f, sine (2, 44100.0, 15.0, 77.0, 0.5f), 44100.0, 24);
            GeProcessor p; p.prepareToPlay (44100.0, 512); setP (p, "smp1_on", 1.f);
            AudioBuffer<float> b (2, 512); MidiBuffer m;
            auto blockTimes = [&] (int blocks) { double worst = 0; for (int i = 0; i < blocks; ++i) { b.clear(); m.clear(); if (i % 40 == 0) m.addEvent (MidiMessage::noteOn (1, G1, (uint8) 110), 0);
                                                  const double t0 = Time::getMillisecondCounterHiRes(); p.processBlock (b, m); worst = juce::jmax (worst, Time::getMillisecondCounterHiRes() - t0); } return worst; };
            const double idle = blockTimes (200);
            p.importSample (0, f);
            std::vector<double> times; const auto t0 = Time::getMillisecondCounter();
            while ((times.size() < 50 || p.samples().busy() || p.sampleInfo (0).status != fge::smp::SReady) && Time::getMillisecondCounter() - t0 < 30000)
            { times.push_back (blockTimes (1)); juce::detail::dispatchNextMessageOnSystemQueue (true); }
            const bool loaded = p.sampleInfo (0).status == fge::smp::SReady;
            std::sort (times.begin(), times.end());
            const double p99 = times.empty() ? 0.0 : times[(size_t) (0.99 * (double) (times.size() - 1))], worst = times.empty() ? 0.0 : times.back();
            // (the 99th percentile: a single OS scheduling hiccup on a busy test machine is not the plugin waiting)
            check (loaded && p99 < juce::jmax (12.0, 4.0 * idle), "M10 import on a background thread: the audio blocks never wait",
                   "worst block " + String (idle, 2) + " ms idle, 99 % " + String (p99, 2) + " / worst " + String (worst, 2) + " ms while importing (" + String ((int) times.size()) + " blocks)");
        }
        // 12. same preset + seed = the same offline render (and realtime = export with a sample)
        {
            const File f = dir.getChildFile ("det.wav"); writeFmt (wavF, f, sine (2, 44100.0, 0.5, 260.0, 0.6f), 44100.0, 24);
            GeProcessor p; p.importSampleNow (1, f); p.samples().waitIdle(); setP (p, "smp2_on", 1.f); setP (p, "smp2_play_mode", 2.f); setP (p, "smp2_end", 0.4f);
            auto rk = [&] (GeProcessor& x) { return renderKick (x.frame(), G1, sr, 0.6, -1, 1.f, &x.shapes(), 0.0, -1.0, nullptr, nullptr, &x.distData(), nullptr, &x.modAudioCopy(), &x.samples().ptrs); };
            MemoryBlock mb; p.getStateInformation (mb); GeProcessor q; q.setStateInformation (mb.getData(), (int) mb.getSize()); q.samples().waitIdle();
            const auto a = rk (p), b2 = rk (p), c = rk (q);
            const auto rt = hitProc (p, { { 0, MidiMessage::noteOn (1, G1, (uint8) 127) } }, 0.6);
            check (diff (a, b2) == 0.0 && diff (a, c) < 2.0e-5 && diff (rt, a) < 1.0e-5, "M10 same preset = the same render (offline twice, restored copy, realtime = export)",
                   "copy " + String (diff (a, c), 7) + ", rt " + String (diff (rt, a), 7));
        }
        // 13. CPU: 8 stereo sample slots
        {
            GeProcessor full; for (int k = 0; k < 8; ++k) { const File f = dir.getChildFile ("cpu" + String (k) + ".wav"); writeFmt (wavF, f, sine (2, 44100.0, 1.0, 60.0 + 20 * k), 44100.0, 24); full.importSampleNow (k, f); }
            full.samples().waitIdle(); for (int k = 0; k < 8; ++k) setP (full, ("smp" + String (k + 1) + "_on").toRawUTF8(), 1.f);
            GeProcessor plain; const double c0 = cpuTime (plain, 1.0), c1 = cpuTime (full, 1.0);
            check (c1 < c0 + 0.15, "M10 CPU with 8 stereo sample slots", String (100.0 * c0, 1) + " % -> " + String (100.0 * c1, 1) + " %");
        }
        dir.deleteRecursively();
    }
    // ---------------------------------------------------------------- module 11: stereo & spatial engine (MODULE11.md 13)
    {
        namespace sp = fge::dsp::spatial;
        ParamFrame st = ParamFrame::defaults();                                                // a stereo kick: a layer panned left in the TAIL group
        auto S = [&] (ParamFrame& f, const char* id, float v) { f[idOf (id)] = v; };
        S (st, "layer1_on", 1); S (st, "layer1_group", 2); S (st, "layer1_pan", -0.8f); S (st, "layer1_source", 2); S (st, "layer1_pitch", 12); S (st, "layer1_level", 0);
        auto rk = [&] (const ParamFrame& f, int part = -1) { return renderKick (f, G1, sr, 0.6, part, 1.f); };
        auto sideRms = [] (const AudioBuffer<float>& b) { double q = 0; for (int i = 0; i < b.getNumSamples(); ++i) { const double d = 0.5 * (b.getSample (0, i) - b.getSample (1, i)); q += d * d; } return std::sqrt (q / jmax (1, b.getNumSamples())); };
        auto rmsLR = [] (const AudioBuffer<float>& b) { double q = 0; for (int c = 0; c < 2; ++c) for (int i = 0; i < b.getNumSamples(); ++i) q += (double) b.getSample (c, i) * b.getSample (c, i); return std::sqrt (q / (2.0 * jmax (1, b.getNumSamples()))); };
        const auto plain = rk (st);
        // 1 + 2. WIDTH 0 % = mono, WIDTH 100 % = the original (bit-near), 200 % never louder
        {
            ParamFrame a = st; S (a, "spc_master_on", 1); S (a, "spc_master_low_mono", 0); S (a, "spc_master_width", 0); S (a, "spc_sub_mono_lock", 0);   // (the lock keeps the master lows mono)
            const auto mono = rk (a);
            S (a, "spc_master_width", 1); const auto same = rk (a);
            S (a, "spc_master_width", 2); const auto wide = rk (a);
            S (a, "spc_master_mode", 1); const auto deco = rk (a);
            auto midRms = [] (const AudioBuffer<float>& b) { double q = 0; for (int i = 0; i < b.getNumSamples(); ++i) { const double d = 0.5 * (b.getSample (0, i) + b.getSample (1, i)); q += d * d; } return std::sqrt (q / jmax (1, b.getNumSamples())); };
            auto ratio = [&] (const AudioBuffer<float>& b) { return sideRms (b) / jmax (1.0e-9, midRms (b)); };
            const double lvlD = 20.0 * std::log10 (rmsLR (deco) / rmsLR (plain));
            const double lvl = 20.0 * std::log10 (rmsLR (wide) / rmsLR (plain));
            check (sideRms (plain) > 1.0e-3 && sideRms (mono) < 1.0e-6 && diff (same, plain) < 1.0e-6 && ratio (wide) > 1.5 * ratio (plain) && ratio (deco) > 1.05 * ratio (plain) && lvl < 0.3 && lvlD < 0.3,
                   "M11 WIDTH 0 % = mono, 100 % = the original, 200 % wider but not louder",
                   "side " + String (sideRms (plain), 4) + " -> 0 %: " + String (sideRms (mono), 7) + ", 100 % diff " + String (diff (same, plain), 8) + ", 200 %: side / mid x" + String (ratio (wide) / ratio (plain), 2) + " (decorrelation x" + String (ratio (deco) / ratio (plain), 2) + ") level " + String (lvl, 2) + " / " + String (lvlD, 2) + " dB");
        }
        // 3. SUB MONO LOCK: a wide, flipped SUB group stays mono; the MASTER keeps the lows mono even at 200 %
        {
            ParamFrame a = st; S (a, "layer1_group", 3); S (a, "spc_sub_on", 1); S (a, "spc_sub_width", 2); S (a, "spc_sub_mode", 1); S (a, "spc_sub_polarity", 1); S (a, "spc_sub_low_mono", 0);
            const auto locked = rk (a, 3);
            S (a, "spc_sub_mono_lock", 0); const auto free = rk (a, 3);
            ParamFrame m = st; S (m, "spc_master_on", 1); S (m, "spc_master_width", 2); S (m, "spc_master_low_mono", 0); S (m, "spc_master_polarity", 1); S (m, "layer1_pitch", 0);
            auto lowSide = [] (const AudioBuffer<float>& b) { double y = 0, q = 0; const double k = 1.0 - std::exp (-2.0 * MathConstants<double>::pi * 60.0 / 44100.0);
                                                              for (int i = 0; i < b.getNumSamples(); ++i) { y += k * (0.5 * (b.getSample (0, i) - b.getSample (1, i)) - y); q += y * y; } return std::sqrt (q / b.getNumSamples()); };
            const double lockedLow = lowSide (rk (m)); S (m, "spc_sub_mono_lock", 0); const double freeLow = lowSide (rk (m));
            check (sideRms (locked) < 1.0e-6 && sideRms (free) > 1.0e-3 && lockedLow < 0.2 * freeLow, "M11 SUB MONO LOCK: the SUB stays centred, the master lows stay mono (beats WIDTH)",
                   "sub side " + String (sideRms (locked), 7) + " (unlocked " + String (sideRms (free), 4) + "), master lows " + String (lockedLow, 5) + " vs " + String (freeLow, 5));
        }
        // 4. MONO AUDITION: the output is mono, the preset is not touched
        {
            GeProcessor p; setP (p, "layer1_on", 1); setP (p, "layer1_group", 2); setP (p, "layer1_pan", -0.8f); setP (p, "layer1_source", 2);
            MemoryBlock before; p.getStateInformation (before);
            p.monoAudition.store (true);
            const auto out = hitProc (p, { { 0, MidiMessage::noteOn (1, G1, 1.f) } }, 0.4);
            MemoryBlock after; p.getStateInformation (after);
            p.monoAudition.store (false);
            const auto st2 = hitProc (p, { { 0, MidiMessage::noteOn (1, G1, 1.f) } }, 0.4);
            check (sideRms (out) == 0.0 && sideRms (st2) > 1.0e-3 && before == after, "M11 MONO AUDITION: mono to the ears, the preset unchanged");
        }
        // 5. CORRELATION METER: +1 identical, -1 opposite, ~0 unrelated, a real kick > 0
        {
            auto corr = [] (std::function<void (int, float&, float&)> gen)
            {
                auto an = std::make_unique<sp::Analyzer>(); std::vector<float> l (44100), r (44100);
                for (int i = 0; i < 44100; ++i) gen (i, l[(size_t) i], r[(size_t) i]);
                an->push (l.data(), r.data(), 44100, 44100.0); return an->corr.load();
            };
            Random rnd (7);
            const float c1 = corr ([] (int i, float& l, float& r) { l = r = std::sin (i * 0.05f); });
            const float c2 = corr ([] (int i, float& l, float& r) { l = std::sin (i * 0.05f); r = -l; });
            const float c3 = corr ([&] (int, float& l, float& r) { l = rnd.nextFloat() - 0.5f; r = rnd.nextFloat() - 0.5f; });
            check (c1 > 0.99f && c2 < -0.99f && std::abs (c3) < 0.1f, "M11 CORRELATION METER: +1 / -1 / 0", String (c1, 3) + " / " + String (c2, 3) + " / " + String (c3, 3));
        }
        // 6 + 7. PAN vs BALANCE, POLARITY on L / R / both and on one layer
        {
            sp::Settings s; s.on = true; s.mode = sp::MOff;
            auto run = [] (const sp::Settings& x, float l, float r) { sp::Unit u; for (int i = 0; i < 400; ++i) { float a = l, b = r; u.process (x, a, b); if (i == 399) return std::make_pair (a, b); } return std::make_pair (0.f, 0.f); };
            ParamFrame pf = ParamFrame::defaults(); pf[idOf ("spc_body_on")] = 1; pf[idOf ("spc_body_pan")] = 1; pf[idOf ("spc_body_mode")] = 3;
            sp::Bank bk; sp::cookBank (pf, bk, 176400.0); const auto pan = run (bk.t[1], 0.5f, 0.5f);
            pf[idOf ("spc_body_pan")] = 0; pf[idOf ("spc_body_balance")] = 1; sp::cookBank (pf, bk, 176400.0); const auto bal = run (bk.t[1], 0.5f, 0.5f);
            const auto balSt = run (bk.t[1], 0.6f, 0.2f);
            pf[idOf ("spc_body_balance")] = 0; pf[idOf ("spc_body_pan")] = 1; sp::cookBank (pf, bk, 176400.0); const auto panSt = run (bk.t[1], 0.6f, 0.2f);
            const bool panBal = std::abs (pan.first) < 1e-4f && std::abs (pan.second - 0.7071f) < 2e-3f && std::abs (bal.first) < 1e-4f && std::abs (bal.second - 0.5f) < 1e-3f
                                && std::abs (panSt.second - balSt.second) > 0.05f;
            pf[idOf ("spc_body_pan")] = 0;
            bool pol = true;
            for (int k = 1; k <= 3; ++k)
            {
                pf[idOf ("spc_body_polarity")] = (float) k; sp::cookBank (pf, bk, 176400.0); const auto o = run (bk.t[1], 0.6f, 0.2f);
                pol &= std::abs (o.first - (k == 1 || k == 3 ? -0.6f : 0.6f)) < 1e-4f && std::abs (o.second - (k == 2 || k == 3 ? -0.2f : 0.2f)) < 1e-4f;
            }
            ParamFrame lay = st; for (auto* id : { "mix_punch_mute", "mix_body_mute", "mix_tail_mute", "mix_sub_mute" }) S (lay, id, 1);
            S (lay, "layer1_group", 4); S (lay, "master_clip_drive", 0);
            const auto l0 = rk (lay); S (lay, "layer1_invert", 1); const auto l1 = rk (lay);
            double cancel = 0, ref = 0; for (int i = 0; i < l0.getNumSamples(); ++i) { const double a = l0.getSample (0, i) + l1.getSample (0, i); cancel += a * a; ref += (double) l0.getSample (0, i) * l0.getSample (0, i); }
            pol &= ref > 1.0e-3 && cancel < 1.0e-6 * ref;
            check (panBal && pol, "M11 PAN moves the position (+3 dB), BALANCE only turns a side down; POLARITY on L / R / both and on one layer",
                   "pan " + String (pan.first, 3) + "/" + String (pan.second, 3) + ", balance " + String (bal.first, 3) + "/" + String (bal.second, 3) + (pol ? "" : ", polarity!"));
        }
        // 8. WIDTH modulated in steps (every 32 samples 0 <-> 200 %): no clicks
        {
            sp::Settings a; a.on = true; a.mode = sp::MMs; sp::Settings b = a; a.width = 0.f; b.width = 2.f;
            sp::Unit u; u.setRate (176400.0);
            float worst = 0.f, pl = 0.f, pr = 0.f;
            const double w1 = 2.0 * MathConstants<double>::pi * 200.0 / 176400.0;
            for (int i = 0; i < 176400 / 2; ++i)
            {
                float l = 0.5f * (float) std::sin (w1 * i), r = 0.5f * (float) std::sin (w1 * i + 1.2);
                u.process ((i / 32) % 2 ? b : a, l, r);
                if (i > 0) worst = jmax (worst, std::abs (l - pl), std::abs (r - pr));
                pl = l; pr = r;
            }
            const float natural = (float) (w1 * 0.5 * 2.0);
            check (worst < 1.5f * natural, "M11 WIDTH modulated 0 <-> 200 % every 32 samples: smooth, no clicks", String (worst / natural, 2) + "x the signal's own step");
        }
        // 9. stereo on a LAYER (pan / width), a GROUP and the MASTER - each changes only its place
        {
            ParamFrame g = st; S (g, "spc_tail_on", 1); S (g, "spc_tail_width", 0);
            ParamFrame m = st; S (m, "spc_master_on", 1); S (m, "spc_master_balance", 0.5f);
            ParamFrame l = st; S (l, "layer1_pan", 0.8f);
            ParamFrame pOnly = st; S (pOnly, "spc_tail_on", 1); S (pOnly, "spc_tail_width", 0);
            const bool punchSame = diff (rk (pOnly, 0), rk (st, 0)) < 1.0e-7;
            check (diff (rk (g), plain) > 1.0e-3 && diff (rk (m), plain) > 1.0e-3 && diff (rk (l), plain) > 1.0e-3 && punchSame && sideRms (rk (g, 2)) < 1.0e-6,
                   "M11 stereo per LAYER, GROUP and MASTER (the TAIL group's width leaves the PUNCH untouched)");
        }
        // 10. offline render = realtime (delay, Haas, decorrelation, M/S), and the settings survive save / load
        {
            GeProcessor p; for (auto& [id, v] : std::vector<std::pair<const char*, float>> { { "layer1_on", 1 }, { "layer1_group", 2 }, { "layer1_pan", -0.8f }, { "layer1_source", 2 },
                                    { "spc_tail_on", 1 }, { "spc_tail_mode", 2 }, { "spc_tail_haas_time", 12 }, { "spc_tail_delay", 1.5f }, { "spc_texture_on", 1 },
                                    { "spc_master_on", 1 }, { "spc_master_mode", 1 }, { "spc_master_width", 1.7f }, { "spc_master_ms_on", 1 }, { "spc_master_side", 3 } })
                setP (p, id, v);
            const auto rt = hitProc (p, { { 0, MidiMessage::noteOn (1, G1, 1.f) } }, 0.6);
            const auto off = renderKick (p.frame(), G1, sr, 0.6, -1, 1.f, &p.shapes(), 0.0, -1.0, nullptr, &p.oscData(), &p.distData(), nullptr, &p.modAudioCopy());
            MemoryBlock mb; p.getStateInformation (mb); GeProcessor q; q.setStateInformation (mb.getData(), (int) mb.getSize());
            const auto off2 = renderKick (q.frame(), G1, sr, 0.6, -1, 1.f, &q.shapes(), 0.0, -1.0, nullptr, &q.oscData(), &q.distData(), nullptr, &q.modAudioCopy());
            bool finite = true; for (int c = 0; c < 2; ++c) for (int i = 0; i < rt.getNumSamples(); ++i) finite &= std::isfinite (rt.getSample (c, i));
            check (finite && diff (rt, off) < 1.0e-6 && diff (off, off2) == 0.0, "M11 offline render = realtime, settings restored exactly", "rt vs export " + String (diff (rt, off), 8));
        }
        // CPU: all 7 stereo units on (decorrelation + delays)
        {
            GeProcessor full; for (auto* t : { "punch", "body", "tail", "sub", "texture", "custom", "master" })
            { setP (full, ("spc_" + String (t) + "_on").toRawUTF8(), 1); setP (full, ("spc_" + String (t) + "_mode").toRawUTF8(), 1); setP (full, ("spc_" + String (t) + "_delay").toRawUTF8(), 1); }
            GeProcessor plainP; const double c0 = cpuTime (plainP, 1.0), c1 = cpuTime (full, 1.0);
            check (c1 < c0 + 0.08, "M11 CPU with all 7 stereo units", String (100.0 * c0, 1) + " % -> " + String (100.0 * c1, 1) + " %");
        }
    }
    // ---------------------------------------------------------------- module 12: master output & export (MODULE12.md 17)
    {
        using namespace fge::xp;
        const File dir = File::getSpecialLocation (File::tempDirectory).getChildFile ("fge_m12_" + String (Time::currentTimeMillis())); dir.deleteRecursively(); dir.createDirectory();
        fge::xp::History hist (dir.getChildFile ("history.json"));
        auto settings = [&] { Settings s; s.folder = dir.getFullPathName(); s.lengthMode = LenFixed; s.fixedMs = 500.f; return s; };
        auto one = [&] (GeProcessor& p, const Settings& s, juce::AudioBuffer<float>* audio = nullptr)
        {
            auto jobs = p.makeExportJobs (s, false);
            return jobs.empty() ? JobResult() : fge::xp::process (jobs[0], nullptr, nullptr, true, audio);
        };
        auto reader = [] (const File& f) { AudioFormatManager fm; fm.registerBasicFormats(); return std::unique_ptr<AudioFormatReader> (fm.createReaderFor (f)); };
        // 1 + 2 + 3: header, bit depth, rate (WAV 16 / 24 / 32 float, 44.1 / 48 / 96 kHz; AIFF and FLAC too), the pitch survives the rate
        {
            GeProcessor p; bool ok = true; String info;
            const int bitsIdx[3] { 0, 1, 2 }; const int rates[3] { 1, 2, 4 };
            for (int k = 0; k < 3; ++k)
            {
                Settings s = settings(); s.bits = bitsIdx[k]; s.rate = rates[k];
                const auto r = one (p, s);
                auto rd = r.ok ? reader (r.file) : nullptr;
                const double want = rateOf (rates[k], 44100.0);
                const bool good = rd != nullptr && (int) rd->bitsPerSample == bitsOf (bitsIdx[k]) && std::abs (rd->sampleRate - want) < 0.5 && rd->numChannels == 2
                                  && rd->lengthInSamples == (int64) (0.5 * want) && rd->usesFloatingPointData == (k == 2) && r.file.hasFileExtension ("wav");
                double hz = 0;
                if (rd != nullptr) { AudioBuffer<float> b ((int) rd->numChannels, (int) rd->lengthInSamples); rd->read (&b, 0, b.getNumSamples(), 0, true, true); hz = pitchAt (b, want, 0.25, 0.15); if (hz <= 0) info << "[rms " << rms (b, (int) (0.25 * want), (int) (0.15 * want)) << "] "; }
                ok &= good && std::abs (hz - 49.0) < 1.5;
                info << bitsOf (bitsIdx[k]) << "bit/" << String (want / 1000.0, 1) << "k " << String (hz, 1) << " Hz  ";
                if (! good) info << "(" << r.error << ") ";
            }
            for (int fmt : { FmtAiff, FmtFlac })
            {
                Settings s = settings(); s.format = fmt; const auto r = one (p, s); auto rd = r.ok ? reader (r.file) : nullptr;
                const bool g2 = rd != nullptr && (int) rd->bitsPerSample == 24 && rd->numChannels == 2 && r.file.hasFileExtension (fmt == FmtAiff ? "aif" : "flac");
                if (! g2) info << "[fmt " << fmt << " " << r.error << " " << (rd != nullptr ? (int) rd->bitsPerSample : -1) << "] ";
                ok &= g2;
            }
            check (ok, "M12 WAV / AIFF / FLAC: header, bit depth (16 / 24 / 32 float) and sample rate as set, pitch kept", info);
        }
        // 4: stereo and mono export
        {
            GeProcessor p; setP (p, "layer1_on", 1); setP (p, "layer1_group", 2); setP (p, "layer1_pan", -0.8f); setP (p, "layer1_source", 2);
            AudioBuffer<float> st, mo;
            const auto a = one (p, settings(), &st);
            setP (p, "master_output_mode", 1); const auto b = one (p, settings(), &mo);
            auto ra = reader (a.file), rb = reader (b.file);
            double side = 0; for (int i = 0; i < st.getNumSamples(); ++i) side += std::abs (st.getSample (0, i) - st.getSample (1, i));
            check (ra != nullptr && rb != nullptr && ra->numChannels == 2 && rb->numChannels == 1 && side > 1.0, "M12 stereo export = 2 channels (L != R), OUTPUT MODE MONO = 1 channel");
        }
        // 5: dither only when wanted and when it makes sense (16 / 24-bit integer), never on 32-bit float
        {
            GeProcessor p; Settings s = settings(); s.preRollMs = 50.f; s.bits = 0;
            AudioBuffer<float> a, b, c, d;
            one (p, s, &a); s.dither = DitherTpdf; one (p, s, &b); s.dither = DitherShaped; one (p, s, &c);
            s.bits = 2; s.dither = DitherTpdf; one (p, s, &d);
            const int pre = (int) (0.05 * 44100) - 10;
            float silA = 0, silB = 0, silC = 0; for (int i = 0; i < pre; ++i) { silA = jmax (silA, std::abs (a.getSample (0, i))); silB = jmax (silB, std::abs (b.getSample (0, i))); silC = jmax (silC, std::abs (c.getSample (0, i))); }
            AudioBuffer<float> e; s.dither = DitherOff; one (p, s, &e);
            check (silA == 0.f && silB > 0.f && silB < 1.0e-4f && silC > 0.f && diff (d, e) == 0.0, "M12 DITHER: OFF = no noise, TPDF / NOISE SHAPING only on integer files, 32-bit float untouched",
                   "silence peak off " + String (silA, 8) + " / tpdf " + String (silB, 8) + " / shaped " + String (silC, 8));
        }
        // 6: normalization = a plain gain; an unreachable target is reported, never limited
        {
            GeProcessor p; Settings s = settings(); AudioBuffer<float> raw, pk, lu;
            one (p, s, &raw);
            s.norm = NormPeak; s.peakTarget = -6.f; const auto rp = one (p, s, &pk);
            s.norm = NormLufs; s.lufsTarget = 0.f; s.tpCeiling = -1.f; const auto rl = one (p, s, &lu);
            double maxDev = 0; const float g = Decibels::decibelsToGain (rl.norm.gainDb);
            for (int i = 0; i < raw.getNumSamples(); ++i) maxDev = jmax (maxDev, (double) std::abs (lu.getSample (0, i) - raw.getSample (0, i) * g));
            check (std::abs (rp.m.samplePeakDb + 6.f) < 0.05f && rl.norm.limitedByCeiling && rl.note.contains ("limiter") && rl.m.truePeakDb <= -0.99f && maxDev < 1.0e-5,
                   "M12 NORMALIZATION: PEAK reaches the target, LUFS stops at the TRUE PEAK CEILING and says a limiter would be needed (none added)",
                   "peak " + String (rp.m.samplePeakDb, 2) + " dBFS, LUFS gain " + String (rl.norm.gainDb, 2) + " dB (wanted " + String (rl.norm.wantedDb, 1) + "), TP " + String (rl.m.truePeakDb, 2) + ", shape dev " + String (maxDev, 8));
        }
        // 7: TRUE PEAK and SAMPLE PEAK are separate measurements (a sine at fs / 4, 45 degrees: samples 0.707, real peak 1.0)
        {
            AudioBuffer<float> b (2, 44100);
            for (int i = 0; i < 44100; ++i) for (int c = 0; c < 2; ++c) b.setSample (c, i, (float) std::sin (MathConstants<double>::halfPi * i + MathConstants<double>::pi / 4.0));
            const auto m = fge::dsp::meter::measure (b, 44100.0);
            fge::dsp::meter::LiveMeter lm; lm.prepare (44100.0); lm.push (b.getReadPointer (0), b.getReadPointer (1), b.getNumSamples());
            check (std::abs (m.samplePeakDb + 3.01f) < 0.05f && std::abs (m.truePeakDb) < 0.3f && std::abs (Decibels::gainToDecibels (lm.truePeak.load()) - m.truePeakDb) < 0.3f,
                   "M12 TRUE PEAK measured apart from SAMPLE PEAK (export and live meter)", "sample " + String (m.samplePeakDb, 2) + " dBFS, true " + String (m.truePeakDb, 2) + " dBTP");
        }
        // 8: the lookahead latency is taken out: the hit starts at sample 0 with the MASTER OUTPUT limiter on
        {
            GeProcessor p; AudioBuffer<float> a, b;
            one (p, settings(), &a);
            setP (p, "lim1_on", 1); setP (p, "lim1_location", 15); setP (p, "lim1_lookahead", 5.f);
            one (p, settings(), &b);
            auto first = [] (const AudioBuffer<float>& x) { for (int i = 0; i < x.getNumSamples(); ++i) if (std::abs (x.getSample (0, i)) > 1.0e-3f) return i; return -1; };
            check (first (a) >= 0 && std::abs (first (a) - first (b)) <= 2, "M12 export takes the lookahead (latency) out: the hit starts at the same sample",
                   "first sample " + String (first (a)) + " / with lookahead " + String (first (b)));
        }
        // 9: AUTO / UNTIL SILENCE wait for the tail (longer than the kick LENGTH), POST-ROLL added, the end is silent
        {
            GeProcessor p; setP (p, "core_length", 300.f); setP (p, "core_auto_length", 0.f); setP (p, "tail_length", 900.f); setP (p, "tail_release", 400.f);
            Settings s = settings(); s.lengthMode = LenAuto; s.postRollMs = 50.f; s.silenceDb = -70.f;
            AudioBuffer<float> a; const auto r = one (p, s, &a);
            s.lengthMode = LenSilence; AudioBuffer<float> b; one (p, s, &b);
            const float thr = Decibels::decibelsToGain (-70.f);
            float endPk = 0; for (int i = jmax (0, a.getNumSamples() - 2205); i < a.getNumSamples(); ++i) endPk = jmax (endPk, std::abs (a.getSample (0, i)), std::abs (a.getSample (1, i)));
            float lastLoud = 0; for (int i = 0; i < a.getNumSamples(); ++i) if (jmax (std::abs (a.getSample (0, i)), std::abs (a.getSample (1, i))) > thr * 2.f) lastLoud = (float) i;
            const double secs = a.getNumSamples() / 44100.0, tailEnd = lastLoud / 44100.0;
            check (r.ok && secs > 0.45 && endPk < thr * 2.f && secs - tailEnd > 0.045 && std::abs (b.getNumSamples() - a.getNumSamples()) < 4410,
                   "M12 AUTO / UNTIL SILENCE keep the whole tail (longer than LENGTH), POST-ROLL after it",
                   String (secs, 3) + " s (LENGTH 0.3 s), sound until " + String (tailEnd, 3) + " s, until-silence " + String (b.getNumSamples() / 44100.0, 3) + " s");
        }
        // 10: seeds: the same seed = the same file, another seed = another (noise / random sources)
        {
            GeProcessor p; p.setCurrentProgram (1);
            Settings s = settings(); s.seedMode = SeedCustom; s.customSeed = 77;
            AudioBuffer<float> a, b, c, d; one (p, s, &a); one (p, s, &b); s.customSeed = 78; one (p, s, &c);
            s.seedMode = SeedPreset; one (p, s, &d);
            const auto live = renderKick (p.frame(), G1, sr, 0.5, -1, 1.f, &p.shapes(), 0.0, -1.0, nullptr, &p.oscData(), &p.distData(), nullptr, &p.modAudioCopy());
            check (diff (a, b) == 0.0 && diff (a, c) > 1.0e-5 && diff (d, live) < 1.0e-6, "M12 SEED: the same seed = the same file, another seed = another, PRESET SEED = what the plugin plays",
                   "77 vs 78 " + String (diff (a, c), 6) + ", preset vs live " + String (diff (d, live), 8));
        }
        // 11: BATCH creates every chosen file (sources x variants), in STYLE / KICK_nn folders
        {
            GeProcessor p; p.setCurrentProgram (progIdx (p, "MODERN - Festival Main"));
            Settings s = settings(); s.batchSources = 0b1011; s.batchVariants = 2; s.seedMode = SeedCustom;
            auto jobs = p.makeExportJobs (s, true);
            fge::xp::Exporter ex (hist); std::vector<JobResult> got; bool fin = false;
            ex.start (jobs, [&] (const std::vector<JobResult>& r) { got = r; fin = true; });
            for (int i = 0; i < 6000 && ! fin; ++i) { juce::detail::dispatchNextMessageOnSystemQueue (true); Thread::sleep (5); }
            int okN = 0; for (auto& r : got) okN += r.ok && r.file.existsAsFile();
            const bool tree = dir.getChildFile ("MODERN").getChildFile ("KICK_01_V02").getChildFile ("KICK_TAIL.wav").existsAsFile();
            check (jobs.size() == 6 && okN == 6 && tree && hist.list().size() >= 6, "M12 BATCH EXPORT: every source x variant written (STYLE / KICK_nn / KICK_<GROUP>.wav), history kept",
                   String ((int) jobs.size()) + " jobs, " + String (okN) + " files");
        }
        // 12 + 13: CANCEL leaves no file; changing the plugin during an export does not change the started render
        {
            GeProcessor p;
            Settings s = settings(); s.fixedMs = 20000.f; s.rate = 6;                       // a long one (20 s at 192 kHz)
            auto jobs = p.makeExportJobs (s, false);
            fge::xp::Exporter ex (hist); bool fin = false; std::vector<JobResult> got;
            ex.start (jobs, [&] (const std::vector<JobResult>& r) { got = r; fin = true; });
            Thread::sleep (300); ex.cancel();
            for (int i = 0; i < 6000 && ! fin; ++i) { juce::detail::dispatchNextMessageOnSystemQueue (true); Thread::sleep (5); }
            const File t = jobs[0].target;
            const bool noFile = ! t.exists() && ! t.getSiblingFile (t.getFileName() + ".part").exists() && ! got.empty() && got.back().cancelled;
            // 13
            Settings s2 = settings(); s2.bits = 2; auto j2 = p.makeExportJobs (s2, false);           // (32-bit float: the INIT kick peaks above 0 dBFS)
            fge::xp::Exporter ex2 (hist); bool fin2 = false; std::vector<JobResult> got2;
            ex2.start (j2, [&] (const std::vector<JobResult>& r) { got2 = r; fin2 = true; });
            setP (p, "tail_drive", 0.f); setP (p, "core_master", -20.f);                   // (changes while it renders)
            for (int i = 0; i < 6000 && ! fin2; ++i) { juce::detail::dispatchNextMessageOnSystemQueue (true); Thread::sleep (5); }
            AudioBuffer<float> want; fge::xp::process (j2[0], nullptr, nullptr, false, &want);

            bool same = false;
            if (! got2.empty() && got2[0].ok) { auto rd = reader (got2[0].file); AudioBuffer<float> b (2, (int) rd->lengthInSamples); rd->read (&b, 0, b.getNumSamples(), 0, true, true); same = diff (b, want) == 0.0; }
            check (noFile && same, "M12 CANCEL leaves no (broken) file; changes during an export do not touch the started render",
                   String (noFile ? "" : "cancel left a file! ") + (same ? "" : "snapshot! " + (got2.empty() ? String ("no result") : got2[0].error + " ok=" + String ((int) got2[0].ok))));
        }
        // 14: no disk space / a bad folder = a clear error, no crash, no file
        {
            GeProcessor p; Settings s = settings(); s.folder = dir.getChildFile ("full").getFullPathName();
            fge::xp::testFreeBytes = 1000;
            const auto r = one (p, s);
            fge::xp::testFreeBytes = -1;
            const File asFile = dir.getChildFile ("a_file"); asFile.replaceWithText ("x");
            Settings s2 = settings(); s2.folder = asFile.getChildFile ("sub").getFullPathName();
            const auto r2 = one (p, s2);
            check (! r.ok && r.error.contains ("disk space") && ! r.file.exists() && ! r2.ok && r2.error.isNotEmpty(), "M12 no disk space / a wrong folder: a clear message, no crash, no file",
                   r.error + " | " + r2.error);
        }
        // the name template + MASTER OUTPUT (mute / bypass / safety off by default)
        {
            NameParts np; np.preset = "MODERN - Festival Drive"; np.group = "TAIL"; np.note = 30; np.bpm = 150; np.version = 2;
            const auto n = makeName ("4GE_{STYLE}_{PRESET}_{NOTE}_{BPM}BPM_{GROUP}_V{VERSION}", np, true);
            GeProcessor p; const auto plain = renderKick (p.frame(), G1, sr, 0.4, -1, 1.f);
            ParamFrame f = p.frame(); f[P::masterMute] = 1; const auto muted = renderKick (f, G1, sr, 0.4, -1, 1.f);
            ParamFrame g = p.frame(); g[P::coreMaster] = 6.f; g[P::clipDrive] = 0.f; g[P::masterSafeClip] = 1; const auto clipped = renderKick (g, G1, sr, 0.4, -1, 1.f);
            const bool defaultsOff = def (P::masterSafeClip).def == 0.f && def (P::masterSafeLim).def == 0.f;
            check (n == "4GE_MODERN_Festival_Drive_Fs1_150BPM_TAIL_V02" && peak (muted) == 0.f && peak (plain) > 0.3f && peak (clipped) <= 1.0f && defaultsOff,
                   "M12 file names from the template (F# -> Fs), MASTER MUTE silent, SAFETY CLIP < 0 dBFS, safety off by default", n);
        }
        dir.deleteRecursively();
    }
    // ---------------------------------------------------------------- module 13: STYLE ENGINE (EARLY / MODERN / RAW / EXPERIMENTAL)
    {
        namespace fs = fge::style;
        auto raw = [] (GeProcessor& p, const char* id) { return p.apvts.getRawParameterValue (id)->load(); };
        auto gesture = [] (GeProcessor& p, const char* id, float v)          // the same as a knob turned by the user
        { auto* a = p.apvts.getParameter (id); a->beginChangeGesture(); a->setValueNotifyingHost (a->convertTo0to1 (v)); a->endChangeGesture(); };
        // 1: every template entry exists and is inside its range; the chain = the owner's chain per style
        {
            bool ok = true; String bad;
            for (int st = 0; st < fs::NumStyles; ++st)
                for (auto& [id, v] : fs::templ (st).values)
                {
                    const int i = fs::indexOf (id);
                    const bool range = i >= 0 && (def (i).kind == Kind::Choice ? v >= 0.f && v < (float) def (i).choices().size() : def (i).kind == Kind::Bool ? (v == 0.f || v == 1.f)
                                                                                                                          : v >= def (i).min - 1e-3f && v <= def (i).max + 1e-3f);
                    if (i < 0 || ! fs::inScope (i) || ! range) { ok = false; bad << fs::names()[st] << ":" << id << " "; }
                }
            const int want[fs::NumStyles][3] { { fge::dsp::dist::Soft, fge::dsp::dist::Tube, -1 }, { fge::dsp::dist::Hard, fge::dsp::dist::Soft, fge::dsp::dist::Digital },
                                   { fge::dsp::dist::Asym, fge::dsp::dist::Hard, fge::dsp::dist::Wavefold }, { fge::dsp::dist::Wavefold, fge::dsp::dist::Rectifier, fge::dsp::dist::Custom },
                                   { fge::dsp::dist::Soft, fge::dsp::dist::Wavefold, -1 }, { -1, -1, -1 }, { -1, -1, -1 },
                                   { -1, -1, -1 }, { -1, -1, -1 }, { -1, -1, -1 }, { -1, -1, -1 } };          // EUPHORIC; PVC / ZAAG / GABBER..UPTEMPO = no pool chain (their own stages): saturation -> waveshaping (owner 2026-11-12)
            for (int st = 0; st < fs::NumStyles; ++st)
            {
                GeProcessor p; fs::apply (p, st, false);
                for (int k = 0; k < 3; ++k)
                {
                    const String pre = "dist" + String (k + 1) + "_";
                    const bool on = raw (p, (pre + "on").toRawUTF8()) > 0.5f;
                    if (want[st][k] < 0) { ok &= ! on || (int) raw (p, (pre + "location").toRawUTF8()) == fge::dsp::dist::LocPunch; continue; }
                    ok &= on && (int) raw (p, (pre + "type").toRawUTF8()) == want[st][k] && (int) raw (p, (pre + "location").toRawUTF8()) == fge::dsp::dist::LocTail
                          && (int) raw (p, (pre + "order").toRawUTF8()) == k + 1;
                }
                // the same chain again on the PUNCH (the tok gets the tail's distortion: no timbre break at the hand-over, owner 2026-11-10)
                int nT = 0, nP = 0; for (int k = 0; k < 3; ++k) nT += want[st][k] >= 0 ? 1 : 0;
                for (int k = 0; k < 16; ++k)
                {
                    const String pre = "dist" + String (k + 1) + "_";
                    if (raw (p, (pre + "on").toRawUTF8()) > 0.5f && (int) raw (p, (pre + "location").toRawUTF8()) == fge::dsp::dist::LocPunch
                        && (int) raw (p, (pre + "type").toRawUTF8()) == want[st][nP % 3]) ++nP;
                }
                ok &= nP == (st == fs::Euphoric ? 0 : nT);         // EUPHORIC = the owner's kick: the chain on the tail only (2026-11-13)
                if (! ok && bad.isEmpty()) bad << fs::names()[st] << " chain ";
            }
            check (ok, "M13 style templates valid; distortion chains = the owner's (EARLY SOFT>TUBE, MODERN HARD>SOFT>DIGITAL, RAW ASYM>HARD>FOLD, EXP FOLD>RECT>CUSTOM, EUPHORIC SOFT>FOLD tail only) on the TAIL and the TOK", bad);
        }
        // 2 + 3: a style never touches LENGTH (EARLY EXTRA LONG / MODERN SHORT), nothing outside its scope, nothing gets locked
        {
            bool ok = true; String bad;
            for (int st = 0; st < fs::NumStyles; ++st)
            {
                GeProcessor p;
                setP (p, "core_length", st % 2 ? 150.f : 2000.f); setP (p, "core_auto_length", 0.f); setP (p, "tail_length", 333.f); setP (p, "sub_decay", 777.f);
                setP (p, "layer1_on", 1.f); setP (p, "eq1_on", 1.f); setP (p, "spc_tail_on", 1.f); setP (p, "core_master", -3.f);
                const ParamFrame before = p.frame();
                fs::apply (p, st, false);
                const ParamFrame after = p.frame();
                for (int i = 0; i < P::count; ++i)
                    if (before[i] != after[i] && ! fs::inScope (i)) { ok = false; bad << fs::names()[st] << ":" << def (i).id << " "; }
                setP (p, "tail_drive", 0.123f); ok &= std::abs (raw (p, "tail_drive") - 0.123f) < 1e-4f;
            }
            check (ok, "M13 a style never changes LENGTH or anything outside its scope (layers, EQ, stereo, master); every knob stays free", bad);
        }
        // 4 + 5: KEEP MY CHANGES (gestures), APPLY ALL, one UNDO, touched saved / restored, a preset clears it
        {
            GeProcessor p;
            fs::apply (p, fs::Modern, false);
            gesture (p, "tail_drive", 0.31f); gesture (p, "pe_start", 222.f);
            const ParamFrame mine = p.frame();
            const auto rep = fs::apply (p, fs::Raw, true);
            const bool kept = std::abs (raw (p, "tail_drive") - 0.31f) < 1e-4f && std::abs (raw (p, "pe_start") - 222.f) < 0.01f && rep.kept == 2 && raw (p, "scr_on") > 0.5f;
            p.undo.undo();
            const bool undone = raw (p, "scr_on") == mine[P::scrOn] && raw (p, "pe_time") == mine[P::peTime] && std::abs (raw (p, "tail_drive") - 0.31f) < 1e-4f && p.currentStyle() == fs::Modern;
            MemoryBlock mb; p.getStateInformation (mb); GeProcessor q; q.setStateInformation (mb.getData(), (int) mb.getSize());
            const bool saved = q.isTouched (P::tailDrive) && q.isTouched (P::peStart) && q.touchedCount() == 2 && q.currentStyle() == fs::Modern;
            fs::apply (q, fs::Raw, false);
            const bool all = std::abs (raw (q, "tail_drive") - 1.f) < 1e-4f;
            q.setCurrentProgram (progIdx (q, "MODERN - Festival Main"));
            const bool cleared = q.touchedCount() == 0 && q.currentStyle() == fs::Modern;
            GeProcessor r; r.setCurrentProgram (0); setP (r, "tail_drive", 0.2f);
            const bool programmatic = r.touchedCount() == 0;                 // presets / randomize / automation-free changes never mark
            check (kept && undone && saved && all && cleared && programmatic, "M13 KEEP MY CHANGES (touched knobs survive a style), APPLY ALL, one UNDO, saved with the project, a preset clears it",
                   String (kept ? "" : "kept! ") + (undone ? "" : "undo! ") + (saved ? "" : "saved! ") + (all ? "" : "all! ") + (cleared ? "" : "cleared! ") + (programmatic ? "" : "programmatic!"));
        }
        // 6: the styles sound like themselves: RAW brighter / denser than EARLY, every style different, all clean signals
        {
            std::array<AudioBuffer<float>, 4> r; bool finite = true;
            for (int st = 0; st < 4; ++st)
            {
                GeProcessor p; fs::apply (p, st, false); setP (p, "core_length", 600.f); setP (p, "core_auto_length", 0.f);
                r[(size_t) st] = renderKick (p.frame(), G1, sr, 0.7, -1, 1.f, &p.shapes(), 0.0, -1.0, nullptr, &p.oscData(), &p.distData(), nullptr, &p.modAudioCopy());
                for (int i = 0; i < r[(size_t) st].getNumSamples(); ++i) finite &= std::isfinite (r[(size_t) st].getSample (0, i));
            }
            auto hiShare = [] (const AudioBuffer<float>& b)                 // energy above ~2 kHz (a first difference) vs all, during the tail
            { double hi = 0, all = 0; for (int i = 4410; i < 26460; ++i) { const double x = b.getSample (0, i), d = x - b.getSample (0, i - 1); hi += d * d; all += x * x; } return hi / jmax (1.0e-9, all); };
            bool differ = true; for (int a = 0; a < 4; ++a) for (int b = a + 1; b < 4; ++b) differ &= diff (r[(size_t) a], r[(size_t) b]) > 0.02;
            const double e = hiShare (r[0]), rw = hiShare (r[2]);
            check (finite && differ && rw > 1.5 * e, "M13 the four styles sound different; RAW has more top / harmonics than EARLY",
                   "high share EARLY " + String (e, 4) + " MODERN " + String (hiShare (r[1]), 4) + " RAW " + String (rw, 4) + " EXP " + String (hiShare (r[3]), 4));
        }
        // 7 + 8: PREVIEW changes nothing; the style is saved, set by factory presets and used by the export names
        {
            GeProcessor p; const ParamFrame f0 = p.frame();
            const ParamFrame prev = fs::onFrame (f0, fs::Raw);
            const bool preview = diff (renderKick (prev, G1, sr, 0.3, -1, 1.f), renderKick (f0, G1, sr, 0.3, -1, 1.f)) > 1.0e-3 && p.frame()[P::scrOn] == f0[P::scrOn] && p.currentStyle() == -1;
            int rawIdx = 0; for (int k = 0; k < p.getNumPrograms(); ++k) if (p.getProgramName (k).startsWith ("RAW - ")) { rawIdx = k; break; }
            p.setCurrentProgram (rawIdx);
            const bool fromName = p.currentStyle() == fs::Raw;
            fs::apply (p, fs::Experimental, true);
            fge::xp::Settings s; s.folder = File::getSpecialLocation (File::tempDirectory).getFullPathName();
            const auto jobs = p.makeExportJobs (s, false);
            const bool name = ! jobs.empty() && jobs[0].target.getFileName().startsWith ("4GE_EXPERIMENTAL_");
            check (preview && fromName && name, "M13 PREVIEW changes nothing; STYLE set by factory presets (name) and used in export names", jobs.empty() ? String() : jobs[0].target.getFileName());
        }
    }
    // ---------------------------------------------------------------- module 14: KICK LENGTH ENGINE (profiles, sync, parts follow, independent of style)
    {
        auto dur = [] (const AudioBuffer<float>& b)                          // where the kick has really ended (-40 dB under its peak)
        { const float pk = peak (b), thr = pk * 0.01f; int last = 0; for (int i = 0; i < b.getNumSamples(); ++i) if (std::abs (b.getSample (0, i)) > thr) last = i; return last / 44100.0 * 1000.0; };
        auto rk = [&] (GeProcessor& p, double secs) { return renderKick (p.frame(), G1, sr, secs, -1, 1.f, &p.shapes(), 150.0, -1.0, nullptr, &p.oscData(), &p.distData(), nullptr, &p.modAudioCopy()); };
        {
            bool ok = true; String info;
            const float lo[4] { 100, 250, 500, 1000 }, hi[4] { 260, 520, 1050, 2600 };
            for (int st = 0; st < 4; ++st)
                for (int pr = 0; pr < 4; ++pr)
                {
                    GeProcessor p; fge::style::apply (p, st, false); fge::length::applyProfile (p, pr);
                    const double d = dur (rk (p, 3.0));
                    const bool in = d >= lo[pr] * 0.8 && d <= hi[pr];
                    ok &= in;
                    if (! in || st == 0) info << fge::style::names()[st].substring (0, 3) << " " << fge::length::names()[pr] << " " << String (d, 0) << " ms  ";
                }
            check (ok, "M14 SHORT / MEDIUM / LONG / EXTRA LONG land in their ranges for every style (style and length independent)", info);
        }
        {
            ParamFrame f = ParamFrame::defaults(); f[P::lenSync] = 3;
            const float a = kickLengthMs (f, 150.0), b = kickLengthMs (f, 75.0);
            const auto ra = renderKick (f, G1, sr, 2.0, -1, 1.f, nullptr, 150.0), rb = renderKick (f, G1, sr, 2.0, -1, 1.f, nullptr, 75.0);
            const double da = dur (ra), db = dur (rb);
            check (std::abs (a - 400.f) < 0.5f && std::abs (b - 800.f) < 0.5f && db > 1.6 * da, "M14 LENGTH SYNC: the kick length follows the tempo",
                   "150 BPM " + String (da, 0) + " ms, 75 BPM " + String (db, 0) + " ms");
        }
        {
            ParamFrame a = ParamFrame::defaults(); a[P::coreLength] = 450; ParamFrame b = a; b[P::coreLength] = 1350;
            auto partDur = [&] (ParamFrame f, int part) { return dur (renderKick (f, G1, sr, 3.0, part, 1.f)); };
            const double p1 = partDur (a, 0), p3 = partDur (b, 0), t1 = partDur (a, 2), t3 = partDur (b, 2);
            ParamFrame c = b; c[P::lenFollowTail] = 0.f; const double t0 = partDur (c, 2);
            check (std::abs (p3 - p1) < 5.0 && t3 > 2.0 * t1 && std::abs (t0 - t1) < 0.2 * t1, "M14 each part follows LENGTH by its own amount (punch stays short, tail scales, FOLLOW 0 % = own time)",
                   "punch " + String (p1, 0) + " -> " + String (p3, 0) + " ms, tail " + String (t1, 0) + " -> " + String (t3, 0) + " ms (follow 0: " + String (t0, 0) + ")");
        }
        {
            GeProcessor p; const float before = p.apvts.getRawParameterValue ("core_length")->load();
            fge::length::applyProfile (p, fge::length::ExtraLong);
            const bool set = std::abs (p.apvts.getRawParameterValue ("core_length")->load() - 1600.f) < 0.5f;
            p.undo.undo();
            check (set && std::abs (p.apvts.getRawParameterValue ("core_length")->load() - before) < 0.5f && fge::length::label (p, 150.0).startsWith ("MEDIUM"),
                   "M14 a profile = one UNDO step; the header shows the category", fge::length::label (p, 150.0));
        }
    }
    // ---------------------------------------------------------------- KICK END: LENGTH / NOTE / NOTE + FX (the piano roll note decides)
    {
        auto run = [&] (int mode, bool fx)
        {
            GeProcessor p; setP (p, "core_note_cut", (float) mode); setP (p, "core_length", 800.f); setP (p, "core_auto_length", 0.f);
            if (fx) { setP (p, "spc_master_on", 1.f); setP (p, "spc_master_delay", 10.f); setP (p, "spc_master_mode", 3.f); setP (p, "scr_on", 1.f); }
            return hitProc (p, { { 0, MidiMessage::noteOn (1, G1, 1.f) }, { (int) (0.15 * sr), MidiMessage::noteOff (1, G1) } }, 0.5);
        };
        auto after = [&] (const AudioBuffer<float>& b, double from) { float m = 0; for (int c = 0; c < 2; ++c) for (int i = (int) (from * sr); i < b.getNumSamples(); ++i) m = jmax (m, std::abs (b.getSample (c, i))); return m; };
        const auto len = run (0, false), note = run (1, false), all = run (2, true), noteFx = run (1, true);
        float jump = 0; for (int i = (int) (0.149 * sr); i < (int) (0.16 * sr); ++i) jump = jmax (jump, std::abs (note.getSample (0, i) - note.getSample (0, i - 1)));
        check (after (len, 0.2) > 0.1f && after (note, 0.16) < 0.01f && after (all, 0.16) == 0.f && after (noteFx, 0.16) > 0.05f && jump < 0.2f,
               "KICK END: LENGTH plays on, NOTE cuts the kick at the note end (no click) with the effect tails ringing, NOTE + FX cuts them too",
               "after the note: LENGTH " + String (after (len, 0.2), 3) + ", NOTE " + String (after (note, 0.16), 6) + " (fx tail " + String (after (noteFx, 0.16), 5) + "), NOTE+FX " + String (after (all, 0.16), 6));
    }
    // ---------------------------------------------------------------- module 16: KICK ANALYSIS (measurements, suggestions, APPLY = one undo)
    {
        namespace ka = fge::dsp::analysis;
        // a synthetic kick with known numbers: 30 ms TOK at 300 Hz, an 80 ms drop to A1 (55 Hz), 600 ms tail, a 2 ms click
        auto synth = [] (bool stereo, float clipGain, float midHz)
        {
            const double r = 44100.0; const int n = (int) (0.8 * r);
            AudioBuffer<float> b (2, n); b.clear(); double ph = 0; Random rnd (7);
            for (int i = 0; i < n; ++i)
            {
                const double t = i / r;
                const double hz = t < 0.03 ? 300.0 : t < 0.11 ? 300.0 * std::pow (55.0 / 300.0, (t - 0.03) / 0.08) : 55.0;
                ph += hz / r;
                const double a = t < 0.6 ? 0.8 * std::exp (-t * 2.0) : 0.8 * std::exp (-0.6 * 2.0) * std::exp (-(t - 0.6) * 60.0);
                float x = (float) (a * std::sin (2.0 * MathConstants<double>::pi * ph));
                if (t < 0.002) x += 0.4f * (rnd.nextFloat() * 2.f - 1.f);
                if (midHz > 0.f) x += (float) (0.5 * a * std::sin (2.0 * MathConstants<double>::pi * midHz * t));
                if (clipGain > 1.f) x = jlimit (-0.9f, 0.9f, x * clipGain);
                const float side = stereo ? 0.2f * (float) a * (rnd.nextFloat() * 2.f - 1.f) : 0.f;
                b.setSample (0, i, x + side); b.setSample (1, i, x - side);
            }
            return b;
        };
        {
            const auto R = ka::analyse (synth (false, 1.f, 0.f), 44100.0);
            const bool pitchOk = std::abs (R.endHz - 55.f) < 1.5f && R.endNote == 33 && std::abs (R.startHz - 300.f) < 45.f;
            const bool timeOk = R.tokMs >= 15.f && R.tokMs <= 45.f && R.dropMs >= 80.f && R.dropMs <= 140.f && R.lengthMs > 450.f && R.lengthMs < 720.f;
            const bool mono = ! R.stereo && R.corr > 0.99f && R.subShare > 60.f && R.bandDb[0] > R.bandDb[3];
            check (R.valid && pitchOk && timeOk && mono, "M16 ANALYSIS: tail note, start pitch, tok, drop, length, sub share and mono of a known kick",
                   ka::noteText (R.endHz) + " " + String (R.endHz, 1) + " Hz, start " + String (R.startHz, 0) + ", tok " + String (R.tokMs, 0) + " ms, drop " + String (R.dropMs, 0)
                   + " ms, length " + String (R.lengthMs, 0) + " ms, sub " + String (R.subShare, 0) + " %, corr " + String (R.corr, 2));
            const auto S = ka::analyse (synth (true, 1.f, 0.f), 44100.0), C = ka::analyse (synth (false, 4.f, 0.f), 44100.0), M = ka::analyse (synth (false, 1.f, 1000.f), 44100.0);
            check (S.stereo && S.corr < R.corr && S.sideDb > -40.f && C.crestDb < R.crestDb - 2.f && C.clipped == 0 && M.bandDb[3] > R.bandDb[3] + 10.f
                   && std::abs (M.endHz - 55.f) < 2.f && R.attackMs < 5.f && R.transientDb > 0.f,
                   "M16 ANALYSIS: stereo / side, density (crest), a mid tone in its band, the transient",
                   "side " + String (S.sideDb, 1) + " dB corr " + String (S.corr, 2) + ", crest " + String (R.crestDb, 1) + " -> " + String (C.crestDb, 1) + ", mid band " + String (R.bandDb[3], 1) + " -> " + String (M.bandDb[3], 1)
                   + ", mid kick note " + String (M.endHz, 1) + " Hz, attack " + String (R.attackMs, 1) + " ms, transient " + String (R.transientDb, 1) + " dB");
            AudioBuffer<float> silent (2, 4410); silent.clear(); const auto Z = ka::analyse (silent, 44100.0);
            check (! Z.valid, "M16 ANALYSIS: silence = no report (no crash)");
        }
        {
            // suggestions: the reference = 4GE with a longer kick, more body, pitch tracking off with another end pitch
            GeProcessor refP; setP (refP, "core_auto_length", 1.f); setP (refP, "core_length", 900.f); setP (refP, "body_level", refP.apvts.getRawParameterValue ("body_level")->load() + 8.f);
            setP (refP, "core_key_track", 0.f); setP (refP, "pe_end", 41.2f);
            GeProcessor me; setP (me, "core_key_track", 0.f);
            const auto R = ka::analyse (fge::analysis::renderMine (refP.exportSnapshot(), 31, 150.0), 44100.0);
            const auto M0 = ka::analyse (fge::analysis::renderMine (me.exportSnapshot(), 31, 150.0), 44100.0);
            std::vector<float> before; for (int i = 0; i < P::count; ++i) before.push_back (me.apvts.getParameter (def (i).id)->getValue());
            const auto sug = fge::analysis::suggest (R, M0, me.frame());
            bool untouched = true; for (int i = 0; i < P::count; ++i) untouched &= me.apvts.getParameter (def (i).id)->getValue() == before[(size_t) i];
            int actions = 0; String txt; for (auto& x : sug) { actions += x.changes.empty() ? 0 : 1; txt << x.text << " | "; }
            const int n = fge::analysis::apply (me, sug);
            const auto M1 = ka::analyse (fge::analysis::renderMine (me.exportSnapshot(), 31, 150.0), 44100.0);
            auto st = [] (float a, float b) { return a > 0.f && b > 0.f ? std::abs (12.f * std::log2 (a / b)) : 99.f; };
            const float subD0 = std::abs (R.bandDb[2] - M0.bandDb[2]), subD1 = std::abs (R.bandDb[2] - M1.bandDb[2]);
            const bool closer = std::abs (R.lengthMs - M1.lengthMs) < std::abs (R.lengthMs - M0.lengthMs) && st (R.endHz, M1.endHz) < st (R.endHz, M0.endHz) && st (R.endHz, M1.endHz) < 0.6f
                                && subD1 < subD0;
            check (untouched && actions >= 2 && n >= 3 && closer, "M16 SUGGESTIONS: nothing changes before APPLY; APPLY moves 4GE toward the reference (length, tail note, body)",
                   "length " + String (M0.lengthMs, 0) + " -> " + String (M1.lengthMs, 0) + " (ref " + String (R.lengthMs, 0) + "), note " + ka::noteText (M0.endHz) + " -> " + ka::noteText (M1.endHz)
                   + " (ref " + ka::noteText (R.endHz) + "), body diff " + String (subD0, 1) + " -> " + String (subD1, 1) + " dB; " + txt);
            me.undo.undo();
            bool back = true; for (int i = 0; i < P::count; ++i) back &= std::abs (me.apvts.getParameter (def (i).id)->getValue() - before[(size_t) i]) < 1.0e-6f;
            check (back, "M16 APPLY = ONE undo step (one Ctrl+Z takes every change back)");
        }
    }
    // ---------------------------------------------------------------- TOK PITCH MODE (owner 2026-11-09): FIXED = the tok on one pitch for every MIDI note
    {
        namespace ka = fge::dsp::analysis;
        auto tokAt = [] (int mode, int note, float& endHz)
        {
            GeProcessor p; fge::style::apply (p, fge::style::Modern, false); setP (p, "punch_mode", 0.f); setP (p, "pe_start", 494.f);   // (the tail START itself)
            for (auto* m : { "tk_mode", "clk_mode", "spk_mode" }) setP (p, m, 2.f);           // (no FRONT layers: the analysis reads the tail start)
            setP (p, "pe_start_mode", (float) mode); setP (p, "tail_penv_offset", 150.f);
            setP (p, "sub_level", -60.f); setP (p, "body_level", -60.f);              // (the tail alone: the analysis reads the tok, not the sub under it)
            const auto r = ka::analyse (fge::analysis::renderMine (p.exportSnapshot(), note, 150.0), 44100.0);
            endHz = r.endHz;
            std::vector<float> v; for (size_t k = 2; k < 14 && k < r.pitch.size(); ++k) if (r.pitch[k] > 150.f) v.push_back (r.pitch[k]);
            std::sort (v.begin(), v.end()); return v.empty() ? 0.f : v[v.size() / 2];
        };
        float e1, e2, e3, e4;
        const float fG = tokAt (1, 31, e1), fB = tokAt (1, 35, e2), lG = tokAt (0, 31, e3), lB = tokAt (0, 35, e4);
        auto st = [] (float a, float b) { return a > 0.f && b > 0.f ? 12.f * std::log2 (a / b) : 99.f; };
        check (std::abs (st (fB, fG)) < 0.3f && std::abs (st (lB, lG) - 4.f) < 0.5f && std::abs (st (e2, e1) - 4.f) < 0.5f && std::abs (st (e4, e3) - 4.f) < 0.5f,
               "TOK FIXED: the tok stays on its pitch on every MIDI note (FOLLOW MIDI moves it), the tail lands on the note in both",
               "FIXED G1 " + String (fG, 0) + " / B1 " + String (fB, 0) + " Hz, FOLLOW " + String (lG, 0) + " / " + String (lB, 0) + " Hz, ends " + String (e1, 1) + " / " + String (e2, 1));
        GeProcessor q; q.setCurrentProgram (progIdx (q, "RAW - Screamer Main"));
        const bool presetsFixed = q.frame().idx (P::punchMode) == 1 && q.frame().idx (P::punchNoteMode) == 0 && q.frame().idx (P::bodyLink) == 1;
        const auto& d = def (P::peStart);
        check (presetsFixed && std::abs (parseValue (d, "G4") - 392.f) < 0.1f && formatValue (d, 392.f).contains ("G4"),
               "TOK: style presets = PUNCH / TOK on a FIXED note, BODY follows the tail; START reads / takes note names", formatValue (d, 392.f));
    }
    // ---------------------------------------------------------------- PUNCH / TOK -> BODY + TAIL (owner 2026-11-09): two parts, the tok first
    {
        namespace ka = fge::dsp::analysis;
        auto run = [] (int note, float& tokHz, float& tailOnMs, float& endHz)
        {
            GeProcessor p; fge::style::apply (p, fge::style::Modern, false); for (auto* m : { "tk_mode", "clk_mode", "spk_mode" }) setP (p, m, 2.f);   // (the classic tok alone: no FRONT layers)
            for (auto [id, v] : std::initializer_list<std::pair<const char*, float>> { { "punch_mode", 1 }, { "punch_note_mode", 0 }, { "punch_pitch", 392 }, { "punch_length", 110 },
                     { "punch_source", 2 }, { "punch_level", 0 }, { "punch_sustain", 1 }, { "tail_penv_offset", 0 }, { "sub_level", -60 }, { "body_level", -60 } })
                setP (p, id, v);
            const auto b = fge::analysis::renderMine (p.exportSnapshot(), note, 150.0);
            const auto r = ka::analyse (b, 44100.0);
            std::vector<float> v; for (size_t k = 2; k < 16 && k < r.pitch.size(); ++k) if (r.pitch[k] > 150.f) v.push_back (r.pitch[k]);
            std::sort (v.begin(), v.end()); tokHz = v.empty() ? 0.f : v[v.size() / 2]; endHz = r.endHz;
            tailOnMs = -1.f;
            return b;
        };
        float t1, t2, a1, a2, e1, e2;
        run (31, t1, a1, e1); run (35, t2, a2, e2);
        // where the tail starts: the tail alone, the tok muted
        GeProcessor p; fge::style::apply (p, fge::style::Modern, false); for (auto* m : { "tk_mode", "clk_mode", "spk_mode" }) setP (p, m, 2.f);   // (the classic tok alone: no FRONT layers)
        for (auto [id, v] : std::initializer_list<std::pair<const char*, float>> { { "punch_mode", 1 }, { "punch_length", 110 }, { "punch_sustain", 1 }, { "punch_overlap", 4 },
                 { "tail_penv_offset", 0 }, { "mix_punch_mute", 1 }, { "sub_level", -60 }, { "body_level", -60 } }) setP (p, id, v);
        const auto tb = fge::analysis::renderMine (p.exportSnapshot(), 31, 150.0);
        int on = 0; for (int i = 0; i < tb.getNumSamples(); ++i) if (std::abs (tb.getSample (0, i)) > 0.01f) { on = i; break; }
        const float onMs = on * 1000.f / 44100.f;
        check (std::abs (12.f * std::log2 (t2 / t1)) < 0.3f && std::abs (t1 - 392.f) < 8.f && std::abs (12.f * std::log2 (e2 / e1) - 4.f) < 0.5f && onMs > 95.f && onMs < 115.f,
               "PUNCH / TOK: the tok holds its note (FIXED) on every MIDI note, BODY + TAIL start when it ends (LENGTH - OVERLAP), the tail on the note",
               "tok " + String (t1, 0) + " / " + String (t2, 0) + " Hz, ends " + String (e1, 1) + " / " + String (e2, 1) + " Hz, tail from " + String (onMs, 1) + " ms");
    }
    // ---------------------------------------------------------------- TOK LENGTH / TAIL START MODE / SUB START / OFFSET (owner 2026-11-10)
    {
        namespace ka = fge::dsp::analysis;
        auto onset = [] (const AudioBuffer<float>& b) { for (int i = 0; i < b.getNumSamples(); ++i) if (std::abs (b.getSample (0, i)) > 0.01f) return i * 1000.f / 44100.f; return -1.f; };
        auto make = [] (std::initializer_list<std::pair<const char*, float>> extra)
        {
            auto p = std::make_unique<GeProcessor>(); fge::style::apply (*p, fge::style::Raw, false);
            for (auto* m : { "tk_mode", "clk_mode", "spk_mode" }) setP (*p, m, 2.f);           // (the classic tok alone: no FRONT layers)
            setP (*p, "tail_engine", 0.f);                                                       // (RAW now uses TAIL TYPE RAW: this checks the CLASSIC tail's timing)
            for (auto [id, v] : std::initializer_list<std::pair<const char*, float>> { { "punch_mode", 1 }, { "punch_length", 125 }, { "punch_sustain", 1 }, { "punch_overlap", 4 },
                     { "tail_penv_offset", 0 }, { "body_level", -60 } }) setP (*p, id, v);
            for (auto [id, v] : extra) setP (*p, id, v);
            return p;
        };
        // INDEPENDENT: the tail at TAIL START (90 ms) while the tok is 125 ms long
        auto pi = make ({ { "tail_start_mode", 1 }, { "tail_start", 90 }, { "mix_punch_mute", 1 }, { "sub_level", -60 } });
        const float tInd = onset (fge::analysis::renderMine (pi->exportSnapshot(), 31, 150.0));
        auto pa = make ({ { "mix_punch_mute", 1 }, { "sub_level", -60 } });
        const float tAft = onset (fge::analysis::renderMine (pa->exportSnapshot(), 31, 150.0));
        // SUB START: the sub alone enters at its own time (65 ms), not at the tok's end
        auto ps = make ({ { "sub_amp_env_delay", 65 }, { "sub_attack", 0 }, { "sub_level", 0 }, { "mix_punch_mute", 1 }, { "mix_tail_mute", 1 } });
        const float tSub = onset (fge::analysis::renderMine (ps->exportSnapshot(), 31, 150.0));
        // OFFSET: the tok = the played note + 12 (moves with MIDI)
        auto tokOf = [&] (int note)
        {
            auto p = make ({ { "punch_note_mode", 2 }, { "punch_note_offset", 12 }, { "punch_source", 0 }, { "punch_level", 0 }, { "mix_tail_mute", 1 }, { "sub_level", -60 },
                             { "noiseB_to_punch", -60 }, { "punch_transient", 0 } });
            const auto r = ka::analyse (fge::analysis::renderMine (p->exportSnapshot(), note, 150.0), 44100.0);
            std::vector<float> v; for (size_t k = 2; k < 12 && k < r.pitch.size(); ++k) if (r.pitch[k] > 40.f) v.push_back (r.pitch[k]);
            std::sort (v.begin(), v.end()); return v.empty() ? 0.f : v[v.size() / 2];
        };
        const float o1 = tokOf (31), o2 = tokOf (36);
        const float want1 = 440.f * std::exp2 ((31 + 12 - 69) / 12.f);
        check (std::abs (tInd - 90.f) < 6.f && std::abs (tAft - 121.f) < 6.f && std::abs (tSub - 65.f) < 6.f
                   && std::abs (12.f * std::log2 (o2 / o1) - 5.f) < 0.5f && std::abs (12.f * std::log2 (o1 / want1)) < 0.6f,
               "TOK -> TAIL: AFTER TOK starts the tail at the tok's end, INDEPENDENT at TAIL START (overlap), SUB START is its own time, OFFSET = note + semitones",
               "after " + String (tAft, 1) + " ms, independent " + String (tInd, 1) + " ms, sub " + String (tSub, 1) + " ms, offset tok " + String (o1, 0) + " / " + String (o2, 0) + " Hz");
    }
    // ---------------------------------------------------------------- module 08: dynamics, compressor, transient & limiter (MODULE08.md 14)
    {
        namespace dy = fge::dsp::dyn;
        const double rate = 44100.0 * 4.0;
        ParamFrame q = base; q[P::clipDrive] = 0.f;
        auto runDyn = [&] (const ParamFrame& f, const std::function<void (int, float&, float&)>& gen, int n, int loc = 0, int pos = 1, const float* sc = nullptr)
        {
            auto bank = std::make_unique<dy::Bank>(); dy::cookBank (f, nullptr, *bank, rate, rate);
            auto st = std::make_unique<dy::State>();
            AudioBuffer<float> out (2, n);
            for (int i = 0; i < n; ++i)
            {
                float l, r; gen (i, l, r);
                fge::dsp::m06::Ctx cx; cx.ms = (float) (i * 1000.0 / rate);
                st->process (*bank, loc, pos, l, r, cx, sc, rate);
                out.setSample (0, i, l); out.setSample (1, i, r);
            }
            return out;
        };
        auto sine = [&] (double hz, float a) { return [=] (int i, float& l, float& r) { l = r = a * (float) std::sin (2.0 * MathConstants<double>::pi * hz * i / rate); }; };
        auto pkDb = [] (const AudioBuffer<float>& x, int from, int n) { float m = 0; for (int i = from; i < from + n && i < x.getNumSamples(); ++i) m = jmax (m, std::abs (x.getSample (0, i))); return (double) Decibels::gainToDecibels (m, -160.f); };
        auto cmp = [&] (int type, float thr, float ratio, float atk = 0.05f, float rel = 50.f) { ParamFrame f = q; f[P::cmp1On] = 1.f; f[P::cmp1Type] = (float) type; f[P::cmp1Thr] = thr; f[P::cmp1Ratio] = ratio; f[P::cmp1Knee] = 0.f; f[P::cmp1Atk] = atk; f[P::cmp1Rel] = rel; return f; };
        {
            float e1 = 0.f, e2 = 0.f;
            for (int k = 0; k < 20000; ++k) { const float gv = std::pow (10.f, -6.f + 7.f * (float) k / 20000.f); e1 = jmax (e1, std::abs (dy::fastDb (gv) - Decibels::gainToDecibels (gv, -200.f)));
                                             const float d = -100.f + 130.f * (float) k / 20000.f; e2 = jmax (e2, std::abs (dy::fromDb (d) / Decibels::decibelsToGain (d, -200.f) - 1.f)); }
            check (e1 < 0.005f && e2 < 1.0e-4f, "M08 fast dB / gain math is exact enough", "max error " + String (e1, 5) + " dB, " + String (e2 * 100.f, 4) + " %");
        }
        // 1. ratio: -6 dBFS through thr -30: ratio 2 -> -18, ratio 10 -> -27.6
        {
            const double r2 = pkDb (runDyn (cmp (dy::VCA, -30, 2), sine (1000, 0.5f), 60000), 40000, 10000), r10 = pkDb (runDyn (cmp (dy::VCA, -30, 10), sine (1000, 0.5f), 60000), 40000, 10000);
            check (std::abs (r2 + 18.0) < 1.0 && std::abs (r10 + 27.6) < 1.0, "M08 COMPRESSOR ratio is the real ratio", "2:1 " + String (r2, 1) + " dB (-18), 10:1 " + String (r10, 1) + " dB (-27.6)");
        }
        // 2. attack / release are measurable (time to half the reduction)
        {
            auto burst = [&] (int i, float& l, float& r) { const float a = i < 20000 ? 0.01f : i < 60000 ? 0.5f : 0.01f; l = r = a * (float) std::sin (2.0 * MathConstants<double>::pi * 1000.0 * i / rate); };
            auto halfTime = [&] (float atk, float rel, bool release)
            {
                const auto y = runDyn (cmp (dy::VCA, -30, 10, atk, rel), burst, 300000);
                // envelope of the output, in windows of 1 ms
                const int w = (int) (0.001 * rate); std::vector<float> e;
                for (int i = 0; i + w < y.getNumSamples(); i += w) { float m = 0; for (int k = 0; k < w; ++k) m = jmax (m, std::abs (y.getSample (0, i + k))); e.push_back (m); }
                const int s0 = (release ? 60000 : 20000) / w;
                const float startV = e[(size_t) s0 + 1], endV = e[(size_t) jmin ((int) e.size() - 1, s0 + (release ? 700 : 35))];
                for (int k = s0 + 1; k < (int) e.size(); ++k) if (std::abs (e[(size_t) k] - endV) < 0.5f * std::abs (startV - endV)) return (k - s0) * 1.0;
                return 1.0e9;
            };
            const double a1 = halfTime (1.f, 50.f, false), a20 = halfTime (20.f, 50.f, false), r20 = halfTime (1.f, 20.f, true), r200 = halfTime (1.f, 200.f, true);
            check (a20 > a1 * 3 && r200 > r20 * 3, "M08 ATTACK / RELEASE change the real reaction", "attack 1 / 20 ms: " + String (a1, 0) + " / " + String (a20, 0) + " ms, release 20 / 200 ms: " + String (r20, 0) + " / " + String (r200, 0) + " ms");
        }
        // 3. eight compressor types, eight behaviours (on the kick)
        {
            std::vector<AudioBuffer<float>> o;
            for (int t = 0; t < 8; ++t) { ParamFrame f = cmp (t, -30, 6, 5.f, 120.f); f[P::cmp1Knee] = 6.f; f[P::cmp1Dry] = -6.f; f[P::cmp1ScSrc] = 1.f; o.push_back (renderKick (f, G1, sr, 0.5)); }
            double minD = 1.0e9; int ma = 0, mb = 0;
            for (int i = 0; i < 8; ++i) for (int j = i + 1; j < 8; ++j) { const double d = diff (o[(size_t) i], o[(size_t) j]); if (d < minD) { minD = d; ma = i; mb = j; } }
            check (minD > 1.0e-3, "M08 8 compressor types behave differently", "closest " + Choices::cmpTypes()[ma] + " / " + Choices::cmpTypes()[mb] + " " + String (minD, 4));
        }
        // 4. sidechain: a TAIL compressor keyed by the PUNCH ducks the tail only while the punch plays
        {
            ParamFrame self = cmp (dy::VCA, -30, 10, 0.1f, 30.f); self[P::cmp1Loc] = 3.f;
            ParamFrame key = self; key[P::cmp1ScSrc] = 1.f; key[P::cmp1ScMix] = 1.f;
            ParamFrame solo = q; solo[P::mixTailSolo] = 1.f; ParamFrame selfS = self; selfS[P::mixTailSolo] = 1.f; ParamFrame keyS = key; keyS[P::mixTailSolo] = 1.f;
            const auto plain = renderKick (solo, G1, sr, 0.5), a = renderKick (selfS, G1, sr, 0.5), k = renderKick (keyS, G1, sr, 0.5);
            const double early = rms (k, 0, (int) (0.012 * sr)) / (rms (plain, 0, (int) (0.012 * sr)) + 1e-12), late = rms (k, (int) (0.25 * sr), (int) (0.1 * sr)) / (rms (plain, (int) (0.25 * sr), (int) (0.1 * sr)) + 1e-12);
            check (diff (a, k) > 1.0e-3 && early < 0.7 && late > 0.85, "M08 SIDECHAIN: the detector hears the chosen source (PUNCH ducks the TAIL)",
                   "tail level during punch " + String (early, 2) + "x, later " + String (late, 2) + "x");
        }
        // 5. parallel: dry + wet at 0 dB do not double the level
        {
            ParamFrame f = cmp (dy::Parallel, 0, 1); f[P::cmp1Dry] = 0.f; f[P::cmp1Wet] = 0.f;
            const double lv = pkDb (runDyn (f, sine (1000, 0.5f), 40000), 20000, 10000) - Decibels::gainToDecibels (0.5f);
            ParamFrame c = cmp (dy::Parallel, -30, 10); c[P::cmp1Dry] = 0.f; c[P::cmp1Wet] = 0.f;
            const double lc = pkDb (runDyn (c, sine (1000, 0.5f), 40000), 20000, 10000) - Decibels::gainToDecibels (0.5f);
            check (std::abs (lv) < 0.1 && lc < 0.f && lc > -12.f, "M08 PARALLEL compression mixes without doubling the level", "uncompressed " + String (lv, 2) + " dB, compressed blend " + String (lc, 1) + " dB");
        }
        // 6. multiband band link (module 07 engine): linked bands share the detector
        {
            ParamFrame f = q; f[P::mbOn] = 1.f;
            for (int k = 0; k < 4; ++k) { f[P::mb1Dyn + k * (P::mb2Gain - P::mb1Gain)] = 1.f; f[P::mb1Thr + k * (P::mb2Gain - P::mb1Gain)] = -30.f; f[P::mb1Ratio + k * (P::mb2Gain - P::mb1Gain)] = 10.f; }
            auto two = [&] (int i, float& l, float& r) { l = r = 0.5f * (float) std::sin (2.0 * MathConstants<double>::pi * 50.0 * i / rate) + 0.01f * (float) std::sin (2.0 * MathConstants<double>::pi * 6000.0 * i / rate); };
            auto hi = [&] (const AudioBuffer<float>& y) { AudioBuffer<float> h (1, 40000); fge::dsp::tone::Sec a, b; const auto c = fge::dsp::tone::coef (fge::dsp::tone::SHp, 3000, 0.7071, 0, rate);
                                                          for (int i = 0; i < 40000; ++i) h.setSample (0, i, (float) b.tick (c, a.tick (c, y.getSample (0, 40000 + i)))); return rms (h, 10000, 30000); };
            auto runTone = [&] (const ParamFrame& pf)
            {
                auto bank = std::make_unique<fge::dsp::tone::Bank>(); fge::dsp::tone::cookBank (pf, *bank, rate);
                auto st = std::make_unique<fge::dsp::tone::State>(); AudioBuffer<float> o (2, 80000);
                for (int i = 0; i < 80000; ++i) { float l, r; two (i, l, r); fge::dsp::m06::Ctx cx; cx.ms = (float) (i * 1000.0 / rate); st->process (*bank, 0, 1, l, r, cx, rate); o.setSample (0, i, l); o.setSample (1, i, r); }
                return o;
            };
            const auto free = runTone (f);
            ParamFrame g = f; g[P::mbLink] = 4.f;
            const auto linked = runTone (g);
            const double d = 20.0 * std::log10 (hi (linked) / (hi (free) + 1e-12));
            check (d < -6.0, "M08 MULTIBAND band link: a loud sub pulls the linked high band down too", "high band " + String (d, 1) + " dB with ALL BANDS linked");
        }
        // 7. transient shaper: attack and sustain separately (onset / body ratio)
        {
            auto ratio = [&] (const ParamFrame& pf) { auto x = renderKick (pf, G1, sr, 0.5); return 20.0 * std::log10 (peak (x, 0, (int) (0.006 * sr)) / (rms (x, (int) (0.15 * sr), (int) (0.1 * sr)) + 1.0e-9)); };
            ParamFrame f = q; f[P::ts1On] = 1.f; f[P::ts1Loc] = 0.f; f[P::ts1Mode] = 1.f;
            ParamFrame atk = f; atk[P::ts1Atk] = 1.f; atk[P::ts1Mode] = 0.f;
            ParamFrame sus = f; sus[P::ts1Sus] = 1.f;
            const double r0 = ratio (q), ra = ratio (atk), rs = ratio (sus);
            check (ra > r0 + 2.0 && rs < r0 - 2.0, "M08 TRANSIENT SHAPER: ATTACK and SUSTAIN separately (real envelope)", "onset / body " + String (r0, 1) + " -> attack+ " + String (ra, 1) + ", sustain+ " + String (rs, 1) + " dB");
        }
        // 8. clipper: every type keeps the ceiling, 7 different shapes
        {
            std::vector<AudioBuffer<float>> o; bool ceil = true; String e;
            for (int t = 0; t < 7; ++t)
            {
                ParamFrame f = q; f[P::clp1On] = 1.f; f[P::clp1Type] = (float) t; f[P::clp1Drive] = 1.f; f[P::clp1Ceil] = -6.f; f[P::clp1Sym] = 0.3f;
                auto x = renderKick (f, G1, sr, 0.4);
                o.push_back (x);
                // the clipper's own output = the kick at its GLOBAL place; check the curve directly too
                fge::dsp::dyn::ClpSettings cs; cs.type = t; cs.drive = 1.f; cs.ceil = Decibels::decibelsToGain (-6.f); cs.sym = 0.3f; static const fge::dsp::dist::CurveData cv = fge::dsp::dist::CurveData::preset (1); cs.curve = &cv;
                float mx = 0; for (int k = -400; k <= 400; ++k) mx = jmax (mx, std::abs (fge::dsp::dyn::clipCurve (cs, (float) k / 100.f)));
                ceil &= mx <= cs.ceil * 1.0001f; e << String (Decibels::gainToDecibels (mx), 1) << " ";
            }
            double minD = 1.0e9; for (int i = 0; i < 7; ++i) for (int j = i + 1; j < 7; ++j) minD = jmin (minD, diff (o[(size_t) i], o[(size_t) j]));
            check (ceil && minD > 1.0e-3, "M08 CLIPPER: 7 algorithms, the ceiling holds", "max out (dB, ceiling -6): " + e);
        }
        // 9. clipper oversampling lowers the aliasing (hard clip of a 7.3 kHz sine)
        {
            auto alias = [&] (int os)
            {
                ParamFrame f = q; f[P::clp1On] = 1.f; f[P::clp1Type] = 1.f; f[P::clp1Drive] = 1.f; f[P::clp1Os] = (float) os; f[P::clp1Soft] = 0.f;
                const auto out = runDyn (f, sine (7300, 0.5f), 1 << 15);
                const int order = 14, n = 1 << order; juce::dsp::FFT fft (order); std::vector<float> buf ((size_t) n * 2, 0.f);
                for (int i = 0; i < n; ++i) buf[(size_t) i] = out.getSample (0, 8000 + i) * (0.5f - 0.5f * std::cos (MathConstants<float>::twoPi * (float) i / (float) n));
                fft.performFrequencyOnlyForwardTransform (buf.data());
                double e = 0.0;
                for (int k = 1; k < n / 2; ++k) { const double fr = k * rate / n; if (fr < 30.0 || fr > 20000.0) continue; bool h = false; for (int m = 1; m * 7300.0 < 21000.0; ++m) h |= std::abs (fr - m * 7300.0) < 6.0 * rate / n; if (! h) e += (double) buf[(size_t) k] * buf[(size_t) k]; }
                return 10.0 * std::log10 (e + 1.0e-20);
            };
            const double a0 = alias (0), a2 = alias (2);
            check (a2 < a0 - 6.0, "M08 CLIPPER oversampling lowers the aliasing", "engine 4x " + String (a0, 1) + " dB -> 16x " + String (a2, 1) + " dB");
        }
        // 10 + 11. limiter: the ceiling is never passed (every mode, +18 dB in), TRUE PEAK holds between the samples too
        {
            bool held = true; String e;
            for (int m = 0; m < 5; ++m)
            {
                GeProcessor p; setP (p, "lim1_on", 1.f); setP (p, "lim1_input", 18.f); setP (p, "lim1_mode", (float) m); setP (p, "lim1_ceiling", -1.f);
                const auto y = hitProc (p, { { 0, MidiMessage::noteOn (1, G1, 1.f) } }, 0.6);
                const float pk = peak (y);
                held &= pk <= Decibels::decibelsToGain (-1.f) * 1.0001f; e << String (Decibels::gainToDecibels (pk), 2) << " ";
            }
            auto tpOf = [&] (const AudioBuffer<float>& y) { fge::dsp::dyn::TruePeak t; float m = 0; for (int i = 0; i < y.getNumSamples(); ++i) m = jmax (m, t.push (y.getSample (0, i), 8)); return Decibels::gainToDecibels (m); };
            GeProcessor a; setP (a, "lim1_on", 1.f); setP (a, "lim1_input", 18.f); setP (a, "lim1_ceiling", -1.f); setP (a, "lim1_true_peak", 1.f); setP (a, "lim1_oversampling", 3.f);
            const float tp = tpOf (hitProc (a, { { 0, MidiMessage::noteOn (1, G1, 1.f) } }, 0.6));
            check (held && tp < -0.8f, "M08 LIMITER: ceiling never passed (5 modes), TRUE PEAK between the samples", "peaks " + e + "dB, true peak " + String (tp, 2) + " dB (ceiling -1)");
        }
        // 12. crest factor: the measurement is right (a sine = 3.0 dB) and the control moves the kick toward the target
        {
            auto crestOf = [] (const AudioBuffer<float>& x, int from, int n) { double pk = 0, ms = 0; for (int i = from; i < from + n; ++i) { const double v = x.getSample (0, i); pk = jmax (pk, std::abs (v)); ms += v * v; } return 20.0 * std::log10 (pk / std::sqrt (ms / n + 1e-20)); };
            AudioBuffer<float> sn (1, 44100); for (int i = 0; i < 44100; ++i) sn.setSample (0, i, (float) std::sin (2.0 * MathConstants<double>::pi * 100.0 * i / 44100.0));
            const double cs = crestOf (sn, 0, 44100);
            const auto k0 = renderKick (q, G1, sr, 0.4);
            ParamFrame f = q; f[P::crOn] = 1.f; f[P::crTarget] = 3.f; f[P::crSens] = 1.f;
            const auto k1 = renderKick (f, G1, sr, 0.4);
            const double c0 = crestOf (k0, 0, (int) (0.4 * sr)), c1 = crestOf (k1, 0, (int) (0.4 * sr));
            check (std::abs (cs - 3.01) < 0.1 && c1 < c0 - 0.5, "M08 CREST FACTOR: real measurement, control moves it to the target", "sine " + String (cs, 2) + " dB, kick " + String (c0, 1) + " -> " + String (c1, 1) + " dB (target 3)");
        }
        // 13 + 18. AUTO GAIN keeps the level (slowly: the crest stays), LEVEL MATCH plays the dry kick at the processed level
        {
            ParamFrame c = cmp (dy::VCA, -24, 4, 1.f, 100.f);
            ParamFrame ag = c; ag[P::dynAuto] = 2.f;
            const auto k0 = renderKick (q, G1, sr, 0.5), kc = renderKick (c, G1, sr, 0.5), ka = renderKick (ag, G1, sr, 0.5);
            const double dropC = 20.0 * std::log10 (rms (kc) / rms (k0)), dropA = 20.0 * std::log10 (rms (ka) / rms (k0));
            auto crestOf = [] (const AudioBuffer<float>& x) { double pk = 0, ms = 0; for (int i = 0; i < x.getNumSamples(); ++i) { const double v = x.getSample (0, i); pk = jmax (pk, std::abs (v)); ms += v * v; } return 20.0 * std::log10 (pk / std::sqrt (ms / x.getNumSamples() + 1e-20)); };
            ParamFrame lm = c; lm[P::dynMatch] = 1.f;
            const auto kl = renderKick (lm, G1, sr, 0.5);
            const double dropL = 20.0 * std::log10 (rms (kl) / rms (k0));
            check (dropC < -3.0 && std::abs (dropA) < std::abs (dropC) * 0.5 && std::abs (crestOf (ka) - crestOf (kc)) < 3.0 && std::abs (dropL - dropC) < 3.0 && diff (kl, kc) > 1.0e-3,
                   "M08 AUTO GAIN (windowed, no per-sample normalising) + LEVEL MATCH",
                   "comp " + String (dropC, 1) + " dB, with auto gain " + String (dropA, 1) + " dB, level match " + String (dropL, 1) + " dB");
        }
        // 14. group processing: a BODY compressor changes only the body
        {
            ParamFrame g = cmp (dy::VCA, -40, 10); g[P::cmp1Loc] = 2.f;
            ParamFrame gm = g; gm[P::mixBodyMute] = 1.f; ParamFrame qm = q; qm[P::mixBodyMute] = 1.f;
            check (diff (renderKick (g, G1, sr, 0.4), renderKick (q, G1, sr, 0.4)) > 1.0e-3 && diff (renderKick (gm, G1, sr, 0.4), renderKick (qm, G1, sr, 0.4)) < 1.0e-7,
                   "M08 GROUP processing: a BODY compressor changes only the body");
        }
        // 15. automation of threshold / ratio / ceiling during a kick does not click
        {
            auto run = [&] (bool sw)
            {
                GeProcessor p; setP (p, "cmp1_on", 1.f); setP (p, "cmp1_threshold", -20.f); setP (p, "clp1_on", 1.f);
                p.prepareToPlay (sr, 128);
                float maxStep = 0.f, last = 0.f, pk = 0.f;
                for (int blk = 0; blk < 120; ++blk)
                {
                    AudioBuffer<float> bb (2, 128); bb.clear(); MidiBuffer m;
                    if (blk == 0) m.addEvent (MidiMessage::noteOn (1, G1, 1.f), 0);
                    if (sw) { setP (p, "cmp1_threshold", -30.f + 20.f * (float) std::sin (blk * 0.5)); setP (p, "cmp1_ratio", 2.f + (float) (blk % 7)); setP (p, "clp1_ceiling", -6.f + 5.f * (float) std::sin (blk * 0.3)); }
                    p.processBlock (bb, m);
                    for (int i = 0; i < 128; ++i) { const float v = bb.getSample (0, i); if (blk > 4) maxStep = jmax (maxStep, std::abs (v - last)); last = v; pk = jmax (pk, std::abs (v)); }
                }
                return maxStep / jmax (1.0e-6f, pk);
            };
            const float a = run (false), b = run (true);
            check (b < a * 1.6f + 0.02f, "M08 automation of threshold / ratio / ceiling is smooth", "max step " + String (b, 3) + " vs steady " + String (a, 3));
        }
        // 16 + 17. realtime = export with a MASTER lookahead (the export is on the beat, the host gets the latency) + CPU + presets
        {
            GeProcessor p; m08t::apply (p, m08t::presets()[2]);                       // TIGHT IMPACT (+ master limiter with lookahead)
            setP (p, "cmp2_on", 1.f); setP (p, "cmp2_location", 15.f); setP (p, "cmp2_lookahead", 3.f);
            p.prepareToPlay (sr, 512);
            const auto rt = hitProc (p, { { 0, MidiMessage::noteOn (1, G1, (uint8) 127) } }, 0.8);
            const int look = p.getLatencySamples() - p.getEngine().latencySamples() + p.getEngine().dynLookahead();   // (the processor reported it)
            const auto off = renderKick (p.frame(), G1, sr, 0.6, -1, 1.f, &p.shapes(), 0.0, -1.0, nullptr, nullptr, &p.distData());
            AudioBuffer<float> rs (2, off.getNumSamples());
            for (int c = 0; c < 2; ++c) rs.copyFrom (c, 0, rt, c, look, off.getNumSamples());
            const bool latOk = p.getLatencySamples() == p.getEngine().latencySamples() && look > 100;
            bool allSound = true; String e;
            for (auto& pr : m08t::presets())
            {
                GeProcessor pp; m08t::apply (pp, pr);
                const auto k = renderKick (pp.frame(), G1, sr, 0.4);
                const bool good = std::isfinite (rms (k)) && peak (k) < 4.f && diff (k, renderKick (base, G1, sr, 0.4)) > 1.0e-4;
                if (! good) e << pr.name << " ";
                allSound &= good;
            }
            auto x = m08t::moduleToXml (p); const auto before = p.frame();
            m06t::reset (p, m08t::moduleIds()); m08t::load (p, *x, 0, 0);
            bool same = true; for (int i = P::cmp1On; i < P::count; ++i) same &= std::abs (p.frame()[i] - before[i]) < 1.0e-4f;
            GeProcessor full;
            for (int i = 1; i <= 4; ++i) { setP (full, ("cmp" + String (i) + "_on").toRawUTF8(), 1.f); setP (full, ("cmp" + String (i) + "_location").toRawUTF8(), (float) (i == 4 ? 15 : i)); }
            for (int i = 1; i <= 5; ++i) { setP (full, ("ts" + String (i) + "_on").toRawUTF8(), 1.f); setP (full, ("ts" + String (i) + "_attack").toRawUTF8(), 0.5f); }
            for (auto* id : { "clp1_on", "clp2_on", "lim1_on", "lim2_on", "crest_on" }) setP (full, id, 1.f);
            setP (full, "clp1_oversampling", 2.f); setP (full, "lim1_true_peak", 1.f); setP (full, "dyn_auto_gain", 3.f);
            GeProcessor plain; const double c0 = cpuTime (plain, 1.0), c1 = cpuTime (full, 1.0);
            check (diff (rs, off) < 1.0e-6 && latOk && allSound && same && c1 < 8.0 * c0, "M08 realtime = export (lookahead reported to the host), presets / files, CPU",
                   e + "rt vs export " + String (diff (rs, off), 8) + ", latency " + String (p.getLatencySamples()) + " samples, CPU " + String (100.0 * c0, 1) + " % -> " + String (100.0 * c1, 1) + " %");
        }
        // the owner's listening file: the MODERN kick, one bar per module 08 preset (each at the same RMS: hear the shape, not the level)
        {
            const int beat = (int) (0.4 * sr), fade = (int) (0.006 * sr);
            const auto& pl = m08t::presets();
            AudioBuffer<float> demo (2, beat * 4 * (int) (pl.size() + 1)); demo.clear();
            String order;
            for (int k = 0; k <= (int) pl.size(); ++k)
            {
                GeProcessor pp; pp.setCurrentProgram (1);
                if (k > 0) for (auto& [id, v] : pl[(size_t) k - 1].v) setP (pp, id, v);
                auto x = renderKick (pp.frame(), G1, sr, 0.4, -1, 1.f, &pp.shapes(), 0.0, -1.0, nullptr, nullptr, &pp.distData());
                x.applyGain (0.2f / (float) jmax (1.0e-6, rms (x)));
                for (int i = 0; i < fade; ++i) for (int c = 0; c < 2; ++c) x.setSample (c, beat - fade + i, x.getSample (c, beat - fade + i) * (1.f - (float) i / (float) fade));
                for (int b = 0; b < 4; ++b) for (int c = 0; c < 2; ++c) demo.copyFrom (c, (k * 4 + b) * beat, x, c, 0, beat);
                order << String (k * 1.6, 1) << " s " << (k == 0 ? String ("(dry)") : String (pl[(size_t) k - 1].name)) << "\n";
            }
            demo.applyGain (0.95f / jmax (1.0e-6f, peak (demo)));
            writeWav (outDir.getChildFile ("4ge_m08_dynamics_presets.wav"), demo);
            outDir.getChildFile ("4ge_m08_dynamics_presets.txt").replaceWithText (order);
        }
    }
    // ---------------------------------------------------------------- module 03 wiring: oscillator data in the state (OSCS), presets, realtime = export
    {
        GeProcessor p; setP (p, "osc1_on", 1.f); setP (p, "osc1_wave", 6.f); setP (p, "osc2_on", 1.f); setP (p, "osc2_wave", 8.f);
        const auto drawn = env::Shape::make ({ { 0.f, 1.f }, { 0.3f, 1.f }, { 0.35f, -1.f }, { 1.f, -0.6f } }, env::Linear);
        p.setOscCustom (0, drawn);
        auto amps = p.oscData().osc[1]; for (int hh = 0; hh < 64; ++hh) amps.hAmp[(size_t) hh] = hh % 3 == 0 ? 1.f : 0.f;
        p.setOscProperty (1, "hAmp", fge::dsp::oscstate::harmonicsText (amps, 0));
        p.refreshTables();
        const auto tb = p.currentTables();
        fge::dsp::OscTables ot; for (int i = 0; i < 8; ++i) ot.t[(size_t) i] = tb[(size_t) i].get();
        const auto rt = hitProc (p, { { 0, MidiMessage::noteOn (1, 31, (uint8) 127) } }, 0.6);
        const auto off = renderKick (p.frame(), 31, sr, 0.6, -1, 1.f, &p.shapes(), 0.0, -1.0, &ot);
        const auto plain = renderKick (p.frame(), 31, sr, 0.6, -1, 1.f, &p.shapes());                     // default data
        const bool same = diff (rt, off) < 1.0e-6 * jmax (1.0, rms (off)) + 1.0e-7, matters = diff (off, plain) > 1.0e-3;
        MemoryBlock mb; p.getStateInformation (mb);
        GeProcessor q; q.setStateInformation (mb.getData(), (int) mb.getSize()); q.refreshTables();
        const bool saved = q.oscData().osc[0].custom.toString() == drawn.toString() && q.oscData().osc[1].hAmp[1] == 0.f
                           && diff (hitProc (q, { { 0, MidiMessage::noteOn (1, 31, (uint8) 127) } }, 0.6), rt) < 1.0e-6;
        p.undo.undo();
        const bool undone = p.oscData().osc[1].hAmp[1] > 0.f;
        p.setCurrentProgram (0);
        const bool reset = p.oscData().osc[0].custom.toString() == fge::dsp::OscData::defaultCustom().toString();
        check (same && matters && saved && undone && reset, "M03 17.14 / 17.15 oscillator data: saved, undo, realtime = export, factory reset",
               String (same ? "" : "rt!=export ") + (matters ? "" : "no-effect ") + (saved ? "" : "not-saved ") + (undone ? "" : "no-undo ") + (reset ? "" : "no-reset"));
    }
    // ---------------------------------------------------------------- module 02 wiring: DRAWN shapes in the state (ENVS), undo, presets, audio
    {
        auto hit = [] (GeProcessor& p) { return hitProc (p, { { 0, MidiMessage::noteOn (1, 31, (uint8) 127) } }, 0.6); };
        GeProcessor a; setP (a, "tail_amp_env_mode", 1.f);                 // TAIL AMP = DRAWN
        const auto before = hit (a);
        const auto cut = env::Shape::make ({ { 0.f, 1.f }, { 0.08f, 1.f }, { 0.1f, 0.f }, { 1.f, 0.f } });
        a.setShape (env::AmpTail, cut);
        const auto after = hit (a);
        const bool audio = diff (before, after) > 0.05 * rms (before);
        MemoryBlock mb; a.getStateInformation (mb);
        GeProcessor b; b.setStateInformation (mb.getData(), (int) mb.getSize());
        const bool saved = b.shape (env::AmpTail).toString() == cut.toString() && diff (hit (b), after) < 1.0e-6;
        a.undo.undo();
        const bool undone = a.shape (env::AmpTail).toString() == env::defaultShape (env::AmpTail).toString();
        a.undo.redo();
        a.setCurrentProgram (1);
        const bool reset = a.shape (env::AmpTail).toString() == env::defaultShape (env::AmpTail).toString();
        // a user preset file carries the shapes too
        b.setShape (env::PitchTail, env::Shape::make ({ { 0.f, 1.f }, { 0.5f, 1.f }, { 0.55f, 0.f }, { 1.f, 0.f } }));
        std::unique_ptr<XmlElement> xml (b.apvts.copyState().createXml());
        auto tmp = File::createTempFile (".4gp"); xml->writeTo (tmp);
        GeProcessor c; c.loadUserPresetFile (tmp); tmp.deleteFile();
        const bool preset = c.shape (env::PitchTail).toString() == b.shape (env::PitchTail).toString() && c.shape (env::AmpTail).toString() == cut.toString();
        check (audio && saved && undone && reset && preset, "M02 drawn shapes: change the sound, saved in project + preset, undo, factory reset",
               String (audio ? "" : "no-audio ") + (saved ? "" : "not-saved ") + (undone ? "" : "no-undo ") + (reset ? "" : "no-reset ") + (preset ? "" : "no-preset"));
    }
    // ---------------------------------------------------------------- factory presets: all play, sane levels
    {
        GeProcessor p;
        String e; bool good = true;
        for (int i = 0; i < p.getNumPrograms(); ++i)
        {
            p.setCurrentProgram (i);
            auto x = renderKick (p.frame(), G1, sr, 1.5, -1, 1.f, nullptr, 0.0, -1.0, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, &p.laneDataNow());   // (a LANES patch: its lanes)
            const float pk = peak (x);
            if (p.getProgramName (i) != "INIT - Lanes") good &= pk > 0.15f && pk < 4.f;   // (the empty lane patch is silent by design)
            writeWav (outDir.getChildFile (String (i).paddedLeft ('0', 2) + "_" + p.getProgramName (i) + ".wav"), x);
            e << String (Decibels::gainToDecibels (pk), 0) << " ";
        }
        check (good, "PRESETS: every factory preset plays at a sane level", e);
    }
    // ---------------------------------------------------------------- GUI: snapshot, the waveform shows the real kick
    {
        GeProcessor p;
        std::unique_ptr<AudioProcessorEditor> ed (p.createEditor());
        auto* ge = dynamic_cast<GeEditor*> (ed.get());
        ed->setSize (GeCanvas::W, GeCanvas::H);
        ge->canvas.waveView().update (p.frame(), p.auditionNote);       // (the editor timer does this in the plugin)
        for (int i = 0; i < 300 && ! ge->canvas.waveView().hasRender(); ++i) Thread::sleep (20);
        const auto pk = ge->canvas.waveView().lastPeaks();
        check (ge->canvas.waveView().hasRender() && std::abs (pk[0] - peak (kick) * 1.f) < 0.25f * peak (kick),
               "GUI: the central waveform is the rendered kick", "peak " + String (pk[0], 2) + " vs " + String (peak (kick), 2));
        // a disabled control: SUB PITCH with tracking on
        auto* sp = ge->canvas.findControl ("sub_pitch");
        check (sp != nullptr && ! sp->isEnabled(), "GUI: SUB PITCH greyed out while PITCH TRACKING is on");
        for (int part : { 2, 0 })
        {
            ge->canvas.selectPart (part);
            auto img = ge->canvas.createComponentSnapshot (ge->canvas.getLocalBounds());
            PNGImageFormat png;
            FileOutputStream os (outDir.getChildFile (part == 2 ? "gui.png" : "gui_punch.png"));
            if (os.openedOk()) { os.setPosition (0); os.truncate(); png.writeImageToStream (img, os); }
        }
        // ENVELOPES page (module 02): drawing on TAIL PITCH switches it to CUSTOM, plays, and undoes in one step
        {
            auto& env = ge->canvas.envelopes();
            ge->canvas.showPage (1);
            env.select (2, gui::EnvPage::Pitch);
            const auto before = renderKick (p.frame(), G1, sr, 0.6, -1, 1.f, &p.shapes());
            const auto drawn = env::Shape::make ({ { 0.f, 1.f }, { 0.4f, 1.f }, { 0.45f, 0.f }, { 1.f, 0.f } });
            env.commitShape (drawn);
            const bool custom = roundToInt (p.apvts.getRawParameterValue ("pe_mode")->load()) == 8 && p.shape (env::PitchTail).toString() == drawn.toString();
            const auto after = renderKick (p.frame(), G1, sr, 0.6, -1, 1.f, &p.shapes());
            const bool plays = diff (before, after) > 0.05 * rms (before);
            p.undo.undo();
            const bool undone = roundToInt (p.apvts.getRawParameterValue ("pe_mode")->load()) != 8
                                && p.shape (env::PitchTail).toString() == env::defaultShape (env::PitchTail).toString();
            // 64 points through the editor, never more; the time order is kept
            env.select (1, gui::EnvPage::Amp);
            auto& ed2 = env.editor();
            for (int i = 0; i < 80; ++i) ed2.addPoint ((float) (i % 70) / 70.f + 0.003f, 0.5f + 0.4f * std::sin ((float) i));
            const auto& sh = p.shape (env::AmpBody);
            bool ordered = true;
            for (int i = 1; i < sh.n; ++i) ordered &= sh.p[(size_t) i].t >= sh.p[(size_t) i - 1].t;
            const bool drawnMode = roundToInt (p.apvts.getRawParameterValue ("body_amp_env_mode")->load()) == 1;
            // every view has its real parameters on the page
            bool wired = true;
            for (auto [pp, vv, id] : std::initializer_list<std::tuple<int, int, const char*>> { { 2, 0, "tail_penv_offset" }, { 0, 1, "punch_amp_env_delay" },
                     { 2, 2, "tail_filter_env_attack" }, { 3, 3, "sub_drive_env_amount" }, { 1, 4, "body_reso_env_decay" } })
            { env.select (pp, vv); wired &= env.findControl (id) != nullptr; }
            check (custom && plays && undone && sh.n == env::maxPoints && ordered && drawnMode && wired,
                   "M02 GUI: drawing switches to CUSTOM / DRAWN, plays, one undo, 64 points max, every view wired",
                   String (sh.n) + " points" + (custom ? "" : " no-custom") + (plays ? "" : " silent") + (undone ? "" : " no-undo")
                   + (ordered ? "" : " order") + (drawnMode ? "" : " not-drawn") + (wired ? "" : " not-wired"));
            env.select (2, gui::EnvPage::Pitch);
            env.commitShape (env::Shape::make ({ { 0.f, 1.f }, { 0.25f, 1.f }, { 0.3f, 0.2f }, { 0.6f, 0.05f }, { 1.f, 0.f } }));
            env.select (2, gui::EnvPage::Pitch);
            auto img = ge->canvas.createComponentSnapshot (ge->canvas.getLocalBounds());
            PNGImageFormat png;
            FileOutputStream os (outDir.getChildFile ("gui_envelopes.png"));
            if (os.openedOk()) { os.setPosition (0); os.truncate(); png.writeImageToStream (img, os); }
            {   // LANES on the ENVELOPES page: EDIT = a lane, drawing = that lane's AMP (one undo), RESET = back to its ADSR
                const int k = p.laneAdd (fge::lanes::Sine);
                env.selectLane (k); env.selectView (gui::EnvPage::Amp);
                env.commitShape (env::Shape::make ({ { 0.f, 1.f }, { 0.5f, 0.3f }, { 1.f, 0.f } }));
                const bool drawnL = fge::lanepatch::laneEnv (p.apvts, k, 0).isNotEmpty();
                auto limg = ge->canvas.createComponentSnapshot (ge->canvas.getLocalBounds());
                FileOutputStream los (outDir.getChildFile ("gui_envelopes_lane.png"));
                if (los.openedOk()) { los.setPosition (0); los.truncate(); png.writeImageToStream (limg, los); }
                env.resetShape();
                const bool resetL = fge::lanepatch::laneEnv (p.apvts, k, 0).isEmpty();
                p.laneRemove (k);
                env.select (2, gui::EnvPage::Pitch);
                check (drawnL && resetL && env.lane() < 0, "M02 GUI LANES: the ENVELOPES page edits a lane's drawn AMP, RESET = its ADSR again", String (drawnL ? "" : "no-draw ") + (resetL ? "" : "no-reset"));
            }
            ge->canvas.showPage (0);
        }
        // OSCILLATORS page (module 03): every tab wired, the scope shows the REAL spectrum
        {
            ge->canvas.showPage (2);
            auto& op = ge->canvas.oscillators();
            setP (p, "osc1_on", 1.f); setP (p, "osc1_wave", 8.f); setP (p, "osc1_h_even", 0.f);
            p.refreshTables();
            op.selectOsc (0);
            bool wired = true; String missing;
            const char* need[8] { "osc1_noise", "osc1_wt_position", "osc1_h_odd", "osc1_detune", "fm_2_to_1", "osc1_ring_mix", "osc1_phase_mode", "osc1_sync_amount" };
            for (int t = 0; t < 8; ++t) { op.selectTab (t); if (op.findControl (need[t]) == nullptr) { wired = false; missing << need[t] << " "; } }
            op.selectTab (2);
            op.scope().update (p.frame(), p.currentTables(), 0, false, true);
            for (int i = 0; i < 300 && ! op.scope().hasRender(); ++i) Thread::sleep (20);
            Thread::sleep (200);
            const auto sp = op.scope().lastSpectrum();
            const float oddMinusEven = sp[2] - sp[1];                         // harmonic 3 vs harmonic 2
            check (wired && op.scope().hasRender() && oddMinusEven > 30.f, "M03 GUI: 8 tabs wired, the scope spectrum is the real signal (EVEN 0 -> no h2)",
                   "h3 - h2 = " + String (oddMinusEven, 1) + " dB " + missing);
            auto img = ge->canvas.createComponentSnapshot (ge->canvas.getLocalBounds());
            PNGImageFormat png;
            FileOutputStream os (outDir.getChildFile ("gui_oscillators.png"));
            if (os.openedOk()) { os.setPosition (0); os.truncate(); png.writeImageToStream (img, os); }
            op.selectTab (0);
            auto img2 = ge->canvas.createComponentSnapshot (ge->canvas.getLocalBounds());
            FileOutputStream os2 (outDir.getChildFile ("gui_oscillators_wave.png"));
            if (os2.openedOk()) { os2.setPosition (0); os2.truncate(); png.writeImageToStream (img2, os2); }
            ge->canvas.showPage (0);
            setP (p, "osc1_on", 0.f);
        }
        // LAYERS page (module 04): randomizer respects LOCK, phase align only on APPLY, the displays are real, sets restore
        {
            ge->canvas.showPage (3);
            auto& lp = ge->canvas.layersPage();
            setP (p, "layer1_on", 1.f); setP (p, "layer2_on", 1.f); setP (p, "layer2_phase", 90.f);
            p.undo.beginNewTransaction();
            layers::setLocked (p, 1, true);
            const float l2Before = p.apvts.getRawParameterValue ("layer2_pitch")->load(), l1Before = p.apvts.getRawParameterValue ("layer1_pitch")->load();
            layers::RandSettings rs; rs.mode = layers::RPitch; rs.intensity = 1.f; rs.seed = 5;
            layers::randomize (p, rs);
            const bool lockOk = p.apvts.getRawParameterValue ("layer2_pitch")->load() == l2Before && p.apvts.getRawParameterValue ("layer1_pitch")->load() != l1Before;
            p.undo.undo();
            const bool undoOk = p.apvts.getRawParameterValue ("layer1_pitch")->load() == l1Before;
            // phase align: analysis changes nothing; the best phase of layer 2 against layer 1 (same sine) is ~0 degrees
            const auto before = p.frame();
            p.refreshTables();
            const auto tb2 = p.currentTables(); fge::dsp::OscTables ot2; for (int i = 0; i < 8; ++i) ot2.t[(size_t) i] = tb2[(size_t) i].get();
            const auto r = fge::dsp::analysePhase (p.frame(), 0, 1, 0.f, 60.f, 360.f, 31, &p.shapes(), &ot2);
            const auto after = p.frame();
            bool untouched = true; for (int i = 0; i < P::count; ++i) untouched &= before[i] == after[i];
            const float err = std::abs (std::remainder (r.bestDeg, 360.f));
            // the displays show the real signals (layer 1 on = waveform, layer 3 off = silent)
            lp.preview().update (p.frame(), p.shapes(), p.shapesVersion() + 1000, p.currentTables());
            std::vector<fge::gui::KickPreview::Wave> w;
            for (int i = 0; i < 400; ++i) { w = lp.preview().waves(); if (w.size() >= 12) break; Thread::sleep (20); }
            const bool real = w.size() >= 12 && ! w[0].silent && w[2].silent;
            // a layer set file restores the full configuration
            auto x = layers::setToXml (p);
            setP (p, "layer1_level", -30.f); setP (p, "group_texture_level", -10.f);
            layers::xmlToSet (p, *x);
            const bool restored = std::abs (p.apvts.getRawParameterValue ("layer1_level")->load() + 6.f) < 0.01f && std::abs (p.apvts.getRawParameterValue ("group_texture_level")->load()) < 0.01f;
            check (lockOk && undoOk && untouched && err < 12.f && r.bestCorr > 0.9f && real && restored,
                   "M04 19.12-19.15 randomizer LOCK + undo, phase align only on APPLY, real displays, sets restore",
                   "best " + String (r.bestDeg, 0) + " deg corr " + String (r.bestCorr, 2) + (lockOk ? "" : " lock!") + (undoOk ? "" : " undo!") + (untouched ? "" : " changed!")
                   + (real ? "" : " display!") + (restored ? "" : " set!"));
            PNGImageFormat png;
            for (int v = 0; v < 3; ++v)
            {
                lp.showView (v);
                auto img = ge->canvas.createComponentSnapshot (ge->canvas.getLocalBounds());
                FileOutputStream os (outDir.getChildFile ("gui_layers" + String (v) + ".png"));
                if (os.openedOk()) { os.setPosition (0); os.truncate(); png.writeImageToStream (img, os); }
            }
            setP (p, "layer1_on", 0.f); setP (p, "layer2_on", 0.f);
            ge->canvas.showPage (0);
        }
        // DISTORTION page (module 05): only the controls the type uses, the chain list, the real visualizer
        {
            ge->canvas.showPage (4);
            auto& dp = ge->canvas.distPage();
            p.undo.beginNewTransaction();
            const int st = distt::addStage (p, fge::dsp::dist::LocTail, fge::dsp::dist::Hard);
            dp.selectLocation (fge::dsp::dist::LocTail); dp.selectStage (st);
            const String o = "dist" + String (st + 1) + "_";
            auto vis = dp.visibleIds();
            const bool hard = vis.contains (o + "ceiling") && ! vis.contains (o + "even") && ! vis.contains (o + "bits");
            setP (p, (o + "type").toRawUTF8(), 2.f); dp.selectStage (st);
            vis = dp.visibleIds();
            const bool tube = vis.contains (o + "even") && vis.contains (o + "odd") && ! vis.contains (o + "ceiling");
            setP (p, (o + "drive").toRawUTF8(), 0.9f);
            dp.requestScope();
            fge::gui::DistScope::Result r;
            for (int i = 0; i < 400; ++i) { Thread::sleep (20); r = dp.scopeResult(); if (r.valid && r.stage == st) break; }
            const bool scopeOk = r.valid && r.stage == st && r.curveX.size() == (size_t) fge::gui::DistScope::columns && ! r.specA.empty();
            p.undo.undo();
            const bool undone = p.apvts.getRawParameterValue ((o + "on").toRawUTF8())->load() < 0.5f;
            distt::apply (p, distt::presets()[6]);                                  // RAW ASYMMETRIC (tail) for the snapshot
            dp.selectLocation (fge::dsp::dist::LocTail);
            for (int i = 0; i < 100; ++i) { dp.requestScope(); Thread::sleep (20); if (dp.scopeResult().valid && dp.scopeResult().stage == dp.stage()) break; }
            dp.adoptScope();
            check (hard && tube && scopeOk && undone, "M05 GUI: per-type controls, chain, real visualizer, ADD = one undo step",
                   String (hard ? "" : "hard! ") + (tube ? "" : "tube! ") + (scopeOk ? "" : "scope! ") + (undone ? "" : "undo!"));
            PNGImageFormat png;
            auto img = ge->canvas.createComponentSnapshot (ge->canvas.getLocalBounds());
            FileOutputStream os (outDir.getChildFile ("gui_distortion.png"));
            if (os.openedOk()) { os.setPosition (0); os.truncate(); png.writeImageToStream (img, os); }
            distt::resetAll (p);
            ge->canvas.showPage (0);
        }
        // SCREECH page (module 06): only the controls the type / mode uses, real displays
        {
            ge->canvas.showPage (5);
            auto& sp = ge->canvas.screechPage();
            setP (p, "flt1_on", 1.f); setP (p, "flt1_type", 0.f);
            sp.showTab (0); sp.selectFilter (0);
            auto vis = sp.visibleIds();
            const bool lp = vis.contains ("flt1_slope") && ! vis.contains ("flt1_vowel") && ! vis.contains ("flt1_svf_mode");
            setP (p, "flt1_type", 8.f); sp.selectFilter (0); vis = sp.visibleIds();
            const bool fmt = vis.contains ("flt1_vowel") && ! vis.contains ("flt1_slope");
            setP (p, "scr_on", 1.f); setP (p, "scr_mode", 3.f); sp.showTab (2); sp.showScreechView (1); vis = sp.visibleIds();
            const bool fm = vis.contains ("scr_fm_index") && ! vis.contains ("scr_metal") && ! vis.contains ("scr_fb_amount");
            sp.requestScope();
            fge::gui::M06Scope::Result r;
            for (int i = 0; i < 400; ++i) { Thread::sleep (20); r = sp.scopeResult(); if (r.valid && ! r.scrHi.empty()) break; }
            const bool real = r.valid && r.fltStart.size() == (size_t) fge::gui::M06Scope::bins && r.scrPeak > 1.0e-4f;
            check (lp && fmt && fm && real, "M06 GUI: per-type / per-mode controls, real displays",
                   String (lp ? "" : "lp! ") + (fmt ? "" : "formant! ") + (fm ? "" : "fm! ") + (real ? "" : "display!"));
            m06t::apply (p, m06t::presets()[2]);                                    // WIDE SCREECH for the snapshots
            PNGImageFormat png;
            for (int t = 0; t < 3; ++t)
            {
                sp.showTab (t); if (t == 2) sp.showScreechView (0);
                sp.requestScope();
                for (int i = 0; i < 200; ++i) { Thread::sleep (20); if (sp.scopeResult().valid) break; }
                Thread::sleep (300); sp.adoptScope();
                auto img = ge->canvas.createComponentSnapshot (ge->canvas.getLocalBounds());
                FileOutputStream os (outDir.getChildFile ("gui_screech" + String (t) + ".png"));
                if (os.openedOk()) { os.setPosition (0); os.truncate(); png.writeImageToStream (img, os); }
            }
            m06t::reset (p, m06t::moduleIds());
            ge->canvas.showPage (0);
        }
        // EQ page (module 07): only the controls the type uses, the response is the real one, the analyzer runs
        {
            ge->canvas.showPage (6);
            auto& ep = ge->canvas.eqPage();
            setP (p, "eq1_on", 1.f); setP (p, "eq1_type", 0.f); setP (p, "eq1_freq", 1000.f); setP (p, "eq1_gain", 12.f); setP (p, "eq1_q", 1.f);
            ep.showTab (0); ep.selectBand (0);
            auto vis = ep.visibleIds();
            const bool bell = vis.contains ("eq1_gain") && vis.contains ("eq1_q") && ! vis.contains ("eq1_slope");
            setP (p, "eq1_type", 3.f); ep.selectBand (0); vis = ep.visibleIds();
            const bool cut = vis.contains ("eq1_slope") && ! vis.contains ("eq1_gain");
            setP (p, "eq1_type", 0.f); ep.selectBand (0);
            ep.requestScope();
            fge::gui::EqScope::Result r;
            float at1k = -100.f;
            for (int i = 0; i < 600; ++i)                                         // (an older request may answer first: wait for this one)
            {
                Thread::sleep (20); r = ep.scopeResult();
                if (! r.valid || r.band != 0) continue;
                at1k = -100.f; for (int k = 0; k < fge::gui::EqScope::bins; ++k) if (std::abs (fge::gui::EqScope::binHz (k) - 1000.f) < 30.f) at1k = jmax (at1k, r.resp[(size_t) k]);
                if (std::abs (at1k - 12.f) < 0.5f) break;
                if (i % 50 == 49) ep.requestScope();
            }
            const bool real = r.valid && std::abs (at1k - 12.f) < 0.5f && ! r.post.empty() && r.domHz > 20.f;
            check (bell && cut && real, "M07 GUI: per-type controls, the curve is the real response (+12 dB bell), analyzer PRE / POST",
                   String (bell ? "" : "bell! ") + (cut ? "" : "cut! ") + (real ? "" : "display (" + String (at1k, 1) + ")!"));
            m07t::apply (p, m07t::presets()[2]);                                    // MODERN BALANCE for the snapshots
            PNGImageFormat png;
            for (int t = 0; t < 5; ++t)
            {
                ep.showTab (t); ep.requestScope();
                for (int i = 0; i < 200; ++i) { Thread::sleep (20); if (ep.scopeResult().valid) break; }
                Thread::sleep (300); ep.adoptScope();
                auto img = ge->canvas.createComponentSnapshot (ge->canvas.getLocalBounds());
                FileOutputStream os (outDir.getChildFile ("gui_eq" + String (t) + ".png"));
                if (os.openedOk()) { os.setPosition (0); os.truncate(); png.writeImageToStream (img, os); }
            }
            m06t::reset (p, m07t::moduleIds());
            ge->canvas.showPage (0);
        }
        // MOD page (module 09): picking a destination / drawing steps goes to the processor, the filter shows a macro's mapping, the 8 macros on MAIN
        {
            namespace mo = fge::dsp::mod;
            ge->canvas.showPage (8);
            auto& mp = ge->canvas.modPage();
            p.resetModMatrix (false);
            mp.setFilter (mo::SMacro1 + 4);                                          // GRIT
            const bool grit = mp.rowSlot (0) >= 0 && p.modDesc().slot[(size_t) mp.rowSlot (0)].src == mo::SMacro1 + 4 && mp.rowSlot (3) >= 0 && mp.rowSlot (4) < 0;
            mp.setView (32);
            mp.pickDestination (40, "body_tone");
            mp.editSlot (40, [] (auto& d) { d.depth = 0.5f; });
            const bool picked = p.modDesc().slot[40].dst == "body_tone" && p.modDesc().slot[40].on && std::abs (p.modDesc().slot[40].depth - 0.5f) < 1e-4f;
            p.undo.undo(); const bool undone = std::abs (p.modDesc().slot[40].depth) < 1e-4f;
            mp.showTab (1); mp.drawStep (3, 0.75f);
            const bool drawn = std::abs (p.modDesc().step[3].value - 0.75f) < 1e-3f;
            mp.showTab (0); mp.showLfo (2);
            const bool lfoCtl = mp.visibleIds().contains ("lfo3_rate") && ! mp.visibleIds().contains ("lfo1_rate");
            ge->canvas.showPage (0);
            const bool macros = ge->canvas.findControl ("macro_grit") != nullptr && ge->canvas.findControl ("macro_grit")->isVisible();
            // part 2: right-click "modulate with", the ring on the knob, a drop onto a knob, the custom LFO editor, the destination monitor
            p.clearModMatrix(); ge->canvas.showPage (0); ge->canvas.selectPart (2);
            const int s1 = ge->canvas.addModulation ("tail_tone", mo::SLfo1);
            auto* tk = dynamic_cast<doomsday::flat::Knob*> (ge->canvas.findControl ("tail_tone"));
            ge->canvas.updateModRings();
            const bool ring = s1 >= 0 && tk != nullptr && std::abs ((float) tk->slider.getProperties().getWithDefault ("modDepth", 0.f) - 0.25f) < 1e-3f;
            auto* bk = ge->canvas.findControl ("body_level");
            const int s2 = bk != nullptr ? ge->canvas.dropOnto (ge->canvas.getLocalPoint (bk, bk->getLocalBounds().getCentre()), mo::SMacro1 + 1) : -1;
            const bool dropped = s2 >= 0 && p.modDesc().slot[(size_t) s2].dst == "body_level" && p.modDesc().slot[(size_t) s2].src == mo::SMacro1 + 1;
            ge->canvas.showPage (8); mp.showTab (0); mp.showLfo (0);
            const int n0 = p.modDesc().lfo[0].n; mp.addLfoPoint (0.9f, 0.5f);
            const bool pts = p.modDesc().lfo[0].n == n0 + 1;
            mp.selectSlot (s1); const bool mon = mp.destinationMonitor().contains ("BASE") && mp.destinationMonitor().contains ("FINAL");
            p.clearModMatrix();
            ge->canvas.showPage (0);
            check (ring && dropped && pts && mon, "M09 GUI part 2: modulate from a knob, ring on the knob, drop a source on a knob, custom LFO points, destination monitor",
                   String (ring ? "" : "ring! ") + (dropped ? "" : "drop! ") + (pts ? "" : "points! ") + (mon ? "" : "monitor!"));
            check (grit && picked && undone && drawn && lfoCtl && macros, "M09 GUI: MACRO MAPPING view, destination pick + undo, step drawing, LFO tabs, 8 macros on MAIN",
                   String (grit ? "" : "filter! ") + (picked ? "" : "pick! ") + (undone ? "" : "undo! ") + (drawn ? "" : "steps! ") + (lfoCtl ? "" : "lfo tab! ") + (macros ? "" : "macros!"));
            PNGImageFormat png;
            ge->canvas.showPage (8);
            p.resetModMatrix (false);
            { auto d = p.modDesc().slot[30]; d.on = true; d.src = mo::SLfo1; d.dst = "tail_tone"; d.depth = 0.4f; d.pol = mo::PBipolar; d.label = "LFO 1 > TAIL TONE"; p.setModSlot (30, d, false); }
            std::array<mo::Step, mo::maxSteps> st {}; for (int k = 0; k < 16; ++k) { st[(size_t) k].value = std::sin ((float) k * 0.7f); st[(size_t) k].ratchet = k % 5 == 0 ? 2 : 1; st[(size_t) k].accent = k % 4 == 0; st[(size_t) k].prob = k % 3 ? 1.f : 0.6f; }
            p.setModSteps (st, false);
            hitProc (p, { { 0, MidiMessage::noteOn (1, G1, 1.f) } }, 0.2);
            for (int t = 0; t < fge::gui::ModPage::NumTabs; ++t)
            {
                mp.showTab (t); mp.setView (t == 0 ? 16 : 0);
                auto img = ge->canvas.createComponentSnapshot (ge->canvas.getLocalBounds());
                FileOutputStream os (outDir.getChildFile ("gui_mod" + String (t) + ".png"));
                if (os.openedOk()) { os.setPosition (0); os.truncate(); png.writeImageToStream (img, os); }
            }
            p.resetModMatrix (false); p.setModSteps ({}, false);
            ge->canvas.showPage (0);
        }
        // DYN page (module 08): per-type enabling, the curve is the real one (cmpGainDb), the probe history shows the gain reduction
        {
            ge->canvas.showPage (7);
            auto& dp = ge->canvas.dynPage();
            dp.showTab (0); dp.select (0);
            setP (p, "cmp1_on", 1.f); setP (p, "cmp1_location", 0.f); setP (p, "cmp1_threshold", -30.f); setP (p, "cmp1_ratio", 4.f); setP (p, "cmp1_knee", 0.f);
            dp.select (0);
            const bool lookOff = ! dp.isControlEnabled ("cmp1_lookahead") && ! dp.isControlEnabled ("cmp1_dry_level");
            setP (p, "cmp1_location", 15.f); setP (p, "cmp1_type", 6.f); dp.select (0);
            Thread::sleep (100); dp.select (0);
            const bool lookOn = dp.isControlEnabled ("cmp1_lookahead") && dp.isControlEnabled ("cmp1_dry_level") && ! dp.isControlEnabled ("cmp1_sc_source");
            setP (p, "cmp1_location", 0.f); setP (p, "cmp1_type", 0.f); dp.select (0);
            fge::gui::DynScope::Result r; bool curveOk = false, histOk = false;
            dp.requestScope();
            for (int i = 0; i < 600 && ! (curveOk && histOk); ++i)
            {
                Thread::sleep (20); r = dp.scopeResult();
                if (! r.valid || r.kind != 0 || r.index != 0) continue;
                // at 0 dB in: -30 + 30 / 4 = -22.5 dB out
                curveOk = ! r.curveY.empty() && std::abs (r.curveY.back() + 22.5f) < 0.3f;
                histOk = r.gr.size() == (size_t) fge::gui::DynScope::histN && r.maxGr < -3.f;
                if (i % 50 == 49) dp.requestScope();
            }
            dp.showTab (4); const bool limTab = dp.visibleIds().contains ("lim1_ceiling") && ! dp.visibleIds().contains ("cmp1_ratio");
            check (lookOff && lookOn && curveOk && histOk && limTab, "M08 GUI: per-type / per-place controls, the real curve, the gain-reduction history",
                   String (lookOff ? "" : "lookahead off! ") + (lookOn ? "" : "lookahead on! ") + (curveOk ? "" : "curve (" + String (r.curveY.empty() ? 0.f : r.curveY.back(), 1) + ")! ")
                   + (histOk ? "" : "history (" + String (r.maxGr, 1) + ")! ") + (limTab ? "" : "tab!"));
            m08t::apply (p, m08t::presets()[2]);                                    // TIGHT IMPACT for the snapshots
            setP (p, "clp1_type", 6.f);
            PNGImageFormat png;
            for (int t = 0; t < fge::gui::DynPage::NumTabs; ++t)
            {
                dp.showTab (t); dp.select (0); dp.requestScope();
                for (int i = 0; i < 300; ++i) { Thread::sleep (20); auto q = dp.scopeResult(); if (q.valid && q.kind == jmax (0, dp.kind())) break; }
                Thread::sleep (200); dp.adoptScope();
                auto img = ge->canvas.createComponentSnapshot (ge->canvas.getLocalBounds());
                FileOutputStream os (outDir.getChildFile ("gui_dyn" + String (t) + ".png"));
                if (os.openedOk()) { os.setPosition (0); os.truncate(); png.writeImageToStream (img, os); }
            }
            m06t::reset (p, m08t::moduleIds());
            ge->canvas.showPage (0);
        }
        // SAMPLES page (module 10): slot controls follow the slot, markers drag (+ snap, undo), the browser finds / loads, the play position
        {
            const File dir = File::getSpecialLocation (File::tempDirectory).getChildFile ("fge_m10gui_" + String (Time::currentTimeMillis())); dir.deleteRecursively(); dir.createDirectory();
            AudioBuffer<float> hit (2, 44100); hit.clear();
            for (int h = 0; h < 3; ++h) for (int i = 0; i < 9000; ++i)
                for (int c = 0; c < 2; ++c) hit.setSample (c, h * 14000 + 400 + i, 0.8f * (float) std::exp (-i / 1500.0) * (float) std::sin (2.0 * MathConstants<double>::pi * (60.0 + 200.0 * std::exp (-i / 600.0)) * i / 44100.0 + c));
            writeWav (dir.getChildFile ("hit_triple.wav"), hit); writeWav (dir.getChildFile ("other_loop.wav"), hit);
            p.importSampleNow (0, dir.getChildFile ("hit_triple.wav")); p.samples().waitIdle();
            ge->canvas.showPage (9);
            auto& sp = ge->canvas.samplePage();
            sp.selectSlot (2); const bool follows = sp.findControl ("smp3_start") != nullptr && sp.findControl ("smp1_start") == nullptr;
            sp.selectSlot (0);
            const bool shown = sp.isVisible() && sp.findControl ("smp1_start") != nullptr && sp.findControl ("smp1_start")->isVisible();
            auto raw = [&] (const char* id) { return p.apvts.getRawParameterValue (id)->load(); };
            auto& we = sp.wave();
            p.undo.beginNewTransaction ("m"); we.setMarker (0, 0.2, false);
            const bool moved = std::abs (raw ("smp1_start") - 0.2f) < 1e-3f;
            p.undo.undo(); const bool undone = raw ("smp1_start") < 1e-3f;
            auto ov = p.samples().overview (0);
            const int nTr = ov != nullptr ? (int) ov->transients.size() : 0;
            p.undo.beginNewTransaction ("m"); we.setMarker (0, (14400.0 + 300.0) / 44100.0, true);
            const bool snapped = nTr >= 3 && std::abs (raw ("smp1_start") - ov->transients[1]) < 1e-4f;
            // the browser: scan a folder, search, load into a slot
            bool scanned = false;
            sp.browser().setFolder (dir, [&] { scanned = true; });
            for (int i = 0; i < 500 && ! scanned; ++i) { juce::detail::dispatchNextMessageOnSystemQueue (true); Thread::sleep (2); }
            sp.setBrowserMode (0); sp.setSearch ("other");
            const bool found = scanned && sp.listedFiles() == 1;
            sp.selectSlot (1); sp.loadListed (0);
            for (int i = 0; i < 2000 && p.sampleInfo (1).status != fge::smp::SReady; ++i) { juce::detail::dispatchNextMessageOnSystemQueue (true); Thread::sleep (2); }
            p.samples().waitIdle();
            const bool loaded = p.sampleInfo (1).status == fge::smp::SReady && p.sampleInfo (1).name == "other_loop";
            sp.setBrowserMode (2); const bool recent = sp.listedFiles() >= 1;
            sp.setSearch ({}); sp.setBrowserMode (0);
            // the play position (newest kick) while a looping slot plays
            sp.selectSlot (0);
            setP (p, "smp1_on", 1.f); setP (p, "smp1_play_mode", 2.f); setP (p, "smp1_loop_start", 0.35f); setP (p, "smp1_loop_end", 0.62f); setP (p, "smp1_start", 0.f);
            hitProc (p, { { 0, MidiMessage::noteOn (1, G1, 1.f) } }, 0.3);
            const float pos = p.samplePlayPos (0);
            check (follows && shown && moved && undone && snapped && found && loaded && recent && pos > 0.05f,
                   "M10 GUI: slot controls, START marker drag + undo, snap to transient, browser search / load / recent, live play position",
                   String (follows ? "" : "slot! ") + (shown ? "" : "shown! ") + (moved ? "" : "drag! ") + (undone ? "" : "undo! ") + (snapped ? "" : "snap (" + String (nTr) + ")! ")
                   + (found ? "" : "browser (" + String (sp.listedFiles()) + ")! ") + (loaded ? "" : "load! ") + (recent ? "" : "recent! ") + "pos " + String (pos, 3));
            PNGImageFormat png;
            sp.selectSlot (0); sp.wave().repaint();
            auto img = ge->canvas.createComponentSnapshot (ge->canvas.getLocalBounds());
            FileOutputStream os (outDir.getChildFile ("gui_samples.png"));
            if (os.openedOk()) { os.setPosition (0); os.truncate(); png.writeImageToStream (img, os); }
            for (int k = 0; k < 2; ++k) p.clearSample (k);
            setP (p, "smp1_on", 0.f); setP (p, "smp1_play_mode", 0.f);
            p.samples().waitIdle();
            ge->canvas.showPage (0);
            dir.deleteRecursively();
        }
        // STEREO page (module 11): the unit controls follow the tab, HAAS warns, MONO AUDITION is a listening switch, the scope sees the output
        {
            ge->canvas.showPage (10);
            auto& sp = ge->canvas.stereoPage();
            sp.select (6); const bool master = sp.findControl ("spc_master_width") != nullptr && sp.findControl ("spc_master_width")->isVisible() && sp.findControl ("spc_tail_width") == nullptr;
            sp.select (2); const bool tail = sp.findControl ("spc_tail_width") != nullptr && sp.findControl ("spc_master_width") == nullptr;
            setP (p, "spc_tail_on", 1); setP (p, "spc_tail_mode", 2.f);
            const bool haas = sp.warning().startsWith ("HAAS");
            setP (p, "spc_tail_mode", 1.f); setP (p, "spc_tail_width", 1.8f);
            sp.setMonoAudition (true); const bool monoOn = p.monoAudition.load();
            sp.setMonoAudition (false);
            setP (p, "layer1_on", 1); setP (p, "layer1_group", 2); setP (p, "layer1_pan", -0.7f); setP (p, "layer1_source", 2);
            hitProc (p, { { 0, MidiMessage::noteOn (1, G1, 1.f) } }, 0.35);
            const float corr = p.analyzer.corr.load(), side = p.analyzer.sideRms.load();
            check (master && tail && haas && monoOn && ! p.monoAudition.load() && corr < 0.999f && side > 1.0e-4f,
                   "M11 GUI: unit tabs, HAAS warning, MONO AUDITION switch, the analyzer sees the stereo output",
                   String (master ? "" : "master! ") + (tail ? "" : "tail! ") + (haas ? "" : "haas! ") + (monoOn ? "" : "mono! ") + "corr " + String (corr, 3) + " side " + String (side, 4));
            PNGImageFormat png;
            sp.repaint();
            auto img = ge->canvas.createComponentSnapshot (ge->canvas.getLocalBounds());
            FileOutputStream os (outDir.getChildFile ("gui_stereo.png"));
            if (os.openedOk()) { os.setPosition (0); os.truncate(); png.writeImageToStream (img, os); }
            for (auto* id : { "spc_tail_on", "spc_tail_mode", "layer1_on", "layer1_group", "layer1_pan", "layer1_source" }) if (auto* a = p.apvts.getParameter (id)) a->setValueNotifyingHost (a->getDefaultValue());
            setP (p, "spc_tail_width", 1.2f);
            ge->canvas.showPage (0);
        }
        // EXPORT page (module 12): EXPORT writes + shows the numbers, PREVIEW measures without writing, history, master output controls
        {
            const File dir = File::getSpecialLocation (File::tempDirectory).getChildFile ("fge_m12gui_" + String (Time::currentTimeMillis())); dir.deleteRecursively();
            ge->canvas.showPage (11);
            auto& xp = ge->canvas.exportPage();
            auto st = p.exportSettings(); const auto keepSet = st; st.folder = dir.getFullPathName(); st.lengthMode = 1; st.fixedMs = 400.f; st.bits = 2; p.setExportSettings (st); xp.loadSettings();
            auto pump = [&] (std::function<bool()> done) { for (int i = 0; i < 4000 && ! done(); ++i) { juce::detail::dispatchNextMessageOnSystemQueue (true); Thread::sleep (5); } };
            const int h0 = p.exportHistory.list().size();
            xp.exportNow (false);
            pump ([&] { return ! xp.busy() && xp.lastFile().existsAsFile(); });
            pump ([&] { return xp.resultText().contains ("TRUE PEAK"); });
            const bool wrote = xp.lastFile().existsAsFile() && xp.resultText().contains ("TRUE PEAK") && (int) p.exportHistory.list().size() == std::min (h0 + 1, 50);   // (the history keeps the last 50)
            if (! wrote) printf ("   (export: file %d, history %d -> %d, text: %s)\n", (int) xp.lastFile().existsAsFile(), h0, (int) p.exportHistory.list().size(), xp.resultText().substring (0, 160).toRawUTF8());
            xp.previewNow();
            pump ([&] { return ! xp.busy(); });
            const bool prev = xp.resultText().startsWith ("PREVIEW") && dir.findChildFiles (File::findFiles, false).size() == 1;
            const bool master = xp.findControl ("master_mute") != nullptr && xp.findControl ("master_safety_limiter") != nullptr && xp.findControl ("core_master") != nullptr;
            check (wrote && prev && master, "M12 GUI: EXPORT writes the file + shows peak / true peak / LUFS, PREVIEW writes nothing, history, MASTER OUTPUT controls",
                   String (wrote ? "" : "export! ") + (prev ? "" : "preview! ") + (master ? "" : "master!") + " " + xp.resultText().upToFirstOccurrenceOf ("\n", false, false));
            p.samples().stopPreview();
            hitProc (p, { { 0, MidiMessage::noteOn (1, G1, 1.f) } }, 0.5);
            PNGImageFormat png;
            auto img = ge->canvas.createComponentSnapshot (ge->canvas.getLocalBounds());
            FileOutputStream os (outDir.getChildFile ("gui_export.png"));
            if (os.openedOk()) { os.setPosition (0); os.truncate(); png.writeImageToStream (img, os); }
            p.setExportSettings (keepSet);
            ge->canvas.showPage (0);
            dir.deleteRecursively();
        }
        // STYLE in the header (module 13): choosing applies, keeps the user's knob, reports what it did
        {
            ge->canvas.showPage (0);
            auto* a = p.apvts.getParameter ("tail_tone"); a->beginChangeGesture(); a->setValueNotifyingHost (a->convertTo0to1 (3333.f)); a->endChangeGesture();
            ge->canvas.chooseStyle (fge::style::Early);
            const bool ok = p.currentStyle() == fge::style::Early && std::abs (p.apvts.getRawParameterValue ("tail_tone")->load() - 3333.f) < 1.f
                            && ge->canvas.styleStatus().contains ("kept") && ! ge->canvas.styleSelector().isVisible();   // (owner 2026-11-21: STYLE only on the VARIATION page)
            check (ok, "M13 GUI: STYLE applies the style and keeps the knob you moved; not on the main screen any more (VARIATION page)", ge->canvas.styleStatus());
            p.undo.undo(); p.forgetTouched();
        }
        // LENGTH panel (module 14)
        {
            auto* lp = ge->canvas.openLengthPanel();
            const bool ok = lp != nullptr && lp->getNumChildComponents() >= 14;     // (GUI v2: the panel opens from the LENGTH right-click)
            if (lp != nullptr)
            {
                PNGImageFormat png; auto img = lp->createComponentSnapshot (lp->getLocalBounds());
                FileOutputStream os (outDir.getChildFile ("gui_length.png")); if (os.openedOk()) { os.setPosition (0); os.truncate(); png.writeImageToStream (img, os); }
            }
            check (ok, "M14 GUI: LENGTH button + panel (profiles, AUTO, SYNC, FOLLOW, part lengths)");
        }
        // PRESET BROWSER (module 15): metadata + filters, user preset actions, missing samples, favorites / recent, A / B, preview
        {
            auto& pp = ge->canvas.presetPage();
            ge->canvas.presets().openBrowser();                                         // a click on the preset name
            const bool opened = ge->canvas.page() == 12 && pp.isVisible();
            auto& lib = pp.library(); lib.scan();
            // 1: metadata + filters
            const fge::lib::Entry* raw = nullptr; for (auto& e : lib.all()) if (e.name == "RAW - Rumble XL") raw = &e;
            pp.setFilter ({}, 2, -1, 0, {}); bool styleOk = pp.rows() > 0; for (int r = 0; r < pp.rows(); ++r) styleOk &= pp.entry (r)->style == 2;
            pp.setFilter ({}, -1, 0, 0, {}); bool lenOk = true; for (int r = 0; r < pp.rows(); ++r) lenOk &= pp.entry (r)->lengthMs < 250.f;
            pp.setFilter ("buzz", -1, -1, 0, {}); const bool searchOk = pp.rows() >= 1;
            pp.setFilter ({}, -1, -1, 0, "SCREECH"); bool tagOk = true; for (int r = 0; r < pp.rows(); ++r) tagOk &= pp.entry (r)->tags.contains ("SCREECH");
            const bool meta = raw != nullptr && raw->style == 2 && raw->tags.contains ("RAW") && raw->modules.size() >= 3 && raw->lengthMs > 900.f;
            // 2: user preset actions (in the real user folder - names ZZTEST*, removed afterwards)
            const File uf = p.userPresetFolder();
            auto cleanup = [&] { for (auto& f : uf.findChildFiles (File::findFiles, false, "ZZTEST*")) f.deleteFile(); };
            cleanup();
            fge::style::apply (p, fge::style::Raw, false);
            p.apvts.state.setProperty ("tags", "festival", nullptr);
            const bool saved = p.saveUserPresetAs ("ZZTEST A");
            lib.scan();
            auto find = [&] (const String& n) -> const fge::lib::Entry* { for (auto& e : lib.all()) if (e.name == n) return &e; return nullptr; };
            auto* ea = find ("ZZTEST A");
            const bool userMeta = saved && ea != nullptr && ea->source == fge::lib::SrcUser && ea->style == fge::style::Raw && ea->tags.contains ("FESTIVAL");
            bool acts = ea != nullptr;
            if (acts)
            {
                acts &= lib.setTags (*ea, { "intro", "hard" }, "my notes"); lib.scan(); ea = find ("ZZTEST A");
                acts &= ea != nullptr && ea->tags.contains ("INTRO") && ea->notes == "my notes";
                const File d = lib.duplicate (*ea); lib.scan(); acts &= d.existsAsFile() && find ("ZZTEST A COPY") != nullptr;
                String err; acts &= lib.rename (*find ("ZZTEST A COPY"), "ZZTEST B", &err); lib.scan(); acts &= find ("ZZTEST B") != nullptr && find ("ZZTEST A COPY") == nullptr;
                acts &= ! lib.rename (*find ("ZZTEST B"), "ZZTEST A", &err);           // never over an existing one
                const File ex = File::getSpecialLocation (File::tempDirectory).getChildFile ("ZZTEST EXPORT.4gp");
                acts &= lib.exportTo (*find ("ZZTEST B"), ex) && ex.existsAsFile();
                acts &= lib.import ({ ex }) == 1; lib.scan(); acts &= find ("ZZTEST EXPORT") != nullptr;
                acts &= lib.import ({ ex }) == 1; lib.scan(); acts &= find ("ZZTEST EXPORT 2") != nullptr;   // a free name, nothing overwritten
                const File junk = File::getSpecialLocation (File::tempDirectory).getChildFile ("ZZTEST junk.4gp"); junk.replaceWithText ("<NOPE/>");
                StringArray probs; acts &= lib.import ({ junk }, &probs) == 0 && probs.size() == 1;
                acts &= lib.remove (*find ("ZZTEST B")); lib.scan(); acts &= find ("ZZTEST B") == nullptr;
                acts &= ! lib.remove (lib.all()[0]);                                    // factory presets stay
                ex.deleteFile(); junk.deleteFile();
                // a factory preset duplicated = an editable user preset
                const File fd = lib.duplicate (find ("MATCH - Buzz Saw") != nullptr ? *find ("MATCH - Buzz Saw") : lib.all()[0]); acts &= fd.existsAsFile(); fd.deleteFile();
            }
            // 3: missing samples are found
            {
                auto xml = parseXML (uf.getChildFile ("ZZTEST A.4gp"));
                auto* sm = xml->getChildByName ("SAMPLES") != nullptr ? xml->getChildByName ("SAMPLES") : xml->createNewChildElement ("SAMPLES"); sm->setAttribute ("s1path", "/nowhere/lost_kick.wav"); sm->setAttribute ("s1name", "lost_kick");
                xml->writeTo (uf.getChildFile ("ZZTEST MISSING.4gp"));
            }
            lib.scan();
            auto* em = find ("ZZTEST MISSING");
            const bool missing = em != nullptr && em->missing.contains ("lost_kick.wav") && em->tags.contains ("MISSING SAMPLES");
            // 4: recent + favorites
            pp.setFilter ({}, -1, -1, 0, {});
            int rowRaw = -1; for (int r = 0; r < pp.rows(); ++r) if (pp.entry (r)->name == "MATCH - Buzz Saw") rowRaw = r;
            const bool loaded = rowRaw >= 0 && pp.loadRow (rowRaw) && p.currentPresetName() == "MATCH - Buzz Saw";
            pp.setFilter ({}, -1, -1, 4, {});
            const bool recent = pp.rows() >= 1 && pp.entry (0)->name == "MATCH - Buzz Saw";
            const bool wasFav = ge->canvas.presets().isFavourite ("MATCH - Buzz Saw");
            if (! wasFav) ge->canvas.presets().toggleFavourite ("MATCH - Buzz Saw");
            pp.setFilter ({}, -1, -1, 3, {}); bool fav = false; for (int r = 0; r < pp.rows(); ++r) fav |= pp.entry (r)->name == "MATCH - Buzz Saw";
            if (! wasFav) ge->canvas.presets().toggleFavourite ("MATCH - Buzz Saw");
            // 5: A / B
            auto rawv = [&] (const char* id) { return p.apvts.getRawParameterValue (id)->load(); };
            setP (p, "tail_drive", 0.2f);
            p.abSwitch (1); setP (p, "tail_drive", 0.8f);
            p.abSwitch (0); const bool a1 = std::abs (rawv ("tail_drive") - 0.2f) < 1e-4f;
            p.abSwitch (1); const bool b1 = std::abs (rawv ("tail_drive") - 0.8f) < 1e-4f;
            p.abCopyToOther(); p.abSwitch (0); const bool c1 = std::abs (rawv ("tail_drive") - 0.8f) < 1e-4f;
            // 6: PREVIEW does not load
            const String before = p.currentPresetName();
            pp.setFilter ("early", -1, -1, 1, {});
            pp.previewRow (0);
            for (int i = 0; i < 4000 && pp.previewBusy(); ++i) { juce::detail::dispatchNextMessageOnSystemQueue (true); Thread::sleep (2); }
            const bool preview = p.currentPresetName() == before && p.samples().previewing();
            p.samples().stopPreview();
            check (opened && meta && styleOk && lenOk && searchOk && tagOk && userMeta && acts && missing && loaded && recent && fav && a1 && b1 && c1 && preview,
                   "M15 PRESET BROWSER: metadata + filters (style / length / tag / search), save / tags / duplicate / rename / delete / import / export, missing samples, recent, favorites, A / B, preview",
                   String (opened ? "" : "open! ") + (meta ? "" : "meta! ") + (styleOk ? "" : "style! ") + (lenOk ? "" : "len! ") + (searchOk ? "" : "search! ") + (tagOk ? "" : "tag! ")
                   + (userMeta ? "" : "user! ") + (acts ? "" : "actions! ") + (missing ? "" : "missing! ") + (loaded ? "" : "load! ") + (recent ? "" : "recent! ") + (fav ? "" : "fav! ")
                   + (a1 && b1 && c1 ? "" : "ab! ") + (preview ? "" : "preview!"));
            pp.setFilter ({}, -1, -1, 0, {}); pp.selectRow (1);
            PNGImageFormat png;
            auto img = ge->canvas.createComponentSnapshot (ge->canvas.getLocalBounds());
            FileOutputStream os (outDir.getChildFile ("gui_presets.png"));
            if (os.openedOk()) { os.setPosition (0); os.truncate(); png.writeImageToStream (img, os); }
            cleanup();
            p.setCurrentProgram (0);
            ge->canvas.showPage (0);
        }
        // ANALYSIS page (module 16): reference in, 4GE analysed on the reference's note, overlays, suggestions, APPLY = one undo
        {
            GeProcessor refP; setP (refP, "core_length", 1000.f); setP (refP, "sub_level", refP.apvts.getRawParameterValue ("sub_level")->load() + 6.f);
            const File refFile = outDir.getChildFile ("m16_reference.wav");
            writeWav (refFile, fge::analysis::renderMine (refP.exportSnapshot(), 33, 150.0));
            ge->canvas.showPage (13);
            auto& ap = ge->canvas.analysisPage();
            const bool shown = ap.isVisible() && ge->canvas.navigation().getCurrent() == 13;
            auto wait = [&] { for (int i = 0; i < 6000 && (ap.busy() || ! ap.mineReport().valid); ++i) { juce::detail::dispatchNextMessageOnSystemQueue (true); Thread::sleep (2); } };
            ap.loadReference (refFile);
            for (int i = 0; i < 200; ++i) { juce::detail::dispatchNextMessageOnSystemQueue (true); Thread::sleep (2); }
            wait();
            const bool both = ap.refReport().valid && ap.mineReport().valid && ap.note() == 33 && ! ap.suggestions().empty();
            const float lenBefore = p.apvts.getRawParameterValue ("core_length")->load();
            int acts = 0; for (auto& x : ap.suggestions()) acts += x.changes.empty() ? 0 : 1;
            PNGImageFormat png;
            { auto img = ge->canvas.createComponentSnapshot (ge->canvas.getLocalBounds());
              FileOutputStream os (outDir.getChildFile ("gui_analysis.png")); if (os.openedOk()) { os.setPosition (0); os.truncate(); png.writeImageToStream (img, os); } }
            struct Spy : ValueTree::Listener
            {
                String log;
                void valueTreePropertyChanged (ValueTree& t, const Identifier& id) override { if (log.length() < 400) log << " " << t.getType().toString() << "." << id.toString() << (t.hasProperty ("id") ? "(" + t["id"].toString() + ")" : String()); }
                void valueTreeChildAdded (ValueTree& t, ValueTree& c) override { if (log.length() < 400) log << " +" << t.getType().toString() << "/" << c.getType().toString(); }
                void valueTreeChildRemoved (ValueTree& t, ValueTree& c, int) override { if (log.length() < 400) log << " -" << t.getType().toString() << "/" << c.getType().toString(); }
            } spy;
            p.apvts.state.addListener (&spy);
            const int n = ap.applyAll();
            spy.log << " |";
            const float lenAfter = p.apvts.getRawParameterValue ("core_length")->load();
            std::vector<float> afterApply; for (int i = 0; i < P::count; ++i) afterApply.push_back (p.apvts.getParameter (def (i).id)->getValue());
            const String nameAfterApply = p.undo.getUndoDescription();
            for (int i = 0; i < 100; ++i) { juce::detail::dispatchNextMessageOnSystemQueue (true); Thread::sleep (2); }
            wait();
            p.apvts.state.removeListener (&spy);
            String undoName = p.undo.getUndoDescription() + " / after apply: " + nameAfterApply + " / tree:" + spy.log + " / moved:";
            for (int i = 0; i < P::count; ++i) if (p.apvts.getParameter (def (i).id)->getValue() != afterApply[(size_t) i]) undoName << " " << def (i).id;
            p.undo.undo();
            const bool undone = std::abs (p.apvts.getRawParameterValue ("core_length")->load() - lenBefore) < 0.5f;
            check (shown && both && acts > 0 && n > 0 && lenAfter > lenBefore + 50.f && undone,
                   "M16 GUI: ANALYZE page - reference + 4GE on the same note, overlays, suggestions, APPLY ALL (one undo)",
                   String (shown ? "" : "shown! ") + (both ? "" : "reports! ") + "note " + String (ap.note()) + ", " + String (acts) + " actions, " + String (n) + " changes, length "
                   + String (lenBefore, 0) + " -> " + String (lenAfter, 0) + (undone ? "" : " undo! (" + undoName + ", now " + String (p.apvts.getRawParameterValue ("core_length")->load(), 0) + ")"));
            ap.clearReference(); refFile.deleteFile();
            ge->canvas.showPage (0);
        }
        // module 17: GUI & UX - navigation, top bar, bottom bar on every page, info line, drops, shortcuts, settings, size
        {
            auto& cv = ge->canvas;
            // the navigation: 15 pages, each once, every module number 01..17 has a place, a click shows that page
            const auto order = fge::gui::NavBar::order();
            std::set<int> pages (order.begin(), order.end());
            String mods; for (auto& b : fge::gui::NavBar::blocks()) for (auto& it : b.items) mods << it.modules << " ";
            bool allMods = true; for (int m = 1; m <= 17; ++m) allMods &= mods.contains (String (m).paddedLeft ('0', 2));
            bool clicks = true;
            for (int pg : order)
            {
                auto& nv = cv.navigation();                                     // GUI v2: the block on top, then its page in row 2
                nv.onSelect (nv.pageAt (nv.blockBounds (nv.blockOfPage (pg)).getCentre()));
                nv.onSelect (nv.pageAt (nv.itemBounds (pg).getCentre()));
                clicks &= cv.page() == pg && cv.navigation().getCurrent() == pg;
            }
            // the bottom bar (8 MASTER MACROS + GLOBAL) on every page
            bool bottom = true;
            for (int pg : { 0, 4, 8, 13, 14 })
            {
                cv.showPage (pg);
                for (auto* id : { "macro_impact", "macro_chaos", "core_master", "core_velocity", "core_voice_mode", "core_note_cut" })
                    if (auto* c = cv.findControl (id)) bottom &= c->isShowing() || c->isVisible(); else bottom = false;
            }
            check (order.size() == 16 && pages.size() == 16 && allMods && clicks && bottom,
                   "M17 NAVIGATION: 5 blocks / 16 pages / all 17 modules placed, a click opens the page, MACROS + GLOBAL on every page",
                   String ((int) order.size()) + " pages" + (allMods ? "" : " modules!") + (clicks ? "" : " clicks!") + (bottom ? "" : " bottom!"));
            {   // HELP (owner 2026-11-20): a small "?" opens the help with the TEST BUILD notice, Esc closes it
                cv.openHelp();
                bool ok = cv.helpPanel() != nullptr && cv.helpPanel()->isVisible() && fge::gui::HelpPanel::sections().size() >= 6;
                cv.helpPanel()->keyPressed (KeyPress (KeyPress::escapeKey));
                ok &= ! cv.helpPanel()->isVisible();
                check (ok, "HELP: the ? button opens the help (TEST BUILD notice + 7 sections), Esc closes it");
            }
            {   // ONLY LANE MODE (owner 2026-11-29): the editor opens INIT as an empty lane patch, an old-model preset as a CLASSIC KICK lane
                bool ok = true;
                GeProcessor::autoLaneMode = true;
                GeProcessor q; q.setCurrentProgram (progIdx (q, "EARLY - Classic Boom"));
                q.ensureLaneMode();
                GeProcessor e0; e0.ensureLaneMode();                                                // INIT -> the empty patch
                ok &= e0.apvts.getRawParameterValue ("lanes_on")->load() > 0.5f && e0.apvts.getRawParameterValue ("ln1_type")->load() < 0.5f;
                GeProcessor::autoLaneMode = false;
                ok &= q.apvts.getRawParameterValue ("lanes_on")->load() > 0.5f && (int) std::lround (q.apvts.getRawParameterValue ("ln1_type")->load()) != fge::lanes::Empty;
                check (ok, "ONLY LANE MODE: INIT opens as an empty lane patch, an old preset opens converted to its lanes");
            }
            {   // LANES mode (LANES_REWORK.md): MAIN = the lane patch; ADD shows a track, dragging its block moves START, the switch back = the CONSOLE
                setP (p, "lanes_on", 1.f); p.lanesClear(); cv.showPage (0); cv.setMainView (1);          // (TIMELINE: the blocks to drag)
                auto* lv = cv.lanePatchView();
                bool ok = cv.lanePatchShown() && ! cv.consoleShown() && lv->usedLanes().empty();
                const int k = p.laneAdd (fge::lanes::Hardcore); lv->refresh(); lv->select (k);
                ok &= lv->usedLanes().size() == 1 && lv->selectedLane() == 0;
                const auto blk = lv->laneBlock (0);
                auto ev = [&] (Point<int> pt) { return MouseEvent (Desktop::getInstance().getMainMouseSource(), pt.toFloat(), ModifierKeys(), 0.f, 0.f, 0.f, 0.f, 0.f, lv, lv, Time::getCurrentTime(), blk.getCentre().toFloat(), Time::getCurrentTime(), 1, false); };
                lv->mouseDown (ev (blk.getCentre())); lv->mouseDrag (ev (blk.getCentre() + Point<int> (60, 0))); lv->mouseUp (ev (blk.getCentre() + Point<int> (60, 0)));
                const float st = p.apvts.getRawParameterValue ("ln1_start")->load();
                ok &= st > 5.f;
                const auto blk2 = lv->laneBlock (0);
                lv->mouseDown (ev ({ blk2.getRight() - 1, blk2.getCentreY() })); lv->mouseDrag (ev ({ blk2.getRight() - 41, blk2.getCentreY() })); lv->mouseUp (ev ({ blk2.getRight() - 41, blk2.getCentreY() }));
                const float len = p.apvts.getRawParameterValue ("ln1_length")->load();
                ok &= len < 390.f;
                lv->showAllSettings (true);                                                         // ALL SETTINGS: every hc_* of the lane, stored per lane
                const int nAll = lv->allSettings().count();
                const bool setOther = lv->allSettings().setByTest ("hc_eq_low_db", 4.f) && std::abs (p.laneGet (0, "hc_eq_low_db") - 4.f) < 0.01f;
                const bool setQuick = lv->allSettings().setByTest ("hc_drop", 22.f) && std::abs (p.laneGet (0, "hc_drop") - 22.f) < 0.05f;
                ok &= nAll > 100 && setOther && setQuick;
                lv->showAllSettings (false);
                lv->showTab (1); const int fxRows = lv->fxRowCount();                              // FX / MOD tabs of the lane
                lv->showTab (0);
                ok &= fxRows == 6;
                String winInfo;
                {   // the LANE WINDOW (owner 2026-12-04): closed by default, double-click a lane = open, Esc = closed; NAME + COLOUR per lane (saved,
                    // undoable, DUPLICATE carries them); short knob labels ("RAW CLASSIC SNAP" -> "SNAP")
                    lv->closeLane();
                    const bool closedFirst = ! lv->laneWindowOpen();
                    const auto b = lv->laneBlock (0);
                    lv->mouseDoubleClick (ev (b.getCentre()));
                    const bool opened = lv->laneWindowOpen() && lv->laneWindow().getWidth() > 0;
                    lv->keyPressed (KeyPress (KeyPress::escapeKey));
                    const bool closed = ! lv->laneWindowOpen();
                    lv->renameForTest (0, "MY TAIL");
                    const bool named = fge::lanepatch::name (p.apvts, 0) == "MY TAIL";
                    p.laneSetColour (0, 0xff3cb878u);
                    const bool col = fge::lanepatch::colour (p.apvts, 0) == 0xff3cb878u;
                    p.undoManager()->undo(); const bool colUndo = fge::lanepatch::colour (p.apvts, 0) == 0; p.undoManager()->redo();
                    const int d = p.laneDuplicate (0);
                    const bool dupCol = d >= 0 && fge::lanepatch::colour (p.apvts, d) == 0xff3cb878u;
                    if (d >= 0) p.laneRemove (d);
                    MemoryBlock mb; p.getStateInformation (mb);
                    GeProcessor r2; r2.setStateInformation (mb.getData(), (int) mb.getSize());
                    const bool saved = fge::lanepatch::name (r2.apvts, 0) == "MY TAIL" && fge::lanepatch::colour (r2.apvts, 0) == 0xff3cb878u;
                    const String l1 = fge::lanes::shortName (fge::lanes::idIndex ("rc_snap")), l2 = fge::lanes::shortName (fge::lanes::idIndex ("zg_drive")), l3 = fge::lanes::shortName (fge::lanes::idIndex ("hc_drop"));
                    const bool labels = l1 == "SNAP" && l2 == "DRIVE" && l3 == "PITCH DROP";
                    ok &= closedFirst && opened && closed && named && col && colUndo && dupCol && saved && labels;
                    winInfo = String (", window ") + (closedFirst && opened && closed ? "ok" : "WINDOW!") + (named ? "" : " NAME!") + (col && colUndo ? "" : " COLOUR!") + (dupCol ? "" : " DUP!")
                              + (saved ? "" : " SAVE!") + ", labels " + l1 + " / " + l2 + " / " + l3;
                    lv->refresh();
                    auto img = ge->canvas.createComponentSnapshot (ge->canvas.getLocalBounds());
                    FileOutputStream os (outDir.getChildFile ("gui_lanes_window_closed.png")); if (os.openedOk()) { os.setPosition (0); os.truncate(); PNGImageFormat().writeImageToStream (img, os); }
                }
                {   // a REVERSE BASS lane on MAIN (look at it)
                    const int r = p.laneAdd (fge::lanes::ReverseBass); lv->refresh(); lv->openLane (r);
                    auto img = ge->canvas.createComponentSnapshot (ge->canvas.getLocalBounds());
                    FileOutputStream os (outDir.getChildFile ("gui_lanes_reverse_bass.png")); if (os.openedOk()) { os.setPosition (0); os.truncate(); PNGImageFormat().writeImageToStream (img, os); }
                }
                p.lanesClear(); setP (p, "lanes_on", 0.f); cv.setMainView (0); cv.showPage (0);   // (the later page tests use the classic kick)
                check (ok, "LANES GUI: lane patch on MAIN, drag START / LENGTH, ALL SETTINGS of the engine, FX tab, LANE WINDOW (double-click / Esc), NAME + COLOUR, short labels",
                       "start " + String (st, 1) + " ms, length " + String (len, 1) + " ms, all settings " + String (nAll) + (setOther ? "" : " SET!") + (setQuick ? "" : " QUICK!") + ", FX rows " + String (fxRows) + winInfo);
            }
            // top bar: STYLE strip and LENGTH strip (one click = one undo)
            cv.showPage (0);
            const float len0 = p.apvts.getRawParameterValue ("core_length")->load();
            cv.lengthProfiles().onPick (fge::length::Long);
            const float len1 = p.apvts.getRawParameterValue ("core_length")->load();
            p.undo.undo();
            const float len2 = p.apvts.getRawParameterValue ("core_length")->load();
            auto& ss = dynamic_cast<fge::gui::ChoiceDrop&> (cv.styleSelector());
            ss.onPick (fge::style::Raw);
            const bool styled = p.currentStyle() == fge::style::Raw;
            p.undo.undo(); p.forgetTouched();
            check (std::abs (len1 - 750.f) < 1.f && std::abs (len2 - len0) < 1.f && styled && ss.count() == 7,
                   "M17 TOP BAR: STYLE (7, a drop-down) and LENGTH (a drop-down) apply with one pick (one undo each)", String (len0, 0) + " -> " + String (len1, 0) + " -> " + String (len2, 0));
        {   // LIVE SPECTRUM (owner 2026-11-14): the output tap -> dB per log bin; a full-scale 1 kHz sine peaks at ~0 dB near 1 kHz
            auto tap = std::make_unique<fge::dsp::live::Tap>(); fge::dsp::live::Analyser an; std::vector<float> db;
            std::vector<float> x (2048); double ph = 0.0;
            for (int blk = 0; blk < 4; ++blk) { for (auto& v : x) { v = (float) std::sin (ph); ph += 6.283185307 * 1000.0 / 48000.0; } tap->push (x.data(), nullptr, (int) x.size(), 48000.0); }
            an.compute (*tap, 240, db);
            int pk = 0; for (int k = 1; k < (int) db.size(); ++k) if (db[(size_t) k] > db[(size_t) pk]) pk = k;
            const float hz = 20.f * std::pow (1000.f, (float) pk / 239.f);
            check (hz > 900.f && hz < 1100.f && db[(size_t) pk] > -3.f && db[(size_t) pk] < 1.f && db[10] < -40.f, "LIVE SPECTRUM: the output tap shows a 1 kHz sine at ~0 dB near 1 kHz",
                   String (hz, 0) + " Hz " + String (db[(size_t) pk], 1) + " dB");
        }
        {   // ZAAG ENGINE (owner's tutorial 2026-11-15): a cascade (DIST 1 changes what DIST 3 gets), the lows never on the side,
            // the movements scale with KICK LENGTH, and KICK END = NOTE cuts the engines too
            namespace zg = fge::dsp::zaag;
            const double fs = 176400.0;
            auto run = [&] (zg::Settings st, float lenMs, std::vector<float>* L, std::vector<float>* R, float probeAt, float* shelf, float* sweep)
            {
                auto u = std::make_unique<zg::Unit>(); u->prepare (fs); st.on = true; st.lengthMs = lenMs;
                const int n = (int) (lenMs * 0.001 * fs);
                for (int i = 0; i < n; ++i)
                {
                    float l, r; const float ms = (float) (i * 1000.0 / fs);
                    u->process (st, ms, 49.f, l, r);
                    if (L != nullptr) { L->push_back (l); R->push_back (r); }
                    if (shelf != nullptr && std::abs (ms - probeAt * lenMs) < 0.5f * (float) (1000.0 / fs) * 33.f) { *shelf = u->lastShelf(); *sweep = u->lastSweepHz(); }
                }
            };
            // 1) cascade: DIST 1 off vs on changes the energy above 2 kHz at the output (it went through DIST 2 / 3 / clip)
            auto hiRms = [&] (const std::vector<float>& x)
            {
                fge::dsp::bq::Biquad h1, h2; h1.hp (fs, 2000.0, 0.7071); h2.hp (fs, 2000.0, 0.7071); double q = 0;
                for (float v : x) { const float y = h2.tick (h1.tick (v)); q += (double) y * y; }
                return 10.0 * std::log10 (q / (double) std::max<size_t> (1, x.size()) + 1e-12);
            };
            zg::Settings a; a.d1Db = 0.f; a.d1Mix = 0.f; zg::Settings b; b.d1Db = 24.f;
            std::vector<float> la, ra, lb, rb; run (a, 400.f, &la, &ra, 0, nullptr, nullptr); run (b, 400.f, &lb, &rb, 0, nullptr, nullptr);
            const double dHi = std::abs (hiRms (la) - hiRms (lb));
            check (dHi > 1.0, "ZAAG CASCADE: DIST 1 changes what the later stages make (the highs at the output move)", String (dHi, 1) + " dB");
            // 2) lows mono: everything wide (width, stereo, resonator width, side boost) -> the side below 80 Hz stays ~ -45 dB under the mid
            zg::Settings w; w.width = 2.f; w.stereo = 1.f; w.rsnWidth = 1.f; w.rsnMix = 1.f; w.sideBoost = 12.f; w.sideBoostHz = 800.f; w.hverb = 1.f; w.dirt = 0.3f;
            std::vector<float> lw, rw; run (w, 400.f, &lw, &rw, 0, nullptr, nullptr);
            fge::dsp::bq::Biquad mf[4], sf[4];                                      // (a steep 60 Hz low-pass: the allowed side above the cut must not leak into the measure)
            for (auto* bb : { &mf[0], &mf[1], &mf[2], &mf[3], &sf[0], &sf[1], &sf[2], &sf[3] }) bb->lp (fs, 60.0, 0.7071);
            double qm = 0, qs = 0;
            for (size_t i = 0; i < lw.size(); ++i)
            {
                float mm = 0.5f * (lw[i] + rw[i]), sd = 0.5f * (lw[i] - rw[i]);
                for (int k = 0; k < 4; ++k) { mm = mf[k].tick (mm); sd = sf[k].tick (sd); }
                qm += mm * mm; qs += sd * sd;
            }
            const double sideLow = 10.0 * std::log10 ((qs + 1e-12) / (qm + 1e-12));
            check (sideLow < -40.0, "ZAAG STEREO: the lows stay mono (side under 60 Hz) with every stereo control at max", String (sideLow, 1) + " dB");
            // 3) KICK-LENGTH SYNC: at the same part of the kick the shelf and the sweep are the same at 120 ms and 220 ms
            float sh1 = -1, sw1 = -1, sh2 = -2, sw2 = -2;
            zg::Settings k; k.dropMs = 0.1f;                                     // (the pitch drop is the hit - in ms; out of the way here)
            run (k, 120.f, nullptr, nullptr, 0.5f, &sh1, &sw1); run (k, 220.f, nullptr, nullptr, 0.5f, &sh2, &sw2);
            check (std::abs (sh1 - sh2) < 0.03f && std::abs (sw1 - sw2) < 0.03f * std::max (sw1, 1.f),
                   "ZAAG KICK-LENGTH SYNC: the moving shelf and the resonant sweep scale with KICK LENGTH (120 vs 220 ms)",
                   String (sh1, 2) + " / " + String (sh2, 2) + ", " + String (sw1, 0) + " / " + String (sw2, 0) + " Hz");
            // 4) KICK END = NOTE: a short note cuts PUNCH ZAAG + TAIL ZAAG (the engines, not only the classic voice)
            GeProcessor q;
            fge::style::apply (q, fge::style::Zaag, false);
            q.apvts.getParameter ("core_note_cut")->setValueNotifyingHost (q.apvts.getParameter ("core_note_cut")->convertTo0to1 (1.f));
            auto cut = renderKick (q.frame(), 31, 44100.0, 0.6, -1, 1.f, &q.shapes(), 0.0, 0.1, nullptr, &q.oscData(), &q.distData(), nullptr, &q.modAudioCopy());
            float after = 0.f, before = 0.f;
            for (int i = 0; i < cut.getNumSamples(); ++i)
            {
                const float v = std::abs (cut.getSample (0, i)), t = (float) i / 44100.f;
                if (t > 0.13f && t < 0.3f) after = std::max (after, v);
                if (t > 0.03f && t < 0.09f) before = std::max (before, v);
            }
            check (before > 0.1f && after < 0.02f, "KICK END = NOTE: a 100 ms note cuts the ZAAG engines (punch + tail) right after the note",
                   String (before, 2) + " -> " + String (after, 3));
        }
        {   // THE FRONT (owner 2026-11-16): TOK = 6 separate generators on a FIXED pitch, SUB PUNCH gone before the SUB, CLICK never through ZAAG
            namespace fr = fge::dsp::front;
            const double fs = 176400.0;
            auto tokRender = [&] (int type) { auto u = std::make_unique<fr::TokUnit>(); u->prepare (fs); fr::TokSettings t; t.on = true; t.gain = 1.f; t.type = type;
                                              std::vector<float> x; for (int i = 0; i < (int) (0.06 * fs); ++i) x.push_back (u->process (t, (float) (i * 1000.0 / fs), 49.f)); return x; };
            float minDiff = 1e9f;
            for (int a2 = 0; a2 < 6; ++a2) for (int b2 = a2 + 1; b2 < 6; ++b2)
            {
                const auto xa = tokRender (a2), xb = tokRender (b2); double d = 0, e = 0;
                for (size_t i = 0; i < xa.size(); ++i) { d += (xa[i] - xb[i]) * (xa[i] - xb[i]); e += xa[i] * xa[i] + xb[i] * xb[i]; }
                minDiff = std::min (minDiff, (float) (d / (e + 1e-12)));
            }
            check (minDiff > 0.05f, "FRONT TOK: the 6 TOK TYPES are 6 different sources (no two alike)", String (minDiff, 2));
            auto front = [&] (int note, bool tok, float mode = 0.f)
            {
                GeProcessor q;
                for (auto* id : { "mix_body_mute", "mix_tail_mute", "mix_sub_mute" }) setP (q, id, 1.f);
                setP (q, "punch_level", -60.f);
                setP (q, tok ? "tk_level" : "spk_level", 0.f); setP (q, tok ? "tk_mode" : "spk_mode", 1.f); setP (q, "tk_pitch_mode", mode);
                return renderKick (q.frame(), note, 44100.0, 0.3, -1, 1.f, &q.shapes(), 0.0, -1.0, nullptr, &q.oscData(), &q.distData(), nullptr, &q.modAudioCopy());
            };
            const auto t31 = front (31, true), t36 = front (36, true);
            double d = 0, e = 0;
            for (int i = 0; i < t31.getNumSamples(); ++i) { const float u = t31.getSample (0, i), v = t36.getSample (0, i); d += (u - v) * (u - v); e += u * u; }
            const auto r31 = front (31, true, 2.f), r36 = front (36, true, 2.f);
            double dr = 0, er = 0;
            for (int i = 0; i < r31.getNumSamples(); ++i) { const float u = r31.getSample (0, i), v = r36.getSample (0, i); dr += (u - v) * (u - v); er += u * u; }
            check (er > 1e-3 && dr / er > 0.3, "FRONT TOK PITCH MODE: RELATIVE follows the played note (G1 vs C2 differ)", String (dr / (er + 1e-12), 2));
            check (e > 1e-3 && d / e < 0.01, "FRONT TOK: a FIXED pitch - the same tok on G1 and C2 (it never follows the MIDI note)", String (10.0 * std::log10 (d / (e + 1e-12) + 1e-12), 1) + " dB diff");
            // SUB PUNCH (default 10 ms + 50 ms): after 60 ms it is gone, >= 30 dB under its peak
            const auto sp = front (31, false); float pk = 0.f, late = 0.f;
            for (int i = 0; i < sp.getNumSamples(); ++i) { const float v = std::abs (sp.getSample (0, i)), t = (float) i / 44.1f; if (t < 55.f) pk = std::max (pk, v); else if (t > 62.f) late = std::max (late, v); }
            check (pk > 0.05f && late < pk * 0.03f, "FRONT SUB PUNCH: a short low hit, gone after its length (before the SUB takes over)", String (pk, 2) + " -> " + String (late, 4));
            // CLICK never through ZAAG: with TAIL ZAAG + ZAAG SEND 100 %, ZAAG's drive changes the kick but not the click (render click - no-click)
            auto zclick = [&] (float zd, bool click)
            {
                GeProcessor q;
                for (auto* id : { "mix_body_mute", "mix_sub_mute" }) setP (q, id, 1.f);
                setP (q, "tail_engine", 2.f); setP (q, "zg_send", 1.f); setP (q, "zg_drive", zd); setP (q, "clk_level", 0.f); setP (q, "clk_mode", click ? 1.f : 2.f);
                return renderKick (q.frame(), 31, 44100.0, 0.05, -1, 1.f, &q.shapes(), 0.0, -1.0, nullptr, &q.oscData(), &q.distData(), nullptr, &q.modAudioCopy());
            };
            const auto c1 = zclick (0.f, true), n1 = zclick (0.f, false), c2 = zclick (24.f, true), n2 = zclick (24.f, false);
            double dc = 0, ec = 0, dk = 0;
            for (int i = 0; i < (int) (0.012 * 44100); ++i)
            {
                const float k1 = c1.getSample (0, i) - n1.getSample (0, i), k2 = c2.getSample (0, i) - n2.getSample (0, i);
                dc += (k1 - k2) * (k1 - k2); ec += k1 * k1; dk += (n1.getSample (0, i) - n2.getSample (0, i)) * (n1.getSample (0, i) - n2.getSample (0, i));
            }
            check (ec > 1e-4 && dc < 0.1 * ec && dk > dc, "FRONT CLICK: the click goes to the punch bus, never through the ZAAG cascade (ZAAG drive moves the kick, not the click)",
                   "click change " + String (10.0 * std::log10 (dc / (ec + 1e-12) + 1e-12), 1) + " dB, kick change " + String (dk, 4));
        }
        {   // TAIL TYPE RAW (owner 2026-11-16, TAIL_RAW_EXP.md 8: the acceptance tests for RAW)
            namespace rw = fge::dsp::raw;
            auto run = [&] (rw::Settings st, double fs, float noteHz, float lenMs, std::vector<float>& L, std::vector<float>& R)
            {
                auto u = std::make_unique<rw::Unit>(); u->prepare (fs); st.on = true; st.lengthMs = lenMs;
                L.clear(); R.clear();
                for (int i = 0; i < (int) (lenMs * 0.001 * fs); ++i) { float l, r; u->process (st, (float) (i * 1000.0 / fs), noteHz, l, r); L.push_back (l); R.push_back (r); }
            };
            auto bands = [&] (const std::vector<float>& x, double fs, float from, float to)        // 8 log bands 300 Hz - 8 kHz over a window, normalised
            {
                std::vector<double> e (8, 0.0); fge::dsp::bq::Biquad f[8];
                for (int k = 0; k < 8; ++k) f[k].bp (fs, 300.0 * std::pow (8000.0 / 300.0, (k + 0.5) / 8.0), 2.0);
                for (int i = (int) (from * 0.001 * fs); i < std::min ((int) x.size(), (int) (to * 0.001 * fs)); ++i)
                    for (int k = 0; k < 8; ++k) { const float y = f[k].tick (x[(size_t) i]); e[(size_t) k] += y * y; }
                double t = 0; for (auto v : e) t += v; for (auto& v : e) v = 10.0 * std::log10 (v / (t + 1e-12) + 1e-12);
                return e;
            };
            auto dist = [] (const std::vector<double>& a, const std::vector<double>& b) { double d = 0; for (size_t k = 0; k < a.size(); ++k) d = std::max (d, std::abs (a[k] - b[k])); return d; };
            const double fs = 176400.0; rw::Settings d;
            std::vector<float> L1, R1, L2, R2;
            // 1: the character across MIDI notes (G1 vs C2): the spectral shape of the growl stays (max band difference)
            run (d, fs, 49.f, 400.f, L1, R1); run (d, fs, 65.4f, 400.f, L2, R2);
            const double dNote = dist (bands (L1, fs, 100, 300), bands (L2, fs, 100, 300));
            check (dNote < 6.0, "RAW 1: keeps its character across MIDI notes (G1 vs C2, the band shape 300 Hz - 8 kHz)", String (dNote, 1) + " dB max band difference");
            // 2: the growl across kick lengths (SYNC): the same part of the tail has the same shape at 300 and 600 ms
            run (d, fs, 49.f, 300.f, L1, R1); run (d, fs, 49.f, 600.f, L2, R2);
            const double dLen = dist (bands (L1, fs, 0.4f * 300, 0.6f * 300), bands (L2, fs, 0.4f * 600, 0.6f * 600));
            check (dLen < 4.0, "RAW 2: keeps its growl across kick lengths (300 vs 600 ms, SYNC: the same part of the tail)", String (dLen, 1) + " dB");
            // 5: no clicks: the biggest sample step after the start stays small (smooth movement at 176 kHz)
            // (a hard-driven tail has a sharp edge every cycle by design; a CLICK = high-frequency energy the MOVEMENT adds on top: the moving
            //  sweep + CHAOS vs the same tail with the sweep parked, per 1 ms window above 16 kHz)
            auto hfWin = [&] (const std::vector<float>& x)
            {
                std::vector<double> v; fge::dsp::bq::Biquad h1, h2; h1.hp (fs, 16000.0, 0.7071); h2.hp (fs, 16000.0, 0.7071); const int W = (int) (0.001 * fs); double q = 0; int n = 0;
                for (size_t i = 0; i < x.size(); ++i) { const float y = h2.tick (h1.tick (x[i])); q += y * y; if (++n == W) { v.push_back (q / W); q = 0; n = 0; } }
                return v;
            };
            rw::Settings mv; mv.mMove = 1.f; mv.fltShape = 2; mv.mChaos = 0.9f; rw::Settings parked = mv; parked.mMove = 0.f; parked.mChaos = 0.5f;
            run (mv, fs, 49.f, 400.f, L1, R1); run (parked, fs, 49.f, 400.f, L2, R2);
            const auto a1 = hfWin (L1), a2 = hfWin (L2); double t1 = 0, t2 = 0;
            for (size_t i = 6; i + 6 < std::min (a1.size(), a2.size()); ++i) { t1 += a1[i]; t2 += a2[i]; }
            const double spike = 10.0 * std::log10 ((t1 + 1e-15) / (t2 + 1e-15));
            check (spike < 6.0, "RAW 5: the movement (sweep + CHAOS) adds no clicks (energy above 16 kHz vs the same tail with the sweep parked)", String (spike, 1) + " dB");
            // 6: stereo never touches the mono low end (width max): the side under 60 Hz stays far under the mid
            rw::Settings w; w.width = 1.f; w.mWidth = 1.f; w.verb = 0.5f; w.mSpace = 1.f;
            run (w, fs, 49.f, 400.f, L1, R1);
            fge::dsp::bq::Biquad mf[4], sf[4]; for (int k = 0; k < 4; ++k) { mf[k].lp (fs, 60.0, 0.7071); sf[k].lp (fs, 60.0, 0.7071); }
            double qm = 0, qs = 0;
            for (size_t i = 0; i < L1.size(); ++i) { float mm = 0.5f * (L1[i] + R1[i]), sd = 0.5f * (L1[i] - R1[i]); for (int k = 0; k < 4; ++k) { mm = mf[k].tick (mm); sd = sf[k].tick (sd); } qm += mm * mm; qs += sd * sd; }
            const double sideLow = 10.0 * std::log10 ((qs + 1e-12) / (qm + 1e-12));
            check (sideLow < -40.0, "RAW 6: the stereo / reverb never widen the lows (side under 60 Hz, width + space max)", String (sideLow, 1) + " dB");
            // 7: other sample rates: 44.1 and 48 kHz (x4) give the same tail shape
            run (d, 176400.0, 49.f, 400.f, L1, R1); run (d, 192000.0, 49.f, 400.f, L2, R2);
            const double dSr = dist (bands (L1, 176400.0, 50, 350), bands (L2, 192000.0, 50, 350));
            check (dSr < 2.0, "RAW 7: works the same at 44.1 / 48 kHz (x4 oversampled)", String (dSr, 2) + " dB");
            // 8: the same MIDI + preset = the same render (CHAOS at max is deterministic)
            rw::Settings c; c.mChaos = 1.f; c.noise = 0; run (c, fs, 49.f, 300.f, L1, R1); run (c, fs, 49.f, 300.f, L2, R2);
            check (L1 == L2 && R1 == R2, "RAW 8: identical MIDI + preset = an identical render (CHAOS + noise deterministic)", "");
            // the sweep moves: DOWN vs UP end in different places
            auto u1 = std::make_unique<rw::Unit>(), u2 = std::make_unique<rw::Unit>(); u1->prepare (fs); u2->prepare (fs);
            rw::Settings dn, up; dn.on = up.on = true; up.fltShape = 1; float l, r;
            for (int i = 0; i < (int) (0.35 * fs); ++i) { u1->process (dn, (float) (i * 1000.0 / fs), 49.f, l, r); u2->process (up, (float) (i * 1000.0 / fs), 49.f, l, r); }
            check (u1->lastSweepHz() < 0.5f * u2->lastSweepHz(), "RAW SWEEP: the band-pass moves (DOWN ends low, UP ends high)", String (u1->lastSweepHz(), 0) + " / " + String (u2->lastSweepHz(), 0) + " Hz");
        }
        {   // TAIL TYPE EXPERIMENTAL (owner 2026-11-16, TAIL_RAW_EXP.md 8: the acceptance tests for EXPERIMENTAL)
            namespace ex = fge::dsp::exper;
            const double fs = 176400.0;
            auto run = [&] (ex::Settings st, double rate, float lenMs, std::vector<float>& L, std::vector<float>& R, int note = 31)
            {
                auto u = std::make_unique<ex::Unit>(); u->prepare (rate); st.on = true; st.lengthMs = lenMs; u->resetFor (st); u->seedFor (note, st.fixedSeed, 1);
                L.clear(); R.clear(); const float hz = 440.f * std::exp2 ((note - 69) / 12.f);
                for (int i = 0; i < (int) (lenMs * 0.001 * rate); ++i) { float l, r; u->process (st, (float) (i * 1000.0 / rate), hz, l, r); L.push_back (l); R.push_back (r); }
            };
            auto clean = [] { ex::Settings s; for (auto& q : s.slot) q.type = ex::Off; s.osc = 2; s.pitchMs = 20.f; s.sub = 0.f; s.drive = 0.f; return s; };
            // 3: an inharmonic, metallic tail: a FREQ SHIFTER moves the partials off the harmonic grid of the note
            auto harmonicShare = [&] (const std::vector<float>& x, double rate, float f0)
            {
                const int a0 = (int) (0.15 * rate), n = (int) (0.2 * rate); double on = 0, all = 0;
                for (int k = 1; k * f0 < 4000.f; ++k) {}
                for (float f = 150.f; f < 4000.f; f += 2.f)
                {
                    double re = 0, im = 0; for (int i = 0; i < n; i += 4) { const double w = 0.5 - 0.5 * std::cos (6.283185307 * i / n), ph = 6.283185307 * f * i / rate; re += x[(size_t) (a0 + i)] * w * std::cos (ph); im += x[(size_t) (a0 + i)] * w * std::sin (ph); }
                    const double e = re * re + im * im; all += e;
                    const float h = f / f0; if (std::abs (h - std::round (h)) * f0 < 6.f) on += e;
                }
                return on / (all + 1e-15);
            };
            std::vector<float> L1, R1, L2, R2;
            auto s0 = clean(); run (s0, fs, 400.f, L1, R1);
            auto s3 = clean(); s3.slot[0] = { ex::FreqShift, 1.f, 0.8f, 0.5f, ex::MNone, 0.f }; run (s3, fs, 400.f, L2, R2);
            const double hPlain = harmonicShare (L1, fs, 49.f), hShift = harmonicShare (L2, fs, 49.f);
            check (hPlain > 0.6 && hShift < 0.45, "EXP 3: makes an inharmonic, metallic tail (FREQ SHIFTER: energy off the harmonic grid of the note)",
                   String (hPlain, 2) + " -> " + String (hShift, 2) + " on the harmonics");
            // 4: the processor order changes the sound (FREQ SHIFTER -> WAVESHAPER vs WAVESHAPER -> FREQ SHIFTER)
            auto sa = clean(); sa.slot[0] = { ex::FreqShift, 1.f, 0.75f, 0.5f, ex::MNone, 0.f }; sa.slot[1] = { ex::Waveshaper, 1.f, 0.8f, 0.3f, ex::MNone, 0.f };
            auto sb = sa; std::swap (sb.slot[0], sb.slot[1]);
            run (sa, fs, 300.f, L1, R1); run (sb, fs, 300.f, L2, R2);
            double dd = 0, ee = 0; for (size_t i = 0; i < L1.size(); ++i) { dd += (L1[i] - L2[i]) * (L1[i] - L2[i]); ee += L1[i] * L1[i]; }
            check (dd / (ee + 1e-12) > 0.1, "EXP 4: the order of the processors really changes the sound (shifter -> shaper vs shaper -> shifter)", String (dd / (ee + 1e-12), 2));
            // 5: modulation makes no clicks: an LFO on a PHASER amount vs the same phaser parked (energy above 16 kHz)
            auto hfE = [&] (const std::vector<float>& x) { fge::dsp::bq::Biquad h1, h2; h1.hp (fs, 16000.0, 0.7071); h2.hp (fs, 16000.0, 0.7071); double q = 0;
                                                           for (size_t i = (size_t) (0.006 * fs); i + (size_t) (0.006 * fs) < x.size(); ++i) { const float y = h2.tick (h1.tick (x[i])); q += y * y; } return q; };
            auto sm = clean(); sm.slot[0] = { ex::Phaser, 1.f, 0.5f, 0.5f, ex::MLfo1, 1.f }; sm.mMove = 1.f; auto sp = sm; sp.slot[0].modSrc = ex::MNone;
            run (sm, fs, 400.f, L1, R1); run (sp, fs, 400.f, L2, R2);
            const double clk = 10.0 * std::log10 ((hfE (L1) + 1e-15) / (hfE (L2) + 1e-15));
            check (clk < 6.0, "EXP 5: the modulation makes no clicks (LFO on a phaser vs parked, energy above 16 kHz)", String (clk, 1) + " dB");
            // 6: the stereo FX never take the lows: everything wide, the side under 60 Hz stays far under the mid
            auto sw = clean(); sw.width = 1.f; sw.mWidth = 1.f; sw.mSpace = 1.f; sw.slot[0] = { ex::FreqShift, 1.f, 0.7f, 0.5f, ex::MNone, 0.f }; sw.slot[1] = { ex::Phaser, 1.f, 0.8f, 0.5f, ex::MLfo1, 1.f };
            run (sw, fs, 400.f, L1, R1);
            fge::dsp::bq::Biquad mf[4], sf[4]; for (int k = 0; k < 4; ++k) { mf[k].lp (fs, 60.0, 0.7071); sf[k].lp (fs, 60.0, 0.7071); }
            double qm = 0, qs = 0;
            for (size_t i = 0; i < L1.size(); ++i) { float mm = 0.5f * (L1[i] + R1[i]), sd = 0.5f * (L1[i] - R1[i]); for (int k = 0; k < 4; ++k) { mm = mf[k].tick (mm); sd = sf[k].tick (sd); } qm += mm * mm; qs += sd * sd; }
            const double sideLow = 10.0 * std::log10 ((qs + 1e-12) / (qm + 1e-12));
            check (sideLow < -40.0, "EXP 6: stereo FX never destroy the mono low end (side under 60 Hz with shifter + phaser + width max)", String (sideLow, 1) + " dB");
            // 7: other sample rates (44.1 / 48 kHz x4): the same level within 1.5 dB with the default chain
            ex::Settings d7; run (d7, 176400.0, 300.f, L1, R1); run (d7, 192000.0, 300.f, L2, R2);
            auto rmsDb = [] (const std::vector<float>& x) { double q = 0; for (float v : x) q += v * v; return 10.0 * std::log10 (q / (double) std::max<size_t> (1, x.size()) + 1e-15); };
            const double dSr = std::abs (rmsDb (L1) - rmsDb (L2));
            check (dSr < 1.5, "EXP 7: works the same at 44.1 / 48 kHz (x4 oversampled)", String (dSr, 2) + " dB");
            // 8: FIXED SEED: RANDOM modulation + noise render identically every time
            auto s8 = clean(); s8.noise = 0; s8.noiseLevel = 0.3f; s8.slot[0] = { ex::FreqShift, 1.f, 0.5f, 0.5f, ex::MRandom, 1.f }; s8.mChaos = 1.f; s8.fixedSeed = true;
            run (s8, fs, 300.f, L1, R1); run (s8, fs, 300.f, L2, R2);
            check (L1 == L2 && R1 == R2, "EXP 8: identical MIDI + preset = an identical render (RANDOM + noise with FIXED SEED)", "");
        }
        {   // OVERLAPPING NOTES (owner 2026-11-16 "the tail sometimes vanishes by itself"): the previous kick's note-off arriving AFTER the
            // next note-on (same key, overlapping notes in FL) must not end the new kick - with KICK END = NOTE the new kick plays to its own note-off
            GeProcessor p; setP (p, "core_note_cut", 1.f); setP (p, "core_length", 600.f);
            const int sr = 44100, k2 = (int) (0.2 * sr), off1 = (int) (0.23 * sr), off2 = (int) (0.55 * sr);
            auto out = hitProc (p, { { 0, MidiMessage::noteOn (1, 31, 1.f) }, { k2, MidiMessage::noteOn (1, 31, 1.f) }, { off1, MidiMessage::noteOff (1, 31) },
                                     { off2, MidiMessage::noteOff (1, 31) } }, 0.8);
            auto rmsAt = [&] (double t0, double t1) { double q = 0; int n = 0; for (int i = (int) (t0 * sr); i < (int) (t1 * sr); ++i, ++n) q += out.getSample (0, i) * out.getSample (0, i); return std::sqrt (q / std::max (1, n)); };
            const double during = rmsAt (0.30, 0.50), after = rmsAt (0.60, 0.75);
            check (during > 0.02 && after < 0.25 * during, "NOTE-OFF: an older note's late note-off never ends the new kick (overlapping notes); its own note-off still does",
                   String (during, 3) + " -> " + String (after, 4));
        }
        {   // THE FRONT + STYLE (owner 2026-11-16): a style gives the layers a PROFILE (AUTO on + character); a forced ON / OFF stays the user's
            GeProcessor q;
            auto rv = [&] (const char* id) { return q.apvts.getRawParameterValue (id)->load(); };
            fge::style::apply (q, fge::style::Early, false);
            const bool early = rv ("tk_auto") < 0.5f && rv ("clk_auto") < 0.5f && rv ("spk_auto") > 0.5f && (int) rv ("tk_type") == 0;   // (EARLY: the CLASSIC punch is the tok + no global click, fit 2026-11-16)
            fge::style::apply (q, fge::style::Experimental, false);
            const bool exp = rv ("tk_auto") < 0.5f;
            setP (q, "tk_mode", 2.f); setP (q, "tk_type", 5.f);
            fge::style::apply (q, fge::style::Raw, false);
            const bool kept = (int) rv ("tk_mode") == 2 && (int) rv ("tk_type") == 5 && rv ("clk_auto") > 0.5f && (int) rv ("clk_type") == 5;
            check (early && exp && kept, "FRONT STYLES: MODERN / RAW switch TOK + CLICK + SUB PUNCH on in AUTO (EARLY: SUB PUNCH only - the CLASSIC punch is its tok + click) with their profile, EXPERIMENTAL leaves it to the preset, a forced ON / OFF layer keeps its settings",
                   String (early ? "early ok " : "early bad ") + (exp ? "exp ok " : "exp bad ") + (kept ? "kept" : "overwritten"));
        }
        {   // PAGE RANDOMIZE (owner 2026-11-14): a dice per page / tab with the one RND POWER; the style switches stay; DIST may add a stage; one undo step
            GeProcessor q; fge::pagernd::setStrength (q, 1.f);
            auto raw = [] (GeProcessor& pp, const char* id) { return pp.apvts.getRawParameterValue (id)->load(); };
            const float d0 = raw (q, "pt_drive1"), c0 = raw (q, "pt_rev_cut");
            fge::pagernd::randomizeIds (q, { "pt_drive1", "pt_rev_cut", "tail_engine", "punch_mode" }, "test");
            const bool moved = (raw (q, "pt_drive1") != d0 || raw (q, "pt_rev_cut") != c0) && (int) raw (q, "tail_engine") == 0 && (int) raw (q, "punch_mode") == 0;
            auto count = [&] { int n = 0; for (int k = 0; k < 16; ++k) { const String pre = "dist" + String (k + 1) + "_";
                               if (raw (q, (pre + "on").toRawUTF8()) > 0.5f && (int) raw (q, (pre + "location").toRawUTF8()) == fge::dsp::dist::LocTail) ++n; } return n; };
            const int n0 = count();
            fge::pagernd::randomizeDist (q, fge::dsp::dist::LocTail);
            const int n1 = count();
            q.undo.undo();
            const int n2 = count();
            check (moved && n1 == n0 + 1 && n2 == n0, "PAGE RANDOMIZE: moves the tab's knobs, never the engine / mode switches; the DIST dice adds a random stage; one undo step",
                   String (n0) + " -> " + String (n1) + " -> " + String (n2) + (moved ? "" : " not moved / switch flipped!"));
        }
            // the INFO LINE: name, value, range, default, what it does; a page line when nothing is under the mouse
            const String inf = cv.infoFor (cv.findControl ("pe_time")), infT = cv.infoFor (cv.findControl ("core_phase_reset"));
            check (inf.contains ("=") && inf.contains ("default") && inf.contains ("..") && inf.contains (fge::tooltip (P::peTime).substring (0, 20))
                   && infT.containsIgnoreCase ("PHASE RESET") && infT.contains ("default"),
                   "M17 INFO LINE: what is under the mouse (name = value | range, default | modulation / yours - what it does)", inf + "  //  " + infT);
            // navigation dots: an oscillator switched on lights OSCILLATORS
            const bool dot0 = cv.pageActive (2);
            setP (p, "osc1_on", 1.f); const bool dot1 = cv.pageActive (2); setP (p, "osc1_on", 0.f);
            // shortcuts: Ctrl + right = the next page of the navigation, Ctrl + Z = undo
            cv.showPage (0);
            cv.keyPressed (KeyPress (KeyPress::rightKey, ModifierKeys::commandModifier, 0));
            const bool next = cv.page() == order[1];
            cv.keyPressed (KeyPress (KeyPress::leftKey, ModifierKeys::commandModifier, 0));
            const bool back = cv.page() == order[0];
            p.undo.beginNewTransaction ("t"); p.setParamInUndoStep ("core_master", -6.f);
            cv.keyPressed (KeyPress ('Z', ModifierKeys::commandModifier, 0));
            const bool undone = std::abs (p.apvts.getRawParameterValue ("core_master")->load() - 0.f) < 0.01f;
            check (! dot0 && dot1 && next && back && undone, "M17 navigation dots (a module that changes the sound) + Ctrl+left / right + Ctrl+Z",
                   String (dot0 ? "dot0! " : "") + (dot1 ? "" : "dot1! ") + (next ? "" : "next! ") + (back ? "" : "back! ") + (undone ? "" : "undo!"));
            // a file dropped anywhere: WAV -> the next free SAMPLES slot / the ANALYZE reference, .4gp -> load the preset
            {
                const File wavF = outDir.getChildFile ("m17_drop.wav"), preF = outDir.getChildFile ("m17_drop.4gp");
                writeWav (wavF, fge::analysis::renderMine (p.exportSnapshot(), 31, 150.0));
                cv.dropFile (wavF, 1);
                for (int i = 0; i < 2000 && p.sampleInfo (0).status != fge::smp::SReady; ++i) { juce::detail::dispatchNextMessageOnSystemQueue (true); Thread::sleep (2); }
                const bool smp = p.sampleInfo (0).status == fge::smp::SReady && cv.page() == 9;
                p.clearSample (0);
                cv.dropFile (wavF, 2);
                for (int i = 0; i < 3000 && (cv.analysisPage().busy() || ! cv.analysisPage().refReport().valid); ++i) { juce::detail::dispatchNextMessageOnSystemQueue (true); Thread::sleep (2); }
                const bool ref = cv.page() == 13 && cv.analysisPage().refReport().valid;
                cv.analysisPage().clearReference();
                setP (p, "core_master", -4.5f);
                { std::unique_ptr<XmlElement> x (p.apvts.copyState().createXml()); x->writeTo (preF); }
                setP (p, "core_master", 0.f);
                cv.dropFile (preF, 3);
                const bool pre = std::abs (p.apvts.getRawParameterValue ("core_master")->load() + 4.5f) < 0.01f;
                setP (p, "core_master", 0.f);
                wavF.deleteFile(); preF.deleteFile();
                check (smp && ref && pre && cv.isInterestedInFileDrag ({ wavF.getFullPathName() }) && ! cv.isInterestedInFileDrag ({ "x.txt" }),
                       "M17 DROP a file anywhere: WAV -> next free SAMPLES slot or the ANALYZE reference, .4gp -> the preset",
                       String (smp ? "" : "sample! ") + (ref ? "" : "reference! ") + (pre ? "" : "preset!"));
            }
            // SETTINGS: saved to its own file (not the project), FIT picks a size for the screen, the editor follows
            {
                const File sf = fge::ui::Settings::defaultFile(); const String keep = sf.existsAsFile() ? sf.loadFileAsString() : String();
                fge::ui::Settings a; a.scale = 1.25f; a.tooltips = false; a.infoLine = false; a.startPage = 6; a.lastPage = 9;
                const File tmp = outDir.getChildFile ("m17.settings"); a.save (tmp);
                const auto b = fge::ui::Settings::load (tmp); tmp.deleteFile();
                const bool io = std::abs (b.scale - 1.25f) < 1e-4f && ! b.tooltips && ! b.infoLine && b.startPage == 6 && b.lastPage == 9;
                fge::ui::Settings fit;
                const float big = fit.resolve ({ 0, 0, 2560, 1400 }, GeCanvas::W, GeCanvas::H), hd = fit.resolve ({ 0, 0, 1920, 1040 }, GeCanvas::W, GeCanvas::H),
                            small = fit.resolve ({ 0, 0, 1366, 728 }, GeCanvas::W, GeCanvas::H);
                cv.showPage (14);
                cv.settingsPage().sizeStrip().onPick (4);                      // 100 %
                const bool sized = ed->getWidth() == GeCanvas::W && ed->getHeight() == GeCanvas::H;
                cv.settingsPage().sizeStrip().onPick (2);                      // 80 %
                const bool sized80 = std::abs (ed->getWidth() - GeCanvas::W * 0.8f) < 2.f;
                PNGImageFormat png; auto img = cv.createComponentSnapshot (cv.getLocalBounds());
                FileOutputStream os (outDir.getChildFile ("gui_settings.png")); if (os.openedOk()) { os.setPosition (0); os.truncate(); png.writeImageToStream (img, os); }
                if (keep.isNotEmpty()) sf.replaceWithText (keep); else sf.deleteFile();
                cv.uiSettings() = fge::ui::Settings::load();
                ed->setSize (GeCanvas::W, GeCanvas::H);
                check (io && big == 1.f && hd == 0.9f && small >= 0.6f && small <= 0.7f && sized && sized80,
                       "M17 SETTINGS: interface file round trip, FIT per screen (2560 / 1920 / 1366), SIZE resizes the window",
                       "fit " + String (big, 2) + " / " + String (hd, 2) + " / " + String (small, 2) + (sized ? "" : " size100!") + (sized80 ? "" : " size80!"));
            }
            {
                cv.showPage (0);
                cv.selectPart (0);
                const float s0 = p.apvts.getRawParameterValue ("punch_pitch")->load();
                cv.tokNoteBox().setSelectedId (67 + 1, sendNotificationSync);           // G4
                const float s1 = p.apvts.getRawParameterValue ("punch_pitch")->load();
                p.undo.undo();
                const float s2 = p.apvts.getRawParameterValue ("punch_pitch")->load();
                check (std::abs (s1 - 392.f) < 0.5f && std::abs (s2 - s0) < 0.5f && cv.tokNoteBox().isVisible() && cv.findControl ("punch_note_mode") != nullptr && cv.findControl ("pe_start_mode") != nullptr,
                       "TOK GUI: TOK NOTE sets the PUNCH / TOK note (one undo), FIXED / FOLLOW MIDI in the PUNCH, START mode in the pitch engine",
                       String (s0, 0) + " -> " + String (s1, 1) + " -> " + String (s2, 0));
            }
            cv.showPage (0);
        }
        auto wav = ge->canvas.waveView().writeWav (outDir);
        check (wav.existsAsFile() && wav.getSize() > 20000, "EXPORT: the waveform writes the kick as a WAV (drag into FL)", wav.getFileName());
        {   // the KICK NOTE (owner 2026-12-01): the box sets the processor's note, the drag WAV renders on it and is named after it, the project keeps it
            auto& wv = ge->canvas.waveView();
            wv.noteBox().setSelectedId (36 + 1, sendNotificationSync);                   // C2 (65.4 Hz)
            wv.update (p.frame(), p.auditionNote);
            for (int i = 0; i < 300; ++i) { juce::detail::dispatchNextMessageOnSystemQueue (true); Thread::sleep (10); if (wv.writeWav (outDir).getFileName().contains ("C2")) break; }
            const auto w2 = wv.writeWav (outDir);
            MemoryBlock mb; p.getStateInformation (mb);
            GeProcessor q; q.setStateInformation (mb.getData(), (int) mb.getSize());
            const bool ok = p.auditionNote.load() == 36 && w2.getFileName() == "4GE Kick C2.wav" && w2.getSize() > 20000 && q.auditionNote.load() == 36;
            check (ok, "EXPORT: KICK NOTE - the note box sets the note, the drag WAV plays and is named on it, the project keeps it",
                   w2.getFileName() + " / " + String (p.auditionNote.load()) + " / restored " + String (q.auditionNote.load()));
            wv.noteBox().setSelectedId (31 + 1, sendNotificationSync);
        }
    }
    printf ("%s\n", ok ? "ALL OK" : "SOMETHING FAILED");
    return ok ? 0 : 1;
}

int main (int argc, char** argv)                                              // (small: the test body's frame is bigger than a default stack)
{
    GeProcessor::defaultKeyShift.store (0);                                    // the tests' MIDI notes are SOUND notes (31 = G1 49 Hz); KEYBOARD SHIFT is tested on its own
   #if JUCE_LINUX
    {   // (the processor is ~1.6 MB and many tests hold several on the stack: run with a 1 GB stack - re-exec once with the raised limit)
        struct rlimit rl {};
        if (getrlimit (RLIMIT_STACK, &rl) == 0 && rl.rlim_cur != RLIM_INFINITY && rl.rlim_cur < (rlim_t) 1 << 30 && std::getenv ("FGE_BIGSTACK") == nullptr)
        {
            rl.rlim_cur = rl.rlim_max == RLIM_INFINITY ? (rlim_t) 1 << 30 : std::min ((rlim_t) 1 << 30, rl.rlim_max);
            if (setrlimit (RLIMIT_STACK, &rl) == 0) { setenv ("FGE_BIGSTACK", "1", 1); execv ("/proc/self/exe", argv); }
        }
    }
   #endif
    return realMain (argc, argv);
}
