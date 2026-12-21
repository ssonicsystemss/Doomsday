#pragma once
// =====================================================================
//  4GE v1.0 - the controls bound to parameters: KNOB, CHOICE (a pill that opens a list), TOGGLE, TABS. Every gesture = one undo
//  step (G4Processor::step) and a host automation gesture (ParameterAttachment). A control can be re-bound to another lane slot.
//  The tooltip = "TITLE|text" -> the INFO LINE at the bottom shows it (no sentences on the screen). GUI only.
// =====================================================================
#include "../PluginProcessor.h"
#include "Look.h"
#include "LfoEditor.h"
#include "MacroEditor.h"

namespace g4::ui
{
    inline juce::String tipOf (int id, const juce::String& text) { return juce::String (def (id).name).toUpperCase() + "|" + text; }

    class Bound
    {
    public:
        explicit Bound (G4Processor& p) : proc (p) {}
        virtual ~Bound() = default;
        void bind (int index, std::function<void()> changed)
        {
            att.reset(); id = index;
            if (index < 0) return;
            param = proc.apvts.getParameter (def (index).id);
            att = std::make_unique<juce::ParameterAttachment> (*param, [changed] (float) { if (changed) changed(); }, nullptr);
            att->sendInitialUpdate();
        }
        float real() const { return id >= 0 ? patch::getParam (proc.apvts, id) : 0.f; }
        float norm() const { return param != nullptr ? param->getValue() : 0.f; }
        void begin() { if (att) { proc.step (juce::String ("Change ") + def (id).name); att->beginGesture(); } }
        void setReal (float v) { if (att) att->setValueAsPartOfGesture (v); }
        void setNorm (float n) { if (param) setReal (param->convertFrom0to1 (juce::jlimit (0.f, 1.f, n))); }
        void end() { if (att) att->endGesture(); }
        void setOnce (float v) { begin(); setReal (v); end(); }
        int id = -1;
    protected:
        G4Processor& proc;
        juce::RangedAudioParameter* param = nullptr;
        std::unique_ptr<juce::ParameterAttachment> att;
    };

    // KNOB: drag up / down (Shift = fine), double-click = default, wheel = small steps; right-click = the LFO editor, the blue LFO
    // tag under the name (= the knob has LFOs) opens it too (owner spec FourGE/LFO_MODULATION.md)
    class Knob : public juce::Component, public juce::SettableTooltipClient, public Bound
    {
    public:
        Knob (G4Processor& p, int size = 44) : Bound (p), knobSize (size) {}
        void set (int index, const juce::String& lbl, juce::Colour c, const juce::String& tip, bool bip = false)
        {
            label = lbl; colour = c; bipolar = bip;
            setTooltip (index >= 0 ? tipOf (index, tip + (mods::modulatable (index) ? juce::String ("  (right-click = LFO / ENV / MACRO)") : juce::String())) : juce::String());
            bind (index, [this] { repaint(); });
            repaint();
        }
        void paint (juce::Graphics& g) override
        {
            using namespace juce;
            if (id < 0) return;
            const auto b = getLocalBounds().toFloat();
            drawKnob (g, Rectangle<float> ((float) knobSize, (float) knobSize).withCentre ({ b.getCentreX(), knobSize * 0.5f }), norm(), colour, isEnabled(), bipolar);
            g.setFont (ba (12.f)); g.setColour (C::text);
            g.drawText (formatValue (def (id), real()), Rectangle<float> (0.f, (float) knobSize + 1.f, b.getWidth(), 15.f), Justification::centred, false);
            g.setFont (ba (10.f)); g.setColour (C::dim);
            g.drawText (label, Rectangle<float> (0.f, (float) knobSize + 15.f, b.getWidth(), 13.f), Justification::centred, false);
            paintCtrl (g);
            const int n = mods::count (proc.apvts, id);
            const auto ma = macros::forTarget (proc.apvts, id);
            if (n > 0)
            {
                const auto t = lfoTag();
                g.setColour (C::lfo.withAlpha (isMouseOver() ? 0.25f : 0.14f)); g.fillRoundedRectangle (t, 3.f);
                g.setFont (mi (7.f)); g.setColour (C::lfo);
                int ne = 0; for (auto& m : mods::forTarget (proc.apvts, id)) if (mods::isEnv (m)) ++ne;
                const juce::String kind = ne == 0 ? "LFO" : ne == n ? "ENV" : "MOD";
                g.drawText (n > 1 ? kind + " " + juce::String (n) : kind, t, Justification::centred, false);
            }
            if (! ma.empty())
            {
                // the MACRO tag (owner spec FourGE/MACRO_SYSTEM.md 11) + the value with the macros applied = an amber dot on the ring
                const auto t = macroTag();
                g.setColour (C::macro.withAlpha (isMouseOver() ? 0.25f : 0.14f)); g.fillRoundedRectangle (t, 3.f);
                g.setFont (mi (7.f)); g.setColour (C::macro);
                const juce::String txt = ma.size() == 1 ? macros::name (proc.apvts, (int) ma[0].getProperty ("macro", 0)).substring (0, 6) : "M x" + juce::String ((int) ma.size());
                g.drawText (txt, t, Justification::centred, false);
                if (param != nullptr)
                {
                    const float eff = param->convertTo0to1 (juce::jlimit (param->getNormalisableRange().start, param->getNormalisableRange().end, macros::effective (proc.apvts, id)));
                    if (std::abs (eff - norm()) > 0.002f)
                    {
                        const auto kb = Rectangle<float> ((float) knobSize, (float) knobSize).withCentre ({ b.getCentreX(), knobSize * 0.5f });
                        const float r = kb.getWidth() * 0.5f - 3.f, a0 = -0.75f * MathConstants<float>::pi, a1 = 0.75f * MathConstants<float>::pi;
                        const auto pt = kb.getCentre().getPointOnCircumference (r, a0 + (a1 - a0) * eff);
                        g.setColour (C::macro); g.fillEllipse (Rectangle<float> (6.f, 6.f).withCentre (pt));
                        g.setColour (C::ground); g.drawEllipse (Rectangle<float> (6.f, 6.f).withCentre (pt), 1.f);
                    }
                }
            }
        }
        // CONTROL lanes that move this knob: a small badge at the knob's top right in the (first) control lane's colour
        std::vector<juce::ValueTree> ctrlRows() const
        {
            std::vector<juce::ValueTree> r;
            for (auto& a : controls::forTarget (proc.apvts, id)) if (controls::isControl (proc.apvts, (int) a.getProperty ("lane", -1))) r.push_back (a);
            return r;
        }
        juce::Rectangle<float> ctrlTag() const { return { getWidth() * 0.5f + knobSize * 0.5f - 8.f, 0.f, 24.f, 11.f }; }
        void paintCtrl (juce::Graphics& g)
        {
            const auto rows = ctrlRows();
            if (rows.empty()) return;
            const int k = (int) rows.front().getProperty ("lane", 0);
            const auto c = patch::colour (proc.apvts, k) != 0 ? juce::Colour (patch::colour (proc.apvts, k)) : palette (k);
            const auto t = ctrlTag();
            g.setColour (C::ground); g.fillRoundedRectangle (t, 3.f);
            g.setColour (c.withAlpha (isMouseOver() ? 0.4f : 0.25f)); g.fillRoundedRectangle (t, 3.f);
            g.setFont (mi (6.5f)); g.setColour (c);
            g.drawText (rows.size() > 1 ? "CTL" + juce::String ((int) rows.size()) : juce::String ("CTL"), t, juce::Justification::centred, false);
        }
        // the tags under the name: LFO (blue) and MACRO (amber); side by side when both are there
        bool hasLfo() const { return mods::count (proc.apvts, id) > 0; }
        bool hasMacro() const { return ! macros::forTarget (proc.apvts, id).empty(); }
        juce::Rectangle<float> tagArea() const { return lfoTag(); }
        juce::Rectangle<float> lfoTag() const { return juce::Rectangle<float> (34.f, 12.f).withCentre ({ getWidth() * 0.5f - (hasMacro() ? 20.f : 0.f), (float) knobSize + 35.f }); }
        juce::Rectangle<float> macroTag() const { return juce::Rectangle<float> (hasLfo() ? 38.f : 44.f, 12.f).withCentre ({ getWidth() * 0.5f + (hasLfo() ? 20.f : 0.f), (float) knobSize + 35.f }); }
        juce::String getTooltip() override
        {
            if (id >= 0 && ctrlTag().expanded (2.f).contains (getMouseXYRelative().toFloat()))
                if (const auto rows = ctrlRows(); ! rows.empty())
                {
                    juce::StringArray l;
                    for (auto& a : rows)
                        l.add (patch::name (proc.apvts, (int) a.getProperty ("lane", 0)) + ": " + formatValue (def (id), (float) a.getProperty ((bool) a.getProperty ("invert", false) ? "min" : "max", 0.f))
                               + ", " + juce::String (juce::roundToInt ((float) a.getProperty ("amount", 1.f) * 100.f)) + " %" + ((bool) a.getProperty ("on", true) ? "" : " (OFF)"));
                    return "CONTROL LANES|" + l.joinIntoString ("  /  ") + "  - the lane rises in its window and moves this knob there";
                }
            if (id >= 0 && hasMacro() && macroTag().expanded (2.f).contains (getMouseXYRelative().toFloat()))
            {
                juce::StringArray l;
                for (auto& a : macros::forTarget (proc.apvts, id))
                    l.add (macros::name (proc.apvts, (int) a.getProperty ("macro", 0)) + ": " + formatValue (def (id), (float) a.getProperty ("min", 0.f)) + " .. "
                           + formatValue (def (id), (float) a.getProperty ("max", 0.f)) + ", " + juce::String (juce::roundToInt ((float) a.getProperty ("amount", 1.f) * 100.f)) + " %, "
                           + macros::curveNames()[(int) a.getProperty ("curve", 0)] + ((bool) a.getProperty ("invert", false) ? ", INVERT" : "") + ((bool) a.getProperty ("on", true) ? "" : " (OFF)"));
                return "MACROS|" + l.joinIntoString ("  /  ") + "  - click = the macro editor";
            }
            return juce::SettableTooltipClient::getTooltip();
        }
        void openLfo()
        {
            if (! mods::modulatable (id)) return;
            auto ed = std::make_unique<LfoEditor> (proc, id);
            juce::Component::SafePointer<Knob> safe (this);
            ed->changed = [safe] { if (safe != nullptr) safe->repaint(); };
            juce::CallOutBox::launchAsynchronously (std::move (ed), getScreenBounds(), nullptr);
        }
        void openMacros (int m)
        {
            juce::Component::SafePointer<Knob> safe (this);
            openMacroEditor (proc, m, *this, [safe] { if (safe != nullptr) safe->repaint(); });
        }
        // right-click: LFO / ENV, assign to one of the 8 macros (a ticked one = remove it), the macro editor
        void contextMenu()
        {
            juce::PopupMenu m, as;
            if (mods::modulatable (id)) m.addItem (1, "LFO / ENV...");
            if (macros::assignable (id))
            {
                for (int i = 0; i < macros::count; ++i)
                {
                    const bool has = macros::find (proc.apvts, i, id).isValid();
                    as.addItem (100 + i, juce::String (i + 1) + "  " + macros::name (proc.apvts, i) + (has ? "   (click = remove)" : ""), true, has);
                }
                m.addSubMenu ("Assign to macro", as);
                if (hasMacro()) m.addItem (2, "Open macro editor...");
                // CONTROL lanes (RISE): ticked = remove; "new" = a RISE lane (1/4 @ 75 %) that moves this knob
                juce::PopupMenu cs;
                for (int k : controls::controlLanes (proc.apvts))
                {
                    if (! controls::assignable (k, id)) continue;
                    const bool has = controls::find (proc.apvts, k, id).isValid();
                    cs.addItem (200 + k, patch::name (proc.apvts, k) + (has ? "   (click = remove)" : ""), true, has);
                }
                if (cs.getNumItems() > 0) cs.addSeparator();
                cs.addItem (4, "+ New control lane (RISE 1/4 @ 75 %)", patch::firstFree (proc.apvts) >= 0);
                m.addSubMenu ("Assign to control lane", cs);
            }
            if (id >= P::macro1 && id <= P::macro8) m.addItem (3, "Edit this macro...");
            if (m.getNumItems() == 0) return;
            juce::Component::SafePointer<Knob> safe (this);
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe] (int r)
            {
                if (safe == nullptr || r <= 0) return;
                auto& k = *safe;
                if (r == 1) k.openLfo();
                else if (r == 2) k.openMacros ((int) macros::forTarget (k.proc.apvts, k.id).front().getProperty ("macro", 0));
                else if (r == 3) k.openMacros (k.id - P::macro1);
                else if (r == 4)
                {
                    const int slot = k.proc.laneAdd (lane::Control, lane::Sine);
                    if (slot >= 0) { k.proc.ctrlAssign (slot, k.id); if (onLanesChanged) onLanesChanged(); }
                    k.repaint();
                }
                else if (r >= 200)
                {
                    if (auto a = controls::find (k.proc.apvts, r - 200, k.id); a.isValid()) k.proc.ctrlUnassign (a);
                    else k.proc.ctrlAssign (r - 200, k.id);
                    k.repaint();
                }
                else if (r >= 100)
                {
                    if (auto a = macros::find (k.proc.apvts, r - 100, k.id); a.isValid()) k.proc.macroUnassign (a);
                    else k.proc.macroAssign (r - 100, k.id);
                    k.repaint();
                }
            });
        }
        void mouseDown (const juce::MouseEvent& e) override
        {
            dragging = false;
            if (id < 0) return;
            if (e.mods.isPopupMenu()) { contextMenu(); return; }
            if (hasLfo() && lfoTag().expanded (2.f).contains (e.position)) { openLfo(); return; }
            if (! ctrlRows().empty() && ctrlTag().expanded (2.f).contains (e.position)) { if (onShowLane) onShowLane ((int) ctrlRows().front().getProperty ("lane", 0)); return; }
            if (hasMacro() && macroTag().expanded (2.f).contains (e.position)) { openMacros ((int) macros::forTarget (proc.apvts, id).front().getProperty ("macro", 0)); return; }
            dragging = true; startN = norm(); fine = e.mods.isShiftDown(); dragY0 = 0; begin();
        }
        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override { repaint(); }
        void mouseDrag (const juce::MouseEvent& e) override
        {
            if (id < 0 || ! dragging) return;
            const float sens = e.mods.isShiftDown() ? 1200.f : 220.f;
            if (e.mods.isShiftDown() != fine) { fine = e.mods.isShiftDown(); startN = norm(); dragY0 = e.getDistanceFromDragStartY(); }
            setNorm (startN - (float) (e.getDistanceFromDragStartY() - dragY0) / sens);
        }
        void mouseUp (const juce::MouseEvent&) override { if (id >= 0 && dragging) end(); dragging = false; }
        void mouseDoubleClick (const juce::MouseEvent&) override { if (id >= 0) setOnce (def (id).def); }
        void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
        {
            if (id < 0) return;
            begin(); setNorm (norm() + (w.deltaY > 0 ? 1.f : -1.f) * (e.mods.isShiftDown() ? 0.002f : 0.01f)); end();
        }
        int knobSize;
        // the editor's hooks (one KICK screen): a new lane appeared / show this lane in the dock
        static inline std::function<void()> onLanesChanged;
        static inline std::function<void (int)> onShowLane;
    private:
        juce::String label; juce::Colour colour { C::red }; bool bipolar = false, fine = false, dragging = false; float startN = 0.f; int dragY0 = 0;
    };

    // CHOICE: a pill "<prefix> VALUE v" -> the list
    class Choice : public juce::Component, public juce::SettableTooltipClient, public Bound
    {
    public:
        explicit Choice (G4Processor& p) : Bound (p) {}
        void set (int index, const juce::String& pre, const juce::String& tip) { prefix = pre; setTooltip (tipOf (index, tip)); binding = true; bind (index, [this] { repaint(); if (onChange && ! binding) onChange(); }); binding = false; repaint(); }
        juce::String text() const { return id < 0 ? juce::String() : (prefix.isNotEmpty() ? prefix + " " : juce::String()) + def (id).choices()[(int) std::lround (real())]; }
        int preferredWidth() const { return juce::jmax (66, (int) juce::GlyphArrangement::getStringWidth (ba (12.f), text() + " v") + 30); }
        void paint (juce::Graphics& g) override
        {
            using namespace juce;
            auto b = getLocalBounds().toFloat().reduced (0.5f);
            g.setColour (C::control); g.fillRoundedRectangle (b, 5.f);
            g.setColour (isMouseOver() ? C::faint : C::controlEdge); g.drawRoundedRectangle (b, 5.f, 1.f);
            g.setFont (ba (12.f)); g.setColour (C::text2);
            g.drawText (text(), b.reduced (10.f, 0.f).withTrimmedRight (10.f), Justification::centredLeft, false);
            Path tri; const float x = b.getRight() - 14.f, y = b.getCentreY();
            tri.addTriangle (x, y - 2.f, x + 7.f, y - 2.f, x + 3.5f, y + 2.5f);
            g.fillPath (tri);
        }
        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override { repaint(); }
        void mouseDown (const juce::MouseEvent&) override
        {
            if (id < 0) return;
            juce::PopupMenu m;
            const auto& ch = def (id).choices();
            const int cur = (int) std::lround (real());
            for (int i = 0; i < ch.size(); ++i) m.addItem (i + 1, ch[i], true, i == cur);
            juce::Component::SafePointer<Choice> safe (this);
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMinimumWidth (getWidth()),
                             [safe] (int r) { if (safe != nullptr && r > 0) safe->setOnce ((float) (r - 1)); });
        }
        std::function<void()> onChange;     // (never re-bind inside it: the attachment is calling - post it)
    private:
        juce::String prefix; bool binding = false;
    };

    // TOGGLE: a small square with a letter (M / S) or a pill with a word
    class Toggle : public juce::Component, public juce::SettableTooltipClient, public Bound
    {
    public:
        explicit Toggle (G4Processor& p) : Bound (p) {}
        void set (int index, const juce::String& t, juce::Colour onCol, const juce::String& tip) { txt = t; on = onCol; setTooltip (tipOf (index, tip)); bind (index, [this] { repaint(); }); repaint(); }
        void paint (juce::Graphics& g) override
        {
            using namespace juce;
            const bool v = real() > 0.5f;
            auto b = getLocalBounds().toFloat();
            g.setColour (v ? on : C::control); g.fillRoundedRectangle (b, 4.f);
            if (! v) { g.setColour (C::controlEdge); g.drawRoundedRectangle (b.reduced (0.5f), 4.f, 1.f); }
            g.setFont (txt.length() <= 2 ? mi (8.f) : ba (11.f));
            g.setColour (v ? Colour (0xff111111) : C::mute);
            g.drawText (txt, b, Justification::centred, false);
        }
        void mouseDown (const juce::MouseEvent&) override { if (id >= 0) setOnce (real() > 0.5f ? 0.f : 1.f); }
    private:
        juce::String txt; juce::Colour on { C::amber };
    };

    // TABS: a segmented row, the selected one filled
    class Tabs : public juce::Component
    {
    public:
        juce::StringArray items; int selected = 0; std::function<void (int)> onChange;
        int preferredWidth() const { int w = 4; for (auto& s : items) w += (int) juce::GlyphArrangement::getStringWidth (mi (8.5f), s) + 22; return w; }
        void paint (juce::Graphics& g) override
        {
            using namespace juce;
            auto b = getLocalBounds().toFloat();
            g.setColour (C::ground); g.fillRoundedRectangle (b, 6.f);
            g.setColour (C::line); g.drawRoundedRectangle (b.reduced (0.5f), 6.f, 1.f);
            float x = 2.f;
            for (int i = 0; i < items.size(); ++i)
            {
                const float w = GlyphArrangement::getStringWidth (mi (8.5f), items[i]) + 22.f;
                auto r = Rectangle<float> (x, 2.f, w, b.getHeight() - 4.f);
                if (i == selected) { g.setColour (Colour (0xff24262b)); g.fillRoundedRectangle (r, 4.f); }
                g.setFont (mi (8.5f)); g.setColour (i == selected ? C::text : C::mute);
                g.drawText (items[i], r, Justification::centred, false);
                x += w;
            }
        }
        void mouseDown (const juce::MouseEvent& e) override
        {
            float x = 2.f;
            for (int i = 0; i < items.size(); ++i)
            {
                const float w = juce::GlyphArrangement::getStringWidth (mi (8.5f), items[i]) + 22.f;
                if (e.position.x >= x && e.position.x < x + w) { selected = i; repaint(); if (onChange) onChange (i); return; }
                x += w;
            }
        }
    };

    // a small action button (outline pill)
    class PillButton : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        PillButton (const juce::String& t, const juce::String& tip) : text (t) { setTooltip (tip); }
        std::function<void()> onClick;
        void paint (juce::Graphics& g) override
        {
            auto b = getLocalBounds().toFloat().reduced (0.5f);
            g.setColour (C::control); g.fillRoundedRectangle (b, 5.f);
            g.setColour (isMouseOver() ? C::faint : C::controlEdge); g.drawRoundedRectangle (b, 5.f, 1.f);
            g.setFont (mi (8.5f)); g.setColour (C::text2); g.drawText (text, b, juce::Justification::centred, false);
        }
        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override { repaint(); }
        void mouseUp (const juce::MouseEvent& e) override { if (onClick && getLocalBounds().contains (e.getPosition())) onClick(); }
    private:
        juce::String text;
    };
}
