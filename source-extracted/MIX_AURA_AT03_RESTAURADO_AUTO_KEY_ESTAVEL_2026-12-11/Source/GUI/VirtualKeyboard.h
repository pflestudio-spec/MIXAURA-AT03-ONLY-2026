#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>

/**
    Multi-octave keyboard (C1..B6). Notes in the scale are lit purple; the sung (detected) key shows white,
    the corrected target key shows bright purple with a ring, MIDI-held notes show a dot.
    Clicking any key toggles that note in every octave (octaves grouped).
*/
class VirtualKeyboard : public juce::Component
{
public:
    std::function<void (int pitchClass)> onNoteClicked;

    void setState (int detectedMidi, int targetMidi, int maskBits, int midiBits = 0);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;

    static constexpr int firstMidi = 24, numOctaves = 6; // C1 .. B6

private:
    static bool isBlack (int pc);
    juce::Rectangle<float> keyRect (int midi) const;
    void drawKey (juce::Graphics&, int midi) const;

    int detected = -1, target = -1, mask = 0xFFF, midiMask = 0;
};
