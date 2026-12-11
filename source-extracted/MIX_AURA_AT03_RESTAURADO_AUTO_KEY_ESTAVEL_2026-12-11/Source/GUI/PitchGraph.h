#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <cmath>
#include "AuraLookAndFeel.h"
#include "../Parameters.h"

/** Scrolling pitch view: original sung pitch (white) vs corrected pitch (neon) on a note grid. */
class PitchGraph : public juce::Component
{
public:
    void push (bool voiced, float inMidi, float outMidi, int maskBits)
    {
        idx = (idx + 1) % N;
        in[(size_t) idx] = voiced ? inMidi : NAN;
        out[(size_t) idx] = voiced ? outMidi : NAN;
        mask = maskBits;
        if (voiced) centre += (outMidi - centre) * 0.08f;
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        using namespace juce;
        auto b = getLocalBounds().toFloat();
        g.setColour (AuraColours::panel.withAlpha (0.9f));
        g.fillRoundedRectangle (b, 12.0f);
        g.setColour (AuraColours::neon.withAlpha (0.2f));
        g.drawRoundedRectangle (b.reduced (0.5f), 12.0f, 1.0f);

        auto plot = b.reduced (8.0f).withTrimmedLeft (34.0f);
        const float span = 7.0f, lo = std::round (centre) - span, hi = std::round (centre) + span;
        auto yOf = [&] (float m) { return jmap (m, lo, hi, plot.getBottom(), plot.getY()); };
        const float rowH = plot.getHeight() / (hi - lo);

        g.setFont (Font (FontOptions (10.0f, Font::bold)));
        for (int m = (int) lo; m <= (int) hi; ++m)
        {
            const int pc = (m % 12 + 12) % 12;
            const bool inScale = (mask >> pc) & 1;
            const float y = yOf ((float) m);
            if (inScale)
            {
                g.setColour (AuraColours::neon.withAlpha (0.07f));
                g.fillRect (plot.getX(), y - rowH * 0.5f, plot.getWidth(), rowH);
            }
            g.setColour (AuraColours::track.withAlpha (inScale ? 0.9f : 0.4f));
            g.drawHorizontalLine ((int) y, plot.getX(), plot.getRight());
            g.setColour (inScale ? AuraColours::text.withAlpha (0.8f) : AuraColours::dim.withAlpha (0.5f));
            g.drawText (noteNames()[pc] + String (m / 12 - 1), Rectangle<float> (b.getX() + 6.0f, y - 7.0f, 32.0f, 14.0f), Justification::centredLeft);
        }

        auto drawLine = [&] (const std::array<float, N>& v, Colour c, float w)
        {
            Path p; bool pen = false;
            for (int i = 0; i < N; ++i)
            {
                const float m = v[(size_t) ((idx + 1 + i) % N)];
                const float x = plot.getX() + plot.getWidth() * (float) i / (float) (N - 1);
                if (std::isnan (m) || m < lo - 1 || m > hi + 1) { pen = false; continue; }
                if (! pen) p.startNewSubPath (x, yOf (m)); else p.lineTo (x, yOf (m));
                pen = true;
            }
            g.setColour (c);
            g.strokePath (p, PathStrokeType (w, PathStrokeType::curved, PathStrokeType::rounded));
        };
        g.saveState();
        g.reduceClipRegion (plot.toNearestInt());
        drawLine (in, AuraColours::text.withAlpha (0.55f), 1.5f);
        drawLine (out, AuraColours::neon.withAlpha (0.35f), 6.0f);
        drawLine (out, AuraColours::neonLight, 2.2f);
        g.restoreState();

        g.setColour (AuraColours::dim);
        g.drawText ("ORIGINAL", plot.removeFromTop (14.0f).removeFromRight (150.0f), Justification::centredLeft);
        g.setColour (AuraColours::neonLight);
        g.drawText ("CORRIGIDO", Rectangle<float> (plot.getRight() - 80.0f, plot.getY() - 14.0f, 80.0f, 14.0f), Justification::centredRight);
    }

private:
    static constexpr int N = 180; // ~6 s at 30 fps
    std::array<float, N> in {}, out {};
    int idx = 0, mask = 0xFFF;
    float centre = 60.0f;
};
