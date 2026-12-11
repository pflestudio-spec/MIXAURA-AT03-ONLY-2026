#pragma once
#include <array>
#include "CircularBuffer.h"
#include "../PitchDetection/YinPitchDetector.h"
#include "../PitchCorrection/PitchCorrector.h"
#include "../PitchCorrection/PsolaShifter.h"

namespace aura
{
enum class Monitor { Corrected = 0, Original, Delta };

struct TuneSettings
{
    bool bypass = false;
    int key = 0, scale = 1, range = 6, monitor = 0, formantMode = 0;
    int midiMask = 0;          // pitch classes held on MIDI input (0 = none) -> override scale
    bool correction = true, vibratoOn = true;
    float toleranceCents = 0.0f, toleranceMs = 0.0f, mix = 1.0f;
    std::array<bool, 12> manualNotes { { true, true, true, true, true, true, true, true, true, true, true, true } };
    float retuneMs = 40.0f, transitionMs = 60.0f, amount = 1.0f, humanize = 0.2f, vibrato = 1.0f,
          flexTune = 0.0f, formantSt = 0.0f, a4 = 440.0f, inGainDb = 0.0f, outGainDb = 0.0f;
};

struct TuneTelemetry
{
    float frequencyHz = 0.0f, detectedMidi = 0.0f, correctionCents = 0.0f, clarity = 0.0f;
    int targetMidi = -1;
    bool voiced = false;
};

struct KeyEstimate
{
    int key = 0, scale = 1;          // scale: 1 = Major, 2 = Minor
    int altKey = 0, altScale = 2;    // runner-up (often the relative key)
    float confidence = 0.0f;         // 0..1
    float scaleCoverage = 0.0f;      // share of voiced chroma explained by the selected 7-note scale
    float candidateMargin = 0.0f;    // score separation from the runner-up candidate
    float seconds = 0.0f;            // stable voiced material analysed
    bool reliable = false;
};

/** Pitch-correction engine: YIN detection -> scale target -> PSOLA shift (formants preserved / shiftable). */
class TuneEngine
{
public:
    static constexpr int maxChannels = 2;
    static constexpr float minFrequency = 60.0f;
    static constexpr float maxFormant = 1.45f;

    void prepare (double sampleRate, int numChannels);
    void reset();
    /** Reset pitch/PSOLA state on entitlement changes while preserving the live dry-delay line. */
    void resetForLicenseTransition() noexcept;
    void setSettings (const TuneSettings& s) noexcept;
    void process (float* const* channelData, int numChannels, int numSamples) noexcept;
    /** Constant-latency dry path used when the plugin has not been activated. */
    void processDry (float* const* channelData, int numChannels, int numSamples) noexcept;

    int getLatencySamples() const noexcept { return shifters[0].getLatency(); }
    TuneTelemetry getTelemetry() const noexcept { return telemetry; }
    const std::array<bool, 12>& getActiveMask() const noexcept { return activeMask; }

    /** Pitch-class histogram (seconds of stable voiced singing per note) used for key detection. */
    const std::array<float, 12>& getNoteHistogram() const noexcept { return histogram; }
    /** Same histogram with ~15 s memory: lets the UI spot key changes during the song. */
    const std::array<float, 12>& getRecentHistogram() const noexcept { return recent; }
    void clearNoteHistogram() noexcept { histogram.fill (0.0f); recent.fill (0.0f); energeticHops = voicedHops = 0; }
    /** Share of non-silent frames with a clear single pitch (low = accompaniment / chords / several voices). */
    float getMonophonyRatio() const noexcept { return energeticHops > 0 ? (float) voicedHops / (float) energeticHops : 1.0f; }

    /** Key estimation from voiced chroma: compressed Krumhansl-Schmuckler profile,
        diatonic coverage, tonic/dominant support, note diversity and runner-up margin.
        Scale coverage and runner-up margin are exposed so the UI can explain ambiguity. */
    static KeyEstimate estimateKey (const std::array<float, 12>& hist) noexcept;
    static void estimateKey (const std::array<float, 12>& hist, int& key, int& scale) noexcept;

private:
    void resetState (bool clearDryDelay) noexcept;

    double sr = 44100.0;
    YinPitchDetector detector;
    PitchCorrector corrector;
    std::array<PsolaShifter, maxChannels> shifters;
    std::array<CircularBuffer, maxChannels> dryDelay;
    int64_t pos = 0;

    float targetPeriod = 0.0f, currentPeriod = 0.0f, periodCoeff = 0.01f, gainCoeff = 0.001f, restPeriod = 220.0f;
    float wetTarget = 1.0f, wetSmoothed = 1.0f, lastHz = 0.0f, a4 = 440.0f;
    float inGain = 1.0f, inGainSm = 1.0f, outGain = 1.0f, outGainSm = 1.0f, formant = 1.0f, formantSm = 1.0f, clarity = 0.0f;
    int monitor = 0, rangeIdx = -1;
    double hopSeconds = 0.005;

    std::array<bool, 12> activeMask {};
    std::array<float, 12> histogram {}, recent {};
    float recentDecay = 0.9997f, mix = 1.0f, mixSm = 1.0f;
    int warmupSamples = 0;
    float warmupGain = 0.0f, warmupCoeff = 0.001f;
    int formantMode = 0;
    int energeticHops = 0, voicedHops = 0;
    TuneTelemetry telemetry;
};
} // namespace aura
