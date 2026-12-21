#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace panchathurya
{

PanchathuryaAudioProcessor::PanchathuryaAudioProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "PARAMETERS", createParameterLayout())
{
    packConfig = packManager.loadDefaultOrBundledPack();
#if defined(FALCON_LICENSE_DISABLED) && (FALCON_LICENSE_DISABLED == 0)
    // Hard-compiled customer release: lock authoring & ignore pack.json license overrides
    packConfig.customerLocked = true;
    packConfig.falconRequired = true;
#else
    licenseManager.configure(packConfig.falconProductId, packConfig.falconLicenseUrl);
#endif
    refreshActivationStatus();
    if (juce::MessageManager::getInstanceWithoutCreating() != nullptr)
        licensePollTimer.startTimer(1000);
    lastHostBpm.store(packConfig.defaultBpm > 10.0 ? packConfig.defaultBpm : 120.0, std::memory_order_relaxed);
    if (!packConfig.presets.empty())
        applyPresetParameters(packConfig.presets[0]);
}

PanchathuryaAudioProcessor::~PanchathuryaAudioProcessor()
{
    licensePollTimer.stopTimer();
}

juce::AudioProcessorValueTreeState::ParameterLayout PanchathuryaAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("lofi", 1), "LoFi", 0.0f, 1.0f, 0.08f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("lofiFreq", 1), "LoFi Tone", 0.0f, 1.0f, 0.08f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("lofiFlutter", 1), "LoFi Flutter", 0.0f, 1.0f, 0.12f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("lofiDrive", 1), "LoFi Tape Sat", 0.0f, 1.0f, 0.15f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("transient", 1), "Transient", 0.0f, 1.0f, 0.35f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("transSustain", 1), "Transient Sustain", 0.0f, 1.0f, 0.30f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("transGain", 1), "Transient Gain", 0.0f, 1.0f, 0.50f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("transClip", 1), "Transient Soft Clip", 0.0f, 1.0f, 0.20f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("width", 1), "Width", 0.0f, 1.0f, 0.55f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("monoBass", 1), "Mono Bass", 0.0f, 1.0f, 0.35f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("haasMs", 1), "Haas Width", 0.0f, 1.0f, 0.30f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("reverb", 1), "Reverb", 0.0f, 1.0f, 0.38f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("revEarly", 1), "Reverb Early Mix", 0.0f, 1.0f, 0.35f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("revSize", 1), "Reverb Size", 0.0f, 1.0f, 0.65f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("revLpf", 1), "Reverb LPF", 0.0f, 1.0f, 0.72f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("revPreDelay", 1), "Reverb PreDelay", 0.0f, 1.0f, 0.15f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("revHpf", 1), "Reverb HPF", 0.0f, 1.0f, 0.12f));

    // Advanced Master FX
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("drive", 1), "Analog Drive", 0.0f, 1.0f, 0.12f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("delayMix", 1), "Delay Mix", 0.0f, 0.85f, 0.14f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("delayFeedback", 1), "Delay Feedback", 0.0f, 0.82f, 0.32f));
    params.push_back(std::make_unique<juce::AudioParameterInt>(
        juce::ParameterID("delayDiv", 1), "Delay Sync", 0, 3, 1));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("compAmount", 1), "Bus Glue Comp", 0.0f, 1.0f, 0.22f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("eqLow", 1), "EQ Low", -12.0f, 12.0f, 0.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("eqMid", 1), "EQ Mid", -12.0f, 12.0f, 0.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("eqHigh", 1), "EQ High", -12.0f, 12.0f, 0.0f));

    // Key, Speed, Sequencer & Output
    params.push_back(std::make_unique<juce::AudioParameterInt>(
        juce::ParameterID("keyRoot", 1), "Key Root", -1, 11, -1));
    params.push_back(std::make_unique<juce::AudioParameterInt>(
        juce::ParameterID("keyScale", 1), "Key Scale", 0, 4, 0));
    params.push_back(std::make_unique<juce::AudioParameterInt>(
        juce::ParameterID("speedIndex", 1), "Speed", 0, 3, 1));
    params.push_back(std::make_unique<juce::AudioParameterInt>(
        juce::ParameterID("octaveShift", 1), "MIDI Octave Shift", -2, 2, 0));
    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID("seqPlay", 1), "Thala Sequencer", false));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("outputGain", 1), "Output Gain", -60.0f, 6.0f, 0.0f));
    params.push_back(std::make_unique<juce::AudioParameterInt>(
        juce::ParameterID("tempoMode", 1), "Tempo Mode", 0, 1, 0)); // 0=Host Sync, 1=Manual
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("manualBpm", 1), "Manual Tempo BPM", 40.0f, 240.0f, 120.0f));

    return { params.begin(), params.end() };
}

const juce::String PanchathuryaAudioProcessor::getName() const
{
#ifdef PANCHATHURYA_PLUGIN_TITLE
    return PANCHATHURYA_PLUGIN_TITLE;
#else
    return "Panchathurya 3";
#endif
}

void PanchathuryaAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;
    sampleEngine.prepare(currentSampleRate, samplesPerBlock);
    masterDSP.prepare(currentSampleRate, samplesPerBlock);
    seqSampleAccumulator = 0.0;
    seqInternalStep = 0;
    lastHostSeqStep = -1;
}

void PanchathuryaAudioProcessor::releaseResources()
{
    sampleEngine.reset();
    masterDSP.reset();
}

bool PanchathuryaAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono()
        && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;
    return true;
}

void PanchathuryaAudioProcessor::applyPresetParameters(const PresetData& p)
{
    if (auto* param = apvts.getParameter("lofi"))       param->setValueNotifyingHost(p.lofi);
    if (auto* param = apvts.getParameter("lofiFreq"))   param->setValueNotifyingHost(p.lofi);
    if (auto* param = apvts.getParameter("transient"))  param->setValueNotifyingHost(p.transient);
    if (auto* param = apvts.getParameter("width"))      param->setValueNotifyingHost(p.width);
    if (auto* param = apvts.getParameter("reverb"))     param->setValueNotifyingHost(p.reverb);
    if (auto* param = apvts.getParameter("keyRoot"))    param->setValueNotifyingHost(param->convertTo0to1(static_cast<float>(p.keyRoot)));
    if (auto* param = apvts.getParameter("keyScale"))   param->setValueNotifyingHost(param->convertTo0to1(static_cast<float>(p.keyScale)));
    if (auto* param = apvts.getParameter("speedIndex")) param->setValueNotifyingHost(param->convertTo0to1(static_cast<float>(p.speedIndex)));
}

PresetData PanchathuryaAudioProcessor::getActivePresetSnapshot()
{
    const juce::SpinLock::ScopedLockType sl(dataLock);
    const int idx = juce::jlimit(0, juce::jmax(0, static_cast<int>(packConfig.presets.size()) - 1),
                                 activePresetIndex.load(std::memory_order_relaxed));
    if (packConfig.presets.empty())
        return PresetData{};
    return packConfig.presets[static_cast<size_t>(idx)];
}

void PanchathuryaAudioProcessor::selectPreset(int index)
{
    PresetData snapshot;
    {
        const juce::SpinLock::ScopedLockType sl(dataLock);
        if (packConfig.presets.empty())
            return;
        const int clamped = juce::jlimit(0, static_cast<int>(packConfig.presets.size()) - 1, index);
        activePresetIndex.store(clamped, std::memory_order_relaxed);
        snapshot = packConfig.presets[static_cast<size_t>(clamped)];
    }
    sampleEngine.releaseAll();
    applyPresetParameters(snapshot);
    packChangedFlag.store(true, std::memory_order_relaxed);
}

void PanchathuryaAudioProcessor::togglePresetFavorite(int index)
{
    const juce::SpinLock::ScopedLockType sl(dataLock);
    if (index >= 0 && index < static_cast<int>(packConfig.presets.size()))
        packConfig.presets[static_cast<size_t>(index)].favorite = !packConfig.presets[static_cast<size_t>(index)].favorite;
}

void PanchathuryaAudioProcessor::loadExternalPack(const juce::File& packDir)
{
    if (packConfig.customerLocked)
        return;
    PackConfig loaded;
    if (!packManager.loadPackFromDirectory(packDir, loaded))
        return;

    sampleEngine.releaseAll();
    {
        const juce::SpinLock::ScopedLockType sl(dataLock);
        packConfig = std::move(loaded);
#if defined(FALCON_LICENSE_DISABLED) && (FALCON_LICENSE_DISABLED == 0)
        packConfig.customerLocked = true;
        packConfig.falconRequired = true;
#else
        licenseManager.configure(packConfig.falconProductId, packConfig.falconLicenseUrl);
#endif
        activePresetIndex.store(0, std::memory_order_relaxed);
    }
    refreshActivationStatus();

    if (!packConfig.presets.empty())
        applyPresetParameters(packConfig.presets[0]);

    packChangedFlag.store(true, std::memory_order_relaxed);
}

bool PanchathuryaAudioProcessor::loadWavIntoSlot(int slotIndex, const juce::File& wavFile)
{
    if (packConfig.customerLocked || slotIndex < 0 || slotIndex >= kNumSlots)
        return false;

    SlotData tempSlot;
    {
        const juce::SpinLock::ScopedLockType sl(dataLock);
        const int idx = activePresetIndex.load(std::memory_order_relaxed);
        if (idx < 0 || idx >= static_cast<int>(packConfig.presets.size()))
            return false;
        tempSlot = packConfig.presets[static_cast<size_t>(idx)].slots[static_cast<size_t>(slotIndex)];
    }

    if (!packManager.loadWavIntoSlot(wavFile, tempSlot, packConfig.packDirectory))
        return false;

    {
        const juce::SpinLock::ScopedLockType sl(dataLock);
        const int idx = activePresetIndex.load(std::memory_order_relaxed);
        if (idx >= 0 && idx < static_cast<int>(packConfig.presets.size()))
            packConfig.presets[static_cast<size_t>(idx)].slots[static_cast<size_t>(slotIndex)] = std::move(tempSlot);
    }

    packChangedFlag.store(true, std::memory_order_relaxed);
    return true;
}

int PanchathuryaAudioProcessor::importWavFolder(const juce::File& folder)
{
    if (packConfig.customerLocked)
        return 0;
    PresetData copyPreset = getActivePresetSnapshot();
    const int count = packManager.importWavFolderIntoPreset(folder, copyPreset, packConfig.packDirectory);
    if (count > 0)
    {
        const juce::SpinLock::ScopedLockType sl(dataLock);
        const int idx = activePresetIndex.load(std::memory_order_relaxed);
        if (idx >= 0 && idx < static_cast<int>(packConfig.presets.size()))
            packConfig.presets[static_cast<size_t>(idx)] = std::move(copyPreset);
        packChangedFlag.store(true, std::memory_order_relaxed);
    }
    return count;
}

void PanchathuryaAudioProcessor::updateSlotParams(int slotIndex, const SlotData& updated)
{
    if (slotIndex < 0 || slotIndex >= kNumSlots)
        return;
    const juce::SpinLock::ScopedLockType sl(dataLock);
    const int idx = activePresetIndex.load(std::memory_order_relaxed);
    if (idx >= 0 && idx < static_cast<int>(packConfig.presets.size()))
    {
        auto& target = packConfig.presets[static_cast<size_t>(idx)].slots[static_cast<size_t>(slotIndex)];
        auto existingAudio = target.audioData;
        auto existingSr = target.sampleRate;
        target = updated;
        if (!target.hasAudio())
        {
            target.audioData = existingAudio;
            target.sampleRate = existingSr;
        }
    }
}

void PanchathuryaAudioProcessor::updateSequencerPattern(const SequencerPattern& seq)
{
    const juce::SpinLock::ScopedLockType sl(dataLock);
    const int idx = activePresetIndex.load(std::memory_order_relaxed);
    if (idx >= 0 && idx < static_cast<int>(packConfig.presets.size()))
        packConfig.presets[static_cast<size_t>(idx)].seq = seq;
}

void PanchathuryaAudioProcessor::loadThalaStyle(int style)
{
    const juce::SpinLock::ScopedLockType sl(dataLock);
    const int idx = activePresetIndex.load(std::memory_order_relaxed);
    if (idx >= 0 && idx < static_cast<int>(packConfig.presets.size()))
    {
        PackManager::initDefaultThalaPattern(packConfig.presets[static_cast<size_t>(idx)].seq, style);
        packChangedFlag.store(true, std::memory_order_relaxed);
    }
}

bool PanchathuryaAudioProcessor::setCustomStageBackground(const juce::File& imageFile)
{
    if (packConfig.customerLocked || !imageFile.existsAsFile())
        return false;
    auto img = juce::ImageFileFormat::loadFrom(imageFile);
    if (!img.isValid())
        return false;

    {
        const juce::SpinLock::ScopedLockType sl(dataLock);
        packConfig.customStageImage = img;
        customBgImageFile = imageFile;
    }
    packChangedFlag.store(true, std::memory_order_relaxed);
    return true;
}

void PanchathuryaAudioProcessor::resetStageBackground()
{
    if (packConfig.customerLocked)
        return;
    {
        const juce::SpinLock::ScopedLockType sl(dataLock);
        packConfig.customStageImage = juce::Image();
        customBgImageFile = juce::File();
    }
    packChangedFlag.store(true, std::memory_order_relaxed);
}

bool PanchathuryaAudioProcessor::saveCurrentPackTo(const juce::File& dir)
{
    PackConfig copy;
    juce::File bgFileCopy;
    {
        const juce::SpinLock::ScopedLockType sl(dataLock);
        copy = packConfig;
        bgFileCopy = customBgImageFile;
    }
    if (packManager.savePackToDirectory(dir, copy))
    {
        if (bgFileCopy.existsAsFile())
            bgFileCopy.copyFileTo(dir.getChildFile("stage_bg.png"));
        return true;
    }
    return false;
}

void PanchathuryaAudioProcessor::triggerPadFromUI(int slotIndex, bool isNoteOn, float velocity)
{
    const int midiNote = PackManager::getDefaultMidiNote(slotIndex);
    const juce::SpinLock::ScopedLockType sl(uiMidiLock);
    if (isNoteOn)
        uiMidiQueue.addEvent(juce::MidiMessage::noteOn(1, midiNote, velocity), 0);
    else
        uiMidiQueue.addEvent(juce::MidiMessage::noteOff(1, midiNote), 0);
}

void PanchathuryaAudioProcessor::stopAllVoices()
{
    const juce::SpinLock::ScopedLockType sl(uiMidiLock);
    uiMidiQueue.addEvent(juce::MidiMessage::allSoundOff(1), 0);
}

void PanchathuryaAudioProcessor::setModifiersFromUI(const PerformanceModifiers& mods)
{
    const juce::SpinLock::ScopedLockType sl(modLock);
    uiModifiers = mods;
}

PerformanceModifiers PanchathuryaAudioProcessor::getModifiers() const
{
    PerformanceModifiers combined;
    {
        const juce::SpinLock::ScopedTryLockType sl(const_cast<juce::SpinLock&>(modLock));
        if (sl.isLocked())
        {
            combined = uiModifiers;
            combined.halfTime   |= midiModifiers.halfTime;
            combined.doubleTime |= midiModifiers.doubleTime;
            combined.reverse    |= midiModifiers.reverse;
            combined.pitchDrop  |= midiModifiers.pitchDrop;
            combined.octaveUp   |= midiModifiers.octaveUp;
            combined.stutter8   |= midiModifiers.stutter8;
            combined.stutter16  |= midiModifiers.stutter16;
            combined.tapeStop   |= midiModifiers.tapeStop;
            combined.pitchRise  |= midiModifiers.pitchRise;
        }
    }
    return combined;
}

double PanchathuryaAudioProcessor::getEffectiveBpm() const noexcept
{
    const int mode = static_cast<int>(apvts.getRawParameterValue("tempoMode")->load());
    if (mode == 1)
        return juce::jlimit(40.0, 240.0, static_cast<double>(apvts.getRawParameterValue("manualBpm")->load()));
    const double hb = lastHostBpm.load(std::memory_order_relaxed);
    return hb > 10.0 ? hb : (packConfig.defaultBpm > 10.0 ? packConfig.defaultBpm : 120.0);
}

bool PanchathuryaAudioProcessor::isLicenseRequired() const noexcept
{
#if defined(FALCON_LICENSE_DISABLED) && (FALCON_LICENSE_DISABLED == 0)
    return true;
#else
    return packConfig.falconRequired;
#endif
}

bool PanchathuryaAudioProcessor::refreshActivationStatus()
{
    const bool ok = !isLicenseRequired() || licenseManager.isActivated();
    cachedActivated.store(ok, std::memory_order_relaxed);
    return ok;
}

bool PanchathuryaAudioProcessor::isPluginActivated() const noexcept
{
    if (!isLicenseRequired())
        return true;
    return cachedActivated.load(std::memory_order_relaxed);
}

void PanchathuryaAudioProcessor::handleMidiMessage(const juce::MidiMessage& msg, const PresetData& preset)
{
    const int octaveShift = static_cast<int>(apvts.getRawParameterValue("octaveShift")->load()) * 12;
    const int keyRoot = static_cast<int>(apvts.getRawParameterValue("keyRoot")->load());
    const int speedIdx = static_cast<int>(apvts.getRawParameterValue("speedIndex")->load());
    const double bpm = getEffectiveBpm();
    const auto mods = getModifiers();

    if (msg.isNoteOn())
    {
        const int note = msg.getNoteNumber() - octaveShift;
        const float vel = msg.getFloatVelocity();

        for (int i = 0; i < kNumSlots; ++i)
        {
            if (preset.slots[static_cast<size_t>(i)].midiNote == note)
            {
                sampleEngine.triggerSlot(i, vel, preset.slots[static_cast<size_t>(i)],
                                         preset.slots, keyRoot, speedIdx, bpm, mods);
                return;
            }
        }

        const juce::SpinLock::ScopedLockType sl(modLock);
        if (note == 36) midiModifiers.halfTime = true;
        else if (note == 37) midiModifiers.doubleTime = true;
        else if (note == 38) midiModifiers.reverse = true;
        else if (note == 39) midiModifiers.pitchDrop = true;
        else if (note == 40) midiModifiers.octaveUp = true;
        else if (note == 41) midiModifiers.stutter8 = true;
        else if (note == 42) midiModifiers.stutter16 = true;
        else if (note == 43) midiModifiers.tapeStop = true;
        else if (note == 44) midiModifiers.pitchRise = true;
        else if (note == 89 || note == 19)
        {
            if (auto* p = apvts.getParameter("seqPlay"))
                p->setValueNotifyingHost(p->getValue() > 0.5f ? 0.0f : 1.0f);
        }
        else if (note >= 24 && note < 24 + static_cast<int>(preset.seq.lanes.size()))
        {
            const int target = preset.seq.lanes[static_cast<size_t>(note - 24)].targetSlot;
            if (target >= 0 && target < kNumSlots)
                sampleEngine.triggerSlot(target, vel, preset.slots[static_cast<size_t>(target)],
                                         preset.slots, keyRoot, speedIdx, bpm, mods);
        }
    }
    else if (msg.isController())
    {
        if (msg.getControllerNumber() == 104 && msg.getControllerValue() >= 64)
        {
            if (auto* p = apvts.getParameter("seqPlay"))
                p->setValueNotifyingHost(p->getValue() > 0.5f ? 0.0f : 1.0f);
        }
    }
    else if (msg.isNoteOff())
    {
        const int note = msg.getNoteNumber() - octaveShift;
        for (int i = 0; i < kNumSlots; ++i)
        {
            if (preset.slots[static_cast<size_t>(i)].midiNote == note)
            {
                if (preset.slots[static_cast<size_t>(i)].isLoop)
                    sampleEngine.releaseSlot(i);
                return;
            }
        }

        const juce::SpinLock::ScopedLockType sl(modLock);
        if (note == 36) midiModifiers.halfTime = false;
        else if (note == 37) midiModifiers.doubleTime = false;
        else if (note == 38) midiModifiers.reverse = false;
        else if (note == 39) midiModifiers.pitchDrop = false;
        else if (note == 40) midiModifiers.octaveUp = false;
        else if (note == 41) midiModifiers.stutter8 = false;
        else if (note == 42) midiModifiers.stutter16 = false;
        else if (note == 43) midiModifiers.tapeStop = false;
        else if (note == 44) midiModifiers.pitchRise = false;
    }
    else if (msg.isAllNotesOff() || msg.isAllSoundOff())
    {
        sampleEngine.releaseAll();
    }
}

void PanchathuryaAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();

    if (!isPluginActivated())
    {
        midiMessages.clear();
        return;
    }

    bool hostIsPlaying = false;
    double hostPpq = -1.0;

    if (auto* ph = getPlayHead())
    {
        if (auto pos = ph->getPosition())
        {
            if (auto bpm = pos->getBpm())
                lastHostBpm.store(*bpm, std::memory_order_relaxed);
            hostIsPlaying = pos->getIsPlaying();
            if (auto ppq = pos->getPpqPosition())
                hostPpq = *ppq;
        }
    }

    {
        const juce::SpinLock::ScopedTryLockType sl(uiMidiLock);
        if (sl.isLocked() && !uiMidiQueue.isEmpty())
        {
            for (const auto meta : uiMidiQueue)
                midiMessages.addEvent(meta.getMessage(), 0);
            uiMidiQueue.clear();
        }
    }

    PresetData presetSnapshot;
    {
        const juce::SpinLock::ScopedTryLockType sl(dataLock);
        if (sl.isLocked() && !packConfig.presets.empty())
        {
            const int idx = juce::jlimit(0, static_cast<int>(packConfig.presets.size()) - 1,
                                         activePresetIndex.load(std::memory_order_relaxed));
            presetSnapshot = packConfig.presets[static_cast<size_t>(idx)];
        }
    }

    const int keyRoot = static_cast<int>(apvts.getRawParameterValue("keyRoot")->load());
    const int keyScale = static_cast<int>(apvts.getRawParameterValue("keyScale")->load());
    const int speedIdx = static_cast<int>(apvts.getRawParameterValue("speedIndex")->load());
    const double bpm = getEffectiveBpm();
    const auto mods = getModifiers();

    // Built-in 16-Step Thala Sequencer
    const bool seqPlay = apvts.getRawParameterValue("seqPlay")->load() > 0.5f;
    const bool isManualTempo = apvts.getRawParameterValue("tempoMode")->load() > 0.5f;
    if (seqPlay)
    {
        static const double stepsPerBeat[3] = { 2.0, 4.0, 6.0 };
        const double spb = stepsPerBeat[juce::jlimit(0, 2, presetSnapshot.seq.rateDivision)];
        const int numSteps = juce::jlimit(2, kMaxSeqSteps, presetSnapshot.seq.stepCount);
        const double swing = juce::jlimit(0.0, 0.45, static_cast<double>(presetSnapshot.seq.swing));
        int triggeredStep = -1;

        if (!isManualTempo && hostIsPlaying && hostPpq >= 0.0)
        {
            const double stepPos = hostPpq * spb;
            const int pair = static_cast<int>(std::floor(stepPos * 0.5));
            const double frac = stepPos - static_cast<double>(pair) * 2.0;
            const int subStep = (frac < (1.0 + swing)) ? 0 : 1;
            const int s = (pair * 2 + subStep) % numSteps;
            if (s != lastHostSeqStep)
            {
                lastHostSeqStep = s;
                triggeredStep = s;
            }
        }
        else
        {
            const double baseSamplesPerStep = (60.0 / bpm / spb) * currentSampleRate;
            const double stepDur = ((seqInternalStep % 2) == 0)
                                       ? baseSamplesPerStep * (1.0 + swing)
                                       : baseSamplesPerStep * (1.0 - swing);
            seqSampleAccumulator += static_cast<double>(buffer.getNumSamples());
            if (seqSampleAccumulator >= stepDur)
            {
                seqSampleAccumulator -= stepDur;
                triggeredStep = seqInternalStep;
                seqInternalStep = (seqInternalStep + 1) % numSteps;
            }
        }

        if (triggeredStep >= 0 && triggeredStep < numSteps)
        {
            currentSeqStep.store(triggeredStep, std::memory_order_relaxed);
            bool anySolo = false;
            for (const auto& ln : presetSnapshot.seq.lanes)
                if (ln.solo) { anySolo = true; break; }

            for (const auto& lane : presetSnapshot.seq.lanes)
            {
                if (lane.muted || (anySolo && !lane.solo))
                    continue;
                const uint8_t st = lane.steps[static_cast<size_t>(triggeredStep)];
                if (st > 0 && lane.targetSlot >= 0 && lane.targetSlot < kNumSlots)
                {
                    const float vel = (st == 2) ? 1.0f : 0.62f;
                    sampleEngine.triggerSlot(lane.targetSlot, vel,
                                             presetSnapshot.slots[static_cast<size_t>(lane.targetSlot)],
                                             presetSnapshot.slots, keyRoot, speedIdx, bpm, mods);
                }
            }
        }
    }
    else
    {
        currentSeqStep.store(-1, std::memory_order_relaxed);
        lastHostSeqStep = -1;
        seqInternalStep = 0;
        seqSampleAccumulator = 0.0;
    }

    int currentSample = 0;
    const int totalSamples = buffer.getNumSamples();

    for (const auto metadata : midiMessages)
    {
        const int eventPos = juce::jlimit(currentSample, totalSamples, metadata.samplePosition);
        if (eventPos > currentSample)
        {
            sampleEngine.renderNextBlock(buffer, currentSample, eventPos - currentSample,
                                         presetSnapshot.slots, keyRoot, keyScale, speedIdx, bpm, mods);
            currentSample = eventPos;
        }
        handleMidiMessage(metadata.getMessage(), presetSnapshot);
    }

    if (currentSample < totalSamples)
    {
        sampleEngine.renderNextBlock(buffer, currentSample, totalSamples - currentSample,
                                     presetSnapshot.slots, keyRoot, keyScale, speedIdx, bpm, mods);
    }

    AdvancedFXParams fx;
    fx.lofi          = apvts.getRawParameterValue("lofi")->load();
    fx.lofiFreq      = apvts.getRawParameterValue("lofiFreq")->load();
    fx.lofiFlutter   = apvts.getRawParameterValue("lofiFlutter")->load();
    fx.lofiDrive     = apvts.getRawParameterValue("lofiDrive")->load();
    fx.transient     = apvts.getRawParameterValue("transient")->load();
    fx.transSustain  = apvts.getRawParameterValue("transSustain")->load();
    fx.transGain     = apvts.getRawParameterValue("transGain")->load();
    fx.transClip     = apvts.getRawParameterValue("transClip")->load();
    fx.width         = apvts.getRawParameterValue("width")->load();
    fx.monoBass      = apvts.getRawParameterValue("monoBass")->load();
    fx.haasMs        = apvts.getRawParameterValue("haasMs")->load();
    fx.reverb        = apvts.getRawParameterValue("reverb")->load();
    fx.revEarly      = apvts.getRawParameterValue("revEarly")->load();
    fx.revSize       = apvts.getRawParameterValue("revSize")->load();
    fx.revLpf        = apvts.getRawParameterValue("revLpf")->load();
    fx.revPreDelay   = apvts.getRawParameterValue("revPreDelay")->load();
    fx.revHpf        = apvts.getRawParameterValue("revHpf")->load();
    fx.drive         = apvts.getRawParameterValue("drive")->load();
    fx.delayMix      = apvts.getRawParameterValue("delayMix")->load();
    fx.delayFeedback = apvts.getRawParameterValue("delayFeedback")->load();
    fx.delayDivision = static_cast<int>(apvts.getRawParameterValue("delayDiv")->load());
    fx.compAmount    = apvts.getRawParameterValue("compAmount")->load();
    fx.eqLowDb       = apvts.getRawParameterValue("eqLow")->load();
    fx.eqMidDb       = apvts.getRawParameterValue("eqMid")->load();
    fx.eqHighDb      = apvts.getRawParameterValue("eqHigh")->load();
    fx.hostBpm       = bpm;

    masterDSP.process(buffer, fx);

    const float outGainDb = apvts.getRawParameterValue("outputGain")->load();
    if (outGainDb <= -59.5f)
        buffer.clear();
    else
        buffer.applyGain(juce::Decibels::decibelsToGain(outGainDb));
}

int PanchathuryaAudioProcessor::getNumPrograms()
{
    const juce::SpinLock::ScopedLockType sl(dataLock);
    return juce::jmax(1, static_cast<int>(packConfig.presets.size()));
}

int PanchathuryaAudioProcessor::getCurrentProgram()
{
    return activePresetIndex.load(std::memory_order_relaxed);
}

void PanchathuryaAudioProcessor::setCurrentProgram(int index)
{
    selectPreset(index);
}

const juce::String PanchathuryaAudioProcessor::getProgramName(int index)
{
    const juce::SpinLock::ScopedLockType sl(dataLock);
    if (index >= 0 && index < static_cast<int>(packConfig.presets.size()))
        return packConfig.presets[static_cast<size_t>(index)].name;
    return "Default";
}

void PanchathuryaAudioProcessor::changeProgramName(int index, const juce::String& newName)
{
    const juce::SpinLock::ScopedLockType sl(dataLock);
    if (index >= 0 && index < static_cast<int>(packConfig.presets.size()))
        packConfig.presets[static_cast<size_t>(index)].name = newName;
}

void PanchathuryaAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty("activePreset", activePresetIndex.load(std::memory_order_relaxed), nullptr);
    if (!packConfig.customerLocked && packConfig.packDirectory.isDirectory())
        state.setProperty("externalPackDir", packConfig.packDirectory.getFullPathName(), nullptr);
    if (!packConfig.customerLocked && customBgImageFile.existsAsFile())
        state.setProperty("customBgImage", customBgImageFile.getFullPathName(), nullptr);

    // Persist active preset's Thala Sequencer edits across DAW save/reload
    const auto activeSnap = getActivePresetSnapshot();
    auto* seqObj = new juce::DynamicObject();
    seqObj->setProperty("rateDivision", activeSnap.seq.rateDivision);
    seqObj->setProperty("swing", activeSnap.seq.swing);
    seqObj->setProperty("stepCount", activeSnap.seq.stepCount);
    seqObj->setProperty("timeSignature", activeSnap.seq.timeSignature);
    juce::Array<juce::var> lanesArr;
    for (const auto& ln : activeSnap.seq.lanes)
    {
        auto* lObj = new juce::DynamicObject();
        lObj->setProperty("targetSlot", ln.targetSlot);
        lObj->setProperty("muted", ln.muted);
        lObj->setProperty("solo", ln.solo);
        juce::Array<juce::var> stArr;
        for (int st = 0; st < juce::jlimit(2, kMaxSeqSteps, activeSnap.seq.stepCount); ++st)
            stArr.add(static_cast<int>(ln.steps[static_cast<size_t>(st)]));
        lObj->setProperty("steps", stArr);
        lanesArr.add(juce::var(lObj));
    }
    seqObj->setProperty("lanes", lanesArr);
    state.setProperty("activeSeqJson", juce::JSON::toString(juce::var(seqObj), true), nullptr);

    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void PanchathuryaAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));
    if (xmlState != nullptr && xmlState->hasTagName(apvts.state.getType()))
    {
        auto tree = juce::ValueTree::fromXml(*xmlState);
        if (!packConfig.customerLocked && tree.hasProperty("externalPackDir"))
        {
            juce::File extDir(tree.getProperty("externalPackDir").toString());
            if (extDir.isDirectory())
                loadExternalPack(extDir);
        }
        if (!packConfig.customerLocked && tree.hasProperty("customBgImage"))
        {
            juce::File bgFile(tree.getProperty("customBgImage").toString());
            if (bgFile.existsAsFile())
                setCustomStageBackground(bgFile);
        }
        if (tree.hasProperty("activePreset"))
            selectPreset(static_cast<int>(tree.getProperty("activePreset")));
        apvts.replaceState(tree);

        if (tree.hasProperty("activeSeqJson"))
        {
            auto seqVar = juce::JSON::parse(tree.getProperty("activeSeqJson").toString());
            if (seqVar.isObject())
            {
                SequencerPattern seq = getActivePresetSnapshot().seq;
                seq.rateDivision = static_cast<int>(seqVar.getProperty("rateDivision", seq.rateDivision));
                seq.swing = static_cast<float>(seqVar.getProperty("swing", seq.swing));
                seq.stepCount = juce::jlimit(2, kMaxSeqSteps, static_cast<int>(seqVar.getProperty("stepCount", seq.stepCount)));
                seq.timeSignature = seqVar.getProperty("timeSignature", seq.timeSignature).toString();
                if (auto* lanes = seqVar.getProperty("lanes", juce::var()).getArray())
                {
                    seq.lanes.clear();
                    for (int l = 0; l < juce::jmin(kMaxSeqLanes, lanes->size()); ++l)
                    {
                        auto lv = (*lanes)[l];
                        if (!lv.isObject()) continue;
                        StepLane ln;
                        ln.targetSlot = juce::jlimit(0, kNumSlots - 1, static_cast<int>(lv.getProperty("targetSlot", 24 + (l % 12))));
                        ln.muted = static_cast<bool>(lv.getProperty("muted", false));
                        ln.solo = static_cast<bool>(lv.getProperty("solo", false));
                        if (auto* stArr = lv.getProperty("steps", juce::var()).getArray())
                        {
                            for (int s = 0; s < juce::jmin(kMaxSeqSteps, stArr->size()); ++s)
                                ln.steps[static_cast<size_t>(s)] = static_cast<uint8_t>(static_cast<int>((*stArr)[s]));
                        }
                        seq.lanes.push_back(std::move(ln));
                    }
                    if (seq.lanes.empty())
                        seq.lanes.resize(4);
                }
                updateSequencerPattern(seq);
            }
        }
        packChangedFlag.store(true, std::memory_order_relaxed);
    }
}

juce::AudioProcessorEditor* PanchathuryaAudioProcessor::createEditor()
{
    return new PanchathuryaAudioProcessorEditor(*this);
}

} // namespace panchathurya

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new panchathurya::PanchathuryaAudioProcessor();
}
