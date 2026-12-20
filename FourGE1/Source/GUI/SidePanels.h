#pragma once
// =====================================================================
//  4GE v1.0 - KICK screen, part 3 (mockup C2): the right column. MACROS (8, build stage 5) and KICK PROCESSING (the chain, build
//  stage 4) are shown greyed with their stage - never as working controls before they work. MASTER: OUT / VEL / BPM knobs, the
//  safety CLIP, live output meters, the spectrum of the hit and its numbers (from the KICK PREVIEW). GUI only.
// =====================================================================
#include "KickViews.h"

namespace g4::ui
{
    class MacroPanel : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        MacroPanel() { setTooltip ("MACROS|PUNCH / BODY / TAIL / GRIT / SCREAM / MOVEMENT / DENSITY / SPACE with assignment - build stage 5"); }
        void paint (juce::Graphics& g) override
        {
            using namespace juce;
            panel (g, getLocalBounds().toFloat());
            title (g, "MACROS", { 14, 12, getWidth() - 28, 14 }, "STAGE 5");
            static const char* n[] { "PUNCH", "BODY", "TAIL", "GRIT", "SCREAM", "MOVE", "DENSITY", "SPACE" };
            const float cw = (getWidth() - 24.f) / 4.f;
            for (int i = 0; i < 8; ++i)
            {
                const float x = 12.f + cw * (i % 4), y = 38.f + (i / 4) * 84.f;
                drawKnob (g, Rectangle<float> (50.f, 50.f).withCentre ({ x + cw * 0.5f, y + 25.f }), 0.f, C::faint, false);
                g.setFont (ba (10.f)); g.setColour (C::faint);
                g.drawText (n[i], Rectangle<float> (x, y + 52.f, cw, 14.f), Justification::centred, false);
            }
        }
    };

    class ProcPanel : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        ProcPanel() { setTooltip ("KICK PROCESSING|PRE EQ > DIST > POST EQ > DIST 2 > ASYM DRIVE > CLIPPER - build stage 4"); }
        void paint (juce::Graphics& g) override
        {
            using namespace juce;
            panel (g, getLocalBounds().toFloat());
            title (g, "KICK PROCESSING", { 14, 12, getWidth() - 28, 14 }, "STAGE 4");
            static const char* n[] { "PRE EQ", "DIST", "POST EQ", "DIST 2", "ASYM", "CLIP" };
            const float tw = (getWidth() - 24.f - 12.f) / 3.f;
            for (int i = 0; i < 6; ++i)
            {
                const Rectangle<float> r (12.f + (i % 3) * (tw + 6.f), 36.f + (i / 3) * 44.f, tw, 38.f);
                g.setColour (Colour (0xff1a1b1e)); g.fillRoundedRectangle (r, 6.f);
                g.setColour (Colour (0xff222428)); g.drawRoundedRectangle (r.reduced (0.5f), 6.f, 1.f);
                g.setColour (Colour (0xff3a3d44)); g.fillEllipse (r.getX() + 9.f, r.getY() + 10.f, 6.f, 6.f);
                g.setFont (mi (8.f)); g.setColour (C::faint);
                g.drawText (n[i], Rectangle<float> (r.getX() + 20.f, r.getY() + 5.f, r.getWidth() - 22.f, 16.f), Justification::centredLeft, false);
                g.setFont (ba (11.f)); g.setColour (C::ghost);
                g.drawText ("OFF", Rectangle<float> (r.getX() + 9.f, r.getY() + 20.f, r.getWidth() - 12.f, 14.f), Justification::centredLeft, false);
            }
        }
    };

    class MasterPanel : public juce::Component, public juce::TooltipClient
    {
    public:
        explicit MasterPanel (View& v) : view (v), out (v.proc, 46), vel (v.proc, 46), bpm (v.proc, 46), clip (v.proc)
        {
            for (auto* c : std::initializer_list<juce::Component*> { &out, &vel, &bpm, &clip }) addAndMakeVisible (c);
            out.set (P::masterGain, "OUT", C::text3, "the output level of the whole kick");
            vel.set (P::velocity, "VEL", C::red, "how much the MIDI velocity changes the volume (0 = every hit full)");
            bpm.set (P::tempoLocal, "BPM", C::text3, "the tempo used when the host sends none (BPM sync, previews)");
            clip.set (P::masterClip, "CLIP", C::red, "a soft safety clip above -1 dB at the very end");
        }
        void resized() override
        {
            out.setBounds (8, 34, 64, 76); vel.setBounds (72, 34, 64, 76); bpm.setBounds (136, 34, 64, 76);
            clip.setBounds (getWidth() - 14 - 52, 40, 52, 22);
        }
        void setMeters (float l, float r) { lvl[0] = l; lvl[1] = r; repaint (meterArea().toNearestInt().expanded (2)); }
        juce::Rectangle<float> meterArea() const { return { 14.f, 118.f, (float) getWidth() - 28.f, 18.f }; }
        juce::Rectangle<float> specArea() const { return { 14.f, 146.f, (float) getWidth() - 28.f, (float) getHeight() - 146.f - 64.f }; }
        juce::String getTooltip() override
        {
            const auto p = getMouseXYRelative().toFloat();
            if (meterArea().contains (p)) return "OUTPUT|the live output level, left / right";
            if (specArea().contains (p)) return "SPECTRUM|the spectrum of one hit of the kick (50 Hz .. 5 kHz marks)";
            if (p.y > getHeight() - 64.f) return "HIT|LUFS = the loudness of one hit, PEAK = its highest sample, LENGTH = until it is 60 dB down";
            return "MASTER|the end of the kick";
        }
        void paint (juce::Graphics& g) override
        {
            using namespace juce;
            panel (g, getLocalBounds().toFloat());
            title (g, "MASTER", { 14, 12, getWidth() - 28, 14 });
            // meters (dB scale -48 .. 0)
            const auto m = meterArea();
            for (int c = 0; c < 2; ++c)
            {
                const Rectangle<float> b (m.getX(), m.getY() + c * 11.f, m.getWidth(), 6.f);
                g.setColour (C::meter); g.fillRoundedRectangle (b, 3.f);
                const float db = lvl[c] > 1.0e-5f ? Decibels::gainToDecibels (lvl[c]) : -100.f;
                const float u = jlimit (0.f, 1.f, (db + 48.f) / 48.f);
                g.setColour (db > -0.5f ? C::red : C::text2); g.fillRoundedRectangle (b.withWidth (b.getWidth() * u), 3.f);
            }
            // spectrum
            const auto s = specArea();
            g.setColour (C::graph); g.fillRoundedRectangle (s, 6.f);
            g.setColour (C::rowLine); g.drawRoundedRectangle (s.reduced (0.5f), 6.f, 1.f);
            const std::pair<float, const char*> marks[] { { 50.f, "50" }, { 200.f, "200" }, { 1000.f, "1k" }, { 5000.f, "5k" } };
            g.setFont (ba (10.f));
            for (auto& [f, t] : marks)
            {
                const float x = s.getX() + s.getWidth() * std::log10 (f / 20.f) / 3.f;
                g.setColour (Colour (0xff1a1c20)); g.fillRect (x, s.getY() + 1.f, 1.f, s.getHeight() - 2.f);
                g.setColour (C::ghost); g.drawText (t, Rectangle<float> (x + 3.f, s.getBottom() - 15.f, 40.f, 13.f), Justification::centredLeft, false);
            }
            const auto& sp = view.pv.spectrum;
            if (! sp.empty() && ! view.rows.empty())
            {
                Path p; p.startNewSubPath (s.getX(), s.getBottom());
                for (size_t i = 0; i < sp.size(); ++i)
                {
                    const float x = s.getX() + s.getWidth() * (i + 0.5f) / sp.size();
                    const float y = s.getY() + 8.f + jlimit (0.f, 1.f, -sp[i] / 60.f) * (s.getHeight() - 10.f);
                    p.lineTo (x, y);
                }
                p.lineTo (s.getRight(), s.getBottom());
                Path stroke (p);
                p.closeSubPath();
                g.setColour (C::text.withAlpha (0.10f)); g.fillPath (p);
                g.setColour (C::text2); g.strokePath (stroke, PathStrokeType (1.4f));
            }
            // the numbers of one hit
            const bool any = ! view.rows.empty() && view.pv.version >= 0;
            auto num = [&] (float x, Justification j, const String& v, const String& l)
            {
                g.setFont (ba (20.f, 2)); g.setColour (C::text);
                g.drawText (v, Rectangle<float> (x, (float) getHeight() - 56.f, 100.f, 24.f), j, false);
                g.setFont (ba (10.f)); g.setColour (C::mute);
                g.drawText (l, Rectangle<float> (x, (float) getHeight() - 31.f, 100.f, 13.f), j, false);
            };
            num (14.f, Justification::centredLeft, any ? String (view.pv.lufs, 1) : "-", "LUFS");
            num ((float) getWidth() * 0.5f - 50.f, Justification::centred, any ? String (view.pv.peakDb, 1) : "-", "PEAK dB");
            num ((float) getWidth() - 114.f, Justification::centredRight, any ? String (roundToInt (view.pv.lengthMs)) : "-", "LENGTH MS");
        }
    private:
        View& view;
        Knob out, vel, bpm;
        Toggle clip;
        float lvl[2] {};
    };
}
