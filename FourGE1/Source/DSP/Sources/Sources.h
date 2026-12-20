#pragma once
// =====================================================================
//  4GE v1.0 - BASIC GENERATORS (owner 2026-12-20: "basic generatory rozwiniete o efekty i modulacje", simple and logical).
//  Pure DSP: no files, no GUI, no allocation. One SourceState per lane per voice; tick() = one sample at the engine rate (4x).
//  Deterministic (a fixed noise seed per lane). The character of a kick comes from the lane's PITCH / ENVELOPE + its FX chain,
//  never from a hidden ready-made drum inside the generator.
//    SINE      a sine; SHAPE 50 % = pure, left = towards a triangle, right = driven (rounder, louder top)
//    TRIANGLE  a triangle (in phase with the sine)
//    SAW       a band-limited saw (PolyBLEP)
//    SQUARE    a band-limited pulse; SHAPE = pulse width (50 % = square)
//    NOISE     WHITE / PINK; FREQ = colour, WIDTH 0 = a low-pass at FREQ, up = a narrower band around FREQ
//    SAMPLE    the lane's own sample (mono, Hermite), START, REVERSE, TRACK = follows the pitch from its ROOT note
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
        int type = 0, noise = 0;
        float tone = 0.5f, nFreq = 3000.f, nWidth = 0.3f, smpStart = 0.f, rootHz = 32.7f, phase = 0.f;
        bool track = false, reverse = false;
        static SrcParams from (const Frame& f, int k)
        {
            using namespace lane;
            SrcParams p;
            p.type = f.idx (param (k, Source)); p.noise = f.idx (src (k, NoiseType));
            p.tone = f[src (k, Tone)];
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
        double ph = 0.0, pos = 0.0; bool smpOn = false, smpDone = false;
        uint32_t rng = 1u;
        float pk[3] {};
        Svf f1;
        int64_t n = 0;
        void reset (float phase01, uint32_t seed)
        {
            ph = phase01 - std::floor (phase01); pos = 0.0; smpOn = smpDone = false; rng = seed | 1u; pk[0] = pk[1] = pk[2] = 0.f; f1.reset(); n = 0;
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

    // ---- the generators (ph = this sample's phase 0..1)
    inline float sSine (const SrcParams& p, double ph)
    {
        // SHAPE: 50 % = a pure sine, left = towards a triangle (brighter, odd harmonics), right = driven (warmer, rounder top)
        const float sn = (float) std::sin (6.283185307179586 * ph);
        if (std::abs (p.tone - 0.5f) < 0.001f) return sn;
        if (p.tone < 0.5f)
        {
            const float tri = (float) (1.0 - 4.0 * std::abs ((ph + 0.25 - std::floor (ph + 0.25)) - 0.5));
            const float m = (0.5f - p.tone) * 2.f;
            return (1.f - m) * sn + m * tri;
        }
        const float d = 1.f + 8.f * (p.tone - 0.5f) * 2.f;
        return std::tanh (d * sn) / std::tanh (d);
    }
    inline float sTri (double ph)
    {
        double q = ph + 0.25; q -= std::floor (q);
        return (float) (1.0 - 4.0 * std::abs (q - 0.5));                              // (in phase with the sine)
    }
    inline float sSaw (double ph, double dt) { return (float) (2.0 * ph - 1.0) - polyBlep (ph, dt); }
    inline float sSquare (const SrcParams& p, double ph, double dt)
    {
        const double w = 0.05 + 0.9 * std::clamp ((double) p.tone, 0.0, 1.0);           // SHAPE = pulse width
        double t2 = ph + (1.0 - w); t2 -= std::floor (t2);
        const float x = (ph < w ? 1.f : -1.f) + polyBlep (ph, dt) - polyBlep (t2, dt);
        return x - (float) (2.0 * w - 1.0);                                            // (no DC at a narrow width)
    }
    // NOISE: WHITE / PINK through a low-pass (WIDTH 0) or a band (WIDTH up) at FREQ
    inline float sNoise (const SrcParams& p, SourceState& s, double fs)
    {
        const bool upd = (s.n & 7) == 0;                                             // coefficients every 8 samples (on the lane's own count)
        const float w = p.noise == lane::Pink ? s.pink() : s.white();
        if (p.nWidth < 0.02f)
        {
            if (upd) s.f1.set (p.nFreq, fs, 0.707f);
            s.f1.tick (w); return s.f1.lp * 1.3f;
        }
        const float q = 0.7f + 14.f * p.nWidth;
        if (upd) s.f1.set (p.nFreq, fs, q);
        s.f1.tick (w);
        return s.f1.bp / q * 2.f * std::sqrt (q) * 1.1f;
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
        const double ph = s.ph, dt = hz / fs;
        float x = 0.f;
        switch (p.type)
        {
            case lane::Sine:     x = sSine (p, ph); break;
            case lane::Triangle: x = sTri (ph); break;
            case lane::Saw:      x = sSaw (ph, dt); break;
            case lane::Square:   x = sSquare (p, ph, dt); break;
            case lane::Noise:    x = sNoise (p, s, fs); break;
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
        s.ph += dt; s.ph -= std::floor (s.ph);
        ++s.n;
        return x;
    }
}
