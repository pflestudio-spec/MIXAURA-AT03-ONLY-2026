#include "../Source/PitchCorrection/PitchCorrector.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

using namespace aura;

int main()
{
    PitchCorrector c;
    c.prepare (48000.0);
    CorrectorParams p;
    p.speedMs = 0.0f;
    p.transitionMs = 100.0f;
    p.amount = 1.0f;
    p.humanize = 0.0f;
    p.enabled = true;
    p.vibratoOn = true;
    p.vibrato = 1.0f;
    p.a4 = 440.0f;
    c.setParameters (p);
    std::array<bool, 12> mask {};
    mask.fill (true);
    c.setMask (mask);

    constexpr double hop = 0.005;
    constexpr int samplesPerHop = 240; // 5 ms at 48 kHz: exercise the per-sample smoothing envelope
    for (int i = 0; i < 80; ++i)
    {
        c.onPitchEstimate (440.0f, 0.99f, hop);
        for (int sample = 0; sample < samplesPerHop; ++sample) c.nextRatio();
    }

    // A sustained pitch about 31 cents above A#4 should be corrected down.
    const float changedHz = 475.0f;
    float previous = c.nextRatio();
    float maxStep = 0.0f;
    float at120ms = previous;
    float finalRatio = previous;
    for (int i = 0; i < 100; ++i)
    {
        c.onPitchEstimate (changedHz, 0.99f, hop);
        float ratio = previous;
        for (int sample = 0; sample < samplesPerHop; ++sample) ratio = c.nextRatio();
        maxStep = std::max (maxStep, std::abs (ratio - previous));
        previous = ratio;
        if (i == 23) at120ms = ratio; // includes target debounce + 120 ms after onset
        if (i == 99) finalRatio = ratio;
    }

    const float totalMove = std::abs (finalRatio - 1.0f);
    const float moveAt120 = std::abs (at120ms - 1.0f);
    const bool reached = totalMove > 1.0e-4f && moveAt120 >= totalMove * 0.88f;
    const bool smooth = maxStep < 0.02f;

    // Hard-tune stability regression: alternating pitch estimates around a scale
    // boundary must not make the selected target chatter from note to note.
    PitchCorrector stable;
    stable.prepare (48000.0);
    CorrectorParams hard;
    hard.speedMs = 0.0f;
    hard.transitionMs = 0.0f;
    hard.humanize = 0.0f;
    hard.amount = 1.0f;
    hard.enabled = true;
    stable.setParameters (hard);
    std::array<bool, 12> twoNotes {};
    twoNotes[0] = true; // C
    twoNotes[2] = true; // D
    stable.setMask (twoNotes);
    auto hzForMidi = [] (float midi) { return 440.0f * std::exp2 ((midi - 69.0f) / 12.0f); };
    for (int i = 0; i < 40; ++i) stable.onPitchEstimate (hzForMidi (60.0f), 0.99f, hop);
    int previousTarget = stable.getTargetMidi();
    int targetChanges = 0;
    for (int i = 0; i < 120; ++i)
    {
        stable.onPitchEstimate (hzForMidi (i % 2 == 0 ? 60.9f : 61.1f), 0.99f, hop);
        const int now = stable.getTargetMidi();
        if (now != previousTarget) { ++targetChanges; previousTarget = now; }
    }
    for (int i = 0; i < 40; ++i)
    {
        stable.onPitchEstimate (hzForMidi (62.0f), 0.99f, hop);
        const int now = stable.getTargetMidi();
        if (now != previousTarget) { ++targetChanges; previousTarget = now; }
    }
    for (int i = 0; i < 80; ++i)
    {
        stable.onPitchEstimate (hzForMidi (i % 2 == 0 ? 61.9f : 62.1f), 0.99f, hop);
        const int now = stable.getTargetMidi();
        if (now != previousTarget) { ++targetChanges; previousTarget = now; }
    }
    const bool stableTarget = targetChanges == 1 && stable.getTargetMidi() == 62;
    std::printf ("NoteTransition reached=%d smooth=%d move120=%.6f total=%.6f maxStep=%.6f | hardTuneBoundaryChanges=%d stable=%d\n",
                 reached ? 1 : 0, smooth ? 1 : 0, moveAt120, totalMove, maxStep,
                 targetChanges, stableTarget ? 1 : 0);
    return reached && smooth && stableTarget ? 0 : 1;
}
