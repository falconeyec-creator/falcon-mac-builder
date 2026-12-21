#pragma once
#include "PackManager.h"
#include <array>
#include <atomic>

namespace panchathurya
{

struct PerformanceModifiers
{
    bool halfTime = false;    // /2
    bool doubleTime = false;  // x2
    bool reverse = false;     // <-
    bool pitchDrop = false;   // down arrow (-5 st)
    bool octaveUp = false;    // up arrow (+12 st)

    bool stutter8 = false;    // < (1/8 repeat)
    bool stutter16 = false;   // << (1/16 repeat)
    int variation = 0;        // 0=I, 1=II, 2=III

    bool tapeStop = false;    // slide down
    bool pitchRise = false;   // slide up
    int articulation = 0;     // 0=It, 1=IIt, 2=IIIt
};

class SampleEngine
{
public:
    static constexpr int kMaxVoices = 32;

    SampleEngine();

    void prepare(double sampleRate, int samplesPerBlock);
    void reset();

    void triggerSlot(int slotIndex, float velocity, const SlotData& slot,
                     const std::array<SlotData, kNumSlots>& allSlots,
                     int keyRoot, int speedIndex, double hostBpm,
                     const PerformanceModifiers& mods);
    void releaseSlot(int slotIndex);
    void releaseAll();

    void renderNextBlock(juce::AudioBuffer<float>& output, int startSample, int numSamples,
                         const std::array<SlotData, kNumSlots>& slots,
                         int keyRoot, int keyScale, int speedIndex, double hostBpm,
                         const PerformanceModifiers& mods);

    uint64_t getActiveSlotMask() const noexcept { return activeSlotMask.load(std::memory_order_relaxed); }
    float getLastTriggeredPlayhead(int slotIndex) const noexcept;

private:
    struct Voice
    {
        bool active = false;
        bool releasing = false;
        int slotIndex = -1;
        double position = 0.0;
        double envLevel = 0.0;
        double envReleaseStep = 0.001;
        double envAttackStep = 0.05;
        float velocity = 1.0f;
        float tapeStopFactor = 1.0f;
        float riseSemis = 0.0f;
        int stutterCounter = 0;
        double stutterAnchor = 0.0;

        // Per-voice 1-pole highpass (Lo Cut)
        double hpPrevInL = 0.0, hpPrevOutL = 0.0;
        double hpPrevInR = 0.0, hpPrevOutR = 0.0;

        // Chamberlin SVF filter state per channel
        double svfLowL = 0.0, svfBandL = 0.0;
        double svfLowR = 0.0, svfBandR = 0.0;
        juce::uint64 age = 0;
    };

    double currentSampleRate = 44100.0;
    juce::uint64 voiceAgeCounter = 0;
    std::array<Voice, kMaxVoices> voices;
    std::atomic<uint64_t> activeSlotMask { 0 };
    std::array<std::atomic<float>, kNumSlots> playheadPositions {};

    Voice* allocateVoice(int slotIndex);
};

} // namespace panchathurya
