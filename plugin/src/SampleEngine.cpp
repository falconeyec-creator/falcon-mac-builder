#include "SampleEngine.h"
#include <cmath>

namespace panchathurya
{

SampleEngine::SampleEngine()
{
    for (auto& p : playheadPositions)
        p.store(0.0f, std::memory_order_relaxed);
}

void SampleEngine::prepare(double sampleRate, int /*samplesPerBlock*/)
{
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;
}

void SampleEngine::reset()
{
    for (auto& v : voices)
        v.active = false;
    activeSlotMask.store(0, std::memory_order_relaxed);
}

SampleEngine::Voice* SampleEngine::allocateVoice(int slotIndex)
{
    for (auto& v : voices)
    {
        if (v.active && v.slotIndex == slotIndex && !v.releasing)
        {
            v.releasing = true;
            v.envReleaseStep = juce::jmax(v.envReleaseStep, 1.0 / (0.008 * currentSampleRate));
            break;
        }
    }

    for (auto& v : voices)
    {
        if (!v.active)
            return &v;
    }

    Voice* oldest = &voices[0];
    for (auto& v : voices)
    {
        if (v.age < oldest->age)
            oldest = &v;
    }
    return oldest;
}

void SampleEngine::triggerSlot(int slotIndex, float velocity, const SlotData& slot,
                               const std::array<SlotData, kNumSlots>& allSlots,
                               int /*keyRoot*/, int /*speedIndex*/, double /*hostBpm*/,
                               const PerformanceModifiers& mods)
{
    if (!slot.hasAudio() || slotIndex < 0 || slotIndex >= kNumSlots)
        return;

    // Choke Group handling: fast-fade any active voice in the same choke group
    if (slot.chokeGroup > 0)
    {
        for (auto& v : voices)
        {
            if (v.active && v.slotIndex >= 0 && v.slotIndex < kNumSlots && v.slotIndex != slotIndex)
            {
                if (allSlots[static_cast<size_t>(v.slotIndex)].chokeGroup == slot.chokeGroup)
                {
                    v.releasing = true;
                    v.envReleaseStep = 1.0 / (0.006 * currentSampleRate);
                }
            }
        }
    }

    auto* v = allocateVoice(slotIndex);
    const int totalSamples = slot.audioData->getNumSamples();
    const int startSample = juce::jlimit(0, totalSamples - 1, static_cast<int>(slot.startNorm * totalSamples));
    const int endSample = juce::jlimit(startSample + 1, totalSamples, static_cast<int>(slot.endNorm * totalSamples));
    const int regionLen = juce::jmax(1, endSample - startSample);

    const bool isReversed = slot.reverse ^ mods.reverse;
    double offsetFrac = 0.0;
    if (slotIndex >= 12 && slotIndex < 24 && mods.variation > 0)
        offsetFrac = mods.variation == 1 ? 0.25 : 0.5;

    v->active = true;
    v->releasing = false;
    v->slotIndex = slotIndex;
    v->velocity = juce::jlimit(0.05f, 1.0f, velocity);
    v->envLevel = 0.0;
    v->envAttackStep = 1.0 / juce::jmax(1.0, (slot.attackMs * 0.001) * currentSampleRate);
    v->envReleaseStep = 1.0 / juce::jmax(1.0, (slot.releaseMs * 0.001) * currentSampleRate);
    v->tapeStopFactor = 1.0f;
    v->riseSemis = 0.0f;
    v->stutterCounter = 0;
    v->hpPrevInL = v->hpPrevOutL = 0.0;
    v->hpPrevInR = v->hpPrevOutR = 0.0;
    v->svfLowL = v->svfBandL = 0.0;
    v->svfLowR = v->svfBandR = 0.0;
    v->age = ++voiceAgeCounter;

    if (isReversed)
        v->position = static_cast<double>(endSample - 1) - offsetFrac * regionLen;
    else
        v->position = static_cast<double>(startSample) + offsetFrac * regionLen;

    v->stutterAnchor = v->position;
}

void SampleEngine::releaseSlot(int slotIndex)
{
    for (auto& v : voices)
    {
        if (v.active && v.slotIndex == slotIndex)
            v.releasing = true;
    }
}

void SampleEngine::releaseAll()
{
    for (auto& v : voices)
    {
        if (v.active)
            v.releasing = true;
    }
}

float SampleEngine::getLastTriggeredPlayhead(int slotIndex) const noexcept
{
    if (slotIndex < 0 || slotIndex >= kNumSlots)
        return 0.0f;
    return playheadPositions[static_cast<size_t>(slotIndex)].load(std::memory_order_relaxed);
}

void SampleEngine::renderNextBlock(juce::AudioBuffer<float>& output, int startSample, int numSamples,
                                   const std::array<SlotData, kNumSlots>& slots,
                                   int keyRoot, int /*keyScale*/, int speedIndex, double hostBpm,
                                   const PerformanceModifiers& mods)
{
    auto* outL = output.getWritePointer(0);
    auto* outR = output.getNumChannels() > 1 ? output.getWritePointer(1) : outL;

    static const float speedTable[4] = { 0.5f, 1.0f, 2.0f, 1.0f };
    const float globalSpeedMult = speedTable[juce::jlimit(0, 3, speedIndex)];
    const bool useHostSync = (speedIndex == 3);

    uint64_t mask = 0;

    for (auto& v : voices)
    {
        if (!v.active)
            continue;

        const auto& slot = slots[static_cast<size_t>(v.slotIndex)];
        if (!slot.hasAudio())
        {
            v.active = false;
            continue;
        }

        const auto& buf = *slot.audioData;
        const int totalLen = buf.getNumSamples();
        const int regStart = juce::jlimit(0, totalLen - 1, static_cast<int>(slot.startNorm * totalLen));
        const int regEnd = juce::jlimit(regStart + 1, totalLen, static_cast<int>(slot.endNorm * totalLen));
        const int regLen = regEnd - regStart;

        const float* srcL = buf.getReadPointer(0);
        const float* srcR = buf.getNumChannels() > 1 ? buf.getReadPointer(1) : srcL;

        double ratio = slot.sampleRate / currentSampleRate;
        ratio *= juce::jlimit(0.25, 4.0, static_cast<double>(slot.slotSpeed));
        // Loops ALWAYS sync to effective tempo (DAW Host or Manual BPM) automatically!
        if ((slot.isLoop || useHostSync) && slot.originalBpm > 10.0 && hostBpm > 10.0)
            ratio *= (hostBpm / slot.originalBpm) * globalSpeedMult;
        else
            ratio *= globalSpeedMult;

        if (mods.halfTime)   ratio *= 0.5;
        if (mods.doubleTime) ratio *= 2.0;

        double semis = slot.tuneSemitones;
        if (slot.isPitched && keyRoot >= 0 && keyRoot <= 11)
        {
            const int sampleRootPc = ((slot.rootMidiNote % 12) + 12) % 12;
            int diff = keyRoot - sampleRootPc;
            if (diff > 6) diff -= 12;
            if (diff < -6) diff += 12;
            semis += static_cast<double>(diff);
        }
        if (mods.pitchDrop) semis -= 5.0;
        if (mods.octaveUp)  semis += 12.0;

        if (v.slotIndex >= 24 && mods.articulation == 1) semis += 12.0;
        if (v.slotIndex >= 24 && mods.articulation == 2) semis -= 12.0;

        const double basePitchRatio = ratio * std::pow(2.0, semis / 12.0);
        const bool reversed = slot.reverse ^ mods.reverse;

        const float gainLin = juce::Decibels::decibelsToGain(slot.gainDb) * v.velocity;
        const float panAngle = (slot.pan + 1.0f) * 0.25f * juce::MathConstants<float>::pi;
        const float panL = std::cos(panAngle) * 1.4142f * gainLin;
        const float panR = std::sin(panAngle) * 1.4142f * gainLin;

        // Per-voice 1-pole highpass (Lo Cut)
        const bool loCutActive = slot.loCutHz > 25.0f;
        const double safeLoCut = juce::jlimit(20.0, 2000.0, static_cast<double>(slot.loCutHz));
        const double hpCoeff = std::exp(-juce::MathConstants<double>::twoPi * safeLoCut / currentSampleRate);

        // Chamberlin SVF parameters (safe up to ~0.42 * sr)
        const bool filterActive = (slot.filterMode != 0) || (slot.cutoffHz < 19200.0f);
        const double safeFreq = juce::jlimit(60.0, currentSampleRate * 0.38, static_cast<double>(slot.cutoffHz));
        const double fCoeff = 2.0 * std::sin(juce::MathConstants<double>::pi * safeFreq / currentSampleRate);
        const double qDamp = 1.0 / juce::jlimit(0.5, 8.0, static_cast<double>(slot.resonance));

        const double bpm = hostBpm > 10.0 ? hostBpm : 120.0;
        const int stutterLen = mods.stutter16
                                   ? static_cast<int>((60.0 / bpm / 4.0) * currentSampleRate)
                                   : static_cast<int>((60.0 / bpm / 2.0) * currentSampleRate);

        for (int i = 0; i < numSamples; ++i)
        {
            if (v.releasing)
            {
                v.envLevel -= v.envReleaseStep;
                if (v.envLevel <= 0.0)
                {
                    v.envLevel = 0.0;
                    v.active = false;
                    break;
                }
            }
            else if (v.envLevel < 1.0)
            {
                v.envLevel = juce::jmin(1.0, v.envLevel + v.envAttackStep);
            }

            if (mods.tapeStop)
                v.tapeStopFactor = juce::jmax(0.02f, v.tapeStopFactor - static_cast<float>(2.5 / currentSampleRate));
            else
                v.tapeStopFactor = juce::jmin(1.0f, v.tapeStopFactor + static_cast<float>(8.0 / currentSampleRate));

            if (mods.pitchRise)
                v.riseSemis = juce::jmin(12.0f, v.riseSemis + static_cast<float>(16.0 / currentSampleRate));
            else
                v.riseSemis = juce::jmax(0.0f, v.riseSemis - static_cast<float>(32.0 / currentSampleRate));

            const double modPitch = basePitchRatio * v.tapeStopFactor * std::pow(2.0, v.riseSemis / 12.0);
            const double step = reversed ? -modPitch : modPitch;

            const int idx0 = juce::jlimit(regStart, regEnd - 1, static_cast<int>(v.position));
            const int idx1 = juce::jmin(regEnd - 1, idx0 + 1);
            const float frac = static_cast<float>(v.position - static_cast<double>(idx0));

            double sL = srcL[idx0] + (srcL[idx1] - srcL[idx0]) * frac;
            double sR = srcR[idx0] + (srcR[idx1] - srcR[idx0]) * frac;

            if (loCutActive)
            {
                const double yL = hpCoeff * (v.hpPrevOutL + sL - v.hpPrevInL);
                v.hpPrevInL = sL;
                v.hpPrevOutL = yL;
                sL = yL;

                const double yR = hpCoeff * (v.hpPrevOutR + sR - v.hpPrevInR);
                v.hpPrevInR = sR;
                v.hpPrevOutR = yR;
                sR = yR;
            }

            if (filterActive)
            {
                // Run 2x oversampled SVF step for stability
                for (int os = 0; os < 2; ++os)
                {
                    const double fHalf = fCoeff * 0.5;
                    const double hpL = sL - v.svfLowL - qDamp * v.svfBandL;
                    v.svfBandL += fHalf * hpL;
                    v.svfLowL += fHalf * v.svfBandL;

                    const double hpR = sR - v.svfLowR - qDamp * v.svfBandR;
                    v.svfBandR += fHalf * hpR;
                    v.svfLowR += fHalf * v.svfBandR;

                    if (os == 1)
                    {
                        if (slot.filterMode == 1)      { sL = hpL; sR = hpR; }
                        else if (slot.filterMode == 2) { sL = v.svfBandL; sR = v.svfBandR; }
                        else                           { sL = v.svfLowL; sR = v.svfLowR; }
                    }
                }
            }

            const float env = static_cast<float>(v.envLevel);
            outL[startSample + i] += static_cast<float>(sL) * env * panL;
            if (outR != outL)
                outR[startSample + i] += static_cast<float>(sR) * env * panR;

            v.position += step;

            if ((mods.stutter8 || mods.stutter16) && stutterLen > 64)
            {
                if (++v.stutterCounter >= stutterLen)
                {
                    v.stutterCounter = 0;
                    v.position = v.stutterAnchor;
                }
            }
            else
            {
                v.stutterAnchor = v.position;
                v.stutterCounter = 0;
            }

            if (v.position >= static_cast<double>(regEnd))
            {
                if (slot.isLoop)
                    v.position = static_cast<double>(regStart) + std::fmod(v.position - regStart, static_cast<double>(regLen));
                else
                {
                    v.active = false;
                    break;
                }
            }
            else if (v.position < static_cast<double>(regStart))
            {
                if (slot.isLoop)
                    v.position = static_cast<double>(regEnd - 1) - std::fmod(regStart - v.position, static_cast<double>(regLen));
                else
                {
                    v.active = false;
                    break;
                }
            }
        }

        if (v.active)
        {
            mask |= (1ULL << v.slotIndex);
            const float normPos = static_cast<float>((v.position - regStart) / juce::jmax(1, regLen));
            playheadPositions[static_cast<size_t>(v.slotIndex)].store(juce::jlimit(0.0f, 1.0f, normPos), std::memory_order_relaxed);
        }
        else
        {
            playheadPositions[static_cast<size_t>(v.slotIndex)].store(0.0f, std::memory_order_relaxed);
        }
    }

    activeSlotMask.store(mask, std::memory_order_relaxed);
}

} // namespace panchathurya
