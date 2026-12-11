#pragma once
#include "ScaleQuantizer.h"

namespace aura
{
struct CorrectorParams
{
    float speedMs = 30.0f;       // glide toward the target (0 = hard tune)
    float transitionMs = 60.0f;  // glide between consecutive notes
    float amount = 1.0f;         // 0..1 share of the correction applied
    float humanize = 0.2f;       // slows correction on sustained notes
    bool  enabled = true;        // Correction ON/OFF
    bool  vibratoOn = true;      // keep natural vibrato
    float vibrato = 1.0f;        // Vibrato Depth 0..2 (1 = original depth)
    float toleranceCents = 0.0f; // notes closer than this to the target are left alone
    float toleranceMs = 0.0f;    // a note must be held this long before it is corrected
    float flex = 0.0f;           // Flex-Tune: far-off bends pass through
    float a4 = 440.0f;
};

/**
    Decides the target note and produces a smoothed per-sample pitch ratio.
    Continuity: short unvoiced gaps (consonants, breath, detector misses) HOLD the current correction
    instead of snapping back, and the return to unity is always a gentle glide -> no swallowed syllables.
    A 3-point median plus five-hop target confirmation rejects brief pitch / octave excursions.
*/
class PitchCorrector
{
public:
    void prepare (double sampleRate);
    void reset();

    void setMask (const std::array<bool, 12>& m) noexcept { quantizer.setMask (m); }
    void setParameters (const CorrectorParams& p) noexcept;

    void onPitchEstimate (float hz, float confidence, double hopSeconds) noexcept;
    float nextRatio() noexcept;

    bool  isVoiced() const noexcept               { return voiced; }
    float getDetectedMidi() const noexcept        { return detectedMidi; }
    int   getTargetMidi() const noexcept          { return target; }
    float getCorrectionSemitones() const noexcept { return current; }

private:
    float median3 (float m) noexcept;

    ScaleQuantizer quantizer;
    CorrectorParams params;
    double sr = 44100.0;
    float speedCoeff = 1.0f, releaseCoeff = 0.001f, coeff = 1.0f;
    bool voiced = false;
    float gate = 0.0f, detectedMidi = 0.0f, centreMidi = 0.0f, targetPitch = 0.0f, desired = 0.0f, current = 0.0f, sustain = 0.0f;
    float hist[3] {};
    float noteOffset = 0.0f;
    float transitionStartOffset = 0.0f, transitionElapsed = 0.0f, transitionDuration = 0.0f;
    int settleHops = 0, histCount = 0, target = -1, candidate = -1, candidateHops = 0, unvoicedHops = 0, targetHoldHops = 0;
};
} // namespace aura
