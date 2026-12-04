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
#include "OscLane.h"
#include "../Tone/ReverseBass.h"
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
                l->fxR.prepare (fs);
                l->rw.prepare (fs); l->ex.prepare (fs); l->zg.prepare (fs); l->pt.prepare (fs); l->zp.prepare (fs); l->rp.prepare (fs); l->sp.prepare (fs); l->cr.prepare (fs);
                l->rb.prepare (fs);
                l->hc.prepare (fs); l->tok.prepare (fs); l->clk.prepare (fs); l->cp.prepare (fs); l->sine.prepare (fs); l->noise.prepare (fs); l->osc.prepare (fs);
                l->version = ~0u;
            }
            for (auto& lb : laneBuf) for (auto& ch : lb) ch.assign ((size_t) maxOsBlock + 8, 0.f);
            for (auto& g : grp) g.assign ((size_t) maxOsBlock + 8, 0.f);
            for (auto& ch : postBuf) ch.assign ((size_t) maxOsBlock + 8, 0.f);
            for (auto& g : grpR) g.assign ((size_t) maxOsBlock + 8, 0.f);
            for (auto* gsArr : { &gstate, &gstateR }) for (auto& g : *gsArr) { g.dc.hp (fs, 8.0, 0.7071); g.lp1.clear(); g.lp2.clear(); g.dc.clear(); }
            (void) quickTable();
            active = false;
        }
        void setData (const Data* d) { data = d; }
        // the tempo (host BPM, else the LOCAL BPM): REVERSE BASS lanes last whole beats on it
        void setTempo (double bpm) { beatMs = bpm > 20.0 && std::isfinite (bpm) ? (float) (60000.0 / std::min (400.0, bpm)) : 400.f; }
        // CLASSIC lanes: the engine hands in the inner engine's raw block (this block, oversampled) as the lane's source;
        // post = the lane leaves the mixer after the master clip (SUB (CLASSIC) / CLASSIC KICK), unless it goes to a GROUP
        void clearExternal() { for (auto& e : ext) e = {}; }
        void setExternal (int k, const float* l, const float* r, bool post) { ext[(size_t) k] = { l, r, post }; }
        bool hasPost() const { return postUsed; }
        const float* postL() const { return postBuf[0].data(); }
        const float* postR() const { return postBuf[1].data(); }

        void trigger (float noteHz, float velocityGain, int midiNote = 33, uint32_t hitCount = 0)
        {
            note = noteHz; vel = velocityGain; t = 0.0; active = true; noteNum = midiNote; hits = hitCount; relAtMs = -1.f; noteEndMs = -1.f;
            for (auto& l : lane) l->restart = true;
        }

        void noteOff() { if (active && relAtMs < 0.f) relAtMs = (float) (t * 1000.0); }       // KICK END = NOTE: every lane releases now
        void noteEnd() { if (active && noteEndMs < 0.f) noteEndMs = (float) (t * 1000.0); }    // the note ends in the piano roll (any KICK END): REVERSE BASS stops here (owner 2026-12-04)
        // adds the lanes into L / R (n samples at the oversampled rate); f = the plugin's frame (the lane slots' own knobs)
        // the whole lane path in one call (render -> mix): the pages' modules are applied between the two by the engine (render / mix)
        void process (const ParamFrame& f, float* L, float* R, int n) { render (f, n); mix (f, L, R, n); }
        // 1) every lane into its own stereo buffer (generator -> drive / cuts -> ADSR -> FX rack -> level x velocity)
        void render (const ParamFrame& f, int n)
        {
            laneLive.fill (false); nNow = n;
            if (! active) return;
            bool anySolo = false;
            for (int k = 0; k < numSlots; ++k) if (f.idx (slotParam (k, FType)) != fge::lanes::Empty && f.on (slotParam (k, FSolo))) anySolo = true;
            
            const double dt = 1000.0 / fs;
            bool anyPlaying = false;
            for (int k = 0; k < numSlots; ++k)
            {
                auto& l = *lane[(size_t) k];
                const int type = f.idx (slotParam (k, FType));
                if (type == fge::lanes::Empty) { l.type = fge::lanes::Empty; continue; }
                if (! cook (l, k, type, f)) continue;
                static const SlotData noData {};
                const auto& sdat = data != nullptr ? data->slot[(size_t) k] : noData;
                const bool silent = f.on (slotParam (k, FMute)) || (anySolo && ! f.on (slotParam (k, FSolo)));
                const bool rev = type == fge::lanes::ReverseBass;                  // (REVERSE BASS: its length = beats on the grid, cut at the END OF THE NOTE in the piano roll whatever KICK END is)
                const float startMs = f[slotParam (k, FStart)], lenMs = rev ? (noteEndMs >= 0.f ? std::min (l.rbS.lenMs, std::max (0.f, noteEndMs - startMs)) : l.rbS.lenMs) : relAtMs >= 0.f ? std::min (f[slotParam (k, FLength)], std::max (0.f, relAtMs - startMs)) : f[slotParam (k, FLength)];
                const float relMs = std::max (1.f, f[slotParam (k, FRelease)]);
                if ((float) (t * 1000.0) > startMs + lenMs + relMs * 5.f + l.fxTailMs) continue;   // (this lane is over - its FX tail too)
                anyPlaying = true;
                laneLive[(size_t) k] = true; laneSilent[(size_t) k] = silent;
                float* bl = laneBuf[(size_t) k][0].data(); float* br = laneBuf[(size_t) k][1].data();
                std::fill (bl, bl + n, 0.f); std::fill (br, br + n, 0.f);
                const bool classic = isClassic (type);
                const float chaos = classic ? 0.f : f[P::macro_chaos];     // (a CLASSIC lane's inner engine plays the macros itself)                       // MACROS (LANE MODE): PITCH = the whole kick up to +12 st, CHAOS = a per-hit drift
                const float jit = chaos > 0.f ? chaos * (float) ((((hits * 2654435761u) ^ (uint32_t) (k * 40503)) >> 8 & 0xffff) / 32767.5 - 1.0) : 0.f;
                // STICK TO (owner 2026-12-01): the lane plays on its own NOTE, whatever note plays the kick (PITCH / the PITCH macro still move it)
                const float base = f.on (stickParam (k, 0)) ? 440.f * std::exp2 ((float) (f.idx (stickParam (k, 1)) + stickNoteBase - 69) / 12.f) : note;
                const float hz = base * std::exp2 ((f[slotParam (k, FPitch)] + 12.f * f[P::macro_pitch] + 0.5f * jit) / 12.f);
                const float aMs = std::max (0.f, f[slotParam (k, FAttack)]), dMs = std::max (1.f, f[slotParam (k, FDecay)]), sus = std::clamp (f[slotParam (k, FSustain)], 0.f, 1.f);
                for (int i = 0; i < n; ++i)
                {
                    const float ms = (float) ((t + (double) i * dt / 1000.0) * 1000.0) - startMs;
                    if (ms < 0.f) continue;
                    if (l.restart) { restartUnits (l); l.restart = false; }
                    const float e = sdat.hasAmp ? drawnEnv (l, sdat.amp, ms, lenMs, relMs) : env (l, ms, lenMs, relMs, aMs, dMs, sus);
                    const float hzNow = sdat.hasPitch ? hz * std::exp2 (2.f * sdat.pitch.eval (std::clamp (ms / std::max (1.f, lenMs), 0.f, 1.f), l.pitchSeg)) : hz;
                    float x = 0.f, y = 0.f;                                       // (stereo: ZAAG / RAW / EXP / PVC / ZAAG PUNCH play wide)
                    if (e > 0.f || ms <= lenMs)
                    {
                        if (classic) { const auto& xe = ext[(size_t) k]; if (xe.l != nullptr) { x = xe.l[i]; y = xe.r[i]; } }
                        else render (l, ms, hzNow, x, y);
                        if (l.drive > 1.0001f) { const float nd = std::tanh (std::min (l.drive, 3.f)); x = std::tanh (x * l.drive) / nd; y = std::tanh (y * l.drive) / nd; }
                        if (l.lowOn) { x = l.hp2.tick (l.hp1.tick (x)); y = l.hp2R.tick (l.hp1R.tick (y)); }
                        if (l.highOn) { x = l.lp2.tick (l.lp1.tick (x)); y = l.lp2R.tick (l.lp1R.tick (y)); }
                        x *= e; y *= e;
                    }
                    else if (l.fxTailMs <= 0.f) continue;
                    x = l.fx.process (x); y = l.fxR.process (y); l.fx.stereo (x, y);   // the lane's FX RACK (after its envelope: a reverb rings on) + its STEREO slot
                    l.level += (l.levelTarget - l.level) * 0.002f;
                    x *= l.level * vel; y *= l.level * vel;
                    if (! std::isfinite (x) || ! std::isfinite (y)) continue;
                    bl[i] = x; br[i] = y;
                }
            }
            t += (double) n / fs;
            if (! anyPlaying && t > 0.05) active = false;
        }
        // (between render and mix) the engine runs the pages' modules (DIST / FILTER / EQ / DYN at LANE k) on these
        bool laneIsLive (int k) const { return laneLive[(size_t) k]; }
        float* laneL (int k) { return laneBuf[(size_t) k][0].data(); }
        float* laneR (int k) { return laneBuf[(size_t) k][1].data(); }
        // 2) the LANE MIXER: PAN -> DIRECT, or -> GROUP 1-4 (the shared drive) -> the mix; MUTE / SOLO
        void mix (const ParamFrame& f, float* L, float* R, int n)
        {
            for (auto& g : grp) std::fill (g.begin(), g.begin() + n, 0.f);
            for (auto& g : grpR) std::fill (g.begin(), g.begin() + n, 0.f);
            if (postUsed) { std::fill (postBuf[0].begin(), postBuf[0].begin() + n, 0.f); std::fill (postBuf[1].begin(), postBuf[1].begin() + n, 0.f); postUsed = false; }
            for (int k = 0; k < numSlots; ++k)
            {
                if (! laneLive[(size_t) k] || laneSilent[(size_t) k]) continue;
                const int g = f.idx (slotParam (k, FGroup));
                const float pan = f[slotParam (k, FPan)];
                const float gL = std::sqrt (0.5f * (1.f - pan)) * 1.41421356f, gR = std::sqrt (0.5f * (1.f + pan)) * 1.41421356f;
                const float* bl = laneBuf[(size_t) k][0].data(); const float* br = laneBuf[(size_t) k][1].data();
                if (g >= 1 && g <= numGroups)
                {
                    float* gl = grp[(size_t) g - 1].data(); float* gr = grpR[(size_t) g - 1].data();
                    for (int i = 0; i < n; ++i) { gl[i] += bl[i]; gr[i] += br[i]; }
                }
                else if (ext[(size_t) k].post && isClassic (f.idx (slotParam (k, FType))))
                {
                    float* pl = postBuf[0].data(); float* pr = postBuf[1].data(); postUsed = true;
                    for (int i = 0; i < n; ++i) { pl[i] += bl[i] * gL; pr[i] += br[i] * gR; }
                }
                else for (int i = 0; i < n; ++i) { L[i] += bl[i] * gL; R[i] += br[i] * gR; }
            }
            for (int gi = 0; gi < numGroups; ++gi) { mixGroup (gi, f, grp[(size_t) gi], gstate[(size_t) gi], L, n); mixGroup (gi, f, grpR[(size_t) gi], gstateR[(size_t) gi], R, n); }
        }

    private:
        struct GroupState { bq::Biquad lp1, lp2, dc; };
        struct Ext { const float* l = nullptr; const float* r = nullptr; bool post = false; };
        std::array<Ext, numSlots> ext {};
        std::array<std::vector<float>, 2> postBuf; bool postUsed = false;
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
            revbass::Settings rbS; revbass::Unit rb;
            NoiseSettings nzS; NoiseGen noise;
            OscSettings loS; OscLane osc;
            float drive = 1.f, level = 0.f, levelTarget = 1.f;
            bool lowOn = false, highOn = false;
            bq::Biquad hp1, hp2, lp1, lp2;
            float envLast = 0.f, relFrom = -1.f;
            FxRack fx, fxR; float fxTailMs = 0.f;
            int ampSeg = 0, pitchSeg = 0;
            bq::Biquad hp1R, hp2R, lp1R, lp2R;
            raw::Settings rwS; raw::Unit rw;
            exper::Settings exS; exper::Unit ex;
            zaag::Settings zgS; zaag::Unit zg;
            pvctail::Settings ptS; pvctail::Unit pt;
            zaagpunch::Settings zpS; zaagpunch::Unit zp;
            rawpunch::Settings rpS; rawpunch::Unit rp;
            front::SubPunchSettings spS; front::SubPunchUnit sp;
            front::CrackSettings crS; front::CrackUnit cr;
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
                if (const int tgt = sd.qOv[(size_t) q] >= 0 ? sd.qOv[(size_t) q] : quickTarget (type, q); tgt >= 0) l.work[tgt] = quickToValue (tgt, f[slotParam (k, FQ1 + q)]);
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
                case fge::lanes::RawTail:  cookRawFrame (w, l.rwS, lenMs); l.rwS.on = true; break;
                case fge::lanes::ExpTail:  cookExpFrame (w, l.exS, lenMs); l.exS.on = true; break;
                case fge::lanes::ZaagTail: cookZaagFrame (w, l.zgS); l.zgS.on = true; l.zgS.lengthMs = lenMs; break;
                case fge::lanes::PvcTail:                                          // (a lane has no KICK BODY bus: that source = the SINE on the note;
                    cookPvcTailFrame (w, l.ptS, 150.f); l.ptS.on = true;            //  the lane's START / LENGTH = the tail's own timing)
                    if (l.ptS.source == 0) l.ptS.source = 1;
                    l.ptS.delayMs = 20.f; l.ptS.lengthMs = lenMs;
                    break;
                case fge::lanes::ZaagPunch: cookZaagPunchFrame (w, l.zpS); l.zpS.on = true; break;
                case fge::lanes::RawPunch: cookRawPunchFrame (w, l.rpS); l.rpS.on = true; l.rpS.kickMs = lenMs; break;
                case fge::lanes::Crunch:   cookRawPunchFrame (w, l.rpS); l.rpS.on = true; l.rpS.kickMs = lenMs; l.rpS.crunchOn = true; break;   // (only its crunch is heard)
                case fge::lanes::SubPunch:
                {
                    auto& sp = l.spS; sp.on = true; sp.gain = 1.f; sp.startHz = w[P::spkStart]; sp.endHz = w[P::spkEnd]; sp.delayMs = 0.f;
                    sp.lengthMs = w[P::spkLength]; sp.drive = w[P::spkDrive]; sp.tone = w[P::spkTone];
                    break;
                }
                case fge::lanes::Crack: cookCrackFrame (w, l.crS); l.crS.on = true; l.crS.gain = 1.f; l.crS.punchAmt = 1.f; l.crS.listen = 0; break;
                case fge::lanes::Sine:  l.snS = { w.idx (P::lsWave), w[P::lsStart], w[P::lsTime], w[P::lsCurve], w[P::lsHarm], w[P::lsPhase] / 360.f }; break;
                case fge::lanes::Noise: l.nzS = { w.idx (P::lzType), w[P::lzTone], w[P::lzWidth], w[P::lzGrain] }; break;
                case fge::lanes::ReverseBass:
                {
                    auto& s = l.rbS;
                    static const float beats[4] { 0.25f, 0.5f, 1.f, 2.f };
                    const int li = w.idx (P::rbLength);
                    s.lenMs = li >= 0 && li < 4 ? beatMs * beats[li] : f[slotParam (k, FLength)];
                    s.delay = w[P::rbDelay]; s.swell = w[P::rbSwell]; s.curve = w[P::rbCurve]; s.sustain = w[P::rbSustain]; s.decay = w[P::rbDecay]; s.gap = w[P::rbGap];
                    s.pitchMode = w.idx (P::rbPitchMode); s.pitchSt = w[P::rbPitchAmt]; s.pitchMs = w[P::rbPitchTime]; s.tuneSt = w[P::rbTune];
                    s.wave = w[P::rbWave]; s.warpMode = w.idx (P::rbWarpMode); s.warp = w[P::rbWarp];
                    static const int nv[4] { 1, 3, 5, 7 };
                    s.voices = nv[std::clamp (w.idx (P::rbVoices), 0, 3)]; s.detuneCt = w[P::rbDetune]; s.width = w[P::rbWidth];
                    s.driveDb = w[P::rbDrive]; s.asym = w[P::rbAsym]; s.clip = w[P::rbClip]; s.biteDb = w[P::rbBite]; s.biteHz = w[P::rbBiteHz]; s.highCut = w[P::rbHighCut];
                    s.subDb = w[P::rbSub]; s.subCut = w[P::rbSubCut];
                    s.bDb = w[P::rbBLevel]; s.bWave = w.idx (P::rbBWave); s.bSt = w[P::rbBOct]; s.bDriveDb = w[P::rbBDrive]; s.bTone = w[P::rbBTone]; s.bFollow = w[P::rbBFollow];
                    l.rb.cook (s);
                    break;
                }
                case fge::lanes::Osc:
                {
                    auto& s = l.loS;
                    static const int nv[4] { 1, 3, 5, 7 };
                    s.wave = w[P::loWave]; s.pw = w[P::loPw]; s.warp = w[P::loWarp]; s.phase01 = w[P::loPhase] / 360.f;
                    s.startSt = w[P::loStart]; s.timeMs = w[P::loTime]; s.curve = w[P::loCurve]; s.holdMs = w[P::loHold]; s.endSt = w[P::loEnd];
                    s.fm = w[P::loFm]; s.fmRatio = w[P::loFmRatio]; s.fmDecayMs = w[P::loFmDecay];
                    s.noise = w[P::loNoise]; s.noiseHz = w[P::loNoiseHz]; s.noiseDecayMs = w[P::loNoiseDecay];
                    s.voices = nv[std::clamp (w.idx (P::loVoices), 0, 3)]; s.detuneCt = w[P::loDetune]; s.width = w[P::loWidth];
                    s.subDb = w[P::loSub]; s.driveDb = w[P::loDrive];
                    break;
                }
                default: if (! isClassic (type)) return false; break;      // (CLASSIC: the source comes from the engine, setExternal)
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
                l.fx.cook (fx); l.fxR.cook (fx);
            }
            // the lane's own chain
            const bool cls = isClassic (type);                                                 // (a CLASSIC lane: its inner engine already plays the macros)
            const float dDb = f[slotParam (k, FDrive)] + (cls ? 0.f : 18.f * f[P::macro_grit]);  // MACRO GRIT: every lane's drive
            l.drive = std::pow (10.f, dDb / 20.f);
            const float lc = f[slotParam (k, FLowCut)], hc = f[slotParam (k, FHighCut)];
            l.lowOn = lc > 10.5f; l.highOn = hc < 19900.f;
            if (l.lowOn) { l.hp1.hp (fs, lc, 0.5412); l.hp2.hp (fs, lc, 1.3066); l.hp1R.hp (fs, lc, 0.5412); l.hp2R.hp (fs, lc, 1.3066); }
            if (l.highOn) { const double h = std::min ((double) hc, fs * 0.45); l.lp1.lp (fs, h, 0.5412); l.lp2.lp (fs, h, 1.3066); l.lp1R.lp (fs, h, 0.5412); l.lp2R.lp (fs, h, 1.3066); }
            const float lv = f[slotParam (k, FLevel)];
            static const int roleMacro[5] { P::macro_impact, P::macro_body, P::macro_tail, P::macro_weight, P::macro_scream };   // MACROS: each role's level (+6 dB)
            const int role = cls ? -1 : roleOf (type);
            const float boost = role >= 0 ? 6.f * f[roleMacro[role]] : 0.f;
            l.levelTarget = lv <= -59.9f ? 0.f : std::pow (10.f, (lv + boost) / 20.f);
            if (l.restart) l.level = l.levelTarget;
            return true;
        }
        static const ParamFrame& defaultsFrame() { static const ParamFrame d = ParamFrame::defaults(); return d; }

        void restartUnits (Lane& l)
        {
            l.fx.reset(); l.fxR.reset();
            l.rw.reset(); l.zg.reset(); l.pt.reset(); l.zp.reset(); l.rp.reset(); l.sp.reset(); l.cr.reset();
            l.ex.resetFor (l.exS); l.ex.seedFor (noteNum, l.exS.fixedSeed, hits);
            for (auto* b : { &l.hp1R, &l.hp2R, &l.lp1R, &l.lp2R }) b->clear();
            l.rb.reset();
            l.hc.reset(); l.tok.reset(); l.clk.reset(); l.cp.reset(); l.sine.reset (l.snS); l.noise.reset(); l.osc.reset (l.loS);
            for (auto* b : { &l.hp1, &l.hp2, &l.lp1, &l.lp2 }) b->clear();
            l.envLast = 0.f; l.relFrom = -1.f; l.level = l.levelTarget;
        }

        // a DRAWN AMP envelope over the lane's LENGTH (then the RELEASE from where it is)
        static float drawnEnv (Lane& l, const env::Shape& sh, float ms, float lenMs, float relMs)
        {
            if (ms < lenMs) { const float e = std::clamp (sh.eval (ms / std::max (1.f, lenMs), l.ampSeg), 0.f, 1.f); l.envLast = e; l.relFrom = -1.f; return e; }
            if (l.relFrom < 0.f) l.relFrom = l.envLast;
            const float e = l.relFrom * std::exp (-(ms - lenMs) * 4.6f / relMs);
            return e < 1.0e-4f ? 0.f : e;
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

        void render (Lane& l, float ms, float hz, float& x, float& y)
        {
            switch (l.type)
            {
                case fge::lanes::Hardcore:     x = y = l.hc.process (l.hcS, ms, hz); break;
                case fge::lanes::Tok:          x = y = l.tok.process (l.tkS, ms, hz); break;
                case fge::lanes::Click:        x = y = l.clk.process (l.ckS, ms); break;
                case fge::lanes::ClassicPunch: x = y = l.cp.process (l.cpS, ms, hz); break;
                case fge::lanes::Sine:         x = y = l.sine.process (l.snS, ms, hz); break;
                case fge::lanes::Noise:        x = y = l.noise.process (l.nzS); break;
                case fge::lanes::RawTail:      l.rw.process (l.rwS, ms, hz, x, y); break;
                case fge::lanes::ExpTail:      l.ex.process (l.exS, ms, hz, x, y); break;
                case fge::lanes::ZaagTail:     l.zg.process (l.zgS, ms, hz, x, y); break;
                case fge::lanes::PvcTail:      l.pt.process (l.ptS, 0.f, ms, hz, x, y); break;
                case fge::lanes::ZaagPunch:    l.zp.process (l.zpS, ms, hz, x, y); break;
                case fge::lanes::RawPunch:     x = y = l.rp.process (l.rpS, ms, hz) + l.rp.lastCrunch(); break;
                case fge::lanes::Crunch:       (void) l.rp.process (l.rpS, ms, hz); x = y = l.rp.lastCrunch(); break;
                case fge::lanes::SubPunch:     x = y = l.sp.process (l.spS, ms); break;
                case fge::lanes::ReverseBass:  l.rb.process (l.rbS, ms, hz, x, y); break;
                case fge::lanes::Osc:          l.osc.process (l.loS, ms, hz, x, y); break;
                case fge::lanes::Crack:        x = y = l.cr.process (l.crS, ms, 0.f, hz * 8.f, 0.f, hz); break;
                default:                       x = y = 0.f;
            }
        }

        // a GROUP: the summed lanes through ONE drive (SOFT / HARD / TUBE / FOLD + ASYMMETRY) -> TONE (low-pass) -> LEVEL -> the mix
        void mixGroup (int gi, const ParamFrame& f, std::vector<float>& b, GroupState& gs, float* out1, int n)
        {
            bool any = false;
            for (int i = 0; i < n && ! any; ++i) any = b[(size_t) i] != 0.f;
            if (! any) return;
            const float g = std::pow (10.f, f[groupParam (gi, 0)] / 20.f), asym = f[groupParam (gi, 2)];
            const int shape = f.idx (groupParam (gi, 1));
            const float tone = f[groupParam (gi, 3)], lv = f[groupParam (gi, 4)];
            const float out = lv <= -59.9f ? 0.f : std::pow (10.f, lv / 20.f);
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
                out1[i] += x;
            }
        }

        double fs = 48000.0, t = 0.0;
        float note = 55.f, vel = 1.f, beatMs = 400.f;
        bool active = false;
        const Data* data = nullptr;
        std::array<std::unique_ptr<Lane>, numSlots> lane {};
        std::array<std::vector<float>, numGroups> grp {};
        std::array<GroupState, numGroups> gstate {}, gstateR {};
        std::array<std::vector<float>, numGroups> grpR {};
        int noteNum = 33; uint32_t hits = 0; float relAtMs = -1.f, noteEndMs = -1.f; int nNow = 0;
        std::array<std::array<std::vector<float>, 2>, numSlots> laneBuf {};
        std::array<bool, numSlots> laneLive {}, laneSilent {};
    };
}
