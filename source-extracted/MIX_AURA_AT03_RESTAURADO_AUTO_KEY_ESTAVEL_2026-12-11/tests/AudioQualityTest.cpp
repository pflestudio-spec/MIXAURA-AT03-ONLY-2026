// Audio quality test for MIX AURA AUTO TUNE: renders synthetic sung phrases through the full engine, measures pitch
// accuracy per note, continuity (no dropouts), clicks and level, and writes before/after WAV files to ./test_audio.
// Synthetic voices are not real singers: these tests prove the DSP behaves correctly, final judgement is by ear.
#include "../Source/DSP/TuneEngine.h"
#include <cstdio>
#include <vector>
#include <cmath>
#include <string>
#include <random>
#include <algorithm>
#include <chrono>
#include <sys/stat.h>
#ifdef _WIN32
 #include <direct.h>
 #define MKDIR(p) _mkdir (p)
#else
 #define MKDIR(p) mkdir (p, 0755)
#endif

using namespace aura;

struct Note { double hz, seconds, vibCents; bool breath; };

static std::vector<float> sing (double sr, const std::vector<Note>& notes, double formantShift = 1.0)
{
    std::vector<float> x;
    double phase = 0.0, f = notes.empty() ? 200 : notes[0].hz;
    std::mt19937 rng (7);
    std::normal_distribution<float> noise (0.0f, 1.0f);
    for (auto& n : notes)
    {
        const size_t len = (size_t) (n.seconds * sr);
        for (size_t i = 0; i < len; ++i)
        {
            const double t = (double) i / sr;
            const double env = std::min (1.0, std::min (t, n.seconds - t) / 0.015); // 15 ms fades (syllables)
            if (n.hz <= 0.0) { x.push_back (n.breath ? 0.02f * noise (rng) * (float) env : 0.0f); continue; }
            f += (n.hz - f) * 0.004; // natural 5-10 ms portamento between notes
            const double fv = f * std::pow (2.0, n.vibCents * std::sin (2 * kPi * 5.5 * t) / 1200.0);
            phase += 2 * kPi * fv / sr;
            double s = 0.0;
            for (int k = 1; k <= 20; ++k)
            {
                const double hk = fv * k / formantShift;
                if (hk * formantShift > sr * 0.45) break;
                const double e = std::exp (-std::pow ((hk - 650) / 300, 2)) + 0.7 * std::exp (-std::pow ((hk - 1100) / 350, 2))
                               + 0.35 * std::exp (-std::pow ((hk - 2600) / 500, 2)) + 0.05;
                s += e * std::sin (phase * k) / std::sqrt ((double) k);
            }
            x.push_back ((float) (0.25 * s * env + 0.003 * noise (rng)));
        }
    }
    return x;
}

static double midiOf (double hz, double a4 = 440.0) { return 69.0 + 12.0 * std::log2 (hz / a4); }

static void writeWav (const std::string& path, const std::vector<float>& x, int sr)
{
    FILE* f = std::fopen (path.c_str(), "wb");
    if (! f) return;
    const uint32_t dataBytes = (uint32_t) x.size() * 2, riff = 36 + dataBytes, fmtLen = 16, rate = (uint32_t) sr, bps = rate * 2;
    const uint16_t pcm = 1, ch = 1, align = 2, bits = 16;
    std::fwrite ("RIFF", 1, 4, f); std::fwrite (&riff, 4, 1, f); std::fwrite ("WAVEfmt ", 1, 8, f);
    std::fwrite (&fmtLen, 4, 1, f); std::fwrite (&pcm, 2, 1, f); std::fwrite (&ch, 2, 1, f); std::fwrite (&rate, 4, 1, f);
    std::fwrite (&bps, 4, 1, f); std::fwrite (&align, 2, 1, f); std::fwrite (&bits, 2, 1, f);
    std::fwrite ("data", 1, 4, f); std::fwrite (&dataBytes, 4, 1, f);
    for (float v : x) { const int16_t s = (int16_t) std::lround (std::clamp (v, -1.0f, 1.0f) * 32767.0f); std::fwrite (&s, 2, 1, f); }
    std::fclose (f);
}

static std::vector<float> render (TuneEngine& e, std::vector<float> x, int block)
{
    std::vector<float> R = x;
    for (size_t off = 0; off < x.size(); off += (size_t) block)
    {
        const int n = (int) std::min<size_t> ((size_t) block, x.size() - off);
        float* ch[2] = { x.data() + off, R.data() + off };
        e.process (ch, 2, n);
    }
    // remove plugin latency so output aligns with input
    const size_t lat = (size_t) e.getLatencySamples();
    std::vector<float> y (x.size(), 0.0f);
    for (size_t i = 0; i + lat < x.size(); ++i) y[i] = x[i + lat];
    return y;
}

/** Median pitch (MIDI) of y in [a, b) seconds, measured with an independent YIN instance. */
static double pitchIn (const std::vector<float>& y, double sr, double a, double b, double* spreadCents = nullptr, double minHz = 60.0)
{
    YinPitchDetector d; d.prepare (sr, (float) minHz);
    const double frameCentre = 1.0 / minHz; // estimate time = centre of the analysis frame (~2 periods of minHz)
    std::vector<double> m;
    for (size_t i = 0; i < y.size(); ++i)
    {
        if (! d.pushSample (y[i])) continue;
        const double tc = (double) i / sr - frameCentre;
        if (tc > a + 0.01 && (double) i / sr < b && d.getFrequency() > 0) m.push_back (midiOf (d.getFrequency()));
    }
    if (m.empty()) return -1;
    auto s = m; std::nth_element (s.begin(), s.begin() + (long) s.size() / 2, s.end());
    const double med = s[s.size() / 2];
    if (spreadCents)
    {
        double acc = 0; for (double v : m) acc += (v - med) * (v - med);
        *spreadCents = std::sqrt (acc / (double) m.size()) * 100.0;
    }
    return med;
}

static double rms (const std::vector<float>& v, size_t a, size_t b)
{
    double s = 0; b = std::min (b, v.size()); if (b <= a) return 0;
    for (size_t i = a; i < b; ++i) s += (double) v[i] * v[i];
    return std::sqrt (s / (double) (b - a));
}

static int failures = 0;
static void check (bool ok, const char* name, const std::string& detail)
{
    if (! ok) ++failures;
    std::printf ("[%s] %-46s %s\n", ok ? "PASS" : "FAIL", name, detail.c_str());
}

/** Continuity: inside sung notes, the 10 ms output level never collapses relative to the input. Clicks: no sample jump
    far larger than anything in the input. */
static void continuity (const char* name, const std::vector<float>& x, const std::vector<float>& y, double sr)
{
    const size_t w = (size_t) (sr * 0.010);
    const double ref = rms (x, 0, x.size()), thr = 0.6 * ref; // "inside a sung note" = clearly above phrase average
    double worst = 1e9, worstAt = 0;
    for (size_t t = (size_t) (sr * 0.3); t + w < x.size() - (size_t) (sr * 0.1); t += w)
    {
        const double rin = rms (x, t, t + w);
        const bool steady = rms (x, t - 2 * w, t - w) > thr && rms (x, t + w, t + 2 * w) > thr;
        if (steady && rin > thr && rms (y, t, t + w) / rin < worst) { worst = rms (y, t, t + w) / rin; worstAt = (double) t / sr; }
    }
    double maxDx = 0, maxDy = 0, stepAt = 0;
    for (size_t i = 1; i + (size_t) (sr * 0.1) < x.size(); ++i) { maxDx = std::max (maxDx, (double) std::abs (x[i] - x[i - 1])); if (std::abs (y[i] - y[i - 1]) > maxDy) { maxDy = std::abs (y[i] - y[i - 1]); stepAt = (double) i / sr; } }
    float peak = 0; for (float v : y) peak = std::max (peak, std::abs (v));
    char buf[160];
    std::snprintf (buf, sizeof buf, "min level %.2f @%.2fs | max step out/in %.2f @%.2fs | peak %.2f", worst, worstAt, maxDy / std::max (maxDx, 1e-9), stepAt, peak);
    check (worst > 0.5 && maxDy < maxDx * 2.5 && peak < 1.0f, name, buf);
}

int main()
{
    MKDIR ("test_audio");
    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {
        const bool writeFiles = sr == 48000.0;
        for (int block : { 64, 512, 2048 })
        {
            // ---- Male phrase in C major: slightly flat, very sharp, fast run, sustained with vibrato, breath gap
            std::vector<Note> male = {
                { 130.0, 0.40, 0, false },  // C3 -15c
                { 158.0, 0.30, 0, false },  // D#3 +29c, not in C major -> E3 (very out of tune)
                { 0.0,   0.06, 0, true },   // breath
                { 176.0, 0.12, 0, false },  // fast run F3 (+10c)
                { 195.0, 0.12, 0, false },  // G3 (-8c)
                { 222.0, 0.12, 0, false },  // A3 (+16c)
                { 196.0, 1.00, 35, false }, // sustained G3 with vibrato
            };
            TuneEngine e; e.prepare (sr, 2);
            TuneSettings s; s.key = 0; s.scale = ScaleQuantizer::Major; s.retuneMs = 15; s.transitionMs = 30; s.range = 3 - 1; // Tenor
            e.setSettings (s);
            auto x = sing (sr, male);
            auto y = render (e, x, block);
            char nm[96];
            std::snprintf (nm, sizeof nm, "Male phrase continuity sr=%.0f blk=%d", sr, block);
            continuity (nm, x, y, sr);
            if (block == 512)
            {
                const double expect[] = { 48, 52, -1, 53, 55, 57, 55 };
                double t = 0; std::string res; bool ok = true;
                for (size_t i = 0; i < male.size(); ++i)
                {
                    const double a = t; t += male[i].seconds;
                    if (expect[i] < 0) continue;
                    // Measure after the 30 ms note glide plus detector/debounce settling; do not grade a note mid-transition.
                    const double got = pitchIn (y, sr, a + std::min (0.075, male[i].seconds * 0.62), t - 0.005, nullptr, 110.0);
                    const double err = (got - expect[i]) * 100;
                    ok = ok && std::abs (err) < 20;
                    char b[32]; std::snprintf (b, sizeof b, "%+.0fc ", err); res += b;
                }
                std::snprintf (nm, sizeof nm, "Male phrase notes in C major sr=%.0f", sr);
                check (ok, nm, "errors: " + res);
                if (writeFiles) { writeWav ("test_audio/male_phrase_INPUT.wav", x, (int) sr); writeWav ("test_audio/male_phrase_TUNED.wav", y, (int) sr); }
            }
        }

        // ---- Female phrase in Eb major, high notes
        {
            std::vector<Note> fem = { { 305.0, 0.35, 0, false }, { 345.0, 0.35, 0, false }, { 0.0, 0.05, 0, false },
                                      { 405.0, 0.30, 0, false }, { 455.0, 0.25, 0, false }, { 640.0, 0.30, 0, false }, { 940.0, 0.6, 25, false } };
            TuneEngine e; e.prepare (sr, 2);
            TuneSettings s; s.key = 3; s.scale = ScaleQuantizer::Major; s.retuneMs = 10; s.range = 5; // Soprano
            e.setSettings (s);
            auto x = sing (sr, fem, 1.15);
            auto y = render (e, x, 256);
            const double expect[] = { 63, 65, -1, 67, 70, 75, 82 }; // Eb4 F4 - G4 Bb4 Eb5 Bb5
            double t = 0; std::string res; bool ok = true;
            for (size_t i = 0; i < fem.size(); ++i)
            {
                const double a = t; t += fem[i].seconds;
                if (expect[i] < 0) continue;
                const double got = pitchIn (y, sr, a + 0.05, t - 0.005, nullptr, 250.0);
                const double err = (got - expect[i]) * 100; ok = ok && std::abs (err) < 20;
                char b[32]; std::snprintf (b, sizeof b, "%+.0fc ", err); res += b;
            }
            char nm[96]; std::snprintf (nm, sizeof nm, "Female phrase Eb major (to Bb5) sr=%.0f", sr);
            check (ok, nm, "errors: " + res);
            std::snprintf (nm, sizeof nm, "Female phrase continuity sr=%.0f", sr);
            continuity (nm, x, y, sr);
            if (sr == 48000.0) { writeWav ("test_audio/female_phrase_INPUT.wav", x, (int) sr); writeWav ("test_audio/female_phrase_TUNED.wav", y, (int) sr); }
        }

        // ---- Low E2 and high A5 in Generic range
        for (double hz : { 84.0, 870.0 })
        {
            TuneEngine e; e.prepare (sr, 2); TuneSettings s; s.scale = ScaleQuantizer::Chromatic; s.range = 6; e.setSettings (s);
            auto y = render (e, sing (sr, { { hz, 1.2, 0, false } }), 512);
            const double target = std::round (midiOf (hz)), got = pitchIn (y, sr, 0.5, 1.15);
            char nm[64], d[64]; std::snprintf (nm, sizeof nm, "Extreme note %.0f Hz sr=%.0f", hz, sr);
            std::snprintf (d, sizeof d, "err %+.1fc", (got - target) * 100);
            check (std::abs (got - target) * 100 < 15, nm, d);
        }
    }

    const double sr = 48000.0;
    // ---- All 12 chromatic notes, 35 cents sharp -> each corrected to itself
    {
        std::string res; bool ok = true;
        for (int pc = 0; pc < 12; ++pc)
        {
            TuneEngine e; e.prepare (sr, 2); TuneSettings s; s.scale = ScaleQuantizer::Chromatic; e.setSettings (s);
            const double hz = 440.0 * std::pow (2.0, ((57 + pc) - 69 + 0.35) / 12.0);
            const double got = pitchIn (render (e, sing (sr, { { hz, 1.0, 0, false } }), 512), sr, 0.5, 0.95);
            const double err = (got - (57 + pc)) * 100; ok = ok && std::abs (err) < 10;
            char b[16]; std::snprintf (b, sizeof b, "%+.0f ", err); res += b;
        }
        check (ok, "All 12 notes (C..B, +35c) corrected", "cents: " + res);
    }

    auto single = [&] (TuneSettings s, double hz, double vib, double* spread)
    {
        TuneEngine e; e.prepare (sr, 2); e.setSettings (s);
        return pitchIn (render (e, sing (sr, { { hz, 1.6, vib, false } }), 512), sr, 0.6, 1.55, spread);
    };
    TuneSettings c; c.scale = ScaleQuantizer::Major;
    char d[128];

    { const double g = single (c, 220.0, 0, nullptr); std::snprintf (d, sizeof d, "err %+.1fc", (g - 57) * 100); check (std::abs (g - 57) * 100 < 5, "In-tune voice stays in tune (A3)", d); }
    { TuneSettings s = c; s.correction = false; const double g = single (s, 228.0, 0, nullptr);
      std::snprintf (d, sizeof d, "out %.2f (in %.2f)", g, midiOf (228)); check (std::abs (g - midiOf (228)) * 100 < 5, "Correction OFF passes voice", d); }
    { TuneSettings s = c; s.toleranceCents = 30; const double g = single (s, 222.0, 0, nullptr);
      std::snprintf (d, sizeof d, "out %.2f (in %.2f)", g, midiOf (222)); check (std::abs (g - midiOf (222)) * 100 < 5, "Tolerance 30c leaves +16c note", d); }
    { TuneSettings s = c; s.toleranceCents = 30; const double g = single (s, 228.0, 0, nullptr);
      std::snprintf (d, sizeof d, "err %+.1fc", (g - 57) * 100); check (std::abs (g - 57) * 100 < 8, "Tolerance 30c still fixes +62c note", d); }
    {
        double sOff = 0, sOn = 0, sIn = 0, sDeep = 0;
        TuneSettings off = c; off.vibratoOn = false; off.retuneMs = 5; single (off, 220.0, 40, &sOff);
        TuneSettings on = c; on.vibratoOn = true; on.vibrato = 1.0f; on.retuneMs = 5; single (on, 220.0, 40, &sOn);
        TuneSettings deep = on; deep.vibrato = 1.6f; single (deep, 220.0, 40, &sDeep);
        TuneSettings byp = c; byp.bypass = true; single (byp, 220.0, 40, &sIn);
        std::snprintf (d, sizeof d, "spread in %.1fc | OFF %.1fc | ON100 %.1fc | ON160 %.1fc", sIn, sOff, sOn, sDeep);
        check (sOff < sIn * 0.5 && std::abs (sOn - sIn) < sIn * 0.3 && sDeep > sOn * 1.3, "Vibrato OFF flattens / ON keeps / Depth scales", d);
    }
    {   // vibrato must not be heard as a wrong note: wide vibrato around A3, centre stays A3
        TuneSettings s = c; s.vibrato = 1.0f; const double g = single (s, 220.0, 70, nullptr);
        std::snprintf (d, sizeof d, "centre err %+.1fc", (g - 57) * 100); check (std::abs (g - 57) * 100 < 12, "Wide vibrato (70c) keeps the note centre", d);
    }
    {   // Tolerance time: 120 ms notes pass untouched when tolerance time is 250 ms
        TuneSettings s = c; s.toleranceMs = 250; s.retuneMs = 5;
        TuneEngine e; e.prepare (sr, 2); e.setSettings (s);
        auto y = render (e, sing (sr, { { 228, 0.12, 0, false }, { 0, 0.12, 0, false }, { 228, 0.12, 0, false }, { 0, 0.2, 0, false } }), 512);
        const double g = pitchIn (y, sr, 0.27, 0.35);
        std::snprintf (d, sizeof d, "short note out %.2f (in %.2f)", g, midiOf (228));
        check (std::abs (g - midiOf (228)) * 100 < 15, "Tolerance Time 250ms skips 120ms note", d);
    }
    {   // Mix 0 = dry
        TuneSettings s = c; s.mix = 0.0f; const double g = single (s, 228.0, 0, nullptr);
        std::snprintf (d, sizeof d, "out %.2f", g); check (std::abs (g - midiOf (228)) * 100 < 5, "Mix 0% returns dry voice", d);
    }
    {   // MIDI target notes override the scale
        TuneSettings s = c; s.midiMask = 1 << 7; const double g = single (s, 228.0, 0, nullptr);
        std::snprintf (d, sizeof d, "err vs G3 %+.1fc", (g - 55) * 100); check (std::abs (g - 55) * 100 < 8, "MIDI note G overrides scale", d);
    }
    {   // Formant follows pitch vs preserved: pitch identical either way
        TuneSettings s = c; s.formantMode = 1; const double g = single (s, 228.0, 0, nullptr);
        std::snprintf (d, sizeof d, "err %+.1fc", (g - 57) * 100); check (std::abs (g - 57) * 100 < 8, "Formant 'Follows Pitch' keeps correct pitch", d);
    }
    {   // Unvoiced breath only: no shifting artefacts, level preserved
        TuneEngine e; e.prepare (sr, 2); e.setSettings (c);
        auto x = sing (sr, { { 0, 1.0, 0, true } });
        auto y = render (e, x, 512);
        const double ratio = rms (y, 4800, 43200) / std::max (1e-9, rms (x, 4800, 43200));
        std::snprintf (d, sizeof d, "level ratio %.2f", ratio); check (ratio > 0.7 && ratio < 1.3, "Breath noise passes cleanly", d);

        // Unvoiced material must follow the latency-matched dry path, not be pitch-resynthesised.
        double err = 0.0, ref = 0.0;
        for (size_t i = 9600; i < 43200; ++i)
        {
            const double delta = (double) y[i] - x[i];
            err += delta * delta;
            ref += (double) x[i] * x[i];
        }
        const double relativeError = std::sqrt (err / std::max (ref, 1.0e-12));
        std::snprintf (d, sizeof d, "dry-path relative error %.4f", relativeError);
        check (relativeError < 0.05, "Unvoiced breath stays on dry path", d);
    }
    {   // CPU: real-time factor
        TuneEngine e; e.prepare (sr, 2); e.setSettings (c);
        auto x = sing (sr, { { 196, 10.0, 30, false } });
        const auto t0 = std::chrono::steady_clock::now();
        render (e, x, 512);
        const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::snprintf (d, sizeof d, "10 s stereo in %.3f s -> %.1f%% of one core | latency %.1f ms", secs, secs / 10.0 * 100, e.getLatencySamples() * 1000.0 / sr);
        check (secs < 2.0, "CPU load (stereo, 48 kHz)", d);
    }
    {   // Auto Key: representative material, not a single note
        std::array<float, 12> single1 {}; single1[9] = 6.0f;
        const auto r1 = TuneEngine::estimateKey (single1);
        check (! r1.reliable, "Auto Key: one long note is NOT reported as a key", "conf " + std::to_string (r1.confidence));
        std::array<float, 12> am {}; am[9] = 4; am[0] = 3; am[4] = 3; am[2] = 1.5f; am[11] = 1; am[7] = 1.5f; am[5] = 1;
        const auto r2 = TuneEngine::estimateKey (am);
        check (r2.key == 9 && r2.scale == 2 && r2.reliable, "Auto Key: A minor material -> A minor", "key " + std::to_string (r2.key) + " scale " + std::to_string (r2.scale));

        // Regression from the supplied dry vocal: Ab minor is strongly favoured,
        // but chromatic passing tones reduce the seven-note coverage to ~66.8%.
        // The former 68% hard gate incorrectly refused this otherwise clear result.
        const std::array<float, 12> suppliedVocal {{
            1.66264f, 3.07189f, 0.998669f, 3.19113f, 4.35083f, 1.88775f,
            2.43953f, 3.87285f, 11.937f, 4.27986f, 7.95046f, 4.08882f
        }};
        const auto rv = TuneEngine::estimateKey (suppliedVocal);
        check (rv.key == 8 && rv.scale == 2 && rv.reliable,
               "Auto Key: supplied vocal -> Ab minor confidently accepted",
               "key " + std::to_string (rv.key) + " scale " + std::to_string (rv.scale)
               + " confidence " + std::to_string (rv.confidence)
               + " coverage " + std::to_string (rv.scaleCoverage));
    }

    std::printf (failures == 0 ? "\nALL AUDIO TESTS PASSED (WAV files in ./test_audio)\n" : "\n%d AUDIO TEST(S) FAILED\n", failures);
    return failures == 0 ? 0 : 1;
}
