#pragma once
// =====================================================================
//  4GE v1.0 - KICK screen, part 3 (mockup C2): the right column. MACROS (8 working macro knobs + the MACRO EDITOR). KICK PROCESSING (stage 4) = the global chain. MASTER: OUT / VEL / BPM knobs, the
//  safety CLIP, live output meters, the spectrum of the hit and its numbers (from the KICK PREVIEW). GUI only.
// =====================================================================
#include "KickViews.h"
#include "DistEditor.h"

namespace g4::ui
{
    // MACROS (owner spec FourGE/MACRO_SYSTEM.md): the 8 macro knobs (host parameters macro_1..8) with their user names; amber = it
    // moves knobs, grey = nothing assigned yet. EDIT / a right-click on a macro = the MACRO EDITOR
    class MacroPanel : public juce::Component, private juce::Timer
    {
    public:
        explicit MacroPanel (G4Processor& p) : proc (p)
        {
            for (int m = 0; m < macros::count; ++m) { auto k = std::make_unique<Knob> (p, 40); addAndMakeVisible (*k); knobs.push_back (std::move (k)); }
            edit.onClick = [this] { openMacroEditor (proc, MacroEditor::lastMacro, edit, [this] { refresh(); }); };
            addAndMakeVisible (edit);
            refresh();
            startTimerHz (5);
        }
        void refresh()
        {
            juce::String s;
            for (int m = 0; m < macros::count; ++m) s << macros::name (proc.apvts, m) << (int) macros::bipolar (proc.apvts, m) << macros::numAssigns (proc.apvts, m) << (int) macros::enabled (proc.apvts, m) << ";";
            if (s == sig) return;
            sig = s;
            for (int m = 0; m < macros::count; ++m)
            {
                const int n = macros::numAssigns (proc.apvts, m);
                knobs[(size_t) m]->set (macro::param (m), macros::name (proc.apvts, m), n > 0 && macros::enabled (proc.apvts, m) ? C::macro : C::faint,
                                        "moves " + juce::String (n) + (n == 1 ? " knob" : " knobs") + " - right-click = edit this macro / LFO on it", macros::bipolar (proc.apvts, m));
            }
            repaint();
        }
        void paint (juce::Graphics& g) override
        {
            panel (g, getLocalBounds().toFloat());
            title (g, "MACROS", { 14, 12, getWidth() - 28, 14 });
        }
        void resized() override
        {
            edit.setBounds (getWidth() - 14 - 54, 8, 54, 22);
            const int cw = (getWidth() - 16) / 4;
            for (int m = 0; m < macros::count; ++m) knobs[(size_t) m]->setBounds (8 + cw * (m % 4), 34 + (m / 4) * 84, cw, 84);
        }
    private:
        void timerCallback() override { refresh(); }
        G4Processor& proc;
        std::vector<std::unique_ptr<Knob>> knobs;
        PillButton edit { "EDIT", "MACROS|the macro editor: names, BIPOLAR, what each macro moves (range, amount, curve, invert)" };
        juce::String sig;
    };

    // KICK PROCESSING (spec V2 9, stage 4): EQ -> DISTORTION -> SATURATION -> CLIPPER on the sum of the lanes. 4 cards with ON + a summary;
    // a click on a card opens its knobs in a call-out
    class ProcEditor : public juce::Component
    {
    public:
        ProcEditor (View& v, int stage) : view (v), st (stage), type (v.proc), pos (v.proc), autoG (v.proc)
        {
            build();
        }
        void paint (juce::Graphics& g) override
        {
            if (st != 4) return;
            title (g, "REVERB", { 12, 46, 300, 14 }, "lanes' SEND (LANE tab) feed it");
            title (g, "STEREO", { 12, 46 + 112, 300, 14 }, "the whole kick");
        }
        void resized() override
        {
            int y = 10;
            if (type.isVisible()) { type.setBounds (12, 10, type.preferredWidth(), 26); y = 44; }
            if (pos.isVisible()) { pos.setBounds (12, 10, pos.preferredWidth(), 26); y = 64; }
            if (autoG.isVisible()) autoG.setBounds (getWidth() - 12 - 90, 12, 90, 22);
            int row = 0, col = 0;
            for (size_t i = 0; i < knobs.size(); ++i)
            {
                if (st == 4 && (int) i == 7) { row = 1; col = 0; }
                knobs[i]->setBounds (8 + col * 82, y + row * 112, 78, 86);
                ++col;
            }
        }
    private:
        View& view;
        int st;
        Choice type, pos;
        Toggle autoG;
        std::vector<std::unique_ptr<Knob>> knobs;
        void build()
        {
            knobs.clear();
            struct D { int id; const char* l; const char* t; bool bip; };
            std::vector<D> d;
            const auto& f = view.frame;
            switch (st)
            {
                case 0: d = { { P::kpEqLow, "LOW", "low shelf at 100 Hz", true }, { P::kpEqFreq, "FREQ", "the mid band's frequency", false }, { P::kpEqGain, "GAIN", "the mid band's boost / cut", true },
                              { P::kpEqQ, "Q", "the mid band's width", false }, { P::kpEqHigh, "HIGH", "high shelf at 5 kHz", true } }; break;
                case 2:
                {
                    type.set (P::ksType, "TYPE", "TAPE = round + a head bump + softer highs (AGE), TUBE = warm, even harmonics (BIAS), TRANSFORMER = the lows saturate first (LOW), SOFT = clean tanh");
                    juce::Component::SafePointer<ProcEditor> safe (this);
                    type.onChange = [safe] { juce::MessageManager::callAsync ([safe] { if (safe != nullptr) { safe->build(); safe->resized(); } }); };
                    addAndMakeVisible (type);
                    autoG.set (P::ksAuto, "AUTO GAIN", C::red, "keeps the level the same when DRIVE goes up"); addAndMakeVisible (autoG);
                    d = { { P::ksDrive, "DRIVE", "how hard the whole kick goes into the saturation (the level stays matched)", false } };
                    if (auto* cn = dsp::proc::sat::charName (f.idx (P::ksType))) d.push_back ({ P::ksChar, cn, "TAPE: AGE = head bump + duller highs, TUBE: BIAS = more even harmonics, TRANSFORMER: LOW = the lows saturate harder", false });
                    d.push_back ({ P::ksMix, "MIX", "saturated vs clean (parallel)", false });
                    d.push_back ({ P::ksOut, "OUT", "the level after the saturation", true });
                    break;
                }
                case 4:
                    pos.set (P::spPos, "REVERB", "PRE = the room goes into the kick's EQ / DISTORTION (distorted with the kick), POST = a clean room after the CLIPPER");
                    addAndMakeVisible (pos);
                    d = { { P::spMix, "MIX", "the reverb's level", false }, { P::spDecay, "DECAY", "how long the room rings (RT60)", false }, { P::spSize, "SIZE", "the size of the room", false },
                          { P::spPre, "PRE-DLY", "a gap before the room starts", false }, { P::spDamp, "DAMP", "the room's highs fade above this", false },
                          { P::spLowCut, "LOW CUT", "nothing below this goes into the room (the sub stays dry)", false }, { P::spRWidth, "R.WIDTH", "the reverb's stereo width", false },
                          { P::spWidth, "WIDTH", "the stereo width of the whole kick (0 = mono, 100 % = as is, 200 % = wider)", false },
                          { P::spMono, "MONO <", "everything below this is mono (the sub never goes wide)", false } };
                    break;
                default: d = { { P::kpClCeil, "CEILING", "the highest peak of the whole kick", false } };
            }
            for (auto& x : d) { auto k = std::make_unique<Knob> (view.proc, 44); k->set (x.id, x.l, C::red, x.t, x.bip); addAndMakeVisible (*k); knobs.push_back (std::move (k)); }
            const int w = st == 4 ? 16 + 7 * 82 : juce::jmax (st == 2 ? 300 : 180, 16 + (int) knobs.size() * 82);
            setSize (w, st == 4 ? 64 + 112 + 96 : (type.isVisible() ? 140 : 108));
        }
    };

    class ProcPanel : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit ProcPanel (View& v) : view (v)
        {
            setTooltip ("KICK PROCESSING|the effects on the whole kick (all lanes summed): EQ > DISTORTION > SATURATION > CLIPPER, + SPACE (reverb + stereo). Click a card = its knobs");
            static const int ids[] { P::kpEqOn, P::kpDOn, P::kpSatOn, P::kpClOn, P::spOn };
            for (int i = 0; i < 5; ++i) { ons[(size_t) i] = std::make_unique<Toggle> (v.proc); ons[(size_t) i]->set (ids[i], "ON", C::red, "turns this stage on / off"); addAndMakeVisible (*ons[(size_t) i]); }
        }
        static const char* name (int i) { static const char* n[] { "EQ", "DISTORTION", "SATURATION", "CLIPPER", "SPACE" }; return n[i]; }
        juce::Rectangle<float> card (int i) const                                     // 2 x 2 in signal order + SPACE across
        {
            const float tw = (getWidth() - 24.f - 6.f) / 2.f;
            if (i == 4) return { 12.f, 32.f + 2 * 50.f, 2.f * tw + 6.f, 44.f };
            return { 12.f + (i % 2) * (tw + 6.f), 32.f + (i / 2) * 50.f, tw, 44.f };
        }
        void resized() override
        {
            for (int i = 0; i < 5; ++i) { auto r = card (i); ons[(size_t) i]->setBounds ((int) r.getRight() - 34, (int) r.getBottom() - 20, 28, 15); }
        }
        juce::String summary (int i) const
        {
            const auto& f = view.frame;
            auto fmt = [&] (int id) { return formatValue (def (id), f[id]); };
            switch (i)
            {
                case 0: { juce::StringArray a; if (std::abs (f[P::kpEqLow]) > 0.01f) a.add ("L " + fmt (P::kpEqLow)); if (std::abs (f[P::kpEqGain]) > 0.01f) a.add (fmt (P::kpEqFreq) + " " + fmt (P::kpEqGain));
                          if (std::abs (f[P::kpEqHigh]) > 0.01f) a.add ("H " + fmt (P::kpEqHigh)); return a.isEmpty() ? juce::String ("flat") : a.joinIntoString (" "); }
                case 1:
                {
                    juce::StringArray a;
                    for (int st = 0; st < dist::numStages; ++st)
                        if (f.on (dist::stage (dist::kickModule, st, dist::SOn))) a.add (Choices::distAlgos()[f.idx (dist::stage (dist::kickModule, st, dist::SType))]);
                    return a.isEmpty() ? juce::String ("no stage on") : a.joinIntoString (" > ");
                }
                case 2: return Choices::satTypes()[f.idx (P::ksType)] + "  " + fmt (P::ksDrive);
                case 4: return "REVERB " + Choices::spacePos()[f.idx (P::spPos)] + " " + fmt (P::spMix) + "  " + fmt (P::spDecay) + "   WIDTH " + fmt (P::spWidth) + "  MONO < " + fmt (P::spMono);
                default: return fmt (P::kpClCeil);
            }
        }
        void paint (juce::Graphics& g) override
        {
            using namespace juce;
            panel (g, getLocalBounds().toFloat());
            title (g, "KICK PROCESSING", { 14, 10, getWidth() - 28, 14 }, {});
            static const int ids[] { P::kpEqOn, P::kpDOn, P::kpSatOn, P::kpClOn, P::spOn };
            static const char* sh[] { "1  EQ", "2  DISTORTION", "3  SATURATION", "4  CLIPPER", "5  SPACE" };
            for (int i = 0; i < 5; ++i)
            {
                const auto r = card (i);
                const bool on = view.frame.on (ids[i]);
                g.setColour (Colour (0xff1a1b1e)); g.fillRoundedRectangle (r, 6.f);
                g.setColour (on ? C::red.withAlpha (0.5f) : Colour (0xff222428)); g.drawRoundedRectangle (r.reduced (0.5f), 6.f, 1.f);
                g.setFont (mi (7.5f)); g.setColour (on ? C::text : C::faint);
                g.drawText (sh[i], Rectangle<float> (r.getX() + 8.f, r.getY() + 5.f, r.getWidth() - 10.f, 14.f), Justification::centredLeft, false);
                g.setFont (ba (11.f)); g.setColour (on ? C::text3 : C::ghost);
                g.drawText (summary (i), Rectangle<float> (r.getX() + 8.f, r.getY() + 23.f, r.getWidth() - 46.f, 15.f), Justification::centredLeft, true);
            }
        }
        void mouseDown (const juce::MouseEvent& e) override
        {
            for (int i = 0; i < 5; ++i)
                if (card (i).contains (e.position))
                {
                    if (i == 1) juce::CallOutBox::launchAsynchronously (std::make_unique<DistEditor> (view.proc, dist::kickModule, C::red, "KICK PROCESSING"), localAreaToGlobal (card (i).toNearestInt()), nullptr);
                    else juce::CallOutBox::launchAsynchronously (std::make_unique<ProcEditor> (view, i), localAreaToGlobal (card (i).toNearestInt()), nullptr);
                }
        }
        void refresh() { repaint(); }
    private:
        View& view;
        std::array<std::unique_ptr<Toggle>, 5> ons;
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
            out.setBounds (8, 34, 64, 88); vel.setBounds (72, 34, 64, 88); bpm.setBounds (136, 34, 64, 88);
            clip.setBounds (getWidth() - 14 - 52, 40, 52, 22);
        }
        void setMeters (float l, float r) { lvl[0] = l; lvl[1] = r; repaint (meterArea().toNearestInt().expanded (2)); }
        juce::Rectangle<float> meterArea() const { return { 14.f, 126.f, (float) getWidth() - 28.f, 18.f }; }
        juce::Rectangle<float> specArea() const { return { 14.f, 152.f, (float) getWidth() - 28.f, (float) getHeight() - 152.f - 64.f }; }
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
