#pragma once
// =====================================================================
//  4GE v1.0 - KICK screen, part 3 (mockup C2): the right column. MACROS (8, build stage 5) are shown greyed with their stage - never as working controls
//  before they work. KICK PROCESSING (stage 4) = the global chain. MASTER: OUT / VEL / BPM knobs, the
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

    // KICK PROCESSING (spec V2 9, stage 4): EQ -> DISTORTION -> SATURATION -> CLIPPER on the sum of the lanes. 4 cards with ON + a summary;
    // a click on a card opens its knobs in a call-out
    class ProcEditor : public juce::Component
    {
    public:
        ProcEditor (View& v, int stage) : view (v), type (v.proc)
        {
            struct D { int id; const char* l; const char* t; bool bip; };
            std::vector<D> d;
            switch (stage)
            {
                case 0: d = { { P::kpEqLow, "LOW", "low shelf at 100 Hz", true }, { P::kpEqFreq, "FREQ", "the mid band's frequency", false }, { P::kpEqGain, "GAIN", "the mid band's boost / cut", true },
                              { P::kpEqQ, "Q", "the mid band's width", false }, { P::kpEqHigh, "HIGH", "high shelf at 5 kHz", true } }; break;
                case 1: d = { { P::kpDDrive, "DRIVE", "how hard the whole kick hits the shaper", false }, { P::kpDMix, "MIX", "dry / wet", false }, { P::kpDOut, "OUT", "the level after the stage", true } };
                        type.set (P::kpDType, {}, "SOFT CLIP / HARD CLIP / SATURATION / WAVESHAPE / DRIVE"); addAndMakeVisible (type); break;
                case 2: d = { { P::kpSat, "AMOUNT", "soft saturation of the whole kick (loud parts squash, quiet parts come up)", false } }; break;
                default: d = { { P::kpClCeil, "CEILING", "the highest peak of the whole kick", false } };
            }
            for (auto& x : d) { auto k = std::make_unique<Knob> (v.proc, 44); k->set (x.id, x.l, C::red, x.t, x.bip); addAndMakeVisible (*k); knobs.push_back (std::move (k)); }
            setSize (juce::jmax (180, 16 + (int) knobs.size() * 82), type.isVisible() ? 128 : 96);
        }
        void resized() override
        {
            int y = 10;
            if (type.isVisible()) { type.setBounds (12, 10, type.preferredWidth(), 26); y = 44; }
            for (size_t i = 0; i < knobs.size(); ++i) knobs[i]->setBounds (8 + (int) i * 82, y, 78, 74);
        }
    private:
        View& view;
        Choice type;
        std::vector<std::unique_ptr<Knob>> knobs;
    };

    class ProcPanel : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        std::function<void()> onDrive;           // (the canvas opens the DRIVE ENGINE in the dock)
        explicit ProcPanel (View& v) : view (v), dv (v.proc)
        {
            dv.set (P::dvOn, "ON", C::red, "the DRIVE ENGINE: the DRIVE lanes summed, then distorted together");
            addAndMakeVisible (dv);
            setTooltip ("KICK PROCESSING|DRIVE ENGINE (click = its stages in the bottom panel), then EQ > DISTORTION > SATURATION > CLIPPER on the whole kick. Click a card = its knobs");
            static const int ids[] { P::kpEqOn, P::kpDOn, P::kpSatOn, P::kpClOn };
            for (int i = 0; i < 4; ++i) { ons[(size_t) i] = std::make_unique<Toggle> (v.proc); ons[(size_t) i]->set (ids[i], "ON", C::red, "turns this stage on / off"); addAndMakeVisible (*ons[(size_t) i]); }
        }
        static const char* name (int i) { static const char* n[] { "EQ", "DISTORTION", "SATURATION", "CLIPPER" }; return n[i]; }
        juce::Rectangle<float> driveCard() const { return { 12.f, 32.f, getWidth() - 24.f, 46.f }; }
        juce::Rectangle<float> card (int i) const
        {
            const float tw = (getWidth() - 24.f - 3 * 5.f) / 4.f;
            return { 12.f + i * (tw + 5.f), 84.f, tw, 44.f };
        }
        void resized() override
        {
            for (int i = 0; i < 4; ++i) { auto r = card (i); ons[(size_t) i]->setBounds ((int) r.getRight() - 34, (int) r.getBottom() - 20, 28, 15); }
            auto d = driveCard(); dv.setBounds ((int) d.getRight() - 42, (int) d.getY() + 8, 32, 18);
        }
        juce::String summary (int i) const
        {
            const auto& f = view.frame;
            auto fmt = [&] (int id) { return formatValue (def (id), f[id]); };
            switch (i)
            {
                case 0: { juce::StringArray a; if (std::abs (f[P::kpEqLow]) > 0.01f) a.add ("L " + fmt (P::kpEqLow)); if (std::abs (f[P::kpEqGain]) > 0.01f) a.add (fmt (P::kpEqFreq) + " " + fmt (P::kpEqGain));
                          if (std::abs (f[P::kpEqHigh]) > 0.01f) a.add ("H " + fmt (P::kpEqHigh)); return a.isEmpty() ? juce::String ("flat") : a.joinIntoString (" "); }
                case 1: return Choices::distTypes()[f.idx (P::kpDType)] + " " + fmt (P::kpDDrive);
                case 2: return fmt (P::kpSat);
                default: return fmt (P::kpClCeil);
            }
        }
        void paint (juce::Graphics& g) override
        {
            using namespace juce;
            panel (g, getLocalBounds().toFloat());
            title (g, "KICK PROCESSING", { 14, 10, getWidth() - 28, 14 }, {});
            {
                const auto r = driveCard(); const auto& f = view.frame; const bool on = f.on (P::dvOn);
                g.setColour (Colour (0xff1a1b1e)); g.fillRoundedRectangle (r, 6.f);
                g.setColour (on ? C::red.withAlpha (0.6f) : Colour (0xff222428)); g.drawRoundedRectangle (r.reduced (0.5f), 6.f, 1.f);
                g.setFont (mi (8.f)); g.setColour (on ? C::text : C::faint);
                g.drawText ("DRIVE ENGINE", Rectangle<float> (r.getX() + 10.f, r.getY() + 6.f, 200.f, 16.f), Justification::centredLeft, false);
                auto fm = [&] (int id) { return formatValue (def (id), f[id]); };
                const String sum = Choices::driveTypes()[f.idx (P::dvD1Type)] + " " + fm (P::dvD1) + (f.on (P::dvD2On) ? "  >  " + Choices::driveTypes()[f.idx (P::dvD2Type)] + " " + fm (P::dvD2) : String())
                                 + "  >  " + Choices::clipTypes()[f.idx (P::dvClipType)] + " " + fm (P::dvClip);
                g.setFont (ba (11.f)); g.setColour (on ? C::text3 : C::ghost);
                g.drawText (sum, Rectangle<float> (r.getX() + 10.f, r.getY() + 24.f, r.getWidth() - 60.f, 15.f), Justification::centredLeft, true);
            }
            static const int ids[] { P::kpEqOn, P::kpDOn, P::kpSatOn, P::kpClOn };
            static const char* sh[] { "EQ", "DIST", "SAT", "CLIP" };
            for (int i = 0; i < 4; ++i)
            {
                const auto r = card (i);
                const bool on = view.frame.on (ids[i]);
                g.setColour (Colour (0xff1a1b1e)); g.fillRoundedRectangle (r, 6.f);
                g.setColour (on ? C::red.withAlpha (0.5f) : Colour (0xff222428)); g.drawRoundedRectangle (r.reduced (0.5f), 6.f, 1.f);
                g.setFont (mi (7.5f)); g.setColour (on ? C::text : C::faint);
                g.drawText (sh[i], Rectangle<float> (r.getX() + 8.f, r.getY() + 5.f, r.getWidth() - 10.f, 14.f), Justification::centredLeft, false);
            }
        }
        void mouseDown (const juce::MouseEvent& e) override
        {
            if (driveCard().contains (e.position)) { if (onDrive) onDrive(); return; }
            for (int i = 0; i < 4; ++i)
                if (card (i).contains (e.position))
                    juce::CallOutBox::launchAsynchronously (std::make_unique<ProcEditor> (view, i), localAreaToGlobal (card (i).toNearestInt()), nullptr);
        }
        void refresh() { repaint(); }
    private:
        View& view;
        Toggle dv;
        std::array<std::unique_ptr<Toggle>, 4> ons;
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
