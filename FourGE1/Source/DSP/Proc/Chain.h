#pragma once
// =====================================================================
//  4GE v1.0 - PROCESSING (stage 4, spec V2 7 + 9). Pure DSP, no allocation: coefficients are cooked once per block (cookLane /
//  cookKick), the per-sample state lives with its owner (per voice per lane for the lane chain, in the engine for KICK PROCESSING).
//  Runs at the engine's 4x rate, so the shapers alias little.
//  LANE CHAIN (owner spec LANES SYSTEM): EQ -> DISTORTION MODULE (3 stages, Distortion.h) -> CLIP (each with its own ON).
//  (POST EQ / DISTORTION 2 / ASYMMETRIC DRIVE and the old one-knob DISTORTION are retired: registered, never run.)
//  KICK PROCESSING: EQ -> DISTORTION -> SATURATION -> CLIPPER on the stereo sum.
// =====================================================================
#include "../../Core/Params.h"
#include "Distortion.h"
#include <cmath>
#include <algorithm>

namespace g4::dsp::proc
{
    inline float dbGain (float db) { return std::pow (10.f, db / 20.f); }

    // ---- RBJ biquad (TDF II, double state: 30 Hz bells at 192 kHz stay clean)
    struct Coef { double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0; };
    struct BqState
    {
        double z1 = 0, z2 = 0;
        float run (const Coef& c, float xin)
        {
            const double x = xin, y = c.b0 * x + z1;
            z1 = c.b1 * x - c.a1 * y + z2; z2 = c.b2 * x - c.a2 * y;
            return (float) y;
        }
    };
    inline Coef norm (double b0, double b1, double b2, double a0, double a1, double a2) { return { b0 / a0, b1 / a0, b2 / a0, a1 / a0, a2 / a0 }; }
    inline Coef bell (double fs, double hz, double q, double db)
    {
        const double A = std::pow (10.0, db / 40.0), w = 2.0 * 3.14159265358979 * std::min (hz, fs * 0.45) / fs, al = std::sin (w) / (2.0 * q), c = std::cos (w);
        return norm (1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
    }
    inline Coef shelf (double fs, double hz, double db, bool high)
    {
        const double A = std::pow (10.0, db / 40.0), w = 2.0 * 3.14159265358979 * hz / fs, c = std::cos (w), al = std::sin (w) / 2.0 * std::sqrt (2.0);   // S = 1
        const double sA = 2.0 * std::sqrt (A) * al;
        if (! high) return norm (A * ((A + 1) - (A - 1) * c + sA), 2 * A * ((A - 1) - (A + 1) * c), A * ((A + 1) - (A - 1) * c - sA),
                                 (A + 1) + (A - 1) * c + sA, -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - sA);
        return norm (A * ((A + 1) + (A - 1) * c + sA), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - sA),
                     (A + 1) - (A - 1) * c + sA, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - sA);
    }
    inline constexpr double lowShelfHz = 100.0, highShelfHz = 5000.0;

    // ---- 3-band EQ: LOW shelf 100 Hz, MID bell (FREQ / GAIN / Q), HIGH shelf 5 kHz - a band at 0 dB is skipped
    struct EqCook { bool on = false, lo = false, mid = false, hi = false; Coef l, m, h; };
    struct EqState { BqState l, m, h; float run (const EqCook& c, float x) { if (c.lo) x = l.run (c.l, x); if (c.mid) x = m.run (c.m, x); if (c.hi) x = h.run (c.h, x); return x; } };
    inline EqCook cookEq (double fs, bool on, float low, float freq, float gain, float q, float high)
    {
        EqCook c; c.on = on; if (! on) return c;
        c.lo = std::abs (low) > 0.01f;  if (c.lo)  c.l = shelf (fs, lowShelfHz, low, false);
        c.mid = std::abs (gain) > 0.01f; if (c.mid) c.m = bell (fs, freq, std::max (0.05f, q), gain);
        c.hi = std::abs (high) > 0.01f; if (c.hi)  c.h = shelf (fs, highShelfHz, high, true);
        c.on = c.lo || c.mid || c.hi;
        return c;
    }

    // ---- DISTORTION (spec V2 7.3): SOFT CLIP / HARD CLIP / SATURATION / WAVESHAPE / DRIVE
    inline float shape (int type, float x)
    {
        switch (type)
        {
            case lane::DHard:  return std::clamp (x, -1.f, 1.f);
            case lane::DSat:   { const float u = std::clamp (x, -1.5f, 1.5f) / 1.5f; return 1.5f * u - 0.5f * u * u * u; }        // cubic, warm, few highs
            case lane::DShape: return std::sin (1.5707963f * x);                                                                   // sine fold: the drive folds over
            case lane::DDrive: return std::copysign (1.f - std::exp (-std::abs (x) * 1.3f), x) * 1.2f;                             // fuzz: hard knee, thick
            default:           return std::tanh (x);
        }
    }
    struct DistCook { bool on = false; int type = 0; float drive = 1.f, wet = 1.f, dry = 0.f, out = 1.f; };
    inline DistCook cookDist (bool on, int type, float driveDb, float mix, float outDb)
    {
        DistCook c; c.on = on; c.type = type; c.drive = dbGain (driveDb); c.wet = mix * dbGain (outDb); c.dry = 1.f - mix; return c;
    }
    inline float runDist (const DistCook& c, float x) { return c.dry * x + c.wet * shape (c.type, c.drive * x); }

    // ---- ASYMMETRIC DRIVE (spec V2 7.5): tanh around a bias = EVEN harmonics; the bias offset and the slow DC are taken out
    struct AsymCook { bool on = false; float drive = 1.f, bias = 0.f, off = 0.f, out = 1.f, dcA = 0.9995f; };
    struct AsymState { float x1 = 0.f, y1 = 0.f; };
    inline AsymCook cookAsym (double fs, bool on, float driveDb, float even, float outDb)
    {
        AsymCook c; c.on = on; c.drive = dbGain (driveDb); c.bias = 0.9f * even; c.off = std::tanh (c.bias); c.out = dbGain (outDb) / std::max (0.3f, 1.f - 0.5f * even);
        c.dcA = (float) std::exp (-2.0 * 3.14159265358979 * 8.0 / fs);
        return c;
    }
    inline float runAsym (const AsymCook& c, AsymState& s, float x)
    {
        const float y = std::tanh (c.drive * x + c.bias) - c.off;
        const float h = y - s.x1 + c.dcA * s.y1; s.x1 = y; s.y1 = h;                     // DC blocker 8 Hz
        return h * c.out;
    }

    // ---- CLIPPER (spec V2 7.6): ceiling, KNEE 0 = hard, 1 = soft from half the ceiling
    struct ClipCook { bool on = false; float ceil = 1.f, knee = 0.f; };
    inline ClipCook cookClip (bool on, float ceilDb, float knee) { ClipCook c; c.on = on; c.ceil = dbGain (ceilDb); c.knee = std::clamp (knee, 0.f, 1.f); return c; }
    inline float runClip (const ClipCook& c, float x)
    {
        const float a = std::abs (x), t = c.ceil * (1.f - 0.5f * c.knee);
        if (a <= t) return x;
        if (c.knee <= 0.001f) return std::copysign (c.ceil, x);
        const float r = c.ceil - t;
        return std::copysign (t + r * std::tanh ((a - t) / r), x);
    }

    // ---- one lane's chain
    struct LaneCook { bool any = false; EqCook pre; dist::ModCook d; ClipCook cl; };
    struct LaneChainState { EqState pre; dist::ModState d; dist::Alignment align; void reset() { *this = {}; } };
    inline LaneCook cookLane (const Frame& f, int k, double fs, const dist::CurveSet* curves = nullptr, dist::ShapeCache* caches = nullptr, dist::ModuleCookCache* moduleCache = nullptr)
    {
        using namespace lane;
        auto p = [&] (int fld) { return f[lane::proc (k, fld)]; };
        auto on = [&] (int fld) { return f.on (lane::proc (k, fld)); };
        LaneCook c;
        c.pre  = cookEq (fs, on (PeqOn), p (PeqLow), p (PeqFreq), p (PeqGain), p (PeqQ), p (PeqHigh));
        c.d    = moduleCache != nullptr ? moduleCache->get (f, k, fs, curves, caches) : dist::cookModule (f, k, fs, curves, caches);
        c.cl   = cookClip (on (ClOn), p (ClCeil), p (ClSoft));
        c.any = c.pre.on || c.d.on || c.cl.on;
        return c;
    }
    inline float runLane (const LaneCook& c, LaneChainState& s, float x)
    {
        if (c.pre.on)  x = s.pre.run (c.pre, x);
        if (c.d.on)    x = dist::run (c.d, s.d, x);
        if (c.cl.on)   x = runClip (c.cl, x);
        return s.align.run (c.d, x);
    }

    // ---- SATURATION (KICK PROCESSING 3): TAPE / TUBE / TRANSFORMER / SOFT. DRIVE (dB), CHARACTER (per type: TAPE = AGE = head
    //      bump + high loss + a little asymmetry, TUBE = BIAS = even harmonics, TRANSFORMER = LOW = the lows saturate harder, SOFT =
    //      none), MIX, OUTPUT, AUTO GAIN. Level-matched at 0.7 (loud parts squash, quiet parts stay) - SOFT is the old one-knob tanh.
    namespace sat
    {
        enum Type : int { Tape = 0, Tube, Transformer, Soft };
        inline const char* charName (int t) { return t == Tape ? "AGE" : t == Tube ? "BIAS" : t == Transformer ? "LOW" : nullptr; }
        inline float shape (int t, float x, float ch)
        {
            switch (t)
            {
                case Tape:
                {
                    const float b = 0.08f * ch;
                    auto core = [] (float v) { const float a = std::abs (v); return v / std::pow (1.f + std::pow (a, 2.2f), 1.f / 2.2f); };
                    return core (x + b) - core (b);
                }
                case Tube:
                {
                    const float k = 1.f + 2.f * ch;
                    return x >= 0.f ? 1.f - std::exp (-x) : (std::exp (k * x) - 1.f) / k;
                }
                default: return std::tanh (x);                                    // (TRANSFORMER: tanh after the low boost)
            }
        }
        struct Cook
        {
            bool on = false; int type = Soft;
            float g = 1.f, k = 1.f, ch = 0.5f, mix = 1.f, out = 1.f, lowDrive = 0.f, loA = 0.f, lpA = 1.f, dcA = 0.f, sm = 1.f;
            bool bumpOn = false, dc = false; Coef bump;
        };
        struct State
        {
            BqState bump; float lo = 0.f, lp = 0.f, dcX = 0.f, dcY = 0.f, gS = 1.f, kS = 1.f, mixS = 1.f, outS = 1.f; bool init = false;
        };
        inline float wet (const Cook& c, State& s, float x, float g, float k)
        {
            float v = x * g;
            if (c.type == Transformer) { s.lo += c.loA * (x - s.lo); v += s.lo * g * c.lowDrive; }
            float y = shape (c.type, v, c.ch) * k;
            if (c.type == Tape)
            {
                if (c.bumpOn) y = s.bump.run (c.bump, y);
                s.lp += c.lpA * (y - s.lp); y = s.lp;
            }
            if (c.dc) { const float o = y - s.dcX + c.dcA * s.dcY; s.dcX = y; s.dcY = o; y = o; }
            return y;
        }
        inline Cook cook (const Frame& f, double fs)
        {
            Cook c;
            c.on = f.on (P::kpSatOn); if (! c.on) return c;
            c.type = std::clamp (f.idx (P::ksType), 0, 3);
            c.ch = std::clamp (f[P::ksChar], 0.f, 1.f);
            c.g = dbGain (f[P::ksDrive]);
            c.lowDrive = c.type == Transformer ? 2.5f * c.ch : 0.f;
            c.loA = (float) (1.0 - std::exp (-2.0 * 3.14159265358979 * 180.0 / fs));
            const float ref = std::abs (shape (c.type, 0.7f * c.g * (1.f + c.lowDrive), c.ch));
            c.k = ref > 1.0e-6f ? 0.7f / ref : 1.f;
            if (c.type == Soft) c.k = 1.f / std::tanh (c.g * 0.7f) * 0.7f;                     // (exactly the old saturation)
            c.mix = std::clamp (f[P::ksMix], 0.f, 1.f);
            c.out = dbGain (f[P::ksOut]);
            c.bumpOn = c.type == Tape && c.ch > 0.01f;
            if (c.bumpOn) c.bump = bell (fs, 65.0, 0.9, 3.5 * c.ch);
            c.lpA = c.type == Tape ? (float) (1.0 - std::exp (-2.0 * 3.14159265358979 * (20000.0 - 14000.0 * c.ch) / fs)) : 1.f;
            c.dc = c.type == Tape || c.type == Tube;
            c.dcA = (float) std::exp (-2.0 * 3.14159265358979 * 5.0 / fs);
            c.sm = (float) (1.0 - std::exp (-1.0 / (fs * 0.005)));
            if (f.on (P::ksAuto))
            {
                // static AUTO GAIN: one cycle of a sine at 0.5 through the curve (no filters) - the same RMS out as in
                double a = 0.0, b = 0.0;
                for (int i = 0; i < 64; ++i)
                {
                    const float x = 0.5f * std::sin (6.2831853f * (i + 0.5f) / 64.f);
                    const float y = shape (c.type, x * c.g * (1.f + c.lowDrive), c.ch) * c.k;
                    a += x * x; b += y * y;
                }
                if (b > 1.0e-12) c.out *= (float) std::sqrt (a / b);
            }
            return c;
        }
        inline float run (const Cook& c, State& s, float x)
        {
            if (! s.init) { s.gS = c.g; s.kS = c.k; s.mixS = c.mix; s.outS = c.out; s.init = true; }
            s.gS += c.sm * (c.g - s.gS); s.kS += c.sm * (c.k - s.kS); s.mixS += c.sm * (c.mix - s.mixS); s.outS += c.sm * (c.out - s.outS);
            const float y = wet (c, s, x, s.gS, s.kS) * s.outS;
            return x + s.mixS * (y - x);
        }
    }

    // ---- KICK PROCESSING (stereo): EQ -> DISTORTION -> SATURATION -> CLIPPER
    struct KickCook { bool any = false; EqCook eq; dist::ModCook d; sat::Cook sat; ClipCook cl; };
    struct KickState { EqState eq[2]; dist::ModState d[2]; sat::State sat[2]; dist::Alignment align[2]; void reset() { *this = {}; } };
    inline KickCook cookKick (const Frame& f, double fs, const dist::CurveSet* curves = nullptr, dist::ShapeCache* caches = nullptr, dist::ModuleCookCache* moduleCache = nullptr)
    {
        KickCook c;
        c.eq = cookEq (fs, f.on (P::kpEqOn), f[P::kpEqLow], f[P::kpEqFreq], f[P::kpEqGain], f[P::kpEqQ], f[P::kpEqHigh]);
        c.d  = moduleCache != nullptr ? moduleCache->get (f, g4::dist::kickModule, fs, curves, caches) : dist::cookModule (f, g4::dist::kickModule, fs, curves, caches);      // GLOBAL DISTORTION = the same 3-stage module
        c.sat = sat::cook (f, fs);
        c.cl = cookClip (f.on (P::kpClOn), f[P::kpClCeil], 0.f);
        c.any = c.eq.on || c.d.on || c.sat.on || c.cl.on;
        return c;
    }
    inline void runKick (const KickCook& c, KickState& s, float* L, float* R, int n)
    {
        float* ch[2] { L, R };
        for (int k = 0; k < 2; ++k)
        {
            float* x = ch[k];
            for (int i = 0; i < n; ++i)
            {
                float y = x[i];
                if (c.eq.on) y = s.eq[k].run (c.eq, y);
                if (c.d.on)  y = dist::run (c.d, s.d[k], y);
                if (c.sat.on) y = sat::run (c.sat, s.sat[k], y);
                if (c.cl.on) y = runClip (c.cl, y);
                x[i] = s.align[k].run (c.d, y);
            }
        }
    }
}
