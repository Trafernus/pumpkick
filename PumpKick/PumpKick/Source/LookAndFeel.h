#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace djamp
{
inline const juce::Colour bg      { 0xff0c0e12 };
inline const juce::Colour panel   { 0xff151921 };
inline const juce::Colour border  { 0xff242a35 };
inline const juce::Colour textHi  { 0xffe8ebf1 };
inline const juce::Colour textLo  { 0xff7c8597 };
inline const juce::Colour accent  { 0xff22d3ee };
inline const juce::Colour accent2 { 0xffa78bfa };
inline const juce::Colour hot     { 0xfffb923c };

inline juce::Font font (float h, bool bold = false)
{
    juce::Font f { juce::FontOptions (h) };
    return bold ? f.boldened() : f;
}

class DjampLookAndFeel : public juce::LookAndFeel_V4
{
public:
    DjampLookAndFeel()
    {
        setColour (juce::ResizableWindow::backgroundColourId, bg);
        setColour (juce::Label::textColourId, textLo);
        setColour (juce::Slider::textBoxTextColourId, textHi);
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        setColour (juce::TextButton::textColourOnId, accent);
        setColour (juce::TextButton::textColourOffId, textLo);
        setColour (juce::ComboBox::textColourId, textHi);
        setColour (juce::ComboBox::arrowColourId, accent);
        setColour (juce::PopupMenu::backgroundColourId, panel);
        setColour (juce::PopupMenu::textColourId, textHi);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, accent.withAlpha (0.25f));
        setColour (juce::PopupMenu::highlightedTextColourId, textHi);
    }

    juce::Font getTextButtonFont (juce::TextButton&, int h) override { return font (juce::jmin (13.0f, (float) h * 0.45f), true); }
    juce::Font getComboBoxFont (juce::ComboBox& c) override { return font (juce::jmin (14.0f, (float) c.getHeight() * 0.5f)); }
    juce::Font getPopupMenuFont() override { return font (14.0f); }
    juce::Font getLabelFont (juce::Label& l) override
    {
        if (dynamic_cast<juce::Slider*> (l.getParentComponent()) != nullptr) return font (12.0f, true);
        return juce::LookAndFeel_V4::getLabelFont (l);
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool highlighted, bool down) override
    {
        auto r = b.getLocalBounds().toFloat().reduced (1.0f);
        const bool on = b.getToggleState();
        g.setColour (on ? accent.withAlpha (0.18f) : juce::Colour (0xff1b2029));
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (on ? accent : (highlighted || down ? juce::Colour (0xff3d4554) : border));
        g.drawRoundedRectangle (r, 6.0f, 1.3f);
    }

    void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox&) override
    {
        auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (1.0f);
        g.setColour (juce::Colour (0xff1b2029));
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (border);
        g.drawRoundedRectangle (r, 6.0f, 1.3f);
        juce::Path a;
        const float cx = (float) w - 16.0f, cy = (float) h * 0.5f;
        a.addTriangle (cx - 4.5f, cy - 2.5f, cx + 4.5f, cy - 2.5f, cx, cy + 3.0f);
        g.setColour (accent);
        g.fillPath (a);
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                           float a0, float a1, juce::Slider& s) override
    {
        auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (4.0f);
        const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f;
        const auto c = b.getCentre();
        const float al = s.isEnabled() ? 1.0f : 0.3f;
        const float ar = r - 3.0f;

        juce::Path track;
        track.addCentredArc (c.x, c.y, ar, ar, 0.0f, a0, a1, true);
        g.setColour (juce::Colour (0xff262c37).withAlpha (al));
        g.strokePath (track, juce::PathStrokeType (4.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        const float ang = a0 + pos * (a1 - a0);
        const float from = s.getMinimum() < 0.0 ? a0 + 0.5f * (a1 - a0) : a0;
        juce::Path val;
        val.addCentredArc (c.x, c.y, ar, ar, 0.0f, juce::jmin (from, ang), juce::jmax (from, ang), true);
        g.setColour (accent.withAlpha (0.2f * al));
        g.strokePath (val, juce::PathStrokeType (9.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (accent.withAlpha (al));
        g.strokePath (val, juce::PathStrokeType (4.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        const float kr = r - 11.0f;
        auto kb = juce::Rectangle<float> (kr * 2.0f, kr * 2.0f).withCentre (c);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff434a58).withAlpha (al), kb.getX(), kb.getY(),
                                                 juce::Colour (0xff191c23).withAlpha (al), kb.getX(), kb.getBottom(), false));
        g.fillEllipse (kb);
        g.setColour (juce::Colour (0xff0b0d11).withAlpha (al));
        g.drawEllipse (kb, 1.5f);

        juce::Path p;
        p.addRoundedRectangle (-1.8f, -kr + 3.0f, 3.6f, kr * 0.4f, 1.8f);
        g.setColour (accent.withAlpha (al));
        g.fillPath (p, juce::AffineTransform::rotation (ang).translated (c.x, c.y));
    }
};
} // namespace djamp
