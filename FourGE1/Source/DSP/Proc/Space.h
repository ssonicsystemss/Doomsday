#pragma once
// =====================================================================
//  4GE v1.0 - SPACE (KICK PROCESSING 5, 2026-12-20): a ROOM REVERB fed by the lanes' REVERB SENDs + STEREO (WIDTH, MONO BELOW),
//  and the per-lane WIDTH decorrelator. Pure DSP: memory is made in prepare(), nothing is allocated while playing.
//  REVERB = an 8-line feedback delay network (Householder mix, a low-pass per line = DAMPING, gains from DECAY = RT60), PRE-DELAY,
//  LOW CUT on its input (the sub never feeds the room), SIZE = the line lengths, WIDTH of the reverb, MIX = its level.
//  POSITION: PRE = added before the kick's EQ / DISTORTION (the room is distorted with the kick - the hardstyle "room" kick),
//  POST = added after the CLIPPER (a clean room).
//  STEREO: the whole kick in M / S: WIDTH (0 = mono, 1 = as is, 2 = wider); the side below MONO BELOW is removed (the sub stays mono).
//  LANE WIDTH: a decorrelated copy of the lane above ~150 Hz as the side (L + R = the lane: mono-safe).
//  Runs at the engine's 4x rate.
// =====================================================================
#include "../../Core/Params.h"
#include "Chain.h"
#include <vector>
#include <array>
#include <cmath>
#include <algorithm>

namespace g4::dsp::space
{
    struct Line
    {
        std::vector<float> buf; int w = 0;
        void make (int n) { buf.assign ((size_t) std::max (4, n), 0.f); w = 0; }
        float read (int d) const { int r = w - d; if (r < 0) r += (int) buf.size(); return buf[(size_t) r]; }
        void write (float v) { buf[(size_t) w] = v; if (++w >= (int) buf.size()) w = 0; }
        void clear() { std::fill (buf.begin(), buf.end(), 0.f); w = 0; }
    };

    struct Cook
    {
        bool on = false, pre = false, stereo = false;
        int preDelay = 0; std::array<int, 8> len {}; std::array<float, 8> g {};
        float damp = 1.f, mix = 0.f, rw = 1.f, width = 1.f;
        proc::Coef lowCut, monoHp; bool lowCutOn = false, monoOn = false;
    };
    inline constexpr double baseMs[8] { 31.13, 37.31, 41.87, 47.29, 53.93, 59.33, 67.73, 73.13 };
    inline proc::Coef highpass (double fs, double hz)
    {
        const double w = 2.0 * 3.14159265358979 * std::min (hz, fs * 0.45) / fs, c = std::cos (w), al = std::sin (w) / (2.0 * 0.7071);
        return proc::norm ((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al);
    }
    inline Cook cook (const Frame& f, double fs)
    {
        Cook c;
        c.on = f.on (P::spOn); if (! c.on) return c;
        c.pre = f.idx (P::spPos) == 0;
        const double size = 0.25 + 1.25 * std::clamp ((double) f[P::spSize], 0.0, 1.0);
        const double rt = std::max (0.05, f[P::spDecay] * 0.001);
        for (int i = 0; i < 8; ++i)
        {
            c.len[(size_t) i] = std::max (8, (int) std::lround (baseMs[i] * size * 0.001 * fs));
            c.g[(size_t) i] = (float) std::pow (10.0, -3.0 * (c.len[(size_t) i] / fs) / rt);
        }
        c.preDelay = (int) std::lround (std::clamp ((double) f[P::spPre], 0.0, 150.0) * 0.001 * fs);
        c.damp = (float) (1.0 - std::exp (-2.0 * 3.14159265358979 * std::clamp ((double) f[P::spDamp], 200.0, fs * 0.45) / fs));
        c.lowCutOn = f[P::spLowCut] > 21.f; if (c.lowCutOn) c.lowCut = highpass (fs, f[P::spLowCut]);
        c.mix = std::clamp (f[P::spMix], 0.f, 1.f);
        c.rw = std::clamp (f[P::spRWidth], 0.f, 1.f);
        c.width = std::clamp (f[P::spWidth], 0.f, 2.f);
        c.monoOn = f[P::spMono] > 21.f; if (c.monoOn) c.monoHp = highpass (fs, f[P::spMono]);
        c.stereo = std::abs (c.width - 1.f) > 0.001f || c.monoOn;
        return c;
    }

    class Reverb
    {
    public:
        void prepare (double fs)
        {
            const int maxLine = (int) std::ceil (baseMs[7] * 1.5 * 0.001 * fs) + 8;
            for (auto& l : lines) l.make (maxLine);
            preLine.make ((int) std::ceil (0.151 * fs) + 8);
            reset();
        }
        void reset()
        {
            for (auto& l : lines) l.clear();
            preLine.clear(); lp.fill (0.f); lc = {}; mixLast = -1.f;
        }
        // in = the send bus (mono); the wet signal is ADDED to L / R
        void process (const Cook& c, const float* in, float* L, float* R, int n)
        {
            if (lines[0].buf.empty()) return;
            const float m0 = mixLast < 0.f ? c.mix : mixLast, dm = (c.mix - m0) / (float) std::max (1, n);
            mixLast = c.mix;
            const float ins[8] { 0.35f, -0.35f, 0.35f, -0.35f, 0.35f, -0.35f, 0.35f, -0.35f };
            for (int i = 0; i < n; ++i)
            {
                float x = in[i];
                if (c.lowCutOn) x = lc.run (c.lowCut, x);
                preLine.write (x);
                x = c.preDelay > 0 ? preLine.read (c.preDelay + 1) : x;
                float v[8]; float sum = 0.f;
                for (int k = 0; k < 8; ++k)
                {
                    const float y = lines[(size_t) k].read (c.len[(size_t) k]);
                    lp[(size_t) k] += c.damp * (y - lp[(size_t) k]);
                    v[k] = lp[(size_t) k] * c.g[(size_t) k];
                    sum += v[k];
                }
                const float h = sum * (2.f / 8.f);
                for (int k = 0; k < 8; ++k) lines[(size_t) k].write (x * ins[k] + v[k] - h);
                const float l = (v[0] - v[1] + v[2] - v[3] + v[4] - v[5] + v[6] - v[7]);
                const float r = (v[0] + v[1] - v[2] - v[3] + v[4] + v[5] - v[6] - v[7]);
                const float mid = 0.5f * (l + r), side = 0.5f * (l - r) * c.rw;
                const float mix = m0 + dm * (float) (i + 1);
                L[i] += (mid + side) * mix; R[i] += (mid - side) * mix;
            }
        }
    private:
        std::array<Line, 8> lines; Line preLine;
        std::array<float, 8> lp {};
        proc::BqState lc;
        float mixLast = -1.f;
    };

    // STEREO on the whole kick: WIDTH + MONO BELOW (the side's lows removed)
    struct Stereo
    {
        proc::BqState hp;
        float wLast = -1.f;
        void reset() { hp = {}; wLast = -1.f; }
        void process (const Cook& c, float* L, float* R, int n)
        {
            if (! c.stereo) { wLast = c.width; return; }
            const float w0 = wLast < 0.f ? c.width : wLast, dw = (c.width - w0) / (float) std::max (1, n);
            wLast = c.width;
            for (int i = 0; i < n; ++i)
            {
                const float m = 0.5f * (L[i] + R[i]);
                float s = 0.5f * (L[i] - R[i]);
                if (c.monoOn) s = hp.run (c.monoHp, s);
                s *= w0 + dw * (float) (i + 1);
                L[i] = m + s; R[i] = m - s;
            }
        }
    };

    // LANE WIDTH: high-pass (~150 Hz, 2 x one-pole) -> 2 Schroeder all-passes = a decorrelated side
    struct Decor
    {
        Line a1, a2; int d1 = 1, d2 = 1; float hpA = 0.f, h1 = 0.f, h2 = 0.f, x1 = 0.f, x2 = 0.f;
        void prepare (double fs)
        {
            d1 = std::max (2, (int) std::lround (0.0023 * fs)); d2 = std::max (2, (int) std::lround (0.0041 * fs));
            a1.make (d1 + 2); a2.make (d2 + 2);
            hpA = (float) std::exp (-2.0 * 3.14159265358979 * 150.0 / fs);
            reset();
        }
        void reset() { a1.clear(); a2.clear(); h1 = h2 = x1 = x2 = 0.f; }
        float run (float x)
        {
            if (a1.buf.empty()) return 0.f;
            // 2 one-pole high-passes
            const float y1 = hpA * (h1 + x - x1); x1 = x; h1 = y1;
            const float y2 = hpA * (h2 + y1 - x2); x2 = y1; h2 = y2;
            auto ap = [] (Line& l, int d, float in) { const float z = l.read (d); const float o = -0.6f * in + z; l.write (in + 0.6f * o); return o; };
            return ap (a2, d2, ap (a1, d1, y2));
        }
    };
}
