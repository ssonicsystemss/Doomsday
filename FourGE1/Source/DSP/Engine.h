#pragma once
// =====================================================================
//  4GE v1.0 - CORE ENGINE (spec V2 17): MIDI hits -> 32 LANES -> LANE MIXER -> master. Real-time safe (no allocation after prepare).
//  Rendered at 4x (the distortion chain of stage 4 needs it), down-sampled at the end (its latency is reported to the host).
//  One kick at a time: a new note CHOKES the old one with a 3 ms fade (never a click). Time is counted in samples (the sound never
//  depends on the block size). Per lane: timing window (Lanes/LaneTiming.h) -> source -> PITCH (start -> end, curve, range,
//  FOLLOW MIDI / CONSTANT KEY) -> AMP AHDSR on the lane's own time -> PROCESSING CHAIN (stage 4, DSP/Proc/Chain.h) -> polarity ->
//  volume x velocity -> pan. Sum -> KICK PROCESSING -> MASTER OUT -> safety clip.
// =====================================================================
#include "../Core/Params.h"
#include "../Lanes/LaneTiming.h"
#include "Sources/Sources.h"
#include "Proc/Chain.h"
#include "Proc/Space.h"
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <memory>
#include <vector>

namespace g4::dsp
{
    // PITCH ENGINE (spec V2 6.2): the pitch time (FREE / LANE LENGTH / BPM grid) and the semitones at a lane time - the GUI draws the same
    inline float lanePitchTime (const Frame& f, int k, const timing::Window& w, float beatMs)
    {
        using namespace lane;
        const int sy = f.idx (src (k, PSync));
        if (sy == 1) return w.openEnd ? std::max (1.f, f[param (k, PTime)]) : std::max (1.f, w.endMs - w.startMs);
        if (sy >= 2) return timing::gridMs (sy - 2, beatMs);
        return std::max (1.f, f[param (k, PTime)]);
    }
    inline float laneSemis (const Frame& f, int k, float ms, float pitchTime)
    {
        using namespace lane;
        const float pS = f[param (k, PStart)], pE = f[param (k, PEnd)], pR = f[param (k, PRange)];
        ms = std::max (0.f, ms - f[lx (k, PHold)]);                                         // PITCH HOLD: the start pitch stays, then the drop
        const float span = pR * (pS - pE);
        if (span == 0.f || ms >= pitchTime) return pE;
        if (ms <= 0.f) return pE + span;
        return pE + span * pitchShape (f.idx (src (k, PShape)), ms / pitchTime, f[param (k, PCurve)]);
    }
    inline float midiHz (float note) { return 440.f * std::exp2 ((note - 69.f) / 12.f); }

    class Engine
    {
    public:
        static constexpr int osFactorLog2 = 2;           // 4x
        void prepare (double sampleRate, int maxBlock)
        {
            hostFs = sampleRate; fs = sampleRate * (1 << osFactorLog2);
            os = std::make_unique<juce::dsp::Oversampling<float>> (2, osFactorLog2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false);
            os->initProcessing ((size_t) maxBlock);
            for (auto& v : voices) v = Voice {};
            kickState.reset(); postSendAlign = {};
            gain.reset (fs, 0.02); gainFresh = true;
            // SPACE: the room, the stereo stage, one width decorrelator per lane, the send bus (made here: nothing allocated while playing)
            reverb.prepare (fs); stereo.reset(); spaceWasOn = false;
            for (auto& d : decor) d.prepare (fs);
            sendBuf.assign ((size_t) std::max (1, maxBlock) * (1u << osFactorLog2) + 64, 0.f);
        }
        int latency() const { return os != nullptr ? (int) std::lround (os->getLatencyInSamples()) + 2 * dist::alignedLatency / (1 << osFactorLog2) : 0; }
        void setTempo (double bpm) { beatMs = (float) (60000.0 / std::clamp (bpm, 20.0, 999.0)); }

        void noteOn (int note, float velocity01)
        {
            for (auto& v : voices) if (v.active && ! v.fading) { v.fading = true; v.fadeLeft = fadeLen(); }
            auto& v = freeVoice();
            v = Voice {}; v.active = true; v.note = note; v.vel = velocity01;
            for (auto& l : v.lane) l.restart = true;
        }
        void noteOff (int note)
        {
            for (auto& v : voices)
                if (v.active && ! v.fading && v.note == note && v.noteOffMs < 0.f) v.noteOffMs = (float) (v.n * 1000.0 / fs);
        }
        void allOff() { for (auto& v : voices) v.active = false; }
        // the lanes' samples (set before process(): the processor from its SampleBank, the preview from its copies)
        std::array<const SampleData*, lane::numSlots> samples {};
        const dist::CurveSet* curves = nullptr;                             // the drawn CUSTOM distortion curves (set before process())

        // adds nothing: writes the kick into out (2 channels, n host samples)
        void process (const Frame& f, juce::AudioBuffer<float>& out, int start, int n)
        {
            juce::dsp::AudioBlock<float> hostBlock (out.getArrayOfWritePointers(), 2, (size_t) start, (size_t) n);
            hostBlock.clear();
            auto up = os->processSamplesUp (hostBlock);                     // (a block of zeros at 4x: its size and memory)
            const int N = (int) up.getNumSamples();
            float* L = up.getChannelPointer (0); float* R = up.getChannelPointer (1);
            std::fill (L, L + N, 0.f); std::fill (R, R + N, 0.f);
            float* S = sendBuf.size() >= (size_t) N ? sendBuf.data() : nullptr;
            if (S != nullptr) std::fill (S, S + N, 0.f);
            bool anySolo = false;
            for (int k = 0; k < lane::numSlots; ++k)
                if (f.idx (lane::param (k, lane::FKind)) == lane::Audio
                    && f.on (lane::param (k, lane::Enable)) && ! f.on (lane::param (k, lane::Mute))
                    && f.on (lane::param (k, lane::Solo))) anySolo = true;
            // Cook a lane only when an audible voice needs it, once for both voices
            // in a choke transition. Muted/disabled/expired lanes do no FX cooking.
            std::array<bool, lane::numSlots> cooked {};
            for (auto& v : voices) if (v.active) renderVoice (f, v, L, R, S, N, anySolo, cooked);
            const auto sc = space::cook (f, fs);
            if (sc.on && ! spaceWasOn) { reverb.reset(); stereo.reset(); }                 // (no old tail when SPACE comes back on)
            spaceWasOn = sc.on;
            if (sc.on && sc.pre && S != nullptr) reverb.process (sc, S, L, R, N);
            proc::runKick (proc::cookKick (f, fs, curves, &shapeCache[(size_t) (g4::dist::kickModule * dist::numStages)],
                                           &distCookCache[(size_t) g4::dist::kickModule]), kickState, L, R, N);
            // The POST send bypasses KICK PROCESSING, so match its fixed latency too.
            if (S != nullptr)
            {
                for (int i = 0; i < N; ++i) S[i] = postSendAlign.fixed (S[i]);
                if (sc.on && ! sc.pre) reverb.process (sc, S, L, R, N);
            }
            if (sc.on) stereo.process (sc, L, R, N);
            const float gt = f[P::masterGain] <= -59.9f ? 0.f : juce::Decibels::decibelsToGain (f[P::masterGain]);
            if (gainFresh) { gain.setCurrentAndTargetValue (gt); gainFresh = false; } else gain.setTargetValue (gt);   // (no fade-in after prepare)
            for (int i = 0; i < N; ++i) { const float g = gain.getNextValue(); L[i] *= g; R[i] *= g; }
            if (f.on (P::masterClip))
                for (int i = 0; i < N; ++i) { L[i] = safety (L[i]); R[i] = safety (R[i]); }
            os->processSamplesDown (hostBlock);
            if (f.on (P::masterClip))                                      // (again after the down-sampling: a hard-driven kick overshoots there, +4 dB seen)
                for (int c = 0; c < 2; ++c) { float* x = out.getWritePointer (c, start); for (int i = 0; i < n; ++i) x[i] = safety (x[i]); }
        }

    private:
        struct LaneState { bool restart = true; SourceState src; proc::LaneChainState ch; float envLast = 0.f, relFrom = -1.f; float glLast = 0.f, grLast = 0.f; bool gainSet = false; int drain = 0; };
        struct Voice
        {
            bool active = false, fading = false; int note = 33; float vel = 1.f; int64_t n = 0; float noteOffMs = -1.f; int fadeLeft = 0;
            std::array<LaneState, lane::numSlots> lane {};
        };
        int fadeLen() const { return std::max (1, (int) (fs * 0.003)); }
        Voice& freeVoice() { for (auto& v : voices) if (! v.active) return v; return voices[0].fading ? voices[0] : voices[1]; }
        static float safety (float x) { const float a = std::abs (x); return a < 0.9f ? x : std::copysign (0.9f + 0.1f * std::tanh ((a - 0.9f) / 0.1f), x); }

        // AHDSR on the lane's time: ATTACK -> HOLD -> DECAY to SUSTAIN -> held to the END -> RELEASE (from where it is)
        static float env (LaneState& s, float ms, float endMs, float a, float h, float d, float su, float r)
        {
            if (ms < endMs)
            {
                float e;
                if (ms < a) e = ms / std::max (0.001f, a);
                else if (ms < a + h) e = 1.f;
                else e = su + (1.f - su) * std::exp (-(ms - a - h) * 4.6f / std::max (1.f, d));
                s.envLast = e; s.relFrom = -1.f;
                return e;
            }
            if (s.relFrom < 0.f) s.relFrom = s.envLast;
            const float e = s.relFrom * std::exp (-(ms - endMs) * 4.6f / std::max (1.f, r));
            return e < 1.0e-5f ? 0.f : e;
        }

        void renderVoice (const Frame& f, Voice& v, float* L, float* R, float* S, int N, bool anySolo, std::array<bool, lane::numSlots>& cooked)
        {
            using namespace lane;
            const float velGain = 1.f - f[P::velocity] * (1.f - v.vel);
            const double msPerSample = 1000.0 / fs;
            bool anyLeft = false;
            for (int k = 0; k < numSlots; ++k)
            {
                if (f.idx (param (k, FKind)) != Audio) continue;
                auto& s = v.lane[(size_t) k];
                const auto w = timing::window (f, k, beatMs, v.noteOffMs);
                const float relMs = std::max (1.f, f[param (k, Release)]);
                const float nowMs = (float) (v.n * msPerSample);
                if (! w.openEnd && nowMs > w.endMs + relMs * 5.f) continue;               // this lane is over
                anyLeft = true;
                if (! f.on (param (k, Enable)) || f.on (param (k, Mute)) || (anySolo && ! f.on (param (k, Solo)))) continue;
                const float lvl = f[param (k, Level)];
                const float g = (lvl <= -59.9f ? 0.f : juce::Decibels::decibelsToGain (lvl)) * velGain * (f.on (param (k, Polarity)) ? -1.f : 1.f);
                const float pan = f[param (k, Pan)];
                const float gl = g * std::cos ((pan + 1.f) * 0.25f * juce::MathConstants<float>::pi) * 1.41421356f;
                const float gr = g * std::sin ((pan + 1.f) * 0.25f * juce::MathConstants<float>::pi) * 1.41421356f;
                const float base = f.idx (param (k, PMode)) == 1 ? midiHz ((float) (f.idx (param (k, Key)) + noteBase)) : midiHz ((float) v.note);
                const float tuneSt = f[src (k, Tune)] + f[src (k, Fine)] * 0.01f;
                const double shiftRatio = std::exp2 (tuneSt / 12.0);
                const float pT = lanePitchTime (f, k, w, beatMs);
                const float a = f[param (k, Attack)], h = f[param (k, Hold)], d = f[param (k, Decay)], su = f[param (k, Sustain)];
                const auto sp = SrcParams::from (f, k);
                const auto* smp = samples[(size_t) k];
                if (! cooked[(size_t) k])
                {
                    cooks[(size_t) k] = proc::cookLane (f, k, fs, curves, &shapeCache[(size_t) (k * dist::numStages)], &distCookCache[(size_t) k]);
                    cooked[(size_t) k] = true;
                }
                const auto& ck = cooks[(size_t) k];
                const float width = std::clamp (f[lane::sp (k, lane::Width)], 0.f, 1.f), sendG = g * std::clamp (f[lane::sp (k, lane::Send)], 0.f, 1.f);
                auto& dec = decor[(size_t) k];
                // VOLUME / PAN glide over this call (a macro / LFO moves them every 32 samples: no steps = no zipper); a new hit starts at its value
                const bool freshGain = s.restart || ! s.gainSet;
                const float gl0 = freshGain ? gl : s.glLast, gr0 = freshGain ? gr : s.grLast;
                const float dgl = (gl - gl0) / (float) N, dgr = (gr - gr0) / (float) N;
                s.glLast = gl; s.grLast = gr; s.gainSet = true;
                // Repeated pitch values (flat pitch and the tail of a drop) need
                // only one exp2 per frame. Use the identical frequency formula.
                float lastSt = 0.f; double hz = 5.0; bool pitchFresh = true;
                for (int i = 0; i < N; ++i)
                {
                    const float ms = (float) ((double) (v.n + i) * msPerSample) - w.startMs;
                    if (ms < 0.f) continue;
                    if (s.restart) { s.restart = false; s.src.reset (sp.phase, 0x9e3779b9u + 7919u * (uint32_t) k); s.ch.reset(); s.envLast = 0.f; s.relFrom = -1.f; }
                    const float e = env (s, ms, w.endMs - w.startMs, a, h, d, su, relMs);
                    float x = 0.f;
                    if (e <= 0.f && ms > w.endMs - w.startMs)
                    {
                        if (s.drain <= 0) continue;
                        --s.drain; // flush alignment and resampling filters after the envelope closes
                    }
                    else
                    {
                        const float st = laneSemis (f, k, ms, pT) + tuneSt;
                        if (pitchFresh || st != lastSt)
                        {
                            hz = std::clamp ((double) base * std::exp2 (st / 12.0), 5.0, fs * 0.45);
                            lastSt = st; pitchFresh = false;
                        }
                        x = tick (sp, s.src, hz, shiftRatio, fs, ms, smp) * e;
                        s.drain = 2 * dist::alignedLatency;
                    }
                    x = proc::runLane (ck, s.ch, x);
                    float fade = 1.f;
                    if (v.fading) fade = std::max (0, v.fadeLeft - i) / (float) fadeLen();
                    const float side = width > 0.0005f ? dec.run (x) * width : 0.f;      // LANE WIDTH (mono-safe: L + R = the lane)
                    L[i] += (x + side) * (gl0 + dgl * (float) (i + 1)) * fade; R[i] += (x - side) * (gr0 + dgr * (float) (i + 1)) * fade;
                    if (S != nullptr) S[i] += x * sendG * fade;                          // the REVERB SEND (SPACE)
                }
            }
            v.n += N;
            if (v.fading) { v.fadeLeft -= N; if (v.fadeLeft <= 0) v.active = false; }
            if (! anyLeft) v.active = false;
        }

        double hostFs = 48000.0, fs = 192000.0;
        float beatMs = 400.f;
        std::unique_ptr<juce::dsp::Oversampling<float>> os;
        std::array<Voice, 2> voices {};
        juce::SmoothedValue<float> gain; bool gainFresh = true;
        std::array<proc::LaneCook, lane::numSlots> cooks {};
        std::array<dist::ModuleCookCache, g4::dist::numModules> distCookCache {};
        proc::KickState kickState;
        dist::Alignment postSendAlign;
        space::Reverb reverb; space::Stereo stereo; bool spaceWasOn = false;
        std::array<space::Decor, lane::numSlots> decor;
        std::vector<float> sendBuf;
        std::array<dist::ShapeCache, g4::dist::numModules * g4::dist::numStages> shapeCache {};     // (the DISTORTION curves as tables, per module + stage)
    };
}
