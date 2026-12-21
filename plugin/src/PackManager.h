#pragma once
#include <JuceHeader.h>
#include <array>
#include <memory>
#include <vector>

namespace panchathurya
{

static constexpr int kNumSlots = 36;
static constexpr int kMaxSeqSteps = 32;
static constexpr int kMaxSeqLanes = 12;

struct SlotData
{
    int slotIndex = 0; // 0..11 = C2..B2 Phrases, 12..23 = C3..B3 Loops, 24..35 = C4..B4 One-Shots
    juce::String name = "Empty";
    juce::String instrument = "Panchathurya";
    juce::String variation = "Loops"; // "Loops", "Fills", "Oneshot"
    juce::String relativeWavPath;
    int midiNote = 48;
    int rootMidiNote = 60; // C4 default pitch root
    double originalBpm = 120.0;
    bool isLoop = false;
    bool isPitched = true;
    bool reverse = false;
    float gainDb = 0.0f;
    float pan = 0.0f;         // -1..1
    float tuneSemitones = 0.0f;
    float slotSpeed = 1.0f;   // 0.25..4.0
    float startNorm = 0.0f;   // 0..1
    float endNorm = 1.0f;     // 0..1
    float attackMs = 2.0f;
    float releaseMs = 140.0f;
    float loCutHz = 20.0f;
    float cutoffHz = 20000.0f;
    float resonance = 0.7f;
    int filterMode = 0;       // 0=LP, 1=HP, 2=BP
    int chokeGroup = 0;       // 0=Off, 1..4

    std::shared_ptr<juce::AudioBuffer<float>> audioData;
    double sampleRate = 44100.0;
    bool isBuiltInFallback = false;

    bool hasAudio() const noexcept
    {
        return audioData != nullptr && audioData->getNumSamples() > 0;
    }
};

struct StepLane
{
    int targetSlot = 24;
    bool muted = false;
    bool solo = false;
    std::array<uint8_t, kMaxSeqSteps> steps {}; // 0=off, 1=normal, 2=accent
};

struct SequencerPattern
{
    bool enabled = false;
    int rateDivision = 1; // 0=1/8, 1=1/16, 2=1/16T
    float swing = 0.0f;   // 0..0.5
    int stepCount = 16;   // 2..32 steps per bar/phrase
    juce::String timeSignature = "4/4";
    std::vector<StepLane> lanes { 4 };
};

struct PresetData
{
    juce::String id = "default";
    juce::String name = "PT - Temple Ensemble (120 A)";
    juce::String instrument = "Temple Ensemble";
    juce::String variation = "Loops"; // "Loops", "Fills", "Oneshot"
    juce::String category = "Panchathurya Classics";
    bool favorite = false;
    int keyRoot = -1;    // -1=Original (no transpose), 0=C .. 9=A .. 11=B
    int keyScale = 0;    // 0=Minor, 1=Major, 2=Bhairav, 3=Yaman, 4=Chromatic
    int speedIndex = 1;  // 0=0.5x, 1=1x, 2=2x, 3=HostSync
    float lofi = 0.08f;
    float transient = 0.35f;
    float width = 0.55f;
    float reverb = 0.38f;
    SequencerPattern seq;
    std::array<SlotData, kNumSlots> slots;
};

struct CreditEntry
{
    juce::String name;
    juce::String role;
};

struct PackConfig
{
    juce::String pluginTitle = "PANCHATHURYA v3";
    juce::String packTitle = "PANCHATHURYA PACK";
    juce::String seqTitle = "SRI LANKAN THALA ENGINE";
    juce::String author = "Panchathurya Audio";
    juce::String version = "3.0.0";
    juce::String aboutNote;
    std::vector<CreditEntry> credits;
    juce::String awardTitle = "Best Cultural Audio Innovation — 2020";
    juce::String awardDescription = "Honored at the 2020 Music Technology & Heritage Showcase for authentic Sri Lankan percussion sampling.";
    juce::Image customAwardImage;
    bool customerLocked = false;
    bool falconRequired = false;
    juce::String falconProductId = "panchathurya3";
    juce::String falconLicenseUrl = "https://script.google.com/macros/s/AKfycbxQXBj8iwMEoewXqusCYd9A5aXeILVw8bwIX_tZQg1SvxszZaiwD6ZjSFFCYFk_5nBEEg/exec";
    juce::var savedThalaPatterns;
    double defaultBpm = 120.0;
    juce::File packDirectory;
    juce::Image customStageImage;
    std::vector<PresetData> presets;
};

class PackManager
{
public:
    PackManager();

    PackConfig loadDefaultOrBundledPack();
    bool loadPackFromDirectory(const juce::File& dir, PackConfig& outConfig);
    bool savePackToDirectory(const juce::File& dir, const PackConfig& config);
    bool loadWavIntoSlot(const juce::File& wavFile, SlotData& slot, const juce::File& packRoot = juce::File(), bool detectMetadata = true);
    int importWavFolderIntoPreset(const juce::File& folder, PresetData& preset, const juce::File& packRoot = juce::File());

    static juce::File findBundledPackDirectory();
    static std::shared_ptr<juce::AudioBuffer<float>> generateFallbackSample(int slotIndex, double sampleRate = 44100.0);
    static juce::String getDefaultSlotName(int slotIndex);
    static int getDefaultMidiNote(int slotIndex);
    static void initDefaultThalaPattern(SequencerPattern& seq, int style = 0);
    static void detectMetadataFromFilename(const juce::String& fileName, SlotData& slot);
    static int detectRootMidiFromAudio(const juce::AudioBuffer<float>& buffer, double sampleRate);

private:
    juce::AudioFormatManager formatManager;
};

} // namespace panchathurya
