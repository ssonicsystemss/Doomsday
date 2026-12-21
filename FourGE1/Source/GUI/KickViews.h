#pragma once
// =====================================================================
//  4GE v1.0 - KICK screen, part 1 (mockup C2): the shared VIEW state, the WAVEFORM (coloured by the loudest lane + the selected
//  lane's pitch) and the LANE LIST (rows: name / source / volume / M / S, blocks on the kick's time: drag = START, edges = LENGTH,
//  double-click the name = rename, right-click = lane menu, + ADD LANE). GUI only: values go through the processor's parameters,
//  the waveforms come from the KICK PREVIEW thread.
// =====================================================================
#include "Widgets.h"

namespace g4::ui
{
    struct View
    {
        explicit View (G4Processor& p) : proc (p) {}
        G4Processor& proc;
        Frame frame = Frame::defaults();         // the parameters now (message thread snapshot)
        preview::Result pv;                      // the newest preview
        float viewMs = 600.f;                    // the time span of the waveform + lanes (held still while dragging)
        std::vector<int> rows;                   // the lanes in display order
        int selected = -1, dragging = 0;
        std::function<void()> selectionChanged, structureChanged, addLaneMenu;
        std::function<void (int)> saveLanePreset;

        // round time marks: 25 / 50 / 100 / 200 / 250 / 500 ms - at most 7 over the view
        float tickStep() const { for (float st : { 25.f, 50.f, 100.f, 200.f, 250.f, 500.f }) if (viewMs / st <= 7.f) return st; return 1000.f; }
        float beatMs() const { return 60000.f / juce::jmax (20.f, frame[P::tempoLocal]); }
        timing::Window window (int slot) const { return timing::window (frame, slot, beatMs(), beatMs()); }   // (the note held one beat)
        juce::Colour colour (int slot) const
        {
            const auto c = patch::colour (proc.apvts, slot);
            return c != 0 ? juce::Colour (c) : palette (slot);
        }
        juce::String name (int slot) const { return patch::name (proc.apvts, slot); }
        bool isControl (int slot) const { return slot >= 0 && frame.idx (lane::param (slot, lane::FKind)) == lane::Control; }
        // the lane row's bar: VOLUME (an AUDIO lane) or AMOUNT (a CONTROL lane: how far it moves its targets)
        int levelParam (int slot) const { return isControl (slot) ? lane::ctl (slot, lane::CtlAmount) : lane::param (slot, lane::Level); }
        void select (int slot) { if (slot != selected) { selected = slot; if (selectionChanged) selectionChanged(); } }

        // a parameter gesture (one undo step + host gesture)
        juce::RangedAudioParameter* p (int id) const { return proc.apvts.getParameter (def (id).id); }
        void begin (int id, const juce::String& what) { if (what.isNotEmpty()) proc.step (what); if (auto* q = p (id)) q->beginChangeGesture(); ++dragging; }
        void set (int id, float real) { if (auto* q = p (id)) q->setValueNotifyingHost (q->convertTo0to1 (real)); }
        void end (int id) { if (auto* q = p (id)) q->endChangeGesture(); dragging = juce::jmax (0, dragging - 1); }
        void once (int id, float real, const juce::String& what) { begin (id, what); set (id, real); end (id); }
    };

    // ------------------------------------------------------------------ WAVEFORM
    class WaveScope : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit WaveScope (View& v) : view (v) { setTooltip ("KICK|the whole kick, coloured by the loudest lane - the white line = the selected lane's pitch"); }
        void paint (juce::Graphics& g) override
        {
            using namespace juce;
            panel (g, getLocalBounds().toFloat());
            const auto gr = getLocalBounds().toFloat().reduced (12.f, 10.f).withTrimmedBottom (14.f);
            const float gw = gr.getWidth(), h = gr.getHeight(), mid = gr.getCentreY();
            g.setColour (Colour (0xff1a1c20));
            for (float t = 0.f; t <= view.viewMs; t += view.tickStep() * 0.5f) g.fillRect (gr.getX() + gw * t / view.viewMs, gr.getY(), 1.f, h);
            g.setColour (Colour (0xff22252a)); g.fillRect (gr.getX(), mid, gw, 1.f);
            const auto& pv = view.pv;
            if (view.rows.empty())
            {
                g.setFont (mi (9.f)); g.setColour (C::faint);
                g.drawText ("NEW KICK  /  + ADD LANE", gr, Justification::centred, false);
            }
            else if (! pv.hi.empty())
            {
                for (int x = 0; x < (int) gw; ++x)
                {
                    const float ms = (float) x / gw * view.viewMs;
                    const int c = (int) (ms / pv.viewMs * preview::cols);
                    if (c < 0 || c >= preview::cols) continue;
                    const float y0 = mid - pv.hi[(size_t) c] * h * 0.46f, y1 = mid - pv.lo[(size_t) c] * h * 0.46f;
                    const int o = pv.owner[(size_t) c];
                    g.setColour (o >= 0 ? view.colour (o) : C::dim);
                    g.fillRect (gr.getX() + (float) x, y0, 1.f, jmax (1.f, y1 - y0));
                }
            }
            // the selected lane's pitch (display only: the same curve the engine plays)
            if (view.selected >= 0)
            {
                const auto& f = view.frame; const int k = view.selected;
                using namespace lane;
                const auto w = view.window (k);
                const float pS = f[param (k, PStart)], pE = f[param (k, PEnd)], pR = f[param (k, PRange)];
                const float pT = dsp::lanePitchTime (f, k, w, view.beatMs());
                const float s0 = pE + pR * (pS - pE);
                const float lo = jmin (s0, pE), hi = jmax (s0, pE);
                Path pp; bool first = true;
                for (int x = 0; x <= (int) gw; x += 2)
                {
                    const float ms = (float) x / gw * view.viewMs - w.startMs;
                    if (ms < 0.f || ms > w.endMs - w.startMs) continue;
                    const float st = dsp::laneSemis (f, k, ms, pT);
                    const float u = hi - lo < 0.01f ? 0.5f : (st - lo) / (hi - lo);
                    const float y = gr.getY() + h * 0.06f + (1.f - u) * h * 0.86f;
                    if (first) pp.startNewSubPath (gr.getX() + (float) x, y); else pp.lineTo (gr.getX() + (float) x, y);
                    first = false;
                }
                g.setColour (C::text.withAlpha (0.85f)); g.strokePath (pp, PathStrokeType (1.6f));
            }
            // time labels + the legend (the lanes' colours)
            g.setFont (ba (10.f)); g.setColour (C::ghost);
            for (float t = 0.f; t < view.viewMs - 1.f; t += view.tickStep())
                g.drawText (String (roundToInt (t)) + " ms", Rectangle<float> (gr.getX() + gw * t / view.viewMs + 4.f, gr.getBottom() + 1.f, 80.f, 13.f), Justification::centredLeft, false);
            float lx = gr.getRight();
            auto item = [&] (const String& t, Colour c)
            {
                const float tw = GlyphArrangement::getStringWidth (mi (8.5f), t);
                lx -= tw + 32.f;
                g.setColour (c); g.fillRoundedRectangle (lx, gr.getY() + 2.f, 8.f, 8.f, 2.f);
                g.setFont (mi (8.5f)); g.setColour (C::dim); g.drawText (t, Rectangle<float> (lx + 12.f, gr.getY() - 1.f, tw + 4.f, 14.f), Justification::centredLeft, false);
            };
            if (view.selected >= 0) item ("PITCH", C::text);
            for (int i = jmin (5, (int) view.rows.size()) - 1; i >= 0; --i) item (view.name (view.rows[(size_t) i]).toUpperCase(), view.colour (view.rows[(size_t) i]));
        }
    private:
        View& view;
    };

    // ------------------------------------------------------------------ LANE LIST
    class LaneList : public juce::Component, public juce::TooltipClient
    {
    public:
        static constexpr int rulerH = 26, rowH = 42, headW = 262, addH = 40;
        explicit LaneList (View& v) : view (v)
        {
            addChildComponent (ed);
            ed.setFont (mi (10.f)); ed.setJustification (juce::Justification::centredLeft); ed.setIndents (4, 4);
            ed.onReturnKey = [this] { commitRename(); };
            ed.onEscapeKey = [this] { ed.setVisible (false); };
            ed.onFocusLost = [this] { commitRename(); };
        }
        float trackX() const { return (float) headW + 1.f; }
        float trackW() const { return (float) getWidth() - trackX() - 1.f; }
        int contentH() const { return (int) view.rows.size() * rowH + addH; }
        void clampScroll() { scroll = juce::jlimit (0, juce::jmax (0, contentH() - (getHeight() - rulerH)), scroll); }

        void paint (juce::Graphics& g) override
        {
            using namespace juce;
            panel (g, getLocalBounds().toFloat());
            title (g, "LANES", { 14, 0, headW - 26, rulerH }, String ((int) view.rows.size()) + " / 32");
            g.setFont (ba (10.5f)); g.setColour (C::faint);
            for (float t = 0.f; t < view.viewMs - 1.f; t += view.tickStep())
                g.drawText (String (roundToInt (t)), Rectangle<float> (trackX() + trackW() * t / view.viewMs + 6.f, 0.f, 60.f, (float) rulerH), Justification::centredLeft, false);
            g.setColour (C::line); g.fillRect (1, rulerH - 1, getWidth() - 2, 1);

            Graphics::ScopedSaveState ss (g);
            g.reduceClipRegion (1, rulerH, getWidth() - 2, getHeight() - rulerH - 1);
            for (size_t i = 0; i < view.rows.size(); ++i) paintRow (g, (int) i);
            const int ay = rulerH + (int) view.rows.size() * rowH - scroll;
            if (view.rows.size() < lane::numSlots)
            {
                g.setColour (C::controlEdge);
                const float dl[] { 3.f, 3.f };
                Path box; box.addRoundedRectangle (14.f, (float) ay + 10.f, 20.f, 20.f, 4.f);
                Path dashed; PathStrokeType (1.f).createDashedStroke (dashed, box, dl, 2); g.fillPath (dashed);
                g.setFont (ba (14.f)); g.setColour (C::mute); g.drawText ("+", 14, ay + 10, 20, 20, Justification::centred, false);
                g.setFont (mi (9.f)); g.drawText ("ADD LANE", 42, ay, 200, addH, Justification::centredLeft, false);
            }
        }

        void paintRow (juce::Graphics& g, int i)
        {
            using namespace juce;
            const int k = view.rows[(size_t) i];
            const int y = rulerH + i * rowH - scroll;
            if (y > getHeight() || y + rowH < rulerH) return;
            const auto& f = view.frame;
            const bool sel = k == view.selected;
            const auto col = view.colour (k);
            if (sel) { g.setColour (C::sel); g.fillRect (1, y, getWidth() - 2, rowH); g.setColour (C::red); g.fillRoundedRectangle (1.f, (float) y + 6.f, 3.f, (float) rowH - 12.f, 1.5f); }
            g.setColour (C::rowLine); g.fillRect (1, y + rowH - 1, getWidth() - 2, 1); g.fillRect (headW, y, 1, rowH);
            // head: colour, name, source, volume bar, dB, M, S
            const bool on = f.on (lane::param (k, lane::Enable));
            g.setColour (on ? col : col.withAlpha (0.3f)); g.fillRoundedRectangle (14.f, (float) y + 10.f, 4.f, 22.f, 2.f);
            g.setFont (mi (9.5f)); g.setColour (on ? C::text : C::faint);
            g.drawText (view.name (k).toUpperCase(), 27, y + 6, 84, 15, Justification::centredLeft, true);
            g.setFont (ba (11.f)); g.setColour (C::mute);
            const int srcType = f.idx (lane::param (k, lane::Source));
            const auto smpName = srcType == lane::Sample ? view.proc.samples.name (k) : String();
            if (view.isControl (k))
            {
                const int n = (int) controls::assigns (view.proc.apvts, k).size();
                g.setColour (n > 0 ? C::text3 : C::red.withAlpha (0.8f));
                g.drawText (n > 0 ? String (n) + (n == 1 ? " TARGET" : " TARGETS") : String ("NO TARGET"), 27, y + 21, 84, 14, Justification::centredLeft, true);
            }
            else
            g.drawText (srcType == lane::Sample ? (smpName.isNotEmpty() ? smpName.toUpperCase() : String ("SAMPLE - EMPTY"))
                                                : srcType == lane::Noise ? Choices::noiseTypes()[f.idx (lane::src (k, lane::NoiseType))] + " NOISE"
                                                : Choices::sources()[srcType], 27, y + 21, 84, 14, Justification::centredLeft, true);
            const auto bar = levelBar (y);
            g.setColour (C::meter); g.fillRoundedRectangle (bar, 2.f);
            g.setColour (col); g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * view.p (view.levelParam (k))->getValue()), 2.f);
            g.setFont (ba (11.5f)); g.setColour (C::text3);
            g.drawText (formatValue (def (view.levelParam (k)), f[view.levelParam (k)]), dbArea (y), Justification::centredRight, false);
            auto btn = [&] (Rectangle<float> r, const String& t, bool v, Colour onC)
            {
                g.setColour (v ? onC : C::control); g.fillRoundedRectangle (r, 4.f);
                g.setFont (mi (8.f)); g.setColour (v ? Colour (0xff111111) : C::mute); g.drawText (t, r, Justification::centred, false);
            };
            btn (muteBtn (y), "M", f.on (lane::param (k, lane::Mute)), C::amber);
            btn (soloBtn (y), "S", f.on (lane::param (k, lane::Solo)), Colour (0xff36a9d6));
            // the track: grid + the block with this lane's own waveform
            g.setColour (Colour (0xff1a1c20));
            for (float t = view.tickStep() * 0.5f; t < view.viewMs; t += view.tickStep() * 0.5f) g.fillRect (trackX() + trackW() * t / view.viewMs, (float) y, 1.f, (float) rowH - 1.f);
            const auto b = block (k, y);
            g.setColour (col.withAlpha (0.13f)); g.fillRoundedRectangle (b, 5.f);
            if (view.isControl (k))
            {
                // a CONTROL lane: its value over the kick's time (the rise in the window, then HOLD / RELEASE / DROP)
                Graphics::ScopedSaveState s2 (g);
                g.reduceClipRegion (Rectangle<int> ((int) trackX(), y, (int) trackW(), rowH));
                Path p; const float y0 = b.getBottom() - 2.f, hh = b.getHeight() - 4.f;
                for (int x = (int) trackX(); x <= (int) (trackX() + trackW()); x += 2)
                {
                    const float ms = ((float) x - trackX()) / trackW() * view.viewMs;
                    const float v = dsp::mod::controlValue (f, k, ms, view.beatMs(), view.beatMs());
                    if (x == (int) trackX()) p.startNewSubPath ((float) x, y0 - v * hh); else p.lineTo ((float) x, y0 - v * hh);
                }
                Path fill (p); fill.lineTo (trackX() + trackW(), y0); fill.lineTo (trackX(), y0); fill.closeSubPath();
                g.setColour (col.withAlpha (on ? 0.22f : 0.08f)); g.fillPath (fill);
                g.setColour (col.withAlpha (on ? 0.95f : 0.4f)); g.strokePath (p, PathStrokeType (1.6f));
            }
            else
            {
                Graphics::ScopedSaveState s2 (g);
                Path clip; clip.addRoundedRectangle (b, 5.f); g.reduceClipRegion (clip);
                const auto& pk = view.pv.lanePk[(size_t) k];
                float mx = 1.0e-6f; if (! pk.empty()) for (float v : pk) mx = jmax (mx, v);
                g.setColour (col.withAlpha (on ? 0.8f : 0.35f));
                for (int x = (int) b.getX(); x < (int) b.getRight(); ++x)
                {
                    float a = 0.f;
                    if (! pk.empty())
                    {
                        const float ms = ((float) x - trackX()) / trackW() * view.viewMs;
                        const int c = (int) (ms / view.pv.viewMs * preview::cols);
                        if (c >= 0 && c < preview::cols) a = pk[(size_t) c] / mx;
                    }
                    const float hh = jmax (0.6f, a * b.getHeight() * 0.46f);
                    g.fillRect ((float) x, b.getCentreY() - hh, 1.f, 2.f * hh);
                }
            }
            g.setColour (col.withAlpha (sel ? 0.95f : 0.5f)); g.drawRoundedRectangle (b.reduced (0.5f), 5.f, sel ? 1.5f : 1.f);
            if (f.idx (lane::param (k, lane::Sync)) == lane::Free)
            {
                g.setColour (col);
                g.fillRoundedRectangle (b.getX() + 1.f, b.getCentreY() - 7.f, 3.f, 14.f, 1.5f);
                g.fillRoundedRectangle (b.getRight() - 4.f, b.getCentreY() - 7.f, 3.f, 14.f, 1.5f);
            }
            else
            {
                g.setFont (mi (7.5f)); g.setColour (col);
                g.drawText (Choices::syncModes()[f.idx (lane::param (k, lane::Sync))], b.reduced (6.f, 0.f), Justification::centredRight, false);
            }
        }

        // ---- geometry
        juce::Rectangle<float> levelBar (int y) const { return { 114.f, (float) y + 19.f, 38.f, 4.f }; }
        juce::Rectangle<int> dbArea (int y) const { return { 152, y, 48, rowH }; }
        juce::Rectangle<float> muteBtn (int y) const { return { (float) headW - 53.f, (float) y + 11.f, 20.f, 20.f }; }
        juce::Rectangle<float> soloBtn (int y) const { return { (float) headW - 30.f, (float) y + 11.f, 20.f, 20.f }; }
        juce::Rectangle<float> block (int k, int y) const
        {
            const auto w = view.window (k);
            const float x0 = trackX() + w.startMs / view.viewMs * trackW();
            const float x1 = trackX() + juce::jmin (w.endMs, view.viewMs * 4.f) / view.viewMs * trackW();
            return { x0, (float) y + 6.f, juce::jmax (4.f, x1 - x0), (float) rowH - 12.f };
        }
        int rowAt (float y) const { const int r = (int) std::floor ((y - rulerH + scroll) / rowH); return y < rulerH ? -2 : r; }

        enum Hit { None, Head, Name, Level, Mute, Solo, Body, LeftEdge, RightEdge, Add };
        Hit hitTest (juce::Point<float> p, int& slot) const
        {
            slot = -1;
            const int r = rowAt (p.y);
            if (r < 0) return None;
            if (r >= (int) view.rows.size())
                return r == (int) view.rows.size() && p.y < rulerH + (float) contentH() - scroll && view.rows.size() < lane::numSlots ? Add : None;
            slot = view.rows[(size_t) r];
            const int y = rulerH + r * rowH - scroll;
            if (p.x < headW)
            {
                if (muteBtn (y).expanded (2.f).contains (p)) return Mute;
                if (soloBtn (y).expanded (2.f).contains (p)) return Solo;
                if (levelBar (y).expanded (3.f, 8.f).contains (p)) return Level;
                if (p.x >= 27.f && p.x < 111.f) return Name;
                return Head;
            }
            const auto b = block (slot, y);
            const bool free = view.frame.idx (lane::param (slot, lane::Sync)) == lane::Free;
            if (free && std::abs (p.x - b.getRight()) < 6.f && p.y > b.getY() && p.y < b.getBottom()) return RightEdge;
            if (free && std::abs (p.x - b.getX()) < 6.f && p.y > b.getY() && p.y < b.getBottom()) return LeftEdge;
            if (b.contains (p)) return Body;
            return Head;
        }
        juce::String getTooltip() override
        {
            int k; switch (hitTest (lastMouse, k))
            {
                case Name:      return "LANE|click = select, double-click = rename, right-click = lane menu";
                case Level:     return view.isControl (k) ? "AMOUNT|how far this CONTROL lane moves its targets; drag left / right, double-click = 100 %" : "VOLUME|drag left / right, double-click = 0 dB";
                case Mute:      return "MUTE|silence this lane";
                case Solo:      return "SOLO|hear only the soloed lanes";
                case Body:      return "LANE BLOCK|drag = START (when the lane plays); Alt = 0.1 ms steps";
                case LeftEdge:  return "START EDGE|drag = START, the end stays";
                case RightEdge: return "END EDGE|drag = LENGTH";
                case Add:       return "ADD LANE|a new lane: empty (by source), a FACTORY lane preset or one of yours (32 max)";
                case Head:      return "LANE|click = select, right-click = lane menu";
                default:        return "LANES|the layers of the kick on its time";
            }
        }

        // ---- mouse
        void mouseMove (const juce::MouseEvent& e) override
        {
            lastMouse = e.position;
            int k; const auto h = hitTest (e.position, k);
            setMouseCursor (h == LeftEdge || h == RightEdge || h == Level ? juce::MouseCursor::LeftRightResizeCursor
                            : h == Body ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
        }
        void mouseDown (const juce::MouseEvent& e) override
        {
            lastMouse = e.position;
            int k; hit = hitTest (e.position, k); dragSlot = k;
            if (hit == Add) { if (view.addLaneMenu) { view.addLaneMenu(); return; } const int s = view.proc.laneAdd(); if (s >= 0) { view.select (s); if (view.structureChanged) view.structureChanged(); } return; }
            if (k < 0) return;
            view.select (k);
            if (e.mods.isPopupMenu()) { laneMenu (k); hit = None; return; }
            using namespace lane;
            switch (hit)
            {
                case Mute:  view.once (param (k, lane::Mute), view.frame.on (param (k, lane::Mute)) ? 0.f : 1.f, "Mute"); hit = None; break;
                case Solo:  view.once (param (k, lane::Solo), view.frame.on (param (k, lane::Solo)) ? 0.f : 1.f, "Solo"); hit = None; break;
                case Level: v0 = view.p (view.levelParam (k))->getValue(); view.begin (view.levelParam (k), view.isControl (k) ? "Control amount" : "Lane volume"); break;
                case Body: case LeftEdge: case RightEdge:
                    s0 = view.frame[param (k, Start)]; l0 = view.frame[param (k, Length)];
                    view.begin (param (k, Start), "Move lane"); view.begin (param (k, Length), {});
                    break;
                default: hit = None;
            }
        }
        void mouseDrag (const juce::MouseEvent& e) override
        {
            using namespace lane;
            const int k = dragSlot;
            if (k < 0) return;
            const float dx = (float) e.getDistanceFromDragStartX();
            if (hit == Level) { view.set (view.levelParam (k), view.p (view.levelParam (k))->convertFrom0to1 (juce::jlimit (0.f, 1.f, v0 + dx / (e.mods.isShiftDown() ? 600.f : 150.f)))); return; }
            const float step = e.mods.isAltDown() ? 0.1f : 1.f;
            auto q = [step] (float v) { return std::round (v / step) * step; };
            const float dms = dx / trackW() * view.viewMs;
            if (hit == Body) view.set (param (k, Start), juce::jlimit (0.f, 2000.f, q (s0 + dms)));
            else if (hit == RightEdge) view.set (param (k, Length), juce::jlimit (1.f, 4000.f, q (l0 + dms)));
            else if (hit == LeftEdge)
            {
                const float s = juce::jlimit (0.f, s0 + l0 - 1.f, q (s0 + dms));
                view.set (param (k, Start), s); view.set (param (k, Length), s0 + l0 - s);
            }
        }
        void mouseUp (const juce::MouseEvent&) override
        {
            using namespace lane;
            if (dragSlot >= 0)
            {
                if (hit == Level) view.end (view.levelParam (dragSlot));
                if (hit == Body || hit == LeftEdge || hit == RightEdge) { view.end (param (dragSlot, Start)); view.end (param (dragSlot, Length)); }
            }
            hit = None;
        }
        void mouseDoubleClick (const juce::MouseEvent& e) override
        {
            int k; const auto h = hitTest (e.position, k);
            if (h == Name) startRename (k);
            else if (h == Level) view.once (view.levelParam (k), def (view.levelParam (k)).def, view.isControl (k) ? "Control amount" : "Lane volume");
        }
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override { scroll -= (int) (w.deltaY * 160.f); clampScroll(); repaint(); }

        void startRename (int k)
        {
            const int r = (int) (std::find (view.rows.begin(), view.rows.end(), k) - view.rows.begin());
            renaming = k;
            ed.setBounds (22, rulerH + r * rowH - scroll + 8, 150, 26);
            ed.setText (view.name (k), false); ed.setVisible (true); ed.grabKeyboardFocus(); ed.selectAll();
        }
        void commitRename()
        {
            if (! ed.isVisible()) return;
            ed.setVisible (false);
            if (renaming >= 0 && ed.getText().trim().isNotEmpty() && ed.getText().trim() != view.name (renaming)) { view.proc.laneRename (renaming, ed.getText().trim().toUpperCase()); if (view.structureChanged) view.structureChanged(); }
            renaming = -1;
        }

        void laneMenu (int k)
        {
            juce::PopupMenu m, cols;
            m.addItem (1, "Rename");
            m.addItem (2, "Duplicate", view.rows.size() < lane::numSlots);
            m.addItem (3, "Delete");
            m.addSeparator();
            const int pos = (int) (std::find (view.rows.begin(), view.rows.end(), k) - view.rows.begin());
            m.addItem (4, "Move up", pos > 0);
            m.addItem (5, "Move down", pos + 1 < (int) view.rows.size());
            for (int i = 0; i < 12; ++i) cols.addColouredItem (100 + i, "Colour " + juce::String (i + 1), palette (i));
            cols.addItem (99, "Default colour");
            m.addSubMenu ("Colour", cols);
            m.addSeparator();
            m.addItem (6, "Save as lane preset...");
            juce::Component::SafePointer<LaneList> safe (this);
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(), [safe, k, pos] (int r)
            {
                if (safe == nullptr || r <= 0) return;
                auto& v = safe->view;
                if (r == 1) { safe->startRename (k); return; }
                if (r == 2) { const int s = v.proc.laneDuplicate (k); if (s >= 0) v.select (s); }
                if (r == 3) { v.proc.laneRemove (k); v.select (-1); }
                if (r == 4) v.proc.laneMove (k, pos - 1);
                if (r == 5) v.proc.laneMove (k, pos + 1);
                if (r == 6) { if (v.saveLanePreset) v.saveLanePreset (k); return; }
                if (r == 99) v.proc.laneSetColour (k, 0);
                if (r >= 100) v.proc.laneSetColour (k, palette (r - 100).getARGB());
                if (v.structureChanged) v.structureChanged();
            });
        }
        void ensureVisible (int k)
        {
            const int r = (int) (std::find (view.rows.begin(), view.rows.end(), k) - view.rows.begin());
            const int y = r * rowH, visH = getHeight() - rulerH;
            if (y < scroll) scroll = y; else if (y + rowH > scroll + visH) scroll = y + rowH - visH;
            clampScroll();
        }
    private:
        View& view;
        juce::TextEditor ed;
        int renaming = -1, scroll = 0, dragSlot = -1;
        Hit hit = None;
        float s0 = 0.f, l0 = 0.f, v0 = 0.f;
        juce::Point<float> lastMouse;
    };
}
