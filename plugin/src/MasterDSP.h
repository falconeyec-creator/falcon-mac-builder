#pragma once
#include <JuceHeader.h>
#include <array>
#include <atomic>
#include <vector>

namespace panchathurya
{

struct AdvancedFXParams
{
    float lofi = 0.08f;
    float transient = 0.35f;
    float width = 0.55f;
    float reverb = 0.38f;

    float drive = 0.12f;
    float delayMix = 0.18f;
    float delayFeedback = 0.35f;
    int delayDivision = 1; // 0=1/4, 1=1/8, 2=1/8d, 3=1/16
    float compAmount = 0.25f;
    float eqLowDb = 0.0f;
    float eqMidDb = 0.0f;
    float eqHighDb = 0.0f;
    double hostBpm = 120.0;
};

class MasterDSP
{
public:
    MasterDSP();
    void prepare(double sampleRate, int samplesPerBlock);
    void reset();

    void process(juce::AudioBuffer<float>& buffer, const AdvancedFXParams& params);

    float getOutputPeakLeft() const noexcept { return peakL.load(std::memory_order_relaxed); }
    float getOutputPeakRight() const noexcept { return peakR.load(std::memory_order_relaxed); }
    float getVizBar(int idx) const noexcept;

private:
    double currentSampleRate = 44100.0;

    // LoFi state
    float holdL = 0.0f, holdR = 0.0f;
    float decimateCounter = 0.0f;
    double lofiLpL = 0.0, lofiLpR = 0.0;
    double lofiHpL = 0.0, lofiHpR = 0.0;
    double lofiHpPrevInL = 0.0, lofiHpPrevInR = 0.0;

    // Transient shaper envelopes
    double fastEnvL = 0.0, fastEnvR = 0.0;
    double slowEnvL = 0.0, slowEnvR = 0.0;

    // Width Haas micro-delay
    std::vector<float> haasBuffer;
    int haasWritePos = 0;

    // Stereo Ping-Pong Delay
    std::vector<float> delayBufL;
    std::vector<float> delayBufR;
    int delayWritePos = 0;

    // 3-Band EQ (per channel IIR)
    juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>, juce::dsp::IIR::Coefficients<float>> lowShelf;
    juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>, juce::dsp::IIR::Coefficients<float>> midPeak;
    juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>, juce::dsp::IIR::Coefficients<float>> highShelf;
    float lastLowDb = -999.0f, lastMidDb = -999.0f, lastHighDb = -999.0f;

    // Bus Compressor
    juce::dsp::Compressor<float> compressor;

    // Reverb
    juce::dsp::Reverb reverb;
    juce::dsp::Reverb::Parameters reverbParams;
    juce::AudioBuffer<float> wetBuffer;

    std::atomic<float> peakL { 0.0f };
    std::atomic<float> peakR { 0.0f };
    std::array<std::atomic<float>, 16> vizBars {};
    double vizPhase = 0.0;
};

} // namespace panchathurya
