#include "PitchCorrector.h"
#include <cmath>
#include <algorithm>

namespace aura
{
namespace
{
float coeffFor (double ms, double rate) { return ms < 0.5 ? 1.0f : (float) (1.0 - std::exp (-1.0 / (ms * 0.001 * rate))); }
constexpr int voicedLossHops = 8;  // ~40 ms: brief consonants / detector dips must not drop the PSOLA voice path
constexpr int holdHops = 16;       // ~80 ms of held correction across gaps
}

void PitchCorrector::prepare (double sampleRate)
{
    sr = sampleRate;
    releaseCoeff = coeffFor (40.0, sr);
    setParameters (params);
    reset();
}

void PitchCorrector::reset()
{
    voiced = false;
    gate = 1.0f;
    settleHops = 0; noteOffset = 0.0f;
    transitionStartOffset = 0.0f; transitionElapsed = transitionDuration = 0.0f;
    detectedMidi = centreMidi = targetPitch = desired = current = sustain = 0.0f;
    histCount = 0;
    target = candidate = -1;
    candidateHops = 0;
    unvoicedHops = 0;
    targetHoldHops = 0;
}

void PitchCorrector::setParameters (const CorrectorParams& p) noexcept
{
    params = p;
    params.amount = std::clamp (p.amount, 0.0f, 1.0f);
    params.humanize = std::clamp (p.humanize, 0.0f, 1.0f);
    params.vibrato = std::clamp (p.vibrato, 0.0f, 2.0f);
    params.toleranceCents = std::clamp (p.toleranceCents, 0.0f, 100.0f);
    params.toleranceMs = std::clamp (p.toleranceMs, 0.0f, 1000.0f);
    params.flex = std::clamp (p.flex, 0.0f, 1.0f);
    params.a4 = std::clamp (p.a4, 400.0f, 480.0f);
    speedCoeff = coeffFor (p.speedMs, sr);
}

float PitchCorrector::median3 (float m) noexcept
{
    hist[0] = hist[1]; hist[1] = hist[2]; hist[2] = m;
    if (histCount < 3) { ++histCount; return m; }
    const float a = hist[0], b = hist[1], c = hist[2];
    return std::max (std::min (a, b), std::min (std::max (a, b), c));
}

void PitchCorrector::onPitchEstimate (float hz, float confidence, double hopSeconds) noexcept
{
    // A weak YIN fallback can lock to a harmonic or noisy consonant. Treat uncertain
    // frames as unvoiced so the existing short-gap hold preserves the last valid note
    // instead of steering the shifter toward a false target.
    constexpr float minimumConfidence = 0.62f;
    if (! std::isfinite (hz) || ! std::isfinite (confidence) || confidence < minimumConfidence)
        hz = 0.0f;

    if (hz <= 0.0f)
    {
        ++unvoicedHops;
        if (unvoicedHops > voicedLossHops) voiced = false;
        if (unvoicedHops > holdHops) { desired = 0.0f; target = -1; histCount = 0; sustain = 0.0f; }
        coeff = releaseCoeff; // never snap
        return;
    }

    const bool resumed = unvoicedHops > holdHops || target < 0;
    const bool afterGap = unvoicedHops > holdHops; // only a genuine phrase gap resets legato
    unvoicedHops = 0;
    if (targetHoldHops > 0) --targetHoldHops;

    const float raw = 69.0f + 12.0f * std::log2 (hz / params.a4);
    const float midi = median3 (raw);
    if (resumed) centreMidi = midi;
    voiced = true;

    // Note centre (vibrato removed). Re-locks at once on a big jump, or when the voice has clearly settled
    // on a new pitch for 15 ms (end of a portamento) -> vibrato is never confused with a note change.
    // A stable 30 ms centre tracker preserves natural vibrato and avoids the abrupt
    // note-centre jumps that make real legato vocals sound synthetic.
    const float a = (float) (1.0 - std::exp (-hopSeconds / 0.030));
    centreMidi += (midi - centreMidi) * a;
    const float off = std::abs (midi - centreMidi);
    settleHops = off > 0.8f ? settleHops + 1 : 0;
    if (off > 1.5f || settleHops >= 3 || afterGap) { centreMidi = midi; settleHops = 0; }

    // Target with hysteresis: stay on the current note until clearly closer to another
    const bool keep = target >= 0 && quantizer.isAllowed (target) && std::abs (centreMidi - (float) target) < 0.72f;
    const int prev = target;
    // Minimum dwell after each accepted note prevents rapid A-B-A target chatter
    // when a singer bends across a scale boundary or YIN briefly favours a harmonic.
    const bool holdCurrent = target >= 0 && targetHoldHops > 0;
    const int proposed = (keep || holdCurrent) ? target : quantizer.nearest (centreMidi);

    // Debounce ordinary semitone changes across consecutive detector hops. This rejects
    // brief pitch-detector excursions at consonants/vibrato boundaries. A fresh phrase
    // onset is accepted immediately; all within-phrase note changes are confirmed. The subsequent Note Transition still glides
    // the correction offset, preserving the singer's portamento.
    if (proposed == target)
    {
        candidate = target;
        candidateHops = 0;
    }
    else if (target < 0 || afterGap)
    {
        // Only a fresh phrase onset / genuine gap may bypass confirmation. Even a
        // large pitch jump must be observed repeatedly: one bad YIN frame can be an
        // octave/harmonic error, and hard tuning must never chase that transient.
        target = proposed;
        candidate = target;
        candidateHops = 0;
        targetHoldHops = 8; // 40 ms minimum dwell at the 5 ms detector hop
    }
    else
    {
        if (candidate != proposed) { candidate = proposed; candidateHops = 1; }
        else ++candidateHops;
        if (candidateHops >= 5)
        {
            target = candidate;
            candidateHops = 0;
            targetHoldHops = 8; // 40 ms minimum dwell at the 5 ms detector hop
        }
    }

    if (target < 0) { desired = 0.0f; coeff = releaseCoeff; detectedMidi = midi; return; }

    if (target != prev) sustain = 0.0f; else sustain += (float) hopSeconds;

    // Note Transition: the correction OFFSET (target - sung centre) glides between notes. The singer's own
    // movement is never pulled back toward the previous note.
    const float offsetTarget = (float) target - centreMidi;
    const bool immediate = resumed || afterGap || prev < 0;
    if (immediate)
    {
        noteOffset = offsetTarget;
        transitionElapsed = transitionDuration = 0.0f;
        transitionStartOffset = noteOffset;
        gate = params.toleranceMs > 0.0f ? 0.0f : 1.0f;
    }
    else if (target != prev)
    {
        // Capture the current correction offset and interpolate to the new one over
        // the user-selected transition time. In hard-tune mode, a zero transition
        // used to step the correction offset in one detector hop (about 5 ms), which
        // could create an audible zipper/click even though the final pitch was right.
        // Keep the hard target, but give note changes a very short 8 ms safety glide.
        transitionStartOffset = noteOffset;
        transitionElapsed = 0.0f;
        const float requested = std::max (0.0f, params.transitionMs * 0.001f);
        const float hardTuneSafety = params.speedMs < 0.5f ? 0.008f : 0.0f;
        transitionDuration = std::max (requested, hardTuneSafety);
    }

    // Note Transition is an explicit smoothstep glide of the correction offset.
    // It changes the amount of pitch correction, not the singer's raw pitch curve,
    // so portamento remains expressive while the tuning offset moves between notes.
    if (transitionDuration > 0.0f && transitionElapsed < transitionDuration)
    {
        transitionElapsed = std::min (transitionDuration, transitionElapsed + (float) hopSeconds);
        const float t = transitionElapsed / transitionDuration;
        const float smooth = t * t * (3.0f - 2.0f * t);
        noteOffset = transitionStartOffset + (offsetTarget - transitionStartOffset) * smooth;
    }
    else
    {
        transitionDuration = transitionElapsed = 0.0f;
        // After the note transition, follow slow pitch-centre movement separately.
        // Retain vibrato in the input pitch while preventing drift from destabilising
        // the correction offset.
        const float followMs = (params.vibratoOn && params.vibrato > 0.05f) ? 35.0f : 15.0f;
        const float followCoeff = followMs < 0.5f ? 1.0f
            : (float) (1.0 - std::exp (-hopSeconds / (followMs * 0.001f)));
        noteOffset += (offsetTarget - noteOffset) * followCoeff;
    }

    // Correction = offset to the target; the natural deviation (vibrato) is removed, kept (depth 100 %) or scaled.
    const float dev = midi - centreMidi;
    // PSOLA slightly attenuates fast pitch modulation during resynthesis. Keep 100%
    // unity (the original vibrato depth), and apply a small calibrated compensation
    // only when the user asks to enhance vibrato above 100%.
    const float vibKeep = params.vibratoOn
        ? (params.vibrato <= 1.0f ? params.vibrato : 1.0f + (params.vibrato - 1.0f) * 1.05f)
        : 0.0f;
    float note = noteOffset;
    if (std::abs (offsetTarget) * 100.0f <= params.toleranceCents) note = 0.0f; // Tolerance Cents
    float d = note - (1.0f - vibKeep) * dev;

    // Tolerance Time: short notes / passing tones are left untouched; correction fades in after the hold time
    const float gTarget = sustain * 1000.0f >= params.toleranceMs ? 1.0f : 0.0f;
    gate += (gTarget - gate) * (float) std::min (1.0, hopSeconds / 0.02);
    d *= gate;
    if (! params.enabled) d = 0.0f;

    const float distCents = std::abs ((float) target - centreMidi) * 100.0f;
    d *= 1.0f - params.flex * std::min (1.0f, distCents / 50.0f); // Flex-Tune
    d *= params.amount;                                            // Correction Amount
    desired = std::clamp (d, -12.0f, 12.0f);

    // Humanize: sustained notes are corrected progressively slower (up to 4x).
    // Never override the user's Retune Speed with a hidden 6 ms attack: that made
    // short real syllables snap unnaturally even when a slower speed was selected.
    const float slow = 1.0f + 3.0f * params.humanize * std::min (1.0f, sustain / 0.35f);
    const float responseMs = params.speedMs * slow;
    coeff = coeffFor (responseMs, sr);
    // Heavy mode keeps the full requested correction but uses a short 2 ms
    // coefficient envelope. The 8 ms note-offset glide handles note boundaries;
    // this faster sample-rate envelope tightens pitch locking between detector hops.
    if (params.speedMs < 0.5f && params.humanize <= 0.0f)
        coeff = coeffFor (2.0f, sr);
    detectedMidi = midi;
}

float PitchCorrector::nextRatio() noexcept
{
    current += (desired - current) * coeff;
    return std::exp2 (current / 12.0f);
}
} // namespace aura
