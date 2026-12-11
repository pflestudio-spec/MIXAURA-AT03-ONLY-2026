#include "ScaleQuantizer.h"
#include <cmath>

namespace aura
{
namespace
{
// Fixed-size read-only data: no std::vector initialization or heap allocation
// can occur when buildMask() is reached from the audio callback.
constexpr int unused = -1;
constexpr int intervals[14][12] = {
    { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 },
    { 0, 2, 4, 5, 7, 9, 11, unused, unused, unused, unused, unused },
    { 0, 2, 3, 5, 7, 8, 10, unused, unused, unused, unused, unused },
    { 0, 2, 3, 5, 7, 8, 11, unused, unused, unused, unused, unused },
    { 0, 2, 3, 5, 7, 9, 11, unused, unused, unused, unused, unused },
    { 0, 2, 3, 5, 7, 9, 10, unused, unused, unused, unused, unused },
    { 0, 1, 3, 5, 7, 8, 10, unused, unused, unused, unused, unused },
    { 0, 2, 4, 6, 7, 9, 11, unused, unused, unused, unused, unused },
    { 0, 2, 4, 5, 7, 9, 10, unused, unused, unused, unused, unused },
    { 0, 1, 3, 5, 6, 8, 10, unused, unused, unused, unused, unused },
    { 0, 2, 4, 7, 9, unused, unused, unused, unused, unused, unused, unused },
    { 0, 3, 5, 7, 10, unused, unused, unused, unused, unused, unused, unused },
    { 0, 3, 5, 6, 7, 10, unused, unused, unused, unused, unused, unused },
    { 0, 2, 4, 6, 8, 10, unused, unused, unused, unused, unused, unused }
};
}

std::array<bool, 12> ScaleQuantizer::buildMask (int key, int scale, const std::array<bool, 12>& manualNotes)
{
    std::array<bool, 12> m {};

    if (scale == Manual)
    {
        m = manualNotes;
    }
    else
    {
        const int s = (scale >= 0 && scale < Manual) ? scale : 0;
        for (int iv : intervals[s])
            if (iv >= 0)
                m[(size_t) (((key + iv) % 12 + 12) % 12)] = true;
    }

    bool any = false;
    for (bool b : m) any = any || b;
    if (! any) m.fill (true); // never leave the corrector without targets
    return m;
}

void ScaleQuantizer::setMask (const std::array<bool, 12>& m) noexcept { mask = m; }

bool ScaleQuantizer::isAllowed (int midiNote) const noexcept
{
    return mask[(size_t) ((midiNote % 12 + 12) % 12)];
}

int ScaleQuantizer::nearest (float midi) const noexcept
{
    const int centre = (int) std::lround (midi);
    int best = -1;
    float bestDist = 1.0e9f;
    for (int c = centre - 6; c <= centre + 6; ++c)
    {
        if (! isAllowed (c)) continue;
        const float d = std::abs (midi - (float) c);
        if (d < bestDist) { bestDist = d; best = c; }
    }
    return best;
}
} // namespace aura
