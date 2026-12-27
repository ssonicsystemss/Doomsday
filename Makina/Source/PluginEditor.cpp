#include "PluginEditor.h"
#include <map>
#include <vector>
#include <cmath>

using namespace juce;

namespace
{
const Colour ink (0xff17181b), paper (0xffe6e8ea), silver (0xffc4c8cc),
             red (0xffad1025), blue (0xff164688), white (0xfffafafa);

Font face (float height, int style = Font::bold)
{
    return Font (FontOptions (height, style));
}

struct IberiaLook final : LookAndFeel_V4
{
    IberiaLook()
    {
        setColour (ComboBox::backgroundColourId, white);
        setColour (ComboBox::textColourId, ink);
        setColour (ComboBox::arrowColourId, ink);
        setColour (ComboBox::outlineColourId, Colour (0xff90969d));
        setColour (PopupMenu::backgroundColourId, ink);
        setColour (PopupMenu::textColourId, white);
        setColour (PopupMenu::highlightedBackgroundColourId, red);
        setColour (PopupMenu::highlightedTextColourId, white);
        setColour (Slider::textBoxTextColourId, red);
        setColour (Slider::textBoxBackgroundColourId, white);
        setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
        setColour (TextEditor::backgroundColourId, white);
        setColour (TextEditor::textColourId, ink);
    }

    Font getComboBoxFont (ComboBox&) override { return face (14.5f); }
    Font getTextButtonFont (TextButton&, int) override { return face (15.f); }

    void drawButtonBackground (Graphics& g, Button& b, const Colour&, bool over, bool down) override
    {
        g.fillAll (down || b.getToggleState() ? red : over ? blue : ink);
        if (b.hasKeyboardFocus (true) || over)
        {
            g.setColour (white);
            g.drawRect (b.getLocalBounds().reduced (1));
        }
    }

    Label* createSliderTextBox (Slider& s) override
    {
        auto* l = LookAndFeel_V4::createSliderTextBox (s);
        l->setFont (face (15.f));
        l->setBorderSize (BorderSize<int> (0));
        return l;
    }

    void drawRotarySlider (Graphics& g, int x, int y, int w, int h, float value,
                           float start, float end, Slider& s) override
    {
        const float cx = x + w * .5f, cy = y + h * .5f;
        const float radius = jmax (4.f, jmin (w, h) * .5f - 4.f);
        const float angle = start + (end - start) * value;
        const float origin = s.getMinimum() < 0 && s.getMaximum() > 0
            ? start + (end - start) * (float) s.valueToProportionOfLength (0) : start;
        auto arc = [&] (float a, float b, Colour colour)
        {
            Path path;
            path.addCentredArc (cx, cy, radius, radius, 0, jmin (a,b), jmax (a,b), true);
            g.setColour (colour);
            g.strokePath (path, PathStrokeType (4.f));
        };
        arc (start, end, Colour (0xffa4abb2));
        if (angle != origin) arc (origin, angle, red);
        g.setColour (s.isMouseOverOrDragging() || s.hasKeyboardFocus (true) ? blue : ink);
        g.drawLine (cx, cy, cx + std::sin (angle) * (radius - 4),
                    cy - std::cos (angle) * (radius - 4), 3.f);
        g.fillEllipse (cx - 2, cy - 2, 4.f, 4.f);
    }
};

doomsday::ui::Theme presetTheme()
{
    doomsday::ui::Theme t;
    t.bg = t.panel = ink;
    t.value = t.text = white;
    t.label = t.dim = silver;
    t.accents = { { Colour (0xfff04455), red, white } };
    return t;
}

using State = AudioProcessorValueTreeState;

// Keep attachments alive across page changes. They are destroyed before their controls.
struct Field final : Component
{
    String id, caption, fullName;
    Slider knob;
    ComboBox menu;
    TextButton power;
    std::unique_ptr<State::SliderAttachment> sliderLink;
    std::unique_ptr<State::ComboBoxAttachment> menuLink;
    std::unique_ptr<State::ButtonAttachment> powerLink;

    Field (State& state, const mk::ParamInfo& info)
        : id (info.id), fullName (String::fromUTF8 (info.name))
    {
        auto* parameter = state.getParameter (id);
        jassert (parameter != nullptr);
        const String help = fullName + "  /  " + id + (info.automatable ? "" : "  /  no automation");
        if (info.kind == mk::Kind::Bool)
        {
            addAndMakeVisible (power);
            power.setClickingTogglesState (true);
            power.setTooltip (help);
            power.setTitle (fullName);
            power.setColour (TextButton::textColourOffId, white);
            power.setColour (TextButton::textColourOnId, white);
            power.onStateChange = [this] { power.setButtonText (power.getToggleState() ? "ON" : "OFF"); };
            powerLink = std::make_unique<State::ButtonAttachment> (state, id, power);
            power.setButtonText (power.getToggleState() ? "ON" : "OFF");
        }
        else if (info.kind == mk::Kind::Choice)
        {
            addAndMakeVisible (menu);
            menu.setTitle (fullName);
            menu.setTooltip (help);
            menu.addItemList (StringArray::fromTokens (info.options, "|", ""), 1);
            if (id == "chd_type") menu.setItemEnabled (8, false);
            menuLink = std::make_unique<State::ComboBoxAttachment> (state, id, menu);
        }
        else
        {
            addAndMakeVisible (knob);
            knob.setTitle (fullName);
            knob.setTooltip (help);
            knob.setSliderStyle (Slider::RotaryVerticalDrag);
            knob.setTextBoxStyle (Slider::TextBoxBelow, false, 96, 21);
            knob.setMouseDragSensitivity (210);
            knob.setScrollWheelEnabled (false);
            sliderLink = std::make_unique<State::SliderAttachment> (state, id, knob);
            knob.setDoubleClickReturnValue (true, parameter->convertFrom0to1 (parameter->getDefaultValue()));
            // The processor parses kHz and seconds. Also accept a decimal comma.
            knob.valueFromTextFunction = [parameter, this] (const String& input)
            {
                auto t = input.trim().replaceCharacter (',', '.');
                if (! t.containsAnyOf ("0123456789")) return knob.getValue();
                return (double) parameter->convertFrom0to1 (parameter->getValueForText (t));
            };
        }
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (3, 0).withTrimmedBottom (19);
        if (sliderLink)
            knob.setBounds (area.withSizeKeepingCentre (jmin (area.getWidth(), 100), jmin (area.getHeight(), 96)));
        else
        {
            auto box = area.withSizeKeepingCentre (jmin (area.getWidth(), 172), jmin (30, area.getHeight()));
            if (menuLink) menu.setBounds (box);
            else power.setBounds (box);
        }
    }

    void paint (Graphics& g) override
    {
        g.setColour (ink);
        g.setFont (face (14.f));
        g.drawFittedText (caption, 1, getHeight() - 19, getWidth()-2, 18, Justification::centred, 1);
    }
};
}

struct MakinaEditor::Canvas final : Component
{
    struct Panel { Rectangle<int> area; String title; };
    MakinaProcessor& proc;
    IberiaLook skin;
    doomsday::ui::StageLookAndFeel presetSkin { presetTheme() };
    doomsday::ui::PresetBar bar;
    std::map<String, std::unique_ptr<Field>> fields;
    std::vector<std::unique_ptr<TextButton>> tabs;
    std::vector<Panel> panels;
    int page = 0, voices = 0;
    float peak = 0;
    String status;

    explicit Canvas (MakinaProcessor& p) : proc (p), bar (p, false, false)
    {
        setLookAndFeel (&skin);
        setSize (W, H);
        bar.setLookAndFeel (&presetSkin);
        addAndMakeVisible (bar);
        bar.setBounds (278, 19, 628, 36);
        for (auto& info : mk::paramInfo)
        {
            auto f = std::make_unique<Field> (proc.apvts, info);
            addChildComponent (*f);
            fields.emplace (String (info.id), std::move (f));
        }

        for (auto label : { "MAIN", "OSCILLATORS", "PITCH / VOICE", "FILTER / ENV", "BOUNCE", "FX", "OUTPUT" })
        {
            auto b = std::make_unique<TextButton> (label);
            int i = (int) tabs.size();
            b->setColour (TextButton::textColourOffId, white);
            b->setColour (TextButton::textColourOnId, white);
            b->setBounds (9 + i * 166, 74, 164, 32);
            b->onClick = [this,i] { showPage (i); };
            addAndMakeVisible (*b);
            tabs.push_back (std::move (b));
        }
        showPage (0);
    }

    ~Canvas() override
    {
        fields.clear();
        bar.setLookAndFeel (nullptr);
        setLookAndFeel (nullptr);
    }

    float read (const String& id) const
    {
        return proc.apvts.getRawParameterValue (id)->load();
    }

    // One control per ID, moved between the overview and its detailed panel.
    void panel (int col, int row, int columns, int rows, String title,
                std::initializer_list<const char*> lines)
    {
        const int dx = 1164 / columns, dy = 612 / rows;
        Rectangle<int> area (12 + col*dx, 115 + row*dy, dx-8, dy-8);
        panels.push_back ({ area, title });
        auto body = area.withTrimmedTop (30).reduced (5, 2);
        int height = body.getHeight() / (int) lines.size();
        for (auto line : lines)
        {
            auto ids = StringArray::fromTokens (line, " ", "");
            auto strip = body.removeFromTop (height);
            int width = strip.getWidth() / ids.size();
            for (auto token : ids)
            {
                auto id = token.upToFirstOccurrenceOf (":", false, false);
                auto& field = *fields.at (id);
                field.caption = token.fromFirstOccurrenceOf (":", false, false).replaceCharacter ('_', ' ');
                field.setBounds (strip.removeFromLeft (width));
                field.setVisible (true);
            }
        }
    }

    void showPage (int next)
    {
        page = next;
        panels.clear();
        for (auto& f : fields) f.second->setVisible (false);
        for (int i = 0; i < (int) tabs.size(); ++i)
            tabs[(size_t) i]->setToggleState (page == i, dontSendNotification);
        switch (page)
        {
            case 0:
                panel (0, 0, 3, 3, "OSC A",
                       { "oa_on:Power oa_wave:Wave oa_oct:Octave",
                         "oa_level:Level oa_voices:Voices oa_detune:Detune oa_width:Width" });
                panel (1, 0, 3, 3, "THROW   /   PITCH",
                       { "thr_on:Power thr_sync:Sync",
                         "thr_start:Start thr_time:Time thr_curve:Curve thr_fall:Fall" });
                panel (2, 0, 3, 3, "BOUNCE",
                       { "bnc_on:Power bnc_mode:Mode bnc_grid:Grid",
                         "bnc_amt:Amount bnc_gap:Gap bnc_fade:Fade bnc_shape:Shape" });
                panel (0, 1, 3, 3, "OSC B",
                       { "ob_on:Power ob_wave:Wave ob_oct:Octave",
                         "ob_level:Level ob_voices:Voices ob_detune:Detune ob_width:Width" });
                panel (1, 1, 3, 3, "FILTER",
                       { "flt_type:Type hp_mode:Low_cut",
                         "flt_cut:Cutoff flt_res:Resonance flt_env:Env flt_drive:Drive" });
                panel (2, 1, 3, 3, "DRIVE   /   DENSITY",
                       { "drv_on:Power drv_type:Type",
                         "drv_amt:Drive drv_mix:Mix den_amt:Density mac_era:Era" });
                panel (0, 2, 3, 3, "VOICE",
                       { "play_mode:Mode chd_type:Chord sub_on:Sub",
                         "glide:Glide sub_level:Sub nse_level:Noise" });
                panel (1, 2, 3, 3, "AMP ENVELOPE",
                       { "ae_a:Attack ae_d:Decay ae_s:Sustain ae_r:Release" });
                panel (2, 2, 3, 3, "OUTPUT",
                       { "lim_on:Limiter quality:Quality",
                         "st_width:Width st_mono:Mono_below master:Master" });
                break;
            case 1:
                panel (0, 0, 2, 2, "OSC A   /   SOURCE",
                       { "oa_on:Power oa_wave:Wave oa_phmode:Phase_mode",
                         "oa_oct:Octave oa_semi:Semitone oa_fine:Fine oa_level:Level oa_phase:Phase" });
                panel (1, 0, 2, 2, "OSC B   /   SOURCE",
                       { "ob_on:Power ob_wave:Wave ob_phmode:Phase_mode",
                         "ob_oct:Octave ob_semi:Semitone ob_fine:Fine ob_level:Level ob_phase:Phase" });
                panel (0, 1, 2, 2, "OSC A   /   UNISON + SHAPE",
                       { "oa_voices:Voices oa_detune:Detune oa_side:Side_mix oa_spread:Spread",
                         "oa_width:Width oa_harm:Harmonic oa_pwm:PWM oa_pwmrate:PWM_rate" });
                panel (1, 1, 2, 2, "OSC B   /   UNISON + SHAPE",
                       { "ob_voices:Voices ob_detune:Detune ob_side:Side_mix ob_spread:Spread ob_link:Phase_lock",
                         "ob_width:Width ob_harm:Harmonic ob_pwm:PWM ob_pwmrate:PWM_rate" });
                break;
            case 2:
                panel (0, 0, 2, 2, "THROW   /   NOTE ON",
                       { "thr_on:Power thr_sync:Sync thr_trig:Trigger",
                         "thr_start:Start thr_time:Time thr_curve:Curve" });
                panel (1, 0, 2, 2, "FALL   /   NOTE OFF",
                       { "thr_fall:Fall thr_falltime:Fall_time ae_r:Amp_release" });
                panel (0, 1, 2, 2, "VIBRATO",
                       { "vib_depth:Depth vib_rate:Rate vib_delay:Delay" });
                panel (1, 1, 2, 2, "VOICE   /   GLIDE",
                       { "play_mode:Mode glide_mode:Glide_mode chd_type:Chord",
                         "poly:Polyphony glide:Glide bend:Bend transpose:Transpose tune:Tune drift:Drift" });
                break;
            case 3:
                panel (0, 0, 2, 2, "FILTER",
                       { "flt_type:Type flt_bass:Bass_keep",
                         "flt_cut:Cutoff flt_res:Resonance flt_drive:Drive flt_key:Key_track flt_env:Env" });
                panel (1, 0, 2, 2, "LOW CUT",
                       { "hp_mode:Mode",
                         "hp_cut:Fixed_cut hp_ratio:Key_ratio" });
                panel (0, 1, 2, 2, "AMP ENVELOPE",
                       { "ae_a:Attack ae_h:Hold ae_d:Decay ae_s:Sustain ae_r:Release",
                         "ae_curve:Curve ae_vel:Velocity" });
                panel (1, 1, 2, 2, "FILTER ENVELOPE",
                       { "fe_a:Attack fe_h:Hold fe_d:Decay fe_s:Sustain fe_r:Release",
                         "fe_curve:Curve" });
                break;
            case 4:
                panel (0, 0, 2, 2, "BOUNCE   /   KICK GRID",
                       { "bnc_on:Power bnc_mode:Mode bnc_grid:Grid",
                         "bnc_amt:Amount bnc_gap:Gap bnc_hold:Duck_hold" });
                panel (1, 0, 2, 2, "FADE   /   OCTAVE LAYER",
                       { "bnc_fade:Fade bnc_shape:Shape bnc_oct:Octave bnc_octlen:Length" });
                panel (0, 1, 2, 2, "SUB   /   NOISE",
                       { "sub_on:Power sub_wave:Wave sub_oct:Octave",
                         "sub_level:Sub_level nse_level:Noise_level" });
                panel (1, 1, 2, 2, "AMP ENVELOPE",
                       { "ae_a:Attack ae_h:Hold ae_d:Decay ae_s:Sustain ae_r:Release" });
                break;
            case 5:
                panel (0, 0, 3, 2, "DRIVE",
                       { "drv_on:Power drv_type:Type",
                         "drv_amt:Amount drv_tone:Tone drv_low:Clean_low drv_mix:Mix" });
                panel (1, 0, 3, 2, "EQ",
                       { "eq_on:Power",
                         "eq_low:Low eq_mid:Mid eq_midhz:Mid_freq eq_high:High" });
                panel (2, 0, 3, 2, "CHORUS",
                       { "cho_on:Power cho_mode:Mode",
                         "cho_rate:Rate cho_depth:Depth cho_mix:Mix" });
                panel (0, 1, 3, 2, "DELAY",
                       { "dly_on:Power dly_div:Time dly_pp:Ping_pong",
                         "dly_fb:Feedback dly_tone:Tone dly_mix:Mix" });
                panel (1, 1, 3, 2, "REVERB",
                       { "rvb_on:Power rvb_pre:Pre_delay rvb_size:Size",
                         "rvb_decay:Decay rvb_damp:Damp rvb_low:Low_cut rvb_mix:Mix" });
                panel (2, 1, 3, 2, "DENSITY   /   OUT",
                       { "den_amt:Density mac_era:Era master:Master" });
                break;
            case 6:
                panel (0, 0, 2, 2, "STEREO",
                       { "st_guard:Mono_guard",
                         "st_width:Width st_mono:Mono_below" });
                panel (1, 0, 2, 2, "MASTER",
                       { "lim_on:Safety_limiter quality:Quality",
                         "master:Master den_amt:Density mac_era:Era" });
                panel (0, 1, 2, 2, "TUNING",
                       { "transpose:Transpose tune:Tune drift:Drift bend:Bend_range" });
                panel (1, 1, 2, 2, "PLAY MODE",
                       { "play_mode:Mode chd_type:Chord glide_mode:Glide_mode",
                         "poly:Polyphony glide:Glide" });
                break;
        }
        refreshContext();
        repaint();
    }

    void refreshContext()
    {
        auto dim = [this] (const String& id, bool inactive)
        {
            auto& field = *fields.at (id);
            const float alpha = inactive ? .56f : 1.f;
            if (std::abs (field.getAlpha() - alpha) > .005f) field.setAlpha (alpha);
        };
        for (auto prefix : { "oa_", "ob_", "sub_", "thr_", "drv_", "bnc_", "eq_", "cho_", "dly_", "rvb_" })
        {
            const String key (prefix);
            const bool off = read (key + "on") < .5f;
            for (auto it = fields.lower_bound (key); it != fields.end() && it->first.startsWith (key); ++it)
            {
                auto suffix = it->first.substring (key.length());
                bool inactive = off && suffix != "on";
                if (key == "oa_" || key == "ob_")
                {
                    int wave = (int) read (key + "wave");
                    bool pulse = wave == 1 || wave == 2;
                    if (suffix == "width")
                    {
                        inactive |= ! pulse && wave != 5;
                        String label (wave == 5 ? "Balance" : "Width");
                        if (it->second->caption != label)
                        {
                            it->second->caption = label;
                            it->second->repaint();
                        }
                    }
                    if (suffix == "harm") inactive |= wave != 5;
                    if (suffix == "pwm" || suffix == "pwmrate") inactive |= ! pulse;
                    if (suffix == "pwmrate") inactive |= read (key + "pwm") == 0;
                    if (suffix == "phase") inactive |= read (key + "phmode") != 0;
                    if (suffix == "detune" || suffix == "spread" || suffix == "side")
                        inactive |= read (key + "voices") <= 1;
                }
                if (it->first == "bnc_hold") inactive |= read ("bnc_mode") == 0;
                if (it->first == "bnc_octlen") inactive |= read ("bnc_oct") == 0;
                if (it->first == "thr_time") inactive |= read ("thr_sync") != 0;
                if (it->first == "thr_falltime") inactive |= read ("thr_fall") == 0;
                dim (it->first, inactive);
            }
        }
        dim ("poly", read ("play_mode") != 0);
        dim ("hp_ratio", read ("hp_mode") != 2);
        dim ("hp_cut", read ("hp_mode") != 1);
        dim ("flt_drive", read ("flt_type") != 0);
        dim ("flt_bass", read ("flt_type") != 0);
        dim ("vib_rate", read ("vib_depth") == 0);
        dim ("vib_delay", read ("vib_depth") == 0);

        String message = "Drag vertically   /   Click value to type   /   Double-click dial to reset";
        if (read ("chd_type") == 7) message = "MEMORY is unavailable in this build.";
        else if (read ("thr_on") && read ("thr_fall") != 0 && read ("ae_r") < read ("thr_falltime"))
            message = "Release ends before Fall. Increase AMP Release to hear the full pitch change.";
        else if (read ("ob_on") && read ("ob_link") && read ("oa_fine") != read ("ob_fine"))
            message = "Phase lock: match Fine on A and B for full alignment.";
        else if (page == 4) message = "Gap = % of a quarter note. Duck Hold sets the time after the kick.";
        else if (page == 2 && read ("thr_sync")) message = "Throw follows the host tempo. Set Sync to OFF to use milliseconds.";
        if (message != status) { status = message; repaint (0, H-35, W, 35); }
    }

    void tick()
    {
        const float input = proc.outputPeak();
        const int active = proc.voicesPlaying();
        const float next = jmax (input, peak * .86f);
        if (next != peak || active != voices)
        {
            voices = active;
            peak = next < .0001f ? 0.f : next;
            repaint (920, 0, 256, 70);
        }
        bar.refresh();
        if (++ticks % 3 == 0) refreshContext();
    }
    unsigned ticks = 0;

    void paint (Graphics& g) override
    {
        g.fillAll (silver);
        g.setColour (ink);
        g.fillRect (0, 0, W, 68);
        g.fillRect (0, H-34, W, 34);
        g.setColour (red);
        g.fillRect (0, 0, 8, 68);
        for (int i = 0; i < 3; ++i)
        {
            Path slash;
            const float x = 20.f + 11.f * (float) i;
            slash.startNewSubPath (x, 45.f);
            slash.lineTo (x+8, 45.f);
            slash.lineTo (x+18, 16.f);
            slash.lineTo (x+10, 16.f);
            slash.closeSubPath();
            g.fillPath (slash);
        }
        g.setColour (white);
        g.setFont (face (32, Font::bold | Font::italic));
        g.drawText ("MAKINA", 66, 6, 200, 36, Justification::centredLeft);
        g.setFont (face (13));
        g.drawText ("DOOMSDAY    /    IBERIA 98", 66, 39, 203, 20, Justification::centredLeft);

        const float db = Decibels::gainToDecibels (peak, -60.f);
        g.setColour (Colour (0xff42454b));
        g.fillRect (932, 20, 230, 7);
        g.setColour (db >= -1 ? Colour (0xffff4f58) : white);
        g.fillRect (932, 20, roundToInt (230.f * jlimit (0.f, 1.f, (db + 60.f) / 60.f)), 7);
        g.drawText ("OUT   " + (db <= -60 ? String ("-inf") : String (db, 1)) + " dB", 932, 30, 132, 23, Justification::centredLeft);
        g.setColour (white);
        g.drawText ("VOICES   " + String (voices), 1060, 30, 102, 23, Justification::centredRight);

        int index = 0;
        for (const auto& p : panels)
        {
            auto r = p.area;
            g.setColour (paper);
            g.fillRect (r);
            auto head = r.removeFromTop (30);
            g.setColour (ink);
            g.fillRect (head);
            auto number = head.removeFromLeft (36);
            g.setColour (red);
            g.fillRect (number);
            g.setColour (white);
            g.setFont (face (14));
            g.drawText (String (++index).paddedLeft ('0', 2), number, Justification::centred);
            g.setFont (face (16, Font::bold | Font::italic));
            g.drawText (p.title, head.reduced (10, 0), Justification::centredLeft);
        }
        g.setColour (white);
        g.setFont (face (14));
        g.drawText (status, 15, H-34, 900, 34, Justification::centredLeft);
        g.drawText ("MAKINA    /    98", W-214, H-34, 188, 34, Justification::centredRight);
    }
};

MakinaEditor::MakinaEditor (MakinaProcessor& p)
    : AudioProcessorEditor (p), canvas (std::make_unique<Canvas> (p))
{
    addAndMakeVisible (*canvas);
    setResizable (true, true);
    getConstrainer()->setFixedAspectRatio ((double) W / H);
    setResizeLimits (W*3/5, H*3/5, W*2, H*2);
    setSize (W, H);
    startTimerHz (30);
}

MakinaEditor::~MakinaEditor() { stopTimer(); }
void MakinaEditor::paint (Graphics& g) { g.fillAll (silver); }
void MakinaEditor::resized() { doomsday::ui::scaleCanvas (*this, *canvas, W, H); }
void MakinaEditor::timerCallback() { canvas->tick(); }
