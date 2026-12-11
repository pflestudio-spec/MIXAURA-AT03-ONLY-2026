#include "VirtualKeyboard.h"
#include "AuraLookAndFeel.h"
#include "../Parameters.h"

using namespace juce;

namespace
{
const int whiteIndex[12] = { 0, -1, 1, -1, 2, 3, -1, 4, -1, 5, -1, 6 };
}

bool VirtualKeyboard::isBlack (int pc) { return whiteIndex[pc] < 0; }

void VirtualKeyboard::setState (int d, int t, int m, int mm)
{
    if (d == detected && t == target && m == mask && mm == midiMask) return;
    detected = d; target = t; mask = m; midiMask = mm;
    repaint();
}

Rectangle<float> VirtualKeyboard::keyRect (int midi) const
{
    auto b = getLocalBounds().toFloat().reduced (2.0f);
    b.removeFromBottom (16.0f); // octave labels
    const float ww = b.getWidth() / (7.0f * numOctaves);
    const int rel = midi - firstMidi, oct = rel / 12, pc = rel % 12;
    if (! isBlack (pc))
        return { b.getX() + ww * (float) (oct * 7 + whiteIndex[pc]) + 0.5f, b.getY(), ww - 1.0f, b.getHeight() };
    const float bw = ww * 0.6f;
    const float x = b.getX() + ww * (float) (oct * 7 + whiteIndex[pc - 1] + 1) - bw * 0.5f;
    return { x, b.getY(), bw, b.getHeight() * 0.6f };
}

void VirtualKeyboard::drawKey (Graphics& g, int midi) const
{
    auto r = keyRect (midi);
    const int pc = midi % 12;
    const bool black = isBlack (pc);
    const bool inScale = (mask >> pc) & 1;

    Colour top = black ? Colour (0xff221c2b) : Colour (0xffe7e2ef);
    Colour bottom = black ? Colour (0xff09080c) : Colour (0xffbdb5cb);
    if (inScale)
    {
        top = top.interpolatedWith (AuraColours::neon, black ? 0.45f : 0.35f);
        bottom = bottom.interpolatedWith (AuraColours::neon, black ? 0.35f : 0.5f);
    }
    if (midi == target) { top = AuraColours::neonLight; bottom = AuraColours::neon; }
    if (midi == detected && midi != target) { top = Colours::white; bottom = Colour (0xffd9d9e6); }

    g.setGradientFill (ColourGradient (top, r.getX(), r.getY(), bottom, r.getX(), r.getBottom(), false));
    g.fillRoundedRectangle (r, 2.5f);
    g.setColour (Colours::black.withAlpha (0.5f));
    g.drawRoundedRectangle (r, 2.5f, 0.8f);

    if (midi == target)
    {
        g.setColour (AuraColours::neon.withAlpha (0.5f));
        g.drawRoundedRectangle (r.expanded (1.5f), 3.0f, 2.0f);
    }
    if ((midiMask >> pc) & 1)
    {
        g.setColour (Colour (0xff40e0a0));
        g.fillEllipse (Rectangle<float> (5.0f, 5.0f).withCentre ({ r.getCentreX(), r.getBottom() - 8.0f }));
    }
}

void VirtualKeyboard::paint (Graphics& g)
{
    const int last = firstMidi + numOctaves * 12;
    for (int m = firstMidi; m < last; ++m) if (! isBlack (m % 12)) drawKey (g, m);
    for (int m = firstMidi; m < last; ++m) if (isBlack (m % 12)) drawKey (g, m);

    g.setColour (AuraColours::dim);
    g.setFont (Font (FontOptions (11.0f, Font::bold)));
    for (int o = 0; o < numOctaves; ++o)
    {
        const auto r = keyRect (firstMidi + o * 12);
        g.drawText ("C" + String (o + 1), Rectangle<float> (r.getX(), r.getBottom() + 1.0f, 30.0f, 14.0f), Justification::centredLeft);
    }
}

void VirtualKeyboard::mouseDown (const MouseEvent& e)
{
    const auto p = e.position;
    const int last = firstMidi + numOctaves * 12;
    for (int m = firstMidi; m < last; ++m)
        if (isBlack (m % 12) && keyRect (m).contains (p)) { if (onNoteClicked) onNoteClicked (m % 12); return; }
    for (int m = firstMidi; m < last; ++m)
        if (! isBlack (m % 12) && keyRect (m).contains (p)) { if (onNoteClicked) onNoteClicked (m % 12); return; }
}
