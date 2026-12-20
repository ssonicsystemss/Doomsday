#pragma once
// =====================================================================
//  4GE v1.0 - the LFO EDITOR (owner spec FourGE/LFO_MODULATION.md): opened by a right-click on any knob or a click on its blue
//  LFO tag. A drawn shape (drag points, double-click = add / delete, drag the small circles = curve), ready shapes, RATE (Hz or a
//  BPM division in SYNC), AMOUNT, PHASE, DELAY, SYNC (FREE / SYNC), RETRIG, ASSIGN / REMOVE, tabs when a knob has more LFOs.
//  Edits the state child MODS through the processor (every gesture = one undo step). GUI only: no DSP.
// =====================================================================
#include "../PluginProcessor.h"
#include "Look.h"

namespace g4::ui
{
    // a small knob that is not a plug-in parameter (the LFO settings live in the state tree)
    class ValueKnob : public juce::Component
    {
    public:
        std::function<float()> getNorm;                 // 0..1
        std::function<void (float)> setNorm;
        std::function<juce::String()> text;
        std::function<void()> onBegin;
        float defNorm = 0.5f; bool bipolar = false; juce::String label; juce::Colour col { C::lfo };
        void paint (juce::Graphics& g) override
        {
            using namespace juce;
            const auto b = getLocalBounds().toFloat();
            drawKnob (g, Rectangle<float> (40.f, 40.f).withCentre ({ b.getCentreX(), 20.f }), getNorm ? getNorm() : 0.f, col, isEnabled(), bipolar);
            g.setFont (ba (12.f)); g.setColour (C::text); g.drawText (text ? text() : String(), Rectangle<float> (0.f, 41.f, b.getWidth(), 15.f), Justification::centred, false);
            g.setFont (ba (10.f)); g.setColour (C::dim); g.drawText (label, Rectangle<float> (0.f, 55.f, b.getWidth(), 13.f), Justification::centred, false);
        }
        void mouseDown (const juce::MouseEvent&) override { if (onBegin) onBegin(); start = getNorm(); }
        void mouseDrag (const juce::MouseEvent& e) override { set (start - (float) e.getDistanceFromDragStartY() / (e.mods.isShiftDown() ? 1000.f : 200.f)); }
        void mouseDoubleClick (const juce::MouseEvent&) override { if (onBegin) onBegin(); set (defNorm); }
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override { if (onBegin) onBegin(); set (getNorm() + (w.deltaY > 0 ? 0.01f : -0.01f)); }
    private:
        void set (float n) { if (setNorm) setNorm (juce::jlimit (0.f, 1.f, n)); repaint(); }
        float start = 0.f;
    };

    // a pill button: a toggle (state from isOn) or a plain button
    class Pill : public juce::Component
    {
    public:
        Pill (juce::String t, juce::Colour c) : txt (std::move (t)), col (c) {}
        std::function<bool()> isOn;
        std::function<void()> onClick;
        juce::String txt; juce::Colour col;
        void paint (juce::Graphics& g) override
        {
            using namespace juce;
            const bool v = isOn && isOn();
            auto b = getLocalBounds().toFloat().reduced (0.5f);
            g.setColour (v ? col : C::control); g.fillRoundedRectangle (b, 4.f);
            if (! v) { g.setColour (isMouseOver() ? C::faint : C::controlEdge); g.drawRoundedRectangle (b, 4.f, 1.f); }
            g.setFont (ba (11.f)); g.setColour (v ? Colour (0xff0d0e10) : C::text3);
            g.drawText (txt, b, Justification::centred, false);
        }
        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override { repaint(); }
        void mouseUp (const juce::MouseEvent& e) override { if (onClick && getLocalBounds().contains (e.getPosition())) onClick(); }
    };

    class LfoEditor : public juce::Component, private juce::Timer
    {
    public:
        static constexpr int W = 584, H = 336;
        // index = the knob's parameter; which = the LFO to show (-1 = the first, or a new draft when the knob has none)
        LfoEditor (G4Processor& p, int index, int which = -1) : proc (p), target (index)
        {
            const auto list = mods::forTarget (proc.apvts, target);
            if (list.empty() || which >= (int) list.size()) cur = mods::makeDefault (target);
            else cur = list[(size_t) juce::jmax (0, which)];
            for (auto* c : std::initializer_list<juce::Component*> { &rate, &amount, &phase, &delay, &sync, &retrig, &assign, &remove, &kindLfo, &kindEnv }) addAndMakeVisible (c);
            for (int i = 0; i < 5; ++i)
            {
                auto b = std::make_unique<Pill> ("", C::lfo);
                b->onClick = [this, i] { begin (isEnv() ? "ENV shape" : "LFO shape"); setPoints (isEnv() ? dsp::mod::envPreset (i) : dsp::mod::preset (i)); };
                addAndMakeVisible (*b); shapes.push_back (std::move (b));
            }
            // a draft can still be an LFO or an ENV
            kindLfo.isOn = [this] { return ! isEnv(); }; kindEnv.isOn = [this] { return isEnv(); };
            kindLfo.onClick = [this] { if (! attached() && isEnv()) show (mods::makeDefault (target, false)); };
            kindEnv.onClick = [this] { if (! attached() && ! isEnv()) show (mods::makeDefault (target, true)); };
            // RATE: FREE = 0.05 .. 40 Hz (log), SYNC = a BPM division
            rate.label = "RATE";
            // ENV: TIME = 5 ms .. 4 s (log), or a BPM division in SYNC
            rate.getNorm = [this] { return isSync() ? (float) (int) cur.getProperty ("div", 5) / (float) (dsp::mod::divNames().size() - 1)
                                         : isEnv() ? (float) (std::log ((float) cur.getProperty ("time", 300.f) / 5.f) / std::log (800.f))
                                                   : (float) (std::log ((float) cur.getProperty ("rate", 4.f) / 0.05f) / std::log (800.f)); };
            rate.setNorm = [this] (float n)
            {
                if (isSync()) set ("div", juce::roundToInt (n * (float) (dsp::mod::divNames().size() - 1)));
                else if (isEnv()) set ("time", 5.f * std::pow (800.f, n));
                else set ("rate", 0.05f * std::pow (800.f, n));
            };
            rate.text = [this]
            {
                if (isSync()) return dsp::mod::divNames()[(int) cur.getProperty ("div", 5)];
                if (isEnv()) { const float t = (float) cur.getProperty ("time", 300.f); return t >= 1000.f ? juce::String (t / 1000.f, 2) + " s" : juce::String (juce::roundToInt (t)) + " ms"; }
                return juce::String ((float) cur.getProperty ("rate", 4.f), 2) + " Hz";
            };
            rate.defNorm = std::log (4.f / 0.05f) / std::log (800.f);
            amount.label = "AMOUNT"; amount.bipolar = true; amount.defNorm = 0.625f;
            amount.getNorm = [this] { return 0.5f + 0.5f * (float) cur.getProperty ("amount", 0.25f); };
            amount.setNorm = [this] (float n) { set ("amount", juce::jlimit (-1.f, 1.f, 2.f * n - 1.f)); };
            amount.text = [this] { return juce::String (juce::roundToInt (100.f * (float) cur.getProperty ("amount", 0.25f))) + " %"; };
            phase.label = "PHASE"; phase.defNorm = 0.f;
            phase.getNorm = [this] { return (float) cur.getProperty ("phase", 0.f); };
            phase.setNorm = [this] (float n) { set ("phase", n); };
            phase.text = [this] { return juce::String (juce::roundToInt (360.f * (float) cur.getProperty ("phase", 0.f))) + juce::String (juce::CharPointer_UTF8 ("\xc2\xb0")); };
            delay.label = "DELAY"; delay.defNorm = 0.f;
            delay.getNorm = [this] { return std::sqrt ((float) cur.getProperty ("delay", 0.f) / 1000.f); };
            delay.setNorm = [this] (float n) { set ("delay", 1000.f * n * n); };
            delay.text = [this] { return juce::String (juce::roundToInt ((float) cur.getProperty ("delay", 0.f))) + " ms"; };
            for (auto* k : { &rate, &amount, &phase, &delay }) k->onBegin = [this] { begin ("Change LFO"); };
            sync.isOn = [this] { return isSync(); };
            sync.onClick = [this] { begin ("LFO sync"); set ("sync", ! isSync()); repaint(); };
            sync.txt = "BPM SYNC";
            retrig.isOn = [this] { return (bool) cur.getProperty ("retrig", true); };
            retrig.onClick = [this] { begin ("LFO retrigger"); set ("retrig", ! (bool) cur.getProperty ("retrig", true)); };
            assign.onClick = [this] { doAssign(); };
            remove.onClick = [this] { doRemove(); };
            setSize (W, H);
            wasAttached = attached(); refresh();
            startTimerHz (20);
        }
        std::function<void()> changed;           // (the knob repaints its tag)

        void resized() override
        {
            graphArea = { 14, 44, W - 28, 150 };
            int x = 14;
            for (auto& b : shapes) { b->setBounds (x, 202, 74, 22); x += 80; }
            int kx = 10;
            for (auto* k : { &rate, &amount, &phase, &delay }) { k->setBounds (kx, 236, 78, 70); if (k->isVisible()) kx += 82; }
            kindLfo.setBounds (W - 14 - 110, 244 - 30, 52, 22); kindEnv.setBounds (W - 14 - 54, 244 - 30, 54, 22);
            sync.setBounds (346, 244, 92, 24); retrig.setBounds (346, 274, 92, 24);
            assign.setBounds (W - 14 - 110, 244, 110, 24); remove.setBounds (W - 14 - 110, 274, 110, 24);
        }
        void paint (juce::Graphics& g) override
        {
            using namespace juce;
            g.fillAll (C::panel);
            g.setFont (mi (9.f)); g.setColour (C::lfo);
            g.drawText (isEnv() ? "ENV" : "LFO", 14, 10, 40, 22, Justification::centredLeft, false);
            g.setColour (C::text);
            g.drawText (String (def (target).name).toUpperCase(), 52, 10, 260, 22, Justification::centredLeft, true);
            // tabs: every LFO of this knob + "+" (a new one)
            tabRects.clear();
            const auto list = mods::forTarget (proc.apvts, target);
            int x = W - 14;
            std::vector<std::pair<String, int>> tabs;
            int nl = 0, ne = 0;
            for (int i = 0; i < (int) list.size(); ++i) tabs.push_back ({ mods::isEnv (list[(size_t) i]) ? "ENV " + String (++ne) : "LFO " + String (++nl), i });
            if (attached()) tabs.push_back ({ "+", -2 });
            for (int i = (int) tabs.size(); --i >= 0;)
            {
                const int w = tabs[(size_t) i].first == "+" ? 26 : 54;
                x -= w;
                const Rectangle<int> r (x, 10, w - 4, 22);
                const bool sel = tabs[(size_t) i].second >= 0 && list[(size_t) tabs[(size_t) i].second] == cur;
                g.setColour (sel ? C::lfo : C::control); g.fillRoundedRectangle (r.toFloat(), 4.f);
                g.setFont (ba (11.f)); g.setColour (sel ? Colour (0xff0d0e10) : C::text3); g.drawText (tabs[(size_t) i].first, r, Justification::centred, false);
                tabRects.push_back ({ r, tabs[(size_t) i].second });
            }
            if (! attached())
            {
                g.setFont (ba (11.f)); g.setColour (C::dim);
                g.drawText ("not assigned yet - press ASSIGN", x - 220, 10, 210, 22, Justification::centredRight, false);
            }
            paintGraph (g);
        }
        void mouseDown (const juce::MouseEvent& e) override
        {
            for (auto& [r, i] : tabRects)
                if (r.contains (e.getPosition()))
                {
                    if (i == -2)
                    {
                        juce::PopupMenu m; m.addItem (1, "New LFO"); m.addItem (2, "New ENV (envelope)");
                        juce::Component::SafePointer<LfoEditor> safe (this);
                        m.showMenuAsync (juce::PopupMenu::Options(), [safe] (int r) { if (safe != nullptr && r > 0) safe->show (mods::makeDefault (safe->target, r == 2)); });
                    }
                    else { const auto l = mods::forTarget (proc.apvts, target); if (i < (int) l.size()) show (l[(size_t) i]); }
                    return;
                }
            if (! graphArea.contains (e.getPosition())) return;
            auto pts = points();
            dragPoint = dragCurve = -1;
            for (int i = 0; i < (int) pts.size(); ++i) if (toScreen (pts[(size_t) i]).getDistanceFrom (e.position) < 8.f) dragPoint = i;
            if (dragPoint < 0) for (int i = 0; i + 1 < (int) pts.size(); ++i) if (handle (pts, i).getDistanceFrom (e.position) < 8.f) dragCurve = i;
            if (e.mods.isPopupMenu())
            {
                if (dragPoint > 0 && dragPoint < (int) pts.size() - 1) { begin ("Delete LFO point"); pts.erase (pts.begin() + dragPoint); setPoints (pts); }
                dragPoint = -1; return;
            }
            if (dragPoint >= 0 || dragCurve >= 0) { begin ("Edit LFO shape"); curveStart = dragCurve >= 0 ? pts[(size_t) dragCurve].curve : 0.f; }
        }
        void mouseDrag (const juce::MouseEvent& e) override
        {
            auto pts = points();
            if (dragPoint >= 0 && dragPoint < (int) pts.size())
            {
                auto& q = pts[(size_t) dragPoint];
                const auto v = fromScreen (e.position);
                const bool end = dragPoint == 0 || dragPoint == (int) pts.size() - 1;
                if (! end) q.x = juce::jlimit (pts[(size_t) dragPoint - 1].x + 0.002f, pts[(size_t) dragPoint + 1].x - 0.002f, v.x);
                q.y = v.y;
                setPoints (pts);
            }
            else if (dragCurve >= 0 && dragCurve + 1 < (int) pts.size())
            {
                const bool rising = pts[(size_t) dragCurve + 1].y >= pts[(size_t) dragCurve].y;
                const float d = (float) e.getDistanceFromDragStartY() / 80.f;
                pts[(size_t) dragCurve].curve = juce::jlimit (-1.f, 1.f, curveStart + (rising ? d : -d));
                setPoints (pts);
            }
        }
        void mouseUp (const juce::MouseEvent&) override { dragPoint = dragCurve = -1; }
        void mouseDoubleClick (const juce::MouseEvent& e) override
        {
            if (! graphArea.contains (e.getPosition())) return;
            auto pts = points();
            for (int i = 1; i + 1 < (int) pts.size(); ++i)
                if (toScreen (pts[(size_t) i]).getDistanceFrom (e.position) < 8.f) { begin ("Delete LFO point"); pts.erase (pts.begin() + i); setPoints (pts); return; }
            const auto v = fromScreen (e.position);
            if (v.x <= 0.002f || v.x >= 0.998f) return;
            begin ("Add LFO point");
            pts.push_back ({ v.x, v.y, 0.f });
            std::sort (pts.begin(), pts.end(), [] (auto& a, auto& b) { return a.x < b.x; });
            setPoints (pts);
        }

    private:
        G4Processor& proc;
        int target;
        juce::ValueTree cur;
        ValueKnob rate, amount, phase, delay;
        Pill sync { "BPM SYNC", C::lfo }, retrig { "RETRIG", C::lfo }, assign { "ASSIGN", C::lfo }, remove { "REMOVE", C::red }, kindLfo { "LFO", C::lfo }, kindEnv { "ENV", C::lfo };
        std::vector<std::unique_ptr<Pill>> shapes;
        juce::Rectangle<int> graphArea;
        std::vector<std::pair<juce::Rectangle<int>, int>> tabRects;
        int dragPoint = -1, dragCurve = -1; float curveStart = 0.f; bool wasAttached = false;
        void show (const juce::ValueTree& t) { cur = t; wasAttached = attached(); refresh(); }

        bool attached() const { return cur.getParent().isValid(); }
        bool isSync() const { return (bool) cur.getProperty ("sync", false); }
        bool isEnv() const { return mods::isEnv (cur); }
        juce::UndoManager* um() { return attached() ? &proc.undo : nullptr; }
        void begin (const juce::String& what) { if (attached()) proc.step (what); }
        void set (const juce::Identifier& prop, const juce::var& v) { cur.setProperty (prop, v, um()); refresh(); }
        std::vector<dsp::mod::Point> points() const { return mods::fromText (cur["points"].toString()); }
        void setPoints (const std::vector<dsp::mod::Point>& p) { set ("points", mods::toText (p)); }
        void refresh()
        {
            // LFO: RATE / PHASE / RETRIG; ENV: TIME, it always starts at the kick (no phase, no retrig)
            static const char* lfoSh[] { "SINE", "TRI", "SAW DOWN", "SAW UP", "SQUARE" };
            static const char* envSh[] { "DECAY", "ATT-DEC", "RISE", "PLUCK", "HOLD-DROP" };
            for (int i = 0; i < (int) shapes.size(); ++i) shapes[(size_t) i]->txt = isEnv() ? envSh[i] : lfoSh[i];
            rate.label = isEnv() ? "TIME" : "RATE";
            phase.setVisible (! isEnv()); retrig.setVisible (! isEnv());
            kindLfo.setVisible (! attached()); kindEnv.setVisible (! attached());
            resized();
            assign.setVisible (! attached());
            remove.txt = attached() ? "REMOVE" : "CANCEL";
            repaint(); if (changed) changed();
        }
        void doAssign()
        {
            if (attached()) return;
            proc.step (isEnv() ? "Assign ENV" : "Assign LFO");
            mods::add (proc.apvts, cur, &proc.undo);
            wasAttached = true; refresh();
        }
        void doRemove()
        {
            if (attached()) { proc.step ("Remove LFO"); mods::remove (proc.apvts, cur, &proc.undo); }
            const auto l = mods::forTarget (proc.apvts, target);
            if (! l.empty()) { show (l.front()); return; }
            if (changed) changed();
            if (auto* box = findParentComponentOfClass<juce::CallOutBox>()) box->dismiss();
        }
        void timerCallback() override
        {
            // an undo can take the shown LFO away: show another one or start a draft
            if (! attached() && wasAttached) { const auto l = mods::forTarget (proc.apvts, target); show (l.empty() ? mods::makeDefault (target) : l.front()); }
            wasAttached = attached();
            assign.setVisible (! attached()); remove.txt = attached() ? "REMOVE" : "CANCEL";
            kindLfo.setVisible (! attached()); kindEnv.setVisible (! attached());
            repaint();
        }

        juce::Point<float> toScreen (const dsp::mod::Point& p) const
        {
            const auto a = graphArea.toFloat().reduced (8.f);
            return { a.getX() + p.x * a.getWidth(), a.getBottom() - p.y * a.getHeight() };
        }
        juce::Point<float> fromScreen (juce::Point<float> s) const
        {
            const auto a = graphArea.toFloat().reduced (8.f);
            return { juce::jlimit (0.f, 1.f, (s.x - a.getX()) / a.getWidth()), juce::jlimit (0.f, 1.f, (a.getBottom() - s.y) / a.getHeight()) };
        }
        juce::Point<float> handle (const std::vector<dsp::mod::Point>& p, int i) const
        {
            const float x = 0.5f * (p[(size_t) i].x + p[(size_t) i + 1].x);
            return toScreen ({ x, dsp::mod::shapeAt (p, x), 0.f });
        }
        void paintGraph (juce::Graphics& g)
        {
            using namespace juce;
            const auto r = graphArea.toFloat();
            g.setColour (C::graph); g.fillRoundedRectangle (r, 6.f);
            g.setColour (C::line); g.drawRoundedRectangle (r.reduced (0.5f), 6.f, 1.f);
            const auto a = r.reduced (8.f);
            g.setColour (C::rowLine);
            for (int i = 1; i < 4; ++i) g.drawVerticalLine ((int) (a.getX() + a.getWidth() * i / 4.f), a.getY(), a.getBottom());
            const float base = isEnv() ? a.getBottom() : a.getCentreY();
            g.setColour (C::track); g.drawHorizontalLine ((int) base, a.getX(), a.getRight());
            if (isEnv()) { g.setFont (ba (10.f)); g.setColour (C::ghost); g.drawText ("0 ms  -  TIME  -  then it holds the end", a.reduced (8.f, 4.f), Justification::topRight, false); }
            const auto pts = points();
            Path line, fill;
            for (int i = 0; i <= 240; ++i)
            {
                const float x = (float) i / 240.f;
                const auto s = toScreen ({ x, dsp::mod::shapeAt (pts, x), 0.f });
                if (i == 0) { line.startNewSubPath (s); fill.startNewSubPath (s.x, base); }
                else line.lineTo (s);
                fill.lineTo (s);
            }
            fill.lineTo (a.getRight(), base); fill.closeSubPath();
            g.setColour (C::lfo.withAlpha (attached() ? 0.18f : 0.08f)); g.fillPath (fill);
            g.setColour (attached() ? C::lfo : C::lfo.withAlpha (0.6f)); g.strokePath (line, PathStrokeType (2.f));
            for (int i = 0; i + 1 < (int) pts.size(); ++i) { const auto h = handle (pts, i); g.setColour (C::lfo.withAlpha (0.7f)); g.drawEllipse (h.x - 3.5f, h.y - 3.5f, 7.f, 7.f, 1.2f); }
            for (auto& p : pts) { const auto s = toScreen (p); g.setColour (C::text); g.fillEllipse (s.x - 4.5f, s.y - 4.5f, 9.f, 9.f); g.setColour (C::lfo); g.drawEllipse (s.x - 4.5f, s.y - 4.5f, 9.f, 9.f, 1.5f); }
        }
    };
}
