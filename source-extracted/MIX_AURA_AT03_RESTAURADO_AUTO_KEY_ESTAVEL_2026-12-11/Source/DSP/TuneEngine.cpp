#include "TuneEngine.h"
#include <algorithm>
#include <cmath>

namespace aura
{
namespace
{
struct RangeHz { float lo, hi; };
// Bass, Baritone, Tenor, Alto, Mezzo, Soprano, Generic - generous margins so the voice is never cut off,
// but the lag search can no longer lock onto a harmonic or sub-harmonic far outside the singer's range.
constexpr RangeHz ranges[] = { { 60.f, 420.f }, { 70.f, 520.f }, { 85.f, 700.f }, { 120.f, 900.f },
                               { 140.f, 1000.f }, { 160.f, 1100.f }, { 60.f, 1100.f } };
float dbToGain (float db) { return std::pow (10.0f, db / 20.0f); }
}

void TuneEngine::prepare (double sampleRate, int)
{
    sr = sampleRate;
    detector.prepare (sr, minFrequency, 1100.0f);
    hopSeconds = detector.getHopSeconds();
    corrector.prepare (sr);
    for (auto& s : shifters) s.prepare (sr, minFrequency, maxFormant);
    for (auto& d : dryDelay) d.setSize (getLatencySamples() * 2 + 16);

    periodCoeff = (float) (1.0 - std::exp (-1.0 / (0.004 * sr)));
    gainCoeff = (float) (1.0 - std::exp (-1.0 / (0.015 * sr)));
    restPeriod = (float) (sr * 0.005);
    recentDecay = (float) std::exp (-hopSeconds / 15.0);
    warmupCoeff = (float) (1.0 - std::exp (-1.0 / (0.010 * sr)));
    rangeIdx = -1;
    reset();
}

void TuneEngine::reset()
{
    resetState (true);
}

void TuneEngine::resetForLicenseTransition() noexcept
{
    // Keep the continuously-running dry delay so switching license state does
    // not insert a 41 ms hole. Reset pitch grains and fade the wet path back in
    // only after the newly-reset PSOLA pipeline has filled its lookahead.
    resetState (false);
}

void TuneEngine::resetState (bool clearDryDelay) noexcept
{
    detector.reset();
    corrector.reset();
    for (auto& s : shifters) s.reset();
    if (clearDryDelay)
    {
        for (auto& d : dryDelay) d.clear();
        pos = 0;
    }
    targetPeriod = currentPeriod = restPeriod;
    lastHz = clarity = 0.0f;
    wetSmoothed = wetTarget;
    inGainSm = inGain; outGainSm = outGain; formantSm = formant;
    warmupSamples = getLatencySamples();
    warmupGain = 0.0f;
    telemetry = {};
}

void TuneEngine::setSettings (const TuneSettings& s) noexcept
{
    if (s.midiMask != 0)
    {
        for (int i = 0; i < 12; ++i) activeMask[(size_t) i] = (s.midiMask >> i) & 1;
    }
    else
        activeMask = ScaleQuantizer::buildMask (s.key, s.scale, s.manualNotes);
    corrector.setMask (activeMask);
    CorrectorParams p;
    p.speedMs = s.retuneMs; p.transitionMs = s.transitionMs; p.amount = s.amount; p.humanize = s.humanize;
    p.vibrato = s.vibrato; p.vibratoOn = s.vibratoOn; p.enabled = s.correction;
    p.toleranceCents = s.toleranceCents; p.toleranceMs = s.toleranceMs; p.flex = s.flexTune; p.a4 = s.a4;
    corrector.setParameters (p);
    a4 = s.a4;
    wetTarget = s.bypass ? 0.0f : 1.0f;
    inGain = dbToGain (std::clamp (s.inGainDb, -24.0f, 24.0f));
    outGain = dbToGain (std::clamp (s.outGainDb, -24.0f, 24.0f));
    formant = std::clamp (std::exp2 (s.formantSt / 12.0f), 1.0f / maxFormant, maxFormant);
    monitor = std::clamp (s.monitor, 0, 2);
    mix = std::clamp (s.mix, 0.0f, 1.0f);
    formantMode = std::clamp (s.formantMode, 0, 1);

    const int r = std::clamp (s.range, 0, 6);
    if (r != rangeIdx) { rangeIdx = r; detector.setSearchRange (ranges[r].lo, ranges[r].hi); }
}

void TuneEngine::processDry (float* const* channelData, int numChannels, int numSamples) noexcept
{
    const int chans = std::clamp (numChannels, 0, maxChannels);
    if (chans == 0) return;

    const int latency = getLatencySamples();
    for (int i = 0; i < numSamples; ++i)
    {
        for (int ch = 0; ch < chans; ++ch)
        {
            const float input = channelData[ch][i];
            dryDelay[(size_t) ch].write (pos, input);
            channelData[ch][i] = dryDelay[(size_t) ch].read (pos - latency);
        }
        ++pos;
    }
}

void TuneEngine::process (float* const* channelData, int numChannels, int numSamples) noexcept
{
    const int chans = std::clamp (numChannels, 0, maxChannels);
    if (chans == 0) return;
    const int latency = getLatencySamples();
    const float invCh = 1.0f / (float) chans;

    for (int i = 0; i < numSamples; ++i)
    {
        inGainSm += (inGain - inGainSm) * gainCoeff;
        outGainSm += (outGain - outGainSm) * gainCoeff;
        formantSm += (formant - formantSm) * gainCoeff;
        wetSmoothed += (wetTarget - wetSmoothed) * gainCoeff;
        mixSm += (mix - mixSm) * gainCoeff;

        float mono = 0.0f;
        for (int ch = 0; ch < chans; ++ch) mono += channelData[ch][i];
        mono *= invCh * inGainSm;

        if (detector.pushSample (mono))
        {
            const float detectedHz = detector.getFrequency();
            const float detectorConfidence = detector.getConfidence();
            const bool reliablePitch = detectedHz > 0.0f && detectorConfidence >= 0.62f;
            // Keep the last accepted F0 through a weak frame. The corrector's voiced
            // hold handles short gaps; zeroing lastHz here would incorrectly switch the
            // PSOLA path to dry for a single noisy/consonant frame and create modulation.
            if (reliablePitch)
            {
                lastHz = detectedHz;
                targetPeriod = (float) (sr / lastHz);
            }
            for (auto& r : recent) r *= recentDecay;
            corrector.onPitchEstimate (detectedHz, detectorConfidence, hopSeconds);
            clarity += ((reliablePitch ? detectorConfidence : 0.0f) - clarity) * 0.05f;

            if (detector.hadEnergy())
            {
                ++energeticHops;
                if (reliablePitch)
                {
                    ++voicedHops;
                    const float m = corrector.getDetectedMidi();
                    // only stable, clearly periodic notes count toward the key
                    const float pitchError = std::abs (m - std::round (m));
                    // Include expressive singing and moderate vibrato without allowing
                    // unstable transitions to dominate the key histogram.
                    if (detectorConfidence >= 0.78f && pitchError < 0.48f)
                    {
                        const int pc = ((int) std::lround (m) % 12 + 12) % 12;
                        const float periodicity = std::clamp ((detectorConfidence - 0.72f) / 0.28f, 0.0f, 1.0f);
                        const float pitchStability = std::exp (-0.5f * (pitchError / 0.34f) * (pitchError / 0.34f));
                        const float evidence = (float) hopSeconds * periodicity * pitchStability;
                        histogram[(size_t) pc] += evidence;
                        recent[(size_t) pc] += evidence;
                    }
                }
            }
        }

        // Period always stays defined -> no switch between "voiced" and "unvoiced" modes (no clicks/cuts).
        // After a long gap it relaxes toward a neutral grain size; ratio already glides back to 1.
        if (! corrector.isVoiced() && corrector.getTargetMidi() < 0) targetPeriod = restPeriod;
        currentPeriod += (targetPeriod - currentPeriod) * periodCoeff;
        const float ratio = corrector.nextRatio();
        const bool voiceActive = corrector.isVoiced() && lastHz > 0.0f;
        if (warmupSamples > 0)
            --warmupSamples;
        else
            warmupGain += (1.0f - warmupGain) * warmupCoeff;
        // Preserved: grains keep their spectral envelope. Follows Pitch: grains are resampled with the ratio.
        const float fmt = formantMode == 1 ? formantSm * ratio : formantSm;

        for (int ch = 0; ch < chans; ++ch)
        {
            const float raw = channelData[ch][i];
            const float x = raw * inGainSm;
            const float wet = shifters[(size_t) ch].processSample (x, currentPeriod, ratio, fmt, voiceActive);
            dryDelay[(size_t) ch].write (pos, raw);
            const float rawDelayed = dryDelay[(size_t) ch].read (pos - latency); // same latency -> clean A/B
            const float dryIn = rawDelayed * inGainSm;

            const float mixed = dryIn + mixSm * (wet - dryIn); // Dry/Wet (phase-aligned: same latency)
            float mon = mixed;
            if (monitor == (int) Monitor::Original) mon = dryIn;
            else if (monitor == (int) Monitor::Delta) mon = mixed - dryIn;
            const float processed = mon * outGainSm;
            const float wetEnable = wetSmoothed * warmupGain;
            channelData[ch][i] = rawDelayed + wetEnable * (processed - rawDelayed);
        }
        ++pos;
    }

    telemetry.voiced = corrector.isVoiced() && lastHz > 0.0f;
    telemetry.frequencyHz = telemetry.voiced ? lastHz : 0.0f;
    telemetry.detectedMidi = corrector.getDetectedMidi();
    telemetry.targetMidi = telemetry.voiced ? corrector.getTargetMidi() : -1;
    telemetry.correctionCents = corrector.getCorrectionSemitones() * 100.0f * wetTarget;
    telemetry.clarity = clarity;
}

KeyEstimate TuneEngine::estimateKey (const std::array<float, 12>& h) noexcept
{
    // Krumhansl-Schmuckler profiles. Compress and normalize the histogram so
    // one sustained note cannot drown out the rest of a phrase.
    static constexpr float major[12] = { 6.35f, 2.23f, 3.48f, 2.33f, 4.38f, 4.09f,
                                          2.52f, 5.19f, 2.39f, 3.66f, 2.29f, 2.88f };
    static constexpr float minor[12] = { 6.33f, 2.68f, 3.52f, 5.38f, 2.60f, 3.53f,
                                          2.54f, 4.75f, 3.98f, 2.69f, 3.34f, 3.17f };
    static constexpr int majorScale[7] = { 0, 2, 4, 5, 7, 9, 11 };
    static constexpr int minorScale[7] = { 0, 2, 3, 5, 7, 8, 10 };

    KeyEstimate result;
    float total = 0.0f;
    int distinct = 0;
    std::array<float, 12> chroma {};
    for (int i = 0; i < 12; ++i)
    {
        const float v = std::max (0.0f, h[(size_t) i]);
        total += v;
        if (v > 0.04f) ++distinct;
        chroma[(size_t) i] = std::sqrt (v);
    }
    result.seconds = total;
    if (total < 0.75f || distinct < 3)
        return result;

    float chromaSum = 0.0f;
    for (float v : chroma) chromaSum += v;
    if (chromaSum <= 1.0e-8f)
        return result;
    for (float& v : chroma) v /= chromaSum;

    auto correlation = [&chroma] (const float* profile, int tonic) noexcept
    {
        float xMean = 0.0f, yMean = 0.0f;
        for (int i = 0; i < 12; ++i)
        {
            xMean += chroma[(size_t) ((i + tonic) % 12)];
            yMean += profile[i];
        }
        xMean /= 12.0f;
        yMean /= 12.0f;
        float covariance = 0.0f, xVar = 0.0f, yVar = 0.0f;
        for (int i = 0; i < 12; ++i)
        {
            const float dx = chroma[(size_t) ((i + tonic) % 12)] - xMean;
            const float dy = profile[i] - yMean;
            covariance += dx * dy;
            xVar += dx * dx;
            yVar += dy * dy;
        }
        return (xVar > 1.0e-12f && yVar > 1.0e-12f)
            ? covariance / std::sqrt (xVar * yVar) : 0.0f;
    };

    struct Candidate { int key = 0, scale = 1; float score = -2.0f; };
    Candidate best, second;
    float bestInScale = 0.0f;
    for (int tonic = 0; tonic < 12; ++tonic)
    {
        for (int mode = 0; mode < 2; ++mode)
        {
            const bool isMajor = mode == 0;
            const float* profile = isMajor ? major : minor;
            const int* intervals = isMajor ? majorScale : minorScale;
            const float corr = correlation (profile, tonic);

            float inScale = 0.0f;
            for (int n = 0; n < 7; ++n)
                inScale += chroma[(size_t) ((tonic + intervals[n]) % 12)];

            const float tonicWeight = chroma[(size_t) tonic];
            const float dominantWeight = chroma[(size_t) ((tonic + 7) % 12)];
            const float score = 0.62f * corr + 0.20f * inScale
                              + 0.11f * tonicWeight + 0.07f * dominantWeight;

            if (score > best.score)
            {
                second = best;
                best = { tonic, isMajor ? 1 : 2, score };
                bestInScale = inScale;
            }
            else if (score > second.score)
                second = { tonic, isMajor ? 1 : 2, score };
        }
    }

    result.key = best.key;
    result.scale = best.scale;
    result.altKey = second.key;
    result.altScale = second.scale;

    const float rawMargin = std::max (0.0f, best.score - second.score);
    const float margin = std::clamp (rawMargin / 0.085f, 0.0f, 1.0f);
    result.scaleCoverage = bestInScale;
    result.candidateMargin = rawMargin;
    const float fit = std::clamp ((best.score - 0.24f) / 0.48f, 0.0f, 1.0f);
    const float amount = std::clamp (total / 7.0f, 0.0f, 1.0f);
    const float diversity = std::clamp ((float) (distinct - 2) / 5.0f, 0.0f, 1.0f);
    const float diatonic = std::clamp ((bestInScale - 0.42f) / 0.48f, 0.0f, 1.0f);
    result.confidence = std::clamp (0.34f * margin + 0.34f * fit
                                  + 0.18f * diatonic + 0.14f * diversity, 0.0f, 1.0f)
                      * amount;
    result.reliable = total >= 3.0f && distinct >= 4
                   && bestInScale >= 0.64f && result.confidence >= 0.48f;
    return result;
}

void TuneEngine::estimateKey (const std::array<float, 12>& h, int& key, int& scale) noexcept
{
    const auto e = estimateKey (h);
    key = e.key;
    scale = e.scale;
}
} // namespace aura
