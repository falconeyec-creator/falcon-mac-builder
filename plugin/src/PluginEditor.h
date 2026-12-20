#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"

namespace panchathurya
{

class PanchathuryaAudioProcessorEditor : public juce::AudioProcessorEditor,
                                         private juce::Timer
{
public:
    explicit PanchathuryaAudioProcessorEditor(PanchathuryaAudioProcessor&);
    ~PanchathuryaAudioProcessorEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    PanchathuryaAudioProcessor& audioProcessor;

#if JUCE_WEB_BROWSER
    std::optional<juce::WebBrowserComponent::Resource> serveResource(const juce::String& url);
    void handleWebCommand(const juce::var& v);
    void pushFullState(const juce::String& falconMsg = {});
    void promptLoadWavForSlot(int slotIndex);
    void promptImportWavFolder();
    void promptLoadPackFolder();
    void promptSavePackFolder();
    void promptCustomBackgroundImage();

    std::unique_ptr<juce::WebBrowserComponent> webView;
    std::unique_ptr<juce::FileChooser> activeChooser;
    bool webReady = false;
    bool lastActivatedState = true;
#endif

    std::unique_ptr<LicenseWatchdog> licenseWatchdog;
#if JUCE_WEB_BROWSER
    void ensureLicenseWatchdogStarted();
    int licensePollTickCounter = 0;
#endif
    float meterLevelL = 0.0f;
    float meterLevelR = 0.0f;
    int lastSentSeqStep = -1;
    std::array<float, 16> vizCache {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PanchathuryaAudioProcessorEditor)
};

} // namespace panchathurya
