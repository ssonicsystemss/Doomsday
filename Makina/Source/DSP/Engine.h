#pragma once
// MAKINA - silnik (prototyp). Tor: OSC A + OSC B + NOISE -> LOW CUT -> FILTR -> AMP (+ SUB obok filtra) -> BOUNCE
//   -> suma -> DRIVE -> [decymacja] -> EQ -> DENSITY -> CHORUS -> DELAY -> REVERB -> WIDTH / MONO BELOW / GUARD -> LIMITER
// Wynik nie zalezy od rozmiaru bufora: wygladzanie na siatce 16 probek od reset(), sterowanie glosu co 16 probek od startu nuty.
// Jeszcze NIE dzialaja (sa w ParamList.h): CROSS, LFO 1/2, MOD ENV, PHASER, STRUM, MEMORY, BITE, SPRING, SPACE, flt_vel, nse_tone, hq_render.
#include <cstring>
#include "ParamList.h"
#include "Blocks.h"
#include "DoomsdayDrive.h"
#include "DoomsdaySpace.h"
#include "DoomsdayDynamics.h"

namespace mk
{
    struct Settings
    {
#define MK_F(id, lo, hi, def) float id = def;
        MK_PARAMS (MK_F, MK_F)
#undef MK_F
        bool set (const char* n, float v)      // tylko testy i narzedzia, nie watek audio
        {
#define MK_S(id, lo, hi, def) if (std::strcmp (n, #id) == 0) { id = clamp (v, lo, hi); return true; }
            MK_PARAMS (MK_S, MK_S)
#undef MK_S
            return false;
        }
        void follow (const Settings& t, float k)
        {
#define MK_SM(id, lo, hi, def) id += k * (t.id - id); if (std::abs (t.id - id) < 1.0e-5f * (hi - lo)) id = t.id;
#define MK_SN(id, lo, hi, def) id = t.id;
            MK_PARAMS (MK_SM, MK_SN)
#undef MK_SM
#undef MK_SN
        }
    };

    class Engine
    {
    public:
        static constexpr int slots = 24, maxUni = 15, tick = 16;
        void prepare (double rate, int quality = 1)
        {
            sr = (float) rate; os = 1 << quality; osr = sr * (float) os;
            dec[0].prepare (rate, os); dec[1].prepare (rate, os);
            density.prepare (rate); chorus.prepare (rate); guard.prepare (rate); echo.prepare (rate); verb.prepare (rate); limiter.prepare (rate, 1.5f, 8.f);
            reset();
        }
        void reset()
        {
            for (auto& v : voices) v = Voice {};
            for (auto& d : dec) d.reset(); density.reset(); chorus.reset(); guard.reset(); echo.reset(); verb.reset(); limiter.reset(); mono = {};
            for (auto& a : shaper) a.reset(); for (auto& d : dc) { d.prepare (osr); d.reset(); } for (auto& b : eq) for (auto& c : b) c.reset();
            for (auto& l : low) l = {}; tone[0] = tone[1] = 0; held.clear(); pos = 0; age = 0; seed = 0x51ED270Bu; lastPitch = -1.f; bendNow = 0; cur = target; cookFx();
        }
        void set (const Settings& s) { target = s; if (pos == 0) cur = s; }
        void transport (bool play, double ppqNow, double tempo) { playing = play; ppq = ppqNow; bpm = clamp ((float) tempo, 20.f, 400.f); }
        int latency() const { return Decimator::latency + limiter.latencySamples(); }
        void pitchBend (float x) { bendNow = x; }

        void noteOn (int note, float vel)
        {
            held.push (note);
            const bool poly = target.play_mode < 0.5f, legato = target.play_mode > 1.5f && held.count > 1;
            if (! poly && legato && retune (note)) return;
            if (! poly) for (auto& v : voices) if (v.active) v.kill = true;
            const int set = (int) target.chd_type;
            static const int ch[8][4] { { 0, -99, -99, -99 }, { 0, 12, -99, -99 }, { 0, 7, 12, -99 }, { 0, 3, 7, 12 }, { 0, 4, 7, 12 }, { 0, 5, 7, 12 }, { 0, 3, 7, 10 }, { 0, -99, -99, -99 } };
            for (int k = 0; k < 4; ++k) if (ch[set][k] > -99) start (note, ch[set][k], vel);
            lastPitch = (float) note;
        }
        void noteOff (int note)
        {
            const bool top = held.top() == note; held.remove (note);
            if (target.play_mode > 0.5f && ! held.empty())
            {
                if (! top) return;
                if (target.play_mode > 1.5f && retune (held.top())) return;
                const int n = held.top(); held.remove (n); noteOn (n, 0.8f); return;
            }
            for (auto& v : voices) if (v.active && v.root == note) v.release();
        }
        // zmiana presetu: grajace glosy gasna w 3 ms zamiast przeskoczyc na nowe brzmienie
        void softStop() { for (auto& v : voices) if (v.active) v.kill = true; held.clear(); }
        void allNotesOff() { for (auto& v : voices) if (v.active) v.release(); held.clear(); }
        void panic() { for (auto& v : voices) v.active = false; held.clear(); }

        void process (float* L, float* R, int n)
        {
            for (int i = 0; i < n;)
            {
                if (pos % tick == 0) { cur.follow (target, pos == 0 ? 1.f : 1.f - std::exp (-(float) tick * 1000.f / (sr * 8.f))); cookFx(); }
                const int len = std::min (n - i, tick - (int) (pos % tick));
                float bl[tick * 4] {}, br[tick * 4] {};
                for (auto& v : voices) if (v.active) render (v, bl, br, len);
                if (cur.drv_on > 0.5f) drive (bl, br, len * os);
                for (int k = 0; k < len; ++k)
                {
                    for (int o = 0; o < os; ++o) { dec[0].push (bl[k * os + o]); dec[1].push (br[k * os + o]); }
                    float l = dec[0].out(), r = dec[1].out(); fx (l, r); L[i + k] = l; R[i + k] = r;
                }
                i += len; pos += len; ppq += len * bpm / 60.0 / sr;
            }
        }
        int playingVoices() const { int c = 0; for (auto& v : voices) c += v.active; return c; }

    private:
        struct Voice
        {
            bool active = false, rel = false, kill = false; int note = 60, root = 60, add = 0; float vel = 1; uint64_t age = 0; int64_t n = 0;
            float pitch = 60, from = 60, gl = 1, thr = 0, fall = 0, killG = 1, vibMs = 0, vibPh = 0, drift = 0, driftT = 0;
            float phA[maxUni] {}, phB[maxUni] {}, phS = 0, phO = 0, pwA = 0, pwB = 0, wA = .5f, wB = .5f; uint32_t rng = 1;
            float rA[maxUni] {}, lA[maxUni] {}, gA[maxUni] {}, rB[maxUni] {}, lB[maxUni] {}, gB[maxUni] {}; int nA = 0, nB = 0; bool wide = false;
            Env ae, fe; Ladder ld[2]; dd::Svf sv[2], sv2[2], hp[2]; dd::SvfCoefs fc, hc; float g = 0, dg = 0, k = 0, in = 1, out = 1, cut = 0; bool first = true;
            Bounce bnc; double beat = 0; float slow = 0;
            float rnd() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return (float) (rng & 0xffffff) / 16777215.f; }
            void release() { rel = true; ae.off(); fe.off(); }
        };

        void start (int root, int add, float vel)
        {
            const int limit = target.play_mode < 0.5f ? (int) target.poly : slots; int busy = 0;
            for (auto& v : voices) busy += v.active && ! v.kill;
            if (busy >= limit) { Voice* o = nullptr; for (int pass = 0; pass < 2 && o == nullptr; ++pass) for (auto& v : voices) if (v.active && ! v.kill && (pass == 1 || v.rel) && (o == nullptr || v.age < o->age)) o = &v; if (o) o->kill = true; }
            Voice* v = nullptr; for (auto& q : voices) if (! q.active) { v = &q; break; }
            if (v == nullptr) for (auto& q : voices) if (v == nullptr || q.killG < v->killG) v = &q;
            *v = Voice {}; v->active = true; v->root = root; v->add = add; v->note = root + add; v->vel = vel; v->age = ++age;
            seed = seed * 1664525u + 1013904223u; v->rng = seed | 1u;
            const auto& s = target;
            for (int b = 0; b < 2; ++b)
            {
                float* ph = b ? v->phB : v->phA; const int md = (int) (b ? s.ob_phmode : s.oa_phmode); const float p0 = (b ? s.ob_phase : s.oa_phase) / 360.f;
                for (int u = 0; u < maxUni; ++u) { const float r = v->rnd(); ph[u] = md == 0 ? p0 : r; }
            }
            if (s.ob_link > 0.5f) { for (int u = 0; u < maxUni; ++u) v->phB[u] = v->phA[u]; }
            v->pitch = (float) v->note; const bool gl = s.glide > 0.5f && lastPitch >= 0.f && (s.glide_mode < 0.5f);
            v->from = gl ? lastPitch + (float) add : v->pitch; v->gl = gl ? 0.f : 1.f;
            v->drift = v->driftT = 2.f * v->rnd() - 1.f; v->ae.on(); v->fe.on();
            static const double grids[3] { 0.5, 1.0, 2.0 }; v->bnc.start (playing, ppq, grids[(int) s.bnc_grid], s.bnc_gap * 0.01);
        }
        bool retune (int root)
        {
            bool any = false;
            for (auto& v : voices) if (v.active && ! v.kill && ! v.rel)
            {
                v.from = v.gl >= 1.f ? v.pitch : v.from + (v.pitch - v.from) * v.gl; v.gl = target.glide > 0.5f ? 0.f : 1.f;
                v.root = root; v.note = root + v.add; v.pitch = (float) v.note; if (target.thr_trig < 0.5f) v.thr = 0; any = true;
            }
            lastPitch = (float) root; return any;
        }

        // ERA dodaje do 3 par pil: pozycje stale, wchodza glosnoscia, wiec ruch galki nie robi skoku
        void bank (int voicesN, float det, float side, float spread, float* ratio, float* gl, float* gr, int& n, bool& wide) const
        {
            const float era = cur.mac_era * 0.01f; const bool cl = cur.uni_law < 0.5f; n = 0; float e = 0; float amp[maxUni], pan[maxUni];
            det += era * 14.f; spread = std::min (1.f, spread + 0.75f * era);
            for (int u = 0; u < voicesN; ++u)
            {
                const float off = voicesN == 1 ? 0.f : -1.f + 2.f * (float) u / (float) (voicesN - 1); const bool c = std::abs (off) < 0.01f || (voicesN % 2 == 0 && std::abs (off) < 1.01f / (float) (voicesN - 1));
                const int ring = (int) std::lround (std::abs (off) * (float) (voicesN - 1));
                ratio[n] = std::exp2 (spreadLaw (off, cl) * det / 1200.f); amp[n] = c ? 1.f : side; pan[n] = off == 0.f ? 0.f : (off > 0 ? 1.f : -1.f) * ((ring / 2) % 2 ? 1.f : -1.f) * spread; ++n;
            }
            for (int j = 0; j < 3 && n + 2 <= maxUni; ++j) if (const float w = clamp (era * 3.f - (float) j, 0.f, 1.f); w > 0.f)
                for (int q = -1; q <= 1; q += 2) { ratio[n] = std::exp2 (spreadLaw ((float) q * (0.4f + 0.3f * (float) j), cl) * det / 1200.f); amp[n] = 0.7f * w; pan[n] = (float) q * (j % 2 ? 1.f : -1.f) * spread; ++n; }
            for (int u = 0; u < n; ++u) e += amp[u] * amp[u];
            const float nrm = 1.f / std::sqrt (std::max (0.01f, e)); wide = wide || (n > 1 && spread > 0.001f);
            for (int u = 0; u < n; ++u) { gl[u] = amp[u] * nrm * std::sqrt (1.f - pan[u]); gr[u] = amp[u] * nrm * std::sqrt (1.f + pan[u]); }
        }

        void control (Voice& v)
        {
            const auto& s = cur; v.wide = false; v.nA = v.nB = 0;
            if (s.oa_on > .5f) bank ((int) s.oa_voices, s.oa_detune, s.oa_side * .01f, s.oa_spread * .01f, v.rA, v.lA, v.gA, v.nA, v.wide);
            if (s.ob_on > .5f) bank ((int) s.ob_voices, s.ob_detune, s.ob_side * .01f, s.ob_spread * .01f, v.rB, v.lB, v.gB, v.nB, v.wide);
            const float dt = (float) tick / sr;
            v.pwA += s.oa_pwmrate * dt; v.pwA -= std::floor (v.pwA); v.pwB += s.ob_pwmrate * dt; v.pwB -= std::floor (v.pwB);
            const float mA = std::sin (2 * pi * v.pwA), mB = s.ob_link > .5f ? mA : std::sin (2 * pi * v.pwB);
            v.wA = clamp (s.oa_width * .01f + .45f * s.oa_pwm * .01f * mA, .05f, .95f); v.wB = clamp (s.ob_width * .01f + .45f * s.ob_pwm * .01f * mB, .05f, .95f);
            if (v.rnd() < dt * 3.f) v.driftT = 2.f * v.rnd() - 1.f;
            v.drift += (v.driftT - v.drift) * dt * 2.f;
            const float base = v.from + (v.pitch - v.from) * v.gl;
            v.slow = s.transpose + s.tune * .01f + bendNow * s.bend + s.drift * .01f * .06f * v.drift;
            const float hz = 440.f * std::exp2 ((base + v.slow - 69.f) / 12.f);
            const float cut = clamp (s.flt_cut * std::exp2 (s.flt_key * .01f * (base - 60.f) / 12.f + s.flt_env * v.fe.v + s.mac_era * .01f * .4f), 20.f, std::min (20000.f, osr * .45f));
            const float g = std::tan (pi * cut / osr); if (v.first) v.g = g; v.dg = (g - v.g) / (float) (tick * os); v.first = false;
            const float res = s.flt_res * .01f, dr = dbGain (s.flt_drive);
            v.k = 4.1f * res; v.in = dr * (1.f + v.k * s.flt_bass * .01f); v.out = 1.f / std::pow (dr, .8f);
            if (s.flt_type > .5f) v.fc = dd::svfCoefs (cut, 2.f - 1.94f * res, osr);
            if (s.hp_mode > .5f) v.hc = dd::svfCoefs (clamp (s.hp_mode < 1.5f ? s.hp_cut : hz * s.hp_ratio, 16.f, 8000.f), 1.414f, osr);
        }

        void render (Voice& v, float* bl, float* br, int len)
        {
            const auto& s = cur; const float inv = 1.f / osr, ms = 1000.f / osr;
            const float oA = s.oa_oct * 12 + s.oa_semi + s.oa_fine * .01f, oB = s.ob_oct * 12 + s.ob_semi + s.ob_fine * .01f, sO = s.sub_oct < .5f ? .5f : .25f;
            auto sq = [] (float p) { return p * p * .0001f; };
            const float gA = sq (s.oa_level), gB = sq (s.ob_level), gS = s.sub_on > .5f ? sq (s.sub_level) : 0.f, gN = sq (s.nse_level), gO = s.bnc_on > .5f ? sq (s.bnc_oct) : 0.f;
            const float qA = std::exp2 (oA / 12.f), qB = std::exp2 (oB / 12.f); const int wa = (int) s.oa_wave, wb = (int) s.ob_wave, ft = (int) s.flt_type, sw = (int) s.sub_wave;
            static const float thrDiv[5] { 0, 3750, 7500, 15000, 30000 }; const float thrMs = s.thr_sync > .5f ? thrDiv[(int) s.thr_sync] / bpm : s.thr_time;
            const float velG = 1.f - s.ae_vel * .01f * (1.f - v.vel * v.vel), glStep = ms / std::max (1.f, s.glide), beatInc = bpm / 60.0 / sr;
            const double fade = s.bnc_fade * .001 * bpm / 60.0, hold = s.bnc_hold * .001 * bpm / 60.0;
            for (int i = 0; i < len; ++i)
            {
                if (v.n % tick == 0) control (v);
                ++v.n;
                float bg = 1.f, og = 0.f;
                if (s.bnc_on > .5f)
                {
                    bg = v.bnc.gain (v.beat, s.bnc_amt * .01f, fade, s.bnc_shape * .01f, s.bnc_mode > .5f, hold);
                    const double end = v.bnc.cut * s.bnc_octlen * .01; og = v.beat < end ? 1.f : clamp (1.f - (float) ((v.beat - end) / (.004 * bpm / 60.0)), 0.f, 1.f);
                    if (s.bnc_mode < .5f && bg <= 0.0001f && v.beat > v.bnc.cut) { v.active = false; return; }
                }
                v.beat += beatInc;
                for (int o = 0; o < os; ++o)
                {
                    // wysokosc: glide + THROW + odjazd + vibrato, liczone co probke
                    if (v.gl < 1.f) v.gl = std::min (1.f, v.gl + glStep);
                    float st = v.from + (v.pitch - v.from) * v.gl + v.slow;
                    if (s.thr_on > .5f)
                    {
                        if (v.thr < 1.f) { st += throwCurve (s.thr_start, v.thr, s.thr_curve * .01f); v.thr += ms / thrMs; }
                        if (v.rel && s.thr_fall != 0.f) { v.fall = std::min (1.f, v.fall + ms / s.thr_falltime); st += s.thr_fall * v.fall; }
                    }
                    if (s.vib_depth > 0.f)
                    {
                        v.vibMs += ms; v.vibPh += s.vib_rate * inv; if (v.vibPh >= 1.f) v.vibPh -= 1.f;
                        st += s.vib_depth * .01f * clamp ((v.vibMs - s.vib_delay) / 150.f, 0.f, 1.f) * std::sin (2 * pi * v.vibPh);
                    }
                    const float f = 440.f * std::exp2 ((st - 69.f) / 12.f) * inv;
                    float l = 0, r = 0;
                    auto run = [&] (int n, float* ph, const float* ra, const float* a, const float* b, int w, float wd, float q, float g, int hm)
                    {
                        float x = 0, y = 0;
                        for (int u = 0; u < n; ++u) { const float dt = std::min (.45f, f * q * ra[u]); ph[u] += dt; if (ph[u] >= 1.f) ph[u] -= 1.f; const float k = osc (w, ph[u], dt, wd, hm); x += k * a[u]; y += k * b[u]; }
                        l += x * g; r += y * g;
                    };
                    run (v.nA, v.phA, v.rA, v.lA, v.gA, wa, v.wA, qA, gA, (int) s.oa_harm); run (v.nB, v.phB, v.rB, v.lB, v.gB, wb, v.wB, qB, gB, (int) s.ob_harm);
                    if (gO > 0.f) { const float dt = std::min (.45f, f * qA * .5f); v.phO += dt; if (v.phO >= 1.f) v.phO -= 1.f; if (og > 0.f) { const float x = osc (wa, v.phO, dt, v.wA, (int) s.oa_harm) * gO * og; l += x; r += x; } }
                    if (gN > 0.f) { const float x = (2.f * v.rnd() - 1.f) * gN; l += x; r += x; }
                    const int chN = v.wide ? 2 : 1; float io[2] { l, r };
                    v.g += v.dg;
                    for (int c = 0; c < chN; ++c)
                    {
                        float x = io[c]; if (s.hp_mode > .5f) x = v.hp[c].hp (x, v.hc);
                        x = ft == 0 ? v.ld[c].run (x, v.g, v.k, v.in, v.out) : ft == 1 ? v.sv[c].lp (x, v.fc) : ft == 2 ? v.sv[c].bp (x, v.fc) * v.fc.k : v.sv[c].hp (x, v.fc);
                        io[c] = x;
                    }
                    if (chN == 1) io[1] = io[0];
                    if (gS > 0.f)
                    {
                        const float dt = std::min (.45f, f * sO); v.phS += dt; if (v.phS >= 1.f) v.phS -= 1.f;
                        const float quiet = clamp ((dt * osr - 22.f) / 13.f, 0.f, 1.f), x = (sw == 0 ? 1.3f * osc (Sine, v.phS, dt, .5f) : osc (Pulse, v.phS, dt, sw == 1 ? .5f : .25f)) * gS * quiet;
                        io[0] += x; io[1] += x;
                    }
                    const float e = v.ae.next (s.ae_a, s.ae_h, s.ae_d, s.ae_s * .01f, s.ae_r, s.ae_curve * .01f, ms); v.fe.next (s.fe_a, s.fe_h, s.fe_d, s.fe_s * .01f, s.fe_r, s.fe_curve * .01f, ms);
                    if (v.kill) v.killG -= ms / 3.f;
                    const float a = e * velG * bg * std::max (0.f, v.killG) * .3f;
                    bl[i * os + o] += io[0] * a; br[i * os + o] += io[1] * a;
                    if (v.ae.st == Env::Idle || v.killG <= 0.f) { v.active = false; return; }
                }
            }
        }

        void drive (float* l, float* r, int n)
        {
            const float g = dbGain (cur.drv_amt), mix = cur.drv_mix * .01f, tn = cur.drv_tone * .01f; const int type = (int) cur.drv_type;
            const float ref = .22f, mk = ref / std::abs (doomsday::drive::plain (ref * g, curve (type))), lc = dd::onePoleCoef (cur.drv_low, osr), tc = dd::onePoleCoef (1500.f, osr); const bool split = cur.drv_low > 20.5f;
            for (int c = 0; c < 2; ++c) { float* b = c ? r : l; for (int i = 0; i < n; ++i)
            {
                const float x = b[i]; float lo = 0; if (split) { low[c] += lc * (x - low[c]); lo = low[c]; }
                float y = shaper[(size_t) c].process ((x - lo) * g, curve (type)) * mk; if (type == 1) y = dc[(size_t) c].process (y);
                tone[c] += tc * (y - tone[c]); y = tone[c] * (1.f - .5f * tn) + (y - tone[c]) * (1.f + .8f * tn);
                b[i] = x + mix * (y + lo - x);
            } }
        }
        static int curve (int t) { return t == 0 ? doomsday::drive::Soft : t == 1 ? doomsday::drive::Tube : doomsday::drive::Hard; }

        void cookFx()
        {
            using B = dd::BiquadCoefs;
            const float k[4] { cur.eq_low, cur.eq_mid, cur.eq_midhz, cur.eq_high };
            if (! std::equal (k, k + 4, eqKey)) { std::copy (k, k + 4, eqKey); ec[0] = B::make (B::LowShelf, sr, 120, .7, cur.eq_low); ec[1] = B::make (B::Bell, sr, cur.eq_midhz, .9, cur.eq_mid); ec[2] = B::make (B::HighShelf, sr, 8000, .7, cur.eq_high); }
            outG = dbGain (cur.master); const float era = cur.mac_era * .01f; den = clamp (cur.den_amt * .01f + .35f * era, 0.f, 1.f); width = cur.st_width * .01f + .2f * era;
            rm = std::pow (cur.rvb_mix * .01f, 2.f) * 2.f + (cur.rvb_on > .5f ? .06f * era : 0.f); dm = std::pow (cur.dly_mix * .01f, 2.f) * 6.f; dm = std::min (dm, 1.f);
            static const double div[19] { .0625, .125, 1 / 6., .25, .375, 1 / 3., .5, .75, 2 / 3., 1, 1.5, 4 / 3., 2, 3, 4, 8, 16, 32, 64 };
            echo.set ((float) (div[(int) cur.dly_div] * 60000. / bpm), cur.dly_fb * .01f, cur.dly_tone, cur.dly_pp > .5f, cur.dly_duck * .01f);
            rp.preDelayMs = cur.rvb_pre; rp.size = cur.rvb_size * .016f + .2f; rp.decayS = cur.rvb_decay; rp.dampHz = cur.rvb_damp; rp.lowCutHz = cur.rvb_low; rp.width = 1; rp.mod = .3f;
        }
        void fx (float& l, float& r)
        {
            if (cur.eq_on > .5f && (eqKey[0] != 0 || eqKey[1] != 0 || eqKey[3] != 0)) for (int k = 0; k < 3; ++k) { l = eq[(size_t) k][0].process (l, ec[k]); r = eq[(size_t) k][1].process (r, ec[k]); }
            density.process (l, r, den);
            if (cur.cho_on > .5f) chorus.process (l, r, cur.cho_mode > .5f, cur.cho_rate, cur.cho_depth * .01f, cur.cho_mix * .01f);
            const float el = l, er = r; float wl, wr;
            if (cur.dly_on > .5f) { echo.process (l, r, wl, wr); l += dm * wl; r += dm * wr; }
            if (cur.rvb_on > .5f) { verb.process (.7f * el + .3f * l, .7f * er + .3f * r, wl, wr, rp); l += 2.f * rm * wl; r += 2.f * rm * wr; }
            const float m = .5f * (l + r), s = .5f * (l - r) * width; l = m + s; r = m - s;
            if (cur.st_mono > 20.5f) mono.process (l, r, cur.st_mono, sr);
            guard.process (l, r, cur.st_guard > .5f);
            l *= outG; r *= outG;
            limiter.process (l, r, cur.lim_on > .5f ? -.3f : 60.f, 80.f);        // OFF = sufit nieosiagalny, latencja ta sama
        }

        Settings cur, target; float sr = 48000, osr = 96000; int os = 2; int64_t pos = 0; uint64_t age = 0; uint32_t seed = 1; float lastPitch = -1, bendNow = 0;
        bool playing = false; double ppq = 0, bpm = 170;
        std::array<Voice, slots> voices; dd::NoteStack held;
        Decimator dec[2]; Density density; Chorus chorus; MonoGuard guard; Delay echo; doomsday::space::FdnReverb verb; doomsday::space::MonoBass mono; doomsday::dyn::Limiter limiter;
        doomsday::space::ReverbParams rp;
        std::array<doomsday::drive::Adaa1, 2> shaper; std::array<doomsday::drive::DcBlock, 2> dc; float low[2] {}, tone[2] {};
        dd::BiquadCoefs ec[3]; std::array<std::array<dd::Biquad, 2>, 3> eq; float eqKey[4] { 99, 99, 99, 99 }; float outG = 1, den = 0, width = 1, rm = 0, dm = 0;
    };
}
