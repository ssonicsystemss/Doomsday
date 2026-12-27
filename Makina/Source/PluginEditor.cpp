#include "PluginEditor.h"
#include "DoomsdayBrand.h"

using namespace juce;
namespace fl = doomsday::flat;

static doomsday::ui::Theme barTheme()
{
    const auto& t = fl::tokens();
    doomsday::ui::Theme th; th.bg = t.ground; th.panel = t.surface; th.text = th.value = t.text; th.label = t.textDim; th.dim = t.textMute;
    th.accents = { { t.hot, t.hot.darker (0.7f), Colour (0xffffe0d6) } };
    return th;
}

// lista 64 presetow z naglowkami kategorii
struct MakinaEditor::PresetList : public Component, private ListBoxModel
{
    struct Row { String text; int program; };
    explicit PresetList (MakinaProcessor& p) : proc (p)
    {
        String cat;
        for (int i = 0; i < p.getNumPrograms(); ++i)
        {
            const auto full = p.getProgramName (i); const auto c = full.upToFirstOccurrenceOf (" - ", false, false);
            if (c != cat) { rows.push_back ({ c, -1 }); cat = c; }
            rows.push_back ({ full.fromFirstOccurrenceOf (" - ", false, false), i });
        }
        box.setModel (this); box.setRowHeight (24); box.setColour (ListBox::backgroundColourId, Colours::transparentBlack);
        addAndMakeVisible (box); sync();
    }
    ~PresetList() override { box.setModel (nullptr); }
    void resized() override { box.setBounds (getLocalBounds()); }
    void sync()
    {
        const auto name = proc.currentPresetName();
        if (name == shown) return;
        shown = name; box.deselectAllRows();
        for (int i = 0; i < (int) rows.size(); ++i)
            if (rows[(size_t) i].program >= 0 && proc.getProgramName (rows[(size_t) i].program) == name) { box.selectRow (i); break; }
    }
    int getNumRows() override { return (int) rows.size(); }
    void paintListBoxItem (int row, Graphics& g, int w, int h, bool selected) override
    {
        if (! isPositiveAndBelow (row, (int) rows.size())) return;
        const auto& r = rows[(size_t) row]; const auto& t = fl::tokens(); auto& lf = fl::lnfOf (*this);
        const bool head = r.program < 0;
        if (selected && ! head) { g.setColour (t.hot); g.fillRoundedRectangle (4.f, 1.f, (float) w - 12.f, (float) h - 2.f, 6.f); }
        g.setColour (head ? t.textDim : selected ? t.ground : t.text);
        g.setFont (lf.font (head ? 11.f : 14.f, head ? fl::Bold : fl::SemiBold, head ? 0.1f : 0.f));
        g.drawText (r.text, head ? 8 : 16, 0, w - 24, h, Justification::centredLeft);
    }
    void listBoxItemClicked (int row, const MouseEvent&) override { pick (row); }
    void selectedRowsChanged (int row) override { if (box.hasKeyboardFocus (true)) pick (row); }        // strzalki gora / dol
    void pick (int row)
    {
        if (! isPositiveAndBelow (row, (int) rows.size()) || rows[(size_t) row].program < 0) return;
        const auto name = proc.getProgramName (rows[(size_t) row].program);
        shown = name;
        if (name != proc.currentPresetName()) proc.loadFactoryPreset (rows[(size_t) row].program);
    }
    MakinaProcessor& proc; std::vector<Row> rows; ListBox box; String shown { "?" };
};

struct MakinaEditor::Canvas : public Component
{
    struct Card { String title; Rectangle<int> area; };
    MakinaProcessor& proc; PresetList list; doomsday::ui::PresetBar bar; std::vector<Card> cards; std::vector<std::unique_ptr<Component>> items; float level = 0.f; int voices = 0;

    explicit Canvas (MakinaProcessor& p) : proc (p), list (p), bar (p, false, false)
    {
        setSize (W, H); addAndMakeVisible (list); addAndMakeVisible (bar);
        bar.setBounds (W - 316, 6, 300, 90);
        cards.push_back ({ "PRESETS", { 16, 104, 236, H - 120 } }); list.setBounds (24, 136, 220, H - 160);
        const auto hot = fl::tokens().hot, cool = fl::tokens().cool, grey = Colour (0xffb4bac3);
        const int x0 = 264, kw = 72, y1 = 104, y2 = 266, y3 = 428, y4 = 590, ch = 150;
        auto card = [&] (const char* t, int x, int y, int w) { cards.push_back ({ t, { x, y, w, ch } }); };
        auto knob = [&] (const char* id, const char* label, int x, int y, Colour c) { auto* a = proc.apvts.getParameter (id); jassert (a != nullptr); const bool bip = a->getNormalisableRange().start < -0.5f && std::abs (a->getNormalisableRange().start + a->getNormalisableRange().end) < 0.01f;
            auto k = std::make_unique<fl::Knob> (proc.apvts, id, label, c, bip, 44); k->setBounds (x, y + 56, kw, fl::Knob::heightFor (44)); addAndMakeVisible (*k); items.push_back (std::move (k)); };
        auto toggle = [&] (const char* id, int x, int y, Colour c) { auto t = std::make_unique<fl::Toggle> (proc.apvts, id, "", fl::Toggle::Pill, c); t->setBounds (x, y + 10, 44, 22); addAndMakeVisible (*t); items.push_back (std::move (t)); };
        auto seg = [&] (const char* id, StringArray l, int x, int y, int w, Colour c) { auto s = std::make_unique<fl::Segmented> (proc.apvts, id, l, c); s->setBounds (x, y + 8, w, 26); addAndMakeVisible (*s); items.push_back (std::move (s)); };

        // rzad 1: OSC A + THROW
        card ("OSC A", x0, y1, 390); seg ("oa_wave", { "SAW", "PWM", "PULSE", "TRI", "SINE", "DUO" }, x0 + 82, y1, 298, cool);
        { int x = x0 + 12; for (auto [id, l] : { std::pair { "oa_oct", "OCTAVE" }, { "oa_width", "WIDTH" }, { "oa_harm", "DUO HARM" }, { "oa_voices", "VOICES" }, { "oa_detune", "DETUNE" } }) { knob (id, l, x, y1, cool); x += kw + 2; } }
        card ("THROW", x0 + 402, y1, 500); toggle ("thr_on", x0 + 480, y1, hot); seg ("thr_sync", { "MS", "1/64", "1/32", "1/16", "1/8" }, x0 + 540, y1, 350, hot);
        { int x = x0 + 414; for (auto [id, l] : { std::pair { "thr_start", "START" }, { "thr_time", "TIME" }, { "thr_curve", "CURVE" }, { "thr_fall", "FALL" }, { "vib_depth", "VIBRATO" }, { "glide", "GLIDE" } }) { knob (id, l, x, y1, hot); x += 80; } }
        // rzad 2: FILTER + AMP
        card ("FILTER", x0, y2, 450); seg ("flt_type", { "LP24", "LP12", "BP", "HP" }, x0 + 90, y2, 220, cool);
        { int x = x0 + 12; for (auto [id, l] : { std::pair { "flt_cut", "CUTOFF" }, { "flt_res", "RES" }, { "flt_env", "ENV" }, { "fe_d", "DECAY" }, { "flt_drive", "DRIVE" }, { "flt_key", "KEY" } }) { knob (id, l, x, y2, cool); x += kw; } }
        card ("AMP", x0 + 462, y2, 440); seg ("play_mode", { "POLY", "MONO", "LEGATO" }, x0 + 530, y2, 220, grey);
        { int x = x0 + 474; for (auto [id, l] : { std::pair { "ae_a", "ATTACK" }, { "ae_d", "DECAY" }, { "ae_s", "SUSTAIN" }, { "ae_r", "RELEASE" }, { "sub_level", "SUB" } }) { knob (id, l, x, y2, grey); x += 84; } }
        { auto c = std::make_unique<fl::Toggle> (proc.apvts, "sub_on", "SUB ON", fl::Toggle::Chip, grey); c->setBounds (x0 + 462 + 356, y2 + 8, 72, 26); addAndMakeVisible (*c); items.push_back (std::move (c)); }
        // rzad 3: BOUNCE + DRIVE
        card ("BOUNCE", x0, y3, 450); toggle ("bnc_on", x0 + 92, y3, hot); seg ("bnc_mode", { "CUT", "DUCK" }, x0 + 150, y3, 130, hot); seg ("bnc_grid", { "1/8", "1/4", "1/2" }, x0 + 292, y3, 146, hot);
        { int x = x0 + 12; for (auto [id, l] : { std::pair { "bnc_amt", "AMOUNT" }, { "bnc_gap", "GAP" }, { "bnc_fade", "FADE" }, { "bnc_shape", "SHAPE" }, { "bnc_hold", "DUCK HOLD" }, { "bnc_oct", "OCTAVE" } }) { knob (id, l, x, y3, hot); x += kw; } }
        card ("DRIVE", x0 + 462, y3, 440); toggle ("drv_on", x0 + 530, y3, hot); seg ("drv_type", { "SOFT", "TUBE", "HARD" }, x0 + 590, y3, 200, hot);
        { int x = x0 + 474; for (auto [id, l] : { std::pair { "drv_amt", "DRIVE" }, { "drv_tone", "TONE" }, { "drv_low", "CLEAN LOW" }, { "den_amt", "DENSITY" }, { "mac_era", "ERA" } }) { knob (id, l, x, y3, hot); x += 84; } }
        // rzad 4: EFEKTY + OUTPUT
        card ("CHORUS", x0, y4, 170); toggle ("cho_on", x0 + 116, y4, cool); knob ("cho_mix", "MIX", x0 + 12, y4, cool); knob ("cho_depth", "DEPTH", x0 + 86, y4, cool);
        card ("DELAY", x0 + 182, y4, 170); toggle ("dly_on", x0 + 298, y4, cool); knob ("dly_mix", "MIX", x0 + 194, y4, cool); knob ("dly_fb", "FEEDBACK", x0 + 268, y4, cool);
        card ("REVERB", x0 + 364, y4, 170); toggle ("rvb_on", x0 + 480, y4, cool); knob ("rvb_mix", "MIX", x0 + 376, y4, cool); knob ("rvb_decay", "DECAY", x0 + 450, y4, cool);
        card ("OUTPUT", x0 + 546, y4, 356); seg ("quality", { "1x", "2x", "4x" }, x0 + 720, y4, 170, grey);
        knob ("st_width", "WIDTH", x0 + 558, y4, grey); knob ("st_mono", "MONO BELOW", x0 + 640, y4, grey); knob ("transpose", "TRANSPOSE", x0 + 722, y4, grey); knob ("master", "MASTER", x0 + 804, y4, grey);
    }
    void paint (Graphics& g) override
    {
        const auto& t = fl::tokens(); auto& lf = fl::lnfOf (*this); g.fillAll (t.ground);
        const float s = (float) getParentWidth() / (float) W > 0.f ? (float) getParentWidth() / (float) W : 1.f;
        doomsday::brand::drawHeaderBadge (g, s, 0.55f); const float x = doomsday::brand::headerTextX (s);
        g.setColour (t.text); g.setFont (lf.font (22.f, fl::Bold)); g.drawText ("MAKINA", Rectangle<float> (x, 34.f, 200.f, 26.f), Justification::centredLeft);
        g.setColour (t.textDim); g.setFont (lf.font (12.f)); g.drawText ("v0.1 TEST  -  temporary window", Rectangle<float> (x, 60.f, 300.f, 18.f), Justification::centredLeft);
        const Rectangle<float> m (560.f, 46.f, 220.f, 8.f); g.setColour (t.border); g.fillRoundedRectangle (m, 4.f);
        const float db = Decibels::gainToDecibels (level, -60.f), v = jlimit (0.f, 1.f, (db + 60.f) / 60.f);
        g.setColour (db > -0.5f ? t.hot : t.cool); if (v > 0.02f) g.fillRoundedRectangle (m.withWidth (m.getWidth() * v), 4.f);
        g.setColour (t.textDim); g.drawText (String (db <= -59.f ? String ("-inf") : String (db, 1)) + " dB     voices " + String (voices), Rectangle<float> (560.f, 60.f, 220.f, 18.f), Justification::centredLeft);
        for (auto& c : cards) fl::card (g, lf, c.area, c.title);
    }
};

MakinaEditor::MakinaEditor (MakinaProcessor& p) : AudioProcessorEditor (p), proc (p), barLook (barTheme())
{
    setLookAndFeel (&look);
    canvas = std::make_unique<Canvas> (p); addAndMakeVisible (*canvas);
    canvas->bar.setLookAndFeel (&barLook);
    setResizable (true, true); getConstrainer()->setFixedAspectRatio ((double) W / H); setResizeLimits (W * 6 / 10, H * 6 / 10, W * 2, H * 2);
    setSize (W, H); timerCallback(); startTimerHz (30);
}
MakinaEditor::~MakinaEditor() { stopTimer(); canvas->bar.setLookAndFeel (nullptr); canvas.reset(); setLookAndFeel (nullptr); }
void MakinaEditor::resized() { if (canvas != nullptr) doomsday::ui::scaleCanvas (*this, *canvas, W, H); }
void MakinaEditor::timerCallback()
{
    canvas->level = jmax (proc.outputPeak(), canvas->level * 0.88f); canvas->voices = proc.voicesPlaying();
    canvas->repaint (540, 36, 260, 46); canvas->bar.refresh(); canvas->list.sync();
}
