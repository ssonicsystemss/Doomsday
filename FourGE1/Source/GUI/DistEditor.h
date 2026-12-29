#pragma once
// =====================================================================
//  4GE v1.0 - the DISTORTION EDITOR (owner spec FourGE/DISTORTION_MODULE.md): one window for a lane's module or the KICK
//  PROCESSING one. Top: module ON / OVERSAMPLING / DC BLOCKER / AUTO GAIN. Tabs = STAGE 1 / 2 / 3 (each with its ON + TYPE).
//  Knobs: INPUT / DRIVE / MIX / OUTPUT / SYMMETRY / BIAS / the algorithm's own knob (hidden when it has none), PRE FILTER HP / LP /
//  RES, POST FILTER HP / LP / RES. Right: the TRANSFER CURVE (in -> out) + one sine cycle in / out. CUSTOM = the curve is drawn
//  there (drag points, double-click = add / delete, drag the small circles = bend, LOAD ready curves, SYM / ASYM, RESET).
//  Every knob takes LFOs (right-click) like everywhere. GUI only: the curve maths comes from DSP/Proc/Distortion.h (display copy).
// =====================================================================
#include "Widgets.h"

namespace g4::ui
{
    // the stage's curve as the DSP sees it (a display copy, from the current parameter values)
    inline dsp::dist::StageCook stageCookNow (G4Processor& p, int module, int st, const dsp::dist::CurveSet* cs)
    {
        Frame f;
        for (int i = 0; i < dist::blockSize; ++i) f[dist::base (module) + i] = patch::getParam (p.apvts, dist::base (module) + i);
        f[dist::onParam (module)] = 1.f; f[dist::stage (module, st, dist::SOn)] = 1.f;
        const auto m = dsp::dist::cookModule (f, module, 192000.0, cs);
        auto c = m.st[(size_t) st];
        c.out = std::pow (10.f, f[dist::stage (module, st, dist::SOut)] / 20.f);     // (the display shows the curve without AUTO GAIN)
        return c;
    }

    class CurveView : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        CurveView (G4Processor& p, int m, juce::Colour c) : proc (p), module (m), col (c) {}
        int st = 0;
        bool custom() const { return (int) std::lround (patch::getParam (proc.apvts, dist::stage (module, st, dist::SType))) == dist::Custom; }
        juce::Rectangle<float> plot() const { return getLocalBounds().toFloat().withTrimmedBottom (84.f).reduced (10.f); }
        juce::Rectangle<float> wave() const { auto b = getLocalBounds().toFloat(); return b.removeFromBottom (76.f).reduced (10.f, 4.f); }

        void paint (juce::Graphics& g) override
        {
            using namespace juce;
            auto b = getLocalBounds().toFloat();
            g.setColour (C::graph); g.fillRoundedRectangle (b, 6.f);
            g.setColour (C::line); g.drawRoundedRectangle (b.reduced (0.5f), 6.f, 1.f);
            const auto a = plot();
            g.setColour (C::rowLine);
            g.drawVerticalLine ((int) a.getCentreX(), a.getY(), a.getBottom()); g.drawHorizontalLine ((int) a.getCentreY(), a.getX(), a.getRight());
            g.setColour (C::track); g.drawLine (a.getX(), a.getBottom(), a.getRight(), a.getY(), 1.f);          // in = out
            g.setFont (ba (10.f)); g.setColour (C::ghost);
            g.drawText ("IN", a.withTrimmedLeft (a.getWidth() - 30.f).withTrimmedTop (a.getHeight() * 0.5f).withHeight (14.f), Justification::centredRight, false);
            g.drawText ("OUT", a.withWidth (a.getWidth() * 0.5f + 34.f).withTrimmedLeft (a.getWidth() * 0.5f + 4.f).withHeight (14.f), Justification::centredLeft, false);
            const auto cs = proc.curves.shared();
            const auto c = stageCookNow (proc, module, st, cs.get());
            auto ys = [&] (float y) { return a.getCentreY() - jlimit (-1.15f, 1.15f, y) * a.getHeight() * 0.5f; };
            auto xs = [&] (float x) { return a.getCentreX() + x * a.getWidth() * 0.5f; };
            if (custom())
            {
                // the drawn curve (editable) + the stage's real transfer with its DRIVE (thin)
                const auto cv = curves::get (proc.apvts, module, st);
                Path p;
                for (int i = 0; i <= 200; ++i) { const float x = -1.f + 2.f * i / 200.f; const float y = curves::evalPoints (cv.points, cv.sym, x); if (i == 0) p.startNewSubPath (xs (x), ys (y)); else p.lineTo (xs (x), ys (y)); }
                g.setColour (col); g.strokePath (p, PathStrokeType (2.f));
                for (int i = 0; i + 1 < (int) cv.points.size(); ++i)
                    if (editable (cv, i) && editable (cv, i + 1)) { const auto h = handle (cv.points, i); g.setColour (col.withAlpha (0.7f)); g.drawEllipse (h.x - 3.5f, h.y - 3.5f, 7.f, 7.f, 1.2f); }
                for (int i = 0; i < (int) cv.points.size(); ++i)
                {
                    if (! editable (cv, i)) continue;
                    const auto s = toScreen (cv.points[(size_t) i]);
                    g.setColour (C::text); g.fillEllipse (s.x - 4.5f, s.y - 4.5f, 9.f, 9.f); g.setColour (col); g.drawEllipse (s.x - 4.5f, s.y - 4.5f, 9.f, 9.f, 1.5f);
                }
            }
            else
            {
                Path p;
                for (int i = 0; i <= 240; ++i) { const float x = -1.f + 2.f * i / 240.f; const float y = dsp::dist::transfer (c, x); if (i == 0) p.startNewSubPath (xs (x), ys (y)); else p.lineTo (xs (x), ys (y)); }
                g.setColour (col); g.strokePath (p, PathStrokeType (2.f));
            }
            // one sine cycle in (grey) and out (colour)
            const auto w = wave();
            g.setColour (C::panel); g.fillRoundedRectangle (w, 4.f);
            Path pin, pout;
            for (int i = 0; i <= 160; ++i)
            {
                const float t = (float) i / 160.f, x = std::sin (6.2831853f * t), y = dsp::dist::transfer (c, x);
                const float px = w.getX() + 4.f + t * (w.getWidth() - 8.f);
                auto wy = [&] (float v) { return w.getCentreY() - jlimit (-1.2f, 1.2f, v) * (w.getHeight() * 0.5f - 4.f) / 1.2f; };
                if (i == 0) { pin.startNewSubPath (px, wy (x)); pout.startNewSubPath (px, wy (y)); } else { pin.lineTo (px, wy (x)); pout.lineTo (px, wy (y)); }
            }
            g.setColour (C::faint); g.strokePath (pin, PathStrokeType (1.f));
            g.setColour (col); g.strokePath (pout, PathStrokeType (1.6f));
        }

        // ---- CUSTOM editing (curve space: x 0..1 = in -1..+1, y 0..1 = out -1..+1)
        juce::Point<float> toScreen (const dsp::mod::Point& p) const { const auto a = plot(); return { a.getX() + p.x * a.getWidth(), a.getCentreY() - (p.y * 2.f - 1.f) * a.getHeight() * 0.5f }; }
        dsp::mod::Point fromScreen (juce::Point<float> s) const
        {
            const auto a = plot();
            return { juce::jlimit (0.f, 1.f, (s.x - a.getX()) / a.getWidth()), juce::jlimit (0.f, 1.f, 0.5f + (a.getCentreY() - s.y) / a.getHeight()), 0.f };
        }
        juce::Point<float> handle (const std::vector<dsp::mod::Point>& p, int i) const { const float x = 0.5f * (p[(size_t) i].x + p[(size_t) i + 1].x); return toScreen ({ x, dsp::mod::shapeAt (p, x), 0.f }); }
        static bool editable (const curves::Curve& c, int i) { return ! c.sym || c.points[(size_t) i].x > 0.5001f; }     // SYM: the right half; the centre stays at 0
        // SYM: the left half = the right one turned around the centre (odd: no DC)
        static std::vector<dsp::mod::Point> mirror (std::vector<dsp::mod::Point> p)
        {
            std::vector<dsp::mod::Point> r;
            for (auto& q : p) if (q.x > 0.5001f) r.push_back (q);
            if (r.empty() || r.back().x < 0.999f) r.push_back ({ 1.f, 1.f, 0.f });
            std::vector<dsp::mod::Point> out;
            for (int j = (int) r.size(); --j >= 0;) out.push_back ({ 1.f - r[(size_t) j].x, 1.f - r[(size_t) j].y, j > 0 ? -r[(size_t) j - 1].curve : 0.f });
            // the centre: its segment's bend = the first right point's mirror
            float cc = 0.f;
            for (auto& q : p) if (std::abs (q.x - 0.5f) < 0.0005f) cc = q.curve;
            if (! out.empty()) out.back().curve = -cc;
            out.push_back ({ 0.5f, 0.5f, cc });
            for (auto& q : r) out.push_back (q);
            return out;
        }
        void store (curves::Curve c, bool newStep)
        {
            if (c.sym) c.points = mirror (c.points);
            proc.setCurve (module, st, c, newStep);
            repaint();
            if (changed) changed();
        }
        std::function<void()> changed;

        void mouseDown (const juce::MouseEvent& e) override
        {
            if (! custom() || ! plot().expanded (6.f).contains (e.position)) return;
            auto cv = curves::get (proc.apvts, module, st);
            dragPoint = dragCurve = -1; first = true;
            for (int i = 0; i < (int) cv.points.size(); ++i) if (editable (cv, i) && toScreen (cv.points[(size_t) i]).getDistanceFrom (e.position) < 8.f) dragPoint = i;
            if (dragPoint < 0) for (int i = 0; i + 1 < (int) cv.points.size(); ++i) if (editable (cv, i + 1) && handle (cv.points, i).getDistanceFrom (e.position) < 8.f) dragCurve = i;
            if (e.mods.isPopupMenu())
            {
                if (dragPoint > 0 && dragPoint < (int) cv.points.size() - 1) { cv.points.erase (cv.points.begin() + dragPoint); store (cv, true); }
                dragPoint = -1; return;
            }
            if (dragCurve >= 0) curveStart = cv.points[(size_t) dragCurve].curve;
        }
        void mouseDrag (const juce::MouseEvent& e) override
        {
            if (dragPoint < 0 && dragCurve < 0) return;
            auto cv = curves::get (proc.apvts, module, st);
            auto& pts = cv.points;
            if (dragPoint >= 0 && dragPoint < (int) pts.size())
            {
                auto& q = pts[(size_t) dragPoint];
                const auto v = fromScreen (e.position);
                const bool end = dragPoint == 0 || dragPoint == (int) pts.size() - 1;
                if (! end) q.x = juce::jlimit (pts[(size_t) dragPoint - 1].x + 0.002f, pts[(size_t) dragPoint + 1].x - 0.002f, v.x);
                q.y = v.y;
            }
            else if (dragCurve >= 0 && dragCurve + 1 < (int) pts.size())
            {
                const bool rising = pts[(size_t) dragCurve + 1].y >= pts[(size_t) dragCurve].y;
                const float d = (float) e.getDistanceFromDragStartY() / 80.f;
                pts[(size_t) dragCurve].curve = juce::jlimit (-1.f, 1.f, curveStart + (rising ? d : -d));
            }
            store (cv, first); first = false;
        }
        void mouseUp (const juce::MouseEvent&) override { dragPoint = dragCurve = -1; }
        void mouseDoubleClick (const juce::MouseEvent& e) override
        {
            if (! custom() || ! plot().contains (e.position)) return;
            auto cv = curves::get (proc.apvts, module, st);
            for (int i = 1; i + 1 < (int) cv.points.size(); ++i)
                if (editable (cv, i) && toScreen (cv.points[(size_t) i]).getDistanceFrom (e.position) < 8.f) { cv.points.erase (cv.points.begin() + i); store (cv, true); return; }
            const auto v = fromScreen (e.position);
            if (v.x <= 0.002f || v.x >= 0.998f || (cv.sym && v.x <= 0.502f)) return;
            cv.points.push_back ({ v.x, v.y, 0.f });
            std::sort (cv.points.begin(), cv.points.end(), [] (auto& a, auto& b) { return a.x < b.x; });
            store (cv, true);
        }
    private:
        G4Processor& proc;
        int module; juce::Colour col;
        int dragPoint = -1, dragCurve = -1; float curveStart = 0.f; bool first = true;
    };

    class DistEditor : public juce::Component, private juce::Timer
    {
    public:
        static constexpr int W = 900, H = 430;
        DistEditor (G4Processor& p, int m, juce::Colour c, const juce::String& place)
            : proc (p), module (m), col (c), title (place), view (p, m, c),
              modOn (p), dc (p), autoGain (p), stOn (p), os (p), type (p)
        {
            for (auto* x : std::initializer_list<juce::Component*> { &modOn, &dc, &autoGain, &stOn, &os, &type, &view, &load, &symPill, &reset }) addAndMakeVisible (x);
            modOn.set (dist::onParam (m), "ON", col, "turns the whole DISTORTION module on / off");
            os.set (dist::param (m, dist::Os), "OVERSAMPLING", "OFF / 2x / 4x / 8x of the host rate (4x = the engine's own, no extra CPU; 8x = cleaner highs, more CPU; OFF / 2x = rougher, on purpose)");
            dc.set (dist::param (m, dist::Dc), "DC", col, "the DC blocker (5 Hz): takes out the offset an asymmetric curve / BIAS / RECTIFY makes (a symmetric clip is left alone)");
            autoGain.set (dist::param (m, dist::Auto), "AUTO GAIN", col, "keeps the level about the same when DRIVE changes (compare by ear, not by loudness); INPUT / OUTPUT still work");
            for (auto& k : knobs) { k = std::make_unique<Knob> (p, 44); addAndMakeVisible (*k); }
            // Capture the component in the constructor, not inside a nested lambda's init-capture (MSVC).
            const juce::Component::SafePointer<DistEditor> safeThis (this);
            type.onChange = [safeThis]
            {
                juce::MessageManager::callAsync ([safeThis] { if (safeThis != nullptr) safeThis->bindStage(); });
            };
            view.changed = [this] { repaint(); };
            load.onClick = [this] { loadMenu(); };
            symPill.isOn = [this] { return curves::get (proc.apvts, module, view.st).sym; };
            symPill.onClick = [this] { auto cv = curves::get (proc.apvts, module, view.st); cv.sym = ! cv.sym; view.store (cv, true); };
            reset.onClick = [this] { view.store ({ curves::preset (1), true }, true); };
            view.st = lastStage;
            setSize (W, H);
            bindStage();
            startTimerHz (15);
        }
        ~DistEditor() override { lastStage = view.st; }

        void bindStage()
        {
            const int st = view.st, m = module;
            stOn.set (dist::stage (m, st, dist::SOn), "ON", col, "turns this stage on / off (OFF = bypassed, the other stages go on)");
            type.set (dist::stage (m, st, dist::SType), "TYPE", "CLASSIC: HARD CLIP / SOFT CLIP / TUBE / DIODE / OVERDRIVE - WAVESHAPING: ASYMMETRIC / FOLDBACK / RECTIFY / SINE FOLD / CUSTOM (draw it) - DIGITAL: BITCRUSH / DOWNSAMPLE / DIGITAL CRUSH");
            const int algo = (int) std::lround (patch::getParam (proc.apvts, dist::stage (m, st, dist::SType)));
            struct D { int f; const char* l; const char* t; bool bip; };
            const D d[] {
                { dist::SIn, "INPUT", "the level going into the stage (before the filters and the curve) - not the same as DRIVE", true },
                { dist::SDrive, "DRIVE", "how hard the signal hits the curve", false },
                { dist::SMix, "MIX", "0 % = the signal as it came in, 100 % = only the distorted one", false },
                { dist::SOut, "OUTPUT", "the level after the stage", true },
                { dist::SSym, "SYMMETRY", "more drive on the top half (+) or on the bottom half (-): even harmonics", true },
                { dist::SBias, "BIAS", "shifts where the curve is hit (the working point): even harmonics, grit; the DC blocker takes the offset out", true },
                { dist::SChar, "", "the algorithm's own knob", false },
                { dist::SPreHp, "HIGH-PASS", "PRE FILTER: what goes INTO the curve - cut the lows here to keep the sub clean (20 Hz = off)", false },
                { dist::SPreLp, "LOW-PASS", "PRE FILTER: cut the highs before the curve (20 kHz = off)", false },
                { dist::SPreRes, "RES", "PRE FILTER resonance", false },
                { dist::SPostHp, "HIGH-PASS", "POST FILTER: what comes OUT of the curve (20 Hz = off)", false },
                { dist::SPostLp, "LOW-PASS", "POST FILTER: tame the fizz after the curve (20 kHz = off)", false },
                { dist::SPostRes, "RES", "POST FILTER resonance", false } };
            for (size_t i = 0; i < knobs.size(); ++i)
            {
                const auto& x = d[i];
                juce::String lbl (x.l);
                if (x.f == dist::SChar)
                {
                    const char* n = dsp::dist::charName (algo);
                    knobs[i]->setVisible (n != nullptr);
                    if (n == nullptr) continue;
                    lbl = n;
                }
                knobs[i]->set (dist::stage (m, st, x.f), lbl, col, x.t, x.bip);
            }
            const bool cu = algo == dist::Custom;
            load.setVisible (cu); symPill.setVisible (cu); reset.setVisible (cu);
            shownAlgo = algo;
            resized(); repaint(); view.repaint();
        }
        void resized() override
        {
            modOn.setBounds (W - 14 - 40, 10, 40, 22);
            autoGain.setBounds (W - 14 - 40 - 8 - 84, 10, 84, 22);
            dc.setBounds (autoGain.getX() - 8 - 40, 10, 40, 22);
            os.setBounds (dc.getX() - 8 - os.preferredWidth(), 9, os.preferredWidth(), 24);
            stOn.setBounds (14, 92, 40, 24);
            type.setBounds (62, 91, juce::jmax (190, type.preferredWidth()), 26);
            int x = 10;
            for (size_t i = 0; i < 7; ++i) { knobs[i]->setBounds (x, 130, 78, 86); if (knobs[i]->isVisible()) x += 82; }
            for (size_t i = 7; i < knobs.size(); ++i) knobs[i]->setBounds (10 + (int) (i - 7) * 82 + (i >= 10 ? 26 : 0), 262, 78, 86);
            view.setBounds (W - 14 - 300, 86, 300, 300);
            load.setBounds (view.getX(), 392, 96, 24); symPill.setBounds (view.getX() + 102, 392, 96, 24); reset.setBounds (view.getX() + 204, 392, 96, 24);
        }
        juce::Rectangle<int> tab (int s) const { return { 14 + s * 196, 44, 190, 34 }; }
        void paint (juce::Graphics& g) override
        {
            using namespace juce;
            g.fillAll (C::panel);
            g.setFont (mi (9.f)); g.setColour (col);
            g.drawText ("DISTORTION", 14, 10, 110, 22, Justification::centredLeft, false);
            g.setColour (C::text); g.drawText (title.toUpperCase(), 124, 10, 240, 22, Justification::centredLeft, true);
            for (int s = 0; s < dist::numStages; ++s)
            {
                const auto r = tab (s).toFloat();
                const bool sel = s == view.st, on = patch::getParam (proc.apvts, dist::stage (module, s, dist::SOn)) > 0.5f;
                g.setColour (sel ? C::control.brighter (0.08f) : C::control.darker (0.15f)); g.fillRoundedRectangle (r, 5.f);
                if (sel) { g.setColour (col); g.fillRoundedRectangle (r.getX(), r.getBottom() - 3.f, r.getWidth(), 3.f, 1.5f); }
                g.setColour (on ? col : C::ghost); g.fillEllipse (r.getX() + 10.f, r.getCentreY() - 3.5f, 7.f, 7.f);
                g.setFont (mi (8.f)); g.setColour (on ? C::text : C::mute);
                g.drawText ("STAGE " + String (s + 1), Rectangle<float> (r.getX() + 24.f, r.getY(), 70.f, r.getHeight()), Justification::centredLeft, false);
                g.setFont (ba (12.f)); g.setColour (on ? C::text3 : C::faint);
                g.drawText (Choices::distAlgos()[(int) std::lround (patch::getParam (proc.apvts, dist::stage (module, s, dist::SType)))],
                            Rectangle<float> (r.getX() + 92.f, r.getY(), r.getWidth() - 96.f, r.getHeight()), Justification::centredLeft, true);
            }
            g.setFont (mi (7.5f)); g.setColour (C::dim);
            g.drawText ("PRE FILTER  (into the curve)", 14, 238, 240, 16, Justification::centredLeft, false);
            g.drawText ("POST FILTER  (out of the curve)", 14 + 3 * 82 + 26, 238, 260, 16, Justification::centredLeft, false);
            g.setColour (C::rowLine); g.fillRect (14, 230, W - 14 - 300 - 28, 1);
            g.fillRect (10 + 3 * 82 + 12, 256, 1, 90);
            if (shownAlgo == dist::Custom)
            {
                g.setFont (ba (10.f)); g.setColour (C::ghost);
                g.drawText ("drag points  -  double-click = add / delete  -  drag the small circles = bend", view.getX() - 330, 392, 322, 24, Justification::centredRight, false);
            }
        }
        void mouseDown (const juce::MouseEvent& e) override
        {
            for (int s = 0; s < dist::numStages; ++s) if (tab (s).contains (e.getPosition())) { view.st = s; lastStage = s; bindStage(); return; }
        }
    private:
        G4Processor& proc;
        int module; juce::Colour col; juce::String title;
        CurveView view;
        Toggle modOn, dc, autoGain, stOn;
        Choice os, type;
        std::array<std::unique_ptr<Knob>, 13> knobs;
        Pill load { "LOAD", C::text3 }, symPill { "SYMMETRIC", C::text3 }, reset { "RESET", C::text3 };
        int shownAlgo = -1;
        static inline int lastStage = 0;
        void timerCallback() override
        {
            const int algo = (int) std::lround (patch::getParam (proc.apvts, dist::stage (module, view.st, dist::SType)));
            if (algo != shownAlgo) bindStage();
            view.repaint(); repaint (0, 40, W, 40);
        }
        void loadMenu()
        {
            juce::PopupMenu m;
            for (int i = 0; i < curves::presetNames().size(); ++i) m.addItem (i + 1, curves::presetNames()[i]);
            juce::Component::SafePointer<DistEditor> safe (this);
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&load), [safe] (int r)
            {
                if (safe == nullptr || r <= 0) return;
                const auto pts = curves::preset (r - 1);
                // a ready curve that is not odd -> ASYMMETRIC, else it keeps the SYM choice
                bool odd = true;
                for (int i = 0; i <= 20 && odd; ++i) { const float x = i / 20.f; odd = std::abs (dsp::mod::shapeAt (pts, x) + dsp::mod::shapeAt (pts, 1.f - x) - 1.f) < 0.01f; }
                const bool sym = odd && curves::get (safe->proc.apvts, safe->module, safe->view.st).sym;
                safe->view.store ({ pts, sym }, true);
            });
        }
    };
}
