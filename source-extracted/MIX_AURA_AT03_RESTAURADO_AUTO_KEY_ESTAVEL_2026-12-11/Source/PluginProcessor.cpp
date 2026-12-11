#include "PluginProcessor.h"
#include "PluginEditor.h"

AutoTune007Processor::AutoTune007Processor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "AutoTune007State", createParameterLayout())
{
    pBypass   = apvts.getRawParameterValue (ParamIDs::bypass);
    pKey      = apvts.getRawParameterValue (ParamIDs::key);
    pScale    = apvts.getRawParameterValue (ParamIDs::scale);
    pRetune   = apvts.getRawParameterValue (ParamIDs::retune);
    pHumanize = apvts.getRawParameterValue (ParamIDs::humanize);
    pFlex     = apvts.getRawParameterValue (ParamIDs::flexTune);
    pA4       = apvts.getRawParameterValue (ParamIDs::a4);
    pTransition = apvts.getRawParameterValue (ParamIDs::transition);
    pAmount   = apvts.getRawParameterValue (ParamIDs::amount);
    pVibrato  = apvts.getRawParameterValue (ParamIDs::vibrato);
    pFormant  = apvts.getRawParameterValue (ParamIDs::formant);
    pRange    = apvts.getRawParameterValue (ParamIDs::range);
    pInGain   = apvts.getRawParameterValue (ParamIDs::inGain);
    pOutGain  = apvts.getRawParameterValue (ParamIDs::outGain);
    pMonitor  = apvts.getRawParameterValue (ParamIDs::monitor);
    pCorrection = apvts.getRawParameterValue (ParamIDs::correction);
    pTolCents = apvts.getRawParameterValue (ParamIDs::tolCents);
    pTolTime  = apvts.getRawParameterValue (ParamIDs::tolTime);
    pVibOn    = apvts.getRawParameterValue (ParamIDs::vibratoOn);
    pFormantMode = apvts.getRawParameterValue (ParamIDs::formantMode);
    pMix      = apvts.getRawParameterValue (ParamIDs::mix);
    pMidi     = apvts.getRawParameterValue (ParamIDs::midiTarget);
    for (int i = 0; i < 12; ++i)
        pNotes[(size_t) i] = apvts.getRawParameterValue (ParamIDs::note (i));

}

AutoTune007Processor::~AutoTune007Processor()
{
}

void AutoTune007Processor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    // DSP buffers are allocated here, never resized in processBlock(). The engine
    // is sample-streaming and therefore accepts any host block length, including
    // variable-sized blocks; samplesPerBlock is informational only.
    juce::ignoreUnused (samplesPerBlock);
    engine.prepare (sampleRate, 2);
    setLatencySamples (engine.getLatencySamples());
}

bool AutoTune007Processor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return out == layouts.getMainInputChannelSet();
}

void AutoTune007Processor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    // MIDI target notes: held notes (any octave) become the allowed notes while "MIDI" is on
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        if (m.isNoteOn()) ++midiHeld[(size_t) (m.getNoteNumber() % 12)];
        else if (m.isNoteOff()) midiHeld[(size_t) (m.getNoteNumber() % 12)] = juce::jmax (0, midiHeld[(size_t) (m.getNoteNumber() % 12)] - 1);
        else if (m.isAllNotesOff() || m.isAllSoundOff()) midiHeld.fill (0);
    }
    int midiBits = 0;
    for (int i = 0; i < 12; ++i) if (midiHeld[(size_t) i] > 0) midiBits |= 1 << i;
    telemetry.midiBits.store (midiBits);
    midi.clear();

    const int numIn = getTotalNumInputChannels();
    const int numSamples = buffer.getNumSamples();
    for (int ch = numIn; ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, numSamples);

    aura::TuneSettings s;
    // Auto Key must listen to the untouched input: fade the wet path fully out while
    // the detector/histogram continues analysing the original signal.
    s.bypass = pBypass->load() > 0.5f || ! license.isActive() || keyListening.load();
    s.key = (int) pKey->load();
    s.scale = (int) pScale->load();
    s.retuneMs = pRetune->load();
    s.humanize = pHumanize->load();
    s.flexTune = pFlex->load();
    s.a4 = pA4->load();
    s.transitionMs = pTransition->load();
    s.amount = pAmount->load();
    s.vibrato = pVibrato->load();
    s.formantSt = pFormant->load();
    s.range = (int) pRange->load();
    s.inGainDb = pInGain->load();
    s.outGainDb = pOutGain->load();
    s.monitor = (int) pMonitor->load();
    s.correction = pCorrection->load() > 0.5f;
    s.toleranceCents = pTolCents->load();
    s.toleranceMs = pTolTime->load();
    s.vibratoOn = pVibOn->load() > 0.5f;
    s.formantMode = (int) pFormantMode->load();
    s.mix = pMix->load();
    s.midiMask = pMidi->load() > 0.5f ? midiBits : 0;
    for (size_t i = 0; i < 12; ++i) s.manualNotes[i] = pNotes[i]->load() > 0.5f;
    engine.setSettings (s);

    if (clearHistogram.exchange (false)) engine.clearNoteHistogram();

    const int numCh = juce::jmin (numIn, 2);
    float inPeak = 0.0f;
    for (int ch = 0; ch < numCh; ++ch) inPeak = juce::jmax (inPeak, buffer.getMagnitude (ch, 0, numSamples));

    engine.process (buffer.getArrayOfWritePointers(), numCh, numSamples);

    float outPeak = 0.0f;
    for (int ch = 0; ch < numCh; ++ch) outPeak = juce::jmax (outPeak, buffer.getMagnitude (ch, 0, numSamples));

    inPeak *= juce::Decibels::decibelsToGain (pInGain->load());
    if (inPeak > telemetry.inPeak.load()) telemetry.inPeak.store (inPeak);
    if (outPeak > telemetry.outPeak.load()) telemetry.outPeak.store (outPeak);

    const auto t = engine.getTelemetry();
    telemetry.hz.store (t.frequencyHz);
    telemetry.midi.store (t.detectedMidi);
    telemetry.cents.store (t.correctionCents);
    telemetry.target.store (t.targetMidi);
    telemetry.voiced.store (t.voiced);
    telemetry.clarity.store (t.clarity);
    telemetry.monophony.store (engine.getMonophonyRatio());

    int bits = 0;
    const auto& mask = engine.getActiveMask();
    for (int i = 0; i < 12; ++i) if (mask[(size_t) i]) bits |= (1 << i);
    telemetry.maskBits.store (bits);

    const auto& h = engine.getNoteHistogram();
    for (size_t i = 0; i < 12; ++i) telemetry.histogram[i].store (h[i]);
    const auto& rh = engine.getRecentHistogram();
    for (size_t i = 0; i < 12; ++i) telemetry.recent[i].store (rh[i]);
}

void AutoTune007Processor::getDetectedKey (int& key, int& scale) const
{
    std::array<float, 12> h {};
    for (size_t i = 0; i < 12; ++i) h[i] = telemetry.histogram[i].load();
    aura::TuneEngine::estimateKey (h, key, scale);
}

aura::KeyEstimate AutoTune007Processor::getRecentKeyEstimate() const
{
    std::array<float, 12> h {};
    for (size_t i = 0; i < 12; ++i) h[i] = telemetry.recent[i].load();
    return aura::TuneEngine::estimateKey (h);
}

aura::KeyEstimate AutoTune007Processor::getKeyEstimate() const
{
    std::array<float, 12> h {};
    for (size_t i = 0; i < 12; ++i) h[i] = telemetry.histogram[i].load();
    return aura::TuneEngine::estimateKey (h);
}

juce::AudioProcessorEditor* AutoTune007Processor::createEditor()
{
    return new AutoTune007Editor (*this);
}

void AutoTune007Processor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void AutoTune007Processor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml != nullptr && xml->hasTagName (apvts.state.getType()))
        apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new AutoTune007Processor();
}
