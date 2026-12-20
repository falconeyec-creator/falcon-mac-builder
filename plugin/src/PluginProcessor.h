#pragma once
#include <JuceHeader.h>
#include "PackManager.h"
#include "SampleEngine.h"
#include "MasterDSP.h"
#include "FalconLicense.h"

namespace panchathurya
{

class PanchathuryaAudioProcessor : public juce::AudioProcessor
{
public:
    PanchathuryaAudioProcessor();
    ~PanchathuryaAudioProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override;
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 2.5; }

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int index, const juce::String& newName) override;

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    // Public API for Editor
    juce::AudioProcessorValueTreeState& getAPVTS() { return apvts; }
    PackConfig& getPackConfig() { return packConfig; }
    const PackConfig& getPackConfig() const { return packConfig; }

    int getActivePresetIndex() const noexcept { return activePresetIndex.load(std::memory_order_relaxed); }
    PresetData getActivePresetSnapshot();
    void selectPreset(int index);
    void togglePresetFavorite(int index);
    void loadExternalPack(const juce::File& packDir);
    bool loadWavIntoSlot(int slotIndex, const juce::File& wavFile);
    int importWavFolder(const juce::File& folder);
    void updateSlotParams(int slotIndex, const SlotData& updated);
    void updateSequencerPattern(const SequencerPattern& seq);
    void loadThalaStyle(int style);
    bool setCustomStageBackground(const juce::File& imageFile);
    void resetStageBackground();
    bool saveCurrentPackTo(const juce::File& dir);

    void triggerPadFromUI(int slotIndex, bool isNoteOn, float velocity = 0.9f);
    void stopAllVoices();
    void setModifiersFromUI(const PerformanceModifiers& mods);
    PerformanceModifiers getModifiers() const;

    uint64_t getActiveSlotMask() const noexcept { return sampleEngine.getActiveSlotMask(); }
    float getSlotPlayhead(int slotIndex) const noexcept { return sampleEngine.getLastTriggeredPlayhead(slotIndex); }
    float getPeakLeft() const noexcept { return masterDSP.getOutputPeakLeft(); }
    float getPeakRight() const noexcept { return masterDSP.getOutputPeakRight(); }
    float getVizBar(int idx) const noexcept { return masterDSP.getVizBar(idx); }
    double getHostBpm() const noexcept { return lastHostBpm.load(std::memory_order_relaxed); }
    double getEffectiveBpm() const noexcept;
    int getCurrentSeqStep() const noexcept { return currentSeqStep.load(std::memory_order_relaxed); }

    LicenseManager& getLicenseManager() noexcept { return licenseManager; }
    bool isLicenseRequired() const noexcept;
    bool isPluginActivated() const noexcept;
    bool refreshActivationStatus();

    std::atomic<bool> packChangedFlag { false };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    void applyPresetParameters(const PresetData& p);
    void handleMidiMessage(const juce::MidiMessage& msg, const PresetData& preset);

    juce::AudioProcessorValueTreeState apvts;
    PackManager packManager;
    PackConfig packConfig;
    SampleEngine sampleEngine;
    MasterDSP masterDSP;
    LicenseManager licenseManager {
#ifdef FALCON_PRODUCT_ID
        FALCON_PRODUCT_ID,
#else
        "panchathurya3",
#endif
#ifdef FALCON_LICENSE_URL
        FALCON_LICENSE_URL
#else
        ""
#endif
    };

    juce::SpinLock dataLock;
    std::atomic<int> activePresetIndex { 0 };
    std::atomic<double> lastHostBpm { 120.0 };
    std::atomic<int> currentSeqStep { -1 };

    double currentSampleRate = 44100.0;
    double seqSampleAccumulator = 0.0;
    int seqInternalStep = 0;
    int lastHostSeqStep = -1;

    PerformanceModifiers uiModifiers;
    PerformanceModifiers midiModifiers;
    juce::SpinLock modLock;

    juce::MidiBuffer uiMidiQueue;
    juce::SpinLock uiMidiLock;
    juce::File customBgImageFile;
    std::atomic<bool> cachedActivated { true };

    struct LicensePollTimer : public juce::Timer
    {
        explicit LicensePollTimer(PanchathuryaAudioProcessor& p) : owner(p) {}
        void timerCallback() override
        {
            if (owner.isLicenseRequired())
                owner.refreshActivationStatus();
        }
        PanchathuryaAudioProcessor& owner;
    };
    LicensePollTimer licensePollTimer { *this };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PanchathuryaAudioProcessor)
};

} // namespace panchathurya
