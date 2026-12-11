#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

namespace ParamIDs
{
inline constexpr const char* bypass     = "bypass";
inline constexpr const char* key        = "key";
inline constexpr const char* scale      = "scale";
inline constexpr const char* retune     = "retuneSpeed";     // Speed
inline constexpr const char* transition = "noteTransition";
inline constexpr const char* amount     = "correctionAmount";
inline constexpr const char* humanize   = "humanize";
inline constexpr const char* vibratoOn  = "vibratoOn";
inline constexpr const char* vibrato    = "vibratoDepth";
inline constexpr const char* correction = "correctionOn";
inline constexpr const char* tolCents   = "toleranceCents";
inline constexpr const char* tolTime    = "toleranceTime";
inline constexpr const char* formantMode= "formantMode";
inline constexpr const char* mix        = "mix";
inline constexpr const char* midiTarget = "midiTarget";
inline constexpr const char* flexTune   = "flexTune";
inline constexpr const char* formant    = "formant";
inline constexpr const char* range      = "range";
inline constexpr const char* a4         = "a4";              // Reference Tuning
inline constexpr const char* inGain     = "inputGain";
inline constexpr const char* outGain    = "outputGain";
inline constexpr const char* monitor    = "monitor";
inline juce::String note (int pc) { return "note" + juce::String (pc); }
} // namespace ParamIDs

inline const juce::StringArray& noteNames()
{
    static const juce::StringArray n { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" };
    return n;
}

/** Order must match aura::ScaleQuantizer::Scale. */
inline const juce::StringArray& scaleNames()
{
    static const juce::StringArray s { "Versatil (12 notas)", "Major", "Minor (Natural)", "Harmonic Minor", "Melodic Minor",
                                       "Dorian", "Phrygian", "Lydian", "Mixolydian", "Locrian",
                                       "Major Pentatonic", "Minor Pentatonic", "Blues", "Whole Tone", "Custom" };
    return s;
}

inline const juce::StringArray& rangeNames()
{
    static const juce::StringArray r { "Bass", "Baritone", "Tenor", "Alto", "Mezzo Soprano", "Soprano", "Generic" };
    return r;
}

inline const juce::StringArray& formantModeNames()
{
    static const juce::StringArray f { "Preserved", "Follows Pitch" };
    return f;
}

inline const juce::StringArray& monitorNames()
{
    static const juce::StringArray m { "Corrigido", "Original", "Delta (correcao)" };
    return m;
}

constexpr int kManualScaleIndex = 14;

inline juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    auto ms = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, 0) + " ms"; });
    auto percent = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v * 100.0f, 0) + " %"; });
    auto db = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return (v > 0 ? "+" : "") + String (v, 1) + " dB"; });
    auto st = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return (v > 0 ? "+" : "") + String (v, 1) + " st"; });

    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::bypass, 1 }, "Bypass", false));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::key, 1 }, "Key", noteNames(), 0));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::scale, 2 }, "Scale / Mode", scaleNames(), 1));

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::retune, 1 }, "Speed",
                                                       NormalisableRange<float> (0.0f, 400.0f, 0.1f, 0.45f), 30.0f, ms));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::transition, 2 }, "Note Transition",
                                                       NormalisableRange<float> (0.0f, 500.0f, 0.1f, 0.5f), 120.0f, ms));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::amount, 2 }, "Correction Amount",
                                                       NormalisableRange<float> (0.0f, 1.0f), 1.0f, percent));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::humanize, 1 }, "Humanize",
                                                       NormalisableRange<float> (0.0f, 1.0f), 0.20f, percent));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::correction, 3 }, "Correction", true));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::tolCents, 3 }, "Tolerance Cents",
        NormalisableRange<float> (0.0f, 50.0f, 0.1f), 0.0f,
        AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return v < 0.05f ? String ("Off") : String (v, 1) + " c"; })));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::tolTime, 3 }, "Tolerance Time",
        NormalisableRange<float> (0.0f, 300.0f, 0.1f), 0.0f,
        AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return v < 0.05f ? String ("Off") : String (v, 0) + " ms"; })));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::vibratoOn, 3 }, "Vibrato", true));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::vibrato, 3 }, "Vibrato Depth",
                                                       NormalisableRange<float> (0.0f, 2.0f, 0.01f), 1.0f, percent));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::formantMode, 3 }, "Formant Mode", formantModeNames(), 0));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::mix, 3 }, "Mix",
                                                       NormalisableRange<float> (0.0f, 1.0f), 1.0f, percent));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::midiTarget, 3 }, "MIDI Target Notes", false));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::flexTune, 1 }, "Flex-Tune",
                                                       NormalisableRange<float> (0.0f, 1.0f), 0.0f, percent));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::formant, 2 }, "Formant",
                                                       NormalisableRange<float> (-6.0f, 6.0f, 0.1f), 0.0f, st));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::range, 3 }, "Vocal Range", rangeNames(), 6));
    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { ParamIDs::a4, 1 }, "Reference Tuning", NormalisableRange<float> (420.0f, 460.0f, 0.1f), 440.0f,
        AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " Hz"; })));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::inGain, 2 }, "Input Gain",
                                                       NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f, db));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::outGain, 2 }, "Output Gain",
                                                       NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f, db));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::monitor, 2 }, "Monitor", monitorNames(), 0));

    for (int i = 0; i < 12; ++i)
        layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::note (i), 1 }, "Note " + noteNames()[i], true));
    return layout;
}
