#pragma once
// =====================================================================
//  4GE v1.0 - KICK PREVIEW (a background thread, owner 2026-11-01: the GUI never does DSP): renders the current kick and every
//  lane alone with a private Engine, off the audio thread, for the KICK screen - the waveform coloured by the loudest lane, the
//  lane blocks' mini waveforms, the spectrum and the numbers (LUFS of the hit, peak, length). No GUI, no files.
// =====================================================================
#include "../DSP/Engine.h"
#include "../DSP/Mod/Lfo.h"
#include <juce_dsp/juce_dsp.h>
#include <vector>

namespace g4::preview
{
    inline constexpr int cols = 1024;          // waveform columns over viewMs
    inline constexpr int specPoints = 160;     // spectrum points, 20 Hz .. 20 kHz (log)

    struct Result
    {
        int version = -1;
        float viewMs = 600.f;
        std::vector<float> lo, hi;                               // the mix, min / max per column
        std::vector<int8_t> owner;                               // the loudest lane per column (-1 = none)
        std::array<std::vector<float>, lane::numSlots> lanePk;   // per lane: |peak| per column (empty = no audio lane)
        std::vector<float> spectrum;                             // dB, 0 = the loudest point
        float lufs = -70.f, peakDb = -100.f, lengthMs = 0.f;
    };

    // one hit (velocity 1, note-off after one beat of the local BPM) -> mono mix (out) + the peak of L / R
    using SampleSet = std::array<std::shared_ptr<const dsp::SampleData>, lane::numSlots>;
    using ModPtr = std::shared_ptr<const dsp::mod::ModSet>;
    using CurvePtr = std::shared_ptr<const dsp::dist::CurveSet>;
    inline float renderHit (const Frame& f, int note, double fs, std::vector<float>& out, int maxN, const SampleSet& smp, const ModPtr& mods = {}, const CurvePtr& curves = {})
    {
        dsp::mod::Runner runner; runner.hit();
        auto ep = std::make_unique<dsp::Engine>(); auto& e = *ep;           // (on the heap: the voices are big, a thread stack is small)
        e.prepare (fs, 512); e.setTempo (f[P::tempoLocal]);
        e.curves = curves.get();
        for (size_t k = 0; k < smp.size(); ++k) e.samples[k] = smp[k].get();
        const int lat = e.latency(), total = maxN + lat;
        const int offAt = (int) (fs * 60.0 / juce::jmax (20.f, f[P::tempoLocal]));
        out.assign ((size_t) maxN, 0.f);
        juce::AudioBuffer<float> buf (2, 512);
        float pk = 0.f;
        e.noteOn (note, 1.f);
        for (int pos = 0; pos < total;)
        {
            int n = std::min (512, total - pos);
            if (pos < offAt && pos + n > offAt) n = offAt - pos;
            if (pos == offAt) { e.noteOff (note); runner.noteOff(); }
            runner.run (f, mods.get(), fs, f[P::tempoLocal], 0.0, false, 0, n, [&] (const Frame& mf, int s, int len) { e.process (mf, buf, s, len); });
            for (int i = 0; i < n; ++i)
            {
                const int j = pos + i - lat;
                if (j < 0 || j >= maxN) continue;
                const float l = buf.getSample (0, i), r = buf.getSample (1, i);
                out[(size_t) j] = 0.5f * (l + r);
                pk = std::max (pk, std::max (std::abs (l), std::abs (r)));
            }
            pos += n;
        }
        return pk;
    }

    // ITU-R BS.1770 K-weighting at 48 kHz (two biquads) -> the loudness of the hit (its first lengthMs)
    inline float hitLufs (const std::vector<float>& x, int n)
    {
        if (n <= 0) return -70.f;
        double z1a = 0, z2a = 0, z1b = 0, z2b = 0, sum = 0;
        for (int i = 0; i < n; ++i)
        {
            const double in = x[(size_t) i];
            const double a = 1.53512485958697 * in + z1a; z1a = -2.69169618940638 * in - (-1.69065929318241) * a + z2a; z2a = 1.19839281085285 * in - 0.73248077421585 * a;
            const double b = a + z1b; z1b = -2.0 * a - (-1.99004745483398) * b + z2b; z2b = a - 0.99007225036621 * b;
            sum += b * b;
        }
        const double ms = 2.0 * sum / n;                                      // the same signal on L and R
        return ms > 1.0e-12 ? (float) (-0.691 + 10.0 * std::log10 (ms)) : -70.f;
    }

    inline Result render (const Frame& base, int note, const SampleSet& smp = {}, double fs = 48000.0, const ModPtr& mods = {}, const CurvePtr& curves = {})
    {
        Result r;
        const int maxN = (int) (fs * 2.0);
        std::vector<float> mix;
        const float pk = renderHit (base, note, fs, mix, maxN, smp, mods, curves);
        r.peakDb = pk > 1.0e-6f ? juce::Decibels::gainToDecibels (pk) : -100.f;
        int last = -1;
        for (int i = maxN - 1; i >= 0; --i) if (std::abs (mix[(size_t) i]) > 0.001f) { last = i; break; }
        r.lengthMs = last < 0 ? 0.f : (float) ((last + 1) * 1000.0 / fs);
        r.viewMs = last < 0 ? 600.f : juce::jlimit (200.f, 2000.f, std::ceil (r.lengthMs * 1.08f / 50.f) * 50.f);
        r.lufs = last < 0 ? -70.f : hitLufs (mix, juce::jmax (last + 1, (int) (fs * 0.1)));

        const int viewN = (int) (r.viewMs * fs / 1000.0);
        auto colRange = [&] (int c) { return std::pair<int, int> { (int) ((int64_t) c * viewN / cols), juce::jmax ((int) ((int64_t) c * viewN / cols) + 1, (int) ((int64_t) (c + 1) * viewN / cols)) }; };
        r.lo.assign (cols, 0.f); r.hi.assign (cols, 0.f); r.owner.assign (cols, -1);
        for (int c = 0; c < cols; ++c)
        {
            auto [a, b] = colRange (c);
            float lo = 0.f, hi = 0.f;
            for (int i = a; i < b && i < maxN; ++i) { lo = std::min (lo, mix[(size_t) i]); hi = std::max (hi, mix[(size_t) i]); }
            r.lo[(size_t) c] = lo; r.hi[(size_t) c] = hi;
        }

        // every AUDIO lane alone (soloed, unmuted) -> its block's mini waveform; the audible ones decide the waveform colours
        bool anySolo = false;
        for (int k = 0; k < lane::numSlots; ++k) if (base.idx (lane::param (k, lane::FKind)) == lane::Audio
            && base.on (lane::param (k, lane::Enable)) && ! base.on (lane::param (k, lane::Mute))
            && base.on (lane::param (k, lane::Solo))) anySolo = true;
        std::vector<float> best (cols, 0.f), one;
        for (int k = 0; k < lane::numSlots; ++k)
        {
            if (base.idx (lane::param (k, lane::FKind)) != lane::Audio) continue;
            Frame f = base;
            for (int j = 0; j < lane::numSlots; ++j) f[lane::param (j, lane::Solo)] = 0.f;
            f[lane::param (k, lane::Solo)] = 1.f; f[lane::param (k, lane::Mute)] = 0.f; f[lane::param (k, lane::Enable)] = 1.f;
            renderHit (f, note, fs, one, viewN, smp, mods, curves);
            auto& v = r.lanePk[(size_t) k];
            v.assign (cols, 0.f);
            const bool audible = base.on (lane::param (k, lane::Enable)) && ! base.on (lane::param (k, lane::Mute)) && (! anySolo || base.on (lane::param (k, lane::Solo)));
            for (int c = 0; c < cols; ++c)
            {
                auto [a, b] = colRange (c);
                float m = 0.f;
                for (int i = a; i < b && i < viewN; ++i) m = std::max (m, std::abs (one[(size_t) i]));
                v[(size_t) c] = m;
                if (audible && m > best[(size_t) c] && m > 1.0e-4f) { best[(size_t) c] = m; r.owner[(size_t) c] = (int8_t) k; }
            }
        }

        // the spectrum of the hit (the first 2^15 samples), averaged into log bands, 0 dB = the loudest band
        constexpr int order = 15, size = 1 << order;
        juce::dsp::FFT fft (order);
        std::vector<float> buf ((size_t) size * 2, 0.f);
        for (int i = 0; i < size && i < maxN; ++i) buf[(size_t) i] = mix[(size_t) i];
        fft.performFrequencyOnlyForwardTransform (buf.data());
        r.spectrum.assign (specPoints, -90.f);
        float top = -200.f;
        for (int p = 0; p < specPoints; ++p)
        {
            const double f0 = 20.0 * std::pow (1000.0, (double) p / specPoints), f1 = 20.0 * std::pow (1000.0, (double) (p + 1) / specPoints);
            int b0 = (int) (f0 * size / fs), b1 = juce::jmax (b0 + 1, (int) (f1 * size / fs));
            double e = 0; for (int b = b0; b < b1 && b < size / 2; ++b) e += (double) buf[(size_t) b] * buf[(size_t) b];
            const float db = (float) (10.0 * std::log10 (e / (b1 - b0) + 1.0e-12));
            r.spectrum[(size_t) p] = db; top = std::max (top, db);
        }
        for (auto& d : r.spectrum) d = std::max (-90.f, d - top);
        return r;
    }

    // the worker: request() with a snapshot of the parameters, fetch() the newest result (both on the message thread)
    class Worker : private juce::Thread
    {
    public:
        Worker() : juce::Thread ("4GE kick preview") {}
        ~Worker() override { stopThread (3000); }
        void request (const Frame& f, int note, const SampleSet& smp = {}, const ModPtr& mods = {}, const CurvePtr& curves = {})
        {
            { const juce::ScopedLock sl (lock); pending = f; pendingNote = note; pendingSmp = smp; pendingMods = mods; pendingCurves = curves; hasPending = true; ++asked; }
            if (! isThreadRunning()) startThread (juce::Thread::Priority::low);
            notify();
        }
        bool fetch (Result& out, int haveVersion) const
        {
            const juce::ScopedLock sl (lock);
            if (result.version == haveVersion || result.version < 0) return false;
            out = result; return true;
        }
        bool busy() const { const juce::ScopedLock sl (lock); return hasPending || result.version != asked; }
    private:
        void run() override
        {
            while (! threadShouldExit())
            {
                Frame f; int note = 26, v = 0; bool have = false; SampleSet smp; ModPtr md; CurvePtr cv;
                { const juce::ScopedLock sl (lock); have = hasPending; if (have) { f = pending; note = pendingNote; smp = pendingSmp; md = pendingMods; cv = pendingCurves; v = asked; hasPending = false; } }
                if (! have) { wait (200); continue; }
                auto r = render (f, note, smp, 48000.0, md, cv);
                r.version = v;
                const juce::ScopedLock sl (lock); result = std::move (r);
            }
        }
        juce::CriticalSection lock;
        Frame pending; int pendingNote = 26; bool hasPending = false; int asked = 0; SampleSet pendingSmp; ModPtr pendingMods; CurvePtr pendingCurves;
        Result result;
    };
}
