#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace AuraColours
{
inline const juce::Colour background { 0xff0a0810 };
inline const juce::Colour panel      { 0xff15111d };
inline const juce::Colour panelLight { 0xff221b2e };
inline const juce::Colour neon       { 0xffb44dff };
inline const juce::Colour neonLight  { 0xffdc9bff };
inline const juce::Colour text       { 0xffece4f7 };
inline const juce::Colour dim        { 0xff7d7190 };
inline const juce::Colour track      { 0xff2b2338 };
} // namespace AuraColours

class AuraLookAndFeel : public juce::LookAndFeel_V4
{
public:
    AuraLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&,
                               bool highlighted, bool down) override;
    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int, int, int, int, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Font getLabelFont (juce::Label&) override;
};
