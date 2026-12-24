#pragma once
// 4GE: editable factory starting patches, not separate synthesis engines.
// Factory choices never change parameter IDs or require external samples.
#include "Patch.h"
#include "Macros.h"

namespace g4::factory
{
    enum class Style { NewKick, Raw2016, Euphoric2012 };
    inline constexpr std::array<Style, 3> styles { Style::NewKick, Style::Raw2016, Style::Euphoric2012 };

    inline const char* name (Style style)
    {
        switch (style)
        {
            case Style::Raw2016: return "RAW 2016";
            case Style::Euphoric2012: return "EUPHORIC 2012";
            default: return "NEW KICK";
        }
    }

    // A starting patch must not inherit EQ, distortion, saturation, reverb,
    // clipper, master or morph settings from the previous patch. Local BPM
    // and the keyboard offset remain the owner's settings.
    inline void resetGlobals (patch::APVTS& s, juce::UndoManager* um)
    {
        auto reset = [&] (int id) { patch::setParam (s, id, def (id).def, um); };
        auto range = [&] (int first, int last) { for (int id = first; id <= last; ++id) reset (id); };
        reset (P::masterGain); reset (P::masterClip); reset (P::velocity);
        range (P::kpEqOn, P::kpClCeil);
        range (P::kdOs, P::kdS3PostRes);
        range (P::ksType, P::spMono);
        range (P::vsMorphOn, P::vsMorph);
    }

    struct Edit
    {
        patch::APVTS& s;
        juce::UndoManager* um;
        void global (int id, float v) { patch::setParam (s, id, v, um); }
        void lane (int k, int field, float v) { global (g4::lane::param (k, field), v); }
        void source (int k, int field, float v) { global (g4::lane::src (k, field), v); }
        void fx (int k, int field, float v) { global (g4::lane::proc (k, field), v); }
        void dist (int k, int field, float v) { global (g4::dist::param (k, field), v); }
        void stage (int k, int i, int field, float v) { global (g4::dist::stage (k, i, field), v); }
        void enableDist (int k, int os)
        {
            fx (k, g4::lane::D1On, 1.f);
            dist (k, g4::dist::Os, (float) os);
        }
        void stageDrive (int k, int i, int type, float drive, float out, float mix = 1.f)
        {
            stage (k, i, g4::dist::SOn, 1.f);
            stage (k, i, g4::dist::SType, (float) type);
            stage (k, i, g4::dist::SDrive, drive);
            stage (k, i, g4::dist::SOut, out);
            stage (k, i, g4::dist::SMix, mix);
        }
        void macro (int m, int target, float min, float max)
        {
            auto a = macros::add (s, m, target, um);
            if (a.isValid()) { a.setProperty ("min", min, um); a.setProperty ("max", max, um); }
        }
        void env (int k, float attack, float decay, float sustain, float release)
        {
            lane (k, g4::lane::Attack, attack); lane (k, g4::lane::Decay, decay);
            lane (k, g4::lane::Sustain, sustain); lane (k, g4::lane::Release, release);
        }
        void pitch (int k, float start, float end, float time)
        {
            lane (k, g4::lane::PStart, start); lane (k, g4::lane::PEnd, end); lane (k, g4::lane::PTime, time);
        }
    };

    // The RAW crack is a tonal, pitched layer with its own serial distortion.
    // AIR is a separate, deliberately quiet noise layer: never confuse hiss
    // with the harmonic crunch. The optional LINK to PUNCH is a normal LANE SYNC.
    inline void raw2016 (Edit& e, const std::vector<int>& rows)
    {
        using namespace g4::lane;
        using namespace g4::dist;
        const int tok = rows[0], punch = rows[1], tail = rows[2], sub = rows[3], crack = rows[4];

        e.lane (tok, Length, 12.f); e.lane (tok, Level, -19.f);
        e.env (tok, 0.1f, 6.f, 0.f, 4.f);
        e.pitch (tok, 84.f, 48.f, 3.5f);

        e.lane (punch, Length, 76.f); e.lane (punch, Level, -8.f);
        e.env (punch, 0.15f, 46.f, 0.04f, 10.f);
        e.pitch (punch, 62.f, 8.f, 32.f);
        e.enableDist (punch, Os4);
        e.stageDrive (punch, 0, Soft, 8.f, -5.f, 0.7f);

        e.lane (tail, Start, 22.f); e.lane (tail, Length, 395.f); e.lane (tail, Level, -12.f);
        e.env (tail, 5.f, 285.f, 0.52f, 40.f);
        e.pitch (tail, 24.f, 0.f, 60.f);
        e.fx (tail, PeqOn, 1.f); e.fx (tail, PeqLow, -7.f);
        e.enableDist (tail, Os4);
        e.stageDrive (tail, 0, Soft, 15.f, -5.f);
        e.stageDrive (tail, 1, Tube, 8.f, -5.f, 0.75f);
        e.stage (tail, 1, SPostLp, 6500.f);

        // Independent, clean low end; no distortion, no stereo widening/send.
        e.lane (sub, Start, 20.f); e.lane (sub, Length, 430.f); e.lane (sub, Level, -13.f);
        e.env (sub, 8.f, 350.f, 0.78f, 50.f);
        e.fx (sub, D1On, 0.f); e.fx (sub, ClOn, 0.f);
        e.global (sp (sub, Send), 0.f); e.global (sp (sub, Width), 0.f);

        e.lane (crack, Source, (float) Saw);
        e.lane (crack, Level, -18.f); e.lane (crack, Length, 76.f);
        e.lane (crack, Sync, (float) LaneSync); e.lane (crack, SyncLane, (float) punch);
        e.env (crack, 0.1f, 38.f, 0.f, 7.f);
        e.lane (crack, Hold, 1.5f);
        e.pitch (crack, 48.f, 22.f, 30.f);
        e.source (crack, PShape, 4.f); // linear drop; fully editable
        e.fx (crack, PeqOn, 1.f); e.fx (crack, PeqLow, -15.f);
        e.fx (crack, PeqFreq, 1800.f); e.fx (crack, PeqGain, 6.f); e.fx (crack, PeqQ, 1.6f);
        e.enableDist (crack, Os8);
        e.stageDrive (crack, 0, Hard, 18.f, -5.f);
        e.stage (crack, 0, SPreHp, 350.f); e.stage (crack, 0, SPreLp, 7800.f);
        e.stageDrive (crack, 1, Asym, 11.f, -4.f);
        e.stage (crack, 1, SBias, 0.18f); e.stage (crack, 1, SChar, 0.35f);
        e.stage (crack, 1, SPostHp, 500.f); e.stage (crack, 1, SPostLp, 10500.f);
        e.stageDrive (crack, 2, Diode, 7.f, -4.f, 0.75f);
        e.stage (crack, 2, SPostLp, 9500.f);
        e.global (sp (crack, Send), 0.25f);

        const int air = patch::add (e.s, Audio, Noise, "AIR", e.um);
        if (air >= 0)
        {
            patch::setColour (e.s, air, 0xffb69779, e.um);
            e.lane (air, Start, 1.f); e.lane (air, Length, 20.f); e.lane (air, Level, -33.f);
            e.env (air, 0.1f, 11.f, 0.f, 4.f);
            e.source (air, NoiseFreq, 8500.f); e.source (air, NoiseWidth, 0.45f);
            e.enableDist (air, Os4);
            e.stageDrive (air, 0, Hard, 9.f, -6.f);
            e.stage (air, 0, SPostHp, 1900.f);
            e.global (sp (air, Send), 0.15f);
            e.macro (6, g4::lane::param (air, Level), -60.f, -24.f);
        }

        // Useful ranges, not hard-wired behaviour. These are editable macro assignments.
        e.macro (3, g4::dist::stage (crack, 1, SDrive), 0.f, 22.f);
        e.macro (4, proc (crack, PeqGain), -6.f, 12.f);
        e.macro (4, g4::dist::stage (crack, 2, SPostLp), 3000.f, 15000.f);
        e.global (P::kpClOn, 1.f); e.global (P::kpClCeil, -1.f); e.global (P::masterGain, -6.f);
    }

    inline void euphoric2012 (Edit& e, const std::vector<int>& rows)
    {
        using namespace g4::lane;
        using namespace g4::dist;
        const int tok = rows[0], punch = rows[1], tail = rows[2], sub = rows[3], crack = rows[4];
        e.lane (tok, Level, -20.f); e.lane (tok, Length, 14.f);
        e.lane (punch, Level, -5.f); e.lane (punch, Length, 92.f);
        e.env (punch, 0.25f, 66.f, 0.f, 18.f);
        e.pitch (punch, 64.f, 12.f, 34.f);
        e.enableDist (punch, Os4); e.stageDrive (punch, 0, Soft, 6.f, -4.f, 0.55f);
        e.lane (tail, Start, 12.f); e.lane (tail, Length, 465.f); e.lane (tail, Level, -11.f);
        e.env (tail, 3.f, 375.f, 0.7f, 65.f);
        e.pitch (tail, 24.f, 0.f, 95.f);
        e.enableDist (tail, Os4); e.stageDrive (tail, 0, Soft, 11.f, -3.f);
        e.stage (tail, 0, SChar, 0.72f); e.stage (tail, 0, SPostLp, 8500.f);
        e.fx (tail, PeqOn, 1.f); e.fx (tail, PeqLow, -4.f);
        e.lane (sub, Start, 12.f); e.lane (sub, Length, 480.f); e.lane (sub, Level, -15.f);
        e.env (sub, 6.f, 420.f, 0.75f, 70.f);
        e.fx (sub, D1On, 0.f); e.global (sp (sub, Send), 0.f); e.global (sp (sub, Width), 0.f);
        e.lane (crack, Level, -32.f); e.lane (crack, Length, 15.f);
        e.env (crack, 0.1f, 8.f, 0.f, 5.f);
        e.global (P::kpSatOn, 1.f); e.global (P::ksType, 3.f);
        e.global (P::ksDrive, 4.f); e.global (P::ksMix, 0.25f); e.global (P::ksOut, -1.f);
        e.global (P::kpClOn, 1.f); e.global (P::kpClCeil, -1.f); e.global (P::masterGain, -5.f);
    }

    // The caller clears modulation, samples and versions, and opens an undo transaction.
    inline void build (patch::APVTS& s, Style style, juce::UndoManager* um)
    {
        resetGlobals (s, um);
        patch::newKick (s, um);
        const auto rows = patch::ordered (s);
        if (rows.size() < 5) return;
        macros::newKickDefaults (s, rows, um);
        Edit edit { s, um };
        if (style == Style::Raw2016) raw2016 (edit, rows);
        else if (style == Style::Euphoric2012) euphoric2012 (edit, rows);
    }
}
