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

using namespace juce;
using namespace g4;

static int failures = 0;
static void check (bool ok, const String& what, const String& info = {})
{
    std::printf ("%-90s %s %s\n", what.toRawUTF8(), ok ? "OK" : "FAIL", info.toRawUTF8());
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

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI gui;
    const File outDir (argc > 1 ? argv[1] : "/tmp/g4test");
    outDir.createDirectory();
    const Events hit { { 0, MidiMessage::noteOn (1, 57, 1.f) } };      // 57 - 24 = MIDI 33 = A1 = 55 Hz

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
            if (fld == lane::FKind || fld == lane::Source) continue;           // (KIND: structure; SOURCE: stage 3 brings 909 / BD / HYBRID / NOISE / SAMPLE)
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
        check (rows.size() == 5 && patch::name (p.apvts, rows[1]) == "PUNCH", "NEW KICK: TOK / PUNCH / BODY / TAIL / SUB lanes", String ((int) rows.size()) + " lanes");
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
        check (early >= 0 && late >= 0 && early != late && (late == rows[3] || late == rows[4]), "PREVIEW: the waveform colour = the loudest lane (front vs tail)",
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
            for (int t = 0; t < 120; ++t) { ed->canvas.pump(); Thread::sleep (25); }
            ed->canvas.pump();
            auto img = e->createComponentSnapshot (e->getLocalBounds(), true, 2.f);
            FileOutputStream os (outDir.getChildFile ("gui_kick.png")); os.setPosition (0); os.truncate(); PNGImageFormat().writeImageToStream (img, os);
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
