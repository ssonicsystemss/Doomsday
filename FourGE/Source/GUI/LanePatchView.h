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
#include "../DSP/Lanes/LaneFx.h"
#include "../DSP/Mod/Mod.h"
#include "EnvEditor.h"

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
            items.clear(); lane = slot; curType = type;
            if (slot < 0 || type == fge::lanes::Empty) { setSize (getWidth(), 10); return; }
            for (int i = 0; i < P::count; ++i)
            {
                const auto& d = def (i);
                if (! fge::lanes::belongs (type, d.id)) continue;
                auto it = std::make_unique<Item>(); it->index = i;
                const juce::String nm = fge::lanes::shortName (i);                // (no engine name in front: "RAW CLASSIC SNAP" -> "SNAP")
                const int onKnob = fge::lanepatch::laneQuickOf (proc.apvts, slot, i);
                it->label.setText ((onKnob >= 0 ? "K" + juce::String (onKnob + 1) + "  " : juce::String()) + nm.toUpperCase(), juce::dontSendNotification);
                if (onKnob >= 0) it->label.setColour (juce::Label::textColourId, palette().silver);
                it->label.setJustificationType (juce::Justification::centred);
                it->label.setFont (juce::FontOptions (10.f)); it->label.setColour (juce::Label::textColourId, palette().textDim);
                it->label.setTooltip (fge::tooltip (i) + "\nRight-click: put it on one of the lane's 8 knobs (K1..K8) - then it can be automated, modulated and varied.");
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
                for (juce::Component* c : { (juce::Component*) &it->slider, (juce::Component*) &it->combo, (juce::Component*) &it->label }) c->addMouseListener (this, true);
                items.push_back (std::move (it));
            }
            curType = type;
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
        std::function<void()> onAssigned;                                  // (the view refreshes its knobs)
        // ASSIGN TO KNOB: right-click any value -> one of the lane's 8 knobs
        void mouseDown (const juce::MouseEvent& e) override
        {
            if (! e.mods.isPopupMenu()) return;
            for (auto& it : items)
                if (e.eventComponent == &it->slider || e.eventComponent == &it->combo || e.eventComponent == &it->label || it->slider.isParentOf (e.eventComponent))
                {
                    juce::PopupMenu m;
                    m.addSectionHeader ("Put on a knob of this lane (automation / modulation / variation)");
                    for (int q = 0; q < fge::lanes::numQuick; ++q)
                    {
                        const int t = fge::lanepatch::laneQuickTarget (proc.apvts, lane, q);
                        m.addItem (q + 1, "K" + juce::String (q + 1) + (t >= 0 ? "  (now: " + juce::String (def (t).name) + ")" : juce::String ("  (free)")), true, t == it->index);
                    }
                    const int index = it->index;
                    m.showMenuAsync (juce::PopupMenu::Options(), [safe = juce::Component::SafePointer<LaneParamPanel> (this), index] (int r)
                    {
                        if (safe == nullptr || r <= 0) return;
                        safe->assignForTest (r - 1, def (index).id);
                    });
                    return;
                }
        }
        bool assignForTest (int q, const juce::String& id)
        {
            proc.undoManager()->beginNewTransaction ("Assign to knob");
            const bool ok = fge::lanepatch::assignQuick (proc.apvts, lane, q, id, proc.undoManager());
            if (ok) { setLane (lane, curType); if (onAssigned) onAssigned(); }
            return ok;
        }
        bool setByTest (const juce::String& id, float v)                 // (tests: like a user turning that control)
        {
            for (auto& it : items) if (id == def (it->index).id) { if (def (it->index).kind == fge::Kind::Float) it->slider.setValue (v, juce::sendNotificationSync); else it->combo.setSelectedItemIndex ((int) v, juce::sendNotificationSync); return true; }
            return false;
        }
    private:
        struct Item { int index = 0; juce::Slider slider; juce::ComboBox combo; juce::Label label; };
        GeProcessor& proc;
        std::vector<std::unique_ptr<Item>> items;
        int lane = -1, curType = 0;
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
            for (int t = 0; t < numTabs; ++t)
            {
                auto& b = tabBtn[(size_t) t];
                b.setButtonText (t == 0 ? "LANE" : t == 1 ? "FX" : t == 2 ? "MOD" : "ENV");
                b.setTooltip (t == 0 ? "The lane: timing, envelope, level and its engine's knobs." : t == 1 ? "The lane's own FX rack: 6 slots in order (drive, clip, filters, EQ, compressor, reverb ...)." : "The modulations that move this lane's knobs (LFO, envelopes, macros, velocity ...).");
                b.onClick = [this, t] { showTab (t); };
                addChildComponent (b);
            }
            for (int m = 0; m < 4; ++m)                                       // the full effect PAGES for this lane
            {
                auto& b = pageBtn[(size_t) m];
                b.setButtonText ("+ " + juce::String (fge::lanepatch::pageModules()[(size_t) m].name) + " page");
                b.setTooltip ("Put a " + juce::String (fge::lanepatch::pageModules()[(size_t) m].name) + " module of the full effect page on THIS lane (location LANE n) and open the page.");
                b.onClick = [this, m]
                {
                    if (sel < 0) return;
                    proc.undoManager()->beginNewTransaction ("Add page module");
                    const int st = fge::lanepatch::addModuleToLane (proc.apvts, m, sel, proc.undoManager());
                    static const int page[4] { 4, 5, 6, 7 };                    // DIST, SCREECH (filters), EQ, DYN
                    if (onOpenPage) onOpenPage (page[m], st);
                };
                addChildComponent (b);
            }
            for (int w = 0; w < 2; ++w)                                       // ENV tab: the drawn AMP / PITCH envelope of the lane
            {
                envEd[(size_t) w] = std::make_unique<EnvEditor>();
                addChildComponent (*envEd[(size_t) w]);
                envEd[(size_t) w]->onCommit = [this, w] (const env::Shape& sh) { if (sel >= 0) proc.laneSetEnv (sel, w, sh.toString()); };
                auto& rb = envReset[(size_t) w];
                rb.setButtonText (w == 0 ? "Back to ADSR" : "No pitch curve");
                rb.setTooltip (w == 0 ? "Remove the drawn AMP envelope: the lane's ADSR plays again." : "Remove the drawn PITCH envelope.");
                rb.onClick = [this, w] { if (sel >= 0) { proc.laneSetEnv (sel, w, {}); rebuildInspector(); repaint(); } };
                addChildComponent (rb);
            }
            addModBtn.setButtonText ("+ Add modulation");
            addModBtn.onClick = [this] { addModulation(); };
            addChildComponent (addModBtn);
            allBtn.setClickingTogglesState (false);
            allBtn.setTooltip ("Every setting of the lane's engine (not only its 8 main knobs). Click again = back to the main knobs.");
            allBtn.onClick = [this] { showAll = ! showAll; rebuildInspector(); resized(); repaint(); };
            addChildComponent (allBtn);
            allView.setViewedComponent (&allPanel, false); allView.setScrollBarsShown (true, false);
            allPanel.onAssigned = [this] { rebuildStrips(); repaint(); };
            addChildComponent (allView);
            typeBox.addItemList (fge::Choices::laneTypes(), 1);
            groupBox.addItemList (fge::Choices::laneGroups(), 1);
            stickBox.addItemList (fge::Choices::stickNotes(), 1);
            stickBtn.setClickingTogglesState (true);
            stickBtn.setColour (juce::TextButton::buttonOnColourId, palette().red); stickBtn.setColour (juce::TextButton::textColourOnId, palette().ground);
            stickBtn.setTooltip ("STICK TO: ON = this lane always plays on the NOTE chosen next to it, whatever note plays the kick (its PITCH knob still moves it from there). OFF = it follows the played note.");
            stickBox.setTooltip ("The note this lane sticks to (STICK TO on).");
            for (auto* c : { (juce::Component*) &typeBox, (juce::Component*) &groupBox, (juce::Component*) &stickBtn, (juce::Component*) &stickBox }) addChildComponent (c);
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
            closeBtn.setTooltip ("Close the lane window (Esc, or click outside it).");
            closeBtn.onClick = [this] { closeLane(); };
            addChildComponent (closeBtn);
            nameEd.setJustification (juce::Justification::centredLeft);
            nameEd.setFont (juce::FontOptions (12.f, juce::Font::bold));
            nameEd.onReturnKey = [this] { commitRename(); };
            nameEd.onFocusLost = [this] { commitRename(); };
            nameEd.onEscapeKey = [this] { renaming = -1; nameEd.setVisible (false); };
            addChildComponent (nameEd);
            setWantsKeyboardFocus (true);
            select (firstUsed());
            startTimerHz (15);
        }
        ~LanePatchView() override { stopTimer(); allView.setViewedComponent (nullptr, false); typeAtt.reset(); groupAtt.reset(); stickAtt.reset(); stickNoteAtt.reset(); for (auto& a : groupShapeAtt) a.reset(); coreKnobs.clear(); quickKnobs.clear(); stripKnobs.clear(); owned.clear(); }

        void setConsole (bool c) { if (c != console) { console = c; rebuildStrips(); resized(); repaint(); } }
        bool isConsole() const { return console; }
        int selectedLane() const { return sel; }
        void select (int k)
        {
            sel = k;
            rebuildInspector();
            resized(); repaint();
        }
        // the LANE WINDOW (owner 2026-12-04: the right panel only took space - now a double-click on a lane opens it over the lanes)
        void openLane (int k, int t = 0)
        {
            if (k < 0 || typeOf (k) == fge::lanes::Empty) return;
            sel = k; tab = juce::jlimit (0, numTabs - 1, t); inspOpen = true;
            rebuildInspector(); resized(); repaint();
            if (isShowing()) grabKeyboardFocus();
        }
        void closeLane() { if (! inspOpen) return; inspOpen = false; rebuildInspector(); resized(); repaint(); }
        bool laneWindowOpen() const { return inspOpen; }
        juce::Rectangle<int> laneWindow() const { return inspOpen ? inspArea : juce::Rectangle<int>(); }
        bool keyPressed (const juce::KeyPress& k) override { if (k == juce::KeyPress::escapeKey && inspOpen) { closeLane(); return true; } return false; }
        void renameForTest (int k, const juce::String& n) { startRename (k, {}); nameEd.setText (n, false); commitRename(); }
        juce::Rectangle<int> waveSlot() const { return waveArea; }                         // (the editor puts the kick's waveform here)
        void refresh() { timerCallback(); }
        std::function<void (int page, int stage)> onOpenPage;                 // (the editor: open DIST / FILTER / EQ / DYN set to this lane)
        // LANE | FX | MOD (owner 2026-11-29: jump to a lane's effects / modulation in one click)
        void showTab (int t) { tab = juce::jlimit (0, numTabs - 1, t); inspOpen = sel >= 0; rebuildInspector(); resized(); repaint(); }
        int currentTab() const { return tab; }
        int fxRowCount() const { return (int) fxRows.size(); }
        int modRowCount() const { return (int) modRows.size(); }
        void addModulationForTest() { addModulation(); }
        LaneParamPanel& allSettings() { return allPanel; }                                   // (tests)
        void showAllSettings (bool on) { showAll = on; inspOpen = inspOpen || sel >= 0; rebuildInspector(); resized(); }   // (tests)                                                   // (tests: what the timer does)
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
            if (! inspOpen) return;
            // ---- the LANE WINDOW (owner 2026-12-04: double-click a lane; X / Esc / a click outside closes it) - over the lanes
            juce::DropShadow (juce::Colours::black.withAlpha (0.65f), 28, {}).drawForRectangle (g, inspArea);
            g.setColour (c.ground); g.fillRoundedRectangle (inspArea.toFloat(), 6.f);
            glassPanel (g, inspArea.toFloat());
            g.setColour (laneColour (sel)); g.fillRect (inspArea.getX() + 1, inspArea.getY() + 1, inspArea.getWidth() - 2, 3);
            // inspector title
            g.setColour (c.silver); g.setFont (juce::FontOptions (14.f, juce::Font::bold));
            const juce::String title = sel >= 0 && typeOf (sel) != fge::lanes::Empty ? "LANE " + juce::String (sel + 1) + "  " + laneName (sel) : juce::String ("NO LANE SELECTED");
            g.drawText (title, inspArea.getX() + 12, inspArea.getY() + 8, inspArea.getWidth() - 24, 18, juce::Justification::left);
            if (sel >= 0 && typeOf (sel) != fge::lanes::Empty && tab == 1)
            {
                g.setColour (c.textDim); g.setFont (juce::FontOptions (11.f));
                g.drawText ("FX RACK - slot 1 first, then 2 ... 6 (the arrows move a slot)", inspArea.getX() + 12, inspArea.getY() + 34, 420, 14, juce::Justification::left);
                const auto on = fge::lanepatch::modulesOnLane (proc.apvts, sel);
                g.drawText ("THE FULL EFFECT PAGES ON THIS LANE: " + (on.isEmpty() ? juce::String ("none") : on), inspArea.getX() + 12, inspArea.getBottom() - 60, inspArea.getWidth() - 24, 14, juce::Justification::left);
            }
            if (sel >= 0 && typeOf (sel) != fge::lanes::Empty && tab == 3)
            {
                const int top = inspArea.getY() + 56, h = (inspArea.getBottom() - top - 70) / 2;
                g.setColour (c.textDim); g.setFont (juce::FontOptions (11.f));
                const bool drawnA = fge::lanepatch::laneEnv (proc.apvts, sel, 0).isNotEmpty(), drawnP = fge::lanepatch::laneEnv (proc.apvts, sel, 1).isNotEmpty();
                g.drawText (juce::String ("AMP over the lane's LENGTH") + (drawnA ? " - DRAWN (replaces the ADSR)" : " - the ADSR (draw to replace it)"), inspArea.getX() + 12, top, 360, 14, juce::Justification::left);
                g.drawText (juce::String ("PITCH +-24 st over the lane's LENGTH") + (drawnP ? " - DRAWN" : " - flat (draw a curve)"), inspArea.getX() + 12, top + h + 30, 360, 14, juce::Justification::left);
            }
            if (sel >= 0 && typeOf (sel) != fge::lanes::Empty && tab == 2)
            {
                g.setColour (c.textDim); g.setFont (juce::FontOptions (11.f));
                g.drawText (modRows.empty() ? "No modulation on this lane yet - + Add modulation" : "SOURCE  >  TARGET (this lane)  -  DEPTH", inspArea.getX() + 12, inspArea.getY() + 70, 420, 14, juce::Justification::left);
                for (auto& r : modRows)                                           // LIVE: where the target is right now (the engine's final value)
                {
                    const auto b = r->depth->getBounds();
                    const float v = juce::jlimit (0.f, 1.f, proc.getEngine().slotFinal[(size_t) r->slot].load (std::memory_order_relaxed));
                    g.setColour (c.control); g.fillRect (b.getX(), b.getBottom() + 1, b.getWidth() - 56, 3);
                    g.setColour (laneColour (sel)); g.fillRect (b.getX(), b.getBottom() + 1, (int) ((float) (b.getWidth() - 56) * v), 3);
                }
            }
            if (sel >= 0 && typeOf (sel) != fge::lanes::Empty && tab == 0)
            {
                g.setColour (c.textDim); g.setFont (juce::FontOptions (11.f));
                g.drawText ("LANE", inspArea.getX() + 12, inspCoreY - 16, 200, 14, juce::Justification::left);
                if (fge::lanes::isClassic (typeOf (sel)))
                {
                    g.setColour (c.silver); g.setFont (juce::FontOptions (12.f));
                    g.drawFittedText (juce::String (typeOf (sel) == fge::lanes::ClassicKick ? "CLASSIC KICK = the whole old 4GE kick in this lane (TOK / PUNCH / BODY / TAIL / SUB, SCREECH, SAMPLES, LAYERS, OSC, DIST / EQ / DYN)."
                                                                                            : "A part of the old 4GE kick in this lane.")
                                      + " Edit its sound on the pages at the top (Synthesis, Processing); this lane's own FX / MOD / ENV tabs, START / LEVEL / PAN / ADSR, groups and the effect pages at LANE "
                                      + juce::String (sel + 1) + " work on it like on any lane. Up to 4 CLASSIC lanes play.",
                                      inspArea.getX() + 12, inspQuickY - 4, inspArea.getWidth() - 24, 70, juce::Justification::topLeft, 5);
                }
                g.drawText (juce::String (fge::lanes::type (typeOf (sel)).name) + (showAll ? " ENGINE - ALL SETTINGS (" + juce::String (allPanel.count()) + ")" : juce::String (" ENGINE")), inspArea.getX() + 12, inspQuickY - 16, 360, 14, juce::Justification::left);
            }
        }

        void resized() override
        {
            auto r = getLocalBounds();
            auto bar = r.removeFromTop (30);
            for (auto* b : { &addBtn, &dupBtn, &delBtn, &clrBtn }) b->setBounds (bar.removeFromLeft (b == &addBtn ? 120 : 96).reduced (2, 2));
            r.removeFromTop (6);
            groupArea = r.removeFromBottom (Knob::heightFor (30) + 36);
            r.removeFromBottom (10);
            waveArea = r.removeFromTop (120);
            r.removeFromTop (8);
            area = r;
            inspArea = { area.getRight() - 560, area.getY(), 560, groupArea.getBottom() - area.getY() };   // (the LANE WINDOW, shown only when open: under the waveform, over the lanes + groups)
            closeBtn.setBounds (inspArea.getRight() - 34, inspArea.getY() + 6, 26, 22);
            headW = console ? 0 : 230;
            trackX = area.getX() + headW; trackW = area.getWidth() - headW - 12;
            // inspector
            auto ia = inspArea.reduced (12);
            ia.removeFromTop (24);
            typeBox.setBounds (ia.getX(), ia.getY(), 170, 24); groupBox.setBounds (ia.getX() + 180, ia.getY(), 130, 24);
            inspCoreY = ia.getY() + 50;
            const int kw = ia.getWidth() / 6, kh = Knob::heightFor (34);
            for (size_t i = 0; i < coreKnobs.size(); ++i) coreKnobs[i]->setBounds (ia.getX() + (int) (i % 6) * kw, inspCoreY + (int) (i / 6) * (kh + 4), kw - 2, kh);
            const int stickY = inspCoreY + 2 * (kh + 4) + 2;                       // STICK TO [ON] [NOTE]
            stickBtn.setBounds (ia.getX(), stickY, 100, 24); stickBox.setBounds (ia.getX() + 106, stickY, 90, 24);
            inspQuickY = stickY + 24 + 30;
            const int qw = ia.getWidth() / 4;
            for (size_t i = 0; i < quickKnobs.size(); ++i) quickKnobs[i]->setBounds (ia.getX() + (int) (i % 4) * qw, inspQuickY + (int) (i / 4) * (kh + 4), qw - 2, kh);
            allBtn.setBounds (ia.getRight() - 120, ia.getY(), 120, 24);
            for (int t = 0; t < numTabs; ++t) tabBtn[(size_t) t].setBounds (inspArea.getRight() - 44 - (numTabs - t) * 64, inspArea.getY() + 6, 62, 22);
            layoutFx (ia); layoutMod (ia);
            {
                const int top = inspArea.getY() + 56, h = (inspArea.getBottom() - top - 70) / 2;
                for (int w = 0; w < 2; ++w)
                {
                    if (envEd[(size_t) w] != nullptr) envEd[(size_t) w]->setBounds (ia.getX(), top + 18 + w * (h + 30), ia.getWidth(), h);
                    envReset[(size_t) w].setBounds (ia.getRight() - 130, top - 4 + w * (h + 30), 130, 20);
                }
            }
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
            for (int g = 0; g < fge::lanes::numGroups; ++g)                      // (the LANE WINDOW covers some group knobs: hidden while it is open)
            {
                groupShape[(size_t) g].setVisible (! (inspOpen && inspArea.intersects (groupShape[(size_t) g].getBounds())));
                for (auto* kn : groupKnobs[(size_t) g]) kn->setVisible (! (inspOpen && inspArea.intersects (kn->getBounds())));
            }
            layoutStrips();
        }

        void mouseDown (const juce::MouseEvent& e) override
        {
            if (inspOpen)
            {
                if (inspArea.contains (e.getPosition())) return;
                closeLane();                                                          // (a click outside closes the window)
            }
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
                if (fxModBox (headRect ((int) row), 0).contains (e.getPosition())) { openLane (k, 1); return; }
                if (fxModBox (headRect ((int) row), 1).contains (e.getPosition())) { openLane (k, 2); return; }
                if (colourBox (headRect ((int) row)).expanded (3).contains (e.getPosition())) { select (k); pickColour (k, colourBox (headRect ((int) row))); return; }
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
        void mouseDoubleClick (const juce::MouseEvent& e) override
        {
            if (inspOpen && inspArea.contains (e.getPosition())) return;
            const auto used = usedLanes();
            for (size_t row = 0; row < used.size(); ++row)
            {
                const int k = used[row];
                if (console) { if (stripHead (row).contains (e.getPosition())) { openLane (k); return; } continue; }
                if (! rowRect ((int) row).contains (e.getPosition())) continue;
                if (nameRect (headRect ((int) row)).contains (e.getPosition())) { startRename (k, nameRect (headRect ((int) row))); return; }   // double-click the NAME = rename
                if (e.x >= trackX) openLane (k);                                                                                            // double-click the lane = its window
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
        float stickVal (int k, int field) const { return proc.apvts.getRawParameterValue (def (fge::lanes::stickParam (k, field)).id)->load(); }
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
            juce::String n = fge::lanepatch::name (proc.apvts, k);
            if (stickVal (k, 0) > 0.5f) n << " @" << fge::Choices::stickNotes()[(int) std::lround (stickVal (k, 1))];   // STICK TO: the lane's note
            return n;
        }
        void startRename (int k, juce::Rectangle<int> r)
        {
            renaming = k;
            nameEd.setText (fge::lanepatch::name (proc.apvts, k), false);
            nameEd.setBounds (r.isEmpty() ? juce::Rectangle<int> (area.getX(), area.getY(), 200, 22) : r.withSizeKeepingCentre (r.getWidth(), 22));
            nameEd.setVisible (true);
            if (isShowing()) nameEd.grabKeyboardFocus();
            nameEd.selectAll();
        }
        void commitRename()
        {
            const int k = renaming;
            if (k < 0) return;
            renaming = -1;
            proc.laneRename (k, nameEd.getText());
            nameEd.setVisible (false);
            rebuildStrips(); repaint();
        }
        // the lane's COLOUR: 12 swatches + AUTO (= its role's colour) in a call-out
        struct ColourPicker : public juce::Component
        {
            std::function<void (juce::uint32)> onPick;
            ColourPicker() { setSize (4 * 28 + 8, 3 * 28 + 34); }
            juce::Rectangle<int> cell (int i) const { return { 4 + (i % 4) * 28, 4 + (i / 4) * 28, 24, 24 }; }
            void paint (juce::Graphics& g) override
            {
                for (int i = 0; i < 12; ++i) { g.setColour (juce::Colour (swatches()[(size_t) i])); g.fillRoundedRectangle (cell (i).toFloat(), 3.f); }
                g.setColour (palette().control); g.fillRoundedRectangle (4.f, 92.f, (float) getWidth() - 8.f, 24.f, 3.f);
                g.setColour (palette().silver); g.setFont (juce::FontOptions (11.f, juce::Font::bold)); g.drawText ("AUTO (role)", 4, 92, getWidth() - 8, 24, juce::Justification::centred);
            }
            void mouseUp (const juce::MouseEvent& e) override
            {
                juce::uint32 v = 1;
                for (int i = 0; i < 12; ++i) if (cell (i).contains (e.getPosition())) v = swatches()[(size_t) i];
                if (e.y >= 92) v = 0;
                if (v == 1) return;
                if (onPick) onPick (v);
                if (auto* box = findParentComponentOfClass<juce::CallOutBox>()) box->dismiss();
            }
        };
        void pickColour (int k, juce::Rectangle<int> near)
        {
            auto p = std::make_unique<ColourPicker>();
            p->onPick = [safe = juce::Component::SafePointer<LanePatchView> (this), k] (juce::uint32 v) { if (safe != nullptr) { safe->proc.laneSetColour (k, v); safe->rebuildInspector(); safe->repaint(); } };
            juce::CallOutBox::launchAsynchronously (std::move (p), near, this);
        }
        int firstUsed() const { const auto u = usedLanes(); return u.empty() ? -1 : u.front(); }
        juce::Colour colourOf (int type) const                              // the default colour = the lane's ROLE (PUNCH / BODY / TAIL / WEIGHT / SCREECH)
        {
            const auto& c = palette();
            const int r = fge::lanes::roleOf (type);
            return r >= 0 ? c.part[(size_t) juce::jmin (r, 4)] : c.part[5];
        }
        juce::Colour laneColour (int k) const                               // the lane's own colour (owner 2026-12-04), else its role's
        {
            if (const auto a = fge::lanepatch::colour (proc.apvts, k); a != 0) return juce::Colour (a);
            return colourOf (typeOf (k));
        }
        static const std::array<juce::uint32, 12>& swatches()
        {
            static const std::array<juce::uint32, 12> s { 0xffe33135, 0xfff0803c, 0xffe6c23c, 0xff8bc34a, 0xff3cb878, 0xff2ec4c4,
                                                         0xff3c8ce6, 0xff6a5ae6, 0xffb05ae6, 0xffe65aa8, 0xffd5d7da, 0xff8a8f98 };
            return s;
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
        static juce::Rectangle<int> colourBox (juce::Rectangle<int> head) { return { head.getX() + 8, head.getCentreY() - 6, 12, 12 }; }
        static juce::Rectangle<int> nameRect (juce::Rectangle<int> head) { return head.withTrimmedLeft (26).withTrimmedRight (110); }
        static juce::Rectangle<int> msBox (juce::Rectangle<int> head, int which) { return { head.getRight() - 46 + which * 22, head.getCentreY() - 9, 20, 18 }; }
        static juce::Rectangle<int> fxModBox (juce::Rectangle<int> head, int which) { return which == 0 ? juce::Rectangle<int> { head.getRight() - 106, head.getCentreY() - 9, 24, 18 } : juce::Rectangle<int> { head.getRight() - 80, head.getCentreY() - 9, 32, 18 }; }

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
                const auto col = laneColour (k).withMultipliedAlpha (mute ? 0.35f : 1.f);
                if (isSel) { g.setColour (c.control.brighter (0.15f)); g.fillRect (rr.withX (area.getX() + 4).withWidth (area.getWidth() - 8)); }
                g.setColour (c.silver.withMultipliedAlpha (mute ? 0.5f : 1.f)); g.setFont (juce::FontOptions (12.f, juce::Font::bold));
                g.drawText (juce::String (k + 1) + "  " + laneName (k), nameRect (head), juce::Justification::centredLeft);
                {   // the lane's COLOUR (click = pick one)
                    const auto cb = colourBox (head).toFloat();
                    g.setColour (laneColour (k)); g.fillRoundedRectangle (cb, 2.f);
                    g.setColour (c.ground.withAlpha (0.6f)); g.drawRoundedRectangle (cb, 2.f, 1.f);
                }
                for (int w = 0; w < 2; ++w)                                       // FX / MOD: jump to this lane's FX rack / modulation
                {
                    const auto bx = fxModBox (head, w).toFloat();
                    const bool lit = k == sel && tab == w + 1, used = w == 0 ? laneHasFx (k) : laneHasMod (k);
                    g.setColour (lit ? c.silver : c.control); g.fillRoundedRectangle (bx, 3.f);
                    g.setColour (lit ? c.ground : used ? laneColour (k) : c.textDim); g.setFont (juce::FontOptions (10.f, juce::Font::bold));
                    g.drawText (w == 0 ? "FX" : "MOD", bx, juce::Justification::centred);
                }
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
                g.setColour (laneColour (k)); g.fillRect (r.getX(), r.getY(), r.getWidth(), 3);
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
                const auto col = laneColour (k);
                for (auto [id, lab] : { std::pair { "level", "LEVEL" }, { "start", "START" }, { "length", "LENGTH" } }) v.push_back (std::unique_ptr<Knob> (makeKnob (pre + id, lab, col, 30, false)));
                for (int q = 0; q < 3; ++q) if (fge::lanepatch::laneQuickTarget (proc.apvts, k, q) >= 0) v.push_back (std::unique_ptr<Knob> (makeQuick (k, q, col, 30)));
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
                const int step = Knob::heightFor (30) + 2;
                for (auto& kn : stripKnobs[i])
                {   // only what fits in the strip (owner 2026-12-01: the strip knobs ran into the GROUP knobs) - the rest is in the lane panel
                    const bool fits = y + Knob::heightFor (30) <= r.getBottom() - 2
                                      && ! (inspOpen && inspArea.intersects (juce::Rectangle<int> (r.getX(), y, r.getWidth(), Knob::heightFor (30))));   // (not through the LANE WINDOW)
                    kn->setVisible (fits);
                    if (fits) kn->setBounds (r.getX() + 2, y, r.getWidth() - 4, Knob::heightFor (30));
                    y += step;
                }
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
            const int tgt = fge::lanepatch::laneQuickTarget (proc.apvts, k, q);
            auto* kn = new Knob (proc.apvts, "ln" + juce::String (k + 1) + "_q" + juce::String (q + 1), fge::lanes::shortName (tgt), col, false, d);
            kn->slider.textFromValueFunction = [tgt] (double v) { return fge::formatValue (def (tgt), fge::lanes::quickToValue (tgt, (float) v)); };
            kn->slider.updateText();
            kn->slider.setTooltip (fge::tooltip (tgt));
            addAndMakeVisible (kn);
            return kn;
        }
        // REVERSE BASS: its length = whole beats on the tempo (RB LENGTH) - the lane's LENGTH knob only counts in RB LENGTH = LANE LENGTH
        void syncLengthKnob()
        {
            if (coreKnobs.size() < 2 || sel < 0) return;
            const bool synced = typeOf (sel) == fge::lanes::ReverseBass && fge::lanepatch::getValue (proc.apvts, sel, "rb_length") < 3.5f;
            auto& kn = *coreKnobs[1];
            if (kn.isEnabled() == ! synced) return;
            kn.setEnabled (! synced); kn.setAlpha (synced ? 0.35f : 1.f);
            kn.slider.setTooltip (synced ? "REVERSE BASS: the length is whole beats on the tempo (REVERSE LENGTH in All settings). Set it to LANE LENGTH to use this knob." : juce::String());
        }
        void rebuildInspector()
        {
            typeAtt.reset(); groupAtt.reset(); stickAtt.reset(); stickNoteAtt.reset();
            coreKnobs.clear(); quickKnobs.clear(); fxRows.clear(); modRows.clear();
            const bool picked = sel >= 0 && typeOf (sel) != fge::lanes::Empty;
            const bool any = picked && inspOpen;                                  // (the LANE WINDOW: only while open)
            const bool has = any && tab == 0;
            typeBox.setVisible (has); groupBox.setVisible (has); stickBtn.setVisible (has); stickBox.setVisible (has);
            closeBtn.setVisible (any);
            dupBtn.setEnabled (picked); delBtn.setEnabled (picked);
            for (int t = 0; t < numTabs; ++t) { tabBtn[(size_t) t].setVisible (any && t < numTabs); tabBtn[(size_t) t].setColour (juce::TextButton::buttonColourId, t == tab ? palette().control.brighter (0.3f) : palette().control); }
            addModBtn.setVisible (any && tab == 2);
            for (auto& b : pageBtn) b.setVisible (any && tab == 1);
            for (int w = 0; w < 2; ++w)
            {
                envEd[(size_t) w]->setVisible (any && tab == 3); envReset[(size_t) w].setVisible (any && tab == 3);
                if (! (any && tab == 3)) continue;
                const float len = juce::jmax (5.f, proc.apvts.getRawParameterValue (def (fge::lanes::slotParam (sel, fge::lanes::FLength)).id)->load());
                EnvEditor::Axis ax; ax.spanMs = len;
                if (w == 0) { ax.label = [] (float v) { return juce::String ((int) std::lround (v * 100.f)) + " %"; }; ax.unit = "%"; ax.toUser = [] (float v) { return v * 100.f; }; ax.fromUser = [] (float x) { return x / 100.f; }; }
                else { ax.label = [] (float v) { return (v >= 0.f ? "+" : "") + juce::String (v * 24.f, 1) + " st"; }; ax.unit = "st"; ax.toUser = [] (float v) { return v * 24.f; }; ax.fromUser = [] (float x) { return x / 24.f; }; }
                envEd[(size_t) w]->setAxis (ax);
                envEd[(size_t) w]->setColour (laneColour (sel));
                const auto sh = fge::lanepatch::laneEnvShape (proc.apvts, sel, w);
                envEd[(size_t) w]->setShape (sh, w == 0 ? 0.f : -1.f, 1.f);
            }
            if (any && tab == 1) buildFx();
            if (any && tab == 2) buildMod();
            if (has)
            {
                const juce::String pre = "ln" + juce::String (sel + 1) + "_";
                typeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, pre + "type", typeBox);
                groupAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, pre + "group", groupBox);
                stickAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, pre + "stick", stickBtn);
                stickNoteAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, pre + "stick_note", stickBox);
                const auto col = laneColour (sel);
                for (auto [id, lab] : { std::pair { "start", "START" }, { "length", "LENGTH" }, { "level", "LEVEL" }, { "pan", "PAN" }, { "pitch", "PITCH" }, { "drive", "LANE DRIVE" },
                                        { "attack", "ATTACK" }, { "decay", "DECAY" }, { "sustain", "SUSTAIN" }, { "release", "RELEASE" }, { "lowcut", "LOW CUT" }, { "highcut", "HIGH CUT" } })
                    coreKnobs.push_back (std::unique_ptr<Knob> (makeKnob (pre + id, lab, col, 34, false)));
                if (! showAll)
                    for (int q = 0; q < fge::lanes::numQuick; ++q)
                        if (fge::lanepatch::laneQuickTarget (proc.apvts, sel, q) >= 0) quickKnobs.push_back (std::unique_ptr<Knob> (makeQuick (sel, q, col, 34)));
            }
            syncLengthKnob();
            allBtn.setVisible (has); allView.setVisible (has && showAll);
            fxSig = fxSignature(); modSig = modSignature();
            allBtn.setColour (juce::TextButton::buttonColourId, showAll ? palette().control.brighter (0.25f) : palette().control);
            allPanel.setLane (has && showAll ? sel : -1, has ? typeOf (sel) : 0);
            if (any) { auto ia = inspArea.reduced (12); ia.removeFromTop (24); layoutFx (ia); layoutMod (ia); }
            rebuildStrips();
        }

        // ---- FX tab: 6 slots (type + A / B / C + MIX, the knobs named by the type), arrows move a slot (swap with its neighbour)
        juce::String fxSignature() const
        {
            if (sel < 0) return {};
            juce::String sg (sel);
            for (int sl = 0; sl < fge::dsp::lanes::numFxSlots; ++sl) sg << "," << (int) std::lround (proc.apvts.getRawParameterValue (def (fge::lanes::fxParam (sel, sl)).id)->load());
            return sg;
        }
        bool laneHasFx (int k) const
        {
            for (int sl = 0; sl < fge::dsp::lanes::numFxSlots; ++sl) if (proc.apvts.getRawParameterValue (def (fge::lanes::fxParam (k, sl)).id)->load() > 0.5f) return true;
            return false;
        }
        void buildFx()
        {
            const auto col = laneColour (sel);
            for (int sl = 0; sl < fge::dsp::lanes::numFxSlots; ++sl)
            {
                auto row = std::make_unique<FxRow>();
                const int base = fge::lanes::fxParam (sel, sl);
                const int type = (int) std::lround (proc.apvts.getRawParameterValue (def (base).id)->load());
                row->type = std::make_unique<juce::ComboBox>();
                row->type->addItemList (fge::Choices::lfxTypes(), 1);
                addAndMakeVisible (*row->type);
                row->att = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, def (base).id, *row->type);
                for (int kk = 0; kk < 4; ++kk)
                {
                    const bool mix = kk == 3;
                    const auto info = mix ? fge::dsp::lanes::FxKnob { "MIX", 0.f, {}, true } : fge::dsp::lanes::fxKnob (type, kk, 0.5f);
                    auto* kn = new Knob (proc.apvts, def (base + 1 + kk).id, info.label, col, false, 30);
                    if (! mix) { kn->slider.textFromValueFunction = [type, kk] (double v) { return fge::dsp::lanes::fxKnob (type, kk, (float) v).text; }; kn->slider.updateText(); }
                    addChildComponent (kn);
                    kn->setVisible (type != fge::dsp::lanes::FxOff && info.used);
                    row->knobs.push_back (std::unique_ptr<Knob> (kn));
                }
                for (int d = 0; d < 2; ++d)
                {
                    auto& b = d == 0 ? row->up : row->down;
                    b = std::make_unique<juce::TextButton> (d == 0 ? juce::String ("UP") : juce::String ("DN"));
                    b->setTooltip (d == 0 ? "Move this slot up (earlier in the rack)" : "Move this slot down (later in the rack)");
                    b->onClick = [this, sl, d] { moveFx (sl, d == 0 ? sl - 1 : sl + 1); };
                    b->setEnabled (d == 0 ? sl > 0 : sl < fge::dsp::lanes::numFxSlots - 1);
                    addAndMakeVisible (*b);
                }
                fxRows.push_back (std::move (row));
            }
        }
        void layoutFx (juce::Rectangle<int> ia)
        {
            const int rowH = Knob::heightFor (30) + 6, y0 = inspArea.getY() + 56;
            for (size_t i = 0; i < fxRows.size(); ++i)
            {
                auto& r = *fxRows[i];
                const int y = y0 + (int) i * rowH;
                r.type->setBounds (ia.getX(), y + 18, 128, 24);
                for (size_t kk = 0; kk < r.knobs.size(); ++kk) r.knobs[kk]->setBounds (ia.getX() + 136 + (int) kk * 76, y, 74, Knob::heightFor (30));
                r.up->setBounds (ia.getRight() - 34, y + 8, 32, 20); r.down->setBounds (ia.getRight() - 34, y + 30, 32, 20);
            }
            const int by = inspArea.getBottom() - 40, bw = (ia.getWidth() - 12) / 4;
            for (int m = 0; m < 4; ++m) pageBtn[(size_t) m].setBounds (ia.getX() + m * (bw + 4), by, bw, 26);
        }
        void moveFx (int from, int to)
        {
            if (to < 0 || to >= fge::dsp::lanes::numFxSlots) return;
            proc.undoManager()->beginNewTransaction ("Move FX slot");
            const int a = fge::lanes::fxParam (sel, from), b = fge::lanes::fxParam (sel, to);
            for (int f = 0; f < 5; ++f)
            {
                auto* pa = proc.apvts.getParameter (def (a + f).id); auto* pb = proc.apvts.getParameter (def (b + f).id);
                const float va = pa->getValue(), vb = pb->getValue();
                pa->beginChangeGesture(); pa->setValueNotifyingHost (vb); pa->endChangeGesture();
                pb->beginChangeGesture(); pb->setValueNotifyingHost (va); pb->endChangeGesture();
            }
            rebuildInspector(); repaint();
        }

        // ---- MOD tab: the matrix slots whose TARGET is a knob of this lane (source, target, depth, remove) + ADD
        std::vector<std::pair<juce::String, juce::String>> laneTargets() const              // (id, name) - every modulatable knob of the lane
        {
            std::vector<std::pair<juce::String, juce::String>> v;
            const juce::String pre = "ln" + juce::String (sel + 1) + "_";
            for (auto [id, lab] : { std::pair { "level", "LEVEL" }, { "pan", "PAN" }, { "pitch", "PITCH" }, { "start", "START" }, { "length", "LENGTH" }, { "drive", "LANE DRIVE" },
                                    { "attack", "ATTACK" }, { "decay", "DECAY" }, { "sustain", "SUSTAIN" }, { "release", "RELEASE" }, { "lowcut", "LOW CUT" }, { "highcut", "HIGH CUT" } })
                v.push_back ({ pre + id, lab });
            for (int q = 0; q < fge::lanes::numQuick; ++q)
                if (const int t = fge::lanepatch::laneQuickTarget (proc.apvts, sel, q); t >= 0) v.push_back ({ pre + "q" + juce::String (q + 1), fge::lanes::shortName (t) });
            for (int sl = 0; sl < fge::dsp::lanes::numFxSlots; ++sl)
            {
                const int base = fge::lanes::fxParam (sel, sl);
                const int type = (int) std::lround (proc.apvts.getRawParameterValue (def (base).id)->load());
                if (type == fge::dsp::lanes::FxOff) continue;
                for (int kk = 0; kk < 4; ++kk)
                {
                    const auto info = kk == 3 ? fge::dsp::lanes::FxKnob { "MIX", 0.f, {}, true } : fge::dsp::lanes::fxKnob (type, kk, 0.5f);
                    if (info.used) v.push_back ({ def (base + 1 + kk).id, "FX" + juce::String (sl + 1) + " " + fge::Choices::lfxTypes()[type] + " " + info.label });
                }
            }
            return v;
        }
        juce::String modSignature() const
        {
            if (sel < 0) return {};
            juce::String sg (sel); sg << "|" << fxSignature();
            const juce::String pre = "ln" + juce::String (sel + 1) + "_";
            const auto& d = proc.modDesc();
            for (int i = 0; i < fge::dsp::mod::numSlots; ++i) if (d.slot[(size_t) i].dst.startsWith (pre)) sg << "|" << i << ":" << d.slot[(size_t) i].src << ":" << d.slot[(size_t) i].dst;
            return sg;
        }
        bool laneHasMod (int k) const
        {
            const juce::String pre = "ln" + juce::String (k + 1) + "_";
            for (auto& s : proc.modDesc().slot) if (s.on && s.dst.startsWith (pre)) return true;
            return false;
        }
        void buildMod()
        {
            const juce::String pre = "ln" + juce::String (sel + 1) + "_";
            const auto targets = laneTargets();
            const auto& d = proc.modDesc();
            for (int i = 0; i < fge::dsp::mod::numSlots; ++i)
            {
                const auto sd = d.slot[(size_t) i];
                if (! sd.dst.startsWith (pre)) continue;
                auto row = std::make_unique<ModRow>(); row->slot = i;
                row->src = std::make_unique<juce::ComboBox>(); row->src->addItemList (fge::dsp::mod::sourceNames(), 1);
                row->src->setSelectedItemIndex (sd.src, juce::dontSendNotification);
                row->src->onChange = [this, i, c = row->src.get()] { auto x = proc.modDesc().slot[(size_t) i]; x.src = c->getSelectedItemIndex(); x.on = x.src != 0; x.label = {}; proc.setModSlot (i, x); };
                row->dst = std::make_unique<juce::ComboBox>();
                int at = -1;
                for (size_t t = 0; t < targets.size(); ++t) { row->dst->addItem (targets[t].second, (int) t + 1); row->dstIds.push_back (targets[t].first); if (targets[t].first == sd.dst) at = (int) t; }
                if (at < 0) { row->dst->addItem (sd.dst, (int) targets.size() + 1); row->dstIds.push_back (sd.dst); at = (int) targets.size(); }
                row->dst->setSelectedItemIndex (at, juce::dontSendNotification);
                row->dst->onChange = [this, i, r = row.get()] { auto x = proc.modDesc().slot[(size_t) i]; x.dst = r->dstIds[(size_t) juce::jmax (0, r->dst->getSelectedItemIndex())]; x.label = {}; proc.setModSlot (i, x); };
                row->depth = std::make_unique<juce::Slider> (juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight);
                row->depth->setRange (-1.0, 1.0, 0.001); row->depth->setValue (sd.depth, juce::dontSendNotification);
                row->depth->setTextBoxStyle (juce::Slider::TextBoxRight, false, 52, 18);
                row->depth->textFromValueFunction = [] (double v) { return juce::String ((int) std::lround (v * 100.0)) + " %"; };
                row->depth->updateText();
                row->depth->onDragStart = [this] { proc.undoManager()->beginNewTransaction ("Modulation depth"); };
                row->depth->onValueChange = [this, i, s = row->depth.get()] { auto x = proc.modDesc().slot[(size_t) i]; x.depth = (float) s->getValue(); proc.setModSlot (i, x, false); };
                row->del = std::make_unique<juce::TextButton> ("x");
                row->del->setTooltip ("Remove this modulation");
                row->del->onClick = [this, i] { proc.setModSlot (i, fge::modstate::SlotDesc {}); rebuildInspector(); repaint(); };
                for (juce::Component* c : { (juce::Component*) row->src.get(), (juce::Component*) row->dst.get(), (juce::Component*) row->depth.get(), (juce::Component*) row->del.get() }) addAndMakeVisible (c);
                modRows.push_back (std::move (row));
            }
        }
        void layoutMod (juce::Rectangle<int> ia)
        {
            addModBtn.setBounds (ia.getX(), inspArea.getY() + 38, 150, 24);
            for (size_t i = 0; i < modRows.size(); ++i)
            {
                auto& r = *modRows[i];
                const int y = inspArea.getY() + 90 + (int) i * 34;
                r.src->setBounds (ia.getX(), y, 110, 24);
                r.dst->setBounds (ia.getX() + 116, y, 190, 24);
                r.depth->setBounds (ia.getX() + 312, y, ia.getWidth() - 312 - 30, 24);
                r.del->setBounds (ia.getRight() - 26, y, 26, 24);
            }
        }
        void addModulation()
        {
            const auto& d = proc.modDesc();
            int free = -1;
            for (int i = 0; i < fge::dsp::mod::numSlots && free < 0; ++i) if (d.slot[(size_t) i].empty()) free = i;
            if (free < 0 || sel < 0) return;
            fge::modstate::SlotDesc x;
            x.on = true; x.src = fge::dsp::mod::SLfo1; x.depth = 0.5f;
            const auto t = laneTargets();
            x.dst = t.front().first;                                              // the engine's first CONTINUOUS main knob, else LEVEL
            for (int q = 0; q < fge::lanes::numQuick; ++q)
                if (const int tg = fge::lanepatch::laneQuickTarget (proc.apvts, sel, q); tg >= 0 && def (tg).kind == fge::Kind::Float) { x.dst = "ln" + juce::String (sel + 1) + "_q" + juce::String (q + 1); break; }
            proc.setModSlot (free, x);
            rebuildInspector(); repaint();
        }

        void addMenu()                                                    // by ROLE (owner 2026-11-29): every way to build a kick
        {
            juce::PopupMenu m;
            const auto& tp = fge::lanepatch::templates();
            juce::StringArray roles;
            for (auto& t : tp) roles.addIfNotAlreadyThere (t.role);
            for (auto& r : roles)
            {
                juce::PopupMenu sub;
                for (size_t i = 0; i < tp.size(); ++i) if (r == tp[i].role) sub.addItem ((int) i + 1, tp[i].label);
                m.addSubMenu (r, sub);
            }
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&addBtn), [safe = juce::Component::SafePointer<LanePatchView> (this)] (int r)
            {
                if (safe == nullptr || r <= 0) return;
                if (const int k = safe->proc.laneAddTemplate (r - 1); k >= 0) safe->select (k);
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
            if (showAll && allView.isVisible()) allPanel.sync();
            syncLengthKnob();
            if (tab == 2 && ! modRows.empty()) repaint (inspArea);
            if ((tab == 1 && fxSignature() != fxSig) || (tab == 2 && modSignature() != modSig)) { rebuildInspector(); repaint(); }
            repaint (area);
        }

        GeProcessor& proc;
        juce::TextButton addBtn, dupBtn, delBtn, clrBtn, allBtn { "All settings" }, addModBtn, closeBtn { "X" };
        juce::TextEditor nameEd;
        int renaming = -1;
        bool inspOpen = false;                                             // the LANE WINDOW (double-click a lane)
        std::array<juce::TextButton, 4> tabBtn;
        std::array<std::unique_ptr<EnvEditor>, 2> envEd;
        std::array<juce::TextButton, 2> envReset;
        std::array<juce::TextButton, 4> pageBtn;
        int tab = 0;
        static constexpr int numTabs = 4;                                  // LANE | FX | MOD | ENV (tab 3: the drawn lane envelopes)
        juce::String fxSig, modSig;
        struct FxRow { std::unique_ptr<juce::ComboBox> type; std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> att;
                       std::vector<std::unique_ptr<Knob>> knobs; std::unique_ptr<juce::TextButton> up, down; };
        struct ModRow { int slot = -1; std::unique_ptr<juce::ComboBox> src, dst; std::unique_ptr<juce::Slider> depth; std::unique_ptr<juce::TextButton> del; std::vector<juce::String> dstIds; };
        std::vector<std::unique_ptr<FxRow>> fxRows;
        std::vector<std::unique_ptr<ModRow>> modRows;
        LaneParamPanel allPanel { proc };
        juce::Viewport allView;
        bool showAll = false;
        juce::ComboBox typeBox, groupBox;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> typeAtt, groupAtt, stickNoteAtt;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> stickAtt;
        juce::TextButton stickBtn { "STICK TO" }; juce::ComboBox stickBox;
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
