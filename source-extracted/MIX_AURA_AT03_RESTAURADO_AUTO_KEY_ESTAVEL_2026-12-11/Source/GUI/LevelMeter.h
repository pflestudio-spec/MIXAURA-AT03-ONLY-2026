#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "AuraLookAndFeel.h"

/** Lightweight vertical peak meter with smooth fall-off. */
class LevelMeter : public juce::Component
{
public:
    explicit LevelMeter (juce::String name) : title (std::move (name)) {}

    void setPeak (float linearPeak)
    {
        const float db = juce::Decibels::gainToDecibels (linearPeak, -60.0f);
        const float target = juce::jmap (db, -60.0f, 0.0f, 0.0f, 1.0f);
        level = target > level ? target : level - 0.025f; // fast attack, gentle release
        level = juce::jlimit (0.0f, 1.0f, level);
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();
        auto label = b.removeFromBottom (18.0f);
        auto bar = b.withSizeKeepingCentre (juce::jmin (14.0f, b.getWidth()), b.getHeight()).reduced (0.0f, 2.0f);

        g.setColour (AuraColours::track);
        g.fillRoundedRectangle (bar, 5.0f);
        auto fill = bar.withTop (bar.getBottom() - bar.getHeight() * level);
        g.setGradientFill (juce::ColourGradient (AuraColours::neonLight, bar.getX(), bar.getY(),
                                                 AuraColours::neon.darker (0.5f), bar.getX(), bar.getBottom(), false));
        g.fillRoundedRectangle (fill, 5.0f);

        g.setColour (AuraColours::dim);
        g.setFont (juce::Font (juce::FontOptions (11.0f, juce::Font::bold)));
        g.drawText (title, label, juce::Justification::centred);
    }

private:
    juce::String title;
    float level = 0.0f;
};
