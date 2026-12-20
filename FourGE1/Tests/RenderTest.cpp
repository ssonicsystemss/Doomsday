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
    const Events hit { { 0, MidiMessage::noteOn (1, 57, 1.f) } };
    // fit mode: RenderTest <outdir> --render <settings.txt> -> out_000.wav ... one D1 hit (note 50, held 0.38 s), 1.0 s, 44.1 kHz.
    // settings: patches separated by "===", "lane <SOURCE> [name]" adds a lane, then "field=value" = that lane's l<n>_field, else a global id
    if (argc > 3 && String (argv[2]) == "--render")
    {
        StringArray lines; File (argv[3]).readLines (lines);
        std::vector<StringArray> patches (1);
        for (auto& l : lines) { const auto t = l.trim(); if (t == "===") patches.emplace_back(); else if (t.isNotEmpty() && ! t.startsWith ("#")) patches.back().add (t); }
        const Events ev { { 0, MidiMessage::noteOn (1, 50, 1.f) }, { (int) (0.38 * SR), MidiMessage::noteOff (1, 50) } };
        int n = 0;
        for (auto& pt : patches)
        {
            if (pt.isEmpty()) continue;
            G4Processor q; int k = -1;
            for (auto& l : pt)
            {
                if (l.startsWith ("lane "))
                {
                    const auto parts = StringArray::fromTokens (l.substring (5), " ", "");
                    k = q.laneAdd (lane::Audio, Choices::sources().indexOf (parts[0]), parts.size() > 1 ? parts[1] : String());
                    continue;
                }
                const String id = l.upToFirstOccurrenceOf ("=", false, false).trim();
                const float v = l.fromFirstOccurrenceOf ("=", false, false).getFloatValue();
                const String lidStr = k >= 0 ? "l" + String (k + 1) + "_" + id : String();
                if (k >= 0 && q.apvts.getParameter (lidStr) != nullptr) q.setP (lidStr, v);
                else if (q.apvts.getParameter (id) != nullptr) q.setP (id, v);
                else { std::printf ("!! unknown %s\n", id.toRawUTF8()); return 1; }
            }
            q.setP ("tempo_local", 150.f);
            const auto o = render (q, ev, 1.0);
            const File f = outDir.getChildFile ("out_" + String (n++).paddedLeft ('0', 3) + ".wav"); f.deleteFile();
            WavAudioFormat wav;
            std::unique_ptr<AudioFormatWriter> w (wav.createWriterFor (new FileOutputStream (f), SR, 2, 32, {}, 0));
            w->writeFromAudioSampleBuffer (o, 0, o.getNumSamples());
        }
        return 0;
    }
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
            const int punch = r[1], tail = r[3];
            pp (punch, lane::PeqOn, 1.f); pp (punch, lane::PeqFreq, 180.f); pp (punch, lane::PeqGain, 4.f);
            pp (punch, lane::D1On, 1.f); pp (punch, lane::D1Type, lane::DHard); pp (punch, lane::D1Drive, 14.f); pp (punch, lane::D1Out, -10.f);
            pp (tail, lane::D1On, 1.f); pp (tail, lane::D1Type, lane::DSoft); pp (tail, lane::D1Drive, 18.f); pp (tail, lane::D1Out, -12.f);
            pp (tail, lane::PoqOn, 1.f); pp (tail, lane::PoqFreq, 2500.f); pp (tail, lane::PoqGain, 5.f); pp (tail, lane::PoqQ, 1.2f);
            pp (tail, lane::AsOn, 1.f); pp (tail, lane::AsDrive, 9.f); pp (tail, lane::AsBias, 0.4f);
            q.setP ("kp_sat_on", 1.f); q.setP ("kp_sat", 0.3f); q.setP ("kp_cl_on", 1.f); q.setP ("kp_cl_ceil", -1.f);
            save ("00b_NEW_KICK_PROCESSED", q);
        }
        const char* names[] = { "01_SINE", "02_909", "03_BD", "04_HYBRID", "05_NOISE" };
        const int types[] = { lane::Sine, lane::Tr909, lane::Bd, lane::Hybrid, lane::Noise };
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
    // every source sounds; SINE / 909 / BD sit on the note
    {
        String info; bool ok = true;
        for (int t = 0; t <= lane::Noise; ++t)
        {
            G4Processor q; srcLane (q, t);
            const auto o = render (q, hit, 0.4);
            const double r = rms (o, 20, 200), f = pitchAt (o, 60, 200);
            const bool tonal = t == lane::Sine || t == lane::Tr909 || t == lane::Bd;
            const bool good = r > 0.05 && (! tonal || std::abs (f - 55.0) < 2.0);
            if (! good) ok = false;
            info << Choices::sources()[t] << " " << String (r, 2) << (tonal ? " @" + String (f, 1) : String()) << "  ";
        }
        check (ok, "SOURCES: SINE / 909 / BD / HYBRID / NOISE sound (the tonal ones on the note)", info);
    }
    // 909 has the attack click (more top in the first 2 ms than a SINE); BD TONE adds overtones
    {
        G4Processor a; srcLane (a, lane::Sine);  const auto ra = render (a, hit, 0.2);
        G4Processor b; srcLane (b, lane::Tr909); const auto rb = render (b, hit, 0.2);
        const double ea = bandEnergy (ra, 0, 3, 2000, 9000), eb = bandEnergy (rb, 0, 3, 2000, 9000);
        G4Processor c; { const int k = srcLane (c, lane::Bd); c.setP (lid (k, "tone"), 0.f); } const auto rc = render (c, hit, 0.3);
        G4Processor d; { const int k = srcLane (d, lane::Bd); d.setP (lid (k, "tone"), 1.f); } const auto rd = render (d, hit, 0.3);
        const double h2c = bandEnergy (rc, 60, 150, 100, 120) / bandEnergy (rc, 60, 150, 50, 60), h2d = bandEnergy (rd, 60, 150, 100, 120) / bandEnergy (rd, 60, 150, 50, 60);
        check (eb > ea * 20.0 && h2d > h2c * 10.0, "SOURCES: 909 CLICK = the attack top, BD TONE = overtones",
               "click x" + String (eb / std::max (1e-12, ea), 0) + ", 2nd x" + String (h2d / std::max (1e-12, h2c), 0));
    }
    // NOISE: WHITE is broad, TONAL sits on the pitch (TUNE +24 = 220 Hz), SNARE = drum modes + noise
    {
        G4Processor a; { const int k = srcLane (a, lane::Noise); a.setP (lid (k, "noise_width"), 0.f); a.setP (lid (k, "noise_freq"), 18000.f); } const auto ra = render (a, hit, 0.3);
        G4Processor b; { const int k = srcLane (b, lane::Noise); b.setP (lid (k, "noise_type"), 3.f); b.setP (lid (k, "noise_width"), 0.8f); b.setP (lid (k, "tune"), 24.f); } const auto rb = render (b, hit, 0.3);
        const double wLo = bandEnergy (ra, 50, 150, 200, 800), wHi = bandEnergy (ra, 50, 150, 3000, 12000);
        const double tOn = bandEnergy (rb, 50, 150, 200, 240), tOff = bandEnergy (rb, 50, 150, 600, 2000);
        const double tOct = bandEnergy (rb, 50, 150, 420, 470);
        check (wHi > wLo * 0.3 && wHi < wLo * 3.0 && tOn > tOff * 3.0 && tOn > tOct * 3.0, "SOURCES: NOISE WHITE is flat (broad), TONAL sits on the pitch (+24 st = 220 Hz)",
               "white hi/lo " + String (wHi / wLo, 2) + ", tonal 220 Hz vs rest x" + String (tOn / tOff, 0) + ", vs 440 Hz x" + String (tOn / tOct, 0));
    }
    // the noise is the same every hit + block size independent (a fixed seed per lane)
    {
        G4Processor a; srcLane (a, lane::Noise); srcLane (a, lane::Tr909);
        const Events two { { 0, MidiMessage::noteOn (1, 57, 1.f) }, { (int) (0.5 * SR), MidiMessage::noteOn (1, 57, 1.f) } };
        const auto r1 = render (a, two, 0.9, 512);
        G4Processor b; srcLane (b, lane::Noise); srcLane (b, lane::Tr909);
        const auto r2 = render (b, two, 0.9, 61);
        AudioBuffer<float> h1 (2, (int) (0.3 * SR)), h2 (2, (int) (0.3 * SR));
        for (int c = 0; c < 2; ++c) { h1.copyFrom (c, 0, r1, c, 0, h1.getNumSamples()); h2.copyFrom (c, 0, r1, c, (int) (0.5 * SR), h2.getNumSamples()); }
        const double blk = diffDb (r1, r2), rep = diffDb (h1, h2);
        check (blk < -100.0 && rep < -60.0, "SOURCES: NOISE / 909 identical every hit and at any block size", "block " + String (blk, 0) + " dB, hit 2 vs 1 " + String (rep, 0) + " dB");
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
            int type = lane::Sine;
            switch (fld)
            {
                case lane::Click: type = lane::Tr909; break;
                case lane::HybA: case lane::HybB: case lane::HybMix: type = lane::Hybrid; break;
                case lane::NoiseType: case lane::NoiseFreq: case lane::NoiseWidth: type = lane::Noise; break;
                case lane::SmpStart: case lane::SmpTrack: case lane::SmpReverse: case lane::SmpRoot: type = lane::Sample; break;
                default: break;
            }
            if (fld == lane::NoiseFreq) { lo = 200.f; hi = 8000.f; }
            auto make = [&] (G4Processor& q, float v)
            {
                const int k = srcLane (q, type, fld == lane::Click ? 20.f : 250.f);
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
            float lo = d.kind == Kind::Float ? d.min : 0.f, hi = d.kind == Kind::Float ? d.max : d.kind == Kind::Bool ? 1.f : (float) d.choices().size() - 1;
            static const int onOf[] { lane::PeqOn, lane::PeqOn, lane::PeqOn, lane::PeqOn, lane::PeqOn, lane::PeqOn, lane::D1On, lane::D1On, lane::D1On, lane::D1On, lane::D1On,
                                      lane::PoqOn, lane::PoqOn, lane::PoqOn, lane::PoqOn, lane::PoqOn, lane::PoqOn, lane::D2On, lane::D2On, lane::D2On, lane::D2On, lane::D2On,
                                      lane::AsOn, lane::AsOn, lane::AsOn, lane::AsOn, lane::ClOn, lane::ClOn, lane::ClOn };
            auto make = [&] (G4Processor& q, float v)
            {
                const int k = srcLane (q, lane::Tr909, 250.f);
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
            const auto& d = def (id);
            float lo = d.kind == Kind::Float ? d.min : 0.f, hi = d.kind == Kind::Float ? d.max : d.kind == Kind::Bool ? 1.f : (float) d.choices().size() - 1;
            auto make = [&] (G4Processor& q, float v)
            {
                const int k = srcLane (q, lane::Tr909, 250.f); q.setP (lid (k, "pitch_start"), 24.f);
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
    // HARD CLIP limits the lane, the CLIPPER holds its ceiling, KICK CLIPPER holds the whole kick
    {
        G4Processor a; { const int k = srcLane (a, lane::Sine, 300.f); a.setP (lid (k, "level"), 0.f); a.setP (pid (k, lane::D1On), 1.f); a.setP (pid (k, lane::D1Type), 1.f); a.setP (pid (k, lane::D1Drive), 30.f); }
        a.setP ("master_clip", 0.f);
        const float pa = peak (render (a, hit, 0.4));
        G4Processor b; { const int k = srcLane (b, lane::Tr909, 300.f); b.setP (lid (k, "level"), 0.f); b.setP (pid (k, lane::ClOn), 1.f); b.setP (pid (k, lane::ClCeil), -12.f); }
        b.setP ("master_clip", 0.f);
        const float pb = peak (render (b, hit, 0.4));
        G4Processor c; c.newKick(); c.setP ("kp_cl_on", 1.f); c.setP ("kp_cl_ceil", -9.f); c.setP ("master_clip", 0.f);
        const float pc = peak (render (c, hit, 0.6));
        check (pa < 1.08f && pa > 0.9f && pb < 0.27f && pc < 0.38f, "PROC: HARD CLIP / CLIPPER -12 dB / KICK CLIPPER -9 dB hold their ceilings",
               String (pa, 3) + " / " + String (pb, 3) + " (0.251) / " + String (pc, 3) + " (0.355)");
    }
    // ASYM DRIVE: EVEN = 2nd harmonic (a symmetric drive makes almost none); no DC left
    {
        auto make = [&] (float even)
        {
            G4Processor q; const int k = srcLane (q, lane::Sine, 400.f); q.setP (lid (k, "pitch_range"), 0.f);
            q.setP (pid (k, lane::AsOn), 1.f); q.setP (pid (k, lane::AsDrive), 18.f); q.setP (pid (k, lane::AsBias), even);
            return render (q, hit, 0.5);
        };
        const auto s0 = make (0.f), s1 = make (0.8f);
        const double r0 = bandEnergy (s0, 100, 200, 105, 115) / (bandEnergy (s0, 100, 200, 50, 60) + 1e-12);
        const double r1 = bandEnergy (s1, 100, 200, 105, 115) / (bandEnergy (s1, 100, 200, 50, 60) + 1e-12);
        double dc = 0; for (int i = (int) (0.1 * SR); i < (int) (0.3 * SR); ++i) dc += s1.getSample (0, i); dc /= 0.2 * SR;
        check (r1 > 100 * r0 && r1 > 0.003 && std::abs (dc) < 0.01, "PROC: ASYM EVEN makes even harmonics, no DC",
               "2nd/1st " + String (10 * std::log10 (r0 + 1e-15), 1) + " -> " + String (10 * std::log10 (r1), 1) + " dB, dc " + String (dc, 4));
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
            q.setP ("dv_on", 1.f); q.setP ("dv_d2_on", 1.f); q.setP ("dv_comp", 0.5f); q.setP ("dv_lp", 6000.f); q.setP ("dv_asym", 0.4f);
            q.setP (def (lane::lx (patch::ordered (q.apvts)[4], lane::Bus)).id, 1.f);
        };
        G4Processor a; make (a); const auto ra = render (a, hit, 0.6, 512);
        G4Processor b; make (b); const auto rb = render (b, hit, 0.6, 37);
        check (diffDb (ra, rb) < -100.0, "PROC: the full chain sounds the same with any block size", String (diffDb (ra, rb), 0) + " dB");
    }
    // ======== STAGE 4 part 3: DRIVE ENGINE ========
    {
        // every DRIVE ENGINE control changes the sound (engine ON; drive 2 / compressor on where their knobs need it)
        StringArray dead;
        for (int id = P::dvOn; id <= P::dvOutClip; ++id)
        {
            const auto& d = def (id);
            float lo = d.kind == Kind::Float ? d.min : 0.f, hi = d.kind == Kind::Float ? d.max : d.kind == Kind::Bool ? 1.f : (float) d.choices().size() - 1;
            auto make = [&] (G4Processor& q, float v)
            {
                const int k = srcLane (q, lane::Tr909, 300.f); q.setP (lid (k, "pitch_start"), 36.f); q.setP (lid (k, "level"), -12.f);
                const int k2 = srcLane (q, lane::Noise, 40.f); q.setP (lid (k2, "level"), -18.f);
                q.setP ("dv_on", 1.f); q.setP ("master_clip", 0.f); q.setP ("dv_d1", 6.f); q.setP ("dv_clip", 0.f);
                if (id == P::dvD2Type || id == P::dvD2) q.setP ("dv_d2_on", 1.f);
                if (id == P::dvD2Type) q.setP ("dv_d2", 12.f);
                if (id == P::dvCompAtk || id == P::dvCompRel) q.setP ("dv_comp", 1.f);
                if (id == P::dvB1Hz || id == P::dvB1Q) q.setP ("dv_b1_db", 12.f);
                if (id == P::dvB2Hz) q.setP ("dv_b2_db", 12.f);
                if (id == P::dvBtwHz) q.setP ("dv_btw_db", 12.f);
                if (id == P::dvCrHz) q.setP ("dv_cr_db", 9.f);
                if (id == P::dvOutClip) q.setP ("dv_out", 12.f);
                if (id == P::dvClipType) q.setP ("dv_clip", 12.f);
                q.setP (d.id, v);
            };
            G4Processor a; make (a, lo); const auto ra = render (a, hit, 0.4);
            G4Processor b; make (b, hi); const auto rb = render (b, hit, 0.4);
            if (diffDb (ra, rb) < -30.0) dead.add (d.id);
        }
        check (dead.isEmpty(), "DRIVE: every DRIVE ENGINE control changes the sound", dead.joinIntoString (", "));
    }
    {
        // a DRY lane skips the engine (= the same as engine off); a DRIVE lane does not; lanes are distorted TOGETHER
        auto make = [&] (G4Processor& q, bool on, int bus)
        {
            const int k = srcLane (q, lane::Sine, 300.f); q.setP (lid (k, "bus"), (float) bus);
            q.setP ("dv_on", on ? 1.f : 0.f); q.setP ("dv_d1", 30.f);
        };
        G4Processor a; make (a, false, 1); G4Processor b; make (b, true, 1); G4Processor c; make (c, true, 0);
        const auto ra = render (a, hit, 0.4), rb = render (b, hit, 0.4), rc = render (c, hit, 0.4);
        // together: two lanes through the engine != each lane through it alone, summed
        auto one = [&] (int which)
        {
            G4Processor q; q.setP ("dv_on", 1.f); q.setP ("dv_d1", 24.f); q.setP ("master_clip", 0.f);
            for (int w = 0; w < 2; ++w) { const int k = srcLane (q, w == 0 ? lane::Sine : lane::Tr909, 300.f); q.setP (lid (k, "pitch_start"), w == 0 ? 0.f : 31.f); if (which >= 0 && which != w) q.setP (lid (k, "mute"), 1.f); }
            return render (q, hit, 0.4);
        };
        auto both = one (-1), x0 = one (0), x1 = one (1);
        for (int ch = 0; ch < 2; ++ch) x0.addFrom (ch, 0, x1, ch, 0, x0.getNumSamples());
        const double dDry = diffDb (ra, rb), dDrv = diffDb (ra, rc), dTog = diffDb (both, x0);
        check (dDry < -100.0 && dDrv > -10.0 && dTog > -15.0, "DRIVE: DRY lanes skip the engine, DRIVE lanes are distorted TOGETHER",
               "dry " + String (dDry, 0) + " dB, drive " + String (dDrv, 0) + " dB, together vs apart " + String (dTog, 0) + " dB");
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
        const int k = patch::ordered (a.apvts)[3];
        a.setP (def (lane::proc (k, lane::D1On)).id, 1.f); a.setP (def (lane::proc (k, lane::D1Drive)).id, 20.f); a.setP (def (lane::src (k, lane::Tone)).id, 0.9f);
        const auto t = lanepresets::capture (a.apvts, k);
        const File f = outDir.getChildFile ("lane_test.4gl");
        lanepresets::save (t, f);
        G4Processor b; const int kb = b.laneInsertPreset (lanepresets::load (f));
        a.setP (def (lane::param (k, lane::Solo)).id, 1.f);
        const double d = diffDb (render (a, hit, 0.6), render (b, hit, 0.6));
        check (kb >= 0 && d < -100.0 && patch::name (b.apvts, kb) == "TAIL", "LANE PRESET: save -> file -> insert = the same lane (sound, name)", String (d, 0) + " dB");
    }
    // ---- FACTORY KICKS: each loads in one undo step, sounds like its fit (= RenderTest --render of the same text), safe level
    {
        StringArray info; bool ok = ! factory::kicks().empty();
        const Events ev { { 0, MidiMessage::noteOn (1, 50, 1.f) }, { (int) (0.38 * SR), MidiMessage::noteOff (1, 50) } };
        for (size_t i = 0; i < factory::entries().size(); ++i)
        {
            const auto& e = factory::entries()[i];
            G4Processor q; q.newKick();
            q.loadKick (factory::kicks()[i]);
            q.setP ("tempo_local", 150.f);
            const auto o = render (q, ev, 1.0);
            // the same text through the --render path (a fresh laneAdd per lane)
            G4Processor r; int k = -1;
            StringArray lines; lines.addLines (e.text);
            for (auto l : lines)
            {
                l = l.trim(); if (l.isEmpty() || l.startsWith ("#")) continue;
                if (l.startsWith ("lane ")) { const auto parts = StringArray::fromTokens (l.substring (5), " ", ""); k = r.laneAdd (lane::Audio, Choices::sources().indexOf (parts[0]), parts[1]); continue; }
                const String id = l.upToFirstOccurrenceOf ("=", false, false).trim(); const float v = l.fromFirstOccurrenceOf ("=", false, false).getFloatValue();
                const String li = "l" + String (k + 1) + "_" + id;
                if (k >= 0 && r.apvts.getParameter (li) != nullptr) r.setP (li, v); else r.setP (id, v);
            }
            r.setP ("tempo_local", 150.f);
            const auto ro = render (r, ev, 1.0);
            const double d = diffDb (o, ro);
            const float pk = peak (o);
            const int lanes = (int) patch::ordered (q.apvts).size();
            q.undo.undo();
            const bool back = patch::ordered (q.apvts).size() == 6 && patch::name (q.apvts, patch::ordered (q.apvts)[0]) == "TOK";
            if (d > -100.0 || pk < 0.3f || pk > 1.0f || lanes < 2 || ! back) ok = false;
            info.add (String (e.name) + " " + String (lanes) + " lanes pk " + String (pk, 2) + " " + String (d, 0) + " dB" + (back ? "" : " UNDO!"));
            WavAudioFormat wav; const File wf = outDir.getChildFile (String (e.name).replaceCharacters (" ", "_").removeCharacters ("-") + ".wav"); wf.deleteFile();
            std::unique_ptr<AudioFormatWriter> w (wav.createWriterFor (new FileOutputStream (wf), SR, 2, 24, {}, 0)); w->writeFromAudioSampleBuffer (o, 0, o.getNumSamples());
        }
        check (ok, "FACTORY: every factory kick loads (1 undo step), plays its fitted sound, peak in range", info.joinIntoString (" | "));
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
        check (rows.size() == 6 && patch::name (p.apvts, rows[1]) == "PUNCH", "NEW KICK: TOK / PUNCH / BODY / TAIL / SUB / CRACK lanes", String ((int) rows.size()) + " lanes");
        p.undo.undo();
        check (patch::ordered (p.apvts).empty(), "NEW KICK: one undo step");
        p.undo.redo();
        Frame f; for (int i = 0; i < P::count; ++i) f.v[(size_t) i] = p.apvts.getRawParameterValue (def (i).id)->load();
        const auto r = preview::render (f, 26);
        int lanesWithWave = 0; for (int k : rows) if (! r.lanePk[(size_t) k].empty()) ++lanesWithWave;
        auto ownerAt = [&] (float ms) { const int c = (int) (ms / r.viewMs * preview::cols); return c >= 0 && c < preview::cols ? (int) r.owner[(size_t) c] : -1; };
        const int early = ownerAt (3.f), late = ownerAt (300.f);
        check (lanesWithWave == 6 && r.lengthMs > 300.f && r.lengthMs < 1500.f && r.viewMs >= r.lengthMs, "PREVIEW: every lane rendered alone, the length of the hit",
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
            ed->canvas.selectLane (patch::ordered (p.apvts)[2]);
            for (int t = 0; t < 120; ++t) { ed->canvas.pump(); Thread::sleep (25); }
            ed->canvas.pump();
            auto img = e->createComponentSnapshot (e->getLocalBounds(), true, 2.f);
            FileOutputStream os (outDir.getChildFile ("gui_kick.png")); os.setPosition (0); os.truncate(); PNGImageFormat().writeImageToStream (img, os);
            {   // the FX tab with a few stages on
                const int k = patch::ordered (p.apvts)[1];
                p.setP (def (lane::proc (k, lane::D1On)).id, 1.f); p.setP (def (lane::proc (k, lane::PeqOn)).id, 1.f); p.setP (def (lane::proc (k, lane::PeqLow)).id, 3.f);
                p.setP (def (lane::proc (k, lane::ClOn)).id, 1.f); p.setP ("kp_cl_on", 1.f); p.setP ("kp_sat_on", 1.f);
                ed->canvas.selectLane (k); ed->canvas.dockTab (4);
                for (int t = 0; t < 40; ++t) { ed->canvas.pump(); Thread::sleep (25); }
                auto im2 = e->createComponentSnapshot (e->getLocalBounds(), true, 2.f);
                FileOutputStream o2 (outDir.getChildFile ("gui_fx.png")); o2.setPosition (0); o2.truncate(); PNGImageFormat().writeImageToStream (im2, o2);
                p.setP ("dv_on", 1.f); p.setP ("dv_d2_on", 1.f); ed->canvas.dockDrive();
                for (int t = 0; t < 20; ++t) { ed->canvas.pump(); Thread::sleep (25); }
                auto im3 = e->createComponentSnapshot (e->getLocalBounds(), true, 2.f);
                FileOutputStream o3 (outDir.getChildFile ("gui_drive.png")); o3.setPosition (0); o3.truncate(); PNGImageFormat().writeImageToStream (im3, o3);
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
