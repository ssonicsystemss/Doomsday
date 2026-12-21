#pragma once
// =====================================================================
//  4GE v1.0 - the VERSIONS panel (spec V2 14.1 / 14.6, FourGE/VERSIONS.md), opened by the header tab VERSIONS: 8 slots A..H
//  (STORE = the kick now -> the slot, click / RECALL = the slot -> the kick, double-click = rename, X = delete; one undo step each)
//  + MORPH (version A, version B, the blend, ON, APPLY = write the blend into the knobs). GUI only: state through the processor.
// =====================================================================
#include "Widgets.h"

namespace g4::ui
{
    class VersionPanel : public juce::Component, private juce::Timer
    {
    public:
        static constexpr int Wd = 620, Hd = 448, rowH = 32, top = 44;
        explicit VersionPanel (G4Processor& p) : proc (p), ma (p), mb (p), on (p), morph (p, 44)
        {
            for (int v = 0; v < versions::count; ++v)
            {
                auto& r = rows[(size_t) v];
                r.store = std::make_unique<Pill> ("STORE", C::amber);
                r.recall = std::make_unique<Pill> ("RECALL", C::text3);
                r.del = std::make_unique<Pill> ("X", C::red);
                r.store->onClick = [this, v] { proc.versionStore (v); repaint(); };
                r.recall->onClick = [this, v] { if (proc.versionRecall (v) && changed) changed(); repaint(); };
                r.del->onClick = [this, v] { proc.versionRemove (v); repaint(); };
                for (auto* c : { r.store.get(), r.recall.get(), r.del.get() }) addAndMakeVisible (c);
            }
            ma.set (P::vsMorphA, "FROM", "the version at MORPH 0 %");
            mb.set (P::vsMorphB, "TO", "the version at MORPH 100 %");
            on.set (P::vsMorphOn, "ON", C::amber, "MORPH on: the kick plays the blend of the two versions (the knobs keep showing the current kick)");
            morph.set (P::vsMorph, "MORPH", C::amber, "0 % = version A, 100 % = version B; knobs glide, switches / lists change at 50 %, a lane that only one version has fades in / out");
            apply.onClick = [this] { proc.morphApply(); if (changed) changed(); repaint(); };
            for (auto* c : std::initializer_list<juce::Component*> { &ma, &mb, &on, &morph, &apply }) addAndMakeVisible (c);
            nameEd.setFont (ba (13.f)); nameEd.setColour (juce::TextEditor::backgroundColourId, C::control); nameEd.setColour (juce::TextEditor::outlineColourId, C::amber);
            nameEd.onReturnKey = [this] { commitName(); }; nameEd.onFocusLost = [this] { commitName(); }; nameEd.onEscapeKey = [this] { nameEd.setVisible (false); };
            addChildComponent (nameEd);
            setSize (Wd, Hd);                        // (last: resized() needs the rows)
            startTimerHz (5);
        }
        std::function<void()> changed;              // (a recall / apply changed the lanes: the editor refreshes)

        juce::Rectangle<int> row (int v) const { return { 14, top + v * (rowH + 2), Wd - 28, rowH }; }
        void resized() override
        {
            for (int v = 0; v < versions::count; ++v)
            {
                const auto r = row (v);
                auto& x = rows[(size_t) v];
                x.del->setBounds (r.getRight() - 30, r.getY() + 5, 24, rowH - 10);
                x.recall->setBounds (r.getRight() - 30 - 6 - 66, r.getY() + 5, 66, rowH - 10);
                x.store->setBounds (r.getRight() - 30 - 6 - 66 - 6 - 60, r.getY() + 5, 60, rowH - 10);
            }
            const int my = top + versions::count * (rowH + 2) + 34;
            ma.setBounds (14, my + 26, 90, 26); mb.setBounds (110, my + 26, 82, 26);
            morph.setBounds (206, my - 2, 78, 86);
            on.setBounds (298, my + 29, 44, 20);
            apply.setBounds (352, my + 27, 74, 24);
        }
        void paint (juce::Graphics& g) override
        {
            using namespace juce;
            g.fillAll (C::panel);
            g.setFont (mi (11.f)); g.setColour (C::text); g.drawText ("VERSIONS", 14, 10, 200, 22, Justification::centredLeft, false);
            g.setFont (ba (11.5f)); g.setColour (C::faint);
            g.drawText ("STORE = the kick now into a slot, click a slot = RECALL it (undo: Ctrl+Z), double-click = rename", 120, 10, Wd - 134, 22, Justification::centredRight, true);
            const int cur = versions::current (proc.apvts);
            for (int v = 0; v < versions::count; ++v)
            {
                const auto r = row (v).toFloat();
                const bool has = versions::has (proc.apvts, v);
                const auto& x = rows[(size_t) v];
                x.recall->setVisible (has); x.del->setVisible (has);
                g.setColour (v == cur && has ? C::control.brighter (0.1f) : C::control.darker (0.2f)); g.fillRoundedRectangle (r, 5.f);
                if (v == cur && has) { g.setColour (C::amber); g.fillRoundedRectangle (r.getX(), r.getY() + 5.f, 3.f, r.getHeight() - 10.f, 1.5f); }
                g.setFont (mi (11.f)); g.setColour (has ? C::amber : C::ghost);
                g.drawText (versions::letter (v), Rectangle<float> (r.getX() + 12.f, r.getY(), 20.f, r.getHeight()), Justification::centredLeft, false);
                g.setFont (ba (13.f)); g.setColour (has ? C::text : C::faint);
                g.drawText (has ? versions::name (proc.apvts, v) : String ("empty"), Rectangle<float> (r.getX() + 40.f, r.getY(), 300.f, r.getHeight()), Justification::centredLeft, true);
                if (v == cur && has) { g.setFont (mi (7.5f)); g.setColour (C::amber); g.drawText ("LAST", Rectangle<float> (r.getX() + 340.f, r.getY(), 40.f, r.getHeight()), Justification::centredLeft, false); }
            }
            const int my = top + versions::count * (rowH + 2) + 10;
            g.setColour (C::rowLine); g.fillRect (14, my, Wd - 28, 1);
            g.setFont (mi (10.f)); g.setColour (C::text); g.drawText ("MORPH", 14, my + 6, 100, 18, Justification::centredLeft, false);
            const bool ok = versions::has (proc.apvts, (int) patch::getParam (proc.apvts, P::vsMorphA)) && versions::has (proc.apvts, (int) patch::getParam (proc.apvts, P::vsMorphB));
            g.setFont (ba (11.5f)); g.setColour (ok ? C::faint : C::red.withAlpha (0.85f));
            g.drawFittedText (ok ? String ("plays a blend of two versions. APPLY writes the blend into the knobs (and turns MORPH off).")
                                 : String ("store both versions first (FROM and TO must not be empty)"),
                              440, my + 20, Wd - 454, 60, Justification::centredLeft, 4);
        }
        void mouseDown (const juce::MouseEvent& e) override
        {
            for (int v = 0; v < versions::count; ++v)
                if (row (v).contains (e.getPosition()) && versions::has (proc.apvts, v) && e.getNumberOfClicks() == 1)
                    if (proc.versionRecall (v) && changed) { changed(); repaint(); }
        }
        void mouseDoubleClick (const juce::MouseEvent& e) override
        {
            for (int v = 0; v < versions::count; ++v)
                if (row (v).contains (e.getPosition()) && versions::has (proc.apvts, v))
                {
                    editing = v;
                    nameEd.setBounds (row (v).getX() + 36, row (v).getY() + 4, 300, rowH - 8);
                    nameEd.setText (versions::name (proc.apvts, v), false); nameEd.setVisible (true); nameEd.grabKeyboardFocus(); nameEd.selectAll();
                }
        }
    private:
        void commitName()
        {
            if (! nameEd.isVisible()) return;
            nameEd.setVisible (false);
            const auto t = nameEd.getText().trim();
            if (editing >= 0 && t.isNotEmpty() && t.toUpperCase() != versions::name (proc.apvts, editing))
            {
                proc.step ("Rename version"); versions::rename (proc.apvts, editing, t, &proc.undo);
            }
            editing = -1; repaint();
        }
        void timerCallback() override { repaint(); }
        G4Processor& proc;
        struct Row { std::unique_ptr<Pill> store, recall, del; };
        std::array<Row, versions::count> rows;
        Choice ma, mb;
        Toggle on;
        Knob morph;
        Pill apply { "APPLY", C::amber };
        juce::TextEditor nameEd;
        int editing = -1;
    };
}
