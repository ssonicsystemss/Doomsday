#pragma once
// =====================================================================
//  4GE v1.0 - DISTORTION MODULE (owner spec "4GE - DISTORTION MODULE", 2026-12-20, FourGE/DISTORTION_MODULE.md). Pure DSP.
//  One module = up to 3 serial STAGES (each: ON / TYPE / INPUT / DRIVE / MIX / OUTPUT / SYMMETRY / BIAS / CHARACTER + PRE and POST
//  filters) + OVERSAMPLING / DC BLOCKER / AUTO GAIN for the whole module. The same code runs in every lane (per voice) and in KICK
//  PROCESSING (per channel).
//  One stage:  x -> INPUT -> PRE HP / LP -> DRIVE -> SYMMETRY (positive / negative half gains) -> + BIAS -> curve -> - curve(BIAS)
//              -> DC blocker (5 Hz, only where the stage can make DC) -> POST HP / LP -> OUTPUT (x AUTO GAIN) ;  stage out = dry * (1 - MIX) + that * MIX
//  The engine runs at 4x the host rate, so OVERSAMPLING 4x = as it is (no latency), 8x = a local 2x up / down (half-band FIR),
//  2x / OFF = the stage runs at half / a quarter of the engine rate (more aliasing on purpose).
//  Real-time safe: no allocation, coefficients cooked per call (cookModule), the gains and filter frequencies glide per sample
//  (5 ms) so automation / LFOs never click. CUSTOM = a drawn curve baked into a table on the message thread (CurveSet).
// =====================================================================
#include "../../Core/Params.h"
#include <array>
#include <cmath>
#include <algorithm>

namespace g4::dsp::dist
{
    using namespace g4::dist;

    // ---- CUSTOM WAVESHAPER: input -1..+1 -> output, 512 segments (built off the audio thread)
    struct Table
    {
        static constexpr int size = 512;
        std::array<float, size + 1> y {};
        float eval (float x) const
        {
            const float pos = (std::clamp (x, -1.f, 1.f) + 1.f) * 0.5f * size;
            const int i = std::min (size - 1, (int) pos);
            const float fr = pos - (float) i;
            return y[(size_t) i] + fr * (y[(size_t) i + 1] - y[(size_t) i]);
        }
    };
    // every module's drawn curves (published like the LFO set: an immutable object read by the audio thread)
    struct CurveSet
    {
        std::array<Table, numModules * numStages> tables {};
        std::array<bool, numModules * numStages> has {}, odd {};                 // odd = y(-x) = -y(x): makes no DC (no DC blocker needed)
        const Table* get (int module, int s) const { const int i = module * numStages + s; return has[(size_t) i] ? &tables[(size_t) i] : nullptr; }
        bool isOdd (int module, int s) const { return odd[(size_t) (module * numStages + s)]; }
    };

    // ---- the curves (memoryless part). c = CHARACTER 0..1
    inline float tri (float z) { const float u = (z + 1.f) * 0.25f; return 4.f * std::abs (u - std::floor (u + 0.5f)) - 1.f; }    // triangle fold, period 4
    inline float softP (float v, float c)                                 // SOFT CLIP: x / (1 + |x|^p)^(1/p), KNEE: p 8 (tight) .. 1.2 (very soft)
    {
        const float p = 8.f - 6.8f * c, a = std::abs (v);
        return v / std::pow (1.f + std::pow (a, p), 1.f / p);
    }
    inline float shape (int algo, float v, float c, const Table* t)
    {
        switch (algo)
        {
            case Hard:      return std::clamp (v, -1.f, 1.f);
            case Soft:      return softP (v, c);
            case Tube:      // TUBE: a soft exponential top, a firmer bottom (EVEN harmonics grow with CHARACTER)
            {
                const float k = 1.f + 2.5f * c;
                return v >= 0.f ? 1.f - std::exp (-v) : std::tanh (v * k) / k * (1.f + 0.4f * c);
            }
            case Diode:     // DIODE: nearly straight then a sharp knee on top, the bottom clamps early (HARDNESS = an earlier clamp)
            {
                if (v >= 0.f) return v / std::pow (1.f + std::pow (v, 6.f), 1.f / 6.f);
                const float h = 0.55f - 0.4f * c;
                return -h * (1.f - std::exp (v / h));
            }
            case Overdrive: // OVERDRIVE: the soft quadratic knee (Schetzen) - clean when quiet, gritty when loud; HARDNESS -> a hard clip
            {
                const float a = std::abs (v);
                const float q = a < 1.f / 3.f ? 2.f * a : a < 2.f / 3.f ? (3.f - (2.f - 3.f * a) * (2.f - 3.f * a)) / 3.f : 1.f;
                return std::copysign ((1.f - c) * q + c * std::min (a, 1.f), v);
            }
            case Asym:      // ASYMMETRIC: the top = tanh, the bottom limited at NEG (CHARACTER 0 = the same as the top, 1 = clamped at -0.25)
            {
                if (v >= 0.f) return std::tanh (v);
                const float h = 1.f - 0.75f * c;
                return h * std::tanh (v / h);
            }
            case Foldback:  { const float t2 = 1.f - 0.75f * c; return t2 * tri (v / t2); }        // FOLDBACK: over the THRESHOLD the wave folds back
            case Rectify:   // RECTIFY: 0 = none, 50 % = half-wave, 100 % = full-wave (an octave up)
            {
                const float y = std::tanh (v);
                return y >= 0.f ? y : y * (1.f - 2.f * c);
            }
            case SineFold:  return std::sin (1.5707963f * v * (1.f + 2.f * c));                     // SINE FOLD: more FOLDS = more ripples
            case Custom:    return t != nullptr ? t->eval (v) : std::clamp (v, -1.f, 1.f);
            case Bitcrush:  { const float L = std::exp2 (15.f - 14.f * c * (2.f - c)); return std::round (std::tanh (v) * L) / L; }   // 16 .. 2 bits (50 % = 4.5)
            case Downsample: return std::clamp (v, -1.f, 1.f);                                       // (the hold is in the stage)
            case DigiCrush: { const float L = std::exp2 (11.f - 9.f * c); return std::round (tri (v) * L) / L; }   // fold + bits (+ the hold)
            default:        return std::clamp (v, -1.f, 1.f);
        }
    }
    // the rates of the sample-and-hold algorithms (Hz), CHARACTER = how far down
    inline float holdRate (int algo, float c)
    {
        if (algo == Downsample) return 44100.f * std::exp2 (-7.f * c);        // 44.1 kHz .. 345 Hz
        if (algo == DigiCrush)  return 22050.f * std::exp2 (-4.5f * c);       // 22 kHz .. 970 Hz
        return 0.f;
    }
    // which knobs an algorithm uses (the GUI hides the others): CHARACTER and its name
    inline const char* charName (int algo)
    {
        switch (algo)
        {
            case Soft: return "KNEE"; case Tube: return "EVEN"; case Diode: case Overdrive: return "HARDNESS"; case Asym: return "NEG";
            case Foldback: return "THRESH"; case Rectify: return "RECTIFY"; case SineFold: return "FOLDS"; case Bitcrush: return "BITS";
            case Downsample: return "RATE"; case DigiCrush: return "CRUSH"; default: return nullptr;
        }
    }

    // ---- the smooth curves as a table (cooked when TYPE / CHARACTER change): no pow / exp / tanh per sample
    inline bool cacheable (int algo) { return algo == Soft || algo == Tube || algo == Diode || algo == Asym || algo == Rectify; }
    struct ShapeCache
    {
        static constexpr int n = 1024; static constexpr float range = 16.f;      // input -16 .. +16, the ends held beyond
        int algo = -1; float ch = -2.f;
        std::array<float, n + 1> y {};
        void ensure (int a, float c)
        {
            if (a == algo && c == ch) return;
            algo = a; ch = c;
            for (int i = 0; i <= n; ++i) y[(size_t) i] = shape (a, -range + 2.f * range * (float) i / n, c, nullptr);
        }
        float eval (float w) const
        {
            const float p = (w + range) * (n / (2.f * range));
            if (p <= 0.f) return y[0];
            if (p >= (float) n) return y[n];
            const int i = (int) p; const float fr = p - (float) i;
            return y[(size_t) i] + fr * (y[(size_t) i + 1] - y[(size_t) i]);
        }
    };

    // ---- state-variable filter (TPT, Simper): HP / LP with resonance, stable under fast cutoff changes
    struct SvfCook { bool on = false; float g = 0.f, k = 1.414f; };
    struct SvfState
    {
        float ic1 = 0.f, ic2 = 0.f, g = -1.f;
        inline float run (const SvfCook& c, float sm, float x, bool high)
        {
            g = g < 0.f ? c.g : g + (c.g - g) * sm;
            const float a1 = 1.f / (1.f + g * (g + c.k)), a2 = g * a1, a3 = g * a2;
            const float v3 = x - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
            ic1 = 2.f * v1 - ic1; ic2 = 2.f * v2 - ic2;
            return high ? x - c.k * v1 - v2 : v2;
        }
    };
    inline SvfCook svf (double rate, float hz, float res, bool on)
    {
        SvfCook c; c.on = on;
        c.g = (float) std::tan (3.14159265358979 * std::min ((double) hz, rate * 0.45) / rate);
        c.k = 1.414f - 1.35f * std::clamp (res, 0.f, 1.f);                  // RES 0 = Butterworth, 1 = a strong peak
        return c;
    }

    // ---- one stage
    struct StageCook
    {
        bool on = false, dc = false; int algo = Soft; float in = 1.f, drive = 1.f, mix = 1.f, out = 1.f, symP = 1.f, symN = 1.f, bias = 0.f, biasOff = 0.f, ch = 0.5f;
        float holdInc = 0.f;
        SvfCook preHp, preLp, postHp, postLp;
        const Table* table = nullptr;
        const ShapeCache* cache = nullptr;
        float curve (float w) const { return cache != nullptr ? cache->eval (w) : shape (algo, w, ch, table); }
    };
    struct StageState
    {
        bool fresh = true;
        float in = 1.f, drive = 1.f, mix = 1.f, out = 1.f, symP = 1.f, symN = 1.f, bias = 0.f, biasOff = 0.f;
        SvfState preHp, preLp, postHp, postLp;
        float dcX = 0.f, dcY = 0.f, held = 0.f, ph = 1.f;
    };

    // ---- half-band FIR (31 taps, Blackman) as two polyphase halves: the 2x up / down of OVERSAMPLING 8x / 2x / OFF.
    //      h[15] = 0.5, the other odd-offset taps are 0 -> up = 16 taps + a delayed copy, down = 16 taps + a delayed copy
    struct HalfBand
    {
        static constexpr int taps = 31, mid = 15, half = 16;
        static const std::array<float, half>& even()          // h[0], h[2] .. h[30]
        {
            static const std::array<float, half> c = []
            {
                std::array<double, taps> r {}; double sum = 0.0;
                for (int i = 0; i < taps; ++i)
                {
                    const int n = i - mid;
                    const double sinc = n == 0 ? 0.5 : std::sin (3.14159265358979 * n * 0.5) / (3.14159265358979 * n);
                    const double w = 0.42 - 0.5 * std::cos (2.0 * 3.14159265358979 * i / (taps - 1)) + 0.08 * std::cos (4.0 * 3.14159265358979 * i / (taps - 1));
                    r[(size_t) i] = sinc * w; if (i % 2 == 0) sum += sinc * w;
                }
                std::array<float, half> e {};
                for (int t = 0; t < half; ++t) e[(size_t) t] = (float) (r[(size_t) (2 * t)] * 0.5 / sum);     // (the even taps sum to 0.5 = the centre tap: flat DC)
                return e;
            }();
            return c;
        }
    };
    // a short history, newest first (twice the length: no wrap in the inner loop)
    template <int N> struct Hist
    {
        std::array<float, 2 * N> b {}; int pos = 0;
        void push (float x) { pos = (pos + N - 1) % N; b[(size_t) pos] = x; b[(size_t) pos + N] = x; }
        float operator[] (int t) const { return b[(size_t) (pos + t)]; }       // t = 0 newest
        float fir (const std::array<float, N>& c) const { float s = 0.f; for (int t = 0; t < N; ++t) s += c[(size_t) t] * b[(size_t) (pos + t)]; return s; }
    };
    // 2x up: one sample in -> two out
    struct Up2 { Hist<HalfBand::half> x; void run (float in, float& a, float& b) { x.push (in); a = 2.f * x.fir (HalfBand::even()); b = x[7]; } };
    // 2x down: two samples in (a, then b) -> one out
    struct Down2 { Hist<HalfBand::half> hb; Hist<8> ha; float run (float a, float b) { ha.push (a); hb.push (b); return hb.fir (HalfBand::even()) + 0.5f * ha[7]; } };

    struct ModCook { bool on = false; int os = Os4; bool dc = true; double rate = 192000.0; float sm = 0.01f, dcA = 0.9998f; std::array<StageCook, numStages> st; };
    struct ModState
    {
        std::array<StageState, numStages> st {};
        Up2 up8; Down2 down8;                           // 8x
        Down2 dA, dB; Up2 uA, uB; int phA = 0, phB = 0; float qA[2] {}, qB[2] {}, prevA = 0.f, prevB = 0.f;   // 2x (A) and OFF (A + B)
        void reset() { *this = {}; }
    };

    // AUTO GAIN: how much louder / quieter the stage makes a sine at the level it usually gets (a lane: its generator at full scale
    // before the lane volume; KICK PROCESSING: the sum, about -6 dB) - static, no filters -> its inverse, -24 .. +12 dB
    inline float autoGain (const StageCook& c, float a)
    {
        constexpr int n = 64;
        double si = 0.0, so = 0.0;
        for (int i = 0; i < n; ++i)
        {
            const float x = a * std::sin (6.2831853f * (i + 0.5f) / n);
            float v = x * c.in * c.drive; v = v >= 0.f ? v * c.symP : v * c.symN;
            float y = shape (c.algo, v + c.bias, c.ch, c.table) - c.biasOff;
            if (c.algo == Bitcrush || c.algo == DigiCrush) y = std::clamp (v, -1.f, 1.f);       // (the quantizing is not loudness)
            si += (double) x * x; so += (double) y * y;
        }
        const double g = std::sqrt ((si + 1e-12) / (so + 1e-12));
        return (float) std::clamp (g, 0.063, 4.0);
    }

    // the module of one place (a lane slot or KICK PROCESSING) at the engine rate fs
    inline ModCook cookModule (const Frame& f, int module, double fs, const CurveSet* curves, ShapeCache* caches = nullptr)
    {
        ModCook m;
        m.on = f.on (onParam (module));
        if (! m.on) return m;
        m.os = std::clamp (f.idx (param (module, Os)), 0, 3);
        m.dc = f.on (param (module, Dc));
        static const double ratio[] { 0.25, 0.5, 1.0, 2.0 };
        m.rate = fs * ratio[m.os];
        m.sm = (float) (1.0 - std::exp (-1.0 / (0.005 * m.rate)));
        m.dcA = (float) std::exp (-2.0 * 3.14159265358979 * 5.0 / m.rate);
        const bool ag = f.on (param (module, Auto));
        bool any = false;
        for (int s = 0; s < numStages; ++s)
        {
            auto p = [&] (int fld) { return f[stage (module, s, fld)]; };
            auto& c = m.st[(size_t) s];
            c.on = f.on (stage (module, s, SOn));
            if (! c.on) continue;
            any = true;
            c.algo = std::clamp (f.idx (stage (module, s, SType)), 0, NumAlgos - 1);
            c.in = std::pow (10.f, p (SIn) / 20.f); c.drive = std::pow (10.f, p (SDrive) / 20.f);
            c.mix = std::clamp (p (SMix), 0.f, 1.f); c.out = std::pow (10.f, p (SOut) / 20.f);
            const float sym = std::clamp (p (SSym), -1.f, 1.f);
            c.symP = std::exp2 (2.f * sym); c.symN = std::exp2 (-2.f * sym);            // +-12 dB more drive on one half, less on the other
            c.bias = std::clamp (p (SBias), -1.f, 1.f) * 0.8f;
            c.ch = std::clamp (p (SChar), 0.f, 1.f);
            c.table = c.algo == Custom && curves != nullptr ? curves->get (module, s) : nullptr;
            if (caches != nullptr && cacheable (c.algo)) { caches[s].ensure (c.algo, c.ch); c.cache = &caches[s]; }
            c.biasOff = c.curve (c.bias);
            // the DC blocker works only where the stage can make DC (an asymmetric curve, SYMMETRY, BIAS, a drawn curve): a symmetric
            // clip keeps its flat tops (a 5 Hz high-pass tilts them, +17 % peaks seen on a clipped 55 Hz sine)
            c.dc = m.dc && (c.algo == Tube || c.algo == Diode || c.algo == Asym || c.algo == Rectify || (c.algo == Custom && ! (curves != nullptr && curves->isOdd (module, s)))
                            || std::abs (sym) > 0.001f || std::abs (c.bias) > 0.0005f);
            const float hr = holdRate (c.algo, c.ch);
            c.holdInc = hr > 0.f ? (float) (hr / m.rate) : 0.f;
            c.preHp  = svf (m.rate, p (SPreHp),  p (SPreRes),  p (SPreHp)  > 20.5f);
            c.preLp  = svf (m.rate, p (SPreLp),  p (SPreRes),  p (SPreLp)  < 19900.f);
            c.postHp = svf (m.rate, p (SPostHp), p (SPostRes), p (SPostHp) > 20.5f);
            c.postLp = svf (m.rate, p (SPostLp), p (SPostRes), p (SPostLp) < 19900.f);
            if (ag) c.out *= autoGain (c, module == kickModule ? 0.5f : 1.f);
        }
        m.on = any;
        return m;
    }

    // The control runner may call us every 32 host samples, even if a macro/LFO moves
    // an unrelated parameter. Reuse the exact cooked values (including AUTO GAIN) in
    // that case. No approximation, allocation or DSP state reset.
    // Each cache belongs to one module in one engine. CUSTOM is always recooked:
    // its immutable curve snapshot can be replaced between audio callbacks.
    struct ModuleCookCache
    {
        ModCook value;
        std::array<float, blockSize> key {};
        double rate = 0.0;
        int previousModule = -1;
        ShapeCache* previousShapes = nullptr;
        bool valid = false;

        ModCook get (const Frame& f, int module, double fs, const CurveSet* curves, ShapeCache* shapes)
        {
            if (! f.on (onParam (module))) return {};
            const auto first = f.v.begin() + base (module);
            if (valid && rate == fs && previousModule == module && previousShapes == shapes
                && std::equal (key.begin(), key.end(), first))
                return value;

            value = cookModule (f, module, fs, curves, shapes);
            std::copy_n (first, blockSize, key.begin());
            rate = fs; previousModule = module; previousShapes = shapes;
            valid = true;
            for (const auto& stage : value.st)
                if (stage.on && stage.algo == Custom) { valid = false; break; }
            return value;
        }
    };

    inline float runStage (const StageCook& c, StageState& s, float sm, float dcA, float x)
    {
        if (s.fresh)
        {
            s.fresh = false;
            s.in = c.in; s.drive = c.drive; s.mix = c.mix; s.out = c.out; s.symP = c.symP; s.symN = c.symN; s.bias = c.bias; s.biasOff = c.biasOff;
        }
        else
        {
            s.in += (c.in - s.in) * sm; s.drive += (c.drive - s.drive) * sm; s.mix += (c.mix - s.mix) * sm; s.out += (c.out - s.out) * sm;
            s.symP += (c.symP - s.symP) * sm; s.symN += (c.symN - s.symN) * sm; s.bias += (c.bias - s.bias) * sm; s.biasOff += (c.biasOff - s.biasOff) * sm;
        }
        float u = x * s.in;
        if (c.preHp.on) u = s.preHp.run (c.preHp, sm, u, true);
        if (c.preLp.on) u = s.preLp.run (c.preLp, sm, u, false);
        float v = u * s.drive;
        v = v >= 0.f ? v * s.symP : v * s.symN;
        float y;
        if (c.holdInc > 0.f)                                                   // DOWNSAMPLE / DIGITAL CRUSH: sample and hold
        {
            s.ph += c.holdInc;
            if (s.ph >= 1.f) { s.ph -= std::floor (s.ph); s.held = c.curve (v + s.bias) - s.biasOff; }
            y = s.held;
        }
        else y = c.curve (v + s.bias) - s.biasOff;
        if (c.dc) { const float h = y - s.dcX + dcA * s.dcY; s.dcX = y; s.dcY = h; y = h; }
        if (c.postHp.on) y = s.postHp.run (c.postHp, sm, y, true);
        if (c.postLp.on) y = s.postLp.run (c.postLp, sm, y, false);
        return x + s.mix * (y * s.out - x);
    }
    inline float runStages (const ModCook& m, ModState& s, float x)
    {
        for (int i = 0; i < numStages; ++i)
            if (m.st[(size_t) i].on) x = runStage (m.st[(size_t) i], s.st[(size_t) i], m.sm, m.dcA, x);
        return x;
    }
    // a stream at rate R through fn at R / 2 (one sample of delay + the two FIRs)
    template <typename Fn>
    inline float halfRate (Down2& d, Up2& u, int& ph, float* q, float x, float& prev, Fn&& fn)
    {
        float out;
        if (ph == 0) { prev = x; out = q[0]; }
        else { const float lo = d.run (prev, x); float a, b; u.run (fn (lo), a, b); out = q[1]; q[0] = a; q[1] = b; }
        ph ^= 1;
        return out;
    }
    // one sample of the module at the engine rate
    inline float run (const ModCook& m, ModState& s, float x)
    {
        switch (m.os)
        {
            case Os8:
            {
                float a, b;
                s.up8.run (x, a, b);
                // Stateful filters, smoothing, DC and sample/hold must advance in chronological order.
                // C++ does not specify which function argument is evaluated first.
                const float ya = runStages (m, s, a);
                const float yb = runStages (m, s, b);
                return s.down8.run (ya, yb);
            }
            case Os2: return halfRate (s.dA, s.uA, s.phA, s.qA, x, s.prevA, [&] (float lo) { return runStages (m, s, lo); });
            case OsOff:
                return halfRate (s.dA, s.uA, s.phA, s.qA, x, s.prevA, [&] (float lo)
                       { return halfRate (s.dB, s.uB, s.phB, s.qB, lo, s.prevB, [&] (float lo2) { return runStages (m, s, lo2); }); });
            default: return runStages (m, s, x);
        }
    }
    // Constant latency at the engine rate. Impulse-centre delays of the 31-tap halfbands:
    // OFF = 93, 2x = 31, 4x/bypass = 0, 8x = 14.5 samples. Round the common delay up to
    // a whole host sample (engine = 4x host). A 4-point symmetric fractional delay handles 8x.
    inline constexpr int alignedLatency = 96;
    struct Alignment
    {
        Hist<alignedLatency + 1> history;
        float run (const ModCook& m, float x)
        {
            history.push (x);
            if (! m.on) return history[alignedLatency];
            switch (m.os)
            {
                case OsOff: return history[alignedLatency - 93];
                case Os2:   return history[alignedLatency - 31];
                case Os8:   return (-history[80] + 9.f * history[81] + 9.f * history[82] - history[83]) * (1.f / 16.f);
                default:    return history[alignedLatency];
            }
        }
        float fixed (float x)
        {
            history.push (x); return history[alignedLatency];
        }
    };
    // the static transfer of one stage (the editor's curve display; no filters, no hold)
    inline float transfer (const StageCook& c, float x)
    {
        float v = x * c.in * c.drive; v = v >= 0.f ? v * c.symP : v * c.symN;
        return (shape (c.algo, v + c.bias, c.ch, c.table) - c.biasOff) * c.out;
    }
}
