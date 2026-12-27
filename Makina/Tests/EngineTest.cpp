// MAKINA - testy silnika bez GUI i bez hosta.   EngineTest            -> testy techniczne
//                                                EngineTest render <we> <wy.f32>  -> render sceny (narzedzie do demo)
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <atomic>
#include <chrono>
#include <fstream>
#include <sstream>
#include <memory>
#include "../Source/DSP/Engine.h"
#include "../Source/Presets/FactoryPresets.h"
#include "PresetGold.h"
static std::atomic<long> allocs { 0 };
void* operator new (size_t n) { ++allocs; if (void* p = std::malloc (n)) return p; throw std::bad_alloc(); }
void operator delete (void* p) noexcept { std::free (p); }
void operator delete (void* p, size_t) noexcept { std::free (p); }
using V = std::vector<float>;
struct Ev { long t; int note; float vel; };
static int bad = 0;
static void check (bool ok, const char* n, const std::string& x = {}) { std::printf ("%-66s %s %s\n", n, ok ? "OK" : "FAIL", x.c_str()); bad += ! ok; }
static std::string num (double v) { char b[40]; std::snprintf (b, 40, "%.4g", v); return b; }
struct Out { V l, r; };
static Out run (mk::Engine& e, const mk::Settings& s, const std::vector<Ev>& ev, long len, int bs, double sr, double bpm = 170, bool play = true, double ppq0 = 0)
{
    e.set (s); e.reset(); Out o { V ((size_t) len), V ((size_t) len) }; long p = 0; size_t k = 0; uint32_t rng = 7;
    while (p < len)
    {
        int b = bs; if (bs == 0) { rng = rng * 1664525u + 1013904223u; b = 1 + (int) ((rng >> 16) % 900); }
        const long end = std::min (len, p + b); e.transport (play, ppq0 + p * bpm / 60.0 / sr, bpm);
        while (p < end)
        {
            while (k < ev.size() && ev[k].t <= p) { if (ev[k].vel > 0) e.noteOn (ev[k].note, ev[k].vel); else e.noteOff (ev[k].note); ++k; }
            const long q = k < ev.size() ? std::min (end, ev[k].t) : end; e.process (&o.l[(size_t) p], &o.r[(size_t) p], (int) (q - p)); p = q;
        }
    }
    return o;
}
static double rms (const V& x, long a, long b) { double e = 0; for (long i = a; i < b; ++i) e += x[(size_t) i] * (double) x[(size_t) i]; return 10 * std::log10 (e / (double) (b - a) + 1e-20); }
static double maxDiff (const Out& a, const Out& b) { double d = 0; for (size_t i = 0; i < a.l.size(); ++i) d = std::max ({ d, (double) std::abs (a.l[i] - b.l[i]), (double) std::abs (a.r[i] - b.r[i]) }); return d; }

int main (int argc, char** argv)
{
    if (argc == 4 && ! std::strcmp (argv[1], "render"))
    {   // plik: "sr len bpm" / "p id wartosc" / "n start_probki dlugosc nuta vel" / "a probka id wartosc" (automatyka)
        std::ifstream f (argv[2]); double sr, bpm; long len; f >> sr >> len >> bpm; mk::Settings s; std::vector<Ev> ev; struct Au { long t; std::string id; float v; }; std::vector<Au> au; std::string c;
        while (f >> c) { if (c == "p") { std::string id; float v; f >> id >> v; if (! s.set (id.c_str(), v)) { std::printf ("nieznany %s\n", id.c_str()); return 1; } } else if (c == "a") { Au a; f >> a.t >> a.id >> a.v; au.push_back (a); } else { long t, d; int n; float v; f >> t >> d >> n >> v; ev.push_back ({ t, n, v }); ev.push_back ({ t + d, n, 0 }); } }
        std::stable_sort (ev.begin(), ev.end(), [] (const Ev& a, const Ev& b) { return a.t != b.t ? a.t < b.t : a.vel < b.vel; });
        auto e = std::make_unique<mk::Engine>(); e->prepare (sr, 2); e->set (s); e->reset(); const int lat = e->latency(); V l ((size_t) len + lat), r (l); size_t k = 0, q = 0;
        for (long p = 0; p < (long) l.size(); ++p) { while (q < au.size() && au[q].t <= p) { s.set (au[q].id.c_str(), au[q].v); e->set (s); ++q; } if (p % 64 == 0) e->transport (true, p * bpm / 60 / sr, bpm); while (k < ev.size() && ev[k].t <= p) { if (ev[k].vel > 0) e->noteOn (ev[k].note, ev[k].vel); else e->noteOff (ev[k].note); ++k; } e->process (&l[(size_t) p], &r[(size_t) p], 1); }
        std::ofstream w (argv[3], std::ios::binary); for (long i = lat; i < (long) l.size(); ++i) { w.write ((char*) &l[(size_t) i], 4); w.write ((char*) &r[(size_t) i], 4); } return 0;
    }
    auto ep = std::make_unique<mk::Engine>(); auto& e = *ep; const double sr = 44100; e.prepare (sr);
    mk::Settings full; for (auto p : std::initializer_list<std::pair<const char*, float>> { { "play_mode", 0 }, { "oa_voices", 7 }, { "oa_spread", 80 }, { "oa_phmode", 1 }, { "ob_on", 1 }, { "ob_wave", 1 }, { "ob_pwm", 70 }, { "sub_on", 1 }, { "nse_level", 20 }, { "thr_start", 24 }, { "vib_depth", 30 }, { "vib_delay", 10 }, { "flt_env", 2 }, { "flt_res", 50 }, { "drift", 100 }, { "drv_on", 1 }, { "drv_type", 1 }, { "eq_mid", 4 }, { "cho_on", 1 }, { "cho_mode", 1 }, { "dly_on", 1 }, { "rvb_on", 1 }, { "den_amt", 40 }, { "mac_era", 50 }, { "bnc_on", 1 }, { "bnc_mode", 1 }, { "bnc_oct", 40 }, { "st_guard", 1 }, { "chd_type", 3 } }) full.set (p.first, p.second);
    std::vector<Ev> ev { { 0, 57, 1 }, { 9001, 57, 0 }, { 11025, 60, .8f }, { 15000, 64, .7f }, { 30000, 60, 0 }, { 33333, 64, 0 } };
    const auto a = run (e, full, ev, 60000, 512, sr);
    double pk = 0; for (auto x : a.l) pk = std::max (pk, (double) std::abs (x)); check (pk > .05 && pk < 1.0, "gra i miesci sie w skali", num (pk));
    for (int bs : { 1, 16, 64, 100, 441, 2048, 0 }) { const double d = maxDiff (a, run (e, full, ev, 60000, bs, sr)); check (d == 0.0, ("bufor " + std::string (bs ? std::to_string (bs) : "losowy") + " = bufor 512 co do bitu").c_str(), num (d)); }
    { auto f = std::make_unique<mk::Engine>(); f->prepare (sr); check (maxDiff (a, run (*f, full, ev, 60000, 512, sr)) == 0.0, "nowa instancja = ten sam render co do bitu"); }
    { e.set (full); e.reset(); V l (512), r (512); const long before = allocs; for (int i = 0; i < 400; ++i) { if (i % 7 == 0) e.noteOn (40 + i % 40, 1); if (i % 9 == 0) e.noteOff (40 + (i - 14 + 40) % 40); mk::Settings q = full; q.flt_cut = 200.f + 40.f * (float) i; e.set (q); e.transport (true, i, 170); e.process (l.data(), r.data(), 512); } check (allocs == before, "zero alokacji w noteOn / set / process", std::to_string (allocs - before)); }
    // MONO: powtorzona nuta na sinusie bez trzasku
    { mk::Settings s; s.oa_wave = 4; s.thr_on = 0; s.ae_s = 100; s.ae_r = 200; s.hp_mode = 0; auto o = run (e, s, { { 0, 45, 1 }, { 10100, 45, 1 } }, 20000, 512, sr); double n = 0, m = 0; for (int i = 4000; i < 20000; ++i) { const double d = std::abs (o.l[(size_t) i] - 2 * o.l[(size_t) i - 1] + o.l[(size_t) i - 2]); if (i > 10100 && i < 10700) n = std::max (n, d); else if (i < 10000) m = std::max (m, d); } double st = 0, sm = 0; for (int i = 4000; i < 20000; ++i) { const double d = std::abs (o.l[(size_t) i] - o.l[(size_t) i - 1]); if (i > 10100 && i < 10700) st = std::max (st, d); else if (i < 10000) sm = std::max (sm, d); } check (st < 2 * sm, "MONO: powtorzona nuta bez skoku (<= 2x normalny krok)", num (st / sm)); }
    // sample rate
    { double ref = 0; for (double q : { 44100., 48000., 88200., 96000. }) { auto f = std::make_unique<mk::Engine>(); f->prepare (q); mk::Settings s; s.thr_on = 0; s.ae_s = 100; auto o = run (*f, s, { { 0, 69, 1 } }, (long) q, 512, q); const double v = rms (o.l, (long) (.3 * q), (long) q); if (q == 44100) ref = v; check (std::abs (v - ref) < .5, ("poziom przy " + num (q) + " Hz w granicach 0.5 dB").c_str(), num (v - ref) + " dB"); } }
    // BOUNCE: nuta na off-beacie ma ucichnac przed kickiem w kazdym tempie
    for (double bpm : { 150., 170., 190. })
    {
        const double b = sr * 60 / bpm; mk::Settings s; s.ae_s = 100; s.thr_on = 0; s.hp_mode = 0; s.lim_on = 0; s.bnc_on = 1; s.bnc_gap = 10; const int lat = e.latency();
        auto o = run (e, s, { { (long) (.5 * b), 40, 1 } }, (long) (3 * b), 441, sr, bpm); const double on = rms (o.l, (long) (.6 * b), (long) (.8 * b)), gap = rms (o.l, (long) (.9 * b) + lat + 40, (long) b), later = rms (o.l, (long) (1.1 * b), (long) (2.9 * b));
        check (on > -40 && gap < on - 90 && later < on - 90, ("BOUNCE CUT: cisza przed kickiem przy " + num (bpm) + " BPM").c_str(), "nuta " + num (on) + " dB, przerwa " + num (gap));
        s.bnc_amt = 50; auto h = run (e, s, { { (long) (.5 * b), 40, 1 } }, (long) (2 * b), 441, sr, bpm); const double half = rms (h.l, (long) (.93 * b) + lat, (long) b) - rms (h.l, (long) (.6 * b), (long) (.8 * b)); if (bpm == 170.) check (std::abs (half + 6.02) < 1.0, "BOUNCE AMOUNT 50 % = okolo -6 dB", num (half));
        s.bnc_amt = 100; s.bnc_mode = 1; auto d = run (e, s, { { 0, 40, 1 } }, (long) (4 * b), 441, sr, bpm); if (bpm == 170.) check (rms (d.l, (long) (2.4 * b), (long) (2.8 * b)) > on - 1.5 && rms (d.l, (long) (2.92 * b) + lat, (long) (3.05 * b)) < on - 60, "BOUNCE DUCK: dluga nuta wraca i znika na kazdym kicku");
    }
    { mk::Settings s; s.bnc_on = 0; s.ae_s = 100; const auto x = run (e, s, { { 0, 57, 1 } }, 30000, 512, sr); s.bnc_amt = 30; s.bnc_oct = 90; s.bnc_gap = 40; check (maxDiff (x, run (e, s, { { 0, 57, 1 } }, 30000, 512, sr)) == 0, "BOUNCE OFF: pozostale galki BOUNCE nic nie zmieniaja"); }
    // DENSITY
    { mk::Density d; d.prepare (sr); uint32_t g = 1; bool same = true; for (int i = 0; i < 20000; ++i) { g = g * 1664525u + 1013904223u; float l = (float) (int) g / 4.3e9f, r = l * .5f, l0 = l, r0 = r; d.process (l, r, 0); same = same && l == l0 && r == r0; } check (same, "DENSITY 0 % nie zmienia ani jednego bitu"); }
    { std::string x; double lo = 99, hi = -99; mk::Settings s; s.play_mode = 0; s.thr_on = 0; s.oa_voices = 7; s.oa_phmode = 1; s.oa_spread = 60; for (float d : { 0.f, 25.f, 50.f, 100.f }) { s.den_amt = d; auto o = run (e, s, { { 0, 57, 1 }, { 0, 60, 1 }, { 0, 64, 1 }, { 30000, 57, 0 }, { 30000, 60, 0 }, { 30000, 64, 0 } }, 30000, 512, sr); const double v = rms (o.l, 2000, 30000); lo = std::min (lo, v); hi = std::max (hi, v); x += num (v) + " "; } check (hi - lo < 6, "DENSITY 0 / 25 / 50 / 100 %: poziom w granicach 6 dB", x); }
    // ERA: ruch galki bez skoku
    { mk::Settings s; s.oa_wave = 4; s.thr_on = 0; s.ae_s = 100; s.hp_mode = 0; e.set (s); e.reset(); V l (64), r (64); e.noteOn (57, 1); float p = 0; double m0 = 0, m1 = 0; for (int i = 0; i < 1400; ++i) { if (i > 400) s.mac_era = std::min (100.f, (float) (i - 400) * .1f); e.set (s); e.process (l.data(), r.data(), 64); for (float q : l) { const double d = std::abs (q - p); if (i > 400) m1 = std::max (m1, d); else if (i > 100) m0 = std::max (m0, d); p = q; } } check (m1 < 2.5 * m0, "ERA 0 -> 100 % w trakcie nuty bez trzasku", num (m1 / m0)); }
    // PITO P1 DOBLE: brzmienie zatwierdzone przez wlasciciela (2026-12-26, "1:1"). NIE zmieniac wzorca bez jego zgody.
    { mk::Settings s; for (auto p : std::initializer_list<std::pair<const char*, float>> { { "oa_wave", 5 }, { "oa_harm", 4 }, { "oa_width", 62 }, { "oa_level", 90 }, { "ob_on", 1 }, { "ob_wave", 0 }, { "ob_fine", 0 }, { "ob_voices", 2 }, { "ob_detune", 0.8f }, { "ob_side", 100 }, { "ob_spread", 100 }, { "ob_phase", 30 }, { "ob_level", 80 }, { "thr_start", 47 }, { "thr_sync", 3 }, { "thr_curve", 35 }, { "flt_cut", 15000 }, { "flt_res", 0 }, { "flt_key", 0 }, { "flt_drive", 0 }, { "flt_env", 1.5f }, { "fe_d", 200 }, { "hp_mode", 0 }, { "ae_d", 160 }, { "ae_s", 54 }, { "ae_curve", 50 }, { "ae_r", 5 }, { "eq_mid", 2.5f }, { "eq_midhz", 1800 }, { "eq_high", 2 }, { "st_mono", 350 } }) if (! s.set (p.first, p.second)) check (false, p.first);
      auto o = run (e, s, { { 0, 60, 1 }, { 60000, 60, 0 } }, 62000, 512, sr); std::vector<double> f; for (long w : { 200, 900, 1800, 3000, 5000, 12000, 30000, 55000 }) for (double hz : { 0., 261.626, 1046.5, 2354.6 }) { double c = 0, q = 0; const long n = hz > 0 ? 1348 : 400; for (long i = 0; i < n; ++i) { const double x = .5 * (o.l[(size_t) (w + i)] + o.r[(size_t) (w + i)]); if (hz > 0) { c += x * std::cos (2 * M_PI * hz * i / sr); q += x * std::sin (2 * M_PI * hz * i / sr); } else c += x * x; } f.push_back (hz > 0 ? 10 * std::log10 (4 * (c * c + q * q) / (double) (n * n) + 1e-9) : 10 * std::log10 (c / n + 1e-9)); }
      static const double gold[32] { -13.48, -48.70, -29.14, -36.35, -14.04, -46.39, -34.01, -36.80, -15.24, -37.75, -40.25, -33.69, -16.93, -24.23, -26.16, -48.02, -18.25, -18.32, -18.72, -42.13, -18.35, -18.58, -18.55, -40.51, -18.43, -19.36, -17.91, -41.96, -19.19, -21.16, -18.31, -43.52 }; double worst = 0; if (std::getenv ("MK_GOLD")) for (double v : f) std::printf ("%.2f, ", v); else { for (size_t i = 0; i < f.size(); ++i) worst = std::max (worst, std::abs (f[i] - gold[i])); check (worst < .25, "PITO P1 = zatwierdzony wzorzec (odchylka < 0.25 dB)", num (worst) + " dB"); } }
    { int n = 0; std::string wrong; for (const auto& p : mk::factory::presets) { mk::Settings s; bool ids = true; for (const auto& v : p.values) if (v.id != nullptr) ids = ids && s.set (v.id, v.v); auto o = run (e, s, { { 0, 57, 1 }, { 40000, 57, 0 } }, 60000, 441, sr); double top = 0; bool fin = true; for (float x : o.l) { fin = fin && std::isfinite (x); top = std::max (top, (double) std::abs (x)); } if (! ids || ! fin || top < .02 || top > 1.0) wrong += std::string (p.name) + " "; ++n; } check (n == 64 && wrong.empty(), "64 presety fabryczne: znane ID, graja, bez NaN, bez przesteru wyjscia", wrong); }
    // Wszystkie 64 presety zatwierdzil wlasciciel (2026-12-26). Wzorzec: glosnosc i jasnosc w 4 oknach. MK_GOLD2=1 wypisuje nowy wzorzec - tylko za zgoda wlasciciela.
    { int n = 0; double worst = 0; std::string wrong; const bool print = std::getenv ("MK_GOLD2") != nullptr;
      for (const auto& p : mk::factory::presets) { mk::Settings s; for (const auto& v : p.values) if (v.id != nullptr) s.set (v.id, v.v); auto o = run (e, s, { { 0, 57, 1 }, { 30000, 57, 0 } }, 44100, 512, sr); double top = 0; int k = 0; for (long w : { 300, 3000, 15000, 30200 }) for (int part = 0; part < 3; ++part) { double a = 0; for (long i = w; i < w + 2500; ++i) { const size_t q = (size_t) i; const double m = .5 * (o.l[q] + o.r[q]), m1 = .5 * (o.l[q - 1] + o.r[q - 1]), x = part == 0 ? m : part == 1 ? m - m1 : .5 * (o.l[q] - o.r[q]); a += x * x; } const double db = 10 * std::log10 (a / 2500 + 1e-7); if (print) std::printf ("%.2ff,", db); else top = std::max (top, std::abs (db - presetGold[n][k])); ++k; } if (print) std::printf ("\n"); else if (top > .5) wrong += std::string (p.name) + " "; worst = std::max (worst, top); ++n; }
      if (! print) check (wrong.empty(), "64 presety = zatwierdzone wzorce (odchylka < 0.5 dB)", num (worst) + " dB " + wrong); }
    // NaN
    { uint32_t g = 99; auto rnd = [&] { g = g * 1664525u + 1013904223u; return (float) (g >> 8) / 16777216.f; }; bool fin = true; double top = 0; V l (512), r (512); for (int t = 0; t < 1500; ++t) { mk::Settings s;
#define MK_R(id, lo, hi, def) s.id = lo + (hi - lo) * rnd();
#define MK_I(id, lo, hi, def) s.id = std::round (lo + (hi - lo) * rnd());
        MK_PARAMS (MK_R, MK_I) s.lim_on = 1; s.master = std::min (0.f, s.master); e.set (s); if (t % 5 == 0) e.reset(); e.noteOn (24 + (int) (rnd() * 84), 1); e.noteOn (24 + (int) (rnd() * 84), rnd()); for (int b = 0; b < 12; ++b) { e.transport (true, t + b * .03, 60 + 200 * rnd()); e.process (l.data(), r.data(), 512); for (int i = 0; i < 512; ++i) { fin = fin && std::isfinite (l[(size_t) i]) && std::isfinite (r[(size_t) i]); top = std::max (top, (double) std::abs (l[(size_t) i])); } } } check (fin && top <= 1.0, "1500 losowych ustawien: brak NaN / Inf, szczyt <= 0 dBFS", num (top)); }
    { mk::Settings s; auto o = run (e, s, { { 0, 57, 1 }, { 5000, 57, 0 } }, 300000, 512, sr); check (rms (o.l, 200000, 300000) < -190, "cisza po puszczeniu nuty"); }
    { mk::Settings s = full; s.den_amt = 40; auto f = std::make_unique<mk::Engine>(); f->prepare (48000); for (int c = 0; c < 4; ++c) { mk::Settings q; const char* n = "bas, 1 glos"; int notes = 1; if (c == 1) { n = "hoover + efekty"; q = s; q.play_mode = 1; q.chd_type = 0; q.oa_voices = 5; } if (c == 2) { n = "8 glosow x 18 pil + efekty"; notes = 8; } if (c == 3) { n = "16 glosow x 18 pil + efekty"; notes = 16; } if (c >= 2) { q = s; q.chd_type = 0; q.mac_era = 0; q.poly = 16; q.oa_voices = q.ob_voices = 9; q.ob_spread = 60; q.vib_depth = 0; } q.bnc_on = c == 0; q.bnc_mode = 0; q.ae_s = 100; f->set (q); f->reset(); for (int i = 0; i < notes; ++i) f->noteOn (48 + 2 * i, 1); V l (512), r (512); double best = 9; for (int t = 0; t < 4; ++t) { auto t0 = std::chrono::steady_clock::now(); for (int i = 0; i < 60; ++i) { if (c == 0 && i % 16 == 0) f->noteOn (40, 1); f->process (l.data(), r.data(), 512); } best = std::min (best, std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count()); } std::printf ("CPU %-30s %.1f %% rdzenia (2x, 48 kHz)\n", n, best / (60 * 512 / 48000.) * 100); } }
    std::printf ("latencja %d probek\n%s\n", e.latency(), bad ? "SA BLEDY" : "WSZYSTKO OK"); return bad;
}
