#pragma once
#include "../DSP/CircularBuffer.h"
#include <array>

namespace aura
{
/**
    Real-time TD-PSOLA pitch shifter.
    Pitch-synchronous grains (2 periods, Hann) are re-spaced at period/ratio. Because each grain keeps
    its spectral envelope, formants are preserved by design. The formant factor resamples the grain
    content (f > 1 raises formants, f < 1 lowers them) independently of pitch.
    Constant latency, reported to the host for delay compensation.
*/
class PsolaShifter
{
public:
    void prepare (double sampleRate, float minFrequencyHz, float maxFormantFactor);
    void reset();
    int getLatency() const noexcept { return latency; }

    /** period: analysis period in samples; voiced selects PSOLA or the latency-matched dry path. */
    float processSample (float x, float period, float ratio, float formantFactor, bool voiced) noexcept;

private:
    void placeGrain (double synthCentre, double anaCentre, float period, float f, double synthesisPeriod) noexcept;

    CircularBuffer input, accum, weights;
    // Precomputed Hann half-window: removes per-sample cos() calls from the audio thread.
    static constexpr int hannTableSize = 4096;
    std::array<float, hannTableSize + 1> hannWindow {};
    int64_t n = 0;
    double synthPos = 0.0, anaMark = 0.0;
    float maxPeriod = 600.0f, minPeriod = 40.0f, unvoicedPeriod = 220.0f, maxFormant = 1.8f;
    int lookahead = 0, latency = 0;
    float voicedMix = 0.0f, voicedCoeff = 0.01f;
};
} // namespace aura
