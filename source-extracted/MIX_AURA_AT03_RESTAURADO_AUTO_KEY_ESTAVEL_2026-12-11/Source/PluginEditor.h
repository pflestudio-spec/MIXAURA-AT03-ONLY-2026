#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "GUI/LicenseOverlay.h"
#include "GUI/AuraLookAndFeel.h"
#include "GUI/VirtualKeyboard.h"
#include "GUI/LevelMeter.h"
#include "GUI/PitchGraph.h"

class AutoTune007Editor : public juce::AudioProcessorEditor,
                          private juce::Timer
{
public:
    explicit AutoTune007Editor (AutoTune007Processor&);
    ~AutoTune007Editor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
    };
    using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using ComboAtt = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

    void timerCallback() override;
    void setupKnob (Knob&, const juce::String& title, const char* paramId, bool small = false);
    void setupToggle (juce::TextButton&, const char* paramId, std::unique_ptr<ButtonAtt>&);
    juce::Label& makeLabel (juce::Label&, const juce::String& text, bool header = false);
    void setParam (const juce::String& id, float plainValue);
    float getParam (const char* id) const;
    void onKeyboardNote (int pc);
    void onListenKey();
    void onApplyKey();
    void onResetScale();
    void loadPreset (int index);
    void updateKeyReadout();

    AutoTune007Processor& proc;
    LicenseOverlay licenseOverlay;
    AuraLookAndFeel lnf;

    // top bar
    juce::TextButton prevPreset { "<" }, nextPreset { ">" }, bypassButton { "BYPASS" };
    juce::ComboBox presetBox;
    Knob inGain, outGain;

    // correction
    Knob speed, transition, tolCents, tolTime, vibDepth, amount, mix, humanize, flex, formant, a4;
    juce::TextButton correctionButton { "CORRECTION ON" }, vibratoButton { "VIBRATO ON" }, midiButton { "MIDI NOTES" };
    std::unique_ptr<ButtonAtt> bypassAtt, correctionAtt, vibratoAtt, midiAtt;
    juce::ComboBox formantModeBox, scaleBox, monitorBox;
    std::unique_ptr<ComboAtt> formantModeAtt, scaleAtt, monitorAtt;

    // music
    juce::OwnedArray<juce::TextButton> rootButtons, rangeButtons;
    juce::TextButton resetScaleButton { "RESET SCALE" }, listenButton { "AUTO KEY" }, applyKeyButton { "ENVIAR" }, notesToggle { "ESCALA / NOTAS  +" };

    juce::Label hdrCorrection, hdrCharacter, hdrRange, hdrRef, hdrRoot, hdrScale, hdrAutoKey, lblFormant, lblMonitor,
                lblIn, lblNote, lblCents, lblOut, valIn, valNote, valCents, valOut, autoKeyResult, autoKeyInfo, statusLabel;

    PitchGraph graph;
    VirtualKeyboard keyboard;
    LevelMeter inMeter { "IN" }, outMeter { "OUT" };

    bool listening = false, notesExpanded = false;
    int keyTick = 0;
    float inDb = -60.0f, outDb = -60.0f;

    juce::Array<juce::Rectangle<float>> panels;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AutoTune007Editor)
};
