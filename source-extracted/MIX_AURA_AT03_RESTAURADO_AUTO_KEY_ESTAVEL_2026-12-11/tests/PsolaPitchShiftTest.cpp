#include "../Source/PitchCorrection/PsolaShifter.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

namespace
{
constexpr double kPi = 3.14159265358979323846;
struct Result { double frequency = 0.0, rmsRatio = 0.0, minimumWindowRatio = 1.0; float peak = 0.0f; };

Result render (double sampleRate, float inputHz, float ratio)
{
    aura::PsolaShifter shifter;
    shifter.prepare (sampleRate, 60.0f, 1.45f);
    const int count = (int) (sampleRate * 2.0);
    std::vector<float> output ((size_t) count);
    const float period = (float) (sampleRate / inputHz);
    double inputEnergy = 0.0, outputEnergy = 0.0;
    float peak = 0.0f;
    for (int i = 0; i < count; ++i)
    {
        const double t = i / sampleRate;
        // A voiced-like harmonic signal is more revealing than a pure sine.
        const float x = 0.42f * (float) std::sin (2.0 * kPi * inputHz * t)
                      + 0.12f * (float) std::sin (4.0 * kPi * inputHz * t + 0.31)
                      + 0.045f * (float) std::sin (6.0 * kPi * inputHz * t + 0.73);
        const float y = shifter.processSample (x, period, ratio, 1.0f, true);
        output[(size_t) i] = y;
        if (i > (int) sampleRate / 2)
        {
            inputEnergy += (double) x * x;
            outputEnergy += (double) y * y;
        }
        peak = std::max (peak, std::abs (y));
    }

    const int start = (int) sampleRate / 2;
    const int end = (int) sampleRate * 3 / 2;
    int positiveCrossings = 0;
    for (int i = start + 1; i < end; ++i)
        if (output[(size_t) i - 1] <= 0.0f && output[(size_t) i] > 0.0f)
            ++positiveCrossings;

    const double duration = (end - start) / sampleRate;
    Result result;
    result.frequency = positiveCrossings / duration;
    result.rmsRatio = std::sqrt (outputEnergy / std::max (inputEnergy, 1.0e-20));
    result.peak = peak;

    const int window = (int) (sampleRate * 0.020);
    double minimum = 1.0;
    for (int pos = start; pos + window < end; pos += window / 2)
    {
        double in = 0.0, out = 0.0;
        for (int i = pos; i < pos + window; ++i)
        {
            const double t = i / sampleRate;
            const double x = 0.42 * std::sin (2.0 * kPi * inputHz * t)
                           + 0.12 * std::sin (4.0 * kPi * inputHz * t + 0.31)
                           + 0.045 * std::sin (6.0 * kPi * inputHz * t + 0.73);
            in += x * x;
            out += (double) output[(size_t) i] * output[(size_t) i];
        }
        minimum = std::min (minimum, std::sqrt (out / std::max (in, 1.0e-20)));
    }
    result.minimumWindowRatio = minimum;
    return result;
}
}

int main()
{
    constexpr double sr = 44100.0;
    constexpr float inputHz = 228.0f;
    const float ratios[] = { 220.0f / inputHz, 233.081f / inputHz, 1.0f };
    const char* labels[] = { "downward shift", "upward shift", "unity" };
    bool ok = true;
    for (int i = 0; i < 3; ++i)
    {
        const auto r = render (sr, inputHz, ratios[i]);
        const double expected = inputHz * ratios[i];
        const double cents = 1200.0 * std::log2 (r.frequency / expected);
        const bool pass = std::abs (cents) < 8.0 && r.rmsRatio > 0.80 && r.rmsRatio < 1.20
                       && r.minimumWindowRatio > 0.55 && r.peak < 1.0f;
        ok = ok && pass;
        std::printf ("[%s] PSOLA %s: %.2f Hz expected %.2f Hz, %.1f cents, RMS %.3f, min-window %.3f, peak %.3f\n",
                     pass ? "PASS" : "FAIL", labels[i], r.frequency, expected, cents,
                     r.rmsRatio, r.minimumWindowRatio, r.peak);
    }
    return ok ? 0 : 1;
}
