#pragma once
// MAKINA - klocki DSP: oscylator, obwiednia, THROW, BOUNCE, drabinka, decymator, DENSITY, chorus, MONO GUARD.
// Bez GUI, bez plikow, bez alokacji poza prepare().
#include <array>
#include <vector>
#include <cmath>
#include <algorithm>
#include <cstdint>
#include "DoomsdayDSP.h"
#include "DoomsdaySpace.h"

namespace mk
{
    namespace dd = doomsday::dsp;
    constexpr float pi = 3.14159265f;
    constexpr double kPi = 3.14159265358979323846;       // MSVC nie zna stalej z math.h bez dodatkowej definicji
    inline float clamp (float x, float lo, float hi) { return std::min (hi, std::max (lo, x)); }
    inline float dbGain (float db) { return std::pow (10.f, db * 0.05f); }
    // 0..1 -> 0..1; c = -1..1 (plus: trzyma i rusza pozno, minus: rusza od razu)
    inline float bend (float x, float c) { const float e = 1.f + 4.f * std::abs (c); return c >= 0.f ? std::pow (x, e) : 1.f - std::pow (1.f - x, e); }

    enum Wave { Saw, PwmSaw, Pulse, Tri, Sine, Duo };
    // p = faza 0..1, dt = krok fazy, w = szerokosc 0.05..0.95
    inline float osc (int wave, float p, float dt, float w, int harm = 4)
    {
        switch (wave)
        {
            case Saw:    return 1.f - 2.f * p + dd::polyBlep (p, dt);
            case PwmSaw:            // pila przepuszczona przez bramke: skok o 1 na poczatku i o (1 - w) na krawedzi bramki
            {
                float y = p < w ? 1.f - p : 0.f;
                y += 0.5f * dd::polyBlep (p, dt) - 0.5f * (1.f - w) * dd::polyBlep (dd::wrap01 (p - w), dt);
                return 2.f * (y - (w - 0.5f * w * w));
            }
            case Pulse:  return (p < w ? 1.f : -1.f) + dd::polyBlep (p, dt) - dd::polyBlep (dd::wrap01 (p - w), dt) - (2.f * w - 1.f);
            case Tri:    return 1.f - 4.f * std::abs (p - 0.5f);
            case Duo:    // w = balans, harm = drugi ton; wysoki ton gasnie tuz pod polowa czestotliwosci probkowania
                return 1.41421f * ((1.f - w) * std::sin (2.f * pi * p) + (dt * (float) harm < .45f ? w * std::sin (2.f * pi * dd::wrap01 (p * (float) harm)) : 0.f));
            default:     return std::sin (2.f * pi * p);
        }
    }

    // pozycja pily w unisonie: off -1..1 -> krotnosc DETUNE. CLASSIC = asymetryczny rozklad zblizony do modelu JP-8000
    inline float spreadLaw (float off, bool classic)
    {
        if (! classic) return off;
        const float a = std::abs (off) * 3.f;
        const float pos[4] { 0.f, 0.185f, 0.579f, 1.f }, neg[4] { 0.f, 0.182f, 0.585f, 1.024f };
        const float* t = off >= 0.f ? pos : neg;
        const int i = std::min (2, (int) a);
        const float y = t[i] + (a - (float) i) * (t[i + 1] - t[i]);
        return off >= 0.f ? y : -y;
    }

    struct Env          // AHDSR, wywolywana co probke
    {
        enum Stage { Idle, A, H, D, S, R } st = Idle;
        float t = 0.f, v = 0.f, from = 0.f;
        void on() { from = v; t = 0.f; st = A; }
        void off() { if (st != Idle && st != R) { from = v; t = 0.f; st = R; } }
        float next (float a, float h, float d, float s, float r, float c, float msStep)
        {
            switch (st)
            {
                case Idle: return v = 0.f;
                case A: t += msStep / std::max (0.3f, a); if (t >= 1.f) { v = 1.f; t = 0.f; st = h > 0.05f ? H : D; } else v = from + (1.f - from) * t; break;
                case H: v = 1.f; t += msStep / h; if (t >= 1.f) { t = 0.f; st = D; } break;
                case D: t += msStep / std::max (1.f, d); if (t >= 1.f) { v = s; st = S; } else v = s + (1.f - s) * (1.f - bend (t, -c)); break;
                case S: v = s; if (s < 0.0001f) { v = 0.f; st = Idle; } break;
                case R: t += msStep / std::max (1.f, r); if (t >= 1.f) { v = 0.f; st = Idle; } else v = from * (1.f - bend (t, -c)); break;
            }
            return v;
        }
    };

    // THROW: przesuniecie w poltonach; t = 0..1 czasu gestu. Ucieta eksponenta, ksztalt potwierdzony pomiarem referencji pito 01
    inline float throwCurve (float start, float t, float curve)
    {
        if (t >= 1.f) return 0.f;
        const float k = 6.f * std::abs (curve);
        if (k < 0.02f) return start * (1.f - t);
        const float e = std::exp (-k);
        return curve > 0.f ? start * (std::exp (-k * t) - e) / (1.f - e) : start * (1.f - (std::exp (-k * (1.f - t)) - e) / (1.f - e));
    }

    // BOUNCE: wzmocnienie w danym momencie. beat = cwiercnuty od startu nuty, cut = moment konca wygaszania, fade / hold w cwiercnutach
    struct Bounce
    {
        double cut = 1.0e9, kick = 1.0e9, grid = 1.0;
        void start (bool playing, double ppq, double g, double gap)
        {
            grid = g; ppq = std::round (ppq * 1.0e6) * 1.0e-6;      // pozycja z hosta ma drobne bledy zaokraglen, zalezne od bufora
            double left = playing ? g - (ppq - std::floor (ppq / g + 1.0e-6) * g) : 0.5 * g;     // transport stoi: nuta liczona jak off-beat
            if (left < gap + 0.06) left += g;                                                     // nuta zagrana tuz przed kickiem nalezy do nastepnego
            kick = left; cut = left - gap;
        }
        float gain (double beat, float amt, double fade, float shape, bool duck, double hold) const
        {
            if (duck && beat > kick)                       // dlugie nuty: cykl powtarza sie na kazdym kicku
            {
                const double k = beat - kick, n = k - std::floor (k / grid) * grid, back = (n - hold) / std::max (1.0e-4, fade);
                const float up = back <= 0.0 ? 1.f : back >= 1.0 ? 0.f : 1.f - (float) back;
                const double x = (n - (grid - (kick - cut) - fade)) / fade;
                const float dn = x <= 0.0 ? 0.f : x >= 1.0 ? 1.f : bend ((float) x, shape);
                return 1.f - amt * std::max (up, dn);
            }
            const double x = (beat - (cut - fade)) / fade;
            return x <= 0.0 ? 1.f : 1.f - amt * (x >= 1.0 ? 1.f : bend ((float) x, shape));
        }
    };

    struct Ladder       // LP 24 TPT z nasyceniem; BASS KEEP = 100 % oddaje caly dol zabrany przez rezonans (dla cichych sygnalow)
    {
        float s[4] {};
        static float sat (float x) { x = clamp (x, -3.f, 3.f); return x * (27.f + x * x) / (27.f + 9.f * x * x); }
        float run (float x, float g, float k, float in, float out)
        {
            const float G = g / (1.f + g), i = 1.f / (1.f + g), G2 = G * G;
            const float S = (G2 * G * s[0] + G2 * s[1] + G * s[2] + s[3]) * i;
            float v = 2.f * sat (0.5f * (x * in - k * S) / (1.f + k * G2 * G2));
            for (int n = 0; n < 4; ++n) { const float w = (v - s[n]) * G, y = w + s[n]; s[n] = y + w; v = y; }
            return v * out;
        }
    };

    struct Decimator    // FIR o stalej latencji 24 probek przy 1x, 2x i 4x
    {
        std::vector<float> h, z; int os = 2, w = 0;
        static constexpr int latency = 24;
        void prepare (double rate, int factor)
        {
            os = factor; const int T = 2 * latency * os + 1; h.assign ((size_t) T, 0.f); z.assign ((size_t) T * 2, 0.f); w = 0;
            if (os == 1) { h[(size_t) latency] = 1.f; return; }
            const double fc = std::min (22050.0, rate * 0.5) / (rate * os); double sum = 0; std::vector<double> d ((size_t) T);
            for (int i = 0; i < T; ++i)
            {
                const double t = i - T / 2, u = 2.0 * i / (T - 1) - 1.0;
                const double k = std::cyl_bessel_i (0.0, 7.0 * std::sqrt (std::max (0.0, 1.0 - u * u))) / std::cyl_bessel_i (0.0, 7.0);
                d[(size_t) i] = (t == 0 ? 2.0 * fc : std::sin (2.0 * kPi * fc * t) / (kPi * t)) * k; sum += d[(size_t) i];
            }
            for (int i = 0; i < T; ++i) h[(size_t) i] = (float) (d[(size_t) i] / sum);
        }
        void reset() { std::fill (z.begin(), z.end(), 0.f); w = 0; }
        void push (float x) { const int T = (int) h.size(); z[(size_t) w] = z[(size_t) (w + T)] = x; if (++w >= T) w = 0; }
        float out() const { float a = 0.f; const float* p = z.data() + w; for (size_t i = 0; i < h.size(); ++i) a += h[i] * p[i]; return a; }
    };

    // DENSITY: 3 pasma, ciche w gore, glosne w dol. 0 % = sygnal nietkniety co do bitu.
    struct Density
    {
        float lo[2][2] {}, hi[2][2] {}, env[3] {}, cl = 0, ch = 0, at = 0, re = 0;
        void prepare (double sr)
        {
            cl = 2.f * std::sin (pi * 180.f / (float) sr); ch = 2.f * std::sin (pi * 2200.f / (float) sr);
            at = 1.f - std::exp (-1.f / (0.0003f * (float) sr)); re = 1.f - std::exp (-1.f / (0.11f * (float) sr)); reset();
        }
        void reset() { for (auto& a : lo) for (auto& b : a) b = 0; for (auto& a : hi) for (auto& b : a) b = 0; for (auto& e : env) e = 0; }
        void process (float& l, float& r, float amt)
        {
            float in[2] { l, r }, b[3][2];
            for (int c = 0; c < 2; ++c)
            {
                auto lp = [] (float x, float k, float* s) { s[0] += k * s[1]; s[1] += k * (x - s[0] - 1.414f * s[1]); return s[0]; };
                b[0][c] = lp (in[c], cl, lo[c]); b[2][c] = in[c] - lp (in[c], ch, hi[c]); b[1][c] = in[c] - b[0][c] - b[2][c];
            }
            static const float target[3] { 0.12f, 0.17f, 0.14f }, maxUp[3] { 1.15f, 3.5f, 4.f };      // dol prawie nie idzie w gore: gestosc ma byc w srodku i gorze
            float y[2] {};
            for (int k = 0; k < 3; ++k)
            {
                const float pk = std::max (std::abs (b[k][0]), std::abs (b[k][1]));
                env[k] += (pk > env[k] ? at : re) * (pk - env[k]);
                if (amt <= 0.0001f) continue;
                const float wake = clamp ((env[k] - 0.002f) / 0.01f, 0.f, 1.f);       // cisza i sam poglos nie sa podbijane
                float g = std::pow (target[k] / (env[k] + 1.0e-4f), 0.6f * amt);
                g = g > 1.f ? 1.f + wake * (std::min (g, maxUp[k]) - 1.f) : std::max (g, 0.25f);
                y[0] += b[k][0] * g; y[1] += b[k][1] * g;
            }
            if (amt > 0.0001f) { const float mk = 1.f + 0.35f * amt; l = y[0] * mk; r = y[1] * mk; }
        }
    };

    struct Chorus       // CHORUS = 2 linie w przeciwfazie, ENSEMBLE = 3 linie co 120 stopni; suchy srodek zostaje, wiec mono nie znika
    {
        std::vector<float> z[2]; int w = 0; float ph = 0, sr = 48000;
        void prepare (double r) { sr = (float) r; for (auto& b : z) b.assign ((size_t) (r * 0.04) + 8, 0.f); reset(); }
        void reset() { for (auto& b : z) std::fill (b.begin(), b.end(), 0.f); w = 0; ph = 0; }
        float tap (int c, float ms) const
        {
            const int n = (int) z[0].size(); float p = (float) w - ms * 0.001f * sr; if (p < 0) p += (float) n;
            const int i = (int) p; const float f = p - (float) i; const auto& b = z[c];
            return b[(size_t) (i % n)] + f * (b[(size_t) ((i + 1) % n)] - b[(size_t) (i % n)]);
        }
        void process (float& l, float& r, bool ens, float rate, float depth, float mix)
        {
            z[0][(size_t) w] = l; z[1][(size_t) w] = r;
            ph += rate / sr; if (ph >= 1.f) ph -= 1.f;
            auto m = [&] (float o) { return std::sin (2.f * pi * (ph + o)); };
            float a, b;
            if (! ens) { a = tap (0, 9.f + 4.f * depth * m (0.f)); b = tap (1, 11.f - 4.f * depth * m (0.f)); }
            else
            {
                const float x = tap (0, 8.f + 3.5f * depth * m (0.f)), y = tap (1, 12.f + 3.5f * depth * m (0.3333f)), c = 0.5f * (tap (0, 16.f + 3.5f * depth * m (0.6667f)) + tap (1, 16.f + 3.5f * depth * m (0.6667f)));
                a = 0.8f * x + 0.6f * c; b = 0.8f * y + 0.6f * c;
            }
            if (++w >= (int) z[0].size()) w = 0;
            const float dry = 1.f - 0.45f * mix; l = l * dry + a * mix * 0.8f; r = r * dry + b * mix * 0.8f;
        }
    };

    // Delay z pelnym resetem (space::EchoDelay nie przywraca czasu opoznienia w reset(), wiec drugi render byl inny)
    struct Delay
    {
        doomsday::space::Line z[2]; float sr = 48000, cur = 0, tgt = 0, fb = 0, lc = 0, hc = 0, l1[2] {}, h1[2] {}, env = 0, duck = 0, at = 0, re = 0; bool pp = true;
        void prepare (double r) { sr = (float) r; for (auto& a : z) a.prepare ((int) (r * 5.2) + 8); at = 1.f - std::exp (-1.f / (.004f * sr)); re = 1.f - std::exp (-1.f / (.16f * sr)); reset(); }
        void reset() { for (auto& a : z) a.clear(); cur = -1.f; env = 0; for (int c = 0; c < 2; ++c) l1[c] = h1[c] = 0; }
        void set (float ms, float feedback, float toneHz, bool pingPong, float duckAmt)
        {
            tgt = clamp (ms * .001f * sr, 4.f, sr * 5.f); if (cur < 0.f) cur = tgt;
            fb = feedback; pp = pingPong; duck = duckAmt; lc = 1.f - std::exp (-2.f * pi * toneHz / sr); hc = 1.f - std::exp (-2.f * pi * 220.f / sr);
        }
        void process (float l, float r, float& wl, float& wr)
        {
            cur += .0004f * (tgt - cur); if (std::abs (tgt - cur) < .01f) cur = tgt;
            float y[2] { z[0].read (cur), z[1].read (cur) };
            for (int c = 0; c < 2; ++c) { h1[c] += hc * (y[c] - h1[c]); y[c] -= h1[c]; l1[c] += lc * (y[c] - l1[c]); y[c] = l1[c]; }
            if (pp) { z[0].push (.5f * (l + r) + y[1] * fb); z[1].push (y[0] * fb); } else { z[0].push (l + y[0] * fb); z[1].push (r + y[1] * fb); }
            const float pk = std::max (std::abs (l), std::abs (r)); env += (pk > env ? at : re) * (pk - env);
            const float g = 1.f / (1.f + duck * 10.f * env); wl = y[0] * g; wr = y[1] * g;
        }
    };

    struct MonoGuard    // strata po zsumowaniu do mono > 3 dB <=> energia bokow > energii srodka; wtedy boki sa sciszane
    {
        float m2 = 0, s2 = 0, c = 0, g = 1;
        void prepare (double sr) { c = 1.f - std::exp (-1.f / (0.15f * (float) sr)); reset(); }
        void reset() { m2 = s2 = 0; g = 1; }
        void process (float& l, float& r, bool on)
        {
            const float m = 0.5f * (l + r), s = 0.5f * (l - r);
            m2 += c * (m * m - m2); s2 += c * (s * s - s2);
            const float t = on && s2 > m2 && s2 > 1.0e-9f ? std::sqrt (m2 / s2) : 1.f;
            g += c * 4.f * (t - g); if (! on && g > 0.99999f) { g = 1; return; }
            l = m + s * g; r = m - s * g;
        }
    };
}
