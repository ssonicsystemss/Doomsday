#pragma once
// =====================================================================
//  4GE v1.0 - CORE ENGINE (spec V2 17): MIDI hits -> 32 LANES -> LANE MIXER -> master. Real-time safe (no allocation after prepare).
//  Rendered at 4x (the distortion chain of stage 4 needs it), down-sampled at the end (its latency is reported to the host).
//  One kick at a time: a new note CHOKES the old one with a 3 ms fade (never a click). Time is counted in samples (the sound never
//  depends on the block size). Per lane: timing window (Lanes/LaneTiming.h) -> source -> PITCH (start -> end, curve, range,
//  FOLLOW MIDI / CONSTANT KEY) -> AMP AHDSR on the lane's own time -> polarity -> volume x velocity -> pan.
// =====================================================================
#include "../Core/Params.h"
#include "../Lanes/LaneTiming.h"
#include "Sources/Sine.h"
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <memory>

namespace g4::dsp
{
    // the pitch fall 1 -> 0 over u = 0..1: CURVE 0 = linear, 0.5 = exponential, 1 = very fast
    inline float pitchFall (float u, float curve)
    {
        u = std::clamp (u, 0.f, 1.f);
        const float k = 0.01f + 9.99f * std::clamp (curve, 0.f, 1.f), e = std::exp (-k);
        return (std::exp (-k * u) - e) / (1.f - e);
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
            gain.reset (fs, 0.02); gainFresh = true;
        }
        int latency() const { return os != nullptr ? (int) std::lround (os->getLatencyInSamples()) : 0; }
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

        // adds nothing: writes the kick into out (2 channels, n host samples)
        void process (const Frame& f, juce::AudioBuffer<float>& out, int start, int n)
        {
            juce::dsp::AudioBlock<float> hostBlock (out.getArrayOfWritePointers(), 2, (size_t) start, (size_t) n);
            hostBlock.clear();
            auto up = os->processSamplesUp (hostBlock);                     // (a block of zeros at 4x: its size and memory)
            const int N = (int) up.getNumSamples();
            float* L = up.getChannelPointer (0); float* R = up.getChannelPointer (1);
            std::fill (L, L + N, 0.f); std::fill (R, R + N, 0.f);
            bool anySolo = false;
            for (int k = 0; k < lane::numSlots; ++k)
                if (f.idx (lane::param (k, lane::FKind)) == lane::Audio && f.on (lane::param (k, lane::Solo))) anySolo = true;
            for (auto& v : voices) if (v.active) renderVoice (f, v, L, R, N, anySolo);
            const float gt = f[P::masterGain] <= -59.9f ? 0.f : juce::Decibels::decibelsToGain (f[P::masterGain]);
            if (gainFresh) { gain.setCurrentAndTargetValue (gt); gainFresh = false; } else gain.setTargetValue (gt);   // (no fade-in after prepare)
            for (int i = 0; i < N; ++i) { const float g = gain.getNextValue(); L[i] *= g; R[i] *= g; }
            if (f.on (P::masterClip))
                for (int i = 0; i < N; ++i) { L[i] = safety (L[i]); R[i] = safety (R[i]); }
            os->processSamplesDown (hostBlock);
        }

    private:
        struct LaneState { bool restart = true; SineSource sine; float envLast = 0.f, relFrom = -1.f; };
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

        void renderVoice (const Frame& f, Voice& v, float* L, float* R, int N, bool anySolo)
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
                const float pS = f[param (k, PStart)], pE = f[param (k, PEnd)], pT = std::max (1.f, f[param (k, PTime)]), pC = f[param (k, PCurve)], pR = f[param (k, PRange)];
                const float a = f[param (k, Attack)], h = f[param (k, Hold)], d = f[param (k, Decay)], su = f[param (k, Sustain)];
                const int src = f.idx (param (k, Source));
                for (int i = 0; i < N; ++i)
                {
                    const float ms = (float) ((double) (v.n + i) * msPerSample) - w.startMs;
                    if (ms < 0.f) continue;
                    if (s.restart) { s.restart = false; s.sine.reset (f[param (k, Phase)] / 360.f); s.envLast = 0.f; s.relFrom = -1.f; }
                    const float e = env (s, ms, w.endMs - w.startMs, a, h, d, su, relMs);
                    if (e <= 0.f && ms > w.endMs - w.startMs) continue;
                    const float st = pE + pR * (pS - pE) * pitchFall (ms / pT, pC);
                    const double hz = std::clamp ((double) base * std::exp2 (st / 12.0), 5.0, fs * 0.45);
                    float x = 0.f;
                    switch (src)
                    {
                        case Sine: x = s.sine.next (hz, fs); break;
                        default:   x = 0.f;                                         // (909 / BD / HYBRID / NOISE / SAMPLE: stage 3)
                    }
                    x *= e;
                    float fade = 1.f;
                    if (v.fading) fade = std::max (0, v.fadeLeft - i) / (float) fadeLen();
                    L[i] += x * gl * fade; R[i] += x * gr * fade;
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
    };
}
