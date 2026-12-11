#include "AuraLookAndFeel.h"

using namespace juce;

AuraLookAndFeel::AuraLookAndFeel()
{
    setColour (Slider::textBoxTextColourId, AuraColours::text);
    setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    setColour (Slider::textBoxBackgroundColourId, Colours::transparentBlack);
    setColour (Label::textColourId, AuraColours::dim);
    setColour (TextButton::textColourOffId, AuraColours::dim);
    setColour (TextButton::textColourOnId, Colours::white);
    setColour (ComboBox::textColourId, AuraColours::text);
    setColour (ComboBox::arrowColourId, AuraColours::neonLight);
    setColour (PopupMenu::backgroundColourId, AuraColours::panel);
    setColour (PopupMenu::textColourId, AuraColours::text);
    setColour (PopupMenu::highlightedBackgroundColourId, AuraColours::neon.withAlpha (0.35f));
    setColour (PopupMenu::highlightedTextColourId, Colours::white);
}

void AuraLookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos,
                                        float startAngle, float endAngle, Slider& slider)
{
    const auto bounds = Rectangle<int> (x, y, w, h).toFloat();
    const float radius = jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f - 6.0f;
    const auto c = bounds.getCentre();
    const float angle = startAngle + pos * (endAngle - startAngle);
    const float alpha = slider.isEnabled() ? 1.0f : 0.35f;

    // track
    Path track;
    track.addCentredArc (c.x, c.y, radius, radius, 0.0f, startAngle, endAngle, true);
    g.setColour (AuraColours::track);
    g.strokePath (track, PathStrokeType (3.5f, PathStrokeType::curved, PathStrokeType::rounded));

    // value arc with neon glow
    Path value;
    value.addCentredArc (c.x, c.y, radius, radius, 0.0f, startAngle, angle, true);
    for (int i = 3; i >= 1; --i)
    {
        g.setColour (AuraColours::neon.withAlpha (0.10f * alpha));
        g.strokePath (value, PathStrokeType (3.5f + (float) i * 4.0f, PathStrokeType::curved, PathStrokeType::rounded));
    }
    g.setColour (AuraColours::neonLight.withAlpha (alpha));
    g.strokePath (value, PathStrokeType (3.5f, PathStrokeType::curved, PathStrokeType::rounded));

    // 3D knob body
    const float kr = radius * 0.72f;
    const auto knob = Rectangle<float> (kr * 2.0f, kr * 2.0f).withCentre (c);
    g.setColour (Colours::black.withAlpha (0.55f));
    g.fillEllipse (knob.translated (0.0f, 4.0f).expanded (1.0f));
    g.setGradientFill (ColourGradient (Colour (0xff3a3048), knob.getX(), knob.getY(),
                                       Colour (0xff0c0911), knob.getRight(), knob.getBottom(), false));
    g.fillEllipse (knob);
    g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.22f), c.x, knob.getY(),
                                       Colours::transparentBlack, c.x, knob.getBottom(), false));
    g.drawEllipse (knob.reduced (1.0f), 1.5f);
    const auto cap = knob.reduced (kr * 0.22f);
    g.setGradientFill (ColourGradient (Colour (0xff2a2235), cap.getX(), cap.getY(),
                                       Colour (0xff141019), cap.getRight(), cap.getBottom(), false));
    g.fillEllipse (cap);

    // pointer
    const auto p1 = c.getPointOnCircumference (kr * 0.35f, angle);
    const auto p2 = c.getPointOnCircumference (kr * 0.86f, angle);
    g.setColour (AuraColours::neon.withAlpha (0.35f * alpha));
    g.drawLine ({ p1, p2 }, 6.0f);
    g.setColour (AuraColours::neonLight.withAlpha (alpha));
    g.drawLine ({ p1, p2 }, 2.5f);
}

void AuraLookAndFeel::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool highlighted, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (2.0f);
    const bool on = b.getToggleState();

    g.setColour (Colours::black.withAlpha (0.5f));
    g.fillRoundedRectangle (r.translated (0.0f, 2.0f), 8.0f);

    if (on)
    {
        g.setColour (AuraColours::neon.withAlpha (0.25f));
        g.fillRoundedRectangle (r.expanded (2.0f), 10.0f);
        g.setGradientFill (ColourGradient (AuraColours::neonLight, r.getX(), r.getY(),
                                           AuraColours::neon.darker (0.4f), r.getX(), r.getBottom(), false));
    }
    else
    {
        g.setGradientFill (ColourGradient (AuraColours::panelLight.brighter (highlighted ? 0.15f : 0.0f), r.getX(), r.getY(),
                                           AuraColours::panel, r.getX(), r.getBottom(), false));
    }
    g.fillRoundedRectangle (down ? r.reduced (1.0f) : r, 8.0f);
    g.setColour (on ? AuraColours::neonLight : AuraColours::neon.withAlpha (highlighted ? 0.6f : 0.3f));
    g.drawRoundedRectangle (r, 8.0f, 1.2f);
}

Font AuraLookAndFeel::getTextButtonFont (TextButton&, int h)
{
    return Font (FontOptions (jmin (14.0f, (float) h * 0.42f), Font::bold));
}

void AuraLookAndFeel::drawComboBox (Graphics& g, int w, int h, bool, int, int, int, int, ComboBox& box)
{
    const auto r = Rectangle<float> (0.0f, 0.0f, (float) w, (float) h).reduced (1.0f);
    g.setGradientFill (ColourGradient (AuraColours::panelLight, 0.0f, 0.0f, AuraColours::panel, 0.0f, (float) h, false));
    g.fillRoundedRectangle (r, 7.0f);
    g.setColour (AuraColours::neon.withAlpha (box.hasKeyboardFocus (true) ? 0.9f : 0.45f));
    g.drawRoundedRectangle (r, 7.0f, 1.2f);

    Path arrow;
    const float ax = (float) w - 18.0f, ay = (float) h * 0.5f;
    arrow.addTriangle (ax - 5.0f, ay - 3.0f, ax + 5.0f, ay - 3.0f, ax, ay + 4.0f);
    g.setColour (AuraColours::neonLight);
    g.fillPath (arrow);
}

Font AuraLookAndFeel::getComboBoxFont (ComboBox& box)
{
    return Font (FontOptions (jmin (16.0f, (float) box.getHeight() * 0.5f), Font::bold));
}

Font AuraLookAndFeel::getLabelFont (Label& l)
{
    return Font (FontOptions (jmin (13.0f, (float) l.getHeight() * 0.8f), Font::bold));
}
