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
                     f[param (k, PStart)], f[param (k, PEnd)], juce::jmax (1.f, f[param (k, PTime)]), f[param (k, PCurve)], f[param (k, PRange)] };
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
                const float st = l.pE + l.pR * (l.pS - l.pE) * dsp::pitchFall (ms / l.pT, l.pC);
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
                case HPT: ids = { param (k, PTime), param (k, PEnd) }; break;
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
                case HPT: view.set (param (k, PTime), juce::jlimit (1.f, 2000.f, ms)); view.set (param (k, PEnd), juce::jlimit (-48.f, 48.f, std::round (stOf (e.position.y)))); break;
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

    class LaneDock : public juce::Component, private juce::AsyncUpdater
    {
    public:
        explicit LaneDock (View& v) : view (v), graph (v), source (v.proc), pmode (v.proc), key (v.proc), sync (v.proc), div (v.proc), syncLane (v.proc), pol (v.proc)
        {
            for (auto* c : std::initializer_list<juce::Component*> { &graph, &source, &pmode, &key, &sync, &div, &syncLane, &pol, &tabs }) addAndMakeVisible (c);
            for (auto& k : knobs) { k = std::make_unique<Knob> (v.proc, 44); addAndMakeVisible (*k); }
            tabs.items = { "LANE", "PITCH", "AMP" };
            tabs.onChange = [this] (int) { rebind(); };
            for (auto* c : { &source, &pmode, &sync }) c->onChange = [this] { triggerAsyncUpdate(); };
        }
        void rebind()
        {
            using namespace lane;
            const int k = view.selected;
            const bool has = k >= 0;
            for (auto* c : std::initializer_list<juce::Component*> { &source, &pmode, &key, &sync, &div, &syncLane, &pol, &tabs, &graph }) c->setVisible (has);
            for (auto& kn : knobs) kn->setVisible (false);
            if (! has) { repaint(); return; }
            const auto col = view.colour (k);
            source.set (param (k, Source), {}, "the sound of the lane (909 / BD / HYBRID / NOISE / SAMPLE come in build stage 3)");
            pmode.set (param (k, PMode), {}, "FOLLOW MIDI = the lane plays the MIDI note, CONSTANT KEY = always the same note");
            key.set (param (k, Key), {}, "the note of a CONSTANT KEY lane");
            sync.set (param (k, Sync), "SYNC", "FREE = START + LENGTH in ms, BPM = a grid value, NOTE = until the key is released, LANE = follows another lane");
            div.set (param (k, SyncDiv), {}, "the grid value of a BPM lane");
            syncLane.set (param (k, SyncLane), {}, "the lane whose time this lane follows");
            pol.set (param (k, Polarity), "INV", col, "flips the lane's waveform (phase 180)");
            key.setVisible (view.frame.idx (param (k, PMode)) == 1);
            const int sm = view.frame.idx (param (k, Sync));
            div.setVisible (sm == Bpm); syncLane.setVisible (sm == LaneSync);
            struct D { int field; const char* label; const char* tip; bool bip; };
            std::vector<D> d;
            if (tabs.selected == 0)
            {
                d = { { Level, "VOL", "the lane's volume", false }, { Pan, "PAN", "left / right", true },
                      { Start, "START", "when the lane begins on the kick (ms)", false } };
                if (sm == Free) d.push_back ({ Length, "LEN", "how long the lane plays before its release (ms)", false });
                if (sm == Bpm)  d.push_back ({ SyncStart, "SYNC %", "where in the grid value the lane begins (RISE 1/4 @ 75 %)", false });
                d.push_back ({ Phase, "PHASE", "the start phase of the waveform", false });
            }
            else if (tabs.selected == 1)
                d = { { PStart, "START", "the pitch at the beginning, semitones above the end", false }, { PEnd, "END", "where the pitch lands, semitones from the note", true },
                      { PTime, "TIME", "how long the pitch falls", false }, { PCurve, "CURVE", "0 = straight, 50 % = exponential, 100 % = very fast drop", false },
                      { PRange, "RANGE", "scales the whole pitch fall (0 = none, 100 % = as set, 200 % = double)", false } };
            else
                d = { { Attack, "ATK", "attack", false }, { Hold, "HOLD", "hold at full level", false }, { Decay, "DEC", "decay to the sustain level", false },
                      { Sustain, "SUS", "the level held until the lane's END", false }, { Release, "REL", "the fade after the lane's END", false } };
            for (size_t i = 0; i < d.size() && i < knobs.size(); ++i)
            {
                knobs[i]->set (param (k, d[i].field), d[i].label, col, d[i].tip, d[i].bip);
                knobs[i]->setVisible (true);
            }
            resized(); repaint(); graph.repaint();
        }
        void resized() override
        {
            int x = 14 + 4 + 10 + nameW() + 12;
            for (auto* c : { &source, &pmode, &key, &sync, &div, &syncLane })
                if (c->isVisible()) { c->setBounds (x, 12, c->preferredWidth(), 26); x += c->getWidth() + 8; }
            pol.setBounds (x, 15, 34, 20);
            const int tw = tabs.preferredWidth();
            tabs.setBounds (getWidth() - 14 - tw, 11, tw, 28);
            const int top = 50, bh = getHeight() - top - 12;
            const int gx = 14 + 4 * 78 + 3 * 4 + 16;
            graph.setBounds (gx, top, getWidth() - 14 - gx, bh);
            const int gy = top + (bh - (2 * 74 + 10)) / 2;
            for (size_t i = 0; i < knobs.size(); ++i) knobs[i]->setBounds (14 + (int) (i % 4) * 82, gy + (int) (i / 4) * 84, 78, 74);
        }
        int nameW() const { return view.selected < 0 ? 0 : (int) juce::GlyphArrangement::getStringWidth (mi (11.f), view.name (view.selected).toUpperCase()) + 4; }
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
            g.drawText (view.name (view.selected).toUpperCase(), 28, 12, nameW() + 10, 26, Justification::centredLeft, false);
        }
        void refreshGraph() { graph.repaint(); }
    private:
        void handleAsyncUpdate() override { rebind(); }
        View& view;
        EnvGraph graph;
        Choice source, pmode, key, sync, div, syncLane;
        Toggle pol;
        Tabs tabs;
        std::array<std::unique_ptr<Knob>, 8> knobs;
    };
}
