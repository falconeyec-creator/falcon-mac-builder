#pragma once
#include <JuceHeader.h>
#include "PackManager.h"
#include <functional>

namespace panchathurya
{

class EditPanel : public juce::Component
{
public:
    enum class Tab { Sample = 0, FXRack = 1, Sequencer = 2, Settings = 3 };

    EditPanel();

    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent& e) override;

    void setTab(Tab t);
    Tab getTab() const noexcept { return activeTab; }

    void setSlot(const SlotData& slot);
    void setPlayhead(float normPos);

    void attachMasterFX(juce::AudioProcessorValueTreeState& apvts);
    void setSequencerPattern(const SequencerPattern& pattern, const std::array<SlotData, kNumSlots>& slots);
    void setCurrentSeqStep(int step);
    void setLibraryInfo(const juce::String& packPath, const juce::String& author, double hostBpm,
                        const juce::String& falconId = "panchathurya3", bool falconReq = false, bool falconActivated = true);
    void setCustomerLocked(bool locked);

    std::function<void(const SlotData&)> onSlotModified;
    std::function<void(int slotIndex)> onRequestLoadWav;
    std::function<void()> onRequestImportFolder;
    std::function<void(int slotIndex)> onAuditionSlot;
    std::function<void()> onRequestSavePack;
    std::function<void()> onRequestClose;
    std::function<void()> onRequestChangeBg;
    std::function<void()> onRequestLoadPack;
    std::function<void(float scale)> onRequestResize;
    std::function<void(const SequencerPattern&)> onSequencerModified;
    std::function<void(int style)> onLoadThalaStyle;
    std::function<void(double bpmDelta)> onRequestTempoDelta;
    std::function<void()> onRequestTempoReset;
    std::function<void()> onRequestTempoModeToggle;

private:
    void notifyChanged();
    void updateTabVisibility();
    void configureMiniRotary(juce::Slider& s, double min, double max, double step, const juce::String& suffix);

    Tab activeTab = Tab::Sample;
    SlotData currentSlot;
    SequencerPattern seqPattern;
    std::array<SlotData, kNumSlots> cachedSlots;
    int activeSeqStep = -1;
    float playheadNorm = 0.0f;
    bool updatingUI = false;
    bool customerLocked = false;
    int selectedScaleIdx = 1;
    int selectedFadeIdx = 1;
    juce::String libraryPathText = "Bundled Panchathurya Pack";
    juce::String authorText = "Panchathurya Audio";
    juce::String falconIdText = "panchathurya3";
    bool falconRequiredFlag = false;
    bool falconActivatedFlag = true;
    double currentHostBpm = 120.0;

    // Top tab selector + save + red close X
    juce::TextButton tabSampleBtn   { "EDIT SAMPLE" };
    juce::TextButton tabFxBtn       { "FX" };
    juce::TextButton tabSeqBtn      { "THALA SEQ" };
    juce::TextButton tabSettingsBtn { "SETTINGS" };
    juce::TextButton savePackBtn    { "Save Pack" };
    juce::TextButton closeRedBtn    { "" };

    // --- TAB 1: EDIT SAMPLE (Structured 3-Row Card Grid with Rotary Knobs) ---
    juce::Label headerLabel;
    juce::TextEditor nameEditor;
    juce::TextEditor instEditor;
    juce::ComboBox slotVarCombo;
    juce::TextButton loadWavBtn { "Load WAV..." };
    juce::TextButton importFolderBtn { "Import Folder" };
    juce::TextButton auditionBtn { "Play" };

    juce::ToggleButton loopBtn { "Loop" };
    juce::ToggleButton pitchedBtn { "Original Key" };
    juce::ToggleButton reverseBtn { "Reverse" };
    juce::Label rootLbl, filterModeLbl, chokeLbl;
    juce::ComboBox rootCombo, filterModeCombo, chokeCombo;

    // Sample Rotary Knobs (8 shaping + 2 trim)
    juce::Slider gainSlider, panSlider, tuneSlider, cutoffSlider, resSlider, attackSlider, releaseSlider, bpmSlider;
    juce::Slider startSlider, endSlider;

    // Bottom Bus Quick Knobs (bound to APVTS)
    juce::Slider edDriveSlider, edDelayMixSlider, edDelayFbSlider, edEqLowSlider, edEqMidSlider, edEqHighSlider, edCompSlider, edRevSlider, edOutSlider;
    juce::TextButton edOpenFxBtn { "FX Rack" };
    juce::TextButton edOpenSeqBtn { "Thala Seq" };
    juce::Rectangle<int> waveformBounds;

    // --- TAB 2: FX 4-CARD TOP + 3-CARD BOTTOM RACK ---
    juce::Slider fxLofiSlider, fxTransSlider, fxWidthSlider, fxRevSlider;
    juce::Slider driveSlider, delayMixSlider, delayFbSlider, compSlider, eqLowSlider, eqMidSlider, eqHighSlider, outGainSlider;
    juce::ComboBox delayDivCombo;
    juce::TextButton resetFxBtn { "Reset FX" };

    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboAtt  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;

    std::unique_ptr<SliderAtt> fxLofiAtt, fxTransAtt, fxWidthAtt, fxRevAtt;
    std::unique_ptr<SliderAtt> driveAtt, delayMixAtt, delayFbAtt, compAtt, eqLowAtt, eqMidAtt, eqHighAtt, outGainAtt;
    std::unique_ptr<SliderAtt> edDriveAtt, edDelayMixAtt, edDelayFbAtt, edEqLowAtt, edEqMidAtt, edEqHighAtt, edCompAtt, edRevAtt, edOutAtt;
    std::unique_ptr<ComboAtt> delayDivAtt;

    // --- TAB 3: 16-STEP THALA SEQUENCER ---
    juce::ToggleButton seqPlayBtn { "Enable Thala Sequencer (DAW Sync)" };
    juce::ComboBox seqStyleCombo, seqRateCombo;
    std::array<juce::ComboBox, 4> laneTargetCombos;
    std::unique_ptr<ButtonAtt> seqPlayAtt;
    juce::Rectangle<int> seqGridBounds;

    // --- TAB 4: SETTINGS (2 Symmetrical Dense Dark-Gold Cards + Footer) ---
    juce::TextButton bpmMinusBtn { "-" };
    juce::TextButton bpmPlusBtn { "+" };
    juce::TextButton tempoModeSetBtn { "HOST SYNC" };
    juce::TextButton tempoResetSetBtn { "DEF 120" };
    juce::TextButton scale75Btn  { "75%" };
    juce::TextButton scale100Btn { "100%" };
    juce::TextButton scale125Btn { "125%" };
    juce::TextButton fade15Btn { "15 ms" };
    juce::TextButton fade30Btn { "30 ms" };
    juce::TextButton fade60Btn { "60 ms" };
    juce::ComboBox pbRangeCombo;
    juce::TextButton warmLimiterBtn { "Warm Safety ON" };

    juce::ComboBox octaveShiftCombo;
    juce::ComboBox velCurveCombo;
    juce::TextButton relocateBtn { "RELOCATE" };
    juce::TextButton loadPackSetBtn { "Load Pack..." };
    juce::TextButton changeBgBtn { "Stage BG..." };
    juce::TextButton openSeqSetBtn { "Open Thala Seq" };
    std::unique_ptr<ComboAtt> octaveShiftAtt;
};

} // namespace panchathurya
