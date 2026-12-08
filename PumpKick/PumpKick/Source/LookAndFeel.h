#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace djamp
{
inline const juce::Colour bg      { 0xff161616 };
inline const juce::Colour panel   { 0xff1e1e1e };
inline const juce::Colour border  { 0xff2d2d2d };
inline const juce::Colour textHi  { 0xfff0f0f0 };
inline const juce::Colour textLo  { 0xff8c8c8c };
inline const juce::Colour accent  { 0xffffd23f };
inline const juce::Colour btn     { 0xff2a2a2a };

// ---- Typography: picks the best installed commercial-looking face, with fallbacks ----
inline juce::String pickFace (std::initializer_list<const char*> names)
{
    const auto all = juce::Font::findAllTypefaceNames();
    for (auto* n : names)
        if (all.contains (n)) return n;
    return {};
}
inline const juce::String& bodyFace() { static const juce::String f = pickFace ({ "Segoe UI Variable Text", "Segoe UI", "Helvetica Neue", "Arial" }); return f; }
inline const juce::String& headFace() { static const juce::String f = pickFace ({ "Bahnschrift", "Segoe UI Black", "Segoe UI", "Helvetica Neue", "Arial" }); return f; }

inline juce::Font font (float h, bool bold = false, bool head = false)
{
    const auto& face = head ? headFace() : bodyFace();
    if (face.isEmpty())
    {
        juce::Font f { juce::FontOptions (h) };
        return bold ? f.boldened() : f;
    }
    return juce::Font (juce::FontOptions (face, h, bold ? juce::Font::bold : juce::Font::plain));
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
        setColour (juce::TextButton::textColourOnId, juce::Colour (0xff121212));
        setColour (juce::TextButton::textColourOffId, textLo);
        setColour (juce::ComboBox::textColourId, textHi);
        setColour (juce::PopupMenu::backgroundColourId, panel);
        setColour (juce::PopupMenu::textColourId, textHi);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, accent);
        setColour (juce::PopupMenu::highlightedTextColourId, juce::Colour (0xff121212));
    }

    juce::Font getTextButtonFont (juce::TextButton&, int h) override { return font (juce::jmin (13.0f, (float) h * 0.48f), true, true); }
    juce::Font getComboBoxFont (juce::ComboBox& c) override { return font (juce::jmin (14.0f, (float) c.getHeight() * 0.5f), true); }
    juce::Font getPopupMenuFont() override { return font (14.0f); }
    juce::Font getLabelFont (juce::Label& l) override
    {
        if (auto* s = dynamic_cast<juce::Slider*> (l.getParentComponent()))
            return font (s->getHeight() > 140 ? 20.0f : 12.0f, true, true);
        return juce::LookAndFeel_V4::getLabelFont (l);
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool highlighted, bool down) override
    {
        auto r = b.getLocalBounds().toFloat().reduced (1.0f);
        if ((bool) b.getProperties().getWithDefault ("pill", false))
        {
            if (b.getToggleState())
            {
                g.setColour (accent);
                g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
            }
            else if (highlighted || down)
            {
                g.setColour (juce::Colours::white.withAlpha (0.08f));
                g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
            }
        }
        else
        {
            g.setColour (down ? juce::Colour (0xff3c3c3c) : highlighted ? juce::Colour (0xff353535) : btn);
            g.fillRoundedRectangle (r, 6.0f);
        }
    }

    void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox&) override
    {
        auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (1.0f);
        g.setColour (btn);
        g.fillRoundedRectangle (r, 6.0f);
        juce::Path a;
        const float cx = (float) w - 14.0f, cy = (float) h * 0.5f;
        a.addTriangle (cx - 4.0f, cy - 2.0f, cx + 4.0f, cy - 2.0f, cx, cy + 3.0f);
        g.setColour (accent);
        g.fillPath (a);
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                           float a0, float a1, juce::Slider& s) override
    {
        auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (3.0f);
        const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f;
        const auto c = b.getCentre();
        const float al = s.isEnabled() ? 1.0f : 0.3f;
        const float th = juce::jmax (3.5f, r * 0.085f);
        const float ar = r - th * 0.5f - 1.0f;

        juce::Path track;
        track.addCentredArc (c.x, c.y, ar, ar, 0.0f, a0, a1, true);
        g.setColour (juce::Colour (0xff2c2c2c).withAlpha (al));
        g.strokePath (track, juce::PathStrokeType (th, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        const float ang = a0 + pos * (a1 - a0);
        const float from = s.getMinimum() < 0.0 ? a0 + 0.5f * (a1 - a0) : a0;
        juce::Path val;
        val.addCentredArc (c.x, c.y, ar, ar, 0.0f, juce::jmin (from, ang), juce::jmax (from, ang), true);
        g.setColour (accent.withAlpha (al));
        g.strokePath (val, juce::PathStrokeType (th, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        const float kr = ar - th * 1.3f;
        g.setColour (juce::Colour (0xff2b2b2b).withAlpha (al));
        g.fillEllipse (c.x - kr, c.y - kr, kr * 2.0f, kr * 2.0f);
        g.setColour (juce::Colour (0xff383838).withAlpha (al));
        g.drawEllipse (c.x - kr, c.y - kr, kr * 2.0f, kr * 2.0f, 1.2f);
        const float ir = kr * 0.58f;
        g.setColour (juce::Colour (0xff1c1c1c).withAlpha (al));
        g.fillEllipse (c.x - ir, c.y - ir, ir * 2.0f, ir * 2.0f);

        const float d = kr * 0.8f, dr = juce::jmax (2.2f, kr * 0.07f);
        g.setColour (accent.withAlpha (al));
        g.fillEllipse (c.x + d * std::sin (ang) - dr, c.y - d * std::cos (ang) - dr, dr * 2.0f, dr * 2.0f);
    }

    void drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float,
                           juce::Slider::SliderStyle, juce::Slider& s) override
    {
        const float al = s.isEnabled() ? 1.0f : 0.3f;
        const float cy = (float) y + (float) h * 0.5f, fx = (float) x, fw = (float) w;
        g.setColour (juce::Colour (0xff2c2c2c).withAlpha (al));
        g.fillRoundedRectangle (fx, cy - 3.0f, fw, 6.0f, 3.0f);
        g.setColour (accent.withAlpha (al));
        g.fillRoundedRectangle (fx, cy - 3.0f, juce::jmax (0.0f, pos - fx), 6.0f, 3.0f);
        g.setColour (juce::Colour (0xff2b2b2b));
        g.fillEllipse (pos - 9.0f, cy - 9.0f, 18.0f, 18.0f);
        g.setColour (juce::Colour (0xffd8d8d8).withAlpha (al));
        g.drawEllipse (pos - 9.0f, cy - 9.0f, 18.0f, 18.0f, 2.0f);
    }
};
} // namespace djamp
