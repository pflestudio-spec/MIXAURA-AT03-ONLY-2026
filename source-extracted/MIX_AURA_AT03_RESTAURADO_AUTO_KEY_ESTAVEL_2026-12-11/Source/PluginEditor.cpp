#include "PluginEditor.h"
#include "VocalPresets.h"

using namespace juce;

namespace
{
constexpr float baseW = 1240.0f, baseH = 697.5f;

String keyName (int key, int scale) { return noteNames()[key] + (scale == 2 ? " menor" : " Maior"); }
String noteWithOctave (int midi) { return midi < 0 ? String ("--") : noteNames()[midi % 12] + String (midi / 12 - 1); }

const char* rootLabels[12] = { "C", "C# / Db", "D", "D# / Eb", "E", "F", "F# / Gb", "G", "G# / Ab", "A", "A# / Bb", "B" };

} // namespace

AutoTune007Editor::AutoTune007Editor (AutoTune007Processor& p) : AudioProcessorEditor (&p), proc (p), licenseOverlay (p)
{
    setLookAndFeel (&lnf);
    auto& ap = proc.apvts;

    // ---- top bar
    for (const auto& pr : mixaura::vocalPresets) presetBox.addItem (String ("Preset: ") + pr.name, presetBox.getNumItems() + 1);
    presetBox.setTextWhenNothingSelected ("Preset: --");
    presetBox.onChange = [this] { if (presetBox.getSelectedItemIndex() >= 0) loadPreset (presetBox.getSelectedItemIndex()); };
    prevPreset.onClick = [this] { presetBox.setSelectedItemIndex ((jmax (0, presetBox.getSelectedItemIndex()) + presetBox.getNumItems() - 1) % presetBox.getNumItems()); };
    nextPreset.onClick = [this] { presetBox.setSelectedItemIndex ((presetBox.getSelectedItemIndex() + 1) % presetBox.getNumItems()); };
    for (auto* c : { (Component*) &presetBox, (Component*) &prevPreset, (Component*) &nextPreset }) addAndMakeVisible (c);
    setupToggle (bypassButton, ParamIDs::bypass, bypassAtt);
    setupKnob (inGain, "INPUT GAIN", ParamIDs::inGain, true);
    setupKnob (outGain, "OUTPUT GAIN", ParamIDs::outGain, true);

    // ---- correction panel (left)
    setupKnob (speed, "SPEED", ParamIDs::retune);
    setupKnob (transition, "NOTE TRANSITION", ParamIDs::transition);
    setupKnob (tolCents, "TOLERANCE CENTS", ParamIDs::tolCents);
    setupKnob (tolTime, "TOLERANCE TIME", ParamIDs::tolTime);
    setupToggle (vibratoButton, ParamIDs::vibratoOn, vibratoAtt);
    setupKnob (vibDepth, "VIBRATO DEPTH", ParamIDs::vibrato);
    vibDepth.slider.setSliderStyle (Slider::LinearHorizontal);
    vibDepth.slider.setTextBoxStyle (Slider::TextBoxRight, false, 64, 22);
    vibDepth.label.setJustificationType (Justification::centredLeft);

    // ---- right panel
    setupToggle (correctionButton, ParamIDs::correction, correctionAtt);
    correctionButton.setButtonText ("CORREÇÃO DE VOZ ON");
    correctionButton.setTooltip ("Pré-correção vocal: detecta a nota cantada, escolhe a nota permitida na escala e calcula o ajuste antes do deslocamento de pitch. Deixe ligada para corrigir notas fora da escala.");
    setupKnob (amount, "CORRECTION AMOUNT", ParamIDs::amount);
    setupKnob (mix, "MIX (DRY / WET)", ParamIDs::mix);
    setupKnob (humanize, "HUMANIZE", ParamIDs::humanize);
    setupKnob (flex, "FLEX-TUNE", ParamIDs::flexTune);
    setupKnob (formant, "FORMANT SHIFT", ParamIDs::formant);
    formantModeBox.addItemList (formantModeNames(), 1);
    addAndMakeVisible (formantModeBox);
    formantModeAtt = std::make_unique<ComboAtt> (ap, ParamIDs::formantMode, formantModeBox);
    makeLabel (lblFormant, "FORMANT");

    // ---- header readouts + graph
    makeLabel (lblIn, "INPUT", true); makeLabel (lblNote, "DETECTED NOTE", true);
    makeLabel (lblCents, "CENTS", true); makeLabel (lblOut, "OUTPUT", true);
    for (auto* l : { &valIn, &valNote, &valCents, &valOut })
    {
        makeLabel (*l, "--");
        l->setJustificationType (Justification::centred);
        l->setColour (Label::textColourId, AuraColours::text);
    }
    valNote.setColour (Label::textColourId, AuraColours::neonLight);
    for (auto* l : { &lblIn, &lblNote, &lblCents, &lblOut }) l->setJustificationType (Justification::centred);
    addAndMakeVisible (graph);
    addAndMakeVisible (inMeter);
    addAndMakeVisible (outMeter);

    // ---- scale notes: collapsed by default to keep the main surface clean
    notesToggle.setButtonText ("ESCALA / NOTAS  +");
    notesToggle.onClick = [this] { notesExpanded = ! notesExpanded; resized(); repaint(); };
    addAndMakeVisible (notesToggle);
    addAndMakeVisible (keyboard);
    keyboard.onNoteClicked = [this] (int pc) { onKeyboardNote (pc); };
    setupToggle (midiButton, ParamIDs::midiTarget, midiAtt);
    midiButton.setTooltip ("Notas MIDI tocadas definem as notas-alvo");

    // ---- bottom: range, reference, root, scale, auto key
    makeLabel (hdrRange, "VOCAL RANGE", true);
    for (int i = 0; i < rangeNames().size(); ++i)
    {
        auto* b = rangeButtons.add (new TextButton (rangeNames()[i]));
        b->setClickingTogglesState (false);
        b->onClick = [this, i] { setParam (ParamIDs::range, (float) i); };
        addAndMakeVisible (b);
    }
    makeLabel (hdrRef, "REFERENCE", true);
    setupKnob (a4, "A4", ParamIDs::a4);
    a4.slider.setDoubleClickReturnValue (true, 440.0);

    makeLabel (hdrRoot, "ROOT", true);
    hdrRoot.setTooltip ("Na opcao Versatil (12 notas), a raiz e ignorada: todas as 12 notas cromaticas ficam disponiveis.");
    for (int i = 0; i < 12; ++i)
    {
        auto* b = rootButtons.add (new TextButton (rootLabels[i]));
        b->onClick = [this, i] { setParam (ParamIDs::key, (float) i); };
        addAndMakeVisible (b);
    }

    makeLabel (hdrScale, "SCALE / MODE", true);
    scaleBox.addItemList (scaleNames(), 1);
    scaleBox.setTooltip ("Versatil (12 notas): permite qualquer nota cromatica, sem restringir a uma tonalidade. Para uma musica em tom definido, escolha a escala correspondente.");
    addAndMakeVisible (scaleBox);
    scaleAtt = std::make_unique<ComboAtt> (ap, ParamIDs::scale, scaleBox);
    resetScaleButton.onClick = [this] { onResetScale(); };
    addAndMakeVisible (resetScaleButton);
    makeLabel (lblMonitor, "MONITOR");
    monitorBox.addItemList (monitorNames(), 1);
    addAndMakeVisible (monitorBox);
    monitorAtt = std::make_unique<ComboAtt> (ap, ParamIDs::monitor, monitorBox);

    makeLabel (hdrAutoKey, "AUTO KEY", true);
    listenButton.onClick = [this] { onListenKey(); };
    applyKeyButton.onClick = [this] { onApplyKey(); };
    applyKeyButton.setEnabled (false);
    applyKeyButton.setButtonText ("AUTO");
    applyKeyButton.setTooltip ("O tom é aplicado automaticamente quando a análise fica confiável.");
    addAndMakeVisible (listenButton);
    addAndMakeVisible (applyKeyButton);
    makeLabel (autoKeyResult, "--");
    autoKeyResult.setFont (Font (FontOptions (17.0f, Font::bold)));
    autoKeyResult.setColour (Label::textColourId, AuraColours::text);
    makeLabel (autoKeyInfo, "Clique em AUTO KEY e toque a voz por pelo menos 6 segundos para confirmar uma tonalidade estável.");
    autoKeyInfo.setJustificationType (Justification::topLeft);
    autoKeyInfo.setFont (Font (FontOptions (11.5f)));

    makeLabel (hdrCorrection, "CORRECTION", true);
    makeLabel (hdrCharacter, "CORREÇÃO DE VOZ & SAÍDA", true);
    makeLabel (statusLabel, "");
    statusLabel.setJustificationType (Justification::centredRight);

    for (auto* k : { &formant, &inGain, &outGain }) k->slider.setDoubleClickReturnValue (true, 0.0);

    // Compact, host-friendly default size for FL Studio; keep the original aspect ratio.
    setResizable (true, true);
    setResizeLimits ((int) (baseW * 0.70f), (int) (baseH * 0.70f), (int) baseW, (int) baseH);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio (baseW / baseH);
    setSize (960, 540);
    addAndMakeVisible (licenseOverlay);
    licenseOverlay.setVisible (! proc.isLicenseActive());
    proc.getLicenseManager().validateCached();
    startTimerHz (30);
}

AutoTune007Editor::~AutoTune007Editor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

Label& AutoTune007Editor::makeLabel (Label& l, const String& text, bool header)
{
    l.setText (text, dontSendNotification);
    l.setJustificationType (Justification::centredLeft);
    if (header)
    {
        l.setColour (Label::textColourId, AuraColours::neonLight);
        l.setFont (Font (FontOptions (13.0f, Font::bold)));
    }
    addAndMakeVisible (l);
    return l;
}

void AutoTune007Editor::setupToggle (TextButton& b, const char* id, std::unique_ptr<ButtonAtt>& att)
{
    b.setClickingTogglesState (true);
    addAndMakeVisible (b);
    att = std::make_unique<ButtonAtt> (proc.apvts, id, b);
}

void AutoTune007Editor::setupKnob (Knob& k, const String& title, const char* paramId, bool small)
{
    auto& s = k.slider;
    s.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle (Slider::TextBoxBelow, false, small ? 70 : 90, 20);
    s.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    addAndMakeVisible (s);
    k.label.setText (title, dontSendNotification);
    k.label.setJustificationType (Justification::centred);
    addAndMakeVisible (k.label);
    k.att = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, paramId, s);
}

void AutoTune007Editor::setParam (const String& id, float plainValue)
{
    if (auto* p = proc.apvts.getParameter (id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (plainValue));
        p->endChangeGesture();
    }
}

float AutoTune007Editor::getParam (const char* id) const { return proc.apvts.getRawParameterValue (id)->load(); }

void AutoTune007Editor::loadPreset (int index)
{
    const auto& p = mixaura::vocalPresets[(size_t) jlimit (0, (int) mixaura::vocalPresets.size() - 1, index)];
    setParam (ParamIDs::retune, p.speedMs);
    setParam (ParamIDs::transition, p.transitionMs);
    setParam (ParamIDs::tolCents, p.toleranceCents);
    setParam (ParamIDs::tolTime, p.toleranceMs);
    setParam (ParamIDs::amount, p.amount);
    setParam (ParamIDs::humanize, p.humanize);
    setParam (ParamIDs::vibratoOn, p.vibratoEnabled ? 1.0f : 0.0f);
    setParam (ParamIDs::vibrato, p.vibratoDepth);
    setParam (ParamIDs::flexTune, p.flexTune);
    setParam (ParamIDs::mix, p.mix);
    setParam (ParamIDs::formant, p.formantShiftSemitones);
    setParam (ParamIDs::formantMode, (float) p.formantMode);
}

void AutoTune007Editor::onKeyboardNote (int pc)
{
    const int scale = (int) getParam (ParamIDs::scale);
    bool current = getParam (ParamIDs::note (pc).toRawUTF8()) > 0.5f;

    if (scale != kManualScaleIndex) // start the custom set from the notes currently in use
    {
        const int bits = proc.telemetry.maskBits.load();
        for (int i = 0; i < 12; ++i) setParam (ParamIDs::note (i), ((bits >> i) & 1) ? 1.0f : 0.0f);
        setParam (ParamIDs::scale, (float) kManualScaleIndex);
        current = (bits >> pc) & 1;
    }
    setParam (ParamIDs::note (pc), current ? 0.0f : 1.0f);
}

void AutoTune007Editor::onResetScale()
{
    for (int i = 0; i < 12; ++i) setParam (ParamIDs::note (i), 1.0f);
    setParam (ParamIDs::scale, 1.0f); // Major on the current root
}

void AutoTune007Editor::onListenKey()
{
    listening = ! listening;
    if (listening)
    {
        proc.startKeyListening();
        applyKeyButton.setEnabled (false);
        autoKeyResult.setText ("Ouvindo...", dontSendNotification);
        autoKeyResult.setColour (Label::textColourId, AuraColours::text);
    }
    else
        proc.stopKeyListening();
    listenButton.setToggleState (listening, dontSendNotification);
    listenButton.setButtonText (listening ? "PARAR" : "AUTO KEY");
    updateKeyReadout();
}

void AutoTune007Editor::onApplyKey()
{
    const auto e = proc.getKeyEstimate();
    // Never apply an ambiguous AUTO KEY candidate: the button and the action
    // must enforce the same confidence gate, even if invoked programmatically.
    if (e.seconds < 6.0f || e.confidence < 0.62f || ! e.reliable) return;
    setParam (ParamIDs::key, (float) e.key);
    setParam (ParamIDs::scale, (float) e.scale);
    if (listening) onListenKey();
}

void AutoTune007Editor::updateKeyReadout()
{
    const auto e = proc.getKeyEstimate();
    const float mono = proc.getMonophonyRatio();
    applyKeyButton.setEnabled (false); // a reliable Auto Key result is applied automatically

    if (listening && e.seconds >= 6.0f && e.confidence >= 0.62f && e.reliable)
    {
        setParam (ParamIDs::key, (float) e.key);
        setParam (ParamIDs::scale, (float) e.scale);
        proc.stopKeyListening();
        listening = false;
        listenButton.setToggleState (false, dontSendNotification);
        listenButton.setButtonText ("AUTO KEY");
        applyKeyButton.setButtonText ("APLICADO");
        autoKeyResult.setText (keyName (e.key, e.scale) + " — TOM APLICADO", dontSendNotification);
        autoKeyResult.setColour (Label::textColourId, AuraColours::neonLight);
        autoKeyInfo.setText ("Tonalidade confirmada. O Auto-Tune já está corrigindo a voz nessa escala, mantendo o timbre original.", dontSendNotification);
        return;
    }

    if (e.seconds < 1.0f)
    {
        if (listening) autoKeyInfo.setText ("Analisando... toque varias frases (ideal: voz isolada, 8 s ou mais).", dontSendNotification);
        return;
    }

    std::array<float, 12> h {};
    for (size_t i = 0; i < 12; ++i) h[i] = proc.telemetry.histogram[i].load();
    const int predominant = (int) std::distance (h.begin(), std::max_element (h.begin(), h.end()));

    const int pct = (int) std::lround (e.confidence * 100.0f);
    autoKeyResult.setText ((e.confidence >= 0.50f ? keyName (e.key, e.scale) : String ("Analisando — ") + keyName (e.key, e.scale)) + "   " + String (pct) + "%", dontSendNotification);
    autoKeyResult.setColour (Label::textColourId, e.reliable ? AuraColours::neonLight : Colour (0xffffb454));

    String info;
    if (e.reliable)
        info << "Tonalidade consistente.";
    else
        info << "Ainda nao confirme: evidencias musicais insuficientes ou ambiguas.";
    info << "  Alternativa: " << keyName (e.altKey, e.altScale)
         << "\nCobertura da escala: " << String (e.scaleCoverage * 100.0f, 1) << "%"
         << "   |   Nota predominante: " << noteNames()[predominant]
         << "   |   " << String (e.seconds, 1) << " s analisados";

    const auto r = proc.getRecentKeyEstimate();
    if (r.reliable && e.reliable && (r.key != e.key || r.scale != e.scale))
        info << "\nPossivel mudanca de tom: trecho recente em " << keyName (r.key, r.scale);
    if (mono < 0.5f)
        info << "\nAviso: acompanhamento / acordes / varias vozes - deteccao limitada.";
    autoKeyInfo.setText (info, dontSendNotification);
}

void AutoTune007Editor::timerCallback()
{
    auto& t = proc.telemetry;
    const bool bypassed = getParam (ParamIDs::bypass) > 0.5f;
    const bool corrOn = getParam (ParamIDs::correction) > 0.5f;
    const bool voiced = t.voiced.load();
    const int target = t.target.load();
    const float midi = t.midi.load();
    const float cents = t.cents.load();
    const int mask = t.maskBits.load();

    const float inPk = t.inPeak.exchange (0.0f), outPk = t.outPeak.exchange (0.0f);
    inMeter.setPeak (inPk);
    outMeter.setPeak (outPk);
    auto follow = [] (float& db, float peak) { const float d = Decibels::gainToDecibels (peak, -60.0f); db = d > db ? d : db - 1.0f; };
    follow (inDb, inPk); follow (outDb, outPk);
    valIn.setText (inDb <= -59.0f ? "-inf dB" : String (inDb, 1) + " dB", dontSendNotification);
    valOut.setText (outDb <= -59.0f ? "-inf dB" : String (outDb, 1) + " dB", dontSendNotification);

    const int sung = voiced ? (int) std::lround (midi) : -1;
    valNote.setText (noteWithOctave (sung), dontSendNotification);
    const float dev = voiced ? (midi - (float) (target >= 0 ? target : sung)) * 100.0f : 0.0f;
    valCents.setText (voiced ? (dev >= 0 ? "+" : "") + String (dev, 1) : "--", dontSendNotification);

    keyboard.setState (sung, voiced ? target : -1, mask, t.midiBits.load());
    graph.push (voiced, midi, midi + (bypassed ? 0.0f : cents / 100.0f), mask);

    bypassButton.setButtonText (bypassed ? "BYPASSED" : "BYPASS");
    correctionButton.setButtonText (corrOn ? "CORREÇÃO DE VOZ ON" : "CORREÇÃO DE VOZ OFF");
    vibratoButton.setButtonText (getParam (ParamIDs::vibratoOn) > 0.5f ? "VIBRATO ON" : "VIBRATO OFF");
    vibDepth.slider.setEnabled (getParam (ParamIDs::vibratoOn) > 0.5f);

    const int key = (int) getParam (ParamIDs::key), range = (int) getParam (ParamIDs::range);
    for (int i = 0; i < rootButtons.size(); ++i) rootButtons[i]->setToggleState (i == key, dontSendNotification);
    for (int i = 0; i < rangeButtons.size(); ++i) rangeButtons[i]->setToggleState (i == range, dontSendNotification);

    statusLabel.setText ("TRACKING " + String ((int) std::lround (t.clarity.load() * 100.0f)) + "%   |   LATENCIA "
                         + String (proc.getLatencySamples() * 1000.0 / jmax (1.0, proc.getSampleRate()), 1) + " ms",
                         dontSendNotification);

    if (listening && ++keyTick % 15 == 0) updateKeyReadout();

    proc.getLicenseManager().validateCached();
    licenseOverlay.refresh();
    const bool locked = ! proc.isLicenseActive();
    if (licenseOverlay.isVisible() != locked)
    {
        licenseOverlay.setVisible (locked);
        if (locked) licenseOverlay.toFront (false);
    }
}

void AutoTune007Editor::paint (Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    g.setGradientFill (ColourGradient (Colour (0xff17111f), b.getCentreX(), 0.0f, AuraColours::background, b.getCentreX(), b.getBottom(), false));
    g.fillAll();

    const float s = getWidth() / baseW;
    g.setColour (AuraColours::panel);
    g.fillRect (Rectangle<float> (0, 0, b.getWidth(), 76 * s));
    g.setColour (AuraColours::neon.withAlpha (0.4f));
    g.fillRect (Rectangle<float> (0, 76 * s - 1.5f, b.getWidth(), 1.5f));

    for (auto r : panels)
    {
        g.setColour (AuraColours::panel.withAlpha (0.88f));
        g.fillRoundedRectangle (r, 10.0f * s);
        g.setColour (AuraColours::neon.withAlpha (0.2f));
        g.drawRoundedRectangle (r, 10.0f * s, 1.0f);
    }

    // logo
    Path m;
    const float lx = 18 * s, ly = 16 * s, lw = 52 * s, lh = 42 * s;
    m.startNewSubPath (lx, ly + lh); m.lineTo (lx + lw * 0.22f, ly); m.lineTo (lx + lw * 0.5f, ly + lh * 0.6f);
    m.lineTo (lx + lw * 0.78f, ly); m.lineTo (lx + lw, ly + lh);
    g.setGradientFill (ColourGradient (AuraColours::neonLight, lx, ly, AuraColours::neon, lx + lw, ly + lh, false));
    g.strokePath (m, PathStrokeType (7.0f * s, PathStrokeType::mitered, PathStrokeType::square));

    g.setFont (Font (FontOptions (25.0f * s, Font::bold)));
    g.setColour (AuraColours::text);
    g.drawText ("MIX AURA", Rectangle<float> (82 * s, 10 * s, 220 * s, 28 * s), Justification::centredLeft);
    g.setColour (AuraColours::neonLight);
    g.drawText ("AUTO TUNE", Rectangle<float> (82 * s, 36 * s, 220 * s, 28 * s), Justification::centredLeft);
}

void AutoTune007Editor::resized()
{
    licenseOverlay.setBounds (getLocalBounds());
    const float s = getWidth() / baseW;
    auto R = [s] (float x, float y, float w, float h) { return Rectangle<float> (x * s, y * s, w * s, h * s); };
    auto I = [&R] (float x, float y, float w, float h) { return R (x, y, w, h).toNearestInt(); };
    auto knob = [&I] (Knob& k, float x, float y, float w, float h)
    {
        k.label.setBounds (I (x, y, w, 15));
        k.slider.setBounds (I (x + (w - h * 0.78f) * 0.5f, y + 15, h * 0.78f, h - 15));
    };

    panels.clear();

    // Header: keep the preset workflow and gain controls unchanged.
    prevPreset.setBounds (I (300, 20, 36, 36));
    presetBox.setBounds (I (340, 20, 270, 36));
    nextPreset.setBounds (I (614, 20, 36, 36));
    knob (inGain, 670, 2, 120, 74);
    knob (outGain, 800, 2, 120, 74);
    statusLabel.setBounds (I (930, 6, 290, 16));
    bypassButton.setBounds (I (1090, 26, 132, 34));

    // Three main panels, compacted vertically without changing DSP or parameter bindings.
    panels.add (R (12, 88, 300, 330));
    hdrCorrection.setBounds (I (24, 94, 260, 20));
    knob (speed, 18, 116, 144, 100);
    knob (transition, 162, 116, 144, 100);
    knob (tolCents, 18, 220, 144, 100);
    knob (tolTime, 162, 220, 144, 100);
    vibratoButton.setBounds (I (28, 326, 268, 30));
    vibDepth.label.setBounds (I (28, 360, 268, 16));
    vibDepth.slider.setBounds (I (24, 378, 276, 26));

    panels.add (R (322, 88, 596, 330));
    const float cx = 332, cw = 576;
    lblIn.setBounds (I (cx, 96, 110, 18));
    valIn.setBounds (I (cx, 116, 110, 28));
    lblNote.setBounds (I (cx + 130, 96, 170, 18));
    valNote.setBounds (I (cx + 130, 112, 170, 48));
    lblCents.setBounds (I (cx + 310, 96, 130, 18));
    valCents.setBounds (I (cx + 310, 116, 130, 32));
    lblOut.setBounds (I (cx + cw - 110, 96, 110, 18));
    valOut.setBounds (I (cx + cw - 110, 116, 110, 28));
    valNote.setFont (Font (FontOptions (46.0f * s, Font::bold)));
    valCents.setFont (Font (FontOptions (30.0f * s, Font::bold)));
    valIn.setFont (Font (FontOptions (18.0f * s, Font::bold)));
    valOut.setFont (Font (FontOptions (18.0f * s, Font::bold)));
    inMeter.setBounds (I (332, 164, 30, 244));
    outMeter.setBounds (I (878, 164, 30, 244));
    graph.setBounds (I (368, 164, 504, 244));

    panels.add (R (928, 88, 300, 330));
    hdrCharacter.setBounds (I (940, 94, 270, 20));
    correctionButton.setBounds (I (944, 116, 268, 30));
    knob (amount, 934, 150, 144, 104);
    knob (mix, 1078, 150, 144, 104);
    knob (humanize, 934, 254, 144, 104);
    knob (flex, 1078, 254, 144, 104);
    lblFormant.setBounds (I (944, 366, 120, 16));
    formantModeBox.setBounds (I (944, 384, 130, 26));
    knob (formant, 1078, 360, 144, 54);

    // Notes are hidden until requested; opening the scale drawer reveals the full keyboard.
    notesToggle.setButtonText (notesExpanded ? "ESCALA / NOTAS  -" : "ESCALA / NOTAS  +");
    notesToggle.setBounds (I (12, 428, 1216, 38));
    keyboard.setVisible (notesExpanded);
    midiButton.setVisible (notesExpanded);
    resetScaleButton.setVisible (notesExpanded);
    if (notesExpanded)
    {
        panels.add (R (12, 468, 1216, 42));
        keyboard.setBounds (I (20, 470, 820, 38));
        midiButton.setBounds (I (858, 472, 160, 28));
        resetScaleButton.setBounds (I (1028, 472, 190, 28));
    }

    // Bottom controls move upward when the notes drawer is closed.
    const float bottomY = notesExpanded ? 516.0f : 476.0f;
    panels.add (R (12, bottomY, 220, 169));
    hdrRange.setBounds (I (22, bottomY + 6, 190, 18));
    for (int i = 0; i < rangeButtons.size(); ++i)
    {
        const int col = i % 3, row = i / 3;
        rangeButtons[i]->setBounds (I (22.0f + (float) col * 68.0f, bottomY + 28.0f + (float) row * 34.0f, 64.0f, 28.0f));
    }

    panels.add (R (240, bottomY, 112, 169));
    hdrRef.setBounds (I (250, bottomY + 6, 92, 18));
    knob (a4, 248, bottomY + 28, 96, 128);

    panels.add (R (360, bottomY, 250, 169));
    hdrRoot.setBounds (I (370, bottomY + 6, 220, 18));
    for (int i = 0; i < 12; ++i)
    {
        const int col = i % 4, row = i / 4;
        rootButtons[i]->setBounds (I (370.0f + (float) col * 56.0f, bottomY + 28.0f + (float) row * 38.0f, 52.0f, 32.0f));
    }

    panels.add (R (618, bottomY, 190, 169));
    hdrScale.setBounds (I (628, bottomY + 6, 170, 18));
    scaleBox.setBounds (I (628, bottomY + 28, 170, 28));
    lblMonitor.setBounds (I (628, bottomY + 64, 170, 16));
    monitorBox.setBounds (I (628, bottomY + 82, 170, 28));

    panels.add (R (816, bottomY, 412, 169));
    hdrAutoKey.setBounds (I (826, bottomY + 6, 100, 18));
    listenButton.setBounds (I (930, bottomY + 4, 100, 26));
    applyKeyButton.setBounds (I (1036, bottomY + 4, 100, 26));
    autoKeyResult.setBounds (I (826, bottomY + 34, 390, 24));
    autoKeyInfo.setBounds (I (826, bottomY + 60, 390, 96));
}
