#pragma once
// =====================================================================
//  4GE v1.0 - KICK screen, part 2 (mockup C2): the LANE DOCK under the lanes = the selected lane's controls (source, pitch mode,
//  sync, polarity, 3 tabs of knobs) + the ENVELOPE GRAPH (the AMP AHDSR filled in the lane colour, the PITCH curve in white; the
//  points are dragged: attack / hold / decay + sustain / release, pitch start / pitch time + end). GUI only.
// =====================================================================
#include "KickViews.h"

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
        static constexpr int numStages = 6;
        explicit ChainList (View& v) : view (v)
        {
            for (auto& t : ons) { t = std::make_unique<Toggle> (v.proc); addAndMakeVisible (*t); }
            setTooltip ("PROCESSING|the lane's own chain, top to bottom. Click a row = its controls, ON = the stage works");
        }
        std::function<void (int)> onSelect;
        int stage = 1;
        static const char* stageName (int i) { static const char* n[] { "PRE EQ", "DISTORTION", "POST EQ", "DISTORTION 2", "ASYM DRIVE", "CLIPPER" }; return n[i]; }
        static int onField (int i) { using namespace lane; static const int f[] { PeqOn, D1On, PoqOn, D2On, AsOn, ClOn }; return f[i]; }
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
            auto dist = [&] (int base) { return Choices::distTypes()[f.idx (proc (k, base + 1))] + "  " + fmt (base + 2) + (v (base + 3) < 0.995f ? "  MIX " + fmt (base + 3) : juce::String()); };
            switch (i)
            {
                case 0: return eq (PeqOn);
                case 1: return dist (D1On);
                case 2: return eq (PoqOn);
                case 3: return dist (D2On);
                case 4: return fmt (AsDrive) + "  EVEN " + fmt (AsBias);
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

    // DRIVE ENGINE stages (stage 4 part 3) - the same row look as the lane chain; a click shows the stage's knobs in the dock
    class DriveList : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        static constexpr int numStages = 8;
        explicit DriveList (View& v) : view (v), d2 (v.proc), oc (v.proc)
        {
            addAndMakeVisible (d2); addAndMakeVisible (oc);
            d2.set (P::dvD2On, "ON", C::red, "turns DRIVE 2 on / off");
            oc.set (P::dvOutClip, "ON", C::red, "the last hard clip after the post EQ (flat tops back)");
            setTooltip ("DRIVE ENGINE|every DRIVE lane is summed first, then distorted TOGETHER through these stages (DRY lanes skip it)");
        }
        std::function<void (int)> onSelect;
        int stage = 1;
        static const char* stageName (int i) { static const char* n[] { "IN / PRE EQ", "DRIVE 1", "BETWEEN", "COMPRESSOR", "DRIVE 2", "ASYM / CLIP", "POST EQ", "OUT" }; return n[i]; }
        juce::String summary (int i) const
        {
            const auto& f = view.frame;
            auto fm = [&] (int id) { return formatValue (def (id), f[id]); };
            switch (i)
            {
                case 0: return "IN " + fm (P::dvIn) + "  LOW " + fm (P::dvLo) + "  " + fm (P::dvB1Hz) + " " + fm (P::dvB1Db) + "  " + fm (P::dvB2Hz) + " " + fm (P::dvB2Db) + "  HIGH " + fm (P::dvHi);
                case 1: return Choices::driveTypes()[f.idx (P::dvD1Type)] + "  " + fm (P::dvD1);
                case 2: return fm (P::dvBtwHz) + " " + fm (P::dvBtwDb) + (f[P::dvLp] < 19900.f ? "  LP " + fm (P::dvLp) : juce::String());
                case 3: return f[P::dvComp] > 0.001f ? fm (P::dvComp) + "  ATK " + fm (P::dvCompAtk) + "  REL " + fm (P::dvCompRel) : juce::String ("off");
                case 4: return Choices::driveTypes()[f.idx (P::dvD2Type)] + "  " + fm (P::dvD2);
                case 5: return "ASYM " + fm (P::dvAsym) + "  " + Choices::clipTypes()[f.idx (P::dvClipType)] + " " + fm (P::dvClip);
                case 6: return "CUT " + fm (P::dvCut) + "  BODY " + fm (P::dvBody) + "  " + fm (P::dvCrHz) + " " + fm (P::dvCrDb) + "  HIGH " + fm (P::dvPostHi);
                default: return fm (P::dvOut) + (f.on (P::dvOutClip) ? "  + CLIP" : "");
            }
        }
        juce::Rectangle<int> row (int i) const { const int h = getHeight() / numStages; return { 0, i * h, getWidth(), h - 3 }; }
        void resized() override
        {
            auto r4 = row (4), r7 = row (7);
            d2.setBounds (r4.getRight() - 44, r4.getCentreY() - 8, 36, 16); oc.setBounds (r7.getRight() - 44, r7.getCentreY() - 8, 36, 16);
        }
        void paint (juce::Graphics& g) override
        {
            using namespace juce;
            const bool on = view.frame.on (P::dvOn);
            for (int i = 0; i < numStages; ++i)
            {
                auto r = row (i).toFloat();
                const bool act = on && (i != 4 || view.frame.on (P::dvD2On)) && (i != 3 || view.frame[P::dvComp] > 0.001f);
                g.setColour (i == stage ? C::control.brighter (0.08f) : C::control.darker (0.15f)); g.fillRoundedRectangle (r, 4.f);
                if (i == stage) { g.setColour (C::red); g.fillRoundedRectangle (r.getX(), r.getY() + 3.f, 3.f, r.getHeight() - 6.f, 1.5f); }
                g.setFont (mi (7.5f)); g.setColour (act ? C::text : C::mute);
                g.drawText (stageName (i), (int) r.getX() + 12, (int) r.getY(), 120, (int) r.getHeight(), Justification::centredLeft, false);
                g.setFont (ba (11.f)); g.setColour (act ? C::text3 : C::faint);
                g.drawText (summary (i), (int) r.getX() + 132, (int) r.getY(), (int) r.getWidth() - 182, (int) r.getHeight(), Justification::centredLeft, true);
            }
        }
        void mouseDown (const juce::MouseEvent& e) override
        {
            for (int i = 0; i < numStages; ++i) if (row (i).contains (e.getPosition())) { stage = i; if (onSelect) onSelect (i); repaint(); }
        }
    private:
        View& view;
        Toggle d2, oc;
    };

    class LaneDock : public juce::Component
    {
    public:
        explicit LaneDock (View& v)
            : view (v), graph (v), chain (v), drives (v), dtype (v.proc), ctype (v.proc), bus (v.proc), dvOn (v.proc), source (v.proc), noiseType (v.proc), hybA (v.proc), hybB (v.proc), root (v.proc), sync (v.proc), div (v.proc), syncLane (v.proc),
              pmode (v.proc), key (v.proc), pshape (v.proc), psync (v.proc), pol (v.proc), track (v.proc), rev (v.proc)
        {
            for (auto* c : pills()) addChildComponent (c);
            addChildComponent (load);
            addAndMakeVisible (graph); addAndMakeVisible (tabs); addChildComponent (chain); addChildComponent (dtype);
            addChildComponent (drives); addChildComponent (ctype); addChildComponent (bus); addChildComponent (dvOn);
            chain.onSelect = [this] (int) { rebind(); };
            drives.onSelect = [this] (int) { rebind(); };
            for (auto& k : knobs) { k = std::make_unique<Knob> (v.proc, 44); addChildComponent (*k); }
            tabs.items = { "SOURCE", "LANE", "PITCH", "AMP", "FX" };
            tabs.onChange = [this] (int) { rebind(); };
            load.onClick = [this] { if (onLoad && view.selected >= 0) onLoad (view.selected); };
        }
        std::function<void (int)> onLoad;          // (the editor opens the file chooser)
        // DRIVE mode: the dock edits the DRIVE ENGINE (opened from KICK PROCESSING); selecting a lane leaves it
        bool driveMode = false;
        void showDrive() { driveMode = true; rebind(); }
        void leaveDrive() { driveMode = false; }

        // the values that change which controls are shown: the editor re-binds the dock when this changes
        juce::String layoutSig() const
        {
            using namespace lane;
            const int k = view.selected;
            if (driveMode) return "DRIVE/" + juce::String (drives.stage);
            if (k < 0) return "-";
            const auto& f = view.frame;
            return juce::String (k) + "/" + juce::String (tabs.selected) + "/" + juce::String (f.idx (param (k, Source))) + juce::String (f.idx (src (k, HybA))) + juce::String (f.idx (src (k, HybB)))
                 + juce::String (f.idx (src (k, NoiseType))) + juce::String ((int) f.on (src (k, SmpTrack))) + juce::String (f.idx (param (k, PMode))) + juce::String (f.idx (param (k, Sync)))
                 + juce::String (f.idx (src (k, PSync))) + "/" + juce::String (chain.stage) + "/" + view.proc.samples.name (k);
        }

        void rebind()
        {
            using namespace lane;
            const int k = view.selected;
            const bool has = k >= 0;
            for (auto* c : pills()) c->setVisible (false);
            load.setVisible (false);
            for (auto& kn : knobs) kn->setVisible (false);
            dtype.setVisible (false); ctype.setVisible (false); dvOn.setVisible (false); drives.setVisible (false);
            if (driveMode) { rebindDrive(); return; }
            const bool fx = has && tabs.selected == 4;
            tabs.setVisible (has); graph.setVisible (has && ! fx); chain.setVisible (fx);
            if (! has) { repaint(); return; }
            const auto& f = view.frame;
            const auto col = view.colour (k);
            const int type = f.idx (param (k, Source)), sm = f.idx (param (k, Sync));
            auto show = [] (juce::Component& c) { c.setVisible (true); };
            source.set (param (k, Source), {}, "the sound engine of the lane: SINE / 909 / BD / HYBRID / NOISE / SAMPLE"); show (source);
            struct D { int id; const char* label; const char* tip; bool bip; };
            std::vector<D> d;
            const auto tuneTip = "shifts the whole lane in semitones (the spec's snare +14 st)";
            switch (tabs.selected)
            {
                case 0:   // SOURCE
                {
                    d = { { src (k, Tune), "TUNE", tuneTip, true }, { src (k, Fine), "FINE", "fine tuning in cents", true } };
                    const bool hybNoise = type == Hybrid && (f.idx (src (k, HybA)) == HNoise || f.idx (src (k, HybB)) == HNoise);
                    if (type == Sine)  d.push_back ({ src (k, Tone), "SHAPE", "50 % = a pure sine, left = towards a triangle, right = driven (warmer)", false });
                    if (type == Tr909) { d.push_back ({ src (k, Tone), "SHAPE", "how much of the 909's rounded triangle + its drive", false }); d.push_back ({ src (k, Click), "CLICK", "the 909 attack click (noise tick + blip)", false }); }
                    if (type == Bd)    { d.push_back ({ src (k, Tone), "TONE", "the overtones of the drum (0 = a sine, up = knockier)", false }); d.push_back ({ src (k, Click), "CLICK", "the analog knock at the start", false }); }
                    if (type == Hybrid)
                    {
                        hybA.set (src (k, HybA), "A", "the first half of the HYBRID"); show (hybA);
                        hybB.set (src (k, HybB), "B", "the second half of the HYBRID"); show (hybB);
                        d.push_back ({ src (k, HybMix), "MIX", "0 = only A, 100 % = only B", false });
                        if (f.idx (src (k, HybA)) == H909 || f.idx (src (k, HybB)) == H909 || f.idx (src (k, HybA)) == HBd || f.idx (src (k, HybB)) == HBd)
                            d.push_back ({ src (k, Click), "CLICK", "the 909 / BD click of the hybrid", false });
                    }
                    if (type == Noise || hybNoise)
                    {
                        noiseType.set (src (k, NoiseType), {}, "WHITE / PINK noise, SNARE (2 drum modes on the pitch + noise), TONAL (noise on the pitch)"); show (noiseType);
                        const int nt = f.idx (src (k, NoiseType));
                        if (nt != Tonal) d.push_back ({ src (k, NoiseFreq), "FREQ", "WHITE / PINK: the colour (WIDTH 0) or the band's centre; SNARE: the noise band", false });
                        d.push_back ({ src (k, NoiseWidth), "WIDTH", nt == Tonal ? "how tonal (narrow) the noise on the pitch is" : "0 = a low-pass, up = a narrower band", false });
                        if (nt == Snare && type == Noise) d.push_back ({ src (k, Tone), "NOISE", "the share of noise vs the drum modes", false });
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
                    sync.set (param (k, Sync), "SYNC", "FREE = START + LENGTH in ms, BPM = a grid value, NOTE = until the key is released, LANE = follows another lane"); show (sync);
                    if (sm == Bpm) { div.set (param (k, SyncDiv), {}, "the grid value of a BPM lane"); show (div); }
                    if (sm == LaneSync) { syncLane.set (param (k, SyncLane), {}, "the lane whose time this lane follows"); show (syncLane); }
                    pol.set (param (k, Polarity), "INV", col, "flips the lane's waveform (phase 180)"); show (pol);
                    bus.set (lx (k, Bus), "BUS", "DRIVE = the lane goes through the DRIVE ENGINE together with the other DRIVE lanes, DRY = it stays clean beside it"); show (bus);
                    break;
                case 2:   // PITCH
                {
                    d = { { param (k, PStart), "START", "the pitch at the beginning, semitones above the end", false }, { param (k, PEnd), "END", "where the pitch lands, semitones from the note", true } };
                    if (f.idx (src (k, PSync)) == 0) d.push_back ({ param (k, PTime), "TIME", "how long the pitch falls", false });
                    d.push_back ({ lx (k, PHold), "HOLD", "the start pitch is held this long before the drop (the tok)", false });
                    d.push_back ({ param (k, PCurve), "CURVE", "the steepness of the SHAPE", false });
                    d.push_back ({ param (k, PRange), "RANGE", "scales the whole pitch fall (0 = none, 100 % = as set, 200 % = double)", false });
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
                    if (st == 0 || st == 2)
                    {
                        const int b = st == 0 ? PeqOn : PoqOn;
                        d = { { proc (k, b + 1), "LOW", "low shelf at 100 Hz", true }, { proc (k, b + 2), "FREQ", "the mid band's frequency", false },
                              { proc (k, b + 3), "GAIN", "the mid band's boost / cut", true }, { proc (k, b + 4), "Q", "the mid band's width (up = narrower)", false },
                              { proc (k, b + 5), "HIGH", "high shelf at 5 kHz", true } };
                    }
                    else if (st == 1 || st == 3)
                    {
                        const int b = st == 1 ? D1On : D2On;
                        dtype.set (proc (k, b + 1), {}, "SOFT CLIP (tanh) / HARD CLIP / SATURATION (cubic, warm) / WAVESHAPE (sine fold) / DRIVE (fuzz)"); show (dtype);
                        d = { { proc (k, b + 2), "DRIVE", "how hard the signal hits the shaper", false }, { proc (k, b + 3), "MIX", "dry / wet", false },
                              { proc (k, b + 4), "OUT", "the level after the stage", true } };
                    }
                    else if (st == 4)
                        d = { { proc (k, AsDrive), "DRIVE", "how hard the asymmetric shaper is hit", false }, { proc (k, AsBias), "EVEN", "the asymmetry = even harmonics (0 = symmetric)", false },
                              { proc (k, AsOut), "OUT", "the level after the stage", true } };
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
        void rebindDrive()
        {
            tabs.setVisible (false); graph.setVisible (false); chain.setVisible (false);
            drives.setVisible (true);
            dvOn.set (P::dvOn, "ON", C::red, "the DRIVE ENGINE on / off (off = the lanes sum clean, as before)"); dvOn.setVisible (true);
            struct D { int id; const char* label; const char* tip; bool bip; };
            std::vector<D> d;
            switch (drives.stage)
            {
                case 0: d = { { P::dvIn, "IN", "the level into the engine (more = harder everywhere)", true }, { P::dvLo, "LOW", "low shelf 120 Hz before the drive", true },
                              { P::dvB1Hz, "B1 FREQ", "bell 1 frequency (the punch / body area)", false }, { P::dvB1Db, "B1 GAIN", "bell 1 boost / cut", true }, { P::dvB1Q, "B1 Q", "bell 1 width", false },
                              { P::dvB2Hz, "B2 FREQ", "bell 2 frequency (the scream / crunch area)", false }, { P::dvB2Db, "B2 GAIN", "bell 2 boost / cut", true }, { P::dvHi, "HIGH", "high shelf 4 kHz before the drive", true } }; break;
                case 1: dtype.set (P::dvD1Type, {}, "TUBE (asymmetric, warm) / SOFT / HARD / FUZZ / FOLD"); dtype.setVisible (true);
                        d = { { P::dvD1, "DRIVE 1", "how hard the summed kick hits the first shaper", false } }; break;
                case 2: d = { { P::dvBtwHz, "FREQ", "the EQ bell between the drives", false }, { P::dvBtwDb, "GAIN", "its boost / cut", true }, { P::dvLp, "LOW-PASS", "darkens before drive 2 (gabber / millennium)", false } }; break;
                case 3: d = { { P::dvComp, "AMOUNT", "evens the level before drive 2 (0 = off)", false }, { P::dvCompAtk, "ATTACK", "slow = the punch passes untouched", false }, { P::dvCompRel, "RELEASE", "how fast it lets go", false } }; break;
                case 4: dtype.set (P::dvD2Type, {}, "TUBE / SOFT / HARD / FUZZ / FOLD"); dtype.setVisible (true);
                        d = { { P::dvD2, "DRIVE 2", "the second shaper (turn it on in its row)", false } }; break;
                case 5: ctype.set (P::dvClipType, {}, "HARD / SOFT / FOLD"); ctype.setVisible (true);
                        d = { { P::dvAsym, "ASYM", "bias before the clip = even harmonics (fatter, pierdzący)", false }, { P::dvClip, "CLIP", "drive into the clipper", false } }; break;
                case 6: d = { { P::dvCut, "LOW CUT", "removes the rumble / DC after the clip", false }, { P::dvBody, "BODY", "120 Hz after the clip", true },
                              { P::dvCrHz, "CRUNCH F", "the crunch band", false }, { P::dvCrDb, "CRUNCH", "its boost / cut", true }, { P::dvPostHi, "HIGH", "high shelf 8 kHz after the clip", true } }; break;
                default: d = { { P::dvOut, "OUT", "the engine's output level (turn OUT CLIP on in its row)", true } };
            }
            for (size_t i = 0; i < d.size() && i < knobs.size(); ++i) { knobs[i]->set (d[i].id, d[i].label, C::red, d[i].tip, d[i].bip); knobs[i]->setVisible (true); }
            resized(); repaint();
        }
        void resized() override
        {
            int x = 14 + 4 + 10 + nameW() + 12;
            if (dvOn.isVisible()) { dvOn.setBounds (x, 15, 38, 20); x += 46; }
            for (auto* c : { &source, &noiseType, &hybA, &hybB, &sync, &div, &syncLane, &pmode, &key, &pshape, &psync, &root, &dtype, &ctype, &bus })
                if (c->isVisible()) { c->setBounds (x, 12, c->preferredWidth(), 26); x += c->getWidth() + 8; }
            if (load.isVisible())
            {
                load.setBounds (x, 12, 62, 26); x += 70;
                smpNameX = x; x += juce::jmin (180, (int) juce::GlyphArrangement::getStringWidth (ba (12.f), sampleText()) + 12);
            }
            for (auto* t : { &pol, &track, &rev }) if (t->isVisible()) { t->setBounds (x, 15, t == &pol ? 34 : 48, 20); x += t->getWidth() + 6; }
            const int tw = tabs.preferredWidth();
            tabs.setBounds (getWidth() - 14 - tw, 11, tw, 28);
            const int top = 50, bh = getHeight() - top - 12;
            const int gx = 14 + 4 * 78 + 3 * 4 + 16;
            graph.setBounds (gx, top, getWidth() - 14 - gx, bh);
            if (drives.isVisible())
            {
                drives.setBounds (14, top, 400, bh);
                const int ky = top + (bh - 74) / 2;
                for (size_t i = 0; i < knobs.size(); ++i) knobs[i]->setBounds (14 + 400 + 18 + (int) i * 80, ky, 78, 74);
                return;
            }
            if (chain.isVisible())
            {
                chain.setBounds (14, top, 620, bh);
                const int ky = top + (bh - 74) / 2;
                for (size_t i = 0; i < knobs.size(); ++i) knobs[i]->setBounds (14 + 620 + 24 + (int) i * 82, ky, 78, 74);
                return;
            }
            const int gy = top + (bh - (2 * 74 + 10)) / 2;
            for (size_t i = 0; i < knobs.size(); ++i) knobs[i]->setBounds (14 + (int) (i % 4) * 82, gy + (int) (i / 4) * 84, 78, 74);
        }
        juce::String sampleText() const
        {
            const auto n = view.selected >= 0 ? view.proc.samples.name (view.selected) : juce::String();
            return n.isNotEmpty() ? n : juce::String ("drop a WAV here");
        }
        juce::String title() const { return driveMode ? juce::String ("DRIVE ENGINE") : view.selected >= 0 ? view.name (view.selected).toUpperCase() : juce::String(); }
        int nameW() const { return title().isEmpty() ? 0 : (int) juce::GlyphArrangement::getStringWidth (mi (11.f), title()) + 4; }
        void paint (juce::Graphics& g) override
        {
            using namespace juce;
            panel (g, getLocalBounds().toFloat());
            if (view.selected < 0 && ! driveMode)
            {
                g.setFont (mi (9.f)); g.setColour (C::faint);
                g.drawText ("SELECT A LANE", getLocalBounds(), Justification::centred, false);
                return;
            }
            g.setColour (driveMode ? C::red : view.colour (view.selected)); g.fillRoundedRectangle (14.f, 14.f, 4.f, 22.f, 2.f);
            g.setFont (mi (11.f)); g.setColour (C::text);
            g.drawText (title(), 28, 12, nameW() + 10, 26, Justification::centredLeft, false);
            if (load.isVisible())
            {
                g.setFont (ba (12.f)); g.setColour (view.proc.samples.name (view.selected).isNotEmpty() ? C::text3 : C::faint);
                g.drawText (sampleText(), smpNameX, 12, 180, 26, Justification::centredLeft, true);
            }
        }
        void refreshGraph() { graph.repaint(); if (chain.isVisible()) chain.repaint(); if (drives.isVisible()) drives.repaint(); }
        void showTab (int t) { tabs.selected = t; rebind(); }
    private:
        std::vector<juce::Component*> pills() { return { &bus, &source, &noiseType, &hybA, &hybB, &root, &sync, &div, &syncLane, &pmode, &key, &pshape, &psync, &pol, &track, &rev }; }
        View& view;
        EnvGraph graph;
        ChainList chain;
        DriveList drives;
        Choice dtype, ctype, bus;
        Toggle dvOn;
        Choice source, noiseType, hybA, hybB, root, sync, div, syncLane, pmode, key, pshape, psync;
        Toggle pol, track, rev;
        PillButton load { "LOAD", "SAMPLE|load a WAV / AIFF / FLAC into this lane (or drop a file on the lane)" };
        Tabs tabs;
        int smpNameX = 0;
        std::array<std::unique_ptr<Knob>, 8> knobs;
    };
}
