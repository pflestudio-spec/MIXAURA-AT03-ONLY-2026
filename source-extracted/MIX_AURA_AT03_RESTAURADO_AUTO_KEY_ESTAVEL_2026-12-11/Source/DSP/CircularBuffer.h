#pragma once
#include <vector>
#include <cstdint>
#include <cmath>
#include <algorithm>

namespace aura
{
constexpr double kPi = 3.14159265358979323846;

/** Power-of-two ring buffer addressed by an absolute (ever-increasing) sample index. */
class CircularBuffer
{
public:
    void setSize (int minimumSize)
    {
        size_t s = 1;
        while (s < (size_t) minimumSize) s <<= 1;
        data.assign (s, 0.0f);
        mask = (int64_t) s - 1;
    }

    void clear() noexcept { std::fill (data.begin(), data.end(), 0.0f); }

    float read (int64_t pos) const noexcept           { return data[(size_t) (pos & mask)]; }
    void  write (int64_t pos, float v) noexcept       { data[(size_t) (pos & mask)] = v; }
    void  add (int64_t pos, float v) noexcept         { data[(size_t) (pos & mask)] += v; }

    // Four-point Catmull-Rom interpolation for PSOLA grain reads.
    // Compared with linear interpolation this preserves more upper-mid/high
    // frequency detail during fractional-delay reads, while remaining allocation-
    // free and deterministic on the audio thread.
    float readInterpolated (double pos) const noexcept
    {
        const double fl = std::floor (pos);
        const auto i = (int64_t) fl;
        const float t = (float) (pos - fl);
        const float ym1 = read (i - 1);
        const float y0  = read (i);
        const float y1  = read (i + 1);
        const float y2  = read (i + 2);

        const float a = 2.0f * y0;
        const float b = -ym1 + y1;
        const float c = 2.0f * ym1 - 5.0f * y0 + 4.0f * y1 - y2;
        const float d = -ym1 + 3.0f * y0 - 3.0f * y1 + y2;
        const float cubic = 0.5f * (((d * t + c) * t + b) * t + a);

        // Catmull-Rom is accurate for smooth material, but around sharp consonant
        // attacks it can overshoot the four source samples. Those short overshoots
        // can become clicks/rough edges after PSOLA overlap-add. Bound the result to
        // the local four-point envelope: interpolation remains smooth on voiced
        // waveforms while it cannot invent a new peak beyond the source neighbourhood.
        const float localMin = std::min (std::min (ym1, y0), std::min (y1, y2));
        const float localMax = std::max (std::max (ym1, y0), std::max (y1, y2));
        return std::clamp (cubic, localMin, localMax);
    }

    int getSize() const noexcept { return (int) data.size(); }

private:
    std::vector<float> data;
    int64_t mask = 0;
};

/** RBJ biquad (used for anti-alias filtering before pitch-detection decimation). */
struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;

    void setLowpass (double sampleRate, double cutoff, double q = 0.7071)
    {
        const double w = 2.0 * kPi * cutoff / sampleRate;
        const double c = std::cos (w), s = std::sin (w), alpha = s / (2.0 * q);
        const double a0 = 1.0 + alpha;
        b0 = (float) ((1.0 - c) * 0.5 / a0);
        b1 = (float) ((1.0 - c) / a0);
        b2 = b0;
        a1 = (float) (-2.0 * c / a0);
        a2 = (float) ((1.0 - alpha) / a0);
    }

    float process (float x) noexcept
    {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }

    void reset() noexcept { z1 = z2 = 0.0f; }
};
} // namespace aura
