#pragma once
// =====================================================================
//  4GE LANES - OSC (owner 2026-12-04: "zwykly osc do lane i chce zeby z niego można było wykrecic wszystko co już mamy")
//  ONE plain oscillator; its chain (drive / clip / filters / EQ / reverb ...) is the lane's own FX rack, its envelope the lane's
//  ADSR or the drawn AMP curve. Per sample:
//    PITCH  END (note + lo_end) + START st held for HOLD, then falling over TIME (CURVE, the laneFall of the SINE lane)
//    WAVE   SINE -> TRIANGLE -> SAW -> SQUARE (PULSE WIDTH) morphed by WAVE 0..1, PolyBLEP edges; WARP = phase distortion
//    FM     a sine at RATIO x the pitch modulates the phase, its index fading over FM DECAY
//    UNISON 1 / 3 / 5 / 7 voices, DETUNE (cents, spread), WIDTH (voices panned L / R)
//    SUB    a sine an octave below (centre)   NOISE band noise at NOISE TONE fading over NOISE DECAY   DRIVE soft (tanh)
//  Pure DSP: settings = plain values (the lane cooks them from its frame per block); no allocation.
// =====================================================================
#include "LaneGen.h"
#include "../Tone/Biquad.h"
#include <array>
#include <cmath>
#include <cstdint>
#include <algorithm>

namespace fge::dsp::lanes
{
    struct OscSettings
    {
        float wave = 0.f, pw = 0.5f, warp = 0.f, phase01 = 0.f;
        float startSt = 36.f, timeMs = 40.f, curve = 0.5f, holdMs = 0.f, endSt = 0.f;
        float fm = 0.f, fmRatio = 2.f, fmDecayMs = 80.f;
        float noise = 0.f, noiseHz = 3000.f, noiseDecayMs = 30.f;
        int voices = 1; float detuneCt = 12.f, width = 0.5f;
        float subDb = -60.f, driveDb = 0.f;
    };

    class OscLane
    {
    public:
        void prepare (double rate) { fs = rate; }
        void reset (const OscSettings& s)
        {
            for (int v = 0; v < maxVoices; ++v) ph[(size_t) v] = std::fmod ((double) s.phase01 + (v == 0 ? 0.0 : 0.137 * v + 0.05 * v * v), 1.0);   // (unison: fixed spread, never random)
            subPh = s.phase01 * 0.5; fmPh = 0.0; seed = 0x9E3779B9u; bp.clear(); blk = 0;
        }
        void process (const OscSettings& s, float ms, float noteHz, float& outL, float& outR)
        {
            if (blk-- <= 0) { blk = 32; bp.bp (fs, std::clamp ((double) s.noiseHz, 40.0, fs * 0.4), 0.8); }
            // PITCH: hold the START, then the fall to the END
            const float u = (ms - s.holdMs) / std::max (1.f, s.timeMs);
            const float st = s.endSt + (s.startSt > 0.f ? s.startSt * (ms < s.holdMs ? 1.f : laneFall (u, s.curve)) : 0.f);
            const double hz = std::clamp ((double) noteHz * std::exp2 (st / 12.0), 5.0, fs * 0.45);
            // FM: a sine modulator, its index fading
            double pm = 0.0;
            if (s.fm > 0.f)
            {
                const double idx = 6.0 * s.fm * s.fm * std::exp (-ms / std::max (1.f, s.fmDecayMs));
                pm = idx * std::sin (6.283185307179586 * fmPh) / 6.283185307179586;
                fmPh += hz * s.fmRatio / fs; fmPh -= std::floor (fmPh);
            }
            const int nv = std::clamp (s.voices, 1, maxVoices);
            float l = 0.f, r = 0.f;
            for (int v = 0; v < nv; ++v)
            {
                const float spread = nv > 1 ? 2.f * (float) v / (float) (nv - 1) - 1.f : 0.f;       // -1 .. +1
                const double vhz = hz * std::exp2 ((double) (spread * s.detuneCt) / 1200.0);
                const double dt = std::min (0.45, vhz / fs);
                double p = ph[(size_t) v] + pm; p -= std::floor (p);
                const float y = shape (s, p, dt);
                ph[(size_t) v] += dt; ph[(size_t) v] -= std::floor (ph[(size_t) v]);
                const float pan = 0.5f + 0.5f * spread * s.width;                                    // 0 L .. 1 R
                l += y * std::sqrt (1.f - pan); r += y * std::sqrt (pan);
            }
            const float norm = 1.4142135f / std::sqrt ((float) nv);
            l *= norm * 0.7071f; r *= norm * 0.7071f;
            float c = 0.f;
            if (s.subDb > -59.9f)                                                                       // SUB: a sine an octave below
            {
                c += std::pow (10.f, s.subDb / 20.f) * (float) std::sin (6.283185307179586 * subPh);
                subPh += hz * 0.5 / fs; subPh -= std::floor (subPh);
            }
            if (s.noise > 0.f)                                                                          // NOISE: band noise, fading
            {
                seed = seed * 1664525u + 1013904223u;
                const float w = (float) (int32_t) seed * (1.f / 2147483648.f);
                c += 2.5f * s.noise * std::exp (-ms / std::max (1.f, s.noiseDecayMs)) * bp.tick (w);
            }
            l += c; r += c;
            if (s.driveDb > 0.01f)
            {
                const float g = std::pow (10.f, s.driveDb / 20.f), nd = std::tanh (std::min (g, 3.f));
                l = std::tanh (l * g) / nd; r = std::tanh (r * g) / nd;
            }
            outL = l; outR = r;
        }

    private:
        static float blep (double t, double dt)
        {
            if (t < dt) { t /= dt; return (float) (t + t - t * t - 1.0); }
            if (t > 1.0 - dt) { t = (t - 1.0) / dt; return (float) (t * t + t + t + 1.0); }
            return 0.f;
        }
        // WARP: phase distortion (the first half of the cycle squeezed into d) - and back, for the edges' positions
        static double warpOf (double p, double d) { return p < d ? 0.5 * p / d : 0.5 + 0.5 * (p - d) / (1.0 - d); }
        static double unwarp (double q, double d) { return q < 0.5 ? q * 2.0 * d : d + (q - 0.5) * 2.0 * (1.0 - d); }
        static float shape (const OscSettings& s, double p, double dt)
        {
            const double d = 0.5 * (1.0 - 0.94 * std::clamp ((double) s.warp, 0.0, 1.0));
            const double q = d != 0.5 ? warpOf (p, d) : p;
            const float m = std::clamp (s.wave, 0.f, 1.f) * 3.f;
            const int a = std::min (2, (int) m);
            const float f = m - (float) a;
            auto wave = [&] (int w) -> float
            {
                switch (w)
                {
                    case 0:  return (float) std::sin (6.283185307179586 * q);
                    case 1:  return (float) (1.0 - 4.0 * std::abs (std::fmod (q + 0.25, 1.0) - 0.5));
                    case 2:  return (float) (2.0 * q - 1.0) - blep (p, dt);                                          // SAW (edge at p = 0)
                    default:
                    {
                        const double pw = std::clamp ((double) s.pw, 0.05, 0.95);
                        const double e = d != 0.5 ? unwarp (pw, d) : pw;                                           // the falling edge
                        double t2 = p - e; t2 -= std::floor (t2);
                        return (q < pw ? 1.f : -1.f) + blep (p, dt) - blep (t2, dt);
                    }
                }
            };
            const float y0 = wave (a);
            return f > 0.0001f ? y0 + (wave (a + 1) - y0) * f : y0;
        }

        static constexpr int maxVoices = 7;
        double fs = 48000.0, subPh = 0.0, fmPh = 0.0;
        std::array<double, maxVoices> ph {};
        uint32_t seed = 0x9E3779B9u;
        int blk = 0;
        bq::Biquad bp;
    };
}
