#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include <array>
#include "Parameters.h"
#include "DSP/TuneEngine.h"
#include "Licensing/LicenseManager.h"

class AutoTune007Processor : public juce::AudioProcessor
{
public:
    AutoTune007Processor();
    ~AutoTune007Processor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    juce::AudioProcessorParameter* getBypassParameter() const override { return apvts.getParameter (ParamIDs::bypass); }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    /** Key detection: GUI starts listening, then asks for the estimate. */
    void startKeyListening() { keyListening.store (true); clearHistogram.store (true); }
    void stopKeyListening() noexcept { keyListening.store (false); }
    bool isKeyListening() const noexcept { return keyListening.load(); }
    void getDetectedKey (int& key, int& scale) const;
    aura::KeyEstimate getKeyEstimate() const;
    aura::KeyEstimate getRecentKeyEstimate() const;
    float getMonophonyRatio() const { return telemetry.monophony.load(); }

    juce::AudioProcessorValueTreeState apvts;
    LicenseManager& getLicenseManager() noexcept { return license; }
    bool isLicenseActive() const noexcept { return license.isActive(); }


    struct Telemetry
    {
        std::atomic<float> clarity { 0.0f }, monophony { 1.0f };
        std::atomic<float> hz { 0.0f }, midi { 0.0f }, cents { 0.0f }, inPeak { 0.0f }, outPeak { 0.0f };
        std::atomic<int> target { -1 }, maskBits { 0xFFF };
        std::atomic<bool> voiced { false };
        std::array<std::atomic<float>, 12> histogram {}, recent {};
        std::atomic<int> midiBits { 0 };
    } telemetry;

private:
    aura::TuneEngine engine;
    LicenseManager license;
    std::atomic<bool> clearHistogram { false }, keyListening { false };
    std::atomic<float>* pBypass = nullptr, *pKey = nullptr, *pScale = nullptr, *pRetune = nullptr,
                      * pHumanize = nullptr, *pFlex = nullptr, *pA4 = nullptr, *pTransition = nullptr, *pAmount = nullptr,
                      * pVibrato = nullptr, *pFormant = nullptr, *pRange = nullptr, *pInGain = nullptr, *pOutGain = nullptr,
                      * pMonitor = nullptr, *pCorrection = nullptr, *pTolCents = nullptr, *pTolTime = nullptr,
                      * pVibOn = nullptr, *pFormantMode = nullptr, *pMix = nullptr, *pMidi = nullptr;
    std::array<int, 12> midiHeld {};
    std::array<std::atomic<float>*, 12> pNotes {};

    static_assert (std::atomic<bool>::is_always_lock_free, "Audio-thread licence flag must be lock-free");
    static_assert (std::atomic<float>::is_always_lock_free, "Audio-thread float parameters must be lock-free");
    static_assert (std::atomic<int>::is_always_lock_free, "Audio-thread integer telemetry must be lock-free");

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AutoTune007Processor)
};
