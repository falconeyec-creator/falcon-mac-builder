#include "MasterDSP.h"
#include <cmath>

namespace panchathurya
{

MasterDSP::MasterDSP()
{
    for (auto& b : vizBars)
        b.store(0.0f, std::memory_order_relaxed);
}

void MasterDSP::prepare(double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;

    juce::dsp::ProcessSpec spec;
    spec.sampleRate = currentSampleRate;
    spec.maximumBlockSize = static_cast<juce::uint32>(juce::jmax(64, samplesPerBlock));
    spec.numChannels = 2;

    lowShelf.prepare(spec);
    midPeak.prepare(spec);
    highShelf.prepare(spec);
    lastLowDb = lastMidDb = lastHighDb = -999.0f;

    compressor.prepare(spec);
    compressor.setAttack(8.0f);
    compressor.setRelease(110.0f);

    reverb.prepare(spec);
    reverbParams.roomSize = 0.72f;
    reverbParams.damping = 0.48f;
    reverbParams.width = 1.0f;
    reverbParams.freezeMode = 0.0f;
    reverb.setParameters(reverbParams);

    wetBuffer.setSize(2, juce::jmax(64, samplesPerBlock));
    haasBuffer.assign(static_cast<size_t>(currentSampleRate * 0.05) + 64, 0.0f);
    haasWritePos = 0;

    const size_t maxDelay = static_cast<size_t>(currentSampleRate * 2.5) + 64;
    delayBufL.assign(maxDelay, 0.0f);
    delayBufR.assign(maxDelay, 0.0f);
    delayWritePos = 0;

    reset();
}

void MasterDSP::reset()
{
    holdL = holdR = 0.0f;
    decimateCounter = 0.0f;
    lofiLpL = lofiLpR = 0.0;
    lofiHpL = lofiHpR = 0.0;
    lofiHpPrevInL = lofiHpPrevInR = 0.0;
    fastEnvL = fastEnvR = 0.0;
    slowEnvL = slowEnvR = 0.0;
    std::fill(haasBuffer.begin(), haasBuffer.end(), 0.0f);
    std::fill(delayBufL.begin(), delayBufL.end(), 0.0f);
    std::fill(delayBufR.begin(), delayBufR.end(), 0.0f);
    lowShelf.reset();
    midPeak.reset();
    highShelf.reset();
    compressor.reset();
    reverb.reset();
}

float MasterDSP::getVizBar(int idx) const noexcept
{
    if (idx < 0 || idx >= 16) return 0.0f;
    return vizBars[static_cast<size_t>(idx)].load(std::memory_order_relaxed);
}

void MasterDSP::process(juce::AudioBuffer<float>& buffer, const AdvancedFXParams& params)
{
    const int numSamples = buffer.getNumSamples();
    if (numSamples == 0) return;

    auto* L = buffer.getWritePointer(0);
    auto* R = buffer.getNumChannels() > 1 ? buffer.getWritePointer(1) : L;

    const float lofi = juce::jlimit(0.0f, 1.0f, params.lofi);
    const float trans = juce::jlimit(0.0f, 1.0f, params.transient);
    const float width = juce::jlimit(0.0f, 1.0f, params.width);
    const float revAmt = juce::jlimit(0.0f, 1.0f, params.reverb);
    const float drive = juce::jlimit(0.0f, 1.0f, params.drive);

    const double lpFreq = 20000.0 - lofi * 17200.0;
    const double lpCoeff = 1.0 - std::exp(-juce::MathConstants<double>::twoPi * lpFreq / currentSampleRate);
    const double hpFreq = 20.0 + lofi * 280.0;
    const double hpCoeff = std::exp(-juce::MathConstants<double>::twoPi * hpFreq / currentSampleRate);

    const float sampleRateStep = 1.0f + lofi * 7.5f;
    const float bitLevels = std::pow(2.0f, 16.0f - lofi * 10.5f);

    const double fastAtt = std::exp(-1.0 / (0.002 * currentSampleRate));
    const double fastRel = std::exp(-1.0 / (0.025 * currentSampleRate));
    const double slowAtt = std::exp(-1.0 / (0.025 * currentSampleRate));
    const double slowRel = std::exp(-1.0 / (0.140 * currentSampleRate));

    const float stereoSideGain = width * 2.0f;
    const int haasDelaySamples = static_cast<int>(0.008 * currentSampleRate * juce::jmax(0.0f, width - 0.5f) * 2.0f);
    const int haasSize = static_cast<int>(haasBuffer.size());

    // Delay time from BPM
    const double bpm = params.hostBpm > 20.0 ? params.hostBpm : 120.0;
    static const double divBeats[4] = { 1.0, 0.5, 0.75, 0.25 };
    const double delaySec = (60.0 / bpm) * divBeats[juce::jlimit(0, 3, params.delayDivision)];
    const int delayLen = static_cast<int>(delayBufL.size());
    const int delaySamplesL = juce::jlimit(1, delayLen - 1, static_cast<int>(delaySec * currentSampleRate));
    const int delaySamplesR = juce::jlimit(1, delayLen - 1, static_cast<int>(delaySec * 1.5 * currentSampleRate));
    const float dMix = juce::jlimit(0.0f, 0.85f, params.delayMix);
    const float dFb = juce::jlimit(0.0f, 0.82f, params.delayFeedback);

    for (int i = 0; i < numSamples; ++i)
    {
        float xL = L[i];
        float xR = R[i];

        // 1. TRANSIENT SHAPER
        if (trans > 0.01f)
        {
            const double absL = std::abs(xL);
            const double absR = std::abs(xR);
            fastEnvL = absL > fastEnvL ? fastAtt * fastEnvL + (1.0 - fastAtt) * absL : fastRel * fastEnvL + (1.0 - fastRel) * absL;
            fastEnvR = absR > fastEnvR ? fastAtt * fastEnvR + (1.0 - fastAtt) * absR : fastRel * fastEnvR + (1.0 - fastRel) * absR;
            slowEnvL = absL > slowEnvL ? slowAtt * slowEnvL + (1.0 - slowAtt) * absL : slowRel * slowEnvL + (1.0 - slowRel) * absL;
            slowEnvR = absR > slowEnvR ? slowAtt * slowEnvR + (1.0 - slowAtt) * absR : slowRel * slowEnvR + (1.0 - slowRel) * absR;

            const double diffL = juce::jmax(0.0, fastEnvL - slowEnvL);
            const double diffR = juce::jmax(0.0, fastEnvR - slowEnvR);
            xL *= juce::jmin(2.8f, 1.0f + static_cast<float>(diffL * 7.5 * trans));
            xR *= juce::jmin(2.8f, 1.0f + static_cast<float>(diffR * 7.5 * trans));
        }

        // 2. ANALOG TAPE DRIVE
        if (drive > 0.01f)
        {
            const float gDrive = 1.0f + drive * 3.5f;
            xL = std::tanh(xL * gDrive) / std::tanh(gDrive);
            xR = std::tanh(xR * gDrive) / std::tanh(gDrive);
        }

        // 3. LO-FI
        if (lofi > 0.01f)
        {
            decimateCounter += 1.0f;
            if (decimateCounter >= sampleRateStep)
            {
                decimateCounter -= sampleRateStep;
                holdL = std::round(xL * bitLevels) / bitLevels;
                holdR = std::round(xR * bitLevels) / bitLevels;
            }

            const double satL = std::tanh(holdL * (1.0f + lofi * 1.4f));
            const double satR = std::tanh(holdR * (1.0f + lofi * 1.4f));

            lofiLpL += lpCoeff * (satL - lofiLpL);
            lofiLpR += lpCoeff * (satR - lofiLpR);

            lofiHpL = hpCoeff * (lofiHpL + lofiLpL - lofiHpPrevInL);
            lofiHpR = hpCoeff * (lofiHpR + lofiLpR - lofiHpPrevInR);
            lofiHpPrevInL = lofiLpL;
            lofiHpPrevInR = lofiLpR;

            const float blend = juce::jmin(1.0f, lofi * 1.35f);
            xL = xL * (1.0f - blend) + static_cast<float>(lofiHpL) * blend;
            xR = xR * (1.0f - blend) + static_cast<float>(lofiHpR) * blend;
        }

        // 4. STEREO WIDTH
        if (L != R)
        {
            if (haasSize > 0)
            {
                haasBuffer[static_cast<size_t>(haasWritePos)] = xR;
                if (haasDelaySamples > 1)
                {
                    int readPos = haasWritePos - haasDelaySamples;
                    if (readPos < 0) readPos += haasSize;
                    xR = xR * 0.72f + haasBuffer[static_cast<size_t>(readPos)] * 0.28f;
                }
                haasWritePos = (haasWritePos + 1) % haasSize;
            }

            const float mid = 0.5f * (xL + xR);
            const float side = 0.5f * (xL - xR) * stereoSideGain;
            xL = mid + side;
            xR = mid - side;
        }

        // 5. TEMPO-SYNCED PING-PONG DELAY
        if (delayLen > 0)
        {
            int rL = delayWritePos - delaySamplesL;
            int rR = delayWritePos - delaySamplesR;
            if (rL < 0) rL += delayLen;
            if (rR < 0) rR += delayLen;

            const float tapL = delayBufL[static_cast<size_t>(rL)];
            const float tapR = delayBufR[static_cast<size_t>(rR)];

            delayBufL[static_cast<size_t>(delayWritePos)] = xL + tapR * dFb;
            delayBufR[static_cast<size_t>(delayWritePos)] = xR + tapL * dFb;
            delayWritePos = (delayWritePos + 1) % delayLen;

            if (dMix > 0.005f)
            {
                xL += tapL * dMix;
                xR += tapR * dMix;
            }
        }

        L[i] = xL;
        if (R != L) R[i] = xR;
    }

    // 6. 3-BAND MASTER EQ
    if (std::abs(params.eqLowDb - lastLowDb) > 0.05f)
    {
        lastLowDb = params.eqLowDb;
        *lowShelf.state = *juce::dsp::IIR::Coefficients<float>::makeLowShelf(
            currentSampleRate, 110.0f, 0.707f, juce::Decibels::decibelsToGain(lastLowDb));
    }
    if (std::abs(params.eqMidDb - lastMidDb) > 0.05f)
    {
        lastMidDb = params.eqMidDb;
        *midPeak.state = *juce::dsp::IIR::Coefficients<float>::makePeakFilter(
            currentSampleRate, 1400.0f, 0.85f, juce::Decibels::decibelsToGain(lastMidDb));
    }
    if (std::abs(params.eqHighDb - lastHighDb) > 0.05f)
    {
        lastHighDb = params.eqHighDb;
        *highShelf.state = *juce::dsp::IIR::Coefficients<float>::makeHighShelf(
            currentSampleRate, 6800.0f, 0.707f, juce::Decibels::decibelsToGain(lastHighDb));
    }

    if (buffer.getNumChannels() >= 2)
    {
        juce::dsp::AudioBlock<float> eqBlock(buffer);
        juce::dsp::ProcessContextReplacing<float> eqCtx(eqBlock);
        if (std::abs(lastLowDb) > 0.1f)  lowShelf.process(eqCtx);
        if (std::abs(lastMidDb) > 0.1f)  midPeak.process(eqCtx);
        if (std::abs(lastHighDb) > 0.1f) highShelf.process(eqCtx);

        // 7. BUS GLUE COMPRESSOR
        if (params.compAmount > 0.02f)
        {
            compressor.setThreshold(-4.0f - params.compAmount * 22.0f);
            compressor.setRatio(1.5f + params.compAmount * 4.5f);
            compressor.process(eqCtx);
            buffer.applyGain(1.0f + params.compAmount * 0.45f);
        }
    }

    // 8. REVERB
    if (revAmt > 0.005f)
    {
        if (wetBuffer.getNumSamples() < numSamples)
            wetBuffer.setSize(2, numSamples, false, false, true);

        wetBuffer.copyFrom(0, 0, buffer, 0, 0, numSamples);
        if (buffer.getNumChannels() > 1)
            wetBuffer.copyFrom(1, 0, buffer, 1, 0, numSamples);
        else
            wetBuffer.copyFrom(1, 0, buffer, 0, 0, numSamples);

        reverbParams.roomSize = 0.55f + revAmt * 0.40f;
        reverbParams.damping = 0.55f - revAmt * 0.25f;
        reverbParams.wetLevel = 1.0f;
        reverbParams.dryLevel = 0.0f;
        reverb.setParameters(reverbParams);

        juce::dsp::AudioBlock<float> wetBlock(wetBuffer.getArrayOfWritePointers(), 2, static_cast<size_t>(numSamples));
        juce::dsp::ProcessContextReplacing<float> ctx(wetBlock);
        reverb.process(ctx);

        const float wetMix = revAmt * 0.65f;
        const float dryMix = 1.0f - revAmt * 0.20f;
        for (int i = 0; i < numSamples; ++i)
        {
            L[i] = L[i] * dryMix + wetBuffer.getSample(0, i) * wetMix;
            if (R != L) R[i] = R[i] * dryMix + wetBuffer.getSample(1, i) * wetMix;
        }
    }

    // 9. SOFT LIMITER + METERING + 16-BAR ENERGY VISUALIZER
    float maxL = 0.0f, maxR = 0.0f;
    for (int i = 0; i < numSamples; ++i)
    {
        L[i] = std::tanh(L[i] * 0.92f) / 0.92f;
        maxL = juce::jmax(maxL, std::abs(L[i]));
        if (R != L)
        {
            R[i] = std::tanh(R[i] * 0.92f) / 0.92f;
            maxR = juce::jmax(maxR, std::abs(R[i]));
        }
        else
        {
            maxR = maxL;
        }
    }

    peakL.store(maxL, std::memory_order_relaxed);
    peakR.store(maxR, std::memory_order_relaxed);

    const float energy = 0.5f * (maxL + maxR);
    vizPhase += static_cast<double>(numSamples) / currentSampleRate * 14.0;
    for (int b = 0; b < 16; ++b)
    {
        const float shape = 0.55f + 0.45f * std::sin(static_cast<float>(vizPhase) + b * 0.65f);
        const float prev = vizBars[static_cast<size_t>(b)].load(std::memory_order_relaxed);
        const float target = juce::jlimit(0.0f, 1.0f, energy * shape * 1.4f);
        vizBars[static_cast<size_t>(b)].store(target > prev ? target : prev * 0.84f, std::memory_order_relaxed);
    }
}

} // namespace panchathurya
