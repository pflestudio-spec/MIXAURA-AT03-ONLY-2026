// Offline DSP test for AUTO TUNE 007: renders synthetic vocals through TuneEngine and measures output pitch.
#include "../Source/DSP/TuneEngine.h"
#include <cstdio>
#include <vector>
#include <cmath>
#include <algorithm>

using namespace aura;

static std::vector<float> makeVoice (double sr, double hz, double seconds, double vibratoCents)
{
    std::vector<float> x ((size_t) (sr * seconds));
    double phase = 0.0;
    for (size_t i = 0; i < x.size(); ++i)
    {
        const double t = (double) i / sr;
        const double f = hz * std::pow (2.0, vibratoCents * std::sin (2 * kPi * 5.5 * t) / 1200.0);
        phase += 2 * kPi * f / sr;
        double s = 0.0;
        for (int k = 1; k <= 14; ++k)
        {
            const double hk = f * k;
            const double env = std::exp (-std::pow ((hk - 700) / 400, 2)) + 0.6 * std::exp (-std::pow ((hk - 1200) / 500, 2)) + 0.15;
            s += env * std::sin (phase * k) / k;
        }
        x[i] = (float) (0.3 * s);
    }
    return x;
}

static float measure (const std::vector<float>& x, double sr, size_t start)
{
    YinPitchDetector d;
    d.prepare (sr);
    std::vector<float> fs;
    for (size_t i = 0; i < x.size(); ++i)
        if (d.pushSample (x[i]) && i > start && d.getFrequency() > 0) fs.push_back (d.getFrequency());
    if (fs.empty()) return 0.0f;
    std::nth_element (fs.begin(), fs.begin() + (long) fs.size() / 2, fs.end());
    return fs[fs.size() / 2];
}

// Deliberately harmonic-dominant voice: the second harmonic is much louder than
// the fundamental, a common source of octave-up errors in real vocal recordings.
static float measureHarmonicDominant (double sr, double fundamentalHz)
{
    const size_t count = (size_t) (sr * 1.4);
    std::vector<float> x (count);
    double phase = 0.0;
    for (size_t i = 0; i < count; ++i)
    {
        phase += 2.0 * kPi * fundamentalHz / sr;
        x[i] = (float) (0.08 * std::sin (phase)
                      + 1.00 * std::sin (2.0 * phase)
                      + 0.22 * std::sin (3.0 * phase)
                      + 0.10 * std::sin (4.0 * phase));
    }

    YinPitchDetector detector;
    detector.prepare (sr, 60.0f, 1100.0f);
    std::vector<float> estimates;
    for (size_t i = 0; i < x.size(); ++i)
        if (detector.pushSample (x[i]) && i > (size_t) (sr * 0.65)
            && detector.getConfidence() >= 0.62f && detector.getFrequency() > 0.0f)
            estimates.push_back (detector.getFrequency());

    if (estimates.empty()) return 0.0f;
    std::nth_element (estimates.begin(), estimates.begin() + (long) estimates.size() / 2, estimates.end());
    return estimates[estimates.size() / 2];
}

static int failures = 0;

static void run (const char* name, double sr, double inHz, TuneSettings s, double expectedHz, double vib = 0, TuneEngine* keep = nullptr)
{
    TuneEngine local;
    TuneEngine& e = keep ? *keep : local;
    e.prepare (sr, 2);
    e.setSettings (s);
    auto L = makeVoice (sr, inHz, 2.0, vib);
    auto R = L;
    bool bad = false;
    float peak = 0;
    for (size_t off = 0; off < L.size(); off += 512)
    {
        const int n = (int) std::min<size_t> (512, L.size() - off);
        float* ch[2] = { L.data() + off, R.data() + off };
        e.process (ch, 2, n);
    }
    for (float v : L) { if (! std::isfinite (v)) bad = true; peak = std::max (peak, std::abs (v)); }
    const float out = measure (L, sr, (size_t) (sr * 0.8));
    const double cents = out > 0 ? 1200.0 * std::log2 (out / expectedHz) : 9999;
    const bool ok = ! bad && std::abs (cents) < 15 && peak < 2.0f;
    if (! ok) ++failures;
    std::printf ("[%s] %-36s sr=%6.0f in=%7.2fHz out=%7.2fHz expected=%7.2fHz err=%+6.1fc latency=%dsmp\n",
                 ok ? "PASS" : "FAIL", name, sr, inHz, out, expectedHz, cents, e.getLatencySamples());
}

int main()
{
    // Startup must wait for a complete analysis window, and a changing harmonic
    // balance must not make one sustained 110 Hz voice alternate by an octave.
    {
        constexpr double sr = 44100.0;
        YinPitchDetector detector;
        detector.prepare (sr, 60.0f, 1100.0f);
        double phase = 0.0;
        double firstEstimateSeconds = -1.0;
        int badOctaveFrames = 0, validFrames = 0;
        const size_t count = (size_t) (sr * 1.0);
        for (size_t i = 0; i < count; ++i)
        {
            phase += 2.0 * kPi * 110.0 / sr;
            const bool bright = ((i / (size_t) (sr * 0.005)) & 1u) == 0;
            const float x = (float) (0.08 * std::sin (phase)
                                   + (bright ? 1.0 : 0.15) * std::sin (2.0 * phase)
                                   + 0.22 * std::sin (3.0 * phase));
            if (detector.pushSample (x))
            {
                if (firstEstimateSeconds < 0.0)
                    firstEstimateSeconds = (double) i / sr;
                if (detector.getConfidence() >= 0.62f && detector.getFrequency() > 0.0f)
                {
                    ++validFrames;
                    if (detector.getFrequency() < 100.0f || detector.getFrequency() > 120.0f)
                        ++badOctaveFrames;
                }
            }
        }
        const bool startupOk = firstEstimateSeconds >= 0.049 && firstEstimateSeconds <= 0.065;
        const bool octaveOk = validFrames > 100 && badOctaveFrames == 0;
        if (! startupOk) ++failures;
        if (! octaveOk) ++failures;
        std::printf ("[%s] YIN waits for a full startup window (first %.1f ms)\n",
                     startupOk ? "PASS" : "FAIL", firstEstimateSeconds * 1000.0);
        std::printf ("[%s] YIN holds one octave through changing harmonics (%d/%d unstable frames)\n",
                     octaveOk ? "PASS" : "FAIL", badOctaveFrames, validFrames);
    }

    // Harmonic-dominant fundamentals must not be mistaken for their second harmonic.
    for (double sr : { 44100.0, 48000.0, 96000.0 })
        for (double hz : { 110.0, 150.0, 220.0, 350.0 })
        {
            const float detected = measureHarmonicDominant (sr, hz);
            const double cents = detected > 0.0f ? 1200.0 * std::log2 (detected / hz) : 9999.0;
            const bool ok = std::abs (cents) < 25.0;
            if (! ok) ++failures;
            std::printf ("[%s] YIN harmonic-dominant %.0fHz sr=%.0f -> %.2fHz (%+.1fc)\n",
                         ok ? "PASS" : "FAIL", hz, sr, detected, cents);
        }

    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {
        TuneSettings chrom; chrom.scale = ScaleQuantizer::Chromatic;
        run ("Chromatic 228Hz -> A#3", sr, 228, chrom, 233.08);

        TuneSettings cmaj; cmaj.scale = ScaleQuantizer::Major;
        run ("C Major 228Hz -> A3", sr, 228, cmaj, 220.0);
        run ("C Major male 105Hz -> A2", sr, 105, cmaj, 110.0);
        run ("C Major female 505Hz -> B4", sr, 505, cmaj, 493.88);

        TuneSettings fast = cmaj; fast.retuneMs = 0.0f;
        run ("Retune 0ms 228Hz -> A3", sr, 228, fast, 220.0);

        TuneSettings byp = cmaj; byp.bypass = true;
        run ("Bypass keeps 228Hz", sr, 228, byp, 228.0);

        TuneSettings a432 = cmaj; a432.a4 = 432.0f;
        run ("A4=432 220Hz -> A3@432", sr, 220, a432, 216.0);

        TuneSettings dmin; dmin.key = 2; dmin.scale = ScaleQuantizer::Minor; // D minor: A# allowed
        run ("D Minor 228Hz -> A#3", sr, 228, dmin, 233.08);

        TuneSettings man; man.scale = ScaleQuantizer::Manual; man.manualNotes.fill (false); man.manualNotes[7] = true;
        run ("Allowed notes (only G) -> G3", sr, 228, man, 196.0);

        TuneSettings hum = cmaj; hum.humanize = 1.0f;
        run ("Humanize 100% + vibrato -> A3", sr, 228, hum, 220.0, 30.0);

        TuneSettings ebmaj; ebmaj.key = 3; ebmaj.scale = ScaleQuantizer::Major; // Eb major: G, Ab, Bb
        run ("Eb Major 228Hz -> Bb3", sr, 228, ebmaj, 233.08);
        TuneSettings ebmin; ebmin.key = 3; ebmin.scale = ScaleQuantizer::Minor;  // Eb minor: Ab, Bb
        run ("Eb Minor 200Hz -> Ab3", sr, 200, ebmin, 207.65);
        TuneSettings dor; dor.key = 2; dor.scale = ScaleQuantizer::Dorian;       // D dorian = C major notes
        run ("D Dorian 228Hz -> A3", sr, 228, dor, 220.0);

        TuneSettings half = cmaj; half.amount = 0.5f;
        run ("Amount 50% 228Hz -> ~224Hz", sr, 228, half, 223.96);
        TuneSettings fmt = cmaj; fmt.formantSt = 4.0f;
        run ("Formant +4st keeps pitch A3", sr, 228, fmt, 220.0);
        TuneSettings mono = cmaj; mono.monitor = 1;
        run ("Monitor Original keeps 228Hz", sr, 228, mono, 228.0);
        TuneSettings gain = cmaj; gain.inGainDb = -12.0f; gain.outGainDb = 6.0f;
        run ("Gains + quiet input -> A3", sr, 228, gain, 220.0);
        TuneSettings tenor = cmaj; tenor.range = 2;
        run ("Range Tenor 228Hz -> A3", sr, 228, tenor, 220.0);

        TuneSettings flex = cmaj; flex.flexTune = 1.0f;
        run ("Flex 100% near note 222Hz -> ~A3", sr, 222, flex, 221.7); // 15c off -> 30% kept
        run ("Flex 100% far bend 233Hz kept", sr, 233.08, flex, 233.08);
    }

    // continuity: 30 ms gap inside a phrase must not cut the voice after it
    {
        const double sr = 48000;
        TuneEngine e; TuneSettings cm; e.prepare (sr, 2); e.setSettings (cm);
        auto L = makeVoice (sr, 228, 1.5, 0);
        for (size_t i = (size_t) (sr * 0.70); i < (size_t) (sr * 0.73); ++i) L[i] = 0.0f;
        auto R = L; auto in = L;
        for (size_t off = 0; off < L.size(); off += 256)
        {
            const int n = (int) std::min<size_t> (256, L.size() - off);
            float* ch[2] = { L.data() + off, R.data() + off };
            e.process (ch, 2, n);
        }
        const size_t lat = (size_t) e.getLatencySamples();
        auto rms = [] (const std::vector<float>& v, size_t a, size_t b) { double s = 0; for (size_t i = a; i < b; ++i) s += v[i] * v[i]; return std::sqrt (s / (b - a)); };
        double worst = 1e9;
        for (size_t t = (size_t) (sr * 0.74); t < (size_t) (sr * 1.2); t += (size_t) (sr * 0.01))
            worst = std::min (worst, rms (L, t + lat, t + lat + (size_t) (sr * 0.01)) / rms (in, t, t + (size_t) (sr * 0.01)));
        const bool ok = worst > 0.6;
        if (! ok) ++failures;
        std::printf ("[%s] Continuity after 30ms gap: min level ratio %.2f\n", ok ? "PASS" : "FAIL", worst);
    }

    // Confidence gating: one weak harmonic/noisy frame must not retarget the singer;
    // a genuine new note is accepted after five consecutive trusted detector hops.
    {
        PitchCorrector corrector;
        corrector.prepare (48000.0);
        std::array<bool, 12> chromatic {};
        chromatic.fill (true);
        corrector.setMask (chromatic);
        CorrectorParams params;
        params.speedMs = 0.0f;
        corrector.setParameters (params);
        corrector.onPitchEstimate (220.0f, 0.98f, 0.005);
        const int initialTarget = corrector.getTargetMidi();
        corrector.onPitchEstimate (277.18f, 0.30f, 0.005); // deliberately unreliable frame
        const bool rejectedWeakFrame = initialTarget == 57 && corrector.getTargetMidi() == 57;
        for (int i = 0; i < 11; ++i)
            corrector.onPitchEstimate (277.18f, 0.98f, 0.005); // minimum dwell + candidate confirmation
        const bool heldDuringConfirmation = corrector.getTargetMidi() == 57;
        corrector.onPitchEstimate (277.18f, 0.98f, 0.005); // final trusted hop commits
        const bool acceptedStrongFrame = corrector.getTargetMidi() == 61;
        if (! rejectedWeakFrame) ++failures;
        if (! heldDuringConfirmation) ++failures;
        if (! acceptedStrongFrame) ++failures;
        std::printf ("[%s] Weak pitch frame cannot change target note\n", rejectedWeakFrame ? "PASS" : "FAIL");
        std::printf ("[%s] Target stays locked during confirmation\n", heldDuringConfirmation ? "PASS" : "FAIL");
        std::printf ("[%s] Confirmed high-confidence new note is accepted\n", acceptedStrongFrame ? "PASS" : "FAIL");
    }

    // key detection: sing A, C#, E (A major triad) -> A major
    std::array<float, 12> h {}; h[9] = 3; h[1] = 2; h[4] = 2; h[11] = 1; h[2] = 1;
    int key = -1, scale = -1;
    TuneEngine::estimateKey (h, key, scale);
    const bool keyOk = key == 9 && scale == 1;
    if (! keyOk) ++failures;
    {
        std::array<float, 12> eb {}; // Eb major melody material
        eb[3] = 4; eb[5] = 2; eb[7] = 3; eb[8] = 1.5f; eb[10] = 3.5f; eb[0] = 1.5f; eb[2] = 1;
        const auto r = TuneEngine::estimateKey (eb);
        const bool ok1 = r.key == 3 && r.scale == 1 && r.reliable;
        std::array<float, 12> little {}; little[9] = 0.6f; little[4] = 0.3f;
        const auto r2 = TuneEngine::estimateKey (little);
        const bool ok2 = ! r2.reliable;
        if (! ok1) ++failures;
        if (! ok2) ++failures;
        std::printf ("[%s] Auto Key Eb major -> key=%d scale=%d conf=%.2f\n", ok1 ? "PASS" : "FAIL", r.key, r.scale, r.confidence);
        std::printf ("[%s] Auto Key little data flagged low confidence (conf=%.2f)\n", ok2 ? "PASS" : "FAIL", r2.confidence);
    }
    std::printf ("[%s] Key detection A major triad -> key=%d scale=%d\n", keyOk ? "PASS" : "FAIL", key, scale);

    // Minor-key melodies must not be mistaken for their relative major.
    {
        std::array<float, 12> amin {};
        amin[9] = 5.0f; amin[0] = 3.0f; amin[4] = 4.0f;
        amin[7] = 3.0f; amin[2] = 2.0f; amin[5] = 2.0f; amin[10] = 2.0f;
        const auto r = TuneEngine::estimateKey (amin);
        const bool ok = r.key == 9 && r.scale == 2 && r.reliable;
        if (! ok) ++failures;
        std::printf ("[%s] Auto Key A minor -> key=%d scale=%d confidence=%.2f alt=%d/%d\n",
                     ok ? "PASS" : "FAIL", r.key, r.scale, r.confidence, r.altKey, r.altScale);
    }
    {
        std::array<float, 12> dmin {};
        dmin[2] = 5.0f; dmin[5] = 4.0f; dmin[9] = 4.0f;
        dmin[0] = 3.0f; dmin[7] = 3.0f; dmin[10] = 2.0f; dmin[3] = 2.0f;
        const auto r = TuneEngine::estimateKey (dmin);
        const bool ok = r.key == 2 && r.scale == 2 && r.reliable;
        if (! ok) ++failures;
        std::printf ("[%s] Auto Key D minor -> key=%d scale=%d confidence=%.2f\n",
                     ok ? "PASS" : "FAIL", r.key, r.scale, r.confidence);
    }
    {
        std::array<float, 12> noise {};
        noise.fill (1.0f);
        const auto r = TuneEngine::estimateKey (noise);
        const bool ok = ! r.reliable;
        if (! ok) ++failures;
        std::printf ("[%s] Auto Key chromatic/no tonal centre rejected\n", ok ? "PASS" : "FAIL");
    }
    // End-to-end AUTO KEY: analyse an actual monophonic A-minor vocal-like
    // sequence through the live detector/histogram path, not only a hand-made histogram.
    {
        const double sr = 48000.0;
        TuneEngine keyEngine;
        TuneSettings listen; listen.bypass = true; listen.scale = ScaleQuantizer::Chromatic;
        keyEngine.prepare (sr, 1);
        keyEngine.setSettings (listen);
        std::vector<float> sequence;
        for (double hz : { 220.0, 261.63, 329.63, 196.0, 246.94, 293.66, 349.23, 220.0, 329.63 })
        {
            auto note = makeVoice (sr, hz, 0.72, 18.0);
            sequence.insert (sequence.end(), note.begin(), note.end());
        }
        for (size_t off = 0; off < sequence.size(); off += 256)
        {
            const int n = (int) std::min<size_t> (256, sequence.size() - off);
            float* ch[1] = { sequence.data() + off };
            keyEngine.process (ch, 1, n);
        }
        const auto r = TuneEngine::estimateKey (keyEngine.getNoteHistogram());
        const bool ok = r.key == 9 && r.scale == 2 && r.reliable;
        if (! ok) ++failures;
        std::printf ("[%s] AUTO KEY live YIN histogram -> A minor (key=%d scale=%d conf=%.2f, %.1fs)\n",
                     ok ? "PASS" : "FAIL", r.key, r.scale, r.confidence, r.seconds);
    }

    std::printf (failures == 0 ? "\nALL TESTS PASSED\n" : "\n%d TEST(S) FAILED\n", failures);
    return failures == 0 ? 0 : 1;
}
