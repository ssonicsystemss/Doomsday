#pragma once
// =====================================================================
//  4GE v1.0 - SOUND ENGINES (spec V2 6, build stage 3). Pure DSP: no files, no GUI, no allocation. One SourceState per lane per
//  voice; tick() = one sample at the engine rate (4x). Deterministic (a fixed noise seed per lane): every hit, the preview and the
//  export sound the same. Blocks taken from the old 4GE (HARDCORE 909 / BD source, owner-approved sounds) and rebuilt.
//    SINE    a sine; TONE = SHAPE (50 % = pure, left = towards a triangle, right = driven)
//    909     the 909 bass drum: a triangle rounded towards a sine (TONE = how much + its drive) + the attack CLICK (noise tick + blip)
//    BD      an analog bass drum: the sine + overtones (TONE) + a short knock at the start (CLICK)
//    HYBRID  A + B (SINE / 909 / BD / NOISE / SAW / SQUARE) blended by MIX - both on the lane's pitch
//    NOISE   WHITE / PINK (FREQ = colour, WIDTH = from a low-pass to a narrow band), SNARE (2 drum modes on the pitch + band noise,
//            TONE = noise share - "a snare +14 st" from the spec = TUNE +14), TONAL (noise band-passed ON the pitch, WIDTH = how tonal)
//    SAMPLE  the lane's own sample (mono, Hermite), START, REVERSE, TRACK = follows the pitch from its ROOT note (else as recorded + TUNE)
// =====================================================================
#include "../../Core/Params.h"
#include <cmath>
#include <vector>
#include <algorithm>

namespace g4::dsp
{
    // one imported sample, mono, at its own rate (made on a background thread, read-only afterwards)
    struct SampleData
    {
        std::vector<float> x;
        double rate = 44100.0;
        juce::String name;
        int64_t size() const { return (int64_t) x.size(); }
    };

    // the pitch fall 1 -> 0 over u = 0..1 by SHAPE (spec V2 6.2): FALL (CURVE 0 = straight .. 1 = very fast), S-CURVE, SLOW START, TWO STAGE
    inline float pitchFall (float u, float curve)
    {
        u = std::clamp (u, 0.f, 1.f);
        const float k = 0.01f + 9.99f * std::clamp (curve, 0.f, 1.f), e = std::exp (-k);
        return (std::exp (-k * u) - e) / (1.f - e);
    }
    inline float pitchShape (int shape, float u, float curve)
    {
        u = std::clamp (u, 0.f, 1.f);
        switch (shape)
        {
            case 1: { const float a = 1.f + 5.f * curve, p = std::pow (u, a), q = std::pow (1.f - u, a); return 1.f - p / std::max (1.0e-9f, p + q); }   // S-CURVE
            case 2: return 1.f - std::pow (u, 1.f + 6.f * curve);                                                                                  // SLOW START (holds, then drops)
            case 4: return 1.f - u;                                                                                                                 // LINEAR (in semitones: the OPS drop)
            case 3: return 0.6f * pitchFall (std::min (1.f, u / 0.15f), curve) + 0.4f * (1.f - u);                                              // TWO STAGE (60 % drops in the first 15 %, the rest glides straight)
            default: return pitchFall (u, curve);
        }
    }

    // the per-lane source settings (read once per block)
    struct SrcParams
    {
        int type = 0, hybA = 0, hybB = 1, noise = 0;
        float tone = 0.5f, click = 0.5f, mix = 0.5f, nFreq = 3000.f, nWidth = 0.3f, smpStart = 0.f, rootHz = 32.7f, phase = 0.f;
        bool track = false, reverse = false;
        static SrcParams from (const Frame& f, int k)
        {
            using namespace lane;
            SrcParams p;
            p.type = f.idx (param (k, Source)); p.hybA = f.idx (src (k, HybA)); p.hybB = f.idx (src (k, HybB)); p.noise = f.idx (src (k, NoiseType));
            p.tone = f[src (k, Tone)]; p.click = f[src (k, Click)]; p.mix = f[src (k, HybMix)];
            p.nFreq = f[src (k, NoiseFreq)]; p.nWidth = f[src (k, NoiseWidth)]; p.smpStart = f[src (k, SmpStart)];
            p.track = f.on (src (k, SmpTrack)); p.reverse = f.on (src (k, SmpReverse));
            p.rootHz = 440.f * std::exp2 (((float) (f.idx (src (k, SmpRoot)) + noteBase) - 69.f) / 12.f);
            p.phase = f[param (k, Phase)] / 360.f;
            return p;
        }
    };

    // TPT state-variable filter (low / band)
    struct Svf
    {
        float g = 0.f, kq = 1.f, a1 = 0.f, a2 = 0.f, a3 = 0.f, ic1 = 0.f, ic2 = 0.f, lp = 0.f, bp = 0.f;
        void set (double hz, double fs, float q)
        {
            g = (float) std::tan (3.14159265358979 * std::clamp (hz, 10.0, fs * 0.45) / fs);
            kq = 1.f / std::max (0.3f, q);
            a1 = 1.f / (1.f + g * (g + kq)); a2 = g * a1; a3 = g * a2;
        }
        void tick (float x)
        {
            const float v3 = x - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
            ic1 = 2.f * v1 - ic1; ic2 = 2.f * v2 - ic2; lp = v2; bp = v1;
        }
        void reset() { ic1 = ic2 = lp = bp = 0.f; }
    };

    struct SourceState
    {
        double ph = 0.0, ph2 = 0.0, pos = 0.0; bool smpOn = false, smpDone = false;
        uint32_t rng = 1u;
        float pk[3] {}, hp = 0.f;
        Svf f1, f2;
        int64_t n = 0;
        void reset (float phase01, uint32_t seed)
        {
            ph = phase01 - std::floor (phase01); ph2 = ph; pos = 0.0; smpOn = smpDone = false; rng = seed | 1u; pk[0] = pk[1] = pk[2] = 0.f; hp = 0.f; f1.reset(); f2.reset(); n = 0;
        }
        float white() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return (float) (int32_t) rng * (1.f / 2147483648.f); }
        float pink()
        {
            const float w = white();
            pk[0] = 0.99765f * pk[0] + w * 0.0990460f; pk[1] = 0.96300f * pk[1] + w * 0.2965164f; pk[2] = 0.57000f * pk[2] + w * 1.0526913f;
            return (pk[0] + pk[1] + pk[2] + w * 0.1848f) * 0.35f;
        }
    };

    inline float polyBlep (double t, double dt)
    {
        if (t < dt) { t /= dt; return (float) (t + t - t * t - 1.0); }
        if (t > 1.0 - dt) { t = (t - 1.0) / dt; return (float) (t * t + t + t + 1.0); }
        return 0.f;
    }

    // ---- the blocks (ph = this sample's phase 0..1, ms = lane time)
    inline float s909 (const SrcParams& p, SourceState& s, double ph, float ms)
    {
        const float sn = (float) std::sin (6.283185307179586 * ph);
        const float tri = (float) (1.0 - 4.0 * std::abs (ph - 0.5));
        const float round = 0.15f + 0.6f * p.tone;                                   // TONE: how much of the rounded triangle
        const float body0 = (1.f - round) * sn + round * std::tanh (1.6f * tri) / std::tanh (1.6f);
        const float drive = 1.f + 3.f * p.tone;
        const float body = std::tanh (drive * body0) / std::tanh (drive);
        float clk = 0.f;
        if (ms < 12.f && p.click > 0.f)
        {
            const float w = s.white(); const float h = w - s.hp; s.hp = w;               // (a high-passed tick)
            clk = 2.f * p.click * std::exp (-ms / 1.2f) * (0.6f * h + 0.4f * (float) std::sin (6.283185307 * 1100.0 * ms * 0.001));
        }
        return body + clk;
    }
    inline float sBd (const SrcParams& p, double ph, float ms)
    {
        const double w = 6.283185307179586 * ph;
        const float x = (float) (std::sin (w) + p.tone * (0.45 * std::sin (2.0 * w) + 0.2 * std::sin (3.0 * w))) / (1.f + 0.5f * p.tone);
        const float knock = ms < 0.4f ? 1.2f * p.click * (float) std::sin (3.14159265 * ms / 0.4f) : 0.f;   // the analog knock
        return x + knock;
    }
    inline float sSine (const SrcParams& p, double ph)
    {
        // SHAPE: 50 % = a pure sine, left = towards a triangle (brighter, odd harmonics), right = driven (warmer, rounder top)
        const float sn = (float) std::sin (6.283185307179586 * ph);
        if (std::abs (p.tone - 0.5f) < 0.001f) return sn;
        if (p.tone < 0.5f)
        {
            double q = ph + 0.25; q -= std::floor (q);
            const float tri = (float) (1.0 - 4.0 * std::abs (q - 0.5));                // (in phase with the sine)
            const float m = (0.5f - p.tone) * 2.f;
            return (1.f - m) * sn + m * tri;
        }
        const float d = 1.f + 8.f * (p.tone - 0.5f) * 2.f;
        return std::tanh (d * sn) / std::tanh (d);
    }
    // NOISE (also used inside HYBRID): hz = the lane's pitch now, fs = the engine rate
    inline float sNoise (const SrcParams& p, SourceState& s, double hz, double fs, double ph, double ph2)
    {
        const bool upd = (s.n & 7) == 0;                                             // coefficients every 8 samples (on the lane's own count)
        switch (p.noise)
        {
            case lane::Tonal:
            {
                const float q = 2.f + 30.f * p.nWidth;
                if (upd) s.f1.set (hz, fs, q);
                s.f1.tick (s.white());
                const float bw = (float) hz / q;
                const float gain = std::min (200.f, std::sqrt ((float) fs * 0.5f / std::max (1.f, bw * 1.5708f)));
                return std::tanh (s.f1.bp * (1.f / q) * 2.f * gain * 0.6f);
            }
            case lane::Snare:
            {
                const float modes = 0.6f * (float) std::sin (6.283185307179586 * ph) + 0.4f * (float) std::sin (6.283185307179586 * ph2);
                const float q = 0.7f + 14.f * p.nWidth;
                if (upd) s.f1.set (p.nFreq, fs, q);
                s.f1.tick (s.white());
                const float nb = s.f1.bp / q * 2.f * std::sqrt (q) * 1.2f;
                return (1.f - p.tone) * modes + p.tone * nb;
            }
            default:
            {
                const float w = p.noise == lane::Pink ? s.pink() : s.white();
                if (p.nWidth < 0.02f)                                                // WIDTH 0 = a low-pass at FREQ (the colour)
                {
                    if (upd) s.f1.set (p.nFreq, fs, 0.707f);
                    s.f1.tick (w); return s.f1.lp * 1.3f;
                }
                const float q = 0.7f + 14.f * p.nWidth;
                if (upd) s.f1.set (p.nFreq, fs, q);
                s.f1.tick (w);
                return s.f1.bp / q * 2.f * std::sqrt (q) * 1.1f;
            }
        }
    }
    inline float sHalf (int which, const SrcParams& p, SourceState& s, double hz, double fs, double ph, double ph2, float ms)
    {
        const double dt = hz / fs;
        switch (which)
        {
            case lane::HSine:  return (float) std::sin (6.283185307179586 * ph);
            case lane::H909:   { SrcParams q = p; q.tone = 0.6f; return s909 (q, s, ph, ms); }
            case lane::HBd:    { SrcParams q = p; q.tone = 0.5f; return sBd (q, ph, ms); }
            case lane::HNoise: { SrcParams q = p; if (q.noise == lane::Snare) q.tone = 0.6f; return sNoise (q, s, hz, fs, ph, ph2); }
            case lane::HSaw:   return (float) (2.0 * ph - 1.0) - polyBlep (ph, dt);
            case lane::HSquare:
            {
                double t2 = ph + 0.5; t2 -= std::floor (t2);
                return (ph < 0.5 ? 1.f : -1.f) + polyBlep (ph, dt) - polyBlep (t2, dt);
            }
            default: return 0.f;
        }
    }
    inline float hermite (const std::vector<float>& x, double pos)
    {
        const int64_t n = (int64_t) x.size(), i = (int64_t) std::floor (pos);
        const float t = (float) (pos - (double) i);
        auto at = [&] (int64_t j) { return j >= 0 && j < n ? x[(size_t) j] : 0.f; };
        const float y0 = at (i - 1), y1 = at (i), y2 = at (i + 1), y3 = at (i + 2);
        const float c1 = 0.5f * (y2 - y0), c2 = y0 - 2.5f * y1 + 2.f * y2 - 0.5f * y3, c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * t + c2) * t + c1) * t + y1;
    }

    // one sample of the lane's source. hz = the lane's pitch (note + pitch engine + tune), shiftRatio = 2^(tune / 12) (SAMPLE without TRACK)
    inline float tick (const SrcParams& p, SourceState& s, double hz, double shiftRatio, double fs, float ms, const SampleData* smp)
    {
        const double ph = s.ph, ph2 = s.ph2;
        float x = 0.f;
        switch (p.type)
        {
            case lane::Sine:   x = sSine (p, ph); break;
            case lane::Tr909:  x = s909 (p, s, ph, ms); break;
            case lane::Bd:     x = sBd (p, ph, ms); break;
            case lane::Hybrid: x = (1.f - p.mix) * sHalf (p.hybA, p, s, hz, fs, ph, ph2, ms) + p.mix * sHalf (p.hybB, p, s, hz, fs, ph, ph2, ms); break;
            case lane::Noise:  x = sNoise (p, s, hz, fs, ph, ph2); break;
            case lane::Sample:
            {
                if (smp == nullptr || smp->size() < 4) break;
                const double n = (double) smp->size();
                if (s.smpDone) break;
                if (! s.smpOn) { s.smpOn = true; s.pos = p.reverse ? n - 1.0 - p.smpStart * n : p.smpStart * n; }
                const double step = (p.track ? hz / std::max (1.0, (double) p.rootHz) : shiftRatio) * smp->rate / fs;
                if (s.pos >= 0.0 && s.pos < n) x = hermite (smp->x, s.pos);
                // a start inside the audio gets a 1 ms fade in (never a click)
                if (p.smpStart > 0.0005f || p.reverse) x *= std::min (1.f, ms);
                s.pos += p.reverse ? -step : step;
                if (s.pos < -2.0 || s.pos >= n + 2.0) s.smpDone = true;
                break;
            }
            default: break;
        }
        s.ph += hz / fs; s.ph -= std::floor (s.ph);
        s.ph2 += hz * 1.593 / fs; s.ph2 -= std::floor (s.ph2);                         // (the 2nd drum mode: SNARE)
        ++s.n;
        return x;
    }
}
