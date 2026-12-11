#pragma once
#include <array>

namespace aura
{
/** Maps a detected (fractional) MIDI pitch to the nearest note allowed by key/scale or the manual note set. */
class ScaleQuantizer
{
public:
    enum Scale { Chromatic = 0, Major, Minor, HarmonicMinor, MelodicMinor, Dorian, Phrygian, Lydian, Mixolydian, Locrian,
                 MajorPentatonic, MinorPentatonic, Blues, WholeTone, Manual, NumScales };

    static std::array<bool, 12> buildMask (int key, int scale, const std::array<bool, 12>& manualNotes);

    void setMask (const std::array<bool, 12>& m) noexcept;
    const std::array<bool, 12>& getMask() const noexcept { return mask; }

    bool isAllowed (int midiNote) const noexcept;
    int nearest (float midi) const noexcept; // -1 if no note allowed

private:
    std::array<bool, 12> mask { { true, true, true, true, true, true, true, true, true, true, true, true } };
};
} // namespace aura
