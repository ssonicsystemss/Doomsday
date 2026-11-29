#pragma once
// =====================================================================
//  4GE LANES (LANES_REWORK.md 4 / 16): the MAIN page in LANES mode
//    TIMELINE: every used lane = a track on one time axis (0 .. the longest lane); drag the block = move START, drag its right edge
//              = LENGTH, its left edge = START with the end kept; the faded part = RELEASE; M / S on the track head; click = select
//    CONSOLE:  one strip per lane (name, LEVEL, START, LENGTH, the type's first QUICK knobs, M / S); click the name = select
//    INSPECTOR (right): the selected lane - TYPE, GROUP, START / LENGTH / LEVEL / PAN / ADSR / PITCH / DRIVE / LOW + HIGH CUT,
//              the type's 8 QUICK knobs (labelled + shown in their target's units)
//    GROUPS (bottom): the 4 lane groups (shared drive): DRIVE / SHAPE / ASYMMETRY / TONE / LEVEL
//    toolbar: + ADD (type menu), DUPLICATE, DELETE, CLEAR. Every action = one undo step (the processor's lane calls).
//  GUI only: parameters through the APVTS, the patch through the processor (Presets/LanePatch.h) - no DSP, no files.
// =====================================================================
#include <juce_gui_basics/juce_gui_basics.h>
#include "DoomsdayFlat.h"
#include "../PluginProcessor.h"
#include "Palette.h"

namespace fge::gui
{
    // ALL SETTINGS of a lane's engine (every registry parameter of its type, e.g. the ~140 hc_*): the lane's stored values
    // (QUICK ones = the slot's knobs) through the processor (one undo step per gesture), in a scrolling grid
    class LaneParamPanel : public juce::Component
    {
    public:
        explicit LaneParamPanel (GeProcessor& p) : proc (p) {}
        void setLane (int slot, int type)
        {
            items.clear(); lane = slot;
            if (slot < 0 || type == fge::lanes::Empty) { setSize (getWidth(), 10); return; }
            for (int i = 0; i < P::count; ++i)
            {
                const auto& d = def (i);
                if (! fge::lanes::belongs (type, d.id)) continue;
                auto it = std::make_unique<Item>(); it->index = i;
                juce::String nm = d.name;
                for (auto* pre : { "HC ", "Sine ", "Noise ", "Global Click ", "Click ", "Tok ", "Classic Punch ", "Punch Classic " }) if (nm.startsWith (pre)) nm = nm.substring ((int) std::strlen (pre));
                it->label.setText (nm.toUpperCase(), juce::dontSendNotification);
                it->label.setJustificationType (juce::Justification::centred);
                it->label.setFont (juce::FontOptions (10.f)); it->label.setColour (juce::Label::textColourId, palette().textDim);
                it->label.setTooltip (fge::tooltip (i));
                addAndMakeVisible (it->label);
                if (d.kind == fge::Kind::Float)
                {
                    auto& sl = it->slider;
                    sl.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
                    sl.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 16);
                    sl.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
                    sl.setRange (fge::lanes::rangeMin (i), fge::lanes::rangeMax (i));
                    if (d.centre > d.min && d.centre < d.max) sl.setSkewFactorFromMidPoint (d.centre);
                    sl.textFromValueFunction = [i] (double v) { auto t = fge::formatValue (def (i), (float) v); return t.length() > 9 ? juce::String (v, 2) : t; };
                    sl.setTooltip (fge::tooltip (i));
                    sl.onDragStart = [this] { proc.undoManager()->beginNewTransaction ("Lane setting"); };
                    sl.onValueChange = [this, i, s = &sl] { if (! syncing) proc.laneSet (lane, def (i).id, (float) s->getValue()); };
                    sl.setDoubleClickReturnValue (true, d.def);
                    addAndMakeVisible (sl);
                }
                else
                {
                    auto& cb = it->combo;
                    if (d.kind == fge::Kind::Bool) cb.addItemList ({ "OFF", "ON" }, 1); else cb.addItemList (d.choices(), 1);
                    cb.setTooltip (fge::tooltip (i));
                    cb.onChange = [this, i, c = &cb] { if (! syncing) { proc.undoManager()->beginNewTransaction ("Lane setting"); proc.laneSet (lane, def (i).id, (float) (c->getSelectedItemIndex())); } };
                    addAndMakeVisible (cb);
                }
                items.push_back (std::move (it));
            }
            sync();
            layout (getWidth());
        }
        void sync()                                                       // the stored values -> the controls (undo, presets, the QUICK knobs)
        {
            syncing = true;
            for (auto& it : items)
            {
                const float v = proc.laneGet (lane, def (it->index).id);
                if (def (it->index).kind == fge::Kind::Float) { if (std::abs (it->slider.getValue() - v) > 1.0e-6) it->slider.setValue (v, juce::dontSendNotification); }
                else if (it->combo.getSelectedItemIndex() != (int) std::lround (v)) it->combo.setSelectedItemIndex ((int) std::lround (v), juce::dontSendNotification);
            }
            syncing = false;
        }
        void layout (int width)
        {
            const int cols = juce::jmax (1, width / 82), cw = width / cols, ch = 92;
            for (size_t k = 0; k < items.size(); ++k)
            {
                const int x = (int) (k % (size_t) cols) * cw, y = (int) (k / (size_t) cols) * ch;
                auto& it = *items[k];
                if (def (it.index).kind == fge::Kind::Float) it.slider.setBounds (x + 4, y, cw - 8, 66);
                else it.combo.setBounds (x + 4, y + 22, cw - 8, 22);
                it.label.setBounds (x, y + 66, cw, 22);
            }
            setSize (width, (int) ((items.size() + (size_t) cols - 1) / (size_t) cols) * ch + 8);
        }
        int count() const { return (int) items.size(); }
        bool setByTest (const juce::String& id, float v)                 // (tests: like a user turning that control)
        {
            for (auto& it : items) if (id == def (it->index).id) { if (def (it->index).kind == fge::Kind::Float) it->slider.setValue (v, juce::sendNotificationSync); else it->combo.setSelectedItemIndex ((int) v, juce::sendNotificationSync); return true; }
            return false;
        }
    private:
        struct Item { int index = 0; juce::Slider slider; juce::ComboBox combo; juce::Label label; };
        GeProcessor& proc;
        std::vector<std::unique_ptr<Item>> items;
        int lane = -1;
        bool syncing = false;
    };

    class LanePatchView : public juce::Component, private juce::Timer
    {
    public:
        explicit LanePatchView (GeProcessor& p) : proc (p)
        {
            for (auto* b : { &addBtn, &dupBtn, &delBtn, &clrBtn }) { addAndMakeVisible (b); b->setColour (juce::TextButton::buttonColourId, palette().control); }
            addBtn.setButtonText ("+ Add lane"); dupBtn.setButtonText ("Duplicate"); delBtn.setButtonText ("Delete"); clrBtn.setButtonText ("Clear");
            addBtn.setTooltip ("Add a lane (a new layer of the kick): SINE, NOISE, CLICK, TOK, HARDCORE, CLASSIC PUNCH.");
            dupBtn.setTooltip ("Copy the selected lane (all its values) into a free slot.");
            delBtn.setTooltip ("Remove the selected lane.");
            clrBtn.setTooltip ("Remove every lane (an empty patch).");
            addBtn.onClick = [this] { addMenu(); };
            dupBtn.onClick = [this] { if (const int k = proc.laneDuplicate (sel); k >= 0) select (k); };
            delBtn.onClick = [this] { proc.laneRemove (sel); select (firstUsed()); };
            clrBtn.onClick = [this] { proc.lanesClear(); select (-1); };
            allBtn.setClickingTogglesState (false);
            allBtn.setTooltip ("Every setting of the lane's engine (not only its 8 main knobs). Click again = back to the main knobs.");
            allBtn.onClick = [this] { showAll = ! showAll; rebuildInspector(); resized(); repaint(); };
            addChildComponent (allBtn);
            allView.setViewedComponent (&allPanel, false); allView.setScrollBarsShown (true, false);
            addChildComponent (allView);
            typeBox.addItemList (fge::Choices::laneTypes(), 1);
            groupBox.addItemList (fge::Choices::laneGroups(), 1);
            for (auto* c : { &typeBox, &groupBox }) addChildComponent (c);
            typeBox.setTooltip ("The lane's TYPE = which engine makes this layer.");
            groupBox.setTooltip ("DIRECT = straight to the mix; GROUP 1-4 = through that group's shared drive (lanes of one group are distorted together).");
            for (int g = 0; g < fge::lanes::numGroups; ++g)
            {
                const juce::String pre = "lg" + juce::String (g + 1) + "_";
                for (auto [id, lab] : { std::pair { "drive", "DRIVE" }, { "asym", "ASYM" }, { "tone", "TONE" }, { "level", "LEVEL" } })
                    groupKnobs[(size_t) g].push_back (makeKnob (pre + id, lab, palette().part[(size_t) (g % 5)], 30));
                auto& sb = groupShape[(size_t) g];
                sb.addItemList (fge::Choices::lgShapes(), 1); addAndMakeVisible (sb);
                groupShapeAtt[(size_t) g] = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, pre + "shape", sb);
            }
            select (firstUsed());
            startTimerHz (15);
        }
        ~LanePatchView() override { stopTimer(); allView.setViewedComponent (nullptr, false); typeAtt.reset(); groupAtt.reset(); for (auto& a : groupShapeAtt) a.reset(); coreKnobs.clear(); quickKnobs.clear(); stripKnobs.clear(); owned.clear(); }

        void setConsole (bool c) { if (c != console) { console = c; rebuildStrips(); resized(); repaint(); } }
        bool isConsole() const { return console; }
        int selectedLane() const { return sel; }
        void select (int k)
        {
            sel = k;
            rebuildInspector();
            resized(); repaint();
        }
        juce::Rectangle<int> waveSlot() const { return waveArea; }                         // (the editor puts the kick's waveform here)
        void refresh() { timerCallback(); }
        LaneParamPanel& allSettings() { return allPanel; }                                   // (tests)
        void showAllSettings (bool on) { showAll = on; rebuildInspector(); resized(); }   // (tests)                                                   // (tests: what the timer does)
        juce::Rectangle<int> laneBlock (int row) const { const auto u = usedLanes(); return row < (int) u.size() ? blockRect (row, u[(size_t) row]) : juce::Rectangle<int>(); }   // (tests)
        std::vector<int> usedLanes() const
        {
            std::vector<int> v;
            for (int k = 0; k < fge::lanes::numSlots; ++k) if (typeOf (k) != fge::lanes::Empty) v.push_back (k);
            return v;
        }

        void paint (juce::Graphics& g) override
        {
            const auto& c = palette();
            g.fillAll (c.ground);
            glassPanel (g, area.toFloat());
            glassPanel (g, inspArea.toFloat());
            glassPanel (g, groupArea.toFloat());
            g.setColour (c.textDim); g.setFont (juce::FontOptions (11.f));
            const int gw = (groupArea.getWidth() - 20) / fge::lanes::numGroups;
            for (int gi = 0; gi < fge::lanes::numGroups; ++gi)
            {
                g.setColour (c.part[(size_t) (gi % 5)]); g.fillRect (groupArea.getX() + 10 + gi * gw, groupArea.getY() + 8, 3, 14);
                g.setColour (c.silver); g.drawText ("GROUP " + juce::String (gi + 1), groupArea.getX() + 18 + gi * gw, groupArea.getY() + 8, gw - 100, 14, juce::Justification::left);
            }
            const auto used = usedLanes();
            if (used.empty())
            {
                g.setColour (c.textDim); g.setFont (juce::FontOptions (15.f));
                g.drawText ("Empty patch - add a lane (+ Add lane)", area, juce::Justification::centred);
            }
            else if (! console) paintTimeline (g, used);
            else paintConsole (g, used);
            // inspector title
            g.setColour (c.silver); g.setFont (juce::FontOptions (14.f, juce::Font::bold));
            const juce::String title = sel >= 0 && typeOf (sel) != fge::lanes::Empty ? "LANE " + juce::String (sel + 1) + "  " + laneName (sel) : juce::String ("NO LANE SELECTED");
            g.drawText (title, inspArea.getX() + 12, inspArea.getY() + 8, inspArea.getWidth() - 24, 18, juce::Justification::left);
            if (sel >= 0 && typeOf (sel) != fge::lanes::Empty)
            {
                g.setColour (c.textDim); g.setFont (juce::FontOptions (11.f));
                g.drawText ("LANE", inspArea.getX() + 12, inspCoreY - 16, 200, 14, juce::Justification::left);
                g.drawText (juce::String (fge::lanes::type (typeOf (sel)).name) + (showAll ? " ENGINE - ALL SETTINGS (" + juce::String (allPanel.count()) + ")" : juce::String (" ENGINE")), inspArea.getX() + 12, inspQuickY - 16, 360, 14, juce::Justification::left);
            }
        }

        void resized() override
        {
            auto r = getLocalBounds();
            auto bar = r.removeFromTop (30);
            for (auto* b : { &addBtn, &dupBtn, &delBtn, &clrBtn }) b->setBounds (bar.removeFromLeft (b == &addBtn ? 120 : 96).reduced (2, 2));
            r.removeFromTop (6);
            inspArea = r.removeFromRight (520);
            r.removeFromRight (12);
            groupArea = r.removeFromBottom (Knob::heightFor (30) + 36);
            r.removeFromBottom (10);
            waveArea = r.removeFromTop (120);
            r.removeFromTop (8);
            area = r;
            headW = console ? 0 : 150;
            trackX = area.getX() + headW; trackW = area.getWidth() - headW - 12;
            // inspector
            auto ia = inspArea.reduced (12);
            ia.removeFromTop (24);
            typeBox.setBounds (ia.getX(), ia.getY(), 170, 24); groupBox.setBounds (ia.getX() + 180, ia.getY(), 130, 24);
            inspCoreY = ia.getY() + 50;
            const int kw = ia.getWidth() / 6, kh = Knob::heightFor (34);
            for (size_t i = 0; i < coreKnobs.size(); ++i) coreKnobs[i]->setBounds (ia.getX() + (int) (i % 6) * kw, inspCoreY + (int) (i / 6) * (kh + 4), kw - 2, kh);
            inspQuickY = inspCoreY + 2 * (kh + 4) + 26;
            const int qw = ia.getWidth() / 4;
            for (size_t i = 0; i < quickKnobs.size(); ++i) quickKnobs[i]->setBounds (ia.getX() + (int) (i % 4) * qw, inspQuickY + (int) (i / 4) * (kh + 4), qw - 2, kh);
            allBtn.setBounds (ia.getRight() - 120, ia.getY(), 120, 24);
            allView.setBounds (ia.getX(), inspQuickY, ia.getWidth(), ia.getBottom() - inspQuickY);
            allPanel.layout (allView.getMaximumVisibleWidth());
            // groups
            const int gw = (groupArea.getWidth() - 20) / fge::lanes::numGroups;
            for (int g = 0; g < fge::lanes::numGroups; ++g)
            {
                const int gx = groupArea.getX() + 10 + g * gw;
                groupShape[(size_t) g].setBounds (gx + gw - 86, groupArea.getY() + 5, 76, 20);
                const int kw2 = (gw - 10) / 4;
                for (size_t i = 0; i < groupKnobs[(size_t) g].size(); ++i) groupKnobs[(size_t) g][i]->setBounds (gx + (int) i * kw2, groupArea.getY() + 30, kw2 - 2, Knob::heightFor (30));
            }
            layoutStrips();
        }

        void mouseDown (const juce::MouseEvent& e) override
        {
            const auto used = usedLanes();
            for (size_t row = 0; row < used.size(); ++row)
            {
                const int k = used[row];
                if (console)
                {
                    if (stripHead (row).contains (e.getPosition())) { select (k); return; }
                    if (msBox (stripHead (row), 0).contains (e.getPosition())) { flip (k, fge::lanes::FMute); return; }
                    if (msBox (stripHead (row), 1).contains (e.getPosition())) { flip (k, fge::lanes::FSolo); return; }
                    continue;
                }
                const auto rr = rowRect ((int) row);
                if (! rr.contains (e.getPosition())) continue;
                if (msBox (headRect ((int) row), 0).contains (e.getPosition())) { flip (k, fge::lanes::FMute); return; }
                if (msBox (headRect ((int) row), 1).contains (e.getPosition())) { flip (k, fge::lanes::FSolo); return; }
                select (k);
                const auto blk = blockRect ((int) row, k);
                if (e.x >= trackX && blk.expanded (6, 0).contains (e.getPosition()))
                {
                    drag = { k, std::abs (e.x - blk.getRight()) <= 6 ? 2 : std::abs (e.x - blk.getX()) <= 6 ? 1 : 0, e.x, value (k, fge::lanes::FStart), value (k, fge::lanes::FLength) };
                    proc.undoManager()->beginNewTransaction ("Move lane");
                    for (int f : { fge::lanes::FStart, fge::lanes::FLength }) if (auto* prm = param (k, f)) prm->beginChangeGesture();
                    viewMs = visibleMs();                               // (the scale stays while dragging)
                }
                return;
            }
        }
        void mouseDrag (const juce::MouseEvent& e) override
        {
            if (drag.lane < 0) return;
            const float dms = (float) (e.x - drag.x0) / (float) juce::jmax (1, trackW) * viewMs;
            auto snap = [&] (float v) { return e.mods.isShiftDown() ? v : std::round (v); };
            const float end0 = drag.start0 + drag.len0;
            if (drag.mode == 0) set (drag.lane, fge::lanes::FStart, snap (juce::jlimit (0.f, 1000.f, drag.start0 + dms)));
            else if (drag.mode == 2) set (drag.lane, fge::lanes::FLength, snap (juce::jlimit (5.f, 2000.f, drag.len0 + dms)));
            else
            {
                const float s = snap (juce::jlimit (0.f, end0 - 5.f, drag.start0 + dms));
                set (drag.lane, fge::lanes::FStart, s); set (drag.lane, fge::lanes::FLength, end0 - s);
            }
            repaint();
        }
        void mouseUp (const juce::MouseEvent&) override
        {
            if (drag.lane >= 0) for (int f : { fge::lanes::FStart, fge::lanes::FLength }) if (auto* prm = param (drag.lane, f)) prm->endChangeGesture();
            drag = {};
            viewMs = 0.f;
        }
        void mouseMove (const juce::MouseEvent& e) override
        {
            auto cur = juce::MouseCursor::NormalCursor;
            if (! console)
            {
                const auto used = usedLanes();
                for (size_t row = 0; row < used.size(); ++row)
                {
                    const auto blk = blockRect ((int) row, used[row]);
                    if (! blk.expanded (6, 0).contains (e.getPosition())) continue;
                    cur = std::abs (e.x - blk.getRight()) <= 6 || std::abs (e.x - blk.getX()) <= 6 ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::DraggingHandCursor;
                }
            }
            setMouseCursor (cur);
        }

    private:
        using Knob = doomsday::flat::Knob;
        struct Drag { int lane = -1, mode = 0, x0 = 0; float start0 = 0.f, len0 = 0.f; };

        int typeOf (int k) const { return k < 0 ? 0 : (int) std::lround (proc.apvts.getRawParameterValue (def (fge::lanes::slotParam (k, fge::lanes::FType)).id)->load()); }
        float value (int k, int field) const { return proc.apvts.getRawParameterValue (def (fge::lanes::slotParam (k, field)).id)->load(); }
        juce::RangedAudioParameter* param (int k, int field) const { return proc.apvts.getParameter (def (fge::lanes::slotParam (k, field)).id); }
        void set (int k, int field, float v) { if (auto* p = param (k, field)) p->setValueNotifyingHost (p->convertTo0to1 (v)); }
        void flip (int k, int field)
        {
            proc.undoManager()->beginNewTransaction (field == fge::lanes::FMute ? "Mute lane" : "Solo lane");
            if (auto* p = param (k, field)) { p->beginChangeGesture(); p->setValueNotifyingHost (value (k, field) > 0.5f ? 0.f : 1.f); p->endChangeGesture(); }
            repaint();
        }
        juce::String laneName (int k) const
        {
            auto t = proc.apvts.state.getChildWithName (fge::lanepatch::tag);
            for (auto c : t) if ((int) c.getProperty ("slot", -1) == k) return c.getProperty ("name", fge::lanes::type (typeOf (k)).name).toString();
            return fge::lanes::type (typeOf (k)).name;
        }
        int firstUsed() const { const auto u = usedLanes(); return u.empty() ? -1 : u.front(); }
        juce::Colour colourOf (int type) const
        {
            const auto& c = palette();
            switch (type)
            {
                case fge::lanes::Sine: return c.part[3]; case fge::lanes::Noise: return c.part[5]; case fge::lanes::Click: return c.part[4];
                case fge::lanes::Tok: return c.part[1]; case fge::lanes::Hardcore: return c.part[2]; case fge::lanes::ClassicPunch: return c.part[0];
                default: return c.textDim;
            }
        }

        // ---- the time axis: 0 .. the longest lane end (+ release), rounded up to 100 ms (fixed while dragging)
        float visibleMs() const
        {
            if (viewMs > 0.f) return viewMs;
            float m = 300.f;
            for (int k : usedLanes()) m = juce::jmax (m, value (k, fge::lanes::FStart) + value (k, fge::lanes::FLength) + value (k, fge::lanes::FRelease));
            return std::ceil ((m * 1.1f) / 100.f) * 100.f;
        }
        int xOf (float ms) const { return trackX + (int) std::lround (ms / visibleMs() * (float) trackW); }
        juce::Rectangle<int> rowRect (int row) const { return { area.getX(), area.getY() + 26 + row * rowH(), area.getWidth(), rowH() - 2 }; }
        juce::Rectangle<int> headRect (int row) const { return rowRect (row).withWidth (headW); }
        juce::Rectangle<int> blockRect (int row, int k) const
        {
            const auto rr = rowRect (row).reduced (0, 3);
            const int x0 = xOf (value (k, fge::lanes::FStart)), x1 = xOf (value (k, fge::lanes::FStart) + value (k, fge::lanes::FLength));
            return { x0, rr.getY(), juce::jmax (4, x1 - x0), rr.getHeight() };
        }
        int rowH() const { return juce::jlimit (22, 34, (area.getHeight() - 30) / juce::jmax (1, (int) usedLanes().size())); }
        static juce::Rectangle<int> msBox (juce::Rectangle<int> head, int which) { return { head.getRight() - 46 + which * 22, head.getCentreY() - 9, 20, 18 }; }

        void paintTimeline (juce::Graphics& g, const std::vector<int>& used)
        {
            const auto& c = palette();
            const float vis = visibleMs();
            // ruler
            g.setFont (juce::FontOptions (10.f));
            const float step = vis <= 400.f ? 50.f : vis <= 1000.f ? 100.f : 200.f;
            for (float t = 0.f; t <= vis + 0.1f; t += step)
            {
                const int x = xOf (t);
                g.setColour (c.grid); g.drawVerticalLine (x, (float) area.getY() + 22.f, (float) area.getBottom() - 6.f);
                g.setColour (c.textDim); g.drawText (juce::String ((int) t) + " ms", x - 30, area.getY() + 6, 60, 14, juce::Justification::centred);
            }
            for (size_t row = 0; row < used.size(); ++row)
            {
                const int k = used[row];
                const auto rr = rowRect ((int) row), head = headRect ((int) row);
                const bool isSel = k == sel, mute = value (k, fge::lanes::FMute) > 0.5f, solo = value (k, fge::lanes::FSolo) > 0.5f;
                const auto col = colourOf (typeOf (k)).withMultipliedAlpha (mute ? 0.35f : 1.f);
                if (isSel) { g.setColour (c.control.brighter (0.15f)); g.fillRect (rr.withX (area.getX() + 4).withWidth (area.getWidth() - 8)); }
                g.setColour (c.silver.withMultipliedAlpha (mute ? 0.5f : 1.f)); g.setFont (juce::FontOptions (12.f, juce::Font::bold));
                g.drawText (juce::String (k + 1) + "  " + laneName (k), head.reduced (10, 0).withTrimmedRight (48), juce::Justification::centredLeft);
                for (int w = 0; w < 2; ++w)
                {
                    const auto bx = msBox (head, w).toFloat();
                    const bool on = w == 0 ? mute : solo;
                    g.setColour (on ? (w == 0 ? c.red : c.part[1]) : c.control); g.fillRoundedRectangle (bx, 3.f);
                    g.setColour (on ? c.ground : c.textDim); g.setFont (juce::FontOptions (11.f, juce::Font::bold)); g.drawText (w == 0 ? "M" : "S", bx, juce::Justification::centred);
                }
                // the block: START .. END, then the RELEASE fading out
                const auto blk = blockRect ((int) row, k);
                const int relX = xOf (value (k, fge::lanes::FStart) + value (k, fge::lanes::FLength) + value (k, fge::lanes::FRelease));
                juce::ColourGradient fade (col.withAlpha (0.5f), (float) blk.getRight(), 0.f, col.withAlpha (0.f), (float) juce::jmax (relX, blk.getRight() + 1), 0.f, false);
                g.setGradientFill (fade); g.fillRect (juce::Rectangle<int> (blk.getRight(), blk.getY(), juce::jmax (0, relX - blk.getRight()), blk.getHeight()));
                g.setColour (col.withAlpha (isSel ? 0.95f : 0.75f)); g.fillRoundedRectangle (blk.toFloat(), 3.f);
                // the lane's own envelope shape inside its block (ATTACK -> DECAY -> SUSTAIN)
                juce::Path env; const float a = value (k, fge::lanes::FAttack), d = juce::jmax (1.f, value (k, fge::lanes::FDecay)), su = value (k, fge::lanes::FSustain), len = value (k, fge::lanes::FLength);
                for (int i = 0; i <= 40; ++i)
                {
                    const float ms = len * (float) i / 40.f;
                    const float e = ms < a ? ms / juce::jmax (0.001f, a) : su + (1.f - su) * std::exp (-(ms - a) * 4.6f / d);
                    const float x = (float) blk.getX() + (float) blk.getWidth() * (float) i / 40.f, y = (float) blk.getBottom() - 2.f - e * (float) (blk.getHeight() - 4);
                    if (i == 0) env.startNewSubPath (x, y); else env.lineTo (x, y);
                }
                g.setColour (c.ground.withAlpha (0.55f)); g.strokePath (env, juce::PathStrokeType (1.4f));
                g.setColour (c.ground); g.setFont (juce::FontOptions (11.f, juce::Font::bold));
                if (blk.getWidth() > 60) g.drawText (fge::lanes::type (typeOf (k)).name, blk.reduced (6, 0), juce::Justification::centredLeft);
                // the edges you can drag
                g.setColour (c.ground.withAlpha (0.6f)); g.fillRect (blk.getRight() - 3, blk.getY() + 4, 2, blk.getHeight() - 8); g.fillRect (blk.getX() + 1, blk.getY() + 4, 2, blk.getHeight() - 8);
            }
        }

        // ---- CONSOLE: one strip per lane
        juce::Rectangle<int> stripRect (size_t i) const
        {
            const int n = juce::jmax (1, (int) usedLanes().size()), w = juce::jlimit (80, 130, (area.getWidth() - 20) / n);
            return { area.getX() + 10 + (int) i * w, area.getY() + 8, w - 6, area.getHeight() - 16 };
        }
        juce::Rectangle<int> stripHead (size_t i) const { return stripRect (i).withHeight (40); }
        void paintConsole (juce::Graphics& g, const std::vector<int>& used)
        {
            const auto& c = palette();
            for (size_t i = 0; i < used.size(); ++i)
            {
                const int k = used[i];
                const auto r = stripRect (i);
                g.setColour (k == sel ? c.control.brighter (0.15f) : c.control); g.fillRoundedRectangle (r.toFloat(), 4.f);
                g.setColour (colourOf (typeOf (k))); g.fillRect (r.getX(), r.getY(), r.getWidth(), 3);
                g.setColour (c.silver); g.setFont (juce::FontOptions (11.f, juce::Font::bold));
                g.drawFittedText (juce::String (k + 1) + " " + laneName (k), r.getX() + 4, r.getY() + 6, r.getWidth() - 8, 14, juce::Justification::centred, 1);
                const auto head = stripHead (i);
                for (int w = 0; w < 2; ++w)
                {
                    const auto bx = msBox (head.withY (head.getY() + 12), w).withX (r.getCentreX() - 22 + w * 24).toFloat();
                    const bool on = value (k, w == 0 ? fge::lanes::FMute : fge::lanes::FSolo) > 0.5f;
                    g.setColour (on ? (w == 0 ? c.red : c.part[1]) : c.ground); g.fillRoundedRectangle (bx, 3.f);
                    g.setColour (on ? c.ground : c.textDim); g.drawText (w == 0 ? "M" : "S", bx, juce::Justification::centred);
                }
            }
        }
        void rebuildStrips()
        {
            stripKnobs.clear(); stripFor.clear();
            if (! console) return;
            for (int k : usedLanes())
            {
                const juce::String pre = "ln" + juce::String (k + 1) + "_";
                std::vector<std::unique_ptr<Knob>> v;
                const auto col = colourOf (typeOf (k));
                for (auto [id, lab] : { std::pair { "level", "LEVEL" }, { "start", "START" }, { "length", "LENGTH" } }) v.push_back (std::unique_ptr<Knob> (makeKnob (pre + id, lab, col, 30, false)));
                for (int q = 0; q < 3; ++q) if (fge::lanes::quickTarget (typeOf (k), q) >= 0) v.push_back (std::unique_ptr<Knob> (makeQuick (k, q, col, 30)));
                stripKnobs.push_back (std::move (v)); stripFor.push_back (k);
            }
            layoutStrips();
        }
        void layoutStrips()
        {
            for (size_t i = 0; i < stripKnobs.size(); ++i)
            {
                const auto r = stripRect (i);
                int y = r.getY() + 44;
                for (auto& kn : stripKnobs[i]) { kn->setBounds (r.getX() + 2, y, r.getWidth() - 4, Knob::heightFor (30)); y += Knob::heightFor (30) + 2; }
            }
        }

        // ---- the INSPECTOR of the selected lane (rebuilt on every selection)
        Knob* makeKnob (const juce::String& id, const juce::String& label, juce::Colour col, int d, bool own = true)
        {
            auto* k = new Knob (proc.apvts, id, label, col, def (fge::lanes::idIndex (id)).unit == fge::Unit::Bip, d);
            addAndMakeVisible (k);
            if (own) owned.push_back (std::unique_ptr<Knob> (k));
            return k;
        }
        Knob* makeQuick (int k, int q, juce::Colour col, int d)
        {
            const int tgt = fge::lanes::quickTarget (typeOf (k), q);
            juce::String nm = def (tgt).name;
            for (auto* pre : { "HC ", "Sine ", "Noise ", "Global Click ", "Click ", "Tok ", "Classic Punch ", "Punch Classic " }) if (nm.startsWith (pre)) nm = nm.substring ((int) std::strlen (pre));
            auto* kn = new Knob (proc.apvts, "ln" + juce::String (k + 1) + "_q" + juce::String (q + 1), nm.toUpperCase(), col, false, d);
            kn->slider.textFromValueFunction = [tgt] (double v) { return fge::formatValue (def (tgt), fge::lanes::quickToValue (tgt, (float) v)); };
            kn->slider.updateText();
            kn->slider.setTooltip (fge::tooltip (tgt));
            addAndMakeVisible (kn);
            return kn;
        }
        void rebuildInspector()
        {
            typeAtt.reset(); groupAtt.reset();
            coreKnobs.clear(); quickKnobs.clear();
            const bool has = sel >= 0 && typeOf (sel) != fge::lanes::Empty;
            typeBox.setVisible (has); groupBox.setVisible (has);
            dupBtn.setEnabled (has); delBtn.setEnabled (has);
            if (has)
            {
                const juce::String pre = "ln" + juce::String (sel + 1) + "_";
                typeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, pre + "type", typeBox);
                groupAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, pre + "group", groupBox);
                const auto col = colourOf (typeOf (sel));
                for (auto [id, lab] : { std::pair { "start", "START" }, { "length", "LENGTH" }, { "level", "LEVEL" }, { "pan", "PAN" }, { "pitch", "PITCH" }, { "drive", "LANE DRIVE" },
                                        { "attack", "ATTACK" }, { "decay", "DECAY" }, { "sustain", "SUSTAIN" }, { "release", "RELEASE" }, { "lowcut", "LOW CUT" }, { "highcut", "HIGH CUT" } })
                    coreKnobs.push_back (std::unique_ptr<Knob> (makeKnob (pre + id, lab, col, 34, false)));
                if (! showAll)
                    for (int q = 0; q < fge::lanes::numQuick; ++q)
                        if (fge::lanes::quickTarget (typeOf (sel), q) >= 0) quickKnobs.push_back (std::unique_ptr<Knob> (makeQuick (sel, q, col, 34)));
            }
            allBtn.setVisible (has); allView.setVisible (has && showAll);
            allBtn.setColour (juce::TextButton::buttonColourId, showAll ? palette().control.brighter (0.25f) : palette().control);
            allPanel.setLane (has && showAll ? sel : -1, has ? typeOf (sel) : 0);
            rebuildStrips();
        }

        void addMenu()
        {
            juce::PopupMenu m;
            for (int t = 1; t < fge::lanes::NumTypes; ++t) m.addItem (t, fge::lanes::type (t).name);
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&addBtn), [safe = juce::Component::SafePointer<LanePatchView> (this)] (int t)
            {
                if (safe == nullptr || t <= 0) return;
                if (! safe->proc.apvts.getRawParameterValue ("lanes_on")->load()) if (auto* p = safe->proc.apvts.getParameter ("lanes_on")) p->setValueNotifyingHost (1.f);
                if (const int k = safe->proc.laneAdd (t); k >= 0) safe->select (k);
            });
        }

        void timerCallback() override
        {
            // the patch can change from outside (undo, a preset, automation of TYPE): follow it
            std::vector<int> sig;
            for (int k = 0; k < fge::lanes::numSlots; ++k) sig.push_back (typeOf (k));
            if (sig != lastSig)
            {
                lastSig = sig;
                if (sel >= 0 && typeOf (sel) == fge::lanes::Empty) sel = firstUsed();
                if (sel < 0) sel = firstUsed();
                rebuildInspector(); resized();
            }
            repaint (area);
        }

        GeProcessor& proc;
        juce::TextButton addBtn, dupBtn, delBtn, clrBtn, allBtn { "All settings" };
        LaneParamPanel allPanel { proc };
        juce::Viewport allView;
        bool showAll = false;
        juce::ComboBox typeBox, groupBox;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> typeAtt, groupAtt;
        std::vector<std::unique_ptr<Knob>> owned, coreKnobs, quickKnobs;
        std::vector<std::vector<std::unique_ptr<Knob>>> stripKnobs;
        std::vector<int> stripFor, lastSig;
        std::array<std::vector<Knob*>, fge::lanes::numGroups> groupKnobs {};
        std::array<juce::ComboBox, fge::lanes::numGroups> groupShape;
        std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>, fge::lanes::numGroups> groupShapeAtt;
        juce::Rectangle<int> area, inspArea, groupArea, waveArea;
        int headW = 150, trackX = 0, trackW = 1, inspCoreY = 0, inspQuickY = 0, sel = -1;
        bool console = false;
        Drag drag;
        float viewMs = 0.f;
    };
}
