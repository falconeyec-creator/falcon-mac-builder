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

    const size_t flutterMax = static_cast<size_t>(currentSampleRate * 0.025) + 32;
    flutterBufL.assign(flutterMax, 0.0f);
    flutterBufR.assign(flutterMax, 0.0f);
    flutterWritePos = 0;
    flutterPhase = 0.0;

    const size_t revPreMax = static_cast<size_t>(currentSampleRate * 0.25) + 64;
    revPreBufL.assign(revPreMax, 0.0f);
    revPreBufR.assign(revPreMax, 0.0f);
    revPreWritePos = 0;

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
    flutterPhase = 0.0;
    std::fill(flutterBufL.begin(), flutterBufL.end(), 0.0f);
    std::fill(flutterBufR.begin(), flutterBufR.end(), 0.0f);
    flutterWritePos = 0;
    fastEnvL = fastEnvR = 0.0;
    slowEnvL = slowEnvR = 0.0;
    mbLpL = mbLpR = 0.0;
    std::fill(haasBuffer.begin(), haasBuffer.end(), 0.0f);
    haasWritePos = 0;
    std::fill(revPreBufL.begin(), revPreBufL.end(), 0.0f);
    std::fill(revPreBufR.begin(), revPreBufR.end(), 0.0f);
    revPreWritePos = 0;
    revLpL = revLpR = 0.0;
    revHpL = revHpR = 0.0;
    revHpPrevInL = revHpPrevInR = 0.0;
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
    const float lofiFreq = juce::jlimit(0.0f, 1.0f, params.lofiFreq);
    const float lofiFlutter = juce::jlimit(0.0f, 1.0f, params.lofiFlutter);
    const float lofiDrive = juce::jlimit(0.0f, 1.0f, params.lofiDrive);

    const float trans = juce::jlimit(0.0f, 1.0f, params.transient);
    const float transSustain = juce::jlimit(0.0f, 1.0f, params.transSustain);
    const float transGain = juce::jlimit(0.0f, 1.0f, params.transGain);
    const float transClip = juce::jlimit(0.0f, 1.0f, params.transClip);

    const float width = juce::jlimit(0.0f, 1.0f, params.width);
    const float monoBass = juce::jlimit(0.0f, 1.0f, params.monoBass);
    const float haasAmt = juce::jlimit(0.0f, 1.0f, params.haasMs);

    const float revAmt = juce::jlimit(0.0f, 1.0f, params.reverb);
    const float revEarly = juce::jlimit(0.0f, 1.0f, params.revEarly);
    const float revSize = juce::jlimit(0.0f, 1.0f, params.revSize);
    const float revLpf = juce::jlimit(0.0f, 1.0f, params.revLpf);
    const float revPreDelay = juce::jlimit(0.0f, 1.0f, params.revPreDelay);
    const float revHpf = juce::jlimit(0.0f, 1.0f, params.revHpf);

    const float totalDrive = juce::jlimit(0.0f, 1.0f, params.drive + lofiDrive * 0.65f);

    const double lpFreq = 20000.0 - lofiFreq * 17200.0;
    const double lpCoeff = 1.0 - std::exp(-juce::MathConstants<double>::twoPi * lpFreq / currentSampleRate);
    const double hpFreq = 20.0 + lofiFreq * 280.0;
    const double hpCoeff = std::exp(-juce::MathConstants<double>::twoPi * hpFreq / currentSampleRate);
    const double flutterInc = juce::MathConstants<double>::twoPi * 4.8 / currentSampleRate;
    const int flutterSize = static_cast<int>(flutterBufL.size());

    const float sampleRateStep = 1.0f + lofi * 7.5f;
    const float bitLevels = std::pow(2.0f, 16.0f - lofi * 10.5f);

    const double fastAtt = std::exp(-1.0 / (0.002 * currentSampleRate));
    const double fastRel = std::exp(-1.0 / (0.025 * currentSampleRate));
    const double slowAtt = std::exp(-1.0 / (0.025 * currentSampleRate));
    const double slowRel = std::exp(-1.0 / (0.140 * currentSampleRate));

    const float stereoSideGain = width * 2.0f;
    const float haasNorm = juce::jmax(haasAmt, juce::jmax(0.0f, width - 0.5f) * 2.0f);
    const int haasDelaySamples = static_cast<int>(0.015 * currentSampleRate * haasNorm);
    const int haasSize = static_cast<int>(haasBuffer.size());
    const double mbCoeff = 1.0 - std::exp(-juce::MathConstants<double>::twoPi * 180.0 / currentSampleRate);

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

        // 1. TRANSIENT SHAPER (Attack, Sustain, Gain, Soft Clip)
        if (trans > 0.01f || std::abs(transSustain - 0.30f) > 0.01f)
        {
            const double absL = std::abs(xL);
            const double absR = std::abs(xR);
            fastEnvL = absL > fastEnvL ? fastAtt * fastEnvL + (1.0 - fastAtt) * absL : fastRel * fastEnvL + (1.0 - fastRel) * absL;
            fastEnvR = absR > fastEnvR ? fastAtt * fastEnvR + (1.0 - fastAtt) * absR : fastRel * fastEnvR + (1.0 - fastRel) * absR;
            slowEnvL = absL > slowEnvL ? slowAtt * slowEnvL + (1.0 - slowAtt) * absL : slowRel * slowEnvL + (1.0 - slowRel) * absL;
            slowEnvR = absR > slowEnvR ? slowAtt * slowEnvR + (1.0 - slowAtt) * absR : slowRel * slowEnvR + (1.0 - slowRel) * absR;

            const double diffL = juce::jmax(0.0, fastEnvL - slowEnvL);
            const double diffR = juce::jmax(0.0, fastEnvR - slowEnvR);
            const float susDelta = (transSustain - 0.30f) * 2.2f;
            const float gL = juce::jlimit(0.45f, 2.8f, 1.0f + static_cast<float>(diffL * 7.5 * trans + slowEnvL * susDelta));
            const float gR = juce::jlimit(0.45f, 2.8f, 1.0f + static_cast<float>(diffR * 7.5 * trans + slowEnvR * susDelta));
            xL *= gL;
            xR *= gR;
        }
        const float transTrim = 0.75f + transGain * 0.55f;
        xL *= transTrim;
        xR *= transTrim;
        if (transClip > 0.02f)
        {
            const float cDrive = 1.0f + transClip * 2.4f;
            const float norm = std::tanh(cDrive);
            xL = std::tanh(xL * cDrive) / norm;
            xR = std::tanh(xR * cDrive) / norm;
        }

        // 2. ANALOG TAPE DRIVE (Bus Drive + LoFi Tape Sat)
        if (totalDrive > 0.01f)
        {
            const float gDrive = 1.0f + totalDrive * 3.5f;
            xL = std::tanh(xL * gDrive) / std::tanh(gDrive);
            xR = std::tanh(xR * gDrive) / std::tanh(gDrive);
        }

        // 3. LO-FI (Bitcrush/Decimate + Tone LP/HP + Tape Flutter)
        if (flutterSize > 16)
        {
            flutterBufL[static_cast<size_t>(flutterWritePos)] = xL;
            flutterBufR[static_cast<size_t>(flutterWritePos)] = xR;
            if (lofiFlutter > 0.01f)
            {
                flutterPhase += flutterInc;
                if (flutterPhase > juce::MathConstants<double>::twoPi)
                    flutterPhase -= juce::MathConstants<double>::twoPi;
                const double modSamples = (2.5 + 2.2 * lofiFlutter * std::sin(flutterPhase)) * (currentSampleRate * 0.001);
                double readIdx = static_cast<double>(flutterWritePos) - modSamples;
                if (readIdx < 0.0) readIdx += flutterSize;
                const int i0 = static_cast<int>(readIdx) % flutterSize;
                const int i1 = (i0 + 1) % flutterSize;
                const float frac = static_cast<float>(readIdx - std::floor(readIdx));
                const float flL = flutterBufL[static_cast<size_t>(i0)] + (flutterBufL[static_cast<size_t>(i1)] - flutterBufL[static_cast<size_t>(i0)]) * frac;
                const float flR = flutterBufR[static_cast<size_t>(i0)] + (flutterBufR[static_cast<size_t>(i1)] - flutterBufR[static_cast<size_t>(i0)]) * frac;
                const float flMix = juce::jlimit(0.0f, 1.0f, lofiFlutter * 0.85f);
                xL = xL * (1.0f - flMix) + flL * flMix;
                xR = xR * (1.0f - flMix) + flR * flMix;
            }
            flutterWritePos = (flutterWritePos + 1) % flutterSize;
        }

        const float lofiTone = juce::jmax(lofi, lofiFreq);
        if (lofiTone > 0.01f)
        {
            if (lofi > 0.01f)
            {
                decimateCounter += 1.0f;
                if (decimateCounter >= sampleRateStep)
                {
                    decimateCounter -= sampleRateStep;
                    holdL = std::round(xL * bitLevels) / bitLevels;
                    holdR = std::round(xR * bitLevels) / bitLevels;
                }
            }
            else
            {
                holdL = xL;
                holdR = xR;
            }

            const double satL = std::tanh(holdL * (1.0f + lofi * 1.4f));
            const double satR = std::tanh(holdR * (1.0f + lofi * 1.4f));

            lofiLpL += lpCoeff * (satL - lofiLpL);
            lofiLpR += lpCoeff * (satR - lofiLpR);

            lofiHpL = hpCoeff * (lofiHpL + lofiLpL - lofiHpPrevInL);
            lofiHpR = hpCoeff * (lofiHpR + lofiLpR - lofiHpPrevInR);
            lofiHpPrevInL = lofiLpL;
            lofiHpPrevInR = lofiLpR;

            const float blend = juce::jmin(1.0f, lofiTone * 1.35f);
            xL = xL * (1.0f - blend) + static_cast<float>(lofiHpL) * blend;
            xR = xR * (1.0f - blend) + static_cast<float>(lofiHpR) * blend;
        }

        // 4. STEREO WIDTH (Haas + M/S Width + Mono Bass)
        if (L != R)
        {
            if (haasSize > 0)
            {
                haasBuffer[static_cast<size_t>(haasWritePos)] = xR;
                if (haasDelaySamples > 1)
                {
                    int readPos = haasWritePos - haasDelaySamples;
                    if (readPos < 0) readPos += haasSize;
                    const float hWet = 0.28f * juce::jlimit(0.0f, 1.0f, haasNorm);
                    xR = xR * (1.0f - hWet * 0.6f) + haasBuffer[static_cast<size_t>(readPos)] * hWet;
                }
                haasWritePos = (haasWritePos + 1) % haasSize;
            }

            const float mid = 0.5f * (xL + xR);
            float side = 0.5f * (xL - xR) * stereoSideGain;
            if (monoBass > 0.01f)
            {
                mbLpL += mbCoeff * (static_cast<double>(side) - mbLpL);
                const float sideLow = static_cast<float>(mbLpL);
                const float sideHigh = side - sideLow;
                side = sideHigh + sideLow * (1.0f - monoBass);
            }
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

    // 8. REVERB (Mix, EarlyMix, Size, PreDelay, LPF, HPF)
    if (revAmt > 0.005f)
    {
        if (wetBuffer.getNumSamples() < numSamples)
            wetBuffer.setSize(2, numSamples, false, false, true);

        const int preBufLen = static_cast<int>(revPreBufL.size());
        const int preDelaySamples = preBufLen > 8
            ? juce::jlimit(0, preBufLen - 2, static_cast<int>(revPreDelay * 0.14 * currentSampleRate))
            : 0;
        const int earlyDelaySamples = preBufLen > 8
            ? juce::jlimit(1, preBufLen - 2, static_cast<int>(0.018 * currentSampleRate))
            : 1;
        const float earlyGain = revAmt * revEarly * 0.35f;

        auto* wetL = wetBuffer.getWritePointer(0);
        auto* wetR = wetBuffer.getWritePointer(1);

        for (int i = 0; i < numSamples; ++i)
        {
            const float inL = L[i];
            const float inR = (R != L) ? R[i] : inL;
            if (preBufLen > 8)
            {
                revPreBufL[static_cast<size_t>(revPreWritePos)] = inL;
                revPreBufR[static_cast<size_t>(revPreWritePos)] = inR;

                int preIdx = revPreWritePos - preDelaySamples;
                if (preIdx < 0) preIdx += preBufLen;
                wetL[i] = revPreBufL[static_cast<size_t>(preIdx)];
                wetR[i] = revPreBufR[static_cast<size_t>(preIdx)];

                int eIdx = revPreWritePos - earlyDelaySamples;
                if (eIdx < 0) eIdx += preBufLen;
                L[i] += revPreBufL[static_cast<size_t>(eIdx)] * earlyGain;
                if (R != L) R[i] += revPreBufR[static_cast<size_t>(eIdx)] * earlyGain;

                revPreWritePos = (revPreWritePos + 1) % preBufLen;
            }
            else
            {
                wetL[i] = inL;
                wetR[i] = inR;
            }
        }

        reverbParams.roomSize = juce::jlimit(0.15f, 0.98f, 0.25f + revSize * 0.72f);
        reverbParams.damping = juce::jlimit(0.05f, 0.95f, 1.0f - revLpf * 0.85f);
        reverbParams.wetLevel = 1.0f;
        reverbParams.dryLevel = 0.0f;
        reverb.setParameters(reverbParams);

        juce::dsp::AudioBlock<float> wetBlock(wetBuffer.getArrayOfWritePointers(), 2, static_cast<size_t>(numSamples));
        juce::dsp::ProcessContextReplacing<float> ctx(wetBlock);
        reverb.process(ctx);

        const double rLpFreq = 1200.0 + revLpf * 16800.0;
        const double rLpCoeff = 1.0 - std::exp(-juce::MathConstants<double>::twoPi * rLpFreq / currentSampleRate);
        const double rHpFreq = 20.0 + revHpf * 650.0;
        const double rHpCoeff = std::exp(-juce::MathConstants<double>::twoPi * rHpFreq / currentSampleRate);

        const float wetMix = revAmt * 0.65f;
        const float dryMix = 1.0f - revAmt * 0.20f;
        for (int i = 0; i < numSamples; ++i)
        {
            double wL = wetL[i];
            double wR = wetR[i];
            const double hpL = rHpCoeff * (revHpL + wL - revHpPrevInL);
            revHpPrevInL = wL; revHpL = hpL;
            const double hpR = rHpCoeff * (revHpR + wR - revHpPrevInR);
            revHpPrevInR = wR; revHpR = hpR;
            revLpL += rLpCoeff * (hpL - revLpL);
            revLpR += rLpCoeff * (hpR - revLpR);

            L[i] = L[i] * dryMix + static_cast<float>(revLpL) * wetMix;
            if (R != L) R[i] = R[i] * dryMix + static_cast<float>(revLpR) * wetMix;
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
