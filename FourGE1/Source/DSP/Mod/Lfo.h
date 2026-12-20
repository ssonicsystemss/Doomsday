#pragma once
// =====================================================================
//  4GE v1.0 - LFO MODULATION (owner spec "4GE - LFO MODULATION SYSTEM", 2026-12-20, FourGE/LFO_MODULATION.md).
//  Every knob can carry LFOs and ENVs (right-click -> the LFO editor; an ENV = one drawn pass over TIME after each kick, unipolar). One LFO = a drawn shape (points + curves) + RATE (Hz, or a BPM
//  division in SYNC), AMOUNT (bipolar, of the knob's whole range), PHASE, DELAY, RETRIG (restart at every kick).
//  Pure DSP: no GUI, no files. A ModSet is built on the message thread (Presets/Mods.h) and only read here; the Runner applies it
//  to a copy of the parameter frame every 32 host samples (the engine re-reads its settings per call).
// =====================================================================
#include "../../Core/Params.h"
#include <vector>
#include <array>
#include <cmath>
#include <algorithm>

namespace g4::dsp::mod
{
    // ---- the drawn shape: points x 0..1 (first 0, last 1), y 0..1; curve = the bend of the segment that starts at the point
    struct Point { float x = 0.f, y = 0.5f, curve = 0.f; };
    inline float bend (float t, float curve)                       // 0 = straight, + = slow start, - = fast start
    {
        if (std::abs (curve) < 0.001f) return t;
        const float k = curve * 6.f;
        return (std::exp (k * t) - 1.f) / (std::exp (k) - 1.f);
    }
    inline float shapeAt (const std::vector<Point>& p, float x)
    {
        if (p.empty()) return 0.5f;
        if (x <= p.front().x) return p.front().y;
        for (size_t i = 0; i + 1 < p.size(); ++i)
            if (x <= p[i + 1].x)
            {
                const float w = std::max (1.0e-6f, p[i + 1].x - p[i].x);
                return p[i].y + (p[i + 1].y - p[i].y) * bend ((x - p[i].x) / w, p[i].curve);
            }
        return p.back().y;
    }
    // the ready shapes of the editor
    enum ShapeId : int { ShSine = 0, ShTriangle, ShSawDown, ShSawUp, ShSquare };
    inline std::vector<Point> preset (int id)
    {
        switch (id)
        {
            case ShTriangle: return { { 0.f, 0.5f, 0.f }, { 0.25f, 1.f, 0.f }, { 0.75f, 0.f, 0.f }, { 1.f, 0.5f, 0.f } };
            case ShSawDown:  return { { 0.f, 1.f, 0.f }, { 1.f, 0.f, 0.f } };
            case ShSawUp:    return { { 0.f, 0.f, 0.f }, { 1.f, 1.f, 0.f } };
            case ShSquare:   return { { 0.f, 1.f, 0.f }, { 0.499f, 1.f, 0.f }, { 0.5f, 0.f, 0.f }, { 0.999f, 0.f, 0.f }, { 1.f, 1.f, 0.f } };
            default:         return { { 0.f, 0.5f, -0.45f }, { 0.25f, 1.f, 0.45f }, { 0.5f, 0.5f, -0.45f }, { 0.75f, 0.f, 0.45f }, { 1.f, 0.5f, 0.f } };   // (close to a sine)
        }
    }

    // BPM divisions of a SYNC LFO: one cycle = this many beats
    inline const juce::StringArray& divNames() { static const juce::StringArray a { "4 BAR", "2 BAR", "1 BAR", "1/2", "1/4", "1/8", "1/16", "1/32", "1/4 T", "1/8 T", "1/16 T", "1/4 .", "1/8 ." }; return a; }
    inline double divBeats (int i)
    {
        static const double b[] { 16.0, 8.0, 4.0, 2.0, 1.0, 0.5, 0.25, 0.125, 2.0 / 3.0, 1.0 / 3.0, 1.0 / 6.0, 1.5, 0.75 };
        return b[std::clamp (i, 0, 12)];
    }

    // the ready shapes of an ENV (drawn over its TIME, 0 = start of the hit)
    enum EnvShapeId : int { EnvDecay = 0, EnvAttackDecay, EnvRise, EnvPluck, EnvHoldDrop };
    inline std::vector<Point> envPreset (int id)
    {
        switch (id)
        {
            case EnvAttackDecay: return { { 0.f, 0.f, 0.f }, { 0.12f, 1.f, -0.5f }, { 1.f, 0.f, 0.f } };
            case EnvRise:        return { { 0.f, 0.f, 0.3f }, { 1.f, 1.f, 0.f } };
            case EnvPluck:       return { { 0.f, 1.f, -0.85f }, { 0.35f, 0.f, 0.f }, { 1.f, 0.f, 0.f } };
            case EnvHoldDrop:    return { { 0.f, 1.f, 0.f }, { 0.4f, 1.f, -0.5f }, { 0.7f, 0.f, 0.f }, { 1.f, 0.f, 0.f } };
            default:             return { { 0.f, 1.f, -0.6f }, { 1.f, 0.f, 0.f } };
        }
    }

    struct Lfo
    {
        int target = -1;                         // the parameter index (P::)
        bool env = false;                        // ENV: one pass of the drawn shape over TIME after each kick (unipolar 0..1), then it holds the end
        float timeMs = 300.f;                    // ENV: its length (FREE); in SYNC = div beats
        float amount = 0.5f;                     // -1..1 of the knob's whole range (normalised)
        bool sync = false; float rateHz = 2.f; int div = 4;
        float phase = 0.f;                       // 0..1 (the editor shows degrees)
        float delayMs = 0.f;                     // after each kick: no modulation for this long, then the LFO starts
        bool retrig = true;                      // restart the cycle at every kick (else it runs freely)
        juce::NormalisableRange<float> range;    // the target's range (normalised <-> real)
        std::array<float, 257> table {};         // the baked shape (0..1), 256 steps + the wrap point
        void bake (const std::vector<Point>& pts) { for (int i = 0; i <= 256; ++i) table[(size_t) i] = std::clamp (shapeAt (pts, (float) i / 256.f), 0.f, 1.f); }
        float shape (double u) const
        {
            u -= std::floor (u);
            const double x = u * 256.0; const int i = (int) x; const float t = (float) (x - i);
            return table[(size_t) i] + (table[(size_t) i + 1] - table[(size_t) i]) * t;
        }
        // the bipolar value -1..1 now. tHit = seconds since the last kick, tFree = seconds the plugin has run, beats = the host beat position
        float value (double tHit, double tFree, double bpm, double beats, bool haveBeats) const
        {
            const double d = delayMs * 0.001;
            if (env)
            {
                const double len = std::max (0.001, sync ? divBeats (div) * 60.0 / std::max (20.0, bpm) : timeMs * 0.001);
                const double u = std::clamp ((tHit - d) / len, 0.0, 1.0) * 256.0;
                const int i = std::min (255, (int) u); const float t = (float) (u - i);
                return table[(size_t) i] + (table[(size_t) i + 1] - table[(size_t) i]) * t;
            }
            if (tHit < d) return 0.f;
            double cycles;
            const double hz = sync ? bpm / 60.0 / divBeats (div) : (double) rateHz;
            if (retrig) cycles = (tHit - d) * hz;
            else if (sync && haveBeats) cycles = beats / divBeats (div);
            else cycles = tFree * hz;
            return 2.f * shape (cycles + phase) - 1.f;
        }
    };
    struct ModSet { std::vector<Lfo> lfos; };

    // applies a ModSet to the parameter frame in 32-sample steps around the engine's process() calls. The steps sit on a fixed
    // 32-sample grid that restarts at every kick, and a step's values are kept until the next grid point (also across host
    // blocks): the same sound with any host block size, every retriggered kick the same.
    struct Runner
    {
        static constexpr int stepN = 32;
        Frame mf;                                // the modulated copy of the frame (the current step)
        double sinceHit = 1.0e9, freeT = 0.0;    // (seconds; no kick yet = far away)
        int64_t count = 0;                       // samples since the last kick / the start (the step grid)
        bool valid = false;
        void hit() { sinceHit = 0.0; count = 0; valid = false; }
        // process (const Frame&, int start, int n) - the engine call; beats0 = the host beat at sample 'start' (haveBeats false = none)
        template <typename Fn>
        void run (const Frame& base, const ModSet* ms, double fs, double bpm, double beats0, bool haveBeats, int start, int n, Fn&& process)
        {
            const double dt = 1.0 / fs;
            if (ms == nullptr || ms->lfos.empty())
            {
                process (base, start, n);
                sinceHit += n * dt; freeT += n * dt; count += n; valid = false;
                return;
            }
            for (int pos = 0; pos < n;)
            {
                const int len = std::min ((int) (stepN - count % stepN), n - pos);
                if (! valid || count % stepN == 0)
                {
                    const double beats = beats0 + pos * dt * bpm / 60.0;
                    mf = base;
                    for (const auto& l : ms->lfos)
                    {
                        const float v = l.value (sinceHit, freeT, bpm, beats, haveBeats);
                        const float nrm = std::clamp (l.range.convertTo0to1 (std::clamp (mf[l.target], l.range.start, l.range.end)) + l.amount * v, 0.f, 1.f);
                        mf[l.target] = l.range.convertFrom0to1 (nrm);
                    }
                    valid = true;
                }
                process (mf, start + pos, len);
                sinceHit += len * dt; freeT += len * dt; count += len;
                pos += len;
            }
        }
    };
}
