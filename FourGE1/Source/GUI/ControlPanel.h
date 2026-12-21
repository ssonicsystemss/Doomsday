#pragma once
// =====================================================================
//  4GE v1.0 - the CONTROL lane's dock panel (FourGE/CONTROL_LANES.md): the lane's value over the kick's time (its rise in the
//  window, then HOLD / RELEASE / DROP) + its TARGETS = the knobs it moves: LANE / MODULE / PARAMETER, MIN, MAX, AMOUNT, INV, ON,
//  remove; + ADD TARGET (the same knob menu as the macro editor). Edits the state child CTRLS through the processor (one gesture =
//  one undo step). GUI only: no DSP (the curve is drawn with the engine's own controlValue()).
// =====================================================================
#include "KickViews.h"

namespace g4::ui
{
    class ControlPanel : public juce::Component, private juce::ValueTree::Listener, private juce::AsyncUpdater
    {
    public:
        explicit ControlPanel (View& v) : view (v)
        {
            add.onClick = [this] { addMenu(); };
            addAndMakeVisible (add);
            addAndMakeVisible (list);
            list.setViewedComponent (&rows, false);
            list.setScrollBarsShown (true, false);
            view.proc.apvts.state.addListener (this);
        }
        ~ControlPanel() override { view.proc.apvts.state.removeListener (this); }

        void rebind() { rebuildRows(); repaint(); }
        static constexpr int graphH = 58, headH = 22, rowH = 24;

        void resized() override
        {
            add.setBounds (getWidth() - 132, graphH + 6, 132, 20);
            list.setBounds (0, graphH + 6 + headH + 12, getWidth(), getHeight() - (graphH + 6 + headH + 12));
            layoutRows();
        }
        void paint (juce::Graphics& g) override
        {
            using namespace juce;
            const int k = view.selected;
            if (k < 0) return;
            const auto col = view.colour (k);
            // the value over the kick's time
            auto a = Rectangle<float> (0.f, 0.f, (float) getWidth(), (float) graphH);
            g.setColour (C::graph); g.fillRoundedRectangle (a, 6.f);
            g.setColour (C::rowLine); g.drawRoundedRectangle (a.reduced (0.5f), 6.f, 1.f);
            const auto w = view.window (k);
            const float span = juce::jmax (200.f, juce::jmin (4000.f, (w.openEnd ? w.startMs + view.frame[lane::param (k, lane::Length)] : w.endMs) * 1.35f + 40.f));
            auto xOf = [&] (float ms) { return a.getX() + 8.f + ms / span * (a.getWidth() - 16.f); };
            const float y0 = a.getBottom() - 14.f, hh = a.getHeight() - 22.f;
            g.setFont (mi (7.5f)); g.setColour (C::faint);
            for (float t = 0.f; t <= span; t += span > 1600.f ? 500.f : span > 700.f ? 200.f : 100.f)
            {
                g.setColour (Colour (0xff1a1c20)); g.fillRect (xOf (t), a.getY() + 4.f, 1.f, a.getHeight() - 8.f);
                g.setColour (C::faint); g.drawText (String (roundToInt (t)), Rectangle<float> (xOf (t) + 3.f, a.getBottom() - 12.f, 40.f, 10.f), Justification::centredLeft, false);
            }
            Path p;
            for (int i = 0; i <= 300; ++i)
            {
                const float ms = span * i / 300.f;
                const float v = dsp::mod::controlValue (view.frame, k, ms, view.beatMs(), view.beatMs());
                if (i == 0) p.startNewSubPath (xOf (ms), y0 - v * hh); else p.lineTo (xOf (ms), y0 - v * hh);
            }
            Path fill (p); fill.lineTo (xOf (span), y0); fill.lineTo (xOf (0.f), y0); fill.closeSubPath();
            g.setColour (col.withAlpha (0.16f)); g.fillPath (fill);
            g.setColour (col); g.strokePath (p, PathStrokeType (2.f));
            g.setColour (C::faint.withAlpha (0.7f));
            for (float x : { xOf (w.startMs), w.openEnd ? -1.f : xOf (w.endMs) })
                if (x >= 0.f) for (float y = a.getY() + 4.f; y < a.getBottom() - 14.f; y += 6.f) g.fillRect (x, y, 1.f, 3.f);
            // the list's head
            const int hy = graphH + 6;
            g.setFont (mi (9.f)); g.setColour (C::text);
            g.drawText ("TARGETS", 0, hy, 90, 22, Justification::centredLeft, false);
            g.setFont (ba (11.5f)); g.setColour (C::faint);
            g.drawText (rowItems.empty() ? String ("nothing yet: + ADD TARGET, or right-click any knob > Assign to control lane")
                                         : (w.openEnd ? String ("WINDOW ") + String (roundToInt (w.startMs)) + " ms .. NOTE OFF" : "WINDOW " + String (roundToInt (w.startMs)) + " .. " + String (roundToInt (w.endMs)) + " ms")
                                           + String ("  -  0 -> 100 % moves each knob from its own setting to MAX (INV = to MIN)"),
                        90, hy, getWidth() - 90 - 140, 22, Justification::centredLeft, true);
            g.setFont (mi (7.5f)); g.setColour (C::faint);
            for (auto& c : columns()) g.drawText (c.first, c.second.getStart(), hy + headH, c.second.getLength(), 10, Justification::centredLeft, false);
        }

    private:
        View& view;
        Pill add { "+ ADD TARGET", C::text3 };
        juce::Viewport list;
        juce::Component rows;
        struct Row;
        std::vector<std::unique_ptr<Row>> rowItems;

        static std::vector<std::pair<juce::String, juce::Range<int>>> columns()
        {
            return { { "ON", { 0, 34 } }, { "LANE", { 40, 150 } }, { "MODULE", { 150, 250 } }, { "PARAMETER", { 250, 370 } }, { "MIN", { 376, 456 } },
                     { "MAX", { 460, 540 } }, { "AMOUNT", { 544, 604 } }, { "INV", { 608, 644 } } };
        }

        struct Row : public juce::Component
        {
            Row (ControlPanel& p, juce::ValueTree t) : panel (p), a (std::move (t))
            {
                auto& proc = panel.view.proc;
                index = macros::indexOf (a["target"].toString());
                where = macros::describe (proc.apvts, index);
                auto* prm = index >= 0 ? dynamic_cast<juce::RangedAudioParameter*> (proc.apvts.getParameter (def (index).id)) : nullptr;
                if (prm != nullptr) range = prm->getNormalisableRange();
                auto begin = [&proc] { proc.step ("Edit control target"); };
                auto field = [&] (DragField& f, const char* prop, float defN, bool pct)
                {
                    f.onBegin = begin; f.defNorm = defN;
                    if (pct)
                    {
                        f.getNorm = [this, prop] { return (float) a.getProperty (prop, 1.f); };
                        f.setNorm = [this, prop] (float n) { a.setProperty (prop, n, &panel.view.proc.undo); };
                        f.text = [this, prop] { return juce::String (juce::roundToInt ((float) a.getProperty (prop, 1.f) * 100.f)) + " %"; };
                    }
                    else
                    {
                        f.getNorm = [this, prop] { return range.convertTo0to1 (juce::jlimit (range.start, range.end, (float) a.getProperty (prop, range.start))); };
                        f.setNorm = [this, prop] (float n) { a.setProperty (prop, range.convertFrom0to1 (n), &panel.view.proc.undo); };
                        f.text = [this, prop] { return formatValue (def (index), (float) a.getProperty (prop, range.start)); };
                    }
                    addAndMakeVisible (f);
                };
                if (index >= 0)
                {
                    field (mn, "min", 0.f, false); field (mx, "max", 1.f, false); field (amt, "amount", 1.f, true);
                    on.isOn = [this] { return (bool) a.getProperty ("on", true); };
                    on.onClick = [this] { panel.view.proc.step ("Control target on / off"); a.setProperty ("on", ! (bool) a.getProperty ("on", true), &panel.view.proc.undo); repaint(); };
                    inv.isOn = [this] { return (bool) a.getProperty ("invert", false); };
                    inv.onClick = [this] { panel.view.proc.step ("Control target invert"); a.setProperty ("invert", ! (bool) a.getProperty ("invert", false), &panel.view.proc.undo); repaint(); };
                    addAndMakeVisible (on); addAndMakeVisible (inv);
                }
                del.onClick = [this] { juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<ControlPanel> (&panel), t = a] { if (safe != nullptr) safe->view.proc.ctrlUnassign (t); }); };
                addAndMakeVisible (del);
            }
            void resized() override
            {
                auto c = columns();
                auto at = [&] (int i) { return juce::Rectangle<int> (c[(size_t) i].second.getStart(), 2, c[(size_t) i].second.getLength(), getHeight() - 4); };
                on.setBounds (at (0).reduced (0, 2)); mn.setBounds (at (4)); mx.setBounds (at (5)); amt.setBounds (at (6)); inv.setBounds (at (7).reduced (0, 2));
                del.setBounds (650, 4, 26, getHeight() - 8);
            }
            void paint (juce::Graphics& g) override
            {
                using namespace juce;
                g.setColour (C::rowLine); g.drawHorizontalLine (getHeight() - 1, 0.f, (float) getWidth());
                auto c = columns();
                auto cell = [&] (int i) { return Rectangle<int> (c[(size_t) i].second.getStart(), 0, c[(size_t) i].second.getLength() - 6, getHeight()); };
                if (index < 0)
                {
                    g.setFont (ba (12.f)); g.setColour (C::red);
                    g.drawText ("MISSING: " + a["target"].toString() + " (ignored)", Rectangle<int> (40, 0, 500, getHeight()), Justification::centredLeft, false);
                    return;
                }
                const bool live = (bool) a.getProperty ("on", true);
                if (where.slot >= 0) { g.setColour (panel.view.colour (where.slot)); g.fillRoundedRectangle (cell (1).toFloat().withWidth (3.f).reduced (0.f, 7.f), 1.f); }
                g.setFont (ba (12.f)); g.setColour (live ? C::text : C::faint);
                g.drawText (where.lane, cell (1).withTrimmedLeft (8), Justification::centredLeft, true);
                g.setColour (live ? C::text3 : C::faint); g.drawText (where.module, cell (2), Justification::centredLeft, true);
                g.setColour (live ? C::text2 : C::faint); g.drawText (where.param, cell (3), Justification::centredLeft, true);
            }
            ControlPanel& panel;
            juce::ValueTree a;
            int index = -1;
            macros::Where where;
            juce::NormalisableRange<float> range;
            DragField mn, mx, amt;
            Pill on { "ON", C::text3 }, inv { "INV", C::text3 }, del { "X", C::red };
        };

        void rebuildRows()
        {
            rowItems.clear();
            const int k = view.selected;
            if (k >= 0)
                for (auto& t : controls::assigns (view.proc.apvts, k))
                {
                    auto r = std::make_unique<Row> (*this, t);
                    r->on.col = r->inv.col = r->mn.col = r->mx.col = r->amt.col = view.colour (k);
                    rows.addAndMakeVisible (*r);
                    rowItems.push_back (std::move (r));
                }
            layoutRows(); repaint();
        }
        void layoutRows()
        {
            const int w = juce::jmax (100, list.getWidth() - 10);
            rows.setSize (w, juce::jmax (10, (int) rowItems.size() * rowH));
            for (size_t i = 0; i < rowItems.size(); ++i) rowItems[i]->setBounds (0, (int) i * rowH, w, rowH);
        }
        void addMenu()
        {
            const int k = view.selected;
            if (k < 0) return;
            auto& s = view.proc.apvts;
            auto menu = MacroEditor::paramMenu (s, [k] (int id) { return MacroEditor::offered (id) && controls::assignable (k, id); },
                                                [&s, k] (int id) { return controls::find (s, k, id).isValid(); }, k);
            juce::Component::SafePointer<ControlPanel> safe (this);
            menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&add), [safe, k] (int r)
            {
                if (safe == nullptr || r <= 0) return;
                safe->view.proc.ctrlAssign (k, r - 1);
            });
        }
        void handleAsyncUpdate() override { rebuildRows(); }
        void valueTreeChildAdded (juce::ValueTree& p, juce::ValueTree&) override { if (p.hasType (controls::tCtrls)) triggerAsyncUpdate(); }
        void valueTreeChildRemoved (juce::ValueTree& p, juce::ValueTree&, int) override { if (p.hasType (controls::tCtrls)) triggerAsyncUpdate(); }
        void valueTreeRedirected (juce::ValueTree&) override { triggerAsyncUpdate(); }
        void valueTreePropertyChanged (juce::ValueTree& t, const juce::Identifier&) override
        {
            if (t.getParent().hasType (controls::tCtrls)) for (auto& r : rowItems) r->repaint();
        }
    };
}
