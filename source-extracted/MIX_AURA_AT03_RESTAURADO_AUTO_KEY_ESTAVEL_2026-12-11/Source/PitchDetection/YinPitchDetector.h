#pragma once
#include "../DSP/CircularBuffer.h"
#include <vector>

namespace aura
{
/**
    Real-time YIN fundamental-frequency detector.
    Input is low-passed and decimated to ~22 kHz to keep CPU low, then analysed every hop (~5 ms).
    - setSearchRange() narrows the lag search to the selected vocal range (fewer octave errors, less CPU).
    - Strict threshold first; if no dip passes, the global minimum is accepted with reduced confidence
      when it is still clearly periodic (breathy / quiet voice no longer drops out).
    - getClarity() exposes how periodic the frame was, used to flag polyphonic / accompanied material.
*/
class YinPitchDetector
{
public:
    void prepare (double sampleRate, float minHz = 60.0f, float maxHz = 1100.0f);
    void reset();
    void setSearchRange (float minHz, float maxHz) noexcept;

    /** Feed one sample. Returns true when a new estimate is available. */
    bool pushSample (float x) noexcept;

    float getFrequency() const noexcept  { return frequency; }   // 0 = unvoiced / silence
    float getConfidence() const noexcept { return confidence; }  // 0..1
    bool  hadEnergy() const noexcept     { return energetic; }   // frame above the silence gate
    double getHopSeconds() const noexcept { return (double) hopSize / decSr; }

private:
    void analyse() noexcept;

    double sr = 44100.0, decSr = 22050.0;
    int decim = 2, decimCounter = 0;
    Biquad aa1, aa2;

    std::vector<float> history, frame, diff;
    int histPos = 0, historyCount = 0, windowSize = 0, minLag = 2, maxLag = 0, frameLen = 0, hopSize = 0, hopCounter = 0;
    int searchMin = 2, searchMax = 0;

    float frequency = 0.0f, confidence = 0.0f;
    // Short octave-decision memory: voiced harmonics can make YIN alternate
    // between F0 and 2*F0 from hop to hop, which sounds like a doubled/thin voice.
    int octaveCandidateLag = 0, octaveCandidateHops = 0;
    bool energetic = false;
    float threshold = 0.2f, fallbackThreshold = 0.45f;
    float silenceRms = 0.001f; // ~ -60 dBFS gate (quiet tails keep tracking)
};
} // namespace aura
