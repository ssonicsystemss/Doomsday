#pragma once
// =====================================================================
//  4GE v1.0 - KICK screen, part 2 (mockup C2): the LANE DOCK under the lanes = the selected lane's controls (source, pitch mode,
//  sync, polarity, 3 tabs of knobs) + the ENVELOPE GRAPH (the AMP AHDSR filled in the lane colour, the PITCH curve in white; the
//  points are dragged: attack / hold / decay + sustain / release, pitch start / pitch time + end). GUI only.
// =====================================================================
#include "KickViews.h"
#include "DistEditor.h"
#include "ControlPanel.h"

namespace g4::ui
{
    class EnvGraph : public juce::Component, public juce::TooltipClient
    {
    public:
        explicit EnvGraph (View& v) : view (v) {}
        static constexpr float stLo = -24.f, stHi = 96.f;

        // the lane's numbers (display copy of the engine's curves)
        struct L { float len, a, h, d, su, r, pS, pE, pT, pC, pR; };
        L get() const
        {
            using namespace lane;
            const auto& f = view.frame; const int k = view.selected;
            const auto w = view.window (k);
            return { w.endMs - w.startMs, f[param (k, Attack)], f[param (k, Hold)], juce::jmax (1.f, f[param (k, Decay)]), f[param (k, Sustain)], juce::jmax (1.f, f[param (k, Release)]),
                     f[param (k, PStart)], f[param (k, PEnd)], dsp::lanePitchTime (f, k, w, view.beatMs()), f[param (k, PCurve)], f[param (k, PRange)] };
        }
        static float amp (const L& l, float ms)
        {
            auto held = [&] (float t)
            {
                if (t < l.a) return t / juce::jmax (0.001f, l.a);
                if (t < l.a + l.h) return 1.f;
                return l.su + (1.f - l.su) * std::exp (-(t - l.a - l.h) * 4.6f / l.d);
            };
            if (ms < l.len) return held (ms);
            return held (l.len) * std::exp (-(ms - l.len) * 4.6f / l.r);
        }
        juce::Rectangle<float> area() const { return getLocalBounds().toFloat().reduced (1.f); }
        float spanMs() const { return frozenSpan > 0.f ? frozenSpan : spanFor (get()); }
        static float spanFor (const L& l) { return juce::jmax (40.f, juce::jmin (l.len, 4000.f) + l.r * 1.3f); }
        float xOf (float ms) const { const auto a = area(); return a.getX() + 10.f + ms / spanMs() * (a.getWidth() - 20.f); }
        float msOf (float x) const { const auto a = area(); return (x - a.getX() - 10.f) / (a.getWidth() - 20.f) * spanMs(); }
        float yAmp (float e) const { const auto a = area(); return a.getY() + 16.f + (1.f - e) * (a.getHeight() - 30.f); }
        float ampOf (float y) const { const auto a = area(); return 1.f - (y - a.getY() - 16.f) / (a.getHeight() - 30.f); }
        float ySt (float st) const { const auto a = area(); return a.getY() + 14.f + (1.f - (st - stLo) / (stHi - stLo)) * (a.getHeight() - 40.f); }
        float stOf (float y) const { const auto a = area(); return stLo + (1.f - (y - a.getY() - 14.f) / (a.getHeight() - 40.f)) * (stHi - stLo); }

        enum H { None = -1, HA, HH, HD, HR, HPS, HPT };
        juce::Point<float> handle (int h, const L& l) const
        {
            switch (h)
            {
                case HA:  return { xOf (l.a), yAmp (1.f) };
                case HH:  return { xOf (l.a + l.h), yAmp (1.f) };
                case HD:  return { xOf (l.a + l.h + l.d), yAmp (l.su + (1.f - l.su) * 0.01f) };
                case HR:  return { xOf (l.len + l.r), yAmp (0.f) };
                case HPS: return { xOf (0.f), ySt (l.pE + l.pR * (l.pS - l.pE)) };
                case HPT: return { xOf (l.pT), ySt (l.pE) };
                default:  return {};
            }
        }
        int handleAt (juce::Point<float> p) const
        {
            if (view.selected < 0) return None;
            const auto l = get(); int best = None; float bd = 10.f;
            for (int h = HPT; h >= HA; --h) { const float d = handle (h, l).getDistanceFrom (p); if (d < bd) { bd = d; best = h; } }
            return best;
        }

        void paint (juce::Graphics& g) override
        {
            using namespace juce;
            const auto a = area();
            g.setColour (C::graph); g.fillRoundedRectangle (a, 6.f);
            g.setColour (C::rowLine); g.drawRoundedRectangle (a.reduced (0.5f), 6.f, 1.f);
            if (view.selected < 0) return;
            Graphics::ScopedSaveState ss (g);
            g.reduceClipRegion (a.toNearestInt());
            g.setColour (Colour (0xff191b1f));
            for (int i = 1; i < 10; ++i) g.fillRect (a.getX() + a.getWidth() * i / 10.f, a.getY(), 1.f, a.getHeight());
            const auto l = get();
            const auto col = view.colour (view.selected);
            // the END of the lane (its length / sync window)
            if (l.len < spanMs())
            {
                g.setColour (C::faint.withAlpha (0.6f));
                const float x = xOf (l.len);
                for (float y = a.getY() + 4.f; y < a.getBottom() - 4.f; y += 6.f) g.fillRect (x, y, 1.f, 3.f);
                g.setFont (mi (7.5f)); g.drawText ("END", Rectangle<float> (x + 4.f, a.getY() + 4.f, 40.f, 12.f), Justification::centredLeft, false);
            }
            Path p; p.startNewSubPath (xOf (0.f), yAmp (0.f));
            const int n = 240;
            for (int i = 0; i <= n; ++i) { const float ms = spanMs() * i / n; p.lineTo (xOf (ms), yAmp (amp (l, ms))); }
            Path fill (p); fill.lineTo (xOf (spanMs()), yAmp (0.f)); fill.closeSubPath();
            g.setColour (col.withAlpha (0.16f)); g.fillPath (fill);
            g.setColour (col); g.strokePath (p, PathStrokeType (2.f));
            Path pp;
            for (int i = 0; i <= n; ++i)
            {
                const float ms = jmin (spanMs(), l.len) * i / n;
                const float st = dsp::laneSemis (view.frame, view.selected, ms, l.pT);
                if (i == 0) pp.startNewSubPath (xOf (ms), ySt (st)); else pp.lineTo (xOf (ms), ySt (st));
            }
            g.setColour (C::text.withAlpha (0.9f)); g.strokePath (pp, PathStrokeType (1.6f));
            for (int h = HA; h <= HPT; ++h)
            {
                const auto c = handle (h, l);
                const bool hot = h == hover || h == drag;
                g.setColour (C::graph); g.fillEllipse (Rectangle<float> (9.f, 9.f).withCentre (c));
                g.setColour (h >= HPS ? C::text : col); g.drawEllipse (Rectangle<float> (hot ? 11.f : 9.f, hot ? 11.f : 9.f).withCentre (c), 2.f);
            }
            // legend
            g.setFont (mi (8.5f));
            const float ly = a.getBottom() - 18.f;
            g.setColour (col); g.fillRoundedRectangle (a.getX() + 12.f, ly + 2.f, 8.f, 8.f, 2.f);
            g.setColour (C::dim); g.drawText ("AMP", Rectangle<float> (a.getX() + 24.f, ly - 1.f, 40.f, 14.f), Justification::centredLeft, false);
            g.setColour (C::text); g.fillRoundedRectangle (a.getX() + 70.f, ly + 2.f, 8.f, 8.f, 2.f);
            g.setColour (C::dim);
            g.drawText ("PITCH " + formatValue (def (lane::param (view.selected, lane::PStart)), l.pS), Rectangle<float> (a.getX() + 82.f, ly - 1.f, 160.f, 14.f), Justification::centredLeft, false);
        }

        juce::String getTooltip() override
        {
            switch (hover)
            {
                case HA:  return "ATTACK|drag left / right";
                case HH:  return "HOLD|drag left / right";
                case HD:  return "DECAY + SUSTAIN|left / right = decay time, up / down = sustain level";
                case HR:  return "RELEASE|drag left / right (after the lane's END)";
                case HPS: return "PITCH START|drag up / down (semitones above the end)";
                case HPT: return "PITCH TIME + END|left / right = how fast the pitch falls, up / down = where it lands";
                default:  return "ENVELOPES|AMP (lane colour) and PITCH (white) of the selected lane - drag the points";
            }
        }
        void mouseMove (const juce::MouseEvent& e) override { const int h = handleAt (e.position); if (h != hover) { hover = h; repaint(); } setMouseCursor (h != None ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor); }
        void mouseExit (const juce::MouseEvent&) override { hover = None; repaint(); }
        void mouseDown (const juce::MouseEvent& e) override
        {
            drag = handleAt (e.position);
            if (drag == None) return;
            frozenSpan = spanFor (get());
            ids.clear();
            using namespace lane;
            const int k = view.selected;
            switch (drag)
            {
                case HA: ids = { param (k, Attack) }; break;
                case HH: ids = { param (k, Hold) }; break;
                case HD: ids = { param (k, Decay), param (k, Sustain) }; break;
                case HR: ids = { param (k, Release) }; break;
                case HPS: ids = { param (k, PStart) }; break;
                case HPT: ids = view.frame.idx (src (k, PSync)) == 0 ? std::vector<int> { param (k, PTime), param (k, PEnd) } : std::vector<int> { param (k, PEnd) }; break;
                default: break;
            }
            for (size_t i = 0; i < ids.size(); ++i) view.begin (ids[i], i == 0 ? juce::String ("Envelope point") : juce::String());
        }
        void mouseDrag (const juce::MouseEvent& e) override
        {
            if (drag == None) return;
            const auto l = get();
            const float ms = msOf (e.position.x);
            using namespace lane;
            const int k = view.selected;
            switch (drag)
            {
                case HA: view.set (param (k, Attack), juce::jlimit (0.f, 1000.f, ms)); break;
                case HH: view.set (param (k, Hold), juce::jlimit (0.f, 2000.f, ms - l.a)); break;
                case HD: view.set (param (k, Decay), juce::jlimit (1.f, 4000.f, ms - l.a - l.h)); view.set (param (k, Sustain), juce::jlimit (0.f, 1.f, ampOf (e.position.y))); break;
                case HR: view.set (param (k, Release), juce::jlimit (1.f, 2000.f, ms - l.len)); break;
                case HPS: if (l.pR > 0.01f) view.set (param (k, PStart), juce::jlimit (-48.f, 96.f, std::round (l.pE + (stOf (e.position.y) - l.pE) / l.pR))); break;
                case HPT: if (view.frame.idx (src (k, PSync)) == 0) view.set (param (k, PTime), juce::jlimit (1.f, 2000.f, ms)); view.set (param (k, PEnd), juce::jlimit (-48.f, 48.f, std::round (stOf (e.position.y)))); break;
                default: break;
            }
            repaint();
        }
        void mouseUp (const juce::MouseEvent&) override { for (int id : ids) view.end (id); ids.clear(); drag = None; frozenSpan = 0.f; repaint(); }
    private:
        View& view;
        int hover = None, drag = None;
        float frozenSpan = 0.f;
        std::vector<int> ids;
    };

    // PROCESSING CHAIN of the selected lane (spec V2 7, mockup D): 6 rows = PRE EQ / DISTORTION / POST EQ / DISTORTION 2 / ASYM DRIVE / CLIPPER,
    // each with its ON and a one-line summary; a click on a row shows its knobs in the dock
    class ChainList : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        static constexpr int numStages = 3;
        explicit ChainList (View& v) : view (v)
        {
            for (auto& t : ons) { t = std::make_unique<Toggle> (v.proc); addAndMakeVisible (*t); }
            setTooltip ("PROCESSING|the lane's own chain, top to bottom. Click a row = its controls, ON = the stage works");
        }
        std::function<void (int)> onSelect;
        int stage = 1;
        static const char* stageName (int i) { static const char* n[] { "EQ", "DISTORTION", "CLIP" }; return n[i]; }
        static int onField (int i) { using namespace lane; static const int f[] { PeqOn, D1On, ClOn }; return f[i]; }   // (owner spec 2026-12-20: lane FX = EQ / DISTORTION / CLIP)
        void rebind()
        {
            const int k = view.selected; if (k < 0) return;
            for (int i = 0; i < numStages; ++i) ons[(size_t) i]->set (lane::proc (k, onField (i)), "ON", view.colour (k), juce::String ("turns ") + stageName (i) + " on / off");
            repaint();
        }
        juce::String summary (int i) const
        {
            using namespace lane;
            const int k = view.selected; const auto& f = view.frame;
            auto v = [&] (int fld) { return f[proc (k, fld)]; };
            auto fmt = [&] (int fld) { return formatValue (def (proc (k, fld)), v (fld)); };
            auto eq = [&] (int base) {
                juce::StringArray a;
                if (std::abs (v (base + 1)) > 0.01f) a.add ("LOW " + fmt (base + 1));
                if (std::abs (v (base + 3)) > 0.01f) a.add ("MID " + fmt (base + 2) + " " + fmt (base + 3) + " Q " + juce::String (v (base + 4), 1));
                if (std::abs (v (base + 5)) > 0.01f) a.add ("HIGH " + fmt (base + 5));
                return a.isEmpty() ? juce::String ("flat") : a.joinIntoString ("  ");
            };
            auto distSum = [&]
            {
                juce::StringArray a;
                for (int st = 0; st < g4::dist::numStages; ++st)
                    if (f.on (g4::dist::stage (k, st, g4::dist::SOn)))
                        a.add (Choices::distAlgos()[f.idx (g4::dist::stage (k, st, g4::dist::SType))] + " " + formatValue (def (g4::dist::stage (k, st, g4::dist::SDrive)), f[g4::dist::stage (k, st, g4::dist::SDrive)]));
                return a.isEmpty() ? juce::String ("no stage on") : a.joinIntoString ("  >  ");
            };
            switch (i)
            {
                case 0: return eq (PeqOn);
                case 1: return distSum();
                default: return fmt (ClCeil) + (v (ClSoft) > 0.005f ? "  KNEE " + fmt (ClSoft) : juce::String ("  HARD"));
            }
        }
        juce::Rectangle<int> row (int i) const { const int h = getHeight() / numStages; return { 0, i * h, getWidth(), h - 4 }; }
        void resized() override { for (int i = 0; i < numStages; ++i) { auto r = row (i); ons[(size_t) i]->setBounds (r.getRight() - 46, r.getCentreY() - 10, 38, 20); } }
        void paint (juce::Graphics& g) override
        {
            using namespace juce;
            const int k = view.selected; if (k < 0) return;
            for (int i = 0; i < numStages; ++i)
            {
                auto r = row (i).toFloat();
                const bool on = view.frame.on (lane::proc (k, onField (i)));
                g.setColour (i == stage ? C::control.brighter (0.08f) : C::control.darker (0.15f)); g.fillRoundedRectangle (r, 5.f);
                if (i == stage) { g.setColour (view.colour (k)); g.fillRoundedRectangle (r.getX(), r.getY() + 4.f, 3.f, r.getHeight() - 8.f, 1.5f); }
                g.setFont (mi (8.f)); g.setColour (C::faint);
                g.drawText (String (i + 1), (int) r.getX() + 10, (int) r.getY(), 14, (int) r.getHeight(), Justification::centredLeft, false);
                g.setFont (mi (9.f)); g.setColour (on ? C::text : C::mute);
                g.drawText (stageName (i), (int) r.getX() + 28, (int) r.getY(), 130, (int) r.getHeight(), Justification::centredLeft, false);
                g.setFont (ba (12.f)); g.setColour (on ? C::text3 : C::faint);
                g.drawText (summary (i), (int) r.getX() + 160, (int) r.getY(), (int) r.getWidth() - 220, (int) r.getHeight(), Justification::centredLeft, true);
            }
        }
        void mouseDown (const juce::MouseEvent& e) override
        {
            for (int i = 0; i < numStages; ++i) if (row (i).contains (e.getPosition())) { stage = i; if (onSelect) onSelect (i); repaint(); }
        }
    private:
        View& view;
        std::array<std::unique_ptr<Toggle>, numStages> ons;
    };

    class LaneDock : public juce::Component
    {
    public:
        explicit LaneDock (View& v)
            : view (v), graph (v), chain (v), source (v.proc), noiseType (v.proc), root (v.proc), sync (v.proc), div (v.proc), syncLane (v.proc),
              pmode (v.proc), key (v.proc), pshape (v.proc), psync (v.proc), ctlCurve (v.proc), ctlEnd (v.proc), pol (v.proc), track (v.proc), rev (v.proc), ctrl (v)
        {
            addChildComponent (ctrl);
            for (auto* c : pills()) addChildComponent (c);
            addChildComponent (load);
            addAndMakeVisible (graph); addAndMakeVisible (tabs); addChildComponent (chain); addChildComponent (distEdit);
            distEdit.onClick = [this] { openDist(); };
            chain.onSelect = [this] (int) { rebind(); };
            for (auto& k : knobs) { k = std::make_unique<Knob> (v.proc, 44); addChildComponent (*k); }
            tabs.items = { "SOURCE", "LANE", "PITCH", "AMP", "FX" };
            tabs.onChange = [this] (int) { rebind(); };
            load.onClick = [this] { if (onLoad && view.selected >= 0) onLoad (view.selected); };
        }
        std::function<void (int)> onLoad;          // (the editor opens the file chooser)

        // the values that change which controls are shown: the editor re-binds the dock when this changes
        juce::String layoutSig() const
        {
            using namespace lane;
            const int k = view.selected;
            if (k < 0) return "-";
            const auto& f = view.frame;
            if (view.isControl (k))
                return "C" + juce::String (k) + "/" + juce::String (f.idx (param (k, Sync))) + juce::String (f.idx (ctl (k, CtlEnd)));
            return juce::String (k) + "/" + juce::String (tabs.selected) + "/" + juce::String (f.idx (param (k, Source)))
                 + juce::String (f.idx (src (k, NoiseType))) + juce::String ((int) f.on (src (k, SmpTrack))) + juce::String (f.idx (param (k, PMode))) + juce::String (f.idx (param (k, Sync)))
                 + juce::String (f.idx (src (k, PSync))) + "/" + juce::String (chain.stage) + "/" + view.proc.samples.name (k)
                 + "/" + juce::String ((int) f.on (g4::dist::stage (k, 0, g4::dist::SOn))) + juce::String ((int) f.on (g4::dist::stage (k, 1, g4::dist::SOn))) + juce::String ((int) f.on (g4::dist::stage (k, 2, g4::dist::SOn)));
        }

        void rebind()
        {
            using namespace lane;
            const int k = view.selected;
            const bool has = k >= 0;
            for (auto* c : pills()) c->setVisible (false);
            load.setVisible (false);
            for (auto& kn : knobs) kn->setVisible (false);
            distEdit.setVisible (false);
            const bool control = has && view.isControl (k);
            const bool fx = has && ! control && tabs.selected == 4;
            tabs.setVisible (has && ! control); graph.setVisible (has && ! fx && ! control); chain.setVisible (fx); ctrl.setVisible (control);
            if (! has) { repaint(); return; }
            const auto& f = view.frame;
            const auto col = view.colour (k);
            const int type = f.idx (param (k, Source)), sm = f.idx (param (k, Sync));
            auto show = [] (juce::Component& c) { c.setVisible (true); };
            if (control)
            {
                // a CONTROL lane (RISE): its time (SYNC / grid / START / LENGTH), CURVE, END, AMOUNT + the TARGETS it moves
                sync.set (param (k, Sync), "SYNC", "FREE = START + LENGTH in ms, BPM = a grid value (RISE 1/4 @ 75 %), NOTE = rises over LENGTH, the note-off is the END, LANE = the window of another lane (TAIL SYNC)"); show (sync);
                if (sm == Bpm) { div.set (param (k, SyncDiv), {}, "the grid value of the rise (on the tempo)"); show (div); }
                if (sm == LaneSync) { syncLane.set (param (k, SyncLane), {}, "the lane whose time window the rise follows (e.g. the TAIL)"); show (syncLane); }
                ctlCurve.set (ctl (k, CtlCurve), "CURVE", "the shape of the rise: LINEAR / EXPONENTIAL (slow, then fast) / LOGARITHMIC (fast, then slow) / S-CURVE"); show (ctlCurve);
                ctlEnd.set (ctl (k, CtlEnd), "END", "after the window: HOLD = stays at the top, RELEASE = falls back over RELEASE, DROP = back at once"); show (ctlEnd);
                std::vector<std::pair<int, const char*>> cd { { ctl (k, CtlAmount), "AMOUNT" }, { param (k, Start), "START" } };
                if (sm == Free || sm == Note) cd.push_back ({ param (k, Length), sm == Note ? "RISE" : "LEN" });
                if (sm == Bpm) cd.push_back ({ param (k, SyncStart), "SYNC %" });
                if (f.idx (ctl (k, CtlEnd)) == EndRelease) cd.push_back ({ param (k, Release), "REL" });
                static const char* tips[] { "how far the lane moves its targets (0 = not at all, 100 % = all the way to their MIN / MAX)",
                                            "an offset on the kick's time before the window (ms)", "the rise time (ms)", "where in the grid value the rise begins (75 % of 1/4 = the last 1/16)",
                                            "how long it falls back after the END (ms)" };
                for (size_t i = 0; i < cd.size(); ++i)
                {
                    const int fi = cd[i].first == ctl (k, CtlAmount) ? 0 : cd[i].first == param (k, Start) ? 1 : cd[i].first == param (k, Length) ? 2 : cd[i].first == param (k, SyncStart) ? 3 : 4;
                    knobs[i]->set (cd[i].first, cd[i].second, col, tips[fi], false);
                    knobs[i]->setVisible (true);
                }
                ctrl.rebind();
                resized(); repaint();
                return;
            }
            source.set (param (k, Source), {}, "the generator of the lane: SINE / TRIANGLE / SAW / SQUARE / NOISE / SAMPLE (the character comes from PITCH, AMP and FX)"); show (source);
            struct D { int id; const char* label; const char* tip; bool bip; };
            std::vector<D> d;
            const auto tuneTip = "shifts the whole lane in semitones (the spec's snare +14 st)";
            switch (tabs.selected)
            {
                case 0:   // SOURCE
                {
                    d = { { src (k, Tune), "TUNE", tuneTip, true }, { src (k, Fine), "FINE", "fine tuning in cents", true } };
                    if (type == Sine)   d.push_back ({ src (k, Tone), "SHAPE", "50 % = a pure sine, left = towards a triangle, right = driven (warmer)", false });
                    if (type == Square) d.push_back ({ src (k, Tone), "WIDTH", "the pulse width (50 % = a square, sides = thinner, nasal)", false });
                    if (type == Noise)
                    {
                        noiseType.set (src (k, NoiseType), {}, "WHITE / PINK noise"); show (noiseType);
                        d.push_back ({ src (k, NoiseFreq), "FREQ", "the colour (WIDTH 0 = a low-pass here) or the band's centre", false });
                        d.push_back ({ src (k, NoiseWidth), "WIDTH", "0 = a low-pass, up = a narrower band", false });
                    }
                    if (type == Sample)
                    {
                        show (load);
                        d.push_back ({ src (k, SmpStart), "START", "where in the sample the lane begins", false });
                        track.set (src (k, SmpTrack), "TRACK", col, "on = the sample follows the MIDI note + pitch engine from its ROOT, off = as recorded (+ TUNE)"); show (track);
                        rev.set (src (k, SmpReverse), "REV", col, "plays the sample backwards"); show (rev);
                        if (f.on (src (k, SmpTrack))) { root.set (src (k, SmpRoot), "ROOT", "the note the sample is recorded at"); show (root); }
                    }
                    break;
                }
                case 1:   // LANE
                    d = { { param (k, Level), "VOL", "the lane's volume", false }, { param (k, Pan), "PAN", "left / right", true },
                          { param (k, Start), "START", "when the lane begins on the kick (ms)", false } };
                    if (sm == Free) d.push_back ({ param (k, Length), "LEN", "how long the lane plays before its release (ms)", false });
                    if (sm == Bpm)  d.push_back ({ param (k, SyncStart), "SYNC %", "where in the grid value the lane begins (RISE 1/4 @ 75 %)", false });
                    d.push_back ({ param (k, Phase), "PHASE", "the start phase of the waveform", false });
                    d.push_back ({ lane::sp (k, lane::Send), "SEND", "how much of the lane goes into the SPACE reverb (KICK PROCESSING 5)", false });
                    d.push_back ({ lane::sp (k, lane::Width), "WIDTH", "stereo width of the lane above ~150 Hz (0 = mono; the mono sum never changes)", false });
                    sync.set (param (k, Sync), "SYNC", "FREE = START + LENGTH in ms, BPM = a grid value, NOTE = until the key is released, LANE = follows another lane"); show (sync);
                    if (sm == Bpm) { div.set (param (k, SyncDiv), {}, "the grid value of a BPM lane"); show (div); }
                    if (sm == LaneSync) { syncLane.set (param (k, SyncLane), {}, "the lane whose time this lane follows"); show (syncLane); }
                    pol.set (param (k, Polarity), "INV", col, "flips the lane's waveform (phase 180)"); show (pol);
                    break;
                case 2:   // PITCH
                {
                    d = { { param (k, PStart), "START", "the pitch at the beginning, semitones above the end", false }, { param (k, PEnd), "END", "where the pitch lands, semitones from the note", true } };
                    if (f.idx (src (k, PSync)) == 0) d.push_back ({ param (k, PTime), "TIME", "how long the pitch falls", false });
                    d.push_back ({ lx (k, PHold), "HOLD", "the start pitch is held this long before the drop (the tok)", false });
                    d.push_back ({ param (k, PCurve), "CURVE", "the steepness of the SHAPE", false });
                    d.push_back ({ param (k, PRange), "DROP", "PITCH DROP: how much of the fall START -> END is used (0 = no drop, 100 % = as set, 200 % = double)", false });
                    pmode.set (param (k, PMode), {}, "FOLLOW MIDI = the lane plays the MIDI note, CONSTANT KEY = always the same note"); show (pmode);
                    if (f.idx (param (k, PMode)) == 1) { key.set (param (k, Key), {}, "the note of a CONSTANT KEY lane"); show (key); }
                    pshape.set (src (k, PShape), "SHAPE", "FALL / S-CURVE / SLOW START (holds, then drops) / TWO STAGE (a fast drop + a slow rest) / LINEAR (straight in semitones)"); show (pshape);
                    psync.set (src (k, PSync), "TIME", "the pitch time: FREE (the TIME knob), the lane's length, or a BPM grid value"); show (psync);
                    break;
                }
                case 4:   // FX = the processing chain
                {
                    chain.rebind();
                    const int st = chain.stage;
                    if (st == 0)
                        d = { { proc (k, PeqLow), "LOW", "low shelf at 100 Hz", true }, { proc (k, PeqFreq), "FREQ", "the mid band's frequency", false },
                              { proc (k, PeqGain), "GAIN", "the mid band's boost / cut", true }, { proc (k, PeqQ), "Q", "the mid band's width (up = narrower)", false },
                              { proc (k, PeqHigh), "HIGH", "high shelf at 5 kHz", true } };
                    else if (st == 1)
                    {
                        // the DISTORTION MODULE (3 stages): the DRIVE of every stage that is ON here, everything else in its editor
                        show (distEdit);
                        for (int ds = 0; ds < g4::dist::numStages; ++ds)
                            if (f.on (g4::dist::stage (k, ds, g4::dist::SOn)))
                            {
                                static const char* dl[] { "1 DRIVE", "2 DRIVE", "3 DRIVE" };
                                d.push_back ({ g4::dist::stage (k, ds, g4::dist::SDrive), dl[ds], "the DRIVE of this stage (TYPE, INPUT, MIX, OUTPUT, SYMMETRY, BIAS, filters: EDIT)", false });
                            }
                    }
                    else
                        d = { { proc (k, ClCeil), "CEILING", "the highest peak the lane lets through", false }, { proc (k, ClSoft), "KNEE", "0 = hard clip, up = rounder", false } };
                    break;
                }
                default:  // AMP
                    d = { { param (k, Attack), "ATK", "attack", false }, { param (k, Hold), "HOLD", "hold at full level", false }, { param (k, Decay), "DEC", "decay to the sustain level", false },
                          { param (k, Sustain), "SUS", "the level held until the lane's END", false }, { param (k, Release), "REL", "the fade after the lane's END", false } };
            }
            for (size_t i = 0; i < d.size() && i < knobs.size(); ++i)
            {
                knobs[i]->set (d[i].id, d[i].label, col, d[i].tip, d[i].bip);
                knobs[i]->setVisible (true);
            }
            resized(); repaint(); graph.repaint();
        }
        void resized() override
        {
            int x = 14 + 4 + 10 + nameW() + 12;
            for (auto* c : { &source, &noiseType, &sync, &div, &syncLane, &ctlCurve, &ctlEnd, &pmode, &key, &pshape, &psync, &root })
                if (c->isVisible()) { c->setBounds (x, 12, c->preferredWidth(), 26); x += c->getWidth() + 8; }
            if (load.isVisible())
            {
                load.setBounds (x, 12, 62, 26); x += 70;
                smpNameX = x; x += juce::jmin (180, (int) juce::GlyphArrangement::getStringWidth (ba (12.f), sampleText()) + 12);
            }
            if (distEdit.isVisible()) { distEdit.setBounds (x, 12, 150, 26); x += 158; }
            for (auto* t : { &pol, &track, &rev }) if (t->isVisible()) { t->setBounds (x, 15, t == &pol ? 34 : 48, 20); x += t->getWidth() + 6; }
            const int tw = tabs.preferredWidth();
            tabs.setBounds (getWidth() - 14 - tw, 11, tw, 28);
            const int top = 50, bh = getHeight() - top - 12;
            const int gx = 14 + 4 * 78 + 3 * 4 + 16;
            graph.setBounds (gx, top, getWidth() - 14 - gx, bh);
            if (ctrl.isVisible())
            {
                const int gy2 = top + (bh - (2 * 86 + 4)) / 2;
                for (size_t i = 0; i < knobs.size(); ++i) knobs[i]->setBounds (14 + (int) (i % 3) * 82, gy2 + (int) (i / 3) * 90, 78, 86);
                const int cx = 14 + 3 * 82 + 14;
                ctrl.setBounds (cx, top, getWidth() - 14 - cx, bh);
                return;
            }
            if (chain.isVisible())
            {
                chain.setBounds (14, top, 620, bh);
                const int ky = top + (bh - 86) / 2;
                for (size_t i = 0; i < knobs.size(); ++i) knobs[i]->setBounds (14 + 620 + 24 + (int) i * 82, ky, 78, 86);
                return;
            }
            const int gy = top + (bh - (2 * 86 + 4)) / 2;
            for (size_t i = 0; i < knobs.size(); ++i) knobs[i]->setBounds (14 + (int) (i % 4) * 82, gy + (int) (i / 4) * 90, 78, 86);
        }
        juce::String sampleText() const
        {
            const auto n = view.selected >= 0 ? view.proc.samples.name (view.selected) : juce::String();
            return n.isNotEmpty() ? n : juce::String ("drop a WAV here");
        }
        juce::String title() const { return view.selected >= 0 ? view.name (view.selected).toUpperCase() : juce::String(); }
        int nameW() const { return title().isEmpty() ? 0 : (int) juce::GlyphArrangement::getStringWidth (mi (11.f), title()) + 4; }
        void paint (juce::Graphics& g) override
        {
            using namespace juce;
            panel (g, getLocalBounds().toFloat());
            if (view.selected < 0)
            {
                g.setFont (mi (9.f)); g.setColour (C::faint);
                g.drawText ("SELECT A LANE", getLocalBounds(), Justification::centred, false);
                return;
            }
            g.setColour (view.colour (view.selected)); g.fillRoundedRectangle (14.f, 14.f, 4.f, 22.f, 2.f);
            g.setFont (mi (11.f)); g.setColour (C::text);
            g.drawText (title(), 28, 12, nameW() + 10, 26, Justification::centredLeft, false);
            if (load.isVisible())
            {
                g.setFont (ba (12.f)); g.setColour (view.proc.samples.name (view.selected).isNotEmpty() ? C::text3 : C::faint);
                g.drawText (sampleText(), smpNameX, 12, 180, 26, Justification::centredLeft, true);
            }
        }
        void refreshGraph() { graph.repaint(); if (chain.isVisible()) chain.repaint(); if (ctrl.isVisible()) ctrl.repaint(); }
        void openDist()
        {
            const int k = view.selected; if (k < 0) return;
            juce::CallOutBox::launchAsynchronously (std::make_unique<DistEditor> (view.proc, k, view.colour (k), view.name (k)), distEdit.getScreenBounds(), nullptr);
        }
        void showTab (int t) { tabs.selected = t; rebind(); }
        void showStage (int st) { chain.stage = st; rebind(); }
    private:
        std::vector<juce::Component*> pills() { return { &source, &noiseType, &root, &sync, &div, &syncLane, &pmode, &key, &pshape, &psync, &ctlCurve, &ctlEnd, &pol, &track, &rev }; }
        View& view;
        EnvGraph graph;
        ChainList chain;
        PillButton distEdit { "EDIT DISTORTION", "DISTORTION|opens the module: 3 stages, 13 types, INPUT / DRIVE / MIX / OUTPUT / SYMMETRY / BIAS, pre / post filters, oversampling, the drawn curve" };
        Choice source, noiseType, root, sync, div, syncLane, pmode, key, pshape, psync, ctlCurve, ctlEnd;
        Toggle pol, track, rev;
        ControlPanel ctrl;
        PillButton load { "LOAD", "SAMPLE|load a WAV / AIFF / FLAC into this lane (or drop a file on the lane)" };
        Tabs tabs;
        int smpNameX = 0;
        std::array<std::unique_ptr<Knob>, 8> knobs;
    };
}
