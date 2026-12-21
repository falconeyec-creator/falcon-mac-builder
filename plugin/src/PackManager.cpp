#include "PackManager.h"
#include <cmath>

namespace panchathurya
{

PackManager::PackManager()
{
    formatManager.registerBasicFormats();
}

juce::File PackManager::findBundledPackDirectory()
{
    auto exe = juce::File::getSpecialLocation(juce::File::currentExecutableFile);
    auto contentsDir = exe.getParentDirectory().getParentDirectory();
    auto bundlePack = contentsDir.getChildFile("Resources").getChildFile("Pack");
    if (bundlePack.getChildFile("pack.json").existsAsFile())
        return bundlePack;

    auto adjPack = exe.getParentDirectory().getChildFile("Pack");
    if (adjPack.getChildFile("pack.json").existsAsFile())
        return adjPack;

    auto adjResPack = exe.getParentDirectory().getChildFile("Resources").getChildFile("Pack");
    if (adjResPack.getChildFile("pack.json").existsAsFile())
        return adjResPack;

    auto userPack = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
                        .getChildFile("Panchathurya3")
                        .getChildFile("DefaultPack");
    if (userPack.getChildFile("pack.json").existsAsFile())
        return userPack;

    return {};
}

juce::String PackManager::getDefaultSlotName(int slotIndex)
{
    static const char* names[kNumSlots] = {
        // C2..B2: Phrases / Melodic Loops (12)
        "Horanawa Alap", "Flute Phrase 1", "Veena Motif", "Sitar Drone",
        "Kandyan Chant", "Low Folk Pad", "Flute Phrase 2", "Temple Bell Loop",
        "Esraj Melody", "Bansuri Call", "Santoor Shimmer", "Conch Drone",
        // C3..B3: Panchathurya Percussion Loops (12)
        "Geta Bera Loop", "Yak Bera Pulse", "Dawula Groove", "Thammattama Roll",
        "Udakkiya Sync", "Rabana Ensemble", "Thalampata 4/4", "Full Pancha Kit",
        "Magul Bera 4/4", "Devol Rhythm", "Lowland Groove", "Perahera Cadence",
        // C4..B4: One-Shots & Articulations (12)
        "Geta Bera Thon", "Geta Bera Jhi", "Dawula Hit", "Thammattama Rim",
        "Udakkiya Slap", "Thalampata Ting", "Hakgediya Conch", "Yak Bera Flam",
        "Bera Bass Boom", "Hand Clap Accent", "Temple Gong", "Stick Click"
    };
    return names[juce::jlimit(0, kNumSlots - 1, slotIndex)];
}

int PackManager::getDefaultMidiNote(int slotIndex)
{
    return 48 + juce::jlimit(0, kNumSlots - 1, slotIndex);
}

void PackManager::initDefaultThalaPattern(SequencerPattern& seq, int style)
{
    seq.rateDivision = 1; // 1/16
    seq.swing = 0.08f;
    seq.lanes.assign(4, StepLane{});

    if (style == 0)
    {
        // Geta Bera Magul Bera 4/4
        seq.timeSignature = "4/4";
        seq.stepCount = 16;
        seq.lanes[0] = { 24, false, false, { 2,0,0,0, 1,0,1,0, 2,0,0,1, 1,0,2,0 } };
        seq.lanes[1] = { 25, false, false, { 0,0,1,0, 0,1,0,0, 0,0,1,0, 0,1,0,1 } };
        seq.lanes[2] = { 27, false, false, { 0,1,0,1, 0,0,1,0, 0,1,0,0, 1,0,0,1 } };
        seq.lanes[3] = { 29, false, false, { 2,0,0,0, 2,0,0,0, 2,0,0,0, 2,0,0,0 } };
    }
    else if (style == 1)
    {
        // Yak Bera 6/8 Ritual Pulse
        seq.timeSignature = "6/8";
        seq.stepCount = 12;
        seq.lanes[0] = { 31, false, false, { 2,0,0,1,0,0, 2,0,1,0,0,0 } };
        seq.lanes[1] = { 26, false, false, { 0,1,0,0,1,0, 0,1,0,1,0,0 } };
        seq.lanes[2] = { 28, false, false, { 0,0,1,0,0,1, 0,0,1,0,1,0 } };
        seq.lanes[3] = { 29, false, false, { 2,0,0,1,0,0, 2,0,0,1,0,0 } };
    }
    else
    {
        // Thammattama Perahera March
        seq.timeSignature = "4/4";
        seq.stepCount = 16;
        seq.lanes[0] = { 27, false, false, { 2,0,1,0, 2,0,1,1, 2,0,1,0, 2,1,2,0 } };
        seq.lanes[1] = { 26, false, false, { 2,0,0,0, 2,0,0,0, 2,0,0,0, 2,0,1,0 } };
        seq.lanes[2] = { 29, false, false, { 1,0,1,0, 1,0,1,0, 1,0,1,0, 1,0,1,0 } };
        seq.lanes[3] = { 30, false, false, { 2,0,0,0, 0,0,0,0, 0,0,0,0, 0,0,0,0 } };
    }
}

void PackManager::detectMetadataFromFilename(const juce::String& fileName, SlotData& slot)
{
    const auto low = fileName.toLowerCase();

    // Detect BPM (e.g., _120, 110bpm, -95-)
    for (int bpm = 60; bpm <= 200; ++bpm)
    {
        const juce::String s(bpm);
        if (low.contains(s + "bpm") || low.contains("_" + s) || low.contains("-" + s) || low.contains(" " + s))
        {
            slot.originalBpm = static_cast<double>(bpm);
            break;
        }
    }

    // Detect Loop vs Fills vs Oneshot
    if (low.contains("fill") || low.contains("roll") || low.contains("chalan") || low.contains("tihai"))
        slot.variation = "Fills";
    else if (low.contains("loop") || low.contains("groove") || low.contains("phrase") || low.contains("alap") || low.contains("thala"))
    {
        slot.isLoop = true;
        slot.variation = "Loops";
    }
    else if (low.contains("hit") || low.contains("oneshot") || low.contains("shot") || low.contains("rim")
             || low.contains("slap") || low.contains("thon") || low.contains("flam"))
    {
        slot.isLoop = false;
        slot.variation = "Oneshot";
    }
    else
    {
        slot.variation = slot.isLoop ? "Loops" : "Oneshot";
    }

    // Detect Instrument Name
    if (low.contains("geta")) slot.instrument = "Geta Bera";
    else if (low.contains("yak")) slot.instrument = "Yak Bera";
    else if (low.contains("dawul")) slot.instrument = "Dawula";
    else if (low.contains("thammatt")) slot.instrument = "Thammattama";
    else if (low.contains("udakki")) slot.instrument = "Udakkiya";
    else if (low.contains("rabana")) slot.instrument = "Rabana";
    else if (low.contains("thalampata")) slot.instrument = "Thalampata";
    else if (low.contains("horanawa")) slot.instrument = "Horanawa";
    else if (low.contains("flute")) slot.instrument = "Bansuri Flute";
    else if (low.contains("sitar")) slot.instrument = "Sitar";
    else if (low.contains("veena")) slot.instrument = "Veena";
    else if (low.contains("hakgediya")) slot.instrument = "Hakgediya";

    // Detect musical root key from filename tokens (e.g., _C, _Dm, _F#m, (Eb), _A_Minor)
    struct KeyToken { const char* tok; int pc; };
    static const KeyToken keyTokens[] = {
        { "c#", 1 }, { "db", 1 }, { "d#", 3 }, { "eb", 3 }, { "f#", 6 }, { "gb", 6 },
        { "g#", 8 }, { "ab", 8 }, { "a#", 10 }, { "bb", 10 },
        { "c", 0 }, { "d", 2 }, { "e", 4 }, { "f", 5 }, { "g", 7 }, { "a", 9 }, { "b", 11 }
    };
    const auto tokens = juce::StringArray::fromTokens(low, " _-()[].,", "");
    for (int ti = tokens.size() - 1; ti >= 0; --ti)
    {
        auto t = tokens[ti];
        if (t.endsWith("maj") && t.length() > 3) t = t.dropLastCharacters(3);
        else if (t.endsWith("min") && t.length() > 3) t = t.dropLastCharacters(3);
        else if (t.endsWith("m") && t.length() >= 2 && t.length() <= 3) t = t.dropLastCharacters(1);
        for (const auto& kt : keyTokens)
        {
            if (t == kt.tok)
            {
                slot.rootMidiNote = 60 + kt.pc;
                ti = -1;
                break;
            }
        }
    }

    // Keep auto-tuning enabled by default so Stage KEY transposition always tunes added WAVs
    slot.isPitched = true;
}

int PackManager::detectRootMidiFromAudio(const juce::AudioBuffer<float>& buffer, double sampleRate)
{
    if (buffer.getNumSamples() < 512 || sampleRate < 8000.0)
        return -1;

    const int nTotal = buffer.getNumSamples();
    const int winSize = juce::jmin(4096, nTotal);
    // Find loudest 4096-sample window in the first 3 seconds
    const int scanLimit = juce::jmin(nTotal - winSize, static_cast<int>(sampleRate * 3.0));
    int bestStart = 0;
    double bestEnergy = 0.0;
    const float* ch0 = buffer.getReadPointer(0);
    for (int s = 0; s <= scanLimit; s += winSize / 2)
    {
        double e = 0.0;
        for (int i = 0; i < winSize; i += 4)
        {
            const double v = ch0[s + i];
            e += v * v;
        }
        if (e > bestEnergy)
        {
            bestEnergy = e;
            bestStart = s;
        }
    }
    if (bestEnergy < 1e-6)
        return -1;

    const int minLag = juce::jmax(16, static_cast<int>(sampleRate / 900.0));
    const int maxLag = juce::jmin(winSize / 2 - 1, static_cast<int>(sampleRate / 55.0));
    if (maxLag <= minLag)
        return -1;

    int bestLag = -1;
    double bestCorr = 0.0;
    for (int lag = minLag; lag <= maxLag; ++lag)
    {
        double num = 0.0, denA = 0.0, denB = 0.0;
        const int limit = winSize - lag;
        for (int i = 0; i < limit; i += 2)
        {
            const double a = ch0[bestStart + i];
            const double b = ch0[bestStart + i + lag];
            num += a * b;
            denA += a * a;
            denB += b * b;
        }
        const double denom = std::sqrt(denA * denB);
        const double r = denom > 1e-12 ? (num / denom) : 0.0;
        if (r > bestCorr)
        {
            bestCorr = r;
            bestLag = lag;
        }
    }

    if (bestCorr < 0.68 || bestLag <= 0)
        return -1;

    const double freq = sampleRate / static_cast<double>(bestLag);
    const int midi = juce::roundToInt(69.0 + 12.0 * std::log2(freq / 440.0));
    return juce::jlimit(36, 84, midi);
}

std::shared_ptr<juce::AudioBuffer<float>> PackManager::generateFallbackSample(int slotIndex, double sampleRate)
{
    const bool isLoop = slotIndex < 24;
    const double durationSec = isLoop ? 2.0 : 0.65;
    const int numSamples = static_cast<int>(sampleRate * durationSec);
    auto buf = std::make_shared<juce::AudioBuffer<float>>(2, numSamples);
    buf->clear();

    auto* L = buf->getWritePointer(0);
    auto* R = buf->getWritePointer(1);
    const float twoPi = juce::MathConstants<float>::twoPi;

    if (slotIndex < 12)
    {
        static const double freqs[12] = { 220.0, 233.08, 246.94, 261.63, 277.18, 293.66, 311.13, 329.63, 349.23, 369.99, 392.0, 440.0 };
        const double f0 = freqs[slotIndex];
        for (int i = 0; i < numSamples; ++i)
        {
            const double t = static_cast<double>(i) / sampleRate;
            const double env = std::sin(juce::MathConstants<double>::pi * t / durationSec);
            const double vibrato = 1.0 + 0.008 * std::sin(twoPi * 5.5 * t);
            const double wave = 0.55 * std::sin(twoPi * f0 * vibrato * t)
                              + 0.25 * std::sin(twoPi * f0 * 2.0 * vibrato * t)
                              + 0.12 * std::sin(twoPi * f0 * 3.0 * t);
            const float sample = static_cast<float>(wave * env * 0.42);
            L[i] = sample * (0.95f - 0.1f * (slotIndex % 2));
            R[i] = sample * (0.85f + 0.1f * (slotIndex % 2));
        }
    }
    else if (slotIndex < 24)
    {
        const int idx = slotIndex - 12;
        const int beats = 4 + (idx % 4) * 2;
        const double stepDur = durationSec / static_cast<double>(beats);

        for (int b = 0; b < beats; ++b)
        {
            const int startSample = static_cast<int>(b * stepDur * sampleRate);
            const double baseFreq = (b % 2 == 0) ? (95.0 + idx * 8.0) : (165.0 + idx * 14.0);
            const int hitLen = static_cast<int>(0.22 * sampleRate);
            for (int j = 0; j < hitLen && (startSample + j) < numSamples; ++j)
            {
                const double t = static_cast<double>(j) / sampleRate;
                const double pitchEnv = baseFreq * (1.0 + 1.4 * std::exp(-t * 38.0));
                const double amp = std::exp(-t * (b % 2 == 0 ? 11.0 : 18.0));
                const double body = std::sin(twoPi * pitchEnv * t);
                const double slap = (static_cast<double>(std::rand()) / RAND_MAX * 2.0 - 1.0) * std::exp(-t * 45.0) * 0.28;
                const float s = static_cast<float>((body * 0.65 + slap) * amp * 0.72);
                const float pan = (b % 2 == 0) ? -0.15f : 0.18f;
                L[startSample + j] += s * (1.0f - std::max(0.0f, pan));
                R[startSample + j] += s * (1.0f + std::min(0.0f, pan));
            }
        }
    }
    else
    {
        const int idx = slotIndex - 24;
        const bool metallic = (idx == 5 || idx == 6);
        const double f0 = metallic ? (1150.0 + idx * 140.0) : (110.0 + idx * 24.0);
        for (int i = 0; i < numSamples; ++i)
        {
            const double t = static_cast<double>(i) / sampleRate;
            const double decay = metallic ? 6.5 : 13.0;
            const double amp = std::exp(-t * decay);
            double sig = 0.0;
            if (metallic)
            {
                sig = 0.5 * std::sin(twoPi * f0 * t)
                    + 0.35 * std::sin(twoPi * f0 * 1.47 * t)
                    + 0.25 * std::sin(twoPi * f0 * 2.09 * t);
            }
            else
            {
                const double pEnv = f0 * (1.0 + 1.8 * std::exp(-t * 45.0));
                const double noise = (static_cast<double>(std::rand()) / RAND_MAX * 2.0 - 1.0) * std::exp(-t * 50.0) * 0.3;
                sig = 0.75 * std::sin(twoPi * pEnv * t) + noise;
            }
            const float s = static_cast<float>(sig * amp * 0.75);
            L[i] = s;
            R[i] = s;
        }
    }

    return buf;
}

PackConfig PackManager::loadDefaultOrBundledPack()
{
    PackConfig config;
    auto bundled = findBundledPackDirectory();
    if (bundled.isDirectory() && loadPackFromDirectory(bundled, config))
        return config;

    PresetData demo;
    demo.id = "panchathurya_demo";
    demo.name = "PT - Temple Ensemble (120 A)";
    demo.instrument = "Temple Ensemble";
    demo.variation = "Loops";
    demo.category = "Song Starter Series";
    demo.favorite = true;
    demo.keyRoot = 9;
    demo.keyScale = 0;
    demo.speedIndex = 1;
    initDefaultThalaPattern(demo.seq, 0);

    for (int i = 0; i < kNumSlots; ++i)
    {
        auto& s = demo.slots[static_cast<size_t>(i)];
        s.slotIndex = i;
        s.name = getDefaultSlotName(i);
        s.instrument = demo.instrument;
        s.variation = (i < 24) ? "Loops" : "Oneshot";
        s.midiNote = getDefaultMidiNote(i);
        s.rootMidiNote = 69;
        s.originalBpm = 120.0;
        s.isLoop = (i < 24);
        s.isPitched = true;
        s.audioData = generateFallbackSample(i, 44100.0);
        s.sampleRate = 44100.0;
        s.isBuiltInFallback = true;
    }

    PresetData demoFills = demo;
    demoFills.id = "panchathurya_getabera_fills";
    demoFills.name = "Geta Bera - Magul Fills (110 Dm)";
    demoFills.instrument = "Geta Bera";
    demoFills.variation = "Fills";
    demoFills.category = "Panchathurya Classics";
    demoFills.favorite = false;
    demoFills.keyRoot = 2;
    for (auto& s : demoFills.slots)
    {
        s.instrument = "Geta Bera";
        s.variation = "Fills";
    }

    PresetData demoShots = demo;
    demoShots.id = "panchathurya_getabera_oneshot";
    demoShots.name = "Geta Bera - Temple Oneshot Kit";
    demoShots.instrument = "Geta Bera";
    demoShots.variation = "Oneshot";
    demoShots.category = "Temple & Perahera";
    demoShots.favorite = false;
    demoShots.keyRoot = 0;
    demoShots.keyScale = 1;
    for (auto& s : demoShots.slots)
    {
        s.instrument = "Geta Bera";
        s.variation = "Oneshot";
        s.isLoop = false;
    }

    config.presets.push_back(std::move(demo));
    config.presets.push_back(std::move(demoFills));
    config.presets.push_back(std::move(demoShots));
    return config;
}

bool PackManager::loadWavIntoSlot(const juce::File& wavFile, SlotData& slot, const juce::File& packRoot, bool detectMetadata)
{
    if (!wavFile.existsAsFile())
        return false;

    std::unique_ptr<juce::AudioFormatReader> reader(formatManager.createReaderFor(wavFile));
    if (reader == nullptr || reader->lengthInSamples <= 0)
        return false;

    const int channels = juce::jlimit(1, 2, static_cast<int>(reader->numChannels));
    const int totalSamples = static_cast<int>(juce::jmin<juce::int64>(reader->lengthInSamples, 48000LL * 180LL));

    auto tempBuf = std::make_shared<juce::AudioBuffer<float>>(2, totalSamples);
    tempBuf->clear();

    if (channels == 1)
    {
        reader->read(tempBuf.get(), 0, totalSamples, 0, true, false);
        tempBuf->copyFrom(1, 0, *tempBuf, 0, 0, totalSamples);
    }
    else
    {
        reader->read(tempBuf.get(), 0, totalSamples, 0, true, true);
    }

    slot.audioData = tempBuf;
    slot.sampleRate = reader->sampleRate > 0.0 ? reader->sampleRate : 44100.0;
    slot.isBuiltInFallback = false;

    if (detectMetadata)
    {
        slot.name = wavFile.getFileNameWithoutExtension();
        slot.rootMidiNote = -1;
        detectMetadataFromFilename(slot.name, slot);
        if (slot.rootMidiNote < 0)
        {
            const int detected = detectRootMidiFromAudio(*tempBuf, slot.sampleRate);
            slot.rootMidiNote = (detected >= 0) ? detected : 60;
        }
    }

    if (packRoot.isDirectory() && wavFile.isAChildOf(packRoot))
        slot.relativeWavPath = wavFile.getRelativePathFrom(packRoot).replaceCharacter('\\', '/');
    else
        slot.relativeWavPath = wavFile.getFullPathName();

    return true;
}

int PackManager::importWavFolderIntoPreset(const juce::File& folder, PresetData& preset, const juce::File& packRoot)
{
    if (!folder.isDirectory())
        return 0;

    juce::Array<juce::File> files;
    folder.findChildFiles(files, juce::File::findFiles, true, "*.wav;*.aif;*.aiff;*.flac");
    files.sort();

    int loaded = 0;
    int c2Idx = 0, c3Idx = 12, c4Idx = 24;

    for (const auto& f : files)
    {
        if (loaded >= kNumSlots) break;
        const auto low = f.getFileNameWithoutExtension().toLowerCase();
        int targetSlot = -1;

        if ((low.contains("horanawa") || low.contains("flute") || low.contains("sitar")
             || low.contains("veena") || low.contains("phrase") || low.contains("melod")) && c2Idx < 12)
            targetSlot = c2Idx++;
        else if ((low.contains("hit") || low.contains("shot") || low.contains("rim")
                  || low.contains("thon") || low.contains("slap") || low.contains("thalampata")) && c4Idx < kNumSlots)
            targetSlot = c4Idx++;
        else if (c3Idx < 24)
            targetSlot = c3Idx++;
        else if (c4Idx < kNumSlots)
            targetSlot = c4Idx++;
        else if (c2Idx < 12)
            targetSlot = c2Idx++;

        if (targetSlot >= 0 && loadWavIntoSlot(f, preset.slots[static_cast<size_t>(targetSlot)], packRoot))
            ++loaded;
    }
    return loaded;
}

bool PackManager::loadPackFromDirectory(const juce::File& dir, PackConfig& outConfig)
{
    auto manifestFile = dir.getChildFile("pack.json");
    if (!manifestFile.existsAsFile())
        return false;

    auto parsed = juce::JSON::parse(manifestFile);
    if (!parsed.isObject())
        return false;

    PackConfig cfg;
    cfg.packDirectory = dir;
    cfg.pluginTitle = parsed.getProperty("pluginTitle", "PANCHATHURYA v3").toString();
    cfg.packTitle = parsed.getProperty("packTitle", "PANCHATHURYA PACK").toString();
    cfg.seqTitle = parsed.getProperty("seqTitle", "SRI LANKAN THALA ENGINE").toString();
    cfg.author = parsed.getProperty("author", "Panchathurya Audio").toString();
    cfg.version = parsed.getProperty("version", "3.0.0").toString();
    cfg.aboutNote = parsed.getProperty("aboutNote", "").toString();
    cfg.awardTitle = parsed.getProperty("awardTitle", cfg.awardTitle).toString();
    cfg.awardDescription = parsed.getProperty("awardDescription", cfg.awardDescription).toString();
    auto awardRel = parsed.getProperty("awardImage", "award_img.png").toString();
    auto awardFile = dir.getChildFile(awardRel);
    if (awardFile.existsAsFile())
        cfg.customAwardImage = juce::ImageFileFormat::loadFrom(awardFile);
    if (auto* credArr = parsed.getProperty("credits", juce::var()).getArray())
    {
        for (const auto& cVar : *credArr)
        {
            if (!cVar.isObject()) continue;
            CreditEntry ce;
            ce.name = cVar.getProperty("name", "").toString();
            ce.role = cVar.getProperty("role", "").toString();
            if (ce.name.isNotEmpty() || ce.role.isNotEmpty())
                cfg.credits.push_back(std::move(ce));
        }
    }
    cfg.customerLocked = static_cast<bool>(parsed.getProperty("customerLocked", false));
    cfg.falconRequired = static_cast<bool>(parsed.getProperty("falconRequired", false));
    cfg.falconProductId = parsed.getProperty("falconProductId", "panchathurya3").toString();
    cfg.falconLicenseUrl = parsed.getProperty("falconLicenseUrl", "https://script.google.com/macros/s/AKfycbxQXBj8iwMEoewXqusCYd9A5aXeILVw8bwIX_tZQg1SvxszZaiwD6ZjSFFCYFk_5nBEEg/exec").toString();
    cfg.savedThalaPatterns = parsed.getProperty("savedThalaPatterns", juce::var());
    cfg.defaultBpm = static_cast<double>(parsed.getProperty("defaultBpm", 120.0));

    auto bgRel = parsed.getProperty("stageBackground", "stage_bg.png").toString();
    auto bgFile = dir.getChildFile(bgRel);
    if (bgFile.existsAsFile())
        cfg.customStageImage = juce::ImageFileFormat::loadFrom(bgFile);

    auto* presetsVar = parsed.getProperty("presets", juce::var()).getArray();
    if (presetsVar != nullptr)
    {
        for (const auto& pVar : *presetsVar)
        {
            if (!pVar.isObject()) continue;
            PresetData preset;
            preset.id = pVar.getProperty("id", "preset").toString();
            preset.name = pVar.getProperty("name", "Untitled Preset").toString();
            preset.instrument = pVar.getProperty("instrument", "Temple Ensemble").toString();
            preset.variation = pVar.getProperty("variation", "Loops").toString();
            preset.category = pVar.getProperty("category", "Panchathurya Classics").toString();
            preset.favorite = static_cast<bool>(pVar.getProperty("favorite", false));
            preset.keyRoot = static_cast<int>(pVar.getProperty("keyRoot", -1));
            preset.keyScale = static_cast<int>(pVar.getProperty("keyScale", 0));
            preset.speedIndex = static_cast<int>(pVar.getProperty("speedIndex", 1));
            preset.lofi = static_cast<float>(pVar.getProperty("lofi", 0.08));
            preset.transient = static_cast<float>(pVar.getProperty("transient", 0.35));
            preset.width = static_cast<float>(pVar.getProperty("width", 0.55));
            preset.reverb = static_cast<float>(pVar.getProperty("reverb", 0.38));
            initDefaultThalaPattern(preset.seq, 0);

            auto seqVar = pVar.getProperty("sequencer", juce::var());
            if (seqVar.isObject())
            {
                preset.seq.enabled = static_cast<bool>(seqVar.getProperty("enabled", false));
                preset.seq.rateDivision = static_cast<int>(seqVar.getProperty("rateDivision", 1));
                preset.seq.swing = static_cast<float>(seqVar.getProperty("swing", 0.08));
                preset.seq.stepCount = juce::jlimit(2, kMaxSeqSteps, static_cast<int>(seqVar.getProperty("stepCount", 16)));
                preset.seq.timeSignature = seqVar.getProperty("timeSignature", "4/4").toString();
                if (auto* lanesArr = seqVar.getProperty("lanes", juce::var()).getArray())
                {
                    preset.seq.lanes.clear();
                    for (int l = 0; l < juce::jmin(kMaxSeqLanes, lanesArr->size()); ++l)
                    {
                        auto lv = (*lanesArr)[l];
                        if (!lv.isObject()) continue;
                        StepLane ln;
                        ln.targetSlot = juce::jlimit(0, kNumSlots - 1, static_cast<int>(lv.getProperty("targetSlot", 24 + (l % 12))));
                        ln.muted = static_cast<bool>(lv.getProperty("muted", false));
                        ln.solo = static_cast<bool>(lv.getProperty("solo", false));
                        if (auto* stepsArr = lv.getProperty("steps", juce::var()).getArray())
                        {
                            for (int st = 0; st < juce::jmin(kMaxSeqSteps, stepsArr->size()); ++st)
                                ln.steps[static_cast<size_t>(st)] = static_cast<uint8_t>(static_cast<int>((*stepsArr)[st]));
                        }
                        preset.seq.lanes.push_back(std::move(ln));
                    }
                    if (preset.seq.lanes.empty())
                        preset.seq.lanes.resize(4);
                }
            }

            for (int i = 0; i < kNumSlots; ++i)
            {
                auto& s = preset.slots[static_cast<size_t>(i)];
                s.slotIndex = i;
                s.name = getDefaultSlotName(i);
                s.midiNote = getDefaultMidiNote(i);
                s.isLoop = (i < 24);
                s.isPitched = true;
            }

            bool presetHasRealWav = false;
            if (auto* slotsArr = pVar.getProperty("slots", juce::var()).getArray())
            {
                for (const auto& sVar : *slotsArr)
                    if (sVar.isObject() && sVar.getProperty("wavPath", "").toString().isNotEmpty())
                        { presetHasRealWav = true; break; }

                for (const auto& sVar : *slotsArr)
                {
                    if (!sVar.isObject()) continue;
                    const int idx = static_cast<int>(sVar.getProperty("slotIndex", -1));
                    if (idx < 0 || idx >= kNumSlots) continue;

                    auto& s = preset.slots[static_cast<size_t>(idx)];
                    s.name = sVar.getProperty("name", getDefaultSlotName(idx)).toString();
                    s.instrument = sVar.getProperty("instrument", preset.instrument).toString();
                    s.variation = sVar.getProperty("variation", (idx < 24) ? "Loops" : "Oneshot").toString();
                    s.relativeWavPath = sVar.getProperty("wavPath", "").toString();
                    s.midiNote = static_cast<int>(sVar.getProperty("midiNote", getDefaultMidiNote(idx)));
                    s.rootMidiNote = static_cast<int>(sVar.getProperty("rootMidiNote", 60));
                    s.originalBpm = static_cast<double>(sVar.getProperty("originalBpm", 120.0));
                    s.isLoop = static_cast<bool>(sVar.getProperty("isLoop", idx < 24));
                    s.isPitched = static_cast<bool>(sVar.getProperty("isPitched", true));
                    s.reverse = static_cast<bool>(sVar.getProperty("reverse", false));
                    s.gainDb = static_cast<float>(sVar.getProperty("gainDb", 0.0));
                    s.pan = static_cast<float>(sVar.getProperty("pan", 0.0));
                    s.tuneSemitones = static_cast<float>(sVar.getProperty("tuneSemitones", 0.0));
                    s.slotSpeed = juce::jlimit(0.25f, 4.0f, static_cast<float>(sVar.getProperty("slotSpeed", 1.0)));
                    s.startNorm = static_cast<float>(sVar.getProperty("startNorm", 0.0));
                    s.endNorm = static_cast<float>(sVar.getProperty("endNorm", 1.0));
                    s.attackMs = static_cast<float>(sVar.getProperty("attackMs", 2.0));
                    s.releaseMs = static_cast<float>(sVar.getProperty("releaseMs", 140.0));
                    s.loCutHz = juce::jlimit(20.0f, 2000.0f, static_cast<float>(sVar.getProperty("loCutHz", 20.0)));
                    s.cutoffHz = static_cast<float>(sVar.getProperty("cutoffHz", 20000.0));
                    s.resonance = static_cast<float>(sVar.getProperty("resonance", 0.7));
                    s.filterMode = static_cast<int>(sVar.getProperty("filterMode", 0));
                    s.chokeGroup = static_cast<int>(sVar.getProperty("chokeGroup", 0));

                    if (s.relativeWavPath.isNotEmpty())
                    {
                        juce::File wav = juce::File::isAbsolutePath(s.relativeWavPath)
                                             ? juce::File(s.relativeWavPath)
                                             : dir.getChildFile(s.relativeWavPath);
                        if (!loadWavIntoSlot(wav, s, dir, false) && !presetHasRealWav)
                        {
                            s.audioData = generateFallbackSample(idx, 44100.0);
                            s.isBuiltInFallback = true;
                        }
                    }
                    else if (!presetHasRealWav)
                    {
                        s.audioData = generateFallbackSample(idx, 44100.0);
                        s.isBuiltInFallback = true;
                    }
                }
            }

            cfg.presets.push_back(std::move(preset));
        }
    }

    if (cfg.presets.empty())
        return false;

    outConfig = std::move(cfg);
    return true;
}

bool PackManager::savePackToDirectory(const juce::File& dir, const PackConfig& config)
{
    if (!dir.exists() && !dir.createDirectory())
        return false;

    auto samplesDir = dir.getChildFile("samples");
    samplesDir.createDirectory();

    auto* rootObj = new juce::DynamicObject();
    rootObj->setProperty("pluginTitle", config.pluginTitle);
    rootObj->setProperty("packTitle", config.packTitle);
    rootObj->setProperty("seqTitle", config.seqTitle);
    rootObj->setProperty("author", config.author);
    rootObj->setProperty("version", config.version);
    rootObj->setProperty("customerLocked", config.customerLocked);
    rootObj->setProperty("falconRequired", config.falconRequired);
    rootObj->setProperty("falconProductId", config.falconProductId);
    rootObj->setProperty("falconLicenseUrl", config.falconLicenseUrl);
    rootObj->setProperty("defaultBpm", config.defaultBpm);
    rootObj->setProperty("aboutNote", config.aboutNote);
    juce::Array<juce::var> credArr;
    for (const auto& ce : config.credits)
    {
        if (ce.name.isEmpty() && ce.role.isEmpty()) continue;
        auto* co = new juce::DynamicObject();
        co->setProperty("name", ce.name);
        co->setProperty("role", ce.role);
        credArr.add(juce::var(co));
    }
    rootObj->setProperty("credits", credArr);
    if (config.savedThalaPatterns.isArray())
        rootObj->setProperty("savedThalaPatterns", config.savedThalaPatterns);
    rootObj->setProperty("awardTitle", config.awardTitle);
    rootObj->setProperty("awardDescription", config.awardDescription);
    rootObj->setProperty("awardImage", "award_img.png");
    rootObj->setProperty("stageBackground", "stage_bg.png");

    juce::Array<juce::var> presetsArr;
    for (const auto& p : config.presets)
    {
        auto* pObj = new juce::DynamicObject();
        pObj->setProperty("id", p.id);
        pObj->setProperty("name", p.name);
        pObj->setProperty("instrument", p.instrument);
        pObj->setProperty("variation", p.variation);
        pObj->setProperty("category", p.category);
        pObj->setProperty("favorite", p.favorite);
        pObj->setProperty("keyRoot", p.keyRoot);
        pObj->setProperty("keyScale", p.keyScale);
        pObj->setProperty("speedIndex", p.speedIndex);
        pObj->setProperty("lofi", p.lofi);
        pObj->setProperty("transient", p.transient);
        pObj->setProperty("width", p.width);
        pObj->setProperty("reverb", p.reverb);

        auto* seqObj = new juce::DynamicObject();
        seqObj->setProperty("enabled", p.seq.enabled);
        seqObj->setProperty("rateDivision", p.seq.rateDivision);
        seqObj->setProperty("swing", p.seq.swing);
        seqObj->setProperty("stepCount", p.seq.stepCount);
        seqObj->setProperty("timeSignature", p.seq.timeSignature);
        juce::Array<juce::var> lanesArr;
        for (const auto& ln : p.seq.lanes)
        {
            auto* lObj = new juce::DynamicObject();
            lObj->setProperty("targetSlot", ln.targetSlot);
            lObj->setProperty("muted", ln.muted);
            lObj->setProperty("solo", ln.solo);
            juce::Array<juce::var> stArr;
            for (int st = 0; st < juce::jlimit(2, kMaxSeqSteps, p.seq.stepCount); ++st)
                stArr.add(static_cast<int>(ln.steps[static_cast<size_t>(st)]));
            lObj->setProperty("steps", stArr);
            lanesArr.add(juce::var(lObj));
        }
        seqObj->setProperty("lanes", lanesArr);
        pObj->setProperty("sequencer", juce::var(seqObj));

        juce::Array<juce::var> slotsArr;
        for (const auto& s : p.slots)
        {
            auto* sObj = new juce::DynamicObject();
            sObj->setProperty("slotIndex", s.slotIndex);
            sObj->setProperty("name", s.name);
            sObj->setProperty("instrument", s.instrument);
            sObj->setProperty("variation", s.variation);
            sObj->setProperty("wavPath", s.relativeWavPath);
            sObj->setProperty("midiNote", s.midiNote);
            sObj->setProperty("rootMidiNote", s.rootMidiNote);
            sObj->setProperty("originalBpm", s.originalBpm);
            sObj->setProperty("isLoop", s.isLoop);
            sObj->setProperty("isPitched", s.isPitched);
            sObj->setProperty("reverse", s.reverse);
            sObj->setProperty("gainDb", s.gainDb);
            sObj->setProperty("pan", s.pan);
            sObj->setProperty("tuneSemitones", s.tuneSemitones);
            sObj->setProperty("slotSpeed", s.slotSpeed);
            sObj->setProperty("startNorm", s.startNorm);
            sObj->setProperty("endNorm", s.endNorm);
            sObj->setProperty("attackMs", s.attackMs);
            sObj->setProperty("releaseMs", s.releaseMs);
            sObj->setProperty("loCutHz", s.loCutHz);
            sObj->setProperty("cutoffHz", s.cutoffHz);
            sObj->setProperty("resonance", s.resonance);
            sObj->setProperty("filterMode", s.filterMode);
            sObj->setProperty("chokeGroup", s.chokeGroup);
            slotsArr.add(juce::var(sObj));
        }
        pObj->setProperty("slots", slotsArr);
        presetsArr.add(juce::var(pObj));
    }

    rootObj->setProperty("presets", presetsArr);
    juce::var rootVar(rootObj);
    return dir.getChildFile("pack.json").replaceWithText(juce::JSON::toString(rootVar, true));
}

} // namespace panchathurya
