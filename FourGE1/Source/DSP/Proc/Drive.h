#pragma once
// =====================================================================
//  4GE v1.0 - DRIVE ENGINE (stage 4 part 3, owner 2026-12-20 "zbuduj nowe silniki"). New code. The hardstyle / hardcore rule
//  (FourGE/HARDCORE_ENGINE.md, GABBER_MILLENNIUM_SPECS.md: "DISTORTION CREATES THE KICK"): every DRIVE lane is summed FIRST and the
//  sum is distorted TOGETHER - the tok, the drop, the 2nd tone and the noise clip against each other, which a per-lane chain never does.
//  Chain: IN -> PRE EQ (low shelf 120 Hz, bell 1, bell 2, high shelf 4 kHz) -> DRIVE 1 -> BETWEEN (bell + low-pass) -> COMPRESSOR
//  (peak follower, slow attack = the punch passes) -> DRIVE 2 -> ASYMMETRY (bias = even harmonics) -> CLIP -> POST EQ (2nd-order
//  low cut = also the DC blocker, body 120 Hz, crunch bell, high shelf 8 kHz) -> OUT -> OUT CLIP (flat tops back).
//  Runs at the engine's 4x rate. Cooked once per block, state per channel. No allocation.
// =====================================================================
#include "Chain.h"

namespace g4::dsp::drive
{
    using namespace proc;
    enum DriveType : int { Tube = 0, Soft, Hard, Fuzz, Fold };
    enum ClipType : int { CHard = 0, CSoft, CFold };

    inline float shape (int t, float x)
    {
        switch (t)
        {
            case Tube: return x >= 0.f ? std::tanh (x) : std::tanh (0.7f * x) / 0.7f * (1.f / (1.f + 0.15f * std::abs (x)));   // softer below: even harmonics
            case Hard: return std::clamp (x, -1.f, 1.f);
            case Fuzz: return std::copysign (1.f - std::exp (-1.4f * std::abs (x)), x) * 1.15f;
            case Fold: { float y = x; for (int i = 0; i < 4 && std::abs (y) > 1.f; ++i) y = std::copysign (2.f, y) - y; return std::clamp (y, -1.f, 1.f); }
            default:   return std::tanh (x);
        }
    }
    inline Coef lowpass (double fs, double hz, double q = 0.7071)
    {
        const double w = 2.0 * 3.14159265358979 * std::min (hz, fs * 0.45) / fs, c = std::cos (w), al = std::sin (w) / (2.0 * q);
        return norm ((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al);
    }
    inline Coef highpass (double fs, double hz, double q = 0.7071)
    {
        const double w = 2.0 * 3.14159265358979 * hz / fs, c = std::cos (w), al = std::sin (w) / (2.0 * q);
        return norm ((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al);
    }

    struct Cook
    {
        bool on = false, lpOn = false, d2On = false, outClip = false;
        float in = 1.f, d1 = 1.f, d2 = 1.f, asym = 0.f, asymOff = 0.f, clip = 1.f, out = 1.f, comp = 0.f, atk = 0.f, rel = 0.f;
        int d1Type = 0, d2Type = 2, clipType = 0;
        Coef lo, b1, b2, hi, btw, lp, cut, body, cr, pHi;
        bool loOn = false, b1On = false, b2On = false, hiOn = false, btwOn = false, bodyOn = false, crOn = false, pHiOn = false;
    };
    struct ChState { BqState lo, b1, b2, hi, btw, lp, cut, body, cr, pHi; float env = 0.f; };
    struct State { ChState ch[2]; void reset() { *this = {}; } };

    inline Cook cook (const Frame& f, double fs)
    {
        Cook c; c.on = f.on (P::dvOn); if (! c.on) return c;
        auto band = [&] (bool& on, Coef& k, Coef v, float db) { on = std::abs (db) > 0.01f; if (on) k = v; };
        c.in = dbGain (f[P::dvIn]);
        band (c.loOn, c.lo, shelf (fs, 120.0, f[P::dvLo], false), f[P::dvLo]);
        band (c.b1On, c.b1, bell (fs, f[P::dvB1Hz], f[P::dvB1Q], f[P::dvB1Db]), f[P::dvB1Db]);
        band (c.b2On, c.b2, bell (fs, f[P::dvB2Hz], 1.0, f[P::dvB2Db]), f[P::dvB2Db]);
        band (c.hiOn, c.hi, shelf (fs, 4000.0, f[P::dvHi], true), f[P::dvHi]);
        c.d1Type = f.idx (P::dvD1Type); c.d1 = dbGain (f[P::dvD1]);
        band (c.btwOn, c.btw, bell (fs, f[P::dvBtwHz], 1.0, f[P::dvBtwDb]), f[P::dvBtwDb]);
        c.lpOn = f[P::dvLp] < 19900.f; if (c.lpOn) c.lp = lowpass (fs, f[P::dvLp]);
        c.comp = f[P::dvComp];
        c.atk = (float) std::exp (-1.0 / (std::max (0.05, (double) f[P::dvCompAtk]) * 0.001 * fs));
        c.rel = (float) std::exp (-1.0 / (std::max (1.0, (double) f[P::dvCompRel]) * 0.001 * fs));
        c.d2On = f.on (P::dvD2On); c.d2Type = f.idx (P::dvD2Type); c.d2 = dbGain (f[P::dvD2]);
        c.asym = 0.8f * f[P::dvAsym]; c.asymOff = std::tanh (c.asym);
        c.clipType = f.idx (P::dvClipType); c.clip = dbGain (f[P::dvClip]);
        c.cut = highpass (fs, f[P::dvCut]);
        band (c.bodyOn, c.body, bell (fs, 120.0, 0.9, f[P::dvBody]), f[P::dvBody]);
        band (c.crOn, c.cr, bell (fs, f[P::dvCrHz], 1.2, f[P::dvCrDb]), f[P::dvCrDb]);
        band (c.pHiOn, c.pHi, shelf (fs, 8000.0, f[P::dvPostHi], true), f[P::dvPostHi]);
        c.out = dbGain (f[P::dvOut]); c.outClip = f.on (P::dvOutClip);
        return c;
    }

    inline float tick (const Cook& c, ChState& s, float x)
    {
        x *= c.in;
        if (c.loOn) x = s.lo.run (c.lo, x);
        if (c.b1On) x = s.b1.run (c.b1, x);
        if (c.b2On) x = s.b2.run (c.b2, x);
        if (c.hiOn) x = s.hi.run (c.hi, x);
        x = shape (c.d1Type, c.d1 * x);
        if (c.btwOn) x = s.btw.run (c.btw, x);
        if (c.lpOn) x = s.lp.run (c.lp, x);
        if (c.comp > 0.001f)
        {
            const float a = std::abs (x);
            s.env = a > s.env ? c.atk * s.env + (1.f - c.atk) * a : c.rel * s.env + (1.f - c.rel) * a;
            constexpr float th = 0.35f;
            if (s.env > th) x *= std::pow (th / s.env, c.comp) * (1.f + c.comp);          // (+ make-up: drive 2 sees an evened level)
        }
        if (c.d2On) x = shape (c.d2Type, c.d2 * x);
        if (c.asym > 0.001f) x = std::tanh (x + c.asym) - c.asymOff;                        // (the static offset out; the low cut takes the rest)
        {
            const float y = c.clip * x;
            x = c.clipType == CSoft ? std::tanh (y) : c.clipType == CFold ? shape (Fold, y) : std::clamp (y, -1.f, 1.f);
        }
        x = s.cut.run (c.cut, x);
        if (c.bodyOn) x = s.body.run (c.body, x);
        if (c.crOn) x = s.cr.run (c.cr, x);
        if (c.pHiOn) x = s.pHi.run (c.pHi, x);
        x *= c.out;
        if (c.outClip) x = std::clamp (x, -1.f, 1.f);
        return x;
    }
    inline void process (const Cook& c, State& s, float* L, float* R, int n)
    {
        if (! c.on) return;
        for (int i = 0; i < n; ++i) { L[i] = tick (c, s.ch[0], L[i]); R[i] = tick (c, s.ch[1], R[i]); }
    }
}
