#pragma once
// =====================================================================
//  4GE REVERSE BASS (owner 2026-12-04: "wazne zeby wprowadzic reverse bass do 4ge") - the RE4GE bass as a 4GE LANE TYPE.
//  One beat of bass after the kick, on the BPM grid (never the MIDI note length), the RE4GE lessons built in (Shared/LESSONS.md):
//    ENVELOPE  on the BEAT: silent for DELAY (% of the beat, default 28 %: "wchodzi za szybko" at 15-20 %), SWELL (% of the rest)
//              with CURVE (late = slow start), then DECAY to SUSTAIN (holds, then falls), a cosine FADE that ends GAP before the
//              next kick (the silence before the kick). The envelope goes BEFORE the drive: the bass gets dirtier as it grows.
//    PITCH     STABLE / DROP / RISE / BOUNCE (the owner's: -24 st, up from below in ~60 ms + down into the next kick)
//    SOURCE    SAW <-> PULSE (WAVE) with a PHASE WARP (BEND / SQUEEZE / SYNC / MIRROR), TUNE (+12 = an octave over the note)
//    UNISON    3 / 5 / 7 voices: the centre voice + detuned copies (own pattern + slow drift per side) -> WIDTH only above 350 Hz
//    TONE      DRIVE (tube-like, ASYM) blended into a hard CLIP, BITE bell (~2 kHz, the owner likes it bright), HIGH CUT
//    LAYER 2   BASS (owner 2026-12-04 "2 layer powinien miec basowy"): a warm bass on the NOTE under the main layer - SINE / TRIANGLE /
//              SAW / SQUARE, its own PITCH (st over the note, FOLLOW = how much of the main pitch movement it takes), DRIVE, TONE (low-pass),
//              LEVEL (-60 dB = off); the same beat envelope, mono (the centre), above the SUB CUT like the main layer
//    SUB       a clean sine on the NOTE (folded into 40-100 Hz, never the TUNE octave), the bass is crossed over above SUB CUT
//              (Linkwitz-Riley 24 dB) - the low end is mono and clean; SUB -60 dB = off (then nothing is cut).
//  Pure DSP: settings are plain values (the lane cooks them per block); prepare() / reset() never allocate.
// =====================================================================
#include "Biquad.h"
#include "DoomsdayDSP.h"
#include <array>
#include <cmath>
#include <algorithm>

namespace fge::dsp::revbass
{
    enum PitchMode { PitchStable = 0, PitchDrop, PitchRise, PitchBounce };
    enum WarpMode { WarpOff = 0, WarpBend, WarpSqueeze, WarpSync, WarpMirror };

    struct Settings
    {
        float lenMs = 400.f;                                   // one beat (the lane sets it from the tempo / RB LENGTH)
        float delay = 0.28f, swell = 0.5f, curve = -0.4f, sustain = 0.4f, decay = 0.6f, gap = 0.03f;
        int pitchMode = PitchBounce; float pitchSt = -24.f, pitchMs = 60.f, tuneSt = 12.f;
        float wave = 0.3f; int warpMode = WarpSync; float warp = 0.17f;
        int voices = 5; float detuneCt = 18.f, width = 0.6f;
        float driveDb = 15.f, asym = 0.3f, clip = 0.65f, biteDb = 8.f, biteHz = 2000.f, highCut = 16000.f;
        float subDb = -4.f, subCut = 120.f;
        float bDb = -6.f; int bWave = 2; float bSt = 0.f, bDriveDb = 6.f, bTone = 400.f, bFollow = 1.f;   // LAYER 2 = BASS
    };

    // the envelope 0..1 at ms on the lane (before smoothing), shared with the GUI / tests
    inline float envAt (const Settings& s, float ms)
    {
        const float L = std::max (20.f, s.lenMs), d0 = s.delay * L, end = L * (1.f - s.gap);
        if (ms < d0 || ms >= end) return 0.f;
        const float rest = std::max (1.f, end - d0), sw = std::max (1.f, s.swell * rest), dc = std::max (1.f, s.decay * rest);
        const float u = ms - d0;
        float e;
        if (u < sw)
        {
            const float x = u / sw;
            e = s.curve > 0.001f ? 1.f - std::pow (1.f - x, 1.f + 4.f * s.curve)        // fast, then landing
              : s.curve < -0.001f ? std::pow (x, 1.f - 4.f * s.curve) : x;               // late swell
        }
        else
        {
            const float x = std::min (1.f, (u - sw) / dc);
            e = s.sustain + (1.f - s.sustain) * (1.f - x * x);                           // holds, then falls
        }
        const float fade = std::max (1.f, std::min (12.f, 0.1f * rest));               // the cosine fade that ends at the gap
        const float g = std::clamp ((end - ms) / fade, 0.f, 1.f);
        return e * (0.5f - 0.5f * std::cos (g * 3.14159265f));
    }
    // the pitch in semitones over the note (TUNE included) at ms
    inline float pitchAt (const Settings& s, float ms)
    {
        const float L = std::max (20.f, s.lenMs), d0 = s.delay * L, end = L * (1.f - s.gap), T = std::max (1.f, s.pitchMs);
        float st = s.tuneSt;
        if (s.pitchMode == PitchDrop || s.pitchMode == PitchBounce) st += s.pitchSt * std::exp (-3.f * std::max (0.f, ms - d0) / T);
        if (s.pitchMode == PitchRise || s.pitchMode == PitchBounce)
        {
            const float r = std::clamp ((ms - (end - T)) / T, 0.f, 1.f);
            st += (s.pitchMode == PitchBounce ? 0.5f : 1.f) * s.pitchSt * r * r;
        }
        return st;
    }

    class Unit
    {
    public:
        void prepare (double rate) { fs = rate; reset(); }
        void reset()
        {
            pc = 0.0; amp = 0.f; subPh = 0.0; bPh = 0.0;
            seed (uL, 1); seed (uR, 2);
            for (auto* b : { &dcL, &dcR, &biteL, &biteR, &hc1L, &hc2L, &hc1R, &hc2R, &xo1L, &xo2L, &xo1R, &xo2R, &sh1, &sh2, &bLp1, &bLp2, &bXo1, &bXo2, &bDc }) b->clear();
        }
        // per block: the coefficients (cheap) - call before process() whenever the settings may have changed
        void cook (const Settings& s)
        {
            driveG = std::pow (10.f, s.driveDb / 20.f); bias = 0.5f * s.asym;
            subG = s.subDb <= -59.9f ? 0.f : std::pow (10.f, s.subDb / 20.f);
            xoOn = subG > 0.f; biteOn = std::abs (s.biteDb) > 0.05f; hcOn = s.highCut < 19900.f;
            for (auto* b : { &dcL, &dcR }) b->hp (fs, 5.0, 0.7071);
            if (biteOn) for (auto* b : { &biteL, &biteR }) b->bell (fs, s.biteHz, s.biteDb, 1.1);
            if (hcOn) { for (auto* b : { &hc1L, &hc1R }) b->lp (fs, s.highCut, 0.5412); for (auto* b : { &hc2L, &hc2R }) b->lp (fs, s.highCut, 1.3066); }
            if (xoOn) for (auto* b : { &xo1L, &xo2L, &xo1R, &xo2R }) b->hp (fs, s.subCut, 0.7071);     // (2 x Butterworth = Linkwitz-Riley 24)
            sh1.hp (fs, 350.0, 0.7071); sh2.hp (fs, 350.0, 0.7071);
            bG = s.bDb <= -59.9f ? 0.f : std::pow (10.f, s.bDb / 20.f); bDrive = std::pow (10.f, s.bDriveDb / 20.f);
            bLp1.lp (fs, s.bTone, 0.5412); bLp2.lp (fs, s.bTone, 1.3066); bDc.hp (fs, 5.0, 0.7071);
            if (xoOn) { bXo1.hp (fs, s.subCut, 0.7071); bXo2.hp (fs, s.subCut, 0.7071); }
            ampC = (float) (1.0 - std::exp (-1.0 / (0.0005 * fs)));
        }
        // one sample at ms on the lane, note = the lane's note (Hz) -> x / y (left / right)
        void process (const Settings& s, float ms, float noteHz, float& x, float& y)
        {
            const float target = envAt (s, ms);
            amp += (target - amp) * ampC;
            const float d0 = s.delay * std::max (20.f, s.lenMs);
            if (ms < d0) { pc = 0.0; subPh = 0.0; bPh = 0.0; seed (uL, 1); seed (uR, 2); }          // PHASE RESET: every beat starts the same
            if (amp < 1.0e-5f && target <= 0.f) { x = y = 0.f; return; }
            const float st = pitchAt (s, ms);
            const double hz = std::clamp ((double) noteHz * std::exp2 (st / 12.0), 5.0, fs * 0.45), dt = hz / fs;
            const double wa = s.warp;
            pc += dt; pc -= std::floor (pc);
            const float c = wave (s, pc, dt, wa);
            float l = c, r = c;
            const int nu = std::clamp (s.voices - 1, 0, maxUni);
            if (nu > 0)
            {
                float al = 0.f, ar = 0.f;
                for (int i = 0; i < nu; ++i)
                {
                    const double rl = std::exp2 (cents (s, i, nu, 1, ms) / 1200.0), rr = std::exp2 (cents (s, i, nu, 2, ms) / 1200.0);
                    uL[(size_t) i] += dt * rl; uL[(size_t) i] -= std::floor (uL[(size_t) i]);
                    uR[(size_t) i] += dt * rr; uR[(size_t) i] -= std::floor (uR[(size_t) i]);
                    al += wave (s, uL[(size_t) i], dt * rl, wa); ar += wave (s, uR[(size_t) i], dt * rr, wa);
                }
                const float k = 1.f / std::sqrt ((float) nu);
                l += al * k; r += ar * k;
            }
            l = tone (s, l * amp, dcL, biteL, hc1L, hc2L, xo1L, xo2L);
            r = tone (s, r * amp, dcR, biteR, hc1R, hc2R, xo1R, xo2R);
            // WIDTH: the side only above 350 Hz (the low end stays mono)
            const float m = 0.5f * (l + r), sd = sh2.tick (sh1.tick (0.5f * (l - r))) * std::clamp (s.width, 0.f, 1.f);
            // SUB: a clean sine on the note (folded into 40-100 Hz, the pitch movement without the TUNE octave)
            float sub = 0.f;
            if (subG > 0.f)
            {
                double sh = noteHz; while (sh > 100.0) sh *= 0.5; while (sh < 40.0) sh *= 2.0;
                sh *= std::exp2 ((st - s.tuneSt) / 12.0);
                subPh += sh / fs; subPh -= std::floor (subPh);
                sub = (float) std::sin (6.283185307179586 * subPh) * amp * subG * 0.7f;
            }
            // LAYER 2 = BASS: on the note (+ its PITCH), FOLLOW of the main pitch movement, DRIVE -> TONE -> above the SUB CUT, mono
            float bass = 0.f;
            if (bG > 0.f)
            {
                const double bh = std::clamp ((double) noteHz * std::exp2 ((s.bSt + s.bFollow * (st - s.tuneSt)) / 12.0), 5.0, fs * 0.45), bdt = bh / fs;
                bPh += bdt; bPh -= std::floor (bPh);
                float v;
                switch (s.bWave)
                {
                    case 0:  v = (float) std::sin (6.283185307179586 * bPh); break;
                    case 1:  v = (float) (bPh < 0.5 ? 4.0 * bPh - 1.0 : 3.0 - 4.0 * bPh); break;
                    case 3:  v = (float) ((bPh < 0.5 ? 1.0 : -1.0) + doomsday::dsp::polyBlep ((float) bPh, (float) bdt) - doomsday::dsp::polyBlep (doomsday::dsp::wrap01 ((float) (bPh + 0.5)), (float) bdt)); break;
                    default: v = (float) (2.0 * bPh - 1.0 - doomsday::dsp::polyBlep ((float) bPh, (float) bdt)); break;
                }
                v = std::tanh (v * amp * bDrive) / std::max (0.3f, std::tanh (bDrive));
                v = bLp2.tick (bLp1.tick (bDc.tick (v)));
                if (xoOn) v = bXo2.tick (bXo1.tick (v));
                bass = v * bG * 0.6f;
            }
            x = 0.6f * (m + sd) + sub + bass; y = 0.6f * (m - sd) + sub + bass;
        }

    private:
        static constexpr int maxUni = 6;
        // the warp of the phase (RE4GE Oscillator.h): other harmonics than the drive, the "springy" reverse bass
        static double warpPh (double ph, int mode, double a)
        {
            a = std::clamp (a, 0.0, 0.98);
            switch (mode)
            {
                case WarpBend:    { const double d = 0.5 * (1.0 - a); return ph < d ? 0.5 * ph / d : 0.5 + 0.5 * (ph - d) / (1.0 - d); }
                case WarpSqueeze: { const double half = ph < 0.5 ? 0.0 : 0.5, q = (ph - half) * 2.0, d = 1.0 - a * 0.9; return half + 0.5 * std::min (1.0, q / d); }
                case WarpSync:    { const double rr = 1.0 + a * 7.0, xx = ph * rr; return xx - std::floor (xx); }
                case WarpMirror:  { const double m = ph < 0.5 ? ph : 1.0 - ph; return ph + a * (m - ph); }
                default:          return ph;
            }
        }
        static float wave (const Settings& s, double ph, double dt, double a)
        {
            double saw, pulse;
            if (s.warpMode == WarpOff || a <= 0.0005)
            {
                saw = 2.0 * ph - 1.0 - doomsday::dsp::polyBlep ((float) ph, (float) dt);
                pulse = (ph < 0.5 ? 1.0 : -1.0) + doomsday::dsp::polyBlep ((float) ph, (float) dt)
                      - doomsday::dsp::polyBlep (doomsday::dsp::wrap01 ((float) (ph + 0.5)), (float) dt);
            }
            else
            {
                const double w = warpPh (ph, s.warpMode, a);                  // warped: shapes from a sine of the bent phase (no hard edges to alias)
                saw = std::sin (6.283185307179586 * w);
                pulse = std::tanh (3.0 * saw);
                if (s.warpMode == WarpSync) { const double win = 1.0 - ph; saw *= win; pulse *= win; }
            }
            return (float) ((saw + (pulse - saw) * s.wave) * 0.7);
        }
        // detune (cents) of copy i of nu on side sd (1 = left, 2 = right) + its slow drift
        static double cents (const Settings& s, int i, int nu, int sd, float ms)
        {
            const double spread = nu == 1 ? (sd == 1 ? -1.0 : 1.0) : (2.0 * i / (nu - 1) - 1.0) * (sd == 1 ? 1.0 : -0.83);
            const double rate = 0.4 + 0.31 * ((i * 7 + sd * 3) % 6), ph = 0.13 * (i + 1) * sd;
            return spread * s.detuneCt + 4.0 * std::sin (6.283185307179586 * (rate * ms * 0.001 + ph));
        }
        static void seed (std::array<double, maxUni>& u, int sd)
        {
            uint32_t h = 0x9e3779b9u * (uint32_t) (sd + 1);
            for (auto& v : u) { h ^= h << 13; h ^= h >> 17; h ^= h << 5; v = (double) (h & 0xffff) / 65536.0; }
        }
        // DRIVE (tube-like, ASYM) -> CLIP blend -> DC -> BITE -> HIGH CUT -> crossover above the SUB
        float tone (const Settings& s, float v, bq::Biquad& dc, bq::Biquad& bite, bq::Biquad& h1, bq::Biquad& h2, bq::Biquad& x1, bq::Biquad& x2) const
        {
            const float in = v * driveG + bias;
            const float soft = std::tanh (in) - std::tanh (bias);
            const float hard = std::clamp (in * 1.2f, -1.f, 1.f) - std::clamp (bias * 1.2f, -1.f, 1.f);
            float o = soft + std::clamp (s.clip, 0.f, 1.f) * (hard - soft);
            o = dc.tick (o);
            if (biteOn) o = bite.tick (o);
            if (hcOn) o = h2.tick (h1.tick (o));
            if (xoOn) o = x2.tick (x1.tick (o));
            return o;
        }

        double fs = 192000.0, pc = 0.0, subPh = 0.0, bPh = 0.0;
        std::array<double, maxUni> uL {}, uR {};
        float amp = 0.f, ampC = 0.01f, driveG = 1.f, bias = 0.f, subG = 0.f, bG = 0.f, bDrive = 1.f;
        bool xoOn = false, biteOn = false, hcOn = false;
        bq::Biquad dcL, dcR, biteL, biteR, hc1L, hc2L, hc1R, hc2R, xo1L, xo2L, xo1R, xo2R, sh1, sh2, bLp1, bLp2, bXo1, bXo2, bDc;
    };
}
