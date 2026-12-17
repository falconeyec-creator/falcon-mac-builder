#include "EditPanel.h"
#include "SonicAtlasLookAndFeel.h"
#include <cmath>

namespace panchathurya
{

void EditPanel::configureMiniRotary(juce::Slider& s, double min, double max, double step, const juce::String& suffix)
{
    s.setSliderStyle(juce::Slider::RotaryVerticalDrag);
    s.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 54, 14);
    s.setRotaryParameters(juce::MathConstants<float>::pi * 1.22f, juce::MathConstants<float>::pi * 2.78f, true);
    s.setRange(min, max, step);
    s.setTextValueSuffix(suffix);
    s.setColour(juce::Slider::textBoxTextColourId, Palette::goldBright);
    s.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    s.setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    s.setPopupDisplayEnabled(true, false, this);
    addAndMakeVisible(s);
}

EditPanel::EditPanel()
{
    for (int i = 0; i < 24; ++i)
        cachedSlots[static_cast<size_t>(i)].name = PackManager::getDefaultSlotName(i);

    auto setupTabBtn = [this](juce::TextButton& b, Tab t) {
        b.setClickingTogglesState(true);
        b.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff1c1e26));
        b.setColour(juce::TextButton::textColourOffId, Palette::textMuted);
        b.setColour(juce::TextButton::textColourOnId, Palette::goldBright);
        b.onClick = [this, t] { setTab(t); };
        addAndMakeVisible(b);
    };
    setupTabBtn(tabSampleBtn, Tab::Sample);
    setupTabBtn(tabFxBtn, Tab::FXRack);
    setupTabBtn(tabSeqBtn, Tab::Sequencer);
    setupTabBtn(tabSettingsBtn, Tab::Settings);
    tabSampleBtn.setToggleState(true, juce::dontSendNotification);

    savePackBtn.onClick = [this] { if (onRequestSavePack) onRequestSavePack(); };
    addAndMakeVisible(savePackBtn);

    closeRedBtn.setColour(juce::TextButton::buttonColourId, juce::Colour(0xffd64949));
    closeRedBtn.setColour(juce::TextButton::textColourOffId, juce::Colours::white);
    closeRedBtn.getProperties().set("btnIconType", 10);
    closeRedBtn.onClick = [this] { if (onRequestClose) onRequestClose(); };
    addAndMakeVisible(closeRedBtn);

    // --- SAMPLE TAB ---
    headerLabel.setFont(juce::Font(juce::FontOptions(12.5f, juce::Font::bold)));
    headerLabel.setColour(juce::Label::textColourId, Palette::goldBright);
    addAndMakeVisible(headerLabel);

    auto styleEditor = [this](juce::TextEditor& ed, const juce::String& hint) {
        ed.setColour(juce::TextEditor::backgroundColourId, juce::Colour(0xff14161e));
        ed.setColour(juce::TextEditor::outlineColourId, Palette::glassBorder);
        ed.setColour(juce::TextEditor::textColourId, Palette::textPrimary);
        ed.setTextToShowWhenEmpty(hint, Palette::textMuted);
        addAndMakeVisible(ed);
    };
    styleEditor(nameEditor, "Sample name...");
    nameEditor.onTextChange = [this] { if (!updatingUI) { currentSlot.name = nameEditor.getText(); notifyChanged(); } };

    styleEditor(instEditor, "Instrument...");
    instEditor.onTextChange = [this] { if (!updatingUI) { currentSlot.instrument = instEditor.getText(); notifyChanged(); } };

    slotVarCombo.addItem("Loops", 1);
    slotVarCombo.addItem("Fills", 2);
    slotVarCombo.addItem("Oneshot", 3);
    slotVarCombo.onChange = [this] {
        if (!updatingUI) {
            const int id = slotVarCombo.getSelectedId();
            currentSlot.variation = (id == 2) ? "Fills" : (id == 3 ? "Oneshot" : "Loops");
            if (id == 3) currentSlot.isLoop = false;
            loopBtn.setToggleState(currentSlot.isLoop, juce::dontSendNotification);
            notifyChanged();
        }
    };
    addAndMakeVisible(slotVarCombo);

    loadWavBtn.onClick = [this] { if (onRequestLoadWav) onRequestLoadWav(currentSlot.slotIndex); };
    importFolderBtn.onClick = [this] { if (onRequestImportFolder) onRequestImportFolder(); };
    auditionBtn.getProperties().set("btnIconType", 11);
    auditionBtn.onClick = [this] { if (onAuditionSlot) onAuditionSlot(currentSlot.slotIndex); };
    addAndMakeVisible(loadWavBtn);
    addAndMakeVisible(importFolderBtn);
    addAndMakeVisible(auditionBtn);

    auto setupToggle = [this](juce::ToggleButton& b, bool& field) {
        b.setColour(juce::ToggleButton::textColourId, Palette::textPrimary);
        b.setColour(juce::ToggleButton::tickColourId, Palette::goldBright);
        b.onClick = [this, &b, &field] {
            if (!updatingUI) { field = b.getToggleState(); notifyChanged(); }
        };
        addAndMakeVisible(b);
    };
    setupToggle(loopBtn, currentSlot.isLoop);
    setupToggle(pitchedBtn, currentSlot.isPitched);
    setupToggle(reverseBtn, currentSlot.reverse);

    auto setupLbl = [this](juce::Label& l, const juce::String& t) {
        l.setText(t, juce::dontSendNotification);
        l.setFont(juce::Font(juce::FontOptions(10.5f)));
        l.setColour(juce::Label::textColourId, Palette::textMuted);
        addAndMakeVisible(l);
    };
    setupLbl(rootLbl, "Root");
    setupLbl(filterModeLbl, "Filter");
    setupLbl(chokeLbl, "Choke");

    for (int n = 36; n <= 84; ++n)
        rootCombo.addItem(juce::MidiMessage::getMidiNoteName(n, true, true, 3), n + 1);
    rootCombo.onChange = [this] { if (!updatingUI) { currentSlot.rootMidiNote = rootCombo.getSelectedId() - 1; notifyChanged(); } };
    addAndMakeVisible(rootCombo);

    filterModeCombo.addItem("LP", 1);
    filterModeCombo.addItem("HP", 2);
    filterModeCombo.addItem("BP", 3);
    filterModeCombo.onChange = [this] { if (!updatingUI) { currentSlot.filterMode = filterModeCombo.getSelectedId() - 1; notifyChanged(); } };
    addAndMakeVisible(filterModeCombo);

    chokeCombo.addItem("-", 1);
    chokeCombo.addItem("1", 2);
    chokeCombo.addItem("2", 3);
    chokeCombo.addItem("3", 4);
    chokeCombo.addItem("4", 5);
    chokeCombo.onChange = [this] { if (!updatingUI) { currentSlot.chokeGroup = chokeCombo.getSelectedId() - 1; notifyChanged(); } };
    addAndMakeVisible(chokeCombo);

    configureMiniRotary(tuneSlider, -24.0, 24.0, 0.1, " st");
    configureMiniRotary(resSlider, 0.5, 6.0, 0.05, "");
    configureMiniRotary(gainSlider, -24.0, 12.0, 0.1, " dB");
    configureMiniRotary(panSlider, -1.0, 1.0, 0.01, "");
    configureMiniRotary(attackSlider, 0.5, 500.0, 0.5, " ms");
    configureMiniRotary(releaseSlider, 10.0, 2500.0, 1.0, " ms");
    configureMiniRotary(cutoffSlider, 150.0, 20000.0, 10.0, " Hz");
    cutoffSlider.setSkewFactorFromMidPoint(2400.0);
    configureMiniRotary(bpmSlider, 50.0, 220.0, 0.5, "");
    configureMiniRotary(startSlider, 0.0, 0.95, 0.005, "");
    configureMiniRotary(endSlider, 0.05, 1.0, 0.005, "");

    tuneSlider.onValueChange    = [this] { if (!updatingUI) { currentSlot.tuneSemitones = static_cast<float>(tuneSlider.getValue()); notifyChanged(); } };
    resSlider.onValueChange     = [this] { if (!updatingUI) { currentSlot.resonance = static_cast<float>(resSlider.getValue()); notifyChanged(); } };
    gainSlider.onValueChange    = [this] { if (!updatingUI) { currentSlot.gainDb = static_cast<float>(gainSlider.getValue()); notifyChanged(); } };
    panSlider.onValueChange     = [this] { if (!updatingUI) { currentSlot.pan = static_cast<float>(panSlider.getValue()); notifyChanged(); } };
    attackSlider.onValueChange  = [this] { if (!updatingUI) { currentSlot.attackMs = static_cast<float>(attackSlider.getValue()); notifyChanged(); } };
    releaseSlider.onValueChange = [this] { if (!updatingUI) { currentSlot.releaseMs = static_cast<float>(releaseSlider.getValue()); notifyChanged(); } };
    cutoffSlider.onValueChange  = [this] { if (!updatingUI) { currentSlot.cutoffHz = static_cast<float>(cutoffSlider.getValue()); notifyChanged(); } };
    bpmSlider.onValueChange     = [this] { if (!updatingUI) { currentSlot.originalBpm = bpmSlider.getValue(); notifyChanged(); } };
    startSlider.onValueChange   = [this] {
        if (!updatingUI) {
            currentSlot.startNorm = static_cast<float>(juce::jmin(startSlider.getValue(), endSlider.getValue() - 0.02));
            notifyChanged(); repaint();
        }
    };
    endSlider.onValueChange = [this] {
        if (!updatingUI) {
            currentSlot.endNorm = static_cast<float>(juce::jmax(endSlider.getValue(), startSlider.getValue() + 0.02));
            notifyChanged(); repaint();
        }
    };

    configureMiniRotary(edDriveSlider, 0.0, 1.0, 0.01, "");
    configureMiniRotary(edDelayMixSlider, 0.0, 0.85, 0.01, "");
    configureMiniRotary(edDelayFbSlider, 0.0, 0.82, 0.01, "");
    configureMiniRotary(edEqLowSlider, -12.0, 12.0, 0.1, " dB");
    configureMiniRotary(edEqMidSlider, -12.0, 12.0, 0.1, " dB");
    configureMiniRotary(edEqHighSlider, -12.0, 12.0, 0.1, " dB");
    configureMiniRotary(edCompSlider, 0.0, 1.0, 0.01, "");
    configureMiniRotary(edRevSlider, 0.0, 1.0, 0.01, "");
    configureMiniRotary(edOutSlider, -24.0, 6.0, 0.1, " dB");

    edOpenFxBtn.onClick  = [this] { setTab(Tab::FXRack); };
    edOpenSeqBtn.onClick = [this] { setTab(Tab::Sequencer); };
    addAndMakeVisible(edOpenFxBtn);
    addAndMakeVisible(edOpenSeqBtn);

    // --- TAB 2: FX 4-CARD TOP + 3-CARD BOTTOM RACK ---
    auto setupFxMacroKnob = [this](juce::Slider& s, int iconType) {
        s.setSliderStyle(juce::Slider::RotaryVerticalDrag);
        s.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        s.setRotaryParameters(juce::MathConstants<float>::pi * 1.22f, juce::MathConstants<float>::pi * 2.78f, true);
        s.getProperties().set("macroIconType", iconType);
        s.onValueChange = [this] { if (activeTab == Tab::FXRack) repaint(); };
        s.setPopupDisplayEnabled(true, false, this);
        addAndMakeVisible(s);
    };
    setupFxMacroKnob(fxLofiSlider, 0);
    setupFxMacroKnob(fxTransSlider, 1);
    setupFxMacroKnob(fxWidthSlider, 2);
    setupFxMacroKnob(fxRevSlider, 3);

    configureMiniRotary(driveSlider, 0.0, 1.0, 0.01, "");
    configureMiniRotary(delayMixSlider, 0.0, 0.85, 0.01, "");
    configureMiniRotary(delayFbSlider, 0.0, 0.82, 0.01, "");
    configureMiniRotary(eqLowSlider, -12.0, 12.0, 0.1, " dB");
    configureMiniRotary(eqMidSlider, -12.0, 12.0, 0.1, " dB");
    configureMiniRotary(eqHighSlider, -12.0, 12.0, 0.1, " dB");
    configureMiniRotary(compSlider, 0.0, 1.0, 0.01, "");
    configureMiniRotary(outGainSlider, -24.0, 6.0, 0.1, " dB");

    for (auto* eqs : { &eqLowSlider, &eqMidSlider, &eqHighSlider })
        eqs->onValueChange = [this] { if (activeTab == Tab::FXRack) repaint(); };

    delayDivCombo.addItem("1/4", 1);
    delayDivCombo.addItem("1/8", 2);
    delayDivCombo.addItem("1/8d", 3);
    delayDivCombo.addItem("1/16", 4);
    addAndMakeVisible(delayDivCombo);

    resetFxBtn.onClick = [this] {
        driveSlider.setValue(0.12); delayMixSlider.setValue(0.14); delayFbSlider.setValue(0.32);
        eqLowSlider.setValue(0.0); eqMidSlider.setValue(0.0); eqHighSlider.setValue(0.0);
        compSlider.setValue(0.22); outGainSlider.setValue(0.0);
        repaint();
    };
    addAndMakeVisible(resetFxBtn);

    // --- TAB 3: SEQUENCER TAB ---
    seqPlayBtn.setColour(juce::ToggleButton::textColourId, Palette::goldBright);
    seqPlayBtn.setColour(juce::ToggleButton::tickColourId, Palette::goldBright);
    addAndMakeVisible(seqPlayBtn);

    seqStyleCombo.addItem("Thala: Geta Bera 4/4", 1);
    seqStyleCombo.addItem("Thala: Yak Bera 6/8", 2);
    seqStyleCombo.addItem("Thala: Thammattama March", 3);
    seqStyleCombo.setSelectedId(1, juce::dontSendNotification);
    seqStyleCombo.onChange = [this] { if (!updatingUI && onLoadThalaStyle) onLoadThalaStyle(seqStyleCombo.getSelectedId() - 1); };
    addAndMakeVisible(seqStyleCombo);

    seqRateCombo.addItem("Rate: 1/8", 1);
    seqRateCombo.addItem("Rate: 1/16", 2);
    seqRateCombo.addItem("Rate: 1/16 Triplet", 3);
    seqRateCombo.setSelectedId(2, juce::dontSendNotification);
    seqRateCombo.onChange = [this] {
        if (!updatingUI && onSequencerModified) {
            seqPattern.rateDivision = seqRateCombo.getSelectedId() - 1;
            onSequencerModified(seqPattern);
        }
    };
    addAndMakeVisible(seqRateCombo);

    for (size_t l = 0; l < 4; ++l)
    {
        for (int s = 0; s < kNumSlots; ++s)
            laneTargetCombos[l].addItem(cachedSlots[static_cast<size_t>(s)].name, s + 1);
        laneTargetCombos[l].onChange = [this, l] {
            if (!updatingUI && onSequencerModified) {
                seqPattern.lanes[l].targetSlot = laneTargetCombos[l].getSelectedId() - 1;
                onSequencerModified(seqPattern);
            }
        };
        addAndMakeVisible(laneTargetCombos[l]);
    }

    // --- TAB 4: SETTINGS (2 Symmetrical Dense Dark-Gold Cards + Footer) ---
    bpmMinusBtn.onClick      = [this] { if (onRequestTempoDelta) onRequestTempoDelta(-2.0); };
    bpmPlusBtn.onClick       = [this] { if (onRequestTempoDelta) onRequestTempoDelta(2.0); };
    tempoModeSetBtn.onClick  = [this] { if (onRequestTempoModeToggle) onRequestTempoModeToggle(); };
    tempoResetSetBtn.onClick = [this] { if (onRequestTempoReset) onRequestTempoReset(); };
    tempoResetSetBtn.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff252936));

    auto updateScalePills = [this](int idx, float scale) {
        selectedScaleIdx = idx;
        scale75Btn.setToggleState(idx == 0, juce::dontSendNotification);
        scale100Btn.setToggleState(idx == 1, juce::dontSendNotification);
        scale125Btn.setToggleState(idx == 2, juce::dontSendNotification);
        if (onRequestResize) onRequestResize(scale);
    };
    scale75Btn.setClickingTogglesState(true);
    scale100Btn.setClickingTogglesState(true);
    scale125Btn.setClickingTogglesState(true);
    scale100Btn.setToggleState(true, juce::dontSendNotification);
    scale75Btn.onClick  = [updateScalePills] { updateScalePills(0, 0.80f); };
    scale100Btn.onClick = [updateScalePills] { updateScalePills(1, 1.00f); };
    scale125Btn.onClick = [updateScalePills] { updateScalePills(2, 1.20f); };

    auto updateFadePills = [this](int idx) {
        selectedFadeIdx = idx;
        fade15Btn.setToggleState(idx == 0, juce::dontSendNotification);
        fade30Btn.setToggleState(idx == 1, juce::dontSendNotification);
        fade60Btn.setToggleState(idx == 2, juce::dontSendNotification);
    };
    fade15Btn.setClickingTogglesState(true);
    fade30Btn.setClickingTogglesState(true);
    fade60Btn.setClickingTogglesState(true);
    fade30Btn.setToggleState(true, juce::dontSendNotification);
    fade15Btn.onClick = [updateFadePills] { updateFadePills(0); };
    fade30Btn.onClick = [updateFadePills] { updateFadePills(1); };
    fade60Btn.onClick = [updateFadePills] { updateFadePills(2); };

    pbRangeCombo.addItem("+/- 2 Semitones", 1);
    pbRangeCombo.addItem("+/- 7 Semitones", 2);
    pbRangeCombo.addItem("+/- 12 Semitones", 3);
    pbRangeCombo.setSelectedId(2, juce::dontSendNotification);
    addAndMakeVisible(pbRangeCombo);

    warmLimiterBtn.setClickingTogglesState(true);
    warmLimiterBtn.setToggleState(true, juce::dontSendNotification);
    warmLimiterBtn.onClick = [this] {
        warmLimiterBtn.setButtonText(warmLimiterBtn.getToggleState() ? "Warm Safety ON" : "Bypassed");
    };

    octaveShiftCombo.addItem("-2 Octaves", 1);
    octaveShiftCombo.addItem("-1 Octave", 2);
    octaveShiftCombo.addItem("0 (Default)", 3);
    octaveShiftCombo.addItem("+1 Octave", 4);
    octaveShiftCombo.addItem("+2 Octaves", 5);
    addAndMakeVisible(octaveShiftCombo);

    velCurveCombo.addItem("Soft Curve", 1);
    velCurveCombo.addItem("Medium (Default)", 2);
    velCurveCombo.addItem("Hard / Punchy", 3);
    velCurveCombo.addItem("Linear Full", 4);
    velCurveCombo.setSelectedId(2, juce::dontSendNotification);
    addAndMakeVisible(velCurveCombo);

    relocateBtn.setColour(juce::TextButton::buttonColourId, Palette::goldBright);
    relocateBtn.setColour(juce::TextButton::textColourOffId, juce::Colour(0xff111318));
    relocateBtn.onClick    = [this] { if (onRequestLoadPack) onRequestLoadPack(); };
    loadPackSetBtn.onClick = [this] { if (onRequestLoadPack) onRequestLoadPack(); };
    changeBgBtn.onClick    = [this] { if (onRequestChangeBg) onRequestChangeBg(); };
    openSeqSetBtn.setColour(juce::TextButton::buttonColourId, Palette::goldDim);
    openSeqSetBtn.onClick  = [this] { setTab(Tab::Sequencer); };

    for (auto* b : { &bpmMinusBtn, &bpmPlusBtn, &tempoModeSetBtn, &tempoResetSetBtn,
                     &scale75Btn, &scale100Btn, &scale125Btn,
                     &fade15Btn, &fade30Btn, &fade60Btn, &warmLimiterBtn,
                     &relocateBtn, &loadPackSetBtn, &changeBgBtn, &openSeqSetBtn })
        addAndMakeVisible(*b);

    updateTabVisibility();
}

void EditPanel::attachMasterFX(juce::AudioProcessorValueTreeState& apvts)
{
    fxLofiAtt   = std::make_unique<SliderAtt>(apvts, "lofi", fxLofiSlider);
    fxTransAtt  = std::make_unique<SliderAtt>(apvts, "transient", fxTransSlider);
    fxWidthAtt  = std::make_unique<SliderAtt>(apvts, "width", fxWidthSlider);
    fxRevAtt    = std::make_unique<SliderAtt>(apvts, "reverb", fxRevSlider);

    driveAtt    = std::make_unique<SliderAtt>(apvts, "drive", driveSlider);
    delayMixAtt = std::make_unique<SliderAtt>(apvts, "delayMix", delayMixSlider);
    delayFbAtt  = std::make_unique<SliderAtt>(apvts, "delayFeedback", delayFbSlider);
    delayDivAtt = std::make_unique<ComboAtt>(apvts, "delayDiv", delayDivCombo);
    compAtt     = std::make_unique<SliderAtt>(apvts, "compAmount", compSlider);
    eqLowAtt    = std::make_unique<SliderAtt>(apvts, "eqLow", eqLowSlider);
    eqMidAtt    = std::make_unique<SliderAtt>(apvts, "eqMid", eqMidSlider);
    eqHighAtt   = std::make_unique<SliderAtt>(apvts, "eqHigh", eqHighSlider);
    outGainAtt  = std::make_unique<SliderAtt>(apvts, "outputGain", outGainSlider);

    edDriveAtt    = std::make_unique<SliderAtt>(apvts, "drive", edDriveSlider);
    edDelayMixAtt = std::make_unique<SliderAtt>(apvts, "delayMix", edDelayMixSlider);
    edDelayFbAtt  = std::make_unique<SliderAtt>(apvts, "delayFeedback", edDelayFbSlider);
    edEqLowAtt    = std::make_unique<SliderAtt>(apvts, "eqLow", edEqLowSlider);
    edEqMidAtt    = std::make_unique<SliderAtt>(apvts, "eqMid", edEqMidSlider);
    edEqHighAtt   = std::make_unique<SliderAtt>(apvts, "eqHigh", edEqHighSlider);
    edCompAtt     = std::make_unique<SliderAtt>(apvts, "compAmount", edCompSlider);
    edRevAtt      = std::make_unique<SliderAtt>(apvts, "reverb", edRevSlider);
    edOutAtt      = std::make_unique<SliderAtt>(apvts, "outputGain", edOutSlider);

    seqPlayAtt     = std::make_unique<ButtonAtt>(apvts, "seqPlay", seqPlayBtn);
    octaveShiftAtt = std::make_unique<ComboAtt>(apvts, "octaveShift", octaveShiftCombo);
}

void EditPanel::setLibraryInfo(const juce::String& packPath, const juce::String& author, double hostBpm,
                               const juce::String& falconId, bool falconReq, bool falconActivated)
{
    libraryPathText = packPath.isNotEmpty() ? packPath : "Bundled Panchathurya Pack";
    authorText = author;
    currentHostBpm = hostBpm;
    falconIdText = falconId;
    falconRequiredFlag = falconReq;
    falconActivatedFlag = falconActivated;
    repaint();
}

void EditPanel::setCustomerLocked(bool locked)
{
    customerLocked = locked;
    nameEditor.setReadOnly(locked);
    instEditor.setReadOnly(locked);
    if (locked && activeTab == Tab::Sample)
        activeTab = Tab::FXRack;
    updateTabVisibility();
    repaint();
}

void EditPanel::setTab(Tab t)
{
    if (customerLocked && t == Tab::Sample)
        t = Tab::FXRack;
    activeTab = t;
    tabSampleBtn.setToggleState(t == Tab::Sample, juce::dontSendNotification);
    tabFxBtn.setToggleState(t == Tab::FXRack, juce::dontSendNotification);
    tabSeqBtn.setToggleState(t == Tab::Sequencer, juce::dontSendNotification);
    tabSettingsBtn.setToggleState(t == Tab::Settings, juce::dontSendNotification);
    updateTabVisibility();
    repaint();
}

void EditPanel::updateTabVisibility()
{
    const bool sVis = (activeTab == Tab::Sample) && !customerLocked;
    const bool fVis = (activeTab == Tab::FXRack);
    const bool qVis = (activeTab == Tab::Sequencer);
    const bool gVis = (activeTab == Tab::Settings);

    tabSampleBtn.setVisible(!customerLocked);
    savePackBtn.setVisible(!customerLocked);

    for (auto* c : std::initializer_list<juce::Component*>{
        &headerLabel, &nameEditor, &instEditor, &slotVarCombo, &auditionBtn,
        &loopBtn, &pitchedBtn, &reverseBtn, &rootLbl, &rootCombo, &filterModeLbl, &filterModeCombo,
        &chokeLbl, &chokeCombo,
        &gainSlider, &panSlider, &tuneSlider, &cutoffSlider, &resSlider,
        &attackSlider, &releaseSlider, &bpmSlider, &startSlider, &endSlider,
        &edDriveSlider, &edDelayMixSlider, &edDelayFbSlider,
        &edEqLowSlider, &edEqMidSlider, &edEqHighSlider, &edCompSlider, &edRevSlider, &edOutSlider,
        &edOpenFxBtn, &edOpenSeqBtn })
    {
        c->setVisible(sVis);
    }
    loadWavBtn.setVisible(sVis && !customerLocked);
    importFolderBtn.setVisible(sVis && !customerLocked);

    for (auto* c : std::initializer_list<juce::Component*>{
        &fxLofiSlider, &fxTransSlider, &fxWidthSlider, &fxRevSlider,
        &driveSlider, &delayMixSlider, &delayFbSlider, &delayDivCombo,
        &compSlider, &eqLowSlider, &eqMidSlider, &eqHighSlider, &outGainSlider, &resetFxBtn })
    {
        c->setVisible(fVis);
    }

    for (auto* c : std::initializer_list<juce::Component*>{ &seqPlayBtn, &seqStyleCombo, &seqRateCombo })
        c->setVisible(qVis);
    for (auto& cb : laneTargetCombos)
        cb.setVisible(qVis);

    for (auto* c : std::initializer_list<juce::Component*>{
        &bpmMinusBtn, &bpmPlusBtn, &tempoModeSetBtn, &tempoResetSetBtn,
        &scale75Btn, &scale100Btn, &scale125Btn,
        &fade15Btn, &fade30Btn, &fade60Btn, &pbRangeCombo, &warmLimiterBtn,
        &octaveShiftCombo, &velCurveCombo, &openSeqSetBtn })
    {
        c->setVisible(gVis);
    }
    relocateBtn.setVisible(gVis && !customerLocked);
    loadPackSetBtn.setVisible(gVis && !customerLocked);
    changeBgBtn.setVisible(gVis && !customerLocked);
}

void EditPanel::setSlot(const SlotData& slot)
{
    updatingUI = true;
    currentSlot = slot;

    const juce::String noteName = juce::MidiMessage::getMidiNoteName(slot.midiNote, true, true, 3);
    headerLabel.setText("SLOT " + juce::String(slot.slotIndex + 1) + " • " + noteName, juce::dontSendNotification);

    nameEditor.setText(slot.name, juce::dontSendNotification);
    instEditor.setText(slot.instrument, juce::dontSendNotification);
    const int varId = slot.variation.equalsIgnoreCase("Fills") ? 2 : (slot.variation.equalsIgnoreCase("Oneshot") ? 3 : 1);
    slotVarCombo.setSelectedId(varId, juce::dontSendNotification);

    loopBtn.setToggleState(slot.isLoop, juce::dontSendNotification);
    pitchedBtn.setToggleState(slot.isPitched, juce::dontSendNotification);
    reverseBtn.setToggleState(slot.reverse, juce::dontSendNotification);

    gainSlider.setValue(slot.gainDb, juce::dontSendNotification);
    panSlider.setValue(slot.pan, juce::dontSendNotification);
    tuneSlider.setValue(slot.tuneSemitones, juce::dontSendNotification);
    startSlider.setValue(slot.startNorm, juce::dontSendNotification);
    endSlider.setValue(slot.endNorm, juce::dontSendNotification);
    attackSlider.setValue(slot.attackMs, juce::dontSendNotification);
    releaseSlider.setValue(slot.releaseMs, juce::dontSendNotification);
    cutoffSlider.setValue(slot.cutoffHz, juce::dontSendNotification);
    resSlider.setValue(slot.resonance, juce::dontSendNotification);
    bpmSlider.setValue(slot.originalBpm, juce::dontSendNotification);
    rootCombo.setSelectedId(slot.rootMidiNote + 1, juce::dontSendNotification);
    filterModeCombo.setSelectedId(slot.filterMode + 1, juce::dontSendNotification);
    chokeCombo.setSelectedId(slot.chokeGroup + 1, juce::dontSendNotification);

    updatingUI = false;
    repaint();
}

void EditPanel::setSequencerPattern(const SequencerPattern& pattern, const std::array<SlotData, kNumSlots>& slots)
{
    updatingUI = true;
    seqPattern = pattern;
    cachedSlots = slots;

    seqRateCombo.setSelectedId(pattern.rateDivision + 1, juce::dontSendNotification);
    for (size_t l = 0; l < 4; ++l)
    {
        laneTargetCombos[l].clear(juce::dontSendNotification);
        for (int s = 0; s < kNumSlots; ++s)
            laneTargetCombos[l].addItem(slots[static_cast<size_t>(s)].name, s + 1);
        const int target = (l < pattern.lanes.size()) ? pattern.lanes[l].targetSlot : static_cast<int>(24 + l);
        laneTargetCombos[l].setSelectedId(target + 1, juce::dontSendNotification);
    }
    updatingUI = false;
    repaint();
}

void EditPanel::setCurrentSeqStep(int step)
{
    if (activeSeqStep != step)
    {
        activeSeqStep = step;
        if (activeTab == Tab::Sequencer)
            repaint(seqGridBounds);
    }
}

void EditPanel::setPlayhead(float normPos)
{
    if (std::abs(playheadNorm - normPos) > 0.005f)
    {
        playheadNorm = normPos;
        if (activeTab == Tab::Sample)
            repaint(waveformBounds);
    }
}

void EditPanel::notifyChanged()
{
    if (onSlotModified)
        onSlotModified(currentSlot);
}

void EditPanel::mouseDown(const juce::MouseEvent& e)
{
    if (activeTab != Tab::Sequencer || !seqGridBounds.contains(e.getPosition()))
        return;

    const float cellW = static_cast<float>(seqGridBounds.getWidth()) / 16.0f;
    const float cellH = static_cast<float>(seqGridBounds.getHeight()) / 4.0f;
    const int col = juce::jlimit(0, 15, static_cast<int>((e.position.x - seqGridBounds.getX()) / cellW));
    const int row = juce::jlimit(0, 3, static_cast<int>((e.position.y - seqGridBounds.getY()) / cellH));

    if (row >= static_cast<int>(seqPattern.lanes.size()))
        return;
    auto& cell = seqPattern.lanes[static_cast<size_t>(row)].steps[static_cast<size_t>(col)];
    cell = static_cast<uint8_t>((cell + 1) % 3);
    if (onSequencerModified)
        onSequencerModified(seqPattern);
    repaint(seqGridBounds);
}

static void drawDarkModuleCard(juce::Graphics& g, juce::Rectangle<float> card, const juce::String& title, const juce::String& tag = "")
{
    g.setColour(juce::Colour(0xff15171e));
    g.fillRoundedRectangle(card, 9.0f);
    g.setColour(juce::Colour(0x22ffffff));
    g.drawRoundedRectangle(card.reduced(0.5f), 9.0f, 1.0f);

    g.setColour(Palette::textMuted);
    g.setFont(juce::Font(juce::FontOptions(10.0f, juce::Font::bold)));
    g.drawText(title, card.getX() + 10.0f, card.getY() + 6.0f, card.getWidth() - 60.0f, 14.0f, juce::Justification::centredLeft);

    if (tag.isNotEmpty())
    {
        g.setColour(Palette::goldBright);
        g.setFont(juce::Font(juce::FontOptions(9.5f, juce::Font::bold)));
        g.drawText(tag, card.getRight() - 116.0f, card.getY() + 6.0f, 106.0f, 14.0f, juce::Justification::centredRight);
    }

    g.setColour(juce::Colour(0x14ffffff));
    g.drawLine(card.getX() + 8.0f, card.getY() + 23.0f, card.getRight() - 8.0f, card.getY() + 23.0f, 1.0f);
}

void EditPanel::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    g.setColour(juce::Colour(0xf21e2028));
    g.fillRoundedRectangle(bounds, 12.0f);
    g.setColour(Palette::glassBorder);
    g.drawRoundedRectangle(bounds.reduced(0.5f), 12.0f, 1.0f);

    auto area = getLocalBounds().reduced(16);
    area.removeFromTop(36);

    if (activeTab == Tab::Sample)
    {
        auto a = area;
        a.removeFromTop(34);
        auto midRow = a.removeFromTop(172);
        auto leftCard = midRow.removeFromLeft(224).toFloat();
        midRow.removeFromLeft(10);
        auto rightCard = midRow.removeFromRight(284).toFloat();
        midRow.removeFromRight(10);
        auto centerCard = midRow.toFloat();

        drawDarkModuleCard(g, leftCard, "TRIGGER & VOICE", "SLOT " + juce::String(currentSlot.slotIndex + 1));
        drawDarkModuleCard(g, centerCard, "WAVEFORM & LOOP REGION", currentSlot.isLoop ? "LOOP ON" : "ONE-SHOT");
        drawDarkModuleCard(g, rightCard, "SAMPLE SHAPING KNOBS", "2x4 DSP");

        // Paint crisp centered micro-labels above the 8 rotary knobs inside rightCard
        const char* knobLabels[8] = { "Pitch", "Reso", "Vol", "Pan", "Attack", "Release", "Hi Cut", "BPM" };
        auto rInner = rightCard.reduced(8.0f, 4.0f).withTrimmedTop(22.0f);
        const float kw = rInner.getWidth() / 4.0f;
        const float kh = rInner.getHeight() / 2.0f;
        g.setColour(Palette::textMuted);
        g.setFont(juce::Font(juce::FontOptions(9.5f, juce::Font::bold)));
        for (int idx = 0; idx < 8; ++idx)
        {
            const float cx = rInner.getX() + (idx % 4) * kw;
            const float cy = rInner.getY() + (idx / 4) * kh;
            g.drawText(knobLabels[idx], cx, cy, kw, 12.0f, juce::Justification::centred);
        }

        // Waveform frame & beat grid inside centerCard
        auto wf = waveformBounds.toFloat();
        g.setColour(juce::Colour(0xff26241d));
        g.fillRoundedRectangle(wf, 7.0f);
        g.setColour(Palette::gold.withAlpha(0.32f));
        g.drawRoundedRectangle(wf, 7.0f, 1.0f);

        g.setColour(juce::Colour(0x12ffffff));
        for (int i = 1; i < 8; ++i)
        {
            const float gx = wf.getX() + (wf.getWidth() * i) / 8.0f;
            g.drawVerticalLine(static_cast<int>(gx), wf.getY() + 2.0f, wf.getBottom() - 2.0f);
        }

        if (currentSlot.hasAudio())
        {
            const auto& buf = *currentSlot.audioData;
            const int numSamples = buf.getNumSamples();
            const float* data = buf.getReadPointer(0);
            const int widthPx = juce::jmax(1, waveformBounds.getWidth() - 8);
            const float midY = wf.getCentreY();
            const float halfH = wf.getHeight() * 0.42f;

            const float xStart = wf.getX() + 4.0f + currentSlot.startNorm * widthPx;
            const float xEnd = wf.getX() + 4.0f + currentSlot.endNorm * widthPx;
            g.setColour(juce::Colour(0x24e8d48a));
            g.fillRect(xStart, wf.getY() + 2.0f, juce::jmax(1.0f, xEnd - xStart), wf.getHeight() - 4.0f);

            for (int px = 0; px < widthPx; ++px)
            {
                const int s0 = static_cast<int>(static_cast<double>(px) / widthPx * numSamples);
                const int s1 = juce::jmin(numSamples, static_cast<int>(static_cast<double>(px + 1) / widthPx * numSamples));
                float pk = 0.0f;
                for (int s = s0; s < s1; s += juce::jmax(1, (s1 - s0) / 16))
                    pk = juce::jmax(pk, std::abs(data[s]));

                const float x = wf.getX() + 4.0f + static_cast<float>(px);
                g.setColour((x >= xStart && x <= xEnd) ? juce::Colour(0xffe6d48a) : Palette::textMuted.withAlpha(0.28f));
                g.drawVerticalLine(static_cast<int>(x), midY - pk * halfH, midY + pk * halfH);
            }

            g.setColour(Palette::goldBright);
            g.drawVerticalLine(static_cast<int>(xStart), wf.getY() + 2.0f, wf.getBottom() - 2.0f);
            g.drawVerticalLine(static_cast<int>(xEnd), wf.getY() + 2.0f, wf.getBottom() - 2.0f);

            if (playheadNorm > 0.001f)
            {
                const float phX = xStart + playheadNorm * (xEnd - xStart);
                g.setColour(juce::Colours::white);
                g.drawVerticalLine(static_cast<int>(phX), wf.getY() + 2.0f, wf.getBottom() - 2.0f);
            }
        }

        // Bottom 4 Structured Cards
        a.removeFromTop(10);
        const int cardW = (a.getWidth() - 30) / 4;
        const char* bTitles[4] = { "SAMPLE TRIM & LOOP", "ANALOG & DELAY BUS", "3-BAND EQ & GLUE", "SPACE & QUICK NAV" };
        const char* bTags[4]   = { "Bus 1", "Bus 2", "Bus 3", "Bus 4" };
        const char* bKnobs[4][4] = {
            { "Start", "End", nullptr, nullptr },
            { "Drive", "Delay Mix", "Fdbk", nullptr },
            { "EQ Low", "EQ Mid", "EQ High", "Glue" },
            { "Reverb", "Output", nullptr, nullptr }
        };
        const int bCounts[4] = { 2, 3, 4, 2 };

        for (int i = 0; i < 4; ++i)
        {
            auto bc = juce::Rectangle<float>(static_cast<float>(a.getX() + i * (cardW + 10)),
                                             static_cast<float>(a.getY()),
                                             static_cast<float>(cardW),
                                             static_cast<float>(a.getHeight()));
            drawDarkModuleCard(g, bc, bTitles[i], bTags[i]);

            auto inner = bc.reduced(6.0f, 4.0f).withTrimmedTop(24.0f);
            if (i == 3) inner.removeFromBottom(26.0f);
            const int cnt = bCounts[i];
            const float kw2 = inner.getWidth() / static_cast<float>(cnt);
            g.setColour(Palette::textMuted);
            g.setFont(juce::Font(juce::FontOptions(9.5f, juce::Font::bold)));
            for (int k = 0; k < cnt; ++k)
                g.drawText(bKnobs[i][k], inner.getX() + k * kw2, inner.getY(), kw2, 12.0f, juce::Justification::centred);
        }
    }
    else if (activeTab == Tab::FXRack)
    {
        auto a = area;
        auto topCards = a.removeFromTop(180);
        const int cardW = (topCards.getWidth() - 36) / 4;
        const char* cardTitles[4] = { "LOFI ENGINE", "TRANSIENT SHAPER", "STEREO WIDTH", "SACRED REVERB" };
        const double vals[4] = { fxLofiSlider.getValue(), fxTransSlider.getValue(), fxWidthSlider.getValue(), fxRevSlider.getValue() };

        for (int i = 0; i < 4; ++i)
        {
            auto card = juce::Rectangle<float>(static_cast<float>(topCards.getX() + i * (cardW + 12)),
                                               static_cast<float>(topCards.getY()),
                                               static_cast<float>(cardW),
                                               static_cast<float>(topCards.getHeight()));
            drawDarkModuleCard(g, card, cardTitles[i], juce::String(juce::roundToInt(vals[i] * 100.0)) + "%");

            // Visualizer box
            auto vz = card.reduced(12.0f, 4.0f).withTrimmedTop(24.0f).removeFromTop(44.0f);
            g.setColour(juce::Colour(0xff0d0f14));
            g.fillRoundedRectangle(vz, 5.0f);
            g.setColour(juce::Colour(0x18ffffff));
            g.drawRoundedRectangle(vz, 5.0f, 1.0f);

            const float v = static_cast<float>(vals[i]);
            juce::Path p;
            if (i == 0)
            {
                // LoFi bit-crushed sine wave
                const float steps = juce::jmax(3.0f, 22.0f - v * 18.0f);
                for (int px = 0; px < 48; ++px)
                {
                    const float norm = static_cast<float>(px) / 47.0f;
                    float y = std::sin(norm * juce::MathConstants<float>::twoPi);
                    y = std::round(y * steps) / steps;
                    const float x = vz.getX() + 6.0f + norm * (vz.getWidth() - 12.0f);
                    const float py = vz.getCentreY() - y * (vz.getHeight() * 0.36f);
                    if (px == 0) p.startNewSubPath(x, py); else p.lineTo(x, py);
                }
                g.setColour(Palette::goldBright);
                g.strokePath(p, juce::PathStrokeType(1.6f));
            }
            else if (i == 1)
            {
                // Transient spike envelope
                const float attPk = 0.40f + v * 0.52f;
                p.startNewSubPath(vz.getX() + 8.0f, vz.getBottom() - 6.0f);
                p.lineTo(vz.getX() + 34.0f, vz.getBottom() - 6.0f - attPk * (vz.getHeight() - 12.0f));
                p.quadraticTo(vz.getCentreX(), vz.getCentreY() + 4.0f, vz.getRight() - 8.0f, vz.getBottom() - 6.0f);
                g.setColour(Palette::goldBright.withAlpha(0.18f));
                g.fillPath(p);
                g.setColour(Palette::goldBright);
                g.strokePath(p, juce::PathStrokeType(1.6f));
            }
            else if (i == 2)
            {
                // Stereo Lissajous ellipse
                const float rx = 10.0f + v * (vz.getWidth() * 0.34f);
                const float ry = vz.getHeight() * 0.34f;
                g.setColour(Palette::teal.withAlpha(0.55f));
                g.drawEllipse(vz.getCentreX() - rx, vz.getCentreY() - ry, rx * 2.0f, ry * 2.0f, 1.3f);
                g.setColour(Palette::goldBright);
                g.drawEllipse(vz.getCentreX() - rx * 0.65f, vz.getCentreY() - ry * 0.68f, rx * 1.3f, ry * 1.36f, 1.5f);
            }
            else
            {
                // Reverb room impulse tail
                const float tail = (vz.getWidth() - 18.0f) * (0.35f + v * 0.62f);
                p.startNewSubPath(vz.getX() + 10.0f, vz.getBottom() - 6.0f);
                p.lineTo(vz.getX() + 18.0f, vz.getY() + 8.0f);
                p.quadraticTo(vz.getX() + 14.0f + tail * 0.38f, vz.getCentreY(), vz.getX() + 10.0f + tail, vz.getBottom() - 6.0f);
                g.setColour(Palette::goldBright.withAlpha(0.20f));
                g.fillPath(p);
                g.setColour(Palette::goldBright);
                g.strokePath(p, juce::PathStrokeType(1.6f));
            }
        }

        // Bottom 3 Symmetrical FX Module Cards
        a.removeFromTop(10);
        const int bCardW = (a.getWidth() - 24) / 3;
        const char* fTitles[3] = { "ANALOG DRIVE & TEMPO DELAY", "3-BAND MASTER EQ", "DYNAMICS & OUTPUT STAGE" };
        const char* fTags[3]   = { "SYNC", "CURVE", "LIMITER ON" };
        for (int i = 0; i < 3; ++i)
        {
            auto card = juce::Rectangle<float>(static_cast<float>(a.getX() + i * (bCardW + 12)),
                                               static_cast<float>(a.getY()),
                                               static_cast<float>(bCardW),
                                               static_cast<float>(a.getHeight()));
            drawDarkModuleCard(g, card, fTitles[i], fTags[i]);

            auto inner = card.reduced(8.0f, 6.0f).withTrimmedTop(24.0f);
            if (i == 0)
            {
                auto kRow = inner.withTrimmedBottom(28.0f);
                const float kw = kRow.getWidth() / 3.0f;
                const char* lbls[3] = { "Analog Drive", "Delay Mix", "Feedback" };
                g.setColour(Palette::textMuted);
                g.setFont(juce::Font(juce::FontOptions(9.5f, juce::Font::bold)));
                for (int k = 0; k < 3; ++k)
                    g.drawText(lbls[k], kRow.getX() + k * kw, kRow.getY(), kw, 12.0f, juce::Justification::centred);
                g.drawText("Delay Sync:", inner.getX() + 12.0f, inner.getBottom() - 22.0f, 80.0f, 18.0f, juce::Justification::centredLeft);
            }
            else if (i == 1)
            {
                // Paint live 3-band EQ curve preview
                auto eqVz = inner.removeFromTop(24.0f);
                g.setColour(juce::Colour(0xff0d0f14));
                g.fillRoundedRectangle(eqVz, 4.0f);
                g.setColour(juce::Colour(0x18ffffff));
                g.drawLine(eqVz.getX() + 4.0f, eqVz.getCentreY(), eqVz.getRight() - 4.0f, eqVz.getCentreY(), 1.0f);

                const float lY = eqVz.getCentreY() - static_cast<float>(eqLowSlider.getValue()) * 0.7f;
                const float mY = eqVz.getCentreY() - static_cast<float>(eqMidSlider.getValue()) * 0.7f;
                const float hY = eqVz.getCentreY() - static_cast<float>(eqHighSlider.getValue()) * 0.7f;
                juce::Path eqP;
                eqP.startNewSubPath(eqVz.getX() + 8.0f, lY);
                eqP.quadraticTo(eqVz.getCentreX(), mY, eqVz.getRight() - 8.0f, hY);
                g.setColour(Palette::teal);
                g.strokePath(eqP, juce::PathStrokeType(1.8f));

                inner.removeFromTop(4.0f);
                const float kw = inner.getWidth() / 3.0f;
                const char* lbls[3] = { "EQ Low", "EQ Mid", "EQ High" };
                g.setColour(Palette::textMuted);
                g.setFont(juce::Font(juce::FontOptions(9.5f, juce::Font::bold)));
                for (int k = 0; k < 3; ++k)
                    g.drawText(lbls[k], inner.getX() + k * kw, inner.getY(), kw, 12.0f, juce::Justification::centred);
            }
            else
            {
                auto kRow = inner.withTrimmedBottom(28.0f);
                const float kw = kRow.getWidth() / 2.0f;
                const char* lbls[2] = { "Bus Glue Comp", "Output Gain" };
                g.setColour(Palette::textMuted);
                g.setFont(juce::Font(juce::FontOptions(9.5f, juce::Font::bold)));
                for (int k = 0; k < 2; ++k)
                    g.drawText(lbls[k], kRow.getX() + k * kw, kRow.getY(), kw, 12.0f, juce::Justification::centred);
            }
        }
    }
    else if (activeTab == Tab::Settings)
    {
        auto a = area;
        auto foot = a.removeFromBottom(38).toFloat();
        a.removeFromBottom(10);

        auto cardL = a.removeFromLeft(a.getWidth() / 2 - 7).toFloat();
        a.removeFromLeft(14);
        auto cardR = a.toFloat();

        drawDarkModuleCard(g, cardL, "GENERAL & TEMPO ENGINE", "REALTIME DSP");
        drawDarkModuleCard(g, cardR, "MIDI, LIBRARY & FALCON ACCESS", falconRequiredFlag ? "PROTECTED" : "TEST BUILD");

        auto lIn = cardL.reduced(14.0f, 8.0f).withTrimmedTop(22.0f);
        auto rIn = cardR.reduced(14.0f, 8.0f).withTrimmedTop(22.0f);
        const float rowH = lIn.getHeight() / 5.0f;

        const char* lLabels[5] = { "MASTER TEMPO (LOOP SYNC)", "UI WINDOW SCALE", "STUTTER FX FADE", "PITCH BEND RANGE", "OUTPUT SAFETY LIMITER" };
        const char* rLabels[5] = { "MIDI OCTAVE OFFSET", "VELOCITY CURVE", "LIBRARY LOCATION PATH", "STAGE ARTWORK & PACK", "FALCON ACCESS LICENSE" };

        for (int i = 0; i < 5; ++i)
        {
            const float ly = lIn.getY() + i * rowH;
            const float ry = rIn.getY() + i * rowH;
            if (i > 0)
            {
                g.setColour(juce::Colour(0x10ffffff));
                g.drawLine(lIn.getX(), ly, lIn.getRight(), ly, 1.0f);
                g.drawLine(rIn.getX(), ry, rIn.getRight(), ry, 1.0f);
            }
            g.setColour(Palette::textMuted);
            g.setFont(juce::Font(juce::FontOptions(10.5f, juce::Font::bold)));
            g.drawText(lLabels[i], lIn.getX(), ly + 6.0f, 190.0f, rowH - 12.0f, juce::Justification::centredLeft);
            g.drawText(rLabels[i], rIn.getX(), ry + 6.0f, 175.0f, rowH - 12.0f, juce::Justification::centredLeft);
        }

        // Dynamic readouts on Settings cards
        g.setColour(Palette::goldBright);
        g.setFont(juce::Font(juce::FontOptions(12.0f, juce::Font::bold)));
        g.drawText(juce::String(currentHostBpm, 1) + " BPM", lIn.getX() + 218.0f, lIn.getY() + 10.0f, 70.0f, rowH - 20.0f, juce::Justification::centred);

        g.setColour(Palette::goldBright);
        g.setFont(juce::Font(juce::FontOptions(11.0f)));
        g.drawText(libraryPathText, rIn.getX() + 178.0f, rIn.getY() + 2.0f * rowH + 6.0f,
                   rIn.getWidth() - 275.0f, rowH - 12.0f, juce::Justification::centredLeft, true);

        const juce::String licStatus = falconRequiredFlag
            ? (falconActivatedFlag ? ("Activated | " + falconIdText) : ("Locked | " + falconIdText))
            : ("Test Build Ready | ID: " + falconIdText);
        g.setColour(falconActivatedFlag ? Palette::teal : Palette::goldBright);
        g.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
        g.drawText(licStatus, rIn.getX() + 178.0f, rIn.getY() + 4.0f * rowH + 6.0f,
                   rIn.getWidth() - 180.0f, rowH - 12.0f, juce::Justification::centredRight);

        // Footer bar
        g.setColour(juce::Colour(0xff15171e));
        g.fillRoundedRectangle(foot, 8.0f);
        g.setColour(juce::Colour(0x22ffffff));
        g.drawRoundedRectangle(foot.reduced(0.5f), 8.0f, 1.0f);
        g.setColour(Palette::gold);
        g.setFont(juce::Font(juce::FontOptions(11.5f)));
        g.drawText("Author: " + authorText + "   |   VST3 / Windows AAX / Standalone Engine",
                   foot.getX() + 14.0f, foot.getY(), foot.getWidth() - 180.0f, foot.getHeight(), juce::Justification::centredLeft);
    }
    else if (activeTab == Tab::Sequencer)
    {
        const float cellW = static_cast<float>(seqGridBounds.getWidth()) / 16.0f;
        const float cellH = static_cast<float>(seqGridBounds.getHeight()) / 4.0f;

        for (int r = 0; r < 4; ++r)
        {
            for (int c = 0; c < 16; ++c)
            {
                auto cell = juce::Rectangle<float>(
                    seqGridBounds.getX() + c * cellW + 2.0f,
                    seqGridBounds.getY() + r * cellH + 3.0f,
                    cellW - 4.0f, cellH - 6.0f);

                const uint8_t st = seqPattern.lanes[static_cast<size_t>(r)].steps[static_cast<size_t>(c)];
                const bool isPlayStep = (c == activeSeqStep);
                const bool isBeatStart = (c % 4 == 0);

                juce::Colour bg = isBeatStart ? juce::Colour(0xff202430) : juce::Colour(0xff161922);
                if (st == 1)      bg = Palette::teal.withAlpha(0.55f);
                else if (st == 2) bg = Palette::goldBright.withAlpha(0.85f);

                g.setColour(bg);
                g.fillRoundedRectangle(cell, 5.0f);

                g.setColour(isPlayStep ? juce::Colours::white : Palette::glassBorder);
                g.drawRoundedRectangle(cell, 5.0f, isPlayStep ? 2.0f : 1.0f);
            }
        }
    }
}

void EditPanel::resized()
{
    auto area = getLocalBounds().reduced(16);

    auto tabRow = area.removeFromTop(26);
    tabSampleBtn.setBounds(tabRow.removeFromLeft(110));
    tabRow.removeFromLeft(6);
    tabFxBtn.setBounds(tabRow.removeFromLeft(64));
    tabRow.removeFromLeft(6);
    tabSeqBtn.setBounds(tabRow.removeFromLeft(96));
    tabRow.removeFromLeft(6);
    tabSettingsBtn.setBounds(tabRow.removeFromLeft(90));

    closeRedBtn.setBounds(tabRow.removeFromRight(26));
    tabRow.removeFromRight(8);
    savePackBtn.setBounds(tabRow.removeFromRight(88));

    area.removeFromTop(10);

    // --- SAMPLE TAB LAYOUT ---
    {
        auto a = area;
        auto topRow = a.removeFromTop(26);
        headerLabel.setBounds(topRow.removeFromLeft(115));
        auditionBtn.setBounds(topRow.removeFromRight(58));
        topRow.removeFromRight(6);
        importFolderBtn.setBounds(topRow.removeFromRight(96));
        topRow.removeFromRight(6);
        loadWavBtn.setBounds(topRow.removeFromRight(86));
        topRow.removeFromRight(8);
        slotVarCombo.setBounds(topRow.removeFromRight(92));
        topRow.removeFromRight(6);
        instEditor.setBounds(topRow.removeFromRight(155));
        topRow.removeFromRight(6);
        nameEditor.setBounds(topRow);

        a.removeFromTop(8);
        auto midRow = a.removeFromTop(172);
        auto leftCard = midRow.removeFromLeft(224).reduced(10, 6).withTrimmedTop(24);
        midRow.removeFromLeft(10);
        auto rightCard = midRow.removeFromRight(284).reduced(8, 4).withTrimmedTop(22);
        midRow.removeFromRight(10);
        waveformBounds = midRow.reduced(8, 6).withTrimmedTop(24);

        // Left Card Trigger & Voice
        auto lTogs = leftCard.removeFromTop(24);
        loopBtn.setBounds(lTogs.removeFromLeft(66));
        lTogs.removeFromLeft(6);
        pitchedBtn.setBounds(lTogs);

        leftCard.removeFromTop(8);
        auto lRow2 = leftCard.removeFromTop(24);
        rootLbl.setBounds(lRow2.removeFromLeft(38));
        rootCombo.setBounds(lRow2.removeFromLeft(64));
        lRow2.removeFromLeft(6);
        filterModeLbl.setBounds(lRow2.removeFromLeft(34));
        filterModeCombo.setBounds(lRow2);

        leftCard.removeFromTop(8);
        auto lRow3 = leftCard.removeFromTop(24);
        chokeLbl.setBounds(lRow3.removeFromLeft(38));
        chokeCombo.setBounds(lRow3.removeFromLeft(54));
        lRow3.removeFromLeft(8);
        reverseBtn.setBounds(lRow3);

        // Right Card 2x4 Rotary Knobs
        juce::Slider* kList[8] = { &tuneSlider, &resSlider, &gainSlider, &panSlider,
                                   &attackSlider, &releaseSlider, &cutoffSlider, &bpmSlider };
        const int kw = rightCard.getWidth() / 4;
        const int kh = rightCard.getHeight() / 2;
        for (int i = 0; i < 8; ++i)
        {
            auto cell = juce::Rectangle<int>(rightCard.getX() + (i % 4) * kw,
                                             rightCard.getY() + (i / 4) * kh + 12, kw, kh - 14);
            kList[i]->setBounds(cell);
        }

        // Bottom 4 Structured Cards
        a.removeFromTop(10);
        const int bCardW = (a.getWidth() - 30) / 4;
        auto placeBusKnobs = [](juce::Rectangle<int> cardRect, std::initializer_list<juce::Slider*> sliders) {
            auto inner = cardRect.reduced(6, 4).withTrimmedTop(36);
            const int cnt = static_cast<int>(sliders.size());
            const int sw = inner.getWidth() / juce::jmax(1, cnt);
            int idx = 0;
            for (auto* s : sliders)
                s->setBounds(inner.getX() + (idx++) * sw, inner.getY(), sw, inner.getHeight());
        };

        auto c0 = juce::Rectangle<int>(a.getX(), a.getY(), bCardW, a.getHeight());
        auto c1 = juce::Rectangle<int>(a.getX() + (bCardW + 10), a.getY(), bCardW, a.getHeight());
        auto c2 = juce::Rectangle<int>(a.getX() + (bCardW + 10) * 2, a.getY(), bCardW, a.getHeight());
        auto c3 = juce::Rectangle<int>(a.getX() + (bCardW + 10) * 3, a.getY(), bCardW, a.getHeight());

        placeBusKnobs(c0, { &startSlider, &endSlider });
        placeBusKnobs(c1, { &edDriveSlider, &edDelayMixSlider, &edDelayFbSlider });
        placeBusKnobs(c2, { &edEqLowSlider, &edEqMidSlider, &edEqHighSlider, &edCompSlider });

        auto c3BtnRow = c3.reduced(10, 6).removeFromBottom(24);
        edOpenFxBtn.setBounds(c3BtnRow.removeFromLeft(c3BtnRow.getWidth() / 2 - 4));
        c3BtnRow.removeFromLeft(8);
        edOpenSeqBtn.setBounds(c3BtnRow);
        placeBusKnobs(c3.withTrimmedBottom(26), { &edRevSlider, &edOutSlider });
    }

    // --- FX 4-CARD TOP + 3-CARD BOTTOM RACK ---
    {
        auto a = area;
        auto topCards = a.removeFromTop(180);
        const int cardW = (topCards.getWidth() - 36) / 4;
        fxLofiSlider.setBounds (topCards.getX() + (cardW - 82) / 2,                 topCards.getY() + 82, 82, 82);
        fxTransSlider.setBounds(topCards.getX() + (cardW + 12) + (cardW - 82) / 2,    topCards.getY() + 82, 82, 82);
        fxWidthSlider.setBounds(topCards.getX() + (cardW + 12) * 2 + (cardW - 82) / 2,topCards.getY() + 82, 82, 82);
        fxRevSlider.setBounds  (topCards.getX() + (cardW + 12) * 3 + (cardW - 82) / 2,topCards.getY() + 82, 82, 82);

        a.removeFromTop(10);
        const int bCardW = (a.getWidth() - 24) / 3;
        auto b0 = juce::Rectangle<int>(a.getX(), a.getY(), bCardW, a.getHeight()).reduced(8, 6).withTrimmedTop(24);
        auto b1 = juce::Rectangle<int>(a.getX() + (bCardW + 12), a.getY(), bCardW, a.getHeight()).reduced(8, 6).withTrimmedTop(24);
        auto b2 = juce::Rectangle<int>(a.getX() + (bCardW + 12) * 2, a.getY(), bCardW, a.getHeight()).reduced(8, 6).withTrimmedTop(24);

        auto b0Foot = b0.removeFromBottom(24);
        b0Foot.removeFromLeft(90);
        delayDivCombo.setBounds(b0Foot.removeFromLeft(110));
        b0.removeFromTop(14);
        const int b0w = b0.getWidth() / 3;
        driveSlider.setBounds   (b0.getX(),          b0.getY(), b0w, b0.getHeight());
        delayMixSlider.setBounds(b0.getX() + b0w,    b0.getY(), b0w, b0.getHeight());
        delayFbSlider.setBounds (b0.getX() + b0w * 2,b0.getY(), b0w, b0.getHeight());

        b1.removeFromTop(28); // space for painted EQ curve
        b1.removeFromTop(14);
        const int b1w = b1.getWidth() / 3;
        eqLowSlider.setBounds (b1.getX(),          b1.getY(), b1w, b1.getHeight());
        eqMidSlider.setBounds (b1.getX() + b1w,    b1.getY(), b1w, b1.getHeight());
        eqHighSlider.setBounds(b1.getX() + b1w * 2,b1.getY(), b1w, b1.getHeight());

        auto b2Foot = b2.removeFromBottom(24);
        resetFxBtn.setBounds(b2Foot.removeFromRight(92));
        b2.removeFromTop(14);
        const int b2w = b2.getWidth() / 2;
        compSlider.setBounds   (b2.getX(),       b2.getY(), b2w, b2.getHeight());
        outGainSlider.setBounds(b2.getX() + b2w, b2.getY(), b2w, b2.getHeight());
    }

    // --- SEQUENCER TAB LAYOUT ---
    {
        auto a = area;
        auto top = a.removeFromTop(28);
        seqPlayBtn.setBounds(top.removeFromLeft(250));
        top.removeFromLeft(12);
        seqStyleCombo.setBounds(top.removeFromLeft(200));
        top.removeFromLeft(10);
        seqRateCombo.setBounds(top.removeFromLeft(140));

        a.removeFromTop(14);
        auto lanesArea = a.withTrimmedBottom(20);
        auto comboCol = lanesArea.removeFromLeft(165);
        lanesArea.removeFromLeft(10);
        seqGridBounds = lanesArea;

        const int laneH = lanesArea.getHeight() / 4;
        for (size_t l = 0; l < 4; ++l)
            laneTargetCombos[l].setBounds(comboCol.removeFromTop(laneH).reduced(0, 8));
    }

    // --- SETTINGS TAB LAYOUT ---
    {
        auto a = area;
        auto foot = a.removeFromBottom(38);
        a.removeFromBottom(10);
        openSeqSetBtn.setBounds(foot.reduced(12, 7).removeFromRight(140));

        auto cardL = a.removeFromLeft(a.getWidth() / 2 - 7).reduced(14, 8).withTrimmedTop(22);
        a.removeFromLeft(14);
        auto cardR = a.reduced(14, 8).withTrimmedTop(22);

        const int rowH = cardL.getHeight() / 5;
        auto ctrlL = [&](int rowIdx) {
            return juce::Rectangle<int>(cardL.getX() + 190, cardL.getY() + rowIdx * rowH + 8,
                                        cardL.getWidth() - 190, rowH - 16);
        };
        auto ctrlR = [&](int rowIdx) {
            return juce::Rectangle<int>(cardR.getX() + 178, cardR.getY() + rowIdx * rowH + 8,
                                        cardR.getWidth() - 178, rowH - 16);
        };

        auto rL0 = ctrlL(0);
        bpmMinusBtn.setBounds(rL0.removeFromLeft(26));
        rL0.removeFromLeft(74); // space for BPM readout
        bpmPlusBtn.setBounds(rL0.removeFromLeft(26));
        rL0.removeFromLeft(6);
        tempoModeSetBtn.setBounds(rL0.removeFromLeft(76));
        rL0.removeFromLeft(4);
        tempoResetSetBtn.setBounds(rL0.removeFromLeft(62));

        auto rL1 = ctrlL(1);
        scale75Btn.setBounds(rL1.removeFromLeft(56));
        rL1.removeFromLeft(6);
        scale100Btn.setBounds(rL1.removeFromLeft(58));
        rL1.removeFromLeft(6);
        scale125Btn.setBounds(rL1.removeFromLeft(58));

        auto rL2 = ctrlL(2);
        fade15Btn.setBounds(rL2.removeFromLeft(58));
        rL2.removeFromLeft(6);
        fade30Btn.setBounds(rL2.removeFromLeft(58));
        rL2.removeFromLeft(6);
        fade60Btn.setBounds(rL2.removeFromLeft(58));

        pbRangeCombo.setBounds(ctrlL(3).removeFromLeft(160));
        warmLimiterBtn.setBounds(ctrlL(4).removeFromLeft(160));

        octaveShiftCombo.setBounds(ctrlR(0).removeFromLeft(170));
        velCurveCombo.setBounds(ctrlR(1).removeFromLeft(170));

        auto rR2 = ctrlR(2);
        relocateBtn.setBounds(rR2.removeFromRight(92));

        auto rR3 = ctrlR(3);
        changeBgBtn.setBounds(rR3.removeFromLeft(116));
        rR3.removeFromLeft(8);
        loadPackSetBtn.setBounds(rR3.removeFromLeft(110));
    }
}

} // namespace panchathurya
