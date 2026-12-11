#include "../Source/DSP/TuneEngine.h"
#include <array>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <new>

namespace
{
std::atomic<bool> trackAllocations { false };
std::atomic<int> allocationCount { 0 };
}

void* operator new (std::size_t size)
{
    if (trackAllocations.load (std::memory_order_relaxed))
        allocationCount.fetch_add (1, std::memory_order_relaxed);
    if (void* p = std::malloc (size == 0 ? 1 : size)) return p;
    throw std::bad_alloc();
}

void* operator new[] (std::size_t size)
{
    if (trackAllocations.load (std::memory_order_relaxed))
        allocationCount.fetch_add (1, std::memory_order_relaxed);
    if (void* p = std::malloc (size == 0 ? 1 : size)) return p;
    throw std::bad_alloc();
}

void operator delete (void* p) noexcept { std::free (p); }
void operator delete[] (void* p) noexcept { std::free (p); }
void operator delete (void* p, std::size_t) noexcept { std::free (p); }
void operator delete[] (void* p, std::size_t) noexcept { std::free (p); }

int main()
{
    constexpr std::array<int, 9> blockSizes { 1, 17, 32, 64, 127, 256, 512, 1024, 2048 };
    aura::TuneEngine engine;
    engine.prepare (48000.0, 2); // all DSP storage must be allocated before RT tracking

    aura::TuneSettings settings;
    settings.key = 0;
    settings.scale = aura::ScaleQuantizer::Major;
    settings.range = 6;

    std::array<float, 2048> left {}, right {};
    float* channels[] { left.data(), right.data() };
    double phase = 0.0;
    const double phaseStep = 2.0 * 3.14159265358979323846 * 220.0 / 48000.0;

    // Start tracking before the FIRST setSettings call: this catches accidental
    // lazy/static heap construction as well as allocations in the DSP block path.
    allocationCount.store (0, std::memory_order_relaxed);
    trackAllocations.store (true, std::memory_order_release);
    for (int repeat = 0; repeat < 8; ++repeat)
    {
        if (repeat == 0)
            engine.resetForLicenseTransition(); // reset edge must also stay allocation-free
        for (int block : blockSizes)
        {
            for (int i = 0; i < block; ++i)
            {
                const float sample = 0.2f * (float) std::sin (phase);
                phase += phaseStep;
                left[(size_t) i] = sample;
                right[(size_t) i] = sample;
            }
            engine.setSettings (settings);
            engine.process (channels, 2, block);
            engine.processDry (channels, 2, block);
        }
    }
    trackAllocations.store (false, std::memory_order_release);

    const int allocs = allocationCount.load (std::memory_order_relaxed);
    if (allocs != 0)
    {
        std::printf ("[FAIL] Real-time DSP allocated %d time(s) after prepareToPlay\n", allocs);
        return 1;
    }
    std::printf ("[PASS] No heap allocations after prepareToPlay across variable blocks\n");

    // Host-reported latency must equal the actual impulse delay of the dry path.
    aura::TuneEngine latencyEngine;
    latencyEngine.prepare (48000.0, 1);
    settings.bypass = true;
    latencyEngine.setSettings (settings);
    std::array<float, 2048> impulse {};
    impulse[0] = 1.0f;
    float* mono[] { impulse.data() };
    latencyEngine.process (mono, 1, (int) impulse.size());

    int firstNonZero = -1;
    for (int i = 0; i < (int) impulse.size(); ++i)
        if (std::abs (impulse[(size_t) i]) > 0.5f) { firstNonZero = i; break; }

    const int reportedLatency = latencyEngine.getLatencySamples();
    if (firstNonZero != reportedLatency)
    {
        std::printf ("[FAIL] Reported latency %d samples, measured processed bypass delay %d samples\n",
                     reportedLatency, firstNonZero);
        return 2;
    }

    aura::TuneEngine unlicensedEngine;
    unlicensedEngine.prepare (48000.0, 1);
    std::array<float, 2048> dryImpulse {};
    dryImpulse[0] = 1.0f;
    float* dryMono[] { dryImpulse.data() };
    unlicensedEngine.processDry (dryMono, 1, (int) dryImpulse.size());
    int dryFirstNonZero = -1;
    for (int i = 0; i < (int) dryImpulse.size(); ++i)
        if (std::abs (dryImpulse[(size_t) i]) > 0.5f) { dryFirstNonZero = i; break; }
    if (dryFirstNonZero != reportedLatency)
    {
        std::printf ("[FAIL] Unlicensed dry path delay %d does not match reported %d samples\n",
                     dryFirstNonZero, reportedLatency);
        return 3;
    }

    std::printf ("[PASS] Host latency equals processed and unlicensed dry impulse delays: %d samples (%.2f ms at 48 kHz)\n",
                 reportedLatency, 1000.0 * reportedLatency / 48000.0);

    // Switching from the continuously-running dry path back to the processed
    // path must not create a discontinuity while the PSOLA lookahead refills.
    aura::TuneEngine transitionEngine;
    transitionEngine.prepare (48000.0, 1);
    aura::TuneSettings transitionSettings;
    transitionSettings.bypass = true;
    transitionEngine.setSettings (transitionSettings);
    std::array<float, 512> blockData {};
    float* transitionMono[] { blockData.data() };
    double transitionPhase = 0.0;
    const double transitionStep = 2.0 * 3.14159265358979323846 * 220.0 / 48000.0;
    auto fillTone = [&] (int n)
    {
        for (int i = 0; i < n; ++i)
        {
            blockData[(size_t) i] = 0.2f * (float) std::sin (transitionPhase);
            transitionPhase += transitionStep;
        }
    };
    for (int i = 0; i < 12; ++i)
    {
        fillTone ((int) blockData.size());
        transitionEngine.process (transitionMono, 1, (int) blockData.size());
    }
    fillTone ((int) blockData.size());
    transitionEngine.processDry (transitionMono, 1, (int) blockData.size());
    const float previousOutput = blockData.back();

    transitionEngine.resetForLicenseTransition();
    transitionEngine.setSettings (transitionSettings);
    fillTone ((int) blockData.size());
    transitionEngine.process (transitionMono, 1, (int) blockData.size());
    const float transitionStepSize = std::abs (blockData.front() - previousOutput);
    if (transitionStepSize > 0.02f)
    {
        std::printf ("[FAIL] License transition discontinuity %.5f exceeds 0.02\n", transitionStepSize);
        return 4;
    }
    std::printf ("[PASS] License transition keeps dry audio continuous (boundary step %.5f)\n", transitionStepSize);

    constexpr std::array<double, 4> sampleRates { 44100.0, 48000.0, 88200.0, 96000.0 };
    constexpr std::array<int, 8> testedBlocks { 16, 32, 64, 128, 256, 512, 1024, 2048 };
    for (const double sampleRate : sampleRates)
    {
        aura::TuneEngine gridEngine;
        gridEngine.prepare (sampleRate, 2);

        aura::TuneEngine latencyGridEngine;
        latencyGridEngine.prepare (sampleRate, 1);
        std::array<float, 8192> impulse {};
        impulse[0] = 1.0f;
        float* impulseChannel[] { impulse.data() };
        latencyGridEngine.processDry (impulseChannel, 1, (int) impulse.size());
        int measuredLatency = -1;
        for (int i = 0; i < (int) impulse.size(); ++i)
            if (std::abs (impulse[(size_t) i]) > 0.5f) { measuredLatency = i; break; }

        if (measuredLatency != latencyGridEngine.getLatencySamples())
        {
            std::printf ("[FAIL] Dry impulse latency at %.0f Hz: reported %d, measured %d\n",
                         sampleRate, latencyGridEngine.getLatencySamples(), measuredLatency);
            return 5;
        }

        aura::TuneSettings gridSettings;
        gridSettings.scale = aura::ScaleQuantizer::Chromatic;
        gridSettings.retuneMs = 0.0f;
        gridSettings.transitionMs = 0.0f;

        std::array<float, 2048> gridLeft {}, gridRight {};
        float* gridChannels[] { gridLeft.data(), gridRight.data() };
        double phase = 0.0;
        const double phaseStep = 2.0 * 3.14159265358979323846 * 228.0 / sampleRate;
        float previousInput = 0.0f, previousOutput = 0.0f;
        double maxInputStep = 0.0, maxOutputStep = 0.0, maxStereoDifference = 0.0;
        bool finite = true;
        bool unclipped = true;

        allocationCount.store (0, std::memory_order_relaxed);
        trackAllocations.store (true, std::memory_order_release);
        for (int repeat = 0; repeat < 4; ++repeat)
            for (const int blockSize : testedBlocks)
            {
                for (int i = 0; i < blockSize; ++i)
                {
                    const float sample = 0.2f * (float) std::sin (phase);
                    phase += phaseStep;
                    if (repeat != 0 || blockSize != testedBlocks.front() || i != 0)
                        maxInputStep = std::max (maxInputStep, (double) std::abs (sample - previousInput));
                    previousInput = sample;
                    gridLeft[(size_t) i] = sample;
                    gridRight[(size_t) i] = sample;
                }

                gridEngine.setSettings (gridSettings);
                gridEngine.process (gridChannels, 2, blockSize);
                for (int i = 0; i < blockSize; ++i)
                {
                    const float left = gridLeft[(size_t) i];
                    const float right = gridRight[(size_t) i];
                    finite = finite && std::isfinite (left) && std::isfinite (right);
                    unclipped = unclipped && std::abs (left) < 1.0f && std::abs (right) < 1.0f;
                    maxStereoDifference = std::max (maxStereoDifference, (double) std::abs (left - right));
                    if (repeat != 0 || blockSize != testedBlocks.front() || i != 0)
                        maxOutputStep = std::max (maxOutputStep, (double) std::abs (left - previousOutput));
                    previousOutput = left;
                }
            }
        trackAllocations.store (false, std::memory_order_release);

        const int gridAllocations = allocationCount.load (std::memory_order_relaxed);
        const bool continuous = maxInputStep > 0.0 && maxOutputStep <= maxInputStep * 3.0;
        if (gridAllocations != 0 || ! finite || ! unclipped || ! continuous || maxStereoDifference > 1.0e-6)
        {
            std::printf ("[FAIL] Buffer/sample-rate grid %.0f Hz: alloc=%d finite=%d unclipped=%d continuous=%d stereoDiff=%.7f inputStep=%.5f outputStep=%.5f\n",
                         sampleRate, gridAllocations, finite ? 1 : 0, unclipped ? 1 : 0,
                         continuous ? 1 : 0, maxStereoDifference, maxInputStep, maxOutputStep);
            return 6;
        }

        std::printf ("[PASS] Buffers 16..2048 at %.0f Hz: no allocations, finite unclipped output, stereo aligned, max step %.3f x input; impulse latency %d samples\n",
                     sampleRate, maxOutputStep / maxInputStep, measuredLatency);
    }

    return 0;
}
