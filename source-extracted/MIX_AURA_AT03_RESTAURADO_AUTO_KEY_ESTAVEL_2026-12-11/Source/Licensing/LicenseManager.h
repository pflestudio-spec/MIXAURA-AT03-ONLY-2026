#pragma once
#include <juce_core/juce_core.h>
#include <atomic>

class LicenseManager
{
public:
    LicenseManager();
    ~LicenseManager();

    bool isActive() const noexcept { return active.load(); }
    bool isBusy() const noexcept { return busy.load(); }
    juce::String getStatus() const;

    void requestCode (juce::String email);
    void checkBuyerCode (juce::String email, juce::String code);
    void activateBuyer (juce::String email, juce::String code);
    void validateCached();

private:
    struct CachedActivation
    {
        juce::String email, token, type;
        juce::int64 validatedAtMs = 0;
    };

    juce::ThreadPool pool { 1 };
    std::atomic<bool> active { false }, busy { false };
    std::atomic<juce::int64> lastValidationAttemptMs { 0 };
    mutable juce::CriticalSection statusLock;
    juce::String status;
    juce::File dataDirectory, activationFile, deviceFile;
    juce::String deviceId;

    void setStatus (const juce::String&);
    juce::String getDeviceId();
    juce::var postJson (const juce::var& payload, bool& networkError);
    bool saveActivation (const CachedActivation&);
    bool loadActivation (CachedActivation&);
    void runAsync (std::function<void()> job);
};
