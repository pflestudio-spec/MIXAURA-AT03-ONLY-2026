#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "../PluginProcessor.h"

class LicenseOverlay : public juce::Component
{
public:
    explicit LicenseOverlay (AutoTune007Processor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh();

private:
    AutoTune007Processor& processor;
    juce::Label title, subtitle, emailLabel, statusLabel;
    juce::TextEditor emailInput;
    juce::TextButton requestButton { "SOLICITAR ATIVAÇÃO POR E-MAIL" };
    juce::String lastStatus;
};
