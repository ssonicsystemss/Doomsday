#pragma once
// =====================================================================
//  4GE v1.0 - the MACRO EDITOR (owner spec FourGE/MACRO_SYSTEM.md 10): the 8 macros on the left (name, value, number of
//  assignments, BIPOLAR, ON), the selected macro's assignment list on the right: WHERE (lane) / MODULE / PARAMETER, MIN, MAX,
//  AMOUNT, CURVE, INVERT, ON, RESET, remove; + ADD PARAMETER (a menu of every knob a macro can move), SEARCH.
//  Edits the state child MACROS through the processor (every gesture = one undo step). GUI only: no DSP.
// =====================================================================
#include "LfoEditor.h"
#include <map>

namespace g4::ui
{
    // a value you drag left / right (or up / down); double-click = its default
    class DragField : public juce::Component
    {
    public:
        std::function<float()> getNorm; std::function<void (float)> setNorm; std::function<juce::String()> text; std::function<void()> onBegin;
        float defNorm = 0.f; juce::Colour col { C::amber };
        void paint (juce::Graphics& g) override
        {
            using namespace juce;
            auto b = getLocalBounds().toFloat().reduced (0.5f, 3.f);
            g.setColour (C::control); g.fillRoundedRectangle (b, 3.f);
            const float n = getNorm ? jlimit (0.f, 1.f, getNorm()) : 0.f;
            g.setColour (col.withAlpha (0.22f)); g.fillRoundedRectangle (b.withWidth (jmax (2.f, b.getWidth() * n)), 3.f);
            g.setColour (isMouseOver() ? C::faint : C::controlEdge); g.drawRoundedRectangle (b, 3.f, 1.f);
            g.setFont (ba (11.f)); g.setColour (isEnabled() ? C::text2 : C::faint);
            g.drawText (text ? text() : String(), b, Justification::centred, false);
        }
        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override { repaint(); }
        void mouseDown (const juce::MouseEvent&) override { if (onBegin) onBegin(); start = getNorm ? getNorm() : 0.f; }
        void mouseDrag (const juce::MouseEvent& e) override
        {
            const float d = (float) (e.getDistanceFromDragStartX() - e.getDistanceFromDragStartY());
            set (start + d / (e.mods.isShiftDown() ? 1200.f : 240.f));
        }
        void mouseDoubleClick (const juce::MouseEvent&) override { if (onBegin) onBegin(); set (defNorm); }
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override { if (onBegin) onBegin(); set ((getNorm ? getNorm() : 0.f) + (w.deltaY > 0 ? 0.01f : -0.01f)); }
    private:
        void set (float n) { if (setNorm) setNorm (juce::jlimit (0.f, 1.f, n)); repaint(); }
        float start = 0.f;
    };

    class MacroEditor : public juce::Component, private juce::ValueTree::Listener, private juce::Timer, private juce::AsyncUpdater
    {
    public:
        static constexpr int Wd = 1080, Hd = 560;
        MacroEditor (G4Processor& p, int macro) : proc (p), sel (juce::jlimit (0, macros::count - 1, macro))
        {
            lastMacro = sel;
            for (int m = 0; m < macros::count; ++m)
                atts[(size_t) m] = std::make_unique<juce::ParameterAttachment> (*proc.apvts.getParameter (def (macro::param (m)).id), [this] (float) { repaint(); }, nullptr);
            nameEd.setFont (ba (15.f)); nameEd.setJustification (juce::Justification::centredLeft); nameEd.setInputRestrictions (16);
            nameEd.setColour (juce::TextEditor::backgroundColourId, C::control); nameEd.setColour (juce::TextEditor::outlineColourId, C::controlEdge);
            nameEd.setColour (juce::TextEditor::focusedOutlineColourId, C::amber); nameEd.setColour (juce::TextEditor::textColourId, C::text);
            nameEd.setTooltip ("MACRO NAME|type a new name (the automation ID never changes)");
            nameEd.onReturnKey = [this] { commitName(); };
            nameEd.onFocusLost = [this] { commitName(); };
            search.setFont (ba (13.f)); search.setTextToShowWhenEmpty ("search lane / parameter", C::faint);
            search.setColour (juce::TextEditor::backgroundColourId, C::control); search.setColour (juce::TextEditor::outlineColourId, C::controlEdge);
            search.setColour (juce::TextEditor::focusedOutlineColourId, C::amber); search.setColour (juce::TextEditor::textColourId, C::text);
            search.onTextChange = [this] { rebuildRows(); };
            onPill.isOn = [this] { return macros::enabled (proc.apvts, sel); };
            onPill.onClick = [this] { proc.step ("Macro on / off"); macros::setEnabled (proc.apvts, sel, ! macros::enabled (proc.apvts, sel), &proc.undo); repaint(); };
            bipPill.isOn = [this] { return macros::bipolar (proc.apvts, sel); };
            bipPill.onClick = [this] { proc.step ("Macro bipolar"); macros::setBipolar (proc.apvts, sel, ! macros::bipolar (proc.apvts, sel), &proc.undo); repaint(); };
            addPill.onClick = [this] { addMenu(); };
            value.label = "VALUE"; value.defNorm = 0.f; value.col = C::macro;
            value.getNorm = [this] { return proc.apvts.getParameter (def (macro::param (sel)).id)->getValue(); };
            value.text = [this] { return juce::String (juce::roundToInt (value.getNorm() * 100.f)) + " %"; };
            value.onBegin = [this] { proc.step (juce::String ("Change ") + macros::name (proc.apvts, sel)); };
            value.setNorm = [this] (float n) { atts[(size_t) sel]->setValueAsCompleteGesture (n); };
            for (auto* c : std::initializer_list<juce::Component*> { &nameEd, &search, &onPill, &bipPill, &addPill, &value, &view }) addAndMakeVisible (c);
            view.setViewedComponent (&rows, false); view.setScrollBarsShown (true, false); view.setScrollBarThickness (8);
            proc.apvts.state.addListener (this);
            setSize (Wd, Hd);
            select (sel);
            startTimerHz (20);
        }
        ~MacroEditor() override { stopTimer(); proc.apvts.state.removeListener (this); if (gesture) atts[(size_t) sel]->endGesture(); }
        std::function<void()> changed;
        static inline int lastMacro = 0;

        void select (int m)
        {
            commitName();
            if (gesture) { atts[(size_t) sel]->endGesture(); gesture = false; }
            sel = lastMacro = juce::jlimit (0, macros::count - 1, m);
            nameEd.setText (macros::name (proc.apvts, sel), false);
            rebuildRows(); repaint();
        }
        int selected() const { return sel; }
        int numRows() const { return (int) rowItems.size(); }

        void paint (juce::Graphics& g) override
        {
            using namespace juce;
            g.fillAll (C::panel);
            g.setFont (mi (9.5f)); g.setColour (C::amber); g.drawText ("MACROS", 16, 14, 200, 16, Justification::centredLeft, false);
            for (int m = 0; m < macros::count; ++m)
            {
                const auto r = listRow (m).toFloat();
                const bool on = macros::enabled (proc.apvts, m), bip = macros::bipolar (proc.apvts, m);
                g.setColour (m == sel ? C::sel.brighter (0.15f) : C::control); g.fillRoundedRectangle (r, 5.f);
                g.setColour (m == sel ? C::amber : C::controlEdge); g.drawRoundedRectangle (r.reduced (0.5f), 5.f, 1.f);
                g.setFont (mi (8.f)); g.setColour (m == sel ? C::amber : C::faint); g.drawText (String (m + 1), r.withWidth (26.f), Justification::centred, false);
                g.setFont (ba (13.f)); g.setColour (on ? C::text : C::faint);
                g.drawText (macros::name (proc.apvts, m), r.withTrimmedLeft (26.f).withHeight (24.f).translated (0.f, 3.f), Justification::centredLeft, true);
                const float v = proc.apvts.getParameter (def (macro::param (m)).id)->getValue();
                auto bar = Rectangle<float> (r.getX() + 26.f, r.getBottom() - 14.f, r.getWidth() - 92.f, 5.f);
                g.setColour (C::track); g.fillRoundedRectangle (bar, 2.f);
                const float from = bip ? 0.5f : 0.f;
                g.setColour (on ? C::amber : C::faint);
                g.fillRoundedRectangle (Rectangle<float> (bar.getX() + bar.getWidth() * jmin (from, v), bar.getY(), jmax (2.f, bar.getWidth() * std::abs (v - from)), bar.getHeight()), 2.f);
                g.setFont (ba (11.f)); g.setColour (C::dim);
                const int n = macros::numAssigns (proc.apvts, m);
                g.drawText (String (n) + (n == 1 ? " knob" : " knobs"), r.withTrimmedRight (8.f).withTrimmedTop (4.f).withHeight (18.f), Justification::centredRight, false);
                g.drawText ((bip ? String ("BIP  ") : String()) + String (roundToInt (v * 100.f)) + " %", r.withTrimmedRight (8.f).withTrimmedTop (24.f).withHeight (18.f), Justification::centredRight, false);
            }
            // the assignment list header
            g.setFont (mi (7.5f)); g.setColour (C::faint);
            auto h = Rectangle<int> (listX(), 120, Wd - listX() - 16, 14);
            for (auto& c : columns()) g.drawText (c.first, Rectangle<int> (h.getX() + c.second.getStart(), h.getY(), c.second.getLength(), h.getHeight()), Justification::centredLeft, false);
            if (rowItems.empty())
            {
                g.setFont (ba (13.f)); g.setColour (C::faint);
                g.drawText (search.getText().isNotEmpty() ? "nothing matches the search" : "no knobs yet - right-click any knob > Assign to macro, or + ADD PARAMETER",
                            Rectangle<int> (listX(), 150, Wd - listX() - 16, 40), Justification::centred, false);
            }
            g.setFont (ba (11.f)); g.setColour (C::ghost);
            g.drawText ("drag a value left / right (Shift = fine), double-click = default. The knob's own setting = the neutral point; the macro moves it towards MAX (INVERT: towards MIN).",
                        Rectangle<int> (16, Hd - 24, Wd - 32, 16), Justification::centredLeft, true);
        }
        void resized() override
        {
            const int x = listX();
            nameEd.setBounds (x, 14, 230, 32);
            onPill.setBounds (x + 240, 17, 54, 26); bipPill.setBounds (x + 300, 17, 84, 26);
            value.setBounds (x + 400, 4, 70, 70);
            addPill.setBounds (x, 80, 150, 28); search.setBounds (x + 160, 80, 230, 28);
            view.setBounds (x, 138, Wd - x - 12, Hd - 138 - 30);
            layoutRows();
        }
        void mouseDown (const juce::MouseEvent& e) override
        {
            for (int m = 0; m < macros::count; ++m)
                if (listRow (m).contains (e.getPosition()))
                {
                    if (e.mods.isPopupMenu()) { select (m); return; }
                    select (m); dragMacro = m; dragStart = proc.apvts.getParameter (def (macro::param (m)).id)->getValue();
                    return;
                }
        }
        void mouseDrag (const juce::MouseEvent& e) override
        {
            if (dragMacro < 0 || std::abs (e.getDistanceFromDragStartX()) < 3) return;
            if (! gesture) { proc.step (juce::String ("Change ") + macros::name (proc.apvts, dragMacro)); atts[(size_t) dragMacro]->beginGesture(); gesture = true; }
            atts[(size_t) dragMacro]->setValueAsPartOfGesture (juce::jlimit (0.f, 1.f, dragStart + e.getDistanceFromDragStartX() / (float) (listRow (0).getWidth() - 92)));
        }
        void mouseUp (const juce::MouseEvent&) override { if (gesture) { atts[(size_t) sel]->endGesture(); gesture = false; } dragMacro = -1; }
        void mouseDoubleClick (const juce::MouseEvent& e) override
        {
            for (int m = 0; m < macros::count; ++m)
                if (listRow (m).contains (e.getPosition())) { proc.step ("Reset macro"); atts[(size_t) m]->setValueAsCompleteGesture (macros::neutral (proc.apvts, m)); }
        }

        // the menu of every knob a macro can move (lanes in order, then KICK PROCESSING and MASTER); also used by the tests
        static bool offered (int index)
        {
            if (! macros::assignable (index)) return false;
            const juce::String id (def (index).id);
            if (id.startsWith ("dv_") || id.endsWith ("_bus") || id.startsWith ("kp_d_") || id == "kp_sat") return false;          // (retired: never run)
            for (const char* r : { "_click", "_hyb_", "_poq_", "_d2_", "_as_", "_d1_type", "_d1_drive", "_d1_mix", "_d1_out" }) if (id.contains (r)) return false;
            return true;
        }
    private:
        G4Processor& proc;
        int sel = 0, dragMacro = -1; float dragStart = 0.f; bool gesture = false;
        std::array<std::unique_ptr<juce::ParameterAttachment>, macros::count> atts;
        juce::TextEditor nameEd, search;
        Pill onPill { "ON", C::amber }, bipPill { "BIPOLAR", C::amber }, addPill { "+ ADD PARAMETER", C::amber };
        ValueKnob value;
        juce::Viewport view;
        juce::Component rows;
        struct Row;
        std::vector<std::unique_ptr<Row>> rowItems;

        int listX() const { return 236; }
        juce::Rectangle<int> listRow (int m) const { return { 12, 40 + m * 62, 212, 56 }; }
        static std::vector<std::pair<juce::String, juce::Range<int>>> columns()
        {
            return { { "ON", { 0, 34 } }, { "LANE", { 40, 140 } }, { "MODULE", { 140, 235 } }, { "PARAMETER", { 235, 345 } }, { "MIN", { 350, 430 } },
                     { "MAX", { 434, 514 } }, { "AMOUNT", { 518, 578 } }, { "CURVE", { 582, 682 } }, { "INV", { 686, 722 } } };
        }

        void commitName()
        {
            const auto t = nameEd.getText().trim().toUpperCase();
            if (t.isEmpty() || t == macros::name (proc.apvts, sel)) return;
            proc.step ("Rename macro"); macros::setName (proc.apvts, sel, t, &proc.undo);
            nameEd.setText (macros::name (proc.apvts, sel), false);
            if (changed) changed();
            repaint();
        }

        // one assignment row
        struct Row : public juce::Component
        {
            Row (MacroEditor& e, juce::ValueTree t) : ed (e), a (std::move (t))
            {
                index = macros::indexOf (a["target"].toString());
                where = macros::describe (ed.proc.apvts, index);
                auto* prm = index >= 0 ? dynamic_cast<juce::RangedAudioParameter*> (ed.proc.apvts.getParameter (def (index).id)) : nullptr;
                if (prm != nullptr) range = prm->getNormalisableRange();
                auto begin = [this] { ed.proc.step ("Edit macro assignment"); };
                auto field = [&] (DragField& f, const char* prop, float defN, bool pct)
                {
                    f.onBegin = begin; f.defNorm = defN;
                    if (pct)
                    {
                        f.getNorm = [this, prop] { return (float) a.getProperty (prop, 1.f); };
                        f.setNorm = [this, prop] (float n) { a.setProperty (prop, n, &ed.proc.undo); };
                        f.text = [this, prop] { return juce::String (juce::roundToInt ((float) a.getProperty (prop, 1.f) * 100.f)) + " %"; };
                    }
                    else
                    {
                        f.getNorm = [this, prop] { return range.convertTo0to1 (juce::jlimit (range.start, range.end, (float) a.getProperty (prop, range.start))); };
                        f.setNorm = [this, prop] (float n) { a.setProperty (prop, range.convertFrom0to1 (n), &ed.proc.undo); };
                        f.text = [this, prop] { return formatValue (def (index), (float) a.getProperty (prop, range.start)); };
                    }
                    addAndMakeVisible (f);
                };
                if (index >= 0)
                {
                    field (mn, "min", 0.f, false); field (mx, "max", 1.f, false); field (amt, "amount", 1.f, true);
                    on.isOn = [this] { return (bool) a.getProperty ("on", true); };
                    on.onClick = [this] { ed.proc.step ("Macro assignment on / off"); a.setProperty ("on", ! (bool) a.getProperty ("on", true), &ed.proc.undo); repaint(); };
                    inv.isOn = [this] { return (bool) a.getProperty ("invert", false); };
                    inv.onClick = [this] { ed.proc.step ("Macro assignment invert"); a.setProperty ("invert", ! (bool) a.getProperty ("invert", false), &ed.proc.undo); repaint(); };
                    curve.txt = macros::curveNames()[(int) a.getProperty ("curve", 0)];
                    curve.onClick = [this]
                    {
                        juce::PopupMenu m;
                        for (int i = 0; i < macros::curveNames().size(); ++i) m.addItem (i + 1, macros::curveNames()[i], true, i == (int) a.getProperty ("curve", 0));
                        juce::Component::SafePointer<Row> safe (this);
                        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&curve), [safe] (int r)
                        {
                            if (safe == nullptr || r <= 0) return;
                            safe->ed.proc.step ("Macro assignment curve"); safe->a.setProperty ("curve", r - 1, &safe->ed.proc.undo);
                            safe->curve.txt = macros::curveNames()[r - 1]; safe->repaint();
                        });
                    };
                    reset.onClick = [this] { ed.proc.step ("Reset macro assignment"); macros::resetAssign (a, &ed.proc.undo); curve.txt = macros::curveNames()[0]; repaint(); };
                    for (auto* c : std::initializer_list<juce::Component*> { &on, &inv, &curve, &reset }) addAndMakeVisible (c);
                }
                del.onClick = [this] { juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<MacroEditor> (&ed), t = a] { if (safe != nullptr) safe->proc.macroUnassign (t); }); };
                addAndMakeVisible (del);
            }
            void resized() override
            {
                auto c = columns();
                auto at = [&] (int i) { return juce::Rectangle<int> (c[(size_t) i].second.getStart(), 2, c[(size_t) i].second.getLength(), getHeight() - 4); };
                on.setBounds (at (0).reduced (0, 2)); mn.setBounds (at (4)); mx.setBounds (at (5)); amt.setBounds (at (6));
                curve.setBounds (at (7).reduced (0, 2)); inv.setBounds (at (8).reduced (0, 2));
                reset.setBounds (728, 4, 56, getHeight() - 8); del.setBounds (790, 4, 26, getHeight() - 8);
            }
            void paint (juce::Graphics& g) override
            {
                using namespace juce;
                g.setColour (C::rowLine); g.drawHorizontalLine (getHeight() - 1, 0.f, (float) getWidth());
                const bool live = index >= 0 && (bool) a.getProperty ("on", true);
                auto c = columns();
                auto cell = [&] (int i) { return Rectangle<int> (c[(size_t) i].second.getStart(), 0, c[(size_t) i].second.getLength() - 6, getHeight()); };
                if (index < 0)
                {
                    g.setFont (ba (12.f)); g.setColour (C::red);
                    g.drawText ("MISSING: " + a["target"].toString() + " (ignored)", Rectangle<int> (40, 0, 500, getHeight()), Justification::centredLeft, false);
                    return;
                }
                if (where.slot >= 0) { g.setColour (Colour (patch::colour (ed.proc.apvts, where.slot))); g.fillRoundedRectangle (cell (1).toFloat().withWidth (3.f).reduced (0.f, 8.f), 1.f); }
                g.setFont (ba (12.f)); g.setColour (live ? C::text : C::faint);
                g.drawText (where.lane, cell (1).withTrimmedLeft (8), Justification::centredLeft, true);
                g.setColour (live ? C::text3 : C::faint); g.drawText (where.module, cell (2), Justification::centredLeft, true);
                g.setColour (live ? C::text2 : C::faint); g.drawText (where.param, cell (3), Justification::centredLeft, true);
            }
            MacroEditor& ed;
            juce::ValueTree a;
            int index = -1;
            macros::Where where;
            juce::NormalisableRange<float> range;
            DragField mn, mx, amt;
            Pill on { "ON", C::amber }, inv { "INV", C::amber }, curve { "LINEAR", C::amber }, reset { "RESET", C::amber }, del { "X", C::red };
        };

        void rebuildRows()
        {
            rowItems.clear();
            const auto q = search.getText().trim().toUpperCase();
            for (auto& t : macros::assigns (proc.apvts, sel))
            {
                auto r = std::make_unique<Row> (*this, t);
                if (q.isNotEmpty() && ! (r->where.lane + " " + r->where.module + " " + r->where.param + " " + t["target"].toString().toUpperCase()).contains (q)) continue;
                rows.addAndMakeVisible (*r);
                rowItems.push_back (std::move (r));
            }
            layoutRows(); repaint();
        }
        void layoutRows()
        {
            const int w = juce::jmax (100, view.getWidth() - 10);
            rows.setSize (w, juce::jmax (10, (int) rowItems.size() * 32));
            for (size_t i = 0; i < rowItems.size(); ++i) rowItems[i]->setBounds (0, (int) i * 32, w, 32);
        }
        void addMenu()
        {
            const int m = sel;
            auto menu = paramMenu (proc.apvts, [] (int id) { return offered (id); }, [this, m] (int id) { return macros::find (proc.apvts, m, id).isValid(); });
            juce::Component::SafePointer<MacroEditor> safe (this);
            menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&addPill), [safe] (int r)
            {
                if (safe == nullptr || r <= 0) return;
                safe->proc.macroAssign (safe->sel, r - 1);
            });
        }
    public:
        // the menu of knobs (lanes in order -> modules, then KICK PROCESSING and MASTER); item id = param index + 1, ticked = 'has'
        static juce::PopupMenu paramMenu (juce::AudioProcessorValueTreeState& s, std::function<bool (int)> ok, std::function<bool (int)> has, int skipSlot = -1)
        {
            juce::PopupMenu menu;
            auto addItems = [&] (juce::PopupMenu& into, const std::vector<int>& ids)
            {
                std::map<juce::String, juce::PopupMenu> groups; juce::StringArray order;
                for (int id : ids)
                {
                    if (! ok (id)) continue;
                    const auto w = macros::describe (s, id);
                    if (! order.contains (w.module)) order.add (w.module);
                    const bool h = has (id);
                    groups[w.module].addItem (id + 1, w.param, ! h, h);
                }
                for (auto& g : order) into.addSubMenu (g, groups[g]);
            };
            for (int k : patch::ordered (s))
            {
                if (k == skipSlot) continue;
                std::vector<int> ids;
                if (patch::kindOf (s, k) == lane::Control)      // a CONTROL lane: only its time + AMOUNT mean something
                    ids = { lane::param (k, lane::Start), lane::param (k, lane::Length), lane::param (k, lane::SyncStart), lane::param (k, lane::Release), lane::ctl (k, lane::CtlAmount) };
                else for (int i = 0; i < lane::numAll - lane::NumCtlFields; ++i) ids.push_back (lane::paramAt (k, i));
                juce::PopupMenu sub; addItems (sub, ids);
                menu.addSubMenu (patch::name (s, k), sub);
            }
            std::vector<int> kick;
            for (int i = P::kpEqOn; i <= P::kpClCeil; ++i) kick.push_back (i);
            for (int i = P::ksType; i <= P::spMono; ++i) kick.push_back (i);
            for (int i = dist::base (dist::kickModule); i < dist::base (dist::kickModule) + dist::blockSize; ++i) kick.push_back (i);
            juce::PopupMenu kp; addItems (kp, kick); menu.addSubMenu ("KICK PROCESSING", kp);
            juce::PopupMenu ms; addItems (ms, { P::masterGain, P::velocity }); menu.addSubMenu ("MASTER", ms);
            return menu;
        }
    private:

        void timerCallback() override { repaint (0, 0, listX(), Hd); }
        void handleAsyncUpdate() override { rebuildRows(); if (changed) changed(); }
        void valueTreeChildAdded (juce::ValueTree& p, juce::ValueTree&) override { if (p.hasType (macros::tMacros)) triggerAsyncUpdate(); }
        void valueTreeChildRemoved (juce::ValueTree& p, juce::ValueTree&, int) override { if (p.hasType (macros::tMacros)) triggerAsyncUpdate(); }
        void valueTreeRedirected (juce::ValueTree&) override { triggerAsyncUpdate(); }
        void valueTreePropertyChanged (juce::ValueTree& t, const juce::Identifier&) override
        {
            if (t.hasType (macros::tAssign) || t.hasType (macros::tMacro)) { for (auto& r : rowItems) r->repaint(); repaint(); if (changed) changed(); }
        }
    };

    // open the editor in a call-out next to a component
    inline void openMacroEditor (G4Processor& p, int macro, juce::Component& near, std::function<void()> changed = {})
    {
        auto ed = std::make_unique<MacroEditor> (p, macro);
        ed->changed = std::move (changed);
        juce::CallOutBox::launchAsynchronously (std::move (ed), near.getScreenBounds(), nullptr);
    }
}
