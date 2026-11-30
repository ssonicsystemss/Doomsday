#pragma once
// =====================================================================
//  4GE LANES - the LANE FX RACK (owner 2026-11-29: "łatwo przeskoczyć do efektów danego lane", choice: an own FX rack per lane)
//  6 slots in order (slot 1 first); each = TYPE + 3 knobs A / B / C (0..1, their meaning by the type - fxKnob(), shared with the GUI)
//  + MIX (dry / wet). Types (laneFx types, APPEND ONLY):
//    DRIVE (drive, tone, asymmetry) / HARD CLIP (drive, ceiling) / TUBE (drive, bias, tone) / FOLD (drive, symmetry) /
//    BITCRUSH (bits, rate) / LOW-PASS, HIGH-PASS (freq, resonance, slope) / BAND-PASS (freq, width) / EQ BELL (freq, gain, Q) /
//    COMPRESSOR (threshold, ratio, release) / REVERB (size, decay, damping - one room per lane: the first REVERB slot) / FAST DIST
//    (pre, threshold, mode A / B).  Pure DSP: coefficients per block (cook), process() per sample at the oversampled rate.
// =====================================================================
#include "../Tone/Biquad.h"
#include "../Front/CrackReverb.h"
#include "../Dist/FastDist.h"
#include "../Dist/Distortion.h"
#include <array>
#include <cmath>
#include <algorithm>
#include <juce_core/juce_core.h>

namespace fge::dsp::lanes
{
    enum FxType : int { FxOff = 0, FxDrive, FxHardClip, FxTube, FxFold, FxCrush, FxLowPass, FxHighPass, FxBandPass, FxBell, FxComp, FxReverb, FxFastDist, FxDistPool, FxStereo, NumFxTypes };   // APPEND ONLY (saved by index, lfxTypes())
    inline constexpr int numFxSlots = 6;
    // DIST (POOL): the transfer functions of the DIST page (module 05, dist::transfer) - every type but BITCRUSH (own FX) / CUSTOM (a drawn curve)
    inline constexpr std::array<int, 9> poolTypes { dist::Soft, dist::Hard, dist::Tube, dist::Diode, dist::Wavefold, dist::Rectifier, dist::Asym, dist::Foldback, dist::Digital };
    inline int poolType (float v01) { return poolTypes[(size_t) std::clamp ((int) (v01 * (float) poolTypes.size()), 0, (int) poolTypes.size() - 1)]; }
    inline const juce::StringArray& poolNames() { static const juce::StringArray a { "SOFT CLIP", "HARD CLIP", "TUBE", "DIODE", "WAVEFOLD", "RECTIFIER", "ASYMMETRIC", "FOLDBACK", "DIGITAL" }; return a; }

    // ---- the knobs' meaning (DSP value + its text) - one table for the DSP and the GUI
    struct FxKnob { const char* label; float value; juce::String text; bool used; };
    inline FxKnob fxKnob (int type, int k, float v01)
    {
        const float v = std::clamp (v01, 0.f, 1.f);
        auto hz = [] (float x) { const float f = 20.f * std::pow (1000.f, x); return f >= 1000.f ? juce::String (f / 1000.f, 2) + " kHz" : juce::String ((int) std::lround (f)) + " Hz"; };
        auto db = [] (float d) { return (d > 0.f ? "+" : "") + juce::String (d, 1) + " dB"; };
        auto pct = [] (float x) { return juce::String ((int) std::lround (x * 100.f)) + " %"; };
        switch (type)
        {
            case FxDrive:    return k == 0 ? FxKnob { "DRIVE", 36.f * v, db (36.f * v), true } : k == 1 ? FxKnob { "TONE", 500.f * std::pow (40.f, v), hz (std::log (500.f * std::pow (40.f, v) / 20.f) / std::log (1000.f)), true } : FxKnob { "ASYM", v, pct (v), true };
            case FxHardClip: return k == 0 ? FxKnob { "DRIVE", 36.f * v, db (36.f * v), true } : k == 1 ? FxKnob { "CEILING", -12.f + 12.f * v, db (-12.f + 12.f * v), true } : FxKnob { "-", 0.f, "", false };
            case FxTube:     return k == 0 ? FxKnob { "DRIVE", 30.f * v, db (30.f * v), true } : k == 1 ? FxKnob { "BIAS", v, pct (v), true } : FxKnob { "TONE", 500.f * std::pow (40.f, v), hz (std::log (500.f * std::pow (40.f, v) / 20.f) / std::log (1000.f)), true };
            case FxFold:     return k == 0 ? FxKnob { "DRIVE", 24.f * v, db (24.f * v), true } : k == 1 ? FxKnob { "SYMMETRY", 2.f * v - 1.f, pct (2.f * v - 1.f), true } : FxKnob { "-", 0.f, "", false };
            case FxCrush:    return k == 0 ? FxKnob { "BITS", 16.f - 14.f * v, juce::String (16.f - 14.f * v, 1) + " bit", true } : k == 1 ? FxKnob { "RATE", 1.f + 63.f * v * v, "1/" + juce::String ((int) std::lround (1.f + 63.f * v * v)), true } : FxKnob { "-", 0.f, "", false };
            case FxLowPass: case FxHighPass:
                             return k == 0 ? FxKnob { "FREQ", 20.f * std::pow (1000.f, v), hz (v), true } : k == 1 ? FxKnob { "RESO", 0.5f * std::pow (20.f, v), "Q " + juce::String (0.5f * std::pow (20.f, v), 2), true }
                                           : FxKnob { "SLOPE", v < 0.5f ? 12.f : 24.f, v < 0.5f ? "12 dB" : "24 dB", true };
            case FxBandPass: return k == 0 ? FxKnob { "FREQ", 20.f * std::pow (1000.f, v), hz (v), true } : k == 1 ? FxKnob { "WIDTH", 0.3f * std::pow (33.f, 1.f - v), "Q " + juce::String (0.3f * std::pow (33.f, 1.f - v), 2), true } : FxKnob { "-", 0.f, "", false };
            case FxBell:     return k == 0 ? FxKnob { "FREQ", 20.f * std::pow (1000.f, v), hz (v), true } : k == 1 ? FxKnob { "GAIN", 36.f * v - 18.f, db (36.f * v - 18.f), true } : FxKnob { "Q", 0.3f * std::pow (26.f, v), juce::String (0.3f * std::pow (26.f, v), 2), true };
            case FxComp:     return k == 0 ? FxKnob { "THRESHOLD", 48.f * v - 48.f, db (48.f * v - 48.f), true } : k == 1 ? FxKnob { "RATIO", 1.f + 19.f * v, juce::String (1.f + 19.f * v, 1) + ":1", true }
                                           : FxKnob { "RELEASE", 10.f * std::pow (50.f, v), juce::String ((int) std::lround (10.f * std::pow (50.f, v))) + " ms", true };
            case FxReverb:   return k == 0 ? FxKnob { "SIZE", v, pct (v), true } : k == 1 ? FxKnob { "DECAY", 30.f * std::pow (50.f, v), juce::String ((int) std::lround (30.f * std::pow (50.f, v))) + " ms", true } : FxKnob { "DAMPING", v, pct (v), true };
            case FxDistPool: return k == 0 ? FxKnob { "DRIVE", dist::driveGain (v, 1), juce::String (20.f * std::log10 (dist::driveGain (v, 1)), 1) + " dB", true }
                                           : k == 1 ? FxKnob { "TYPE", (float) poolType (v), poolNames()[std::clamp ((int) (v * 9.f), 0, 8)], true } : FxKnob { "SHAPE", v, pct (v), true };
            // STEREO (owner 2026-11-30 "wszystko responsywne z lanes": the STEREO page per lane) - WIDTH 0..200 % (mid / side), HAAS 0..20 ms
            // (the R side late: a mono lane gets wide), MONO BELOW 20..500 Hz (the side below it removed: the low end stays mono)
            case FxStereo:   return k == 0 ? FxKnob { "WIDTH", 2.f * v, pct (2.f * v), true } : k == 1 ? FxKnob { "HAAS", 20.f * v * v, juce::String (20.f * v * v, 1) + " ms", true }
                                                  : FxKnob { "MONO BELOW", 20.f * std::pow (25.f, v), juce::String ((int) std::lround (20.f * std::pow (25.f, v))) + " Hz", true };
            case FxFastDist: return k == 0 ? FxKnob { "PRE", v, pct (v), true } : k == 1 ? FxKnob { "THRES", v, pct (v), true } : FxKnob { "MODE", v < 0.5f ? 0.f : 1.f, v < 0.5f ? "A (DENSE)" : "B (HARD)", true };
            default:         return { "-", 0.f, "", false };
        }
    }

    struct FxSlotSettings { int type = FxOff; float a = 0.5f, b = 0.5f, c = 0.5f, mix = 1.f; };

    class FxRack
    {
    public:
        void prepare (double rate) { fs = rate; room.prepare (rate); reset(); }
        void reset()
        {
            for (auto& s : st) { s.f1.clear(); s.f2.clear(); s.env = 0.f; s.held = 0.f; s.heldN = 0; s.dc.clear(); s.fd.reset(); }
            room.clear();
            std::fill (haas.begin(), haas.end(), 0.f); hPos = 0; sLow = 0.f;
        }
        // per block: the slots' coefficients
        void cook (const std::array<FxSlotSettings, numFxSlots>& in)
        {
            set = in; any = false; roomSlot = -1; stOn = false;
            for (int k = 0; k < numFxSlots; ++k)
            {
                const auto& s = set[(size_t) k];
                auto& z = st[(size_t) k];
                if (s.type == FxOff || s.mix <= 0.f) continue;
                any = true;
                const float A = fxKnob (s.type, 0, s.a).value, B = fxKnob (s.type, 1, s.b).value, C = fxKnob (s.type, 2, s.c).value;
                z.dc.hp (fs, 8.0, 0.7071);
                switch (s.type)
                {
                    case FxDrive: z.g = std::pow (10.f, A / 20.f); z.f1.lp (fs, std::min ((double) B, fs * 0.45), 0.7071); break;
                    case FxHardClip: z.g = std::pow (10.f, A / 20.f); z.ceil = std::pow (10.f, B / 20.f); break;
                    case FxTube: z.g = std::pow (10.f, A / 20.f); z.f1.lp (fs, std::min ((double) C, fs * 0.45), 0.7071); break;
                    case FxFold: z.g = std::pow (10.f, A / 20.f); break;
                    case FxCrush: z.bits = std::pow (2.f, A - 1.f); z.rateN = juce::jmax (1, (int) std::lround (B)); break;
                    case FxLowPass: case FxHighPass:
                    {
                        const double f = std::clamp ((double) A, 20.0, fs * 0.45);
                        if (s.type == FxLowPass) { z.f1.lp (fs, f, B); z.f2.lp (fs, f, B); } else { z.f1.hp (fs, f, B); z.f2.hp (fs, f, B); }
                        z.second = C > 18.f; break;
                    }
                    case FxBandPass: z.f1.bp (fs, std::clamp ((double) A, 20.0, fs * 0.45), B); break;
                    case FxBell: z.f1.bell (fs, std::clamp ((double) A, 20.0, fs * 0.45), B, C); break;
                    case FxComp:
                        z.thr = std::pow (10.f, A / 20.f); z.ratio = B;
                        z.atk = 1.f - std::exp (-1.f / (float) (fs * 0.001)); z.rel = 1.f - std::exp (-1.f / (float) (fs * 0.001 * C));
                        z.make = std::pow (10.f, -A * (1.f - 1.f / B) * 0.5f / 20.f); break;
                    case FxReverb:
                        if (roomSlot < 0) { roomSlot = k; front::CrackReverbSettings rs; rs.size = A; rs.decayMs = B; rs.damping = C; rs.preDelayMs = 2.f; rs.early = 0.7f; rs.late = 0.7f; rs.diffusion = 0.7f; room.cook (rs); }
                        break;
                    case FxDistPool: z.g = A; z.sp = dist::ShapeParams(); z.sp.type = (int) B; z.sp.shape = C; z.sp.thr = 0.8f; break;
                    case FxStereo:   stOn = true; stWidth = A; stMix = s.mix; stHaas = std::clamp ((int) std::lround (B * 0.001 * fs), 0, haasN - 1);
                                     stLp = 1.f - std::exp (-6.2831853f * C / (float) fs); break;
                    case FxFastDist: { fastdist::Settings fd; fd.on = true; fd.pre = A; fd.thres = std::max (0.02f, B); fd.mode = (int) C; fd.mix = 1.f; z.fd.cook (fd); z.fdS = fd; break; }
                    default: break;
                }
            }
        }
        // the STEREO slot (the left rack's; it needs both sides): after both racks, on the lane's L / R
        void stereo (float& l, float& r)
        {
            if (! stOn) return;
            haas[(size_t) hPos] = r; const float rd = haas[(size_t) ((hPos - stHaas + haasN) % haasN)]; hPos = (hPos + 1) % haasN;
            const float m = 0.5f * (l + rd); float sd = 0.5f * (l - rd);
            sLow += stLp * (sd - sLow); sd -= sLow;                     // MONO BELOW: the side's low end out
            sd *= stWidth;
            const float wl = m + sd, wr = m - sd;
            l += (wl - l) * stMix; r += (wr - r) * stMix;
            if (! std::isfinite (l) || ! std::isfinite (r)) { l = r = 0.f; sLow = 0.f; }
        }
        float process (float x)
        {
            if (! any) return x;
            for (int k = 0; k < numFxSlots; ++k)
            {
                const auto& s = set[(size_t) k];
                if (s.type == FxOff || s.mix <= 0.f) continue;
                auto& z = st[(size_t) k];
                float y = x;
                switch (s.type)
                {
                    case FxDrive:    { const float asym = 0.4f * fxKnob (s.type, 2, s.c).value; y = z.f1.tick (z.dc.tick (std::tanh (z.g * x + asym) - std::tanh (asym))); break; }
                    case FxHardClip: y = std::clamp (z.g * x, -z.ceil, z.ceil); break;
                    case FxTube:     { const float b = 0.5f * fxKnob (s.type, 1, s.b).value; const float v = z.g * x + b; y = z.f1.tick (z.dc.tick ((v >= 0.f ? std::tanh (v) : std::tanh (0.6f * v) / 0.6f * 0.8f) - std::tanh (b))); break; }
                    case FxFold:     { const float sy = fxKnob (s.type, 1, s.b).value * 0.5f; y = z.dc.tick (std::sin (1.5707963f * std::clamp (z.g * x + sy, -4.f, 4.f))); break; }
                    case FxCrush:    if (z.heldN-- <= 0) { z.heldN = z.rateN - 1; z.held = std::round (x * z.bits) / z.bits; } y = z.held; break;
                    case FxLowPass: case FxHighPass: y = z.f1.tick (x); if (z.second) y = z.f2.tick (y); break;
                    case FxBandPass: y = z.f1.tick (x); break;
                    case FxBell:     y = z.f1.tick (x); break;
                    case FxComp:
                    {
                        const float a = std::abs (x);
                        z.env += (a > z.env ? z.atk : z.rel) * (a - z.env);
                        const float g = z.env > z.thr ? std::pow (z.env / z.thr, 1.f / z.ratio - 1.f) : 1.f;
                        y = x * g * z.make; break;
                    }
                    case FxReverb:   y = k == roomSlot ? room.process (x) : x; break;
                    case FxFastDist: y = z.fd.process (z.fdS, x); break;
                    case FxDistPool: y = z.dc.tick (dist::transfer (z.sp, z.g * x)); break;
                    default: break;
                }
                x = x + (y - x) * s.mix;
            }
            return std::isfinite (x) ? x : 0.f;
        }
    private:
        struct State { bq::Biquad f1, f2, dc; float g = 1.f, ceil = 1.f, bits = 32768.f, held = 0.f, env = 0.f, thr = 1.f, ratio = 1.f, atk = 0.f, rel = 0.f, make = 1.f;
                       int rateN = 1, heldN = 0; bool second = false; fastdist::Stage fd; fastdist::Settings fdS; dist::ShapeParams sp; };
        double fs = 48000.0;
        std::array<FxSlotSettings, numFxSlots> set {};
        std::array<State, numFxSlots> st {};
        bool any = false;
        int roomSlot = -1;
        front::CrackReverb room;
        static constexpr int haasN = 8192;                                  // 20 ms at up to ~400 kHz
        std::vector<float> haas = std::vector<float> ((size_t) haasN, 0.f); int hPos = 0, stHaas = 0; bool stOn = false; float stWidth = 1.f, stMix = 0.f, stLp = 0.f, sLow = 0.f;
    };
}
