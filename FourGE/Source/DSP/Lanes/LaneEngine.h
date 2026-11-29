#pragma once
// =====================================================================
//  4GE LANES (LANES_REWORK.md 6 / 7 / 21): LANE MANAGER + LANE MIXER
//    per LANE: its own engine instance (SINE / NOISE / CLICK / TOK / HARDCORE / CLASSIC PUNCH), START / LENGTH on the kick's time,
//    an ADSR relative to the LANE (START -> END, then RELEASE), PITCH (st on the MIDI note), its own short chain (DRIVE -> LOW CUT ->
//    HIGH CUT), LEVEL / PAN, MUTE / SOLO, and the GROUP it goes to: DIRECT (straight to the mix) or GROUP 1-4 (a shared drive:
//    the lanes of a group are distorted TOGETHER - e.g. the millennium "cz" noise + the tone), then the LANE MIXER -> the kick's
//    processing (the engine's master clip / dynamics / safety). Runs at the oversampled rate, mono kicks (a new note restarts).
//  The lane's engine parameters come from its own frame: defaults + the lane's stored values (published by the processor) + the
//  8 QUICK knobs (automatable) on top. No allocation on the audio thread (everything sized in prepare()).
// =====================================================================
#include "../../Lanes/LaneTypes.h"
#include "../../Parameters/ParamFrame.h"
#include "../EngineCook.h"
#include "../Front/Tok.h"
#include "../Front/Click.h"
#include "../Core/ClassicPunch.h"
#include "LaneGen.h"
#include "LaneFx.h"
#include <vector>
#include <memory>

namespace fge::dsp::lanes
{
    using namespace fge::lanes;

    class LaneEngine
    {
    public:
        void prepare (double osRate, int maxOsBlock)
        {
            fs = osRate;
            for (auto& l : lane)
            {
                if (l == nullptr) l = std::make_unique<Lane>();
                l->work = ParamFrame::defaults();
                l->fx.prepare (fs);
                l->hc.prepare (fs); l->tok.prepare (fs); l->clk.prepare (fs); l->cp.prepare (fs); l->sine.prepare (fs); l->noise.prepare (fs);
                l->version = ~0u;
            }
            for (auto& g : grp) g.assign ((size_t) maxOsBlock + 8, 0.f);
            for (auto& g : gstate) { g.dc.hp (fs, 8.0, 0.7071); g.lp1.clear(); g.lp2.clear(); g.dc.clear(); }
            (void) quickTable();
            active = false;
        }
        void setData (const Data* d) { data = d; }

        void trigger (float noteHz, float velocityGain)
        {
            note = noteHz; vel = velocityGain; t = 0.0; active = true;
            for (auto& l : lane) l->restart = true;
        }

        // adds the lanes into L / R (n samples at the oversampled rate); f = the plugin's frame (the lane slots' own knobs)
        void process (const ParamFrame& f, float* L, float* R, int n)
        {
            if (! active) return;
            bool anySolo = false;
            for (int k = 0; k < numSlots; ++k) if (f.idx (slotParam (k, FType)) != fge::lanes::Empty && f.on (slotParam (k, FSolo))) anySolo = true;
            for (auto& g : grp) std::fill (g.begin(), g.begin() + n, 0.f);
            const double dt = 1000.0 / fs;
            bool anyPlaying = false;
            for (int k = 0; k < numSlots; ++k)
            {
                auto& l = *lane[(size_t) k];
                const int type = f.idx (slotParam (k, FType));
                if (type == fge::lanes::Empty) { l.type = fge::lanes::Empty; continue; }
                if (! cook (l, k, type, f)) continue;
                const bool silent = f.on (slotParam (k, FMute)) || (anySolo && ! f.on (slotParam (k, FSolo)));
                const float startMs = f[slotParam (k, FStart)], lenMs = f[slotParam (k, FLength)];
                const float relMs = std::max (1.f, f[slotParam (k, FRelease)]);
                if ((float) (t * 1000.0) > startMs + lenMs + relMs * 5.f + l.fxTailMs) continue;   // (this lane is over - its FX tail too)
                anyPlaying = true;
                const int g = f.idx (slotParam (k, FGroup));
                const float pan = f[slotParam (k, FPan)];
                const float gL = std::sqrt (0.5f * (1.f - pan)) * 1.41421356f, gR = std::sqrt (0.5f * (1.f + pan)) * 1.41421356f;
                float* gbus = g >= 1 && g <= numGroups ? grp[(size_t) g - 1].data() : nullptr;
                const float hz = note * std::exp2 (f[slotParam (k, FPitch)] / 12.f);
                const float aMs = std::max (0.f, f[slotParam (k, FAttack)]), dMs = std::max (1.f, f[slotParam (k, FDecay)]), sus = std::clamp (f[slotParam (k, FSustain)], 0.f, 1.f);
                for (int i = 0; i < n; ++i)
                {
                    const float ms = (float) ((t + (double) i * dt / 1000.0) * 1000.0) - startMs;
                    if (ms < 0.f) continue;
                    if (l.restart) { restartUnits (l); l.restart = false; }
                    const float e = env (l, ms, lenMs, relMs, aMs, dMs, sus);
                    float x = 0.f;
                    if (e > 0.f || ms <= lenMs)
                    {
                        x = render (l, ms, hz);
                        if (l.drive > 1.0001f) x = std::tanh (x * l.drive) / std::tanh (std::min (l.drive, 3.f));
                        if (l.lowOn) x = l.hp2.tick (l.hp1.tick (x));
                        if (l.highOn) x = l.lp2.tick (l.lp1.tick (x));
                        x *= e;
                    }
                    else if (l.fxTailMs <= 0.f) continue;
                    x = l.fx.process (x);                                         // the lane's FX RACK (after its envelope: a reverb rings on)
                    l.level += (l.levelTarget - l.level) * 0.002f;
                    x *= l.level * vel;
                    if (silent || ! std::isfinite (x)) continue;
                    if (gbus != nullptr) gbus[i] += x;
                    else { L[i] += x * gL; R[i] += x * gR; }
                }
            }
            for (int gi = 0; gi < numGroups; ++gi) mixGroup (gi, f, L, R, n);
            t += (double) n / fs;
            if (! anyPlaying && t > 0.05) active = false;
        }

    private:
        struct Lane
        {
            ParamFrame work;
            uint32_t version = ~0u;
            int type = fge::lanes::Empty;
            bool restart = false;
            hardcore::Settings hcS; hardcore::Unit hc;
            front::TokSettings tkS; front::TokUnit tok;
            front::ClickSettings ckS; front::ClickUnit clk;
            classicpunch::Settings cpS; classicpunch::Unit cp;
            SineSettings snS; SineGen sine;
            NoiseSettings nzS; NoiseGen noise;
            float drive = 1.f, level = 0.f, levelTarget = 1.f;
            bool lowOn = false, highOn = false;
            bq::Biquad hp1, hp2, lp1, lp2;
            float envLast = 0.f, relFrom = -1.f;
            FxRack fx; float fxTailMs = 0.f;
        };

        // the lane's frame (stored values + QUICK knobs) -> its engine settings + its chain (per block)
        bool cook (Lane& l, int k, int type, const ParamFrame& f)
        {
            static const SlotData none {};
            const auto& sd = data != nullptr ? data->slot[(size_t) k] : none;   // (no patch data: the type's defaults)
            if (sd.version != l.version || type != l.type)
            {
                l.work = defaultsFrame();
                for (int i = 0; i < std::min (sd.n, (int) sd.v.size()); ++i)
                    if (sd.v[(size_t) i].first >= 0 && sd.v[(size_t) i].first < P::count) l.work[sd.v[(size_t) i].first] = sd.v[(size_t) i].second;
                l.version = sd.version;
                if (type != l.type) { l.type = type; l.restart = true; }
            }
            for (int q = 0; q < numQuick; ++q)
                if (const int tgt = quickTarget (type, q); tgt >= 0) l.work[tgt] = quickToValue (tgt, f[slotParam (k, FQ1 + q)]);
            const auto& w = l.work;
            const float lenMs = f[slotParam (k, FLength)] + f[slotParam (k, FRelease)];
            switch (type)
            {
                case fge::lanes::Hardcore: cookHardcoreFrame (w, l.hcS); l.hcS.on = true; l.hcS.lengthMs = lenMs; break;
                case fge::lanes::Tok:
                {
                    auto& s = l.tkS; s.on = true; s.gain = 1.f; s.type = w.idx (P::tkType); s.tuneSt = w[P::tkTune]; s.lengthMs = w[P::tkLength]; s.peakMs = w[P::tkPeak];
                    s.fade = w[P::tkFade]; s.tone = w[P::tkTone]; s.pitchMode = w.idx (P::tkPitchMode); s.penvStartSt = w[P::tkPenvStart]; s.penvEndSt = w[P::tkPenvEnd];
                    s.penvMs = w[P::tkPenvTime]; s.drive = w[P::tkDrive];
                    break;
                }
                case fge::lanes::Click:
                {
                    auto& s = l.ckS; s.on = true; s.gain = 1.f; s.type = w.idx (P::clkType); s.pitchHz = w[P::clkPitch]; s.lengthMs = w[P::clkLength]; s.decay = w[P::clkDecay];
                    s.tone = w[P::clkTone]; s.drive = w[P::clkDrive]; s.mix = w[P::clkMix];
                    break;
                }
                case fge::lanes::ClassicPunch:
                {
                    auto& q = l.cpS; q.on = true;
                    q.shape = w[P::cpShape]; q.transLevel = w[P::cpTrans]; q.transMs = w[P::cpTransMs]; q.transHz = w[P::cpTransHz];
                    q.resLevel = w[P::cpRes]; q.resHz = w[P::cpResHz]; q.resQ = w[P::cpResQ]; q.noise = w[P::cpNoise]; q.noiseHz = w[P::cpNoiseHz];
                    q.startHz = w[P::cpStart]; q.hitHz = w[P::cpHit]; q.dropMs = w[P::cpDrop]; q.glideMs = w[P::cpGlide]; q.curve = w[P::cpCurve];
                    q.endSt = w[P::cpEndSt]; q.follow = true;
                    q.lowCut = w[P::cpLowCut]; q.lowMidHz = w[P::cpLmHz]; q.lowMidDb = w[P::cpLmDb]; q.midHz = w[P::cpMidHz]; q.midDb = w[P::cpMidDb]; q.highCut = w[P::cpHighCut];
                    q.satDb = w[P::cpSat]; q.asym = w[P::cpAsym]; q.satDecayMs = w[P::cpSatDecay]; q.wsType = w.idx (P::cpWsType); q.wsDb = w[P::cpWsDb]; q.transCtrl = w[P::cpTransCtrl];
                    q.attackMs = w[P::cpAttack]; q.holdMs = w[P::cpHold]; q.decayMs = w[P::cpDecay]; q.decayCurve = w[P::cpDecayCurve];
                    break;
                }
                case fge::lanes::Sine:  l.snS = { w.idx (P::lsWave), w[P::lsStart], w[P::lsTime], w[P::lsCurve], w[P::lsHarm], w[P::lsPhase] / 360.f }; break;
                case fge::lanes::Noise: l.nzS = { w.idx (P::lzType), w[P::lzTone], w[P::lzWidth], w[P::lzGrain] }; break;
                default: return false;
            }
            // the lane's FX RACK (6 slots in order)
            {
                std::array<FxSlotSettings, numFxSlots> fx {};
                l.fxTailMs = 0.f;
                for (int sl = 0; sl < numFxSlots; ++sl)
                {
                    const int base = fxParam (k, sl);
                    fx[(size_t) sl] = { f.idx (base), f[base + 1], f[base + 2], f[base + 3], f[base + 4] };
                    if (fx[(size_t) sl].type == FxReverb && fx[(size_t) sl].mix > 0.f) l.fxTailMs = std::max (l.fxTailMs, fxKnob (FxReverb, 1, fx[(size_t) sl].b).value);
                }
                l.fx.cook (fx);
            }
            // the lane's own chain
            const float dDb = f[slotParam (k, FDrive)];
            l.drive = std::pow (10.f, dDb / 20.f);
            const float lc = f[slotParam (k, FLowCut)], hc = f[slotParam (k, FHighCut)];
            l.lowOn = lc > 10.5f; l.highOn = hc < 19900.f;
            if (l.lowOn) { l.hp1.hp (fs, lc, 0.5412); l.hp2.hp (fs, lc, 1.3066); }
            if (l.highOn) { const double h = std::min ((double) hc, fs * 0.45); l.lp1.lp (fs, h, 0.5412); l.lp2.lp (fs, h, 1.3066); }
            const float lv = f[slotParam (k, FLevel)];
            l.levelTarget = lv <= -59.9f ? 0.f : std::pow (10.f, lv / 20.f);
            if (l.restart) l.level = l.levelTarget;
            return true;
        }
        static const ParamFrame& defaultsFrame() { static const ParamFrame d = ParamFrame::defaults(); return d; }

        void restartUnits (Lane& l)
        {
            l.fx.reset();
            l.hc.reset(); l.tok.reset(); l.clk.reset(); l.cp.reset(); l.sine.reset (l.snS); l.noise.reset();
            for (auto* b : { &l.hp1, &l.hp2, &l.lp1, &l.lp2 }) b->clear();
            l.envLast = 0.f; l.relFrom = -1.f; l.level = l.levelTarget;
        }

        // ADSR on the LANE's own time: ATTACK -> DECAY to SUSTAIN -> held to LENGTH -> RELEASE
        static float env (Lane& l, float ms, float lenMs, float relMs, float a, float d, float su)
        {
            float e;
            if (ms < lenMs)
            {
                if (ms < a) e = ms / std::max (0.001f, a);
                else e = su + (1.f - su) * std::exp (-(ms - a) * 4.6f / d);
                l.envLast = e; l.relFrom = -1.f;
            }
            else
            {
                if (l.relFrom < 0.f) l.relFrom = l.envLast;
                e = l.relFrom * std::exp (-(ms - lenMs) * 4.6f / relMs);
                if (e < 1.0e-4f) e = 0.f;
            }
            return e;
        }

        float render (Lane& l, float ms, float hz)
        {
            switch (l.type)
            {
                case fge::lanes::Hardcore:     return l.hc.process (l.hcS, ms, hz);
                case fge::lanes::Tok:          return l.tok.process (l.tkS, ms, hz);
                case fge::lanes::Click:        return l.clk.process (l.ckS, ms);
                case fge::lanes::ClassicPunch: return l.cp.process (l.cpS, ms, hz);
                case fge::lanes::Sine:         return l.sine.process (l.snS, ms, hz);
                case fge::lanes::Noise:        return l.noise.process (l.nzS);
                default:           return 0.f;
            }
        }

        // a GROUP: the summed lanes through ONE drive (SOFT / HARD / TUBE / FOLD + ASYMMETRY) -> TONE (low-pass) -> LEVEL -> the mix
        void mixGroup (int gi, const ParamFrame& f, float* L, float* R, int n)
        {
            auto& b = grp[(size_t) gi];
            bool any = false;
            for (int i = 0; i < n && ! any; ++i) any = b[(size_t) i] != 0.f;
            if (! any) return;
            const float g = std::pow (10.f, f[groupParam (gi, 0)] / 20.f), asym = f[groupParam (gi, 2)];
            const int shape = f.idx (groupParam (gi, 1));
            const float tone = f[groupParam (gi, 3)], lv = f[groupParam (gi, 4)];
            const float out = lv <= -59.9f ? 0.f : std::pow (10.f, lv / 20.f);
            auto& gs = gstate[(size_t) gi];
            const bool lpOn = tone < 19900.f;
            if (lpOn) { const double h = std::min ((double) tone, fs * 0.45); gs.lp1.lp (fs, h, 0.5412); gs.lp2.lp (fs, h, 1.3066); }
            for (int i = 0; i < n; ++i)
            {
                float x = b[(size_t) i] * g + 0.3f * asym;
                switch (shape)
                {
                    case 1:  x = std::clamp (x, -1.f, 1.f); break;                                      // HARD
                    case 2:  x = x >= 0.f ? std::tanh (x) : std::tanh (0.6f * x) / 0.6f * 0.8f; break;  // TUBE (uneven halves)
                    case 3:  x = std::sin (1.5707963f * std::clamp (x, -3.f, 3.f)); break;              // FOLD
                    default: x = std::tanh (x);                                                          // SOFT
                }
                x = gs.dc.tick (x);
                if (lpOn) x = gs.lp2.tick (gs.lp1.tick (x));
                x *= out;
                L[i] += x; R[i] += x;
            }
        }

        struct GroupState { bq::Biquad lp1, lp2, dc; };
        double fs = 48000.0, t = 0.0;
        float note = 55.f, vel = 1.f;
        bool active = false;
        const Data* data = nullptr;
        std::array<std::unique_ptr<Lane>, numSlots> lane {};
        std::array<std::vector<float>, numGroups> grp {};
        std::array<GroupState, numGroups> gstate {};
    };
}
