#pragma once
// =====================================================================
//  4GE v1.0 - the look of the owner's mockup C2 (FourGE/Design/v1/4GE_v1_C2_split.png, owner 2026-12-20 "git"):
//  flat dark panels, Michroma for titles / names, Barlow Semi Condensed for values, ONE accent (red) for selection,
//  colour = data only (lane colours on waveforms, arcs, blocks). GUI only.
// =====================================================================
#include <juce_gui_basics/juce_gui_basics.h>
#include "BinaryData.h"

namespace g4::ui
{
    namespace C
    {
        inline const juce::Colour ground { 0xff0e0f11 }, header { 0xff131417 }, panel { 0xff16171a }, line { 0xff212328 }, rowLine { 0xff1c1e22 },
            control { 0xff1e2024 }, controlEdge { 0xff2a2d33 }, cap { 0xff202226 }, capEdge { 0xff2c2f35 }, track { 0xff26292e }, graph { 0xff0f1012 },
            meter { 0xff0b0c0e }, sel { 0xff1b1c20 }, text { 0xffe6e8eb }, text2 { 0xffc9cdd2 }, text3 { 0xffa9aeb5 }, dim { 0xff8b9098 },
            mute { 0xff7e838b }, faint { 0xff5e636b }, ghost { 0xff4e535b }, red { 0xffe33135 }, amber { 0xffe6a23c }, lfo { 0xff3d9bff }, macro { 0xffe6a23c };   // (lfo = the blue LFO tag, owner spec; macro = the amber MACRO tag)
    }

    // lane colours: the owner's part colours first, then more for lanes 6..32
    inline juce::Colour palette (int i)
    {
        static const uint32_t p[] { 0xffe33135, 0xffe6a23c, 0xff9b70d5, 0xff36a9d6, 0xffe65b9a, 0xffa0a5ad, 0xfff0605f, 0xffb48fe8,
                                    0xff4fc3a1, 0xffd4c24a, 0xff6f8fe8, 0xffe08a5b };
        return juce::Colour (p[(size_t) (i % 12)]);
    }

    struct Fonts
    {
        juce::Typeface::Ptr mi, bm, bs, bb;
        static const Fonts& get()
        {
            static Fonts f {
                juce::Typeface::createSystemTypefaceFor (BinaryData::MichromaRegular_ttf, BinaryData::MichromaRegular_ttfSize),
                juce::Typeface::createSystemTypefaceFor (BinaryData::BarlowSemiCondensedMedium_ttf, BinaryData::BarlowSemiCondensedMedium_ttfSize),
                juce::Typeface::createSystemTypefaceFor (BinaryData::BarlowSemiCondensedSemiBold_ttf, BinaryData::BarlowSemiCondensedSemiBold_ttfSize),
                juce::Typeface::createSystemTypefaceFor (BinaryData::BarlowSemiCondensedBold_ttf, BinaryData::BarlowSemiCondensedBold_ttfSize) };
            return f;
        }
    };
    // sizes = the mockup's CSS pixels (em size)
    inline juce::Font mi (float px) { return juce::Font (juce::FontOptions (Fonts::get().mi).withPointHeight (px)); }
    inline juce::Font ba (float px, int weight = 1)
    {
        const auto& f = Fonts::get();
        return juce::Font (juce::FontOptions (weight <= 0 ? f.bm : weight == 1 ? f.bs : f.bb).withPointHeight (px));
    }

    inline void panel (juce::Graphics& g, juce::Rectangle<float> r)
    {
        g.setColour (C::panel); g.fillRoundedRectangle (r, 8.f);
        g.setColour (C::line);  g.drawRoundedRectangle (r.reduced (0.5f), 8.f, 1.f);
    }
    inline void title (juce::Graphics& g, const juce::String& t, juce::Rectangle<int> r, const juce::String& right = {})
    {
        g.setFont (mi (9.5f)); g.setColour (C::mute); g.drawText (t, r, juce::Justification::centredLeft, false);
        if (right.isNotEmpty()) { g.setFont (ba (11.f)); g.setColour (C::faint); g.drawText (right, r, juce::Justification::centredRight, false); }
    }

    // THE knob (one drawing everywhere): track arc, value arc in the data colour, dark cap, light pointer
    inline void drawKnob (juce::Graphics& g, juce::Rectangle<float> b, float v01, juce::Colour col, bool enabled = true, bool bipolar = false)
    {
        using namespace juce;
        const float r = b.getWidth() * 0.5f - 3.f;
        const auto c = b.getCentre();
        const float a0 = -0.75f * MathConstants<float>::pi, a1 = 0.75f * MathConstants<float>::pi;
        const float av = a0 + (a1 - a0) * jlimit (0.f, 1.f, v01);
        Path tr; tr.addCentredArc (c.x, c.y, r, r, 0.f, a0, a1, true);
        g.setColour (C::track); g.strokePath (tr, PathStrokeType (3.f, PathStrokeType::curved, PathStrokeType::rounded));
        const float from = bipolar ? 0.f : a0;
        if (std::abs (av - from) > 0.01f)
        {
            Path v; v.addCentredArc (c.x, c.y, r, r, 0.f, std::min (from, av), std::max (from, av), true);
            g.setColour (enabled ? col : col.withSaturation (0.f).withMultipliedAlpha (0.35f));
            g.strokePath (v, PathStrokeType (3.f, PathStrokeType::curved, PathStrokeType::rounded));
        }
        g.setColour (C::cap); g.fillEllipse (Rectangle<float> (2.f * (r - 6.f), 2.f * (r - 6.f)).withCentre (c));
        g.setColour (C::capEdge); g.drawEllipse (Rectangle<float> (2.f * (r - 6.f), 2.f * (r - 6.f)).withCentre (c), 1.f);
        const auto p0 = c.getPointOnCircumference (r - 15.f, av), p1 = c.getPointOnCircumference (r - 9.f, av);
        g.setColour (enabled ? C::text : C::faint); g.drawLine ({ p0, p1 }, 2.f);
    }

    // the popup menus / tooltips in the same look
    class Look : public juce::LookAndFeel_V4
    {
    public:
        Look()
        {
            setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff1a1b1f));
            setColour (juce::PopupMenu::textColourId, C::text2);
            setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colour (0xff2a2d33));
            setColour (juce::PopupMenu::highlightedTextColourId, C::text);
            setColour (juce::TextEditor::backgroundColourId, C::ground);
            setColour (juce::TextEditor::textColourId, C::text);
            setColour (juce::TextEditor::outlineColourId, C::red);
            setColour (juce::TextEditor::focusedOutlineColourId, C::red);
            setColour (juce::CaretComponent::caretColourId, C::text);
            setColour (juce::TextEditor::highlightColourId, C::red.withAlpha (0.4f));
        }
        juce::Font getPopupMenuFont() override { return ba (14.f, 1); }
        void drawPopupMenuBackground (juce::Graphics& g, int w, int h) override
        {
            g.fillAll (findColour (juce::PopupMenu::backgroundColourId));
            g.setColour (C::controlEdge); g.drawRect (0, 0, w, h);
        }
    };
}
