#pragma once
// =====================================================================
//  4GE LANES (LANES_REWORK.md): the two simple lane generators that have no engine of their own yet
//    SINE  - a tone on the note (SUB / BASS / TONE): SINE / TRIANGLE / SAW / SQUARE, its own pitch fall (START st over TIME, CURVE),
//            HARMONICS = a soft drive inside the generator
//    NOISE - band noise (the millennium "cz", NOISE / CRACK layers): WHITE / PINK / CRUSHED, TONE = band centre, WIDTH, GRAIN
//  Pure DSP: no GUI / files; settings = plain values (the lane cooks them from its frame per block).
// =====================================================================
#include "../Tone/Biquad.h"
#include <cmath>
#include <cstdint>
#include <algorithm>

namespace fge::dsp::lanes
{
    struct SineSettings { int wave = 0; float startSt = 0.f, timeMs = 40.f, curve = 0.5f, harm = 0.f, phase01 = 0.f; };
    struct NoiseSettings { int type = 0; float toneHz = 2500.f, width = 0.6f, grain = 0.f; };

    // the pitch fall 1 -> 0 over u = 0..1: CURVE 0 = linear, 0.5 = exponential, 1 = very fast
    inline float laneFall (float u, float curve)
    {
        u = std::clamp (u, 0.f, 1.f);
        const float k = 0.5f + 9.5f * std::clamp (curve, 0.f, 1.f);
        const float e = std::exp (-k);
        return (std::exp (-k * u) - e) / (1.f - e);
    }

    class SineGen
    {
    public:
        void prepare (double rate) { fs = rate; }
        void reset (const SineSettings& s) { ph = s.phase01; }
        float process (const SineSettings& s, float ms, float noteHz)
        {
            const float st = s.startSt > 0.f ? s.startSt * laneFall (ms / std::max (1.f, s.timeMs), s.curve) : 0.f;
            const double hz = std::clamp ((double) noteHz * std::exp2 (st / 12.0), 5.0, fs * 0.45);
            const double p = ph; ph += hz / fs; ph -= std::floor (ph);
            float y;
            switch (s.wave)
            {
                case 1:  y = (float) (1.0 - 4.0 * std::abs (p - 0.5)); break;                                  // TRIANGLE
                case 2:  y = (float) (2.0 * p - 1.0); break;                                                    // SAW (4x oversampled)
                case 3:  y = p < 0.5 ? 1.f : -1.f; break;                                                       // SQUARE
                default: y = (float) std::sin (6.283185307179586 * p);                                          // SINE
            }
            if (s.harm > 0.f) { const float g = 1.f + 8.f * s.harm; y = std::tanh (g * y) / std::tanh (g); }   // HARMONICS
            return y;
        }
    private:
        double fs = 48000.0, ph = 0.0;
    };

    class NoiseGen
    {
    public:
        void prepare (double rate) { fs = rate; }
        void reset() { seed = 0x2545F491u; b0 = b1 = b2 = 0.f; held = 0.f; heldN = 0; hp.clear(); lp.clear(); blk = 0; }
        float process (const NoiseSettings& s)
        {
            if (blk-- <= 0)
            {
                blk = 32;
                const double c = std::clamp ((double) s.toneHz, 40.0, fs * 0.4), w = 1.0 + 6.0 * std::clamp ((double) s.width, 0.0, 1.0);
                hp.hp (fs, std::max (20.0, c / w), 0.7071); lp.lp (fs, std::min (fs * 0.45, c * w), 0.7071);
            }
            float x = white();
            if (s.type == 1) { b0 = 0.99765f * b0 + x * 0.0990460f; b1 = 0.96300f * b1 + x * 0.2965164f; b2 = 0.57000f * b2 + x * 1.0526913f; x = 0.25f * (b0 + b1 + b2 + x * 0.1848f); }   // PINK
            const bool crush = s.type == 2 || s.grain > 0.f;
            if (crush)                                                                                       // CRUSHED / GRAIN: sample and hold
            {
                const float g = s.type == 2 ? std::max (0.35f, s.grain) : s.grain;
                if (heldN-- <= 0) { heldN = (int) (g * g * fs / 1200.0); held = x; }
                x = s.type == 2 ? std::round (held * 4.f) / 4.f : held;
            }
            return lp.tick (hp.tick (x)) * 1.6f;
        }
    private:
        float white() { seed = seed * 1664525u + 1013904223u; return (float) (int32_t) seed * (1.f / 2147483648.f); }
        double fs = 48000.0;
        uint32_t seed = 0x2545F491u;
        float b0 = 0.f, b1 = 0.f, b2 = 0.f, held = 0.f;
        int heldN = 0, blk = 0;
        bq::Biquad hp, lp;
    };
}
