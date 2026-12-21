#include "PluginEditor.h"

namespace panchathurya
{

#if JUCE_WEB_BROWSER
namespace
{
static juce::String getMimeForPath(const juce::String& path)
{
    if (path.endsWithIgnoreCase(".html") || path == "/") return "text/html; charset=utf-8";
    if (path.endsWithIgnoreCase(".css"))  return "text/css; charset=utf-8";
    if (path.endsWithIgnoreCase(".js"))   return "application/javascript; charset=utf-8";
    if (path.endsWithIgnoreCase(".png"))  return "image/png";
    if (path.endsWithIgnoreCase(".jpg") || path.endsWithIgnoreCase(".jpeg")) return "image/jpeg";
    if (path.endsWithIgnoreCase(".svg"))  return "image/svg+xml";
    return "application/octet-stream";
}

static juce::String detectImageMime(const void* data, size_t size)
{
    const auto* b = static_cast<const unsigned char*>(data);
    if (size >= 3 && b[0] == 0xFF && b[1] == 0xD8 && b[2] == 0xFF)
        return "image/jpeg";
    if (size >= 12 && b[0] == 'R' && b[1] == 'I' && b[2] == 'F' && b[3] == 'F'
        && b[8] == 'W' && b[9] == 'E' && b[10] == 'B' && b[11] == 'P')
        return "image/webp";
    return "image/png";
}

static std::vector<std::byte> toByteVec(const void* data, size_t size)
{
    const auto* ptr = static_cast<const std::byte*>(data);
    return { ptr, ptr + size };
}

static void setParamRawNormalized(juce::AudioProcessorValueTreeState& apvts, const char* paramId, float value)
{
    if (auto* p = apvts.getParameter(paramId))
        p->setValueNotifyingHost(p->convertTo0to1(value));
}
} // namespace
#endif

PanchathuryaAudioProcessorEditor::PanchathuryaAudioProcessorEditor(PanchathuryaAudioProcessor& p)
    : AudioProcessorEditor(&p), audioProcessor(p)
{
    setSize(1280, 820);
    setResizable(true, true);
    setResizeLimits(960, 600, 2200, 1400);

#if JUCE_WEB_BROWSER
    lastActivatedState = audioProcessor.refreshActivationStatus();

    auto opts = juce::WebBrowserComponent::Options{}
        .withKeepPageLoadedWhenBrowserIsHidden()
        .withNativeIntegrationEnabled(true)
        .withResourceProvider([this](const juce::String& url) { return serveResource(url); },
                              juce::WebBrowserComponent::getResourceProviderRoot().upToLastOccurrenceOf("/", false, false))
        .withEventListener("uiCmd", [this](const juce::var& v) { handleWebCommand(v); });

   #if JUCE_WINDOWS
    auto userDataDir = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
                           .getChildFile("Panchathurya3")
                           .getChildFile("WebView2");
    userDataDir.createDirectory();

    opts = opts.withBackend(juce::WebBrowserComponent::Options::Backend::webview2)
               .withWinWebView2Options(
                   juce::WebBrowserComponent::Options::WinWebView2{}
                       .withUserDataFolder(userDataDir)
                       .withStatusBarDisabled()
                       .withBuiltInErrorPageDisabled()
                       .withBackgroundColour(juce::Colour(0xff0a0b0f)));
   #endif

    webView = std::make_unique<juce::WebBrowserComponent>(opts);
    addAndMakeVisible(*webView);
    webView->setBounds(getLocalBounds());
    webView->goToURL(juce::WebBrowserComponent::getResourceProviderRoot());

    ensureLicenseWatchdogStarted();

    startTimerHz(30);
#endif
}

#if JUCE_WEB_BROWSER
void PanchathuryaAudioProcessorEditor::ensureLicenseWatchdogStarted()
{
    if (!licenseWatchdog && audioProcessor.isLicenseRequired() && audioProcessor.isPluginActivated())
    {
        juce::Component::SafePointer<PanchathuryaAudioProcessorEditor> safeThis(this);
        auto* proc = &audioProcessor;
        licenseWatchdog = std::make_unique<LicenseWatchdog>(
            audioProcessor.getLicenseManager(),
            [safeThis, proc](juce::String reason) {
                proc->refreshActivationStatus();
                if (safeThis != nullptr)
                {
                    safeThis->lastActivatedState = false;
                    safeThis->pushFullState(reason);
                }
            });
    }
}
#endif

PanchathuryaAudioProcessorEditor::~PanchathuryaAudioProcessorEditor()
{
    stopTimer();
}

void PanchathuryaAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xff0a0b0f));
}

void PanchathuryaAudioProcessorEditor::resized()
{
#if JUCE_WEB_BROWSER
    if (webView)
        webView->setBounds(getLocalBounds());
#endif
}

#if JUCE_WEB_BROWSER

std::optional<juce::WebBrowserComponent::Resource> PanchathuryaAudioProcessorEditor::serveResource(const juce::String& rawUrl)
{
    auto cleanPath = rawUrl.upToFirstOccurrenceOf("?", false, false);
    if (cleanPath.isEmpty() || cleanPath == "/")
        cleanPath = "/index.html";

    const auto& cfg = audioProcessor.getPackConfig();

    if (cleanPath.equalsIgnoreCase("/stage_bg.png"))
    {
        // 1. Live custom file loaded in pack directory (supports PNG/JPG exported stage photos)
        if (cfg.packDirectory.isDirectory())
        {
            auto stageFile = cfg.packDirectory.getChildFile("stage_bg.png");
            if (stageFile.existsAsFile())
            {
                juce::MemoryBlock mb;
                if (stageFile.loadFileAsData(mb))
                    return juce::WebBrowserComponent::Resource{
                        toByteVec(mb.getData(), mb.getSize()),
                        detectImageMime(mb.getData(), mb.getSize())
                    };
            }
        }
        // 2. Runtime user-picked customStageImage
        if (cfg.customStageImage.isValid())
        {
            juce::MemoryOutputStream mos;
            juce::PNGImageFormat pngFmt;
            if (pngFmt.writeImageToStream(cfg.customStageImage, mos))
                return juce::WebBrowserComponent::Resource{ toByteVec(mos.getData(), mos.getDataSize()), "image/png" };
        }
        // 3. Embedded fallback image in BinaryData
        for (int i = 0; i < BinaryData::namedResourceListSize; ++i)
        {
            const juce::String resName(BinaryData::namedResourceList[i]);
            if (resName.endsWith("_png") || resName.endsWith("_jpg") || resName.endsWith("_jpeg"))
            {
                int sz = 0;
                if (const char* ptr = BinaryData::getNamedResource(BinaryData::namedResourceList[i], sz))
                    return juce::WebBrowserComponent::Resource{
                        toByteVec(ptr, static_cast<size_t>(sz)),
                        detectImageMime(ptr, static_cast<size_t>(sz))
                    };
            }
        }
        return std::nullopt;
    }

    if (cleanPath.equalsIgnoreCase("/award_img.png"))
    {
        if (cfg.packDirectory.isDirectory())
        {
            auto awardFile = cfg.packDirectory.getChildFile("award_img.png");
            if (awardFile.existsAsFile())
            {
                juce::MemoryBlock mb;
                if (awardFile.loadFileAsData(mb))
                    return juce::WebBrowserComponent::Resource{
                        toByteVec(mb.getData(), mb.getSize()),
                        detectImageMime(mb.getData(), mb.getSize())
                    };
            }
        }
        if (cfg.customAwardImage.isValid())
        {
            juce::MemoryOutputStream mos;
            juce::PNGImageFormat pngFmt;
            if (pngFmt.writeImageToStream(cfg.customAwardImage, mos))
                return juce::WebBrowserComponent::Resource{ toByteVec(mos.getData(), mos.getDataSize()), "image/png" };
        }
        return std::nullopt;
    }

    const juce::String resKey = cleanPath.trimCharactersAtStart("/").replaceCharacter('.', '_');
    int dataSize = 0;
    if (const char* dataPtr = BinaryData::getNamedResource(resKey.toRawUTF8(), dataSize))
    {
        return juce::WebBrowserComponent::Resource{
            toByteVec(dataPtr, static_cast<size_t>(dataSize)),
            getMimeForPath(cleanPath)
        };
    }

    return std::nullopt;
}

void PanchathuryaAudioProcessorEditor::pushFullState(const juce::String& falconMsg)
{
    if (!webView || !webReady)
        return;

    const auto& cfg = audioProcessor.getPackConfig();
    auto& apvts = audioProcessor.getAPVTS();

    juce::DynamicObject::Ptr root = new juce::DynamicObject();
    root->setProperty("pluginTitle", cfg.pluginTitle);
    root->setProperty("packTitle", cfg.packTitle);
    root->setProperty("seqTitle", cfg.seqTitle);
    root->setProperty("author", cfg.author);
    root->setProperty("version", cfg.version);
    root->setProperty("aboutNote", cfg.aboutNote);
    root->setProperty("awardTitle", cfg.awardTitle);
    root->setProperty("awardDescription", cfg.awardDescription);
    const bool hasAwardImg = (cfg.packDirectory.isDirectory() && cfg.packDirectory.getChildFile("award_img.png").existsAsFile())
                             || cfg.customAwardImage.isValid();
    root->setProperty("hasAwardImage", hasAwardImg);
    root->setProperty("outputGainDb", apvts.getRawParameterValue("outputGain")->load());
    juce::Array<juce::var> credArr;
    for (const auto& ce : cfg.credits)
    {
        auto* co = new juce::DynamicObject();
        co->setProperty("name", ce.name);
        co->setProperty("role", ce.role);
        credArr.add(juce::var(co));
    }
    root->setProperty("credits", credArr);
    root->setProperty("customerLocked", cfg.customerLocked);
    root->setProperty("packPath", cfg.packDirectory.isDirectory() ? cfg.packDirectory.getFullPathName() : "Bundled Panchathurya Pack");
    root->setProperty("falconRequired", audioProcessor.isLicenseRequired());
    root->setProperty("falconLocked", audioProcessor.isLicenseRequired() && !audioProcessor.isPluginActivated());
    root->setProperty("falconProductId", audioProcessor.getLicenseManager().getProductId());
    root->setProperty("falconMachineId", panchathurya::LicenseManager::getMachineId());
    if (cfg.savedThalaPatterns.isArray())
        root->setProperty("savedThalaPatterns", cfg.savedThalaPatterns);
    if (falconMsg.isNotEmpty())
        root->setProperty("falconMessage", falconMsg);

    const int activeIdx = audioProcessor.getActivePresetIndex();
    const int liveKeyRoot = static_cast<int>(apvts.getRawParameterValue("keyRoot")->load());
    const int liveKeyScale = static_cast<int>(apvts.getRawParameterValue("keyScale")->load());
    const int liveSpeedIdx = static_cast<int>(apvts.getRawParameterValue("speedIndex")->load());
    const int liveOctShift = static_cast<int>(apvts.getRawParameterValue("octaveShift")->load());
    const bool liveSeqPlay = apvts.getRawParameterValue("seqPlay")->load() > 0.5f;

    root->setProperty("bpm", audioProcessor.getEffectiveBpm());
    const bool isMan = apvts.getRawParameterValue("tempoMode")->load() > 0.5f;
    root->setProperty("tempoMode", isMan ? "manual" : "host");
    root->setProperty("activePresetIdx", activeIdx);
    root->setProperty("octaveShift", liveOctShift);
    root->setProperty("seqPlay", liveSeqPlay);

    const auto liveMods = audioProcessor.getModifiers();
    juce::DynamicObject::Ptr modsObj = new juce::DynamicObject();
    modsObj->setProperty("halfTime", liveMods.halfTime);
    modsObj->setProperty("doubleTime", liveMods.doubleTime);
    modsObj->setProperty("reverse", liveMods.reverse);
    modsObj->setProperty("pitchDrop", liveMods.pitchDrop);
    modsObj->setProperty("octaveUp", liveMods.octaveUp);
    modsObj->setProperty("stutter8", liveMods.stutter8);
    modsObj->setProperty("stutter16", liveMods.stutter16);
    modsObj->setProperty("variation", liveMods.variation);
    modsObj->setProperty("tapeStop", liveMods.tapeStop);
    modsObj->setProperty("pitchRise", liveMods.pitchRise);
    modsObj->setProperty("articulation", liveMods.articulation);
    root->setProperty("modifiers", juce::var(modsObj.get()));

    const auto initTab = juce::SystemStats::getEnvironmentVariable("PANCHATHURYA_INIT_TAB", "");
    if (initTab.isNotEmpty())
        root->setProperty("initTab", initTab);

    // Master FX state (all 17 FX Rack knobs)
    juce::DynamicObject::Ptr fxObj = new juce::DynamicObject();
    const float lofiVal  = apvts.getRawParameterValue("lofi")->load();
    const float transVal = apvts.getRawParameterValue("transient")->load();
    const float widthVal = apvts.getRawParameterValue("width")->load();
    const float revVal   = apvts.getRawParameterValue("reverb")->load();
    fxObj->setProperty("lofiBit", lofiVal);
    fxObj->setProperty("lofiFreq", apvts.getRawParameterValue("lofiFreq")->load());
    fxObj->setProperty("lofiFlutter", apvts.getRawParameterValue("lofiFlutter")->load());
    fxObj->setProperty("lofiDrive", apvts.getRawParameterValue("lofiDrive")->load());
    fxObj->setProperty("transAttack", transVal);
    fxObj->setProperty("transSustain", apvts.getRawParameterValue("transSustain")->load());
    fxObj->setProperty("transGain", apvts.getRawParameterValue("transGain")->load());
    fxObj->setProperty("transClip", apvts.getRawParameterValue("transClip")->load());
    fxObj->setProperty("width", widthVal);
    fxObj->setProperty("monoBass", apvts.getRawParameterValue("monoBass")->load());
    fxObj->setProperty("haasMs", apvts.getRawParameterValue("haasMs")->load());
    fxObj->setProperty("revMix", revVal);
    fxObj->setProperty("revEarly", apvts.getRawParameterValue("revEarly")->load());
    fxObj->setProperty("revSize", apvts.getRawParameterValue("revSize")->load());
    fxObj->setProperty("revLpf", apvts.getRawParameterValue("revLpf")->load());
    fxObj->setProperty("revPreDelay", apvts.getRawParameterValue("revPreDelay")->load());
    fxObj->setProperty("revHpf", apvts.getRawParameterValue("revHpf")->load());
    root->setProperty("fx", juce::var(fxObj.get()));

    juce::DynamicObject::Ptr busObj = new juce::DynamicObject();
    busObj->setProperty("drive", apvts.getRawParameterValue("drive")->load());
    busObj->setProperty("delayMix", apvts.getRawParameterValue("delayMix")->load());
    busObj->setProperty("delayFb", apvts.getRawParameterValue("delayFeedback")->load());
    busObj->setProperty("delayDiv", static_cast<int>(apvts.getRawParameterValue("delayDiv")->load()));
    busObj->setProperty("compThresh", apvts.getRawParameterValue("compAmount")->load());
    root->setProperty("bus", juce::var(busObj.get()));

    juce::Array<juce::var> presetsArr;
    int presetIdxCounter = 0;
    for (const auto& p : cfg.presets)
    {
        const bool isActivePreset = (presetIdxCounter == activeIdx);
        ++presetIdxCounter;
        auto* pObj = new juce::DynamicObject();
        pObj->setProperty("id", p.id);
        pObj->setProperty("name", p.name);
        pObj->setProperty("instrument", p.instrument.isNotEmpty() ? p.instrument : "Temple Ensemble");
        pObj->setProperty("variation", p.variation.isNotEmpty() ? p.variation : "Loops");
        pObj->setProperty("category", p.category);
        pObj->setProperty("favorite", p.favorite);
        pObj->setProperty("keyRoot", isActivePreset ? liveKeyRoot : p.keyRoot);
        pObj->setProperty("keyScale", isActivePreset ? liveKeyScale : p.keyScale);
        pObj->setProperty("speedIndex", isActivePreset ? liveSpeedIdx : p.speedIndex);
        pObj->setProperty("lofi", isActivePreset ? lofiVal : p.lofi);
        pObj->setProperty("transient", isActivePreset ? transVal : p.transient);
        pObj->setProperty("width", isActivePreset ? widthVal : p.width);
        pObj->setProperty("reverb", isActivePreset ? revVal : p.reverb);

        auto* seqObj = new juce::DynamicObject();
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
            juce::Array<juce::var> stepsArr;
            for (int st = 0; st < juce::jlimit(2, kMaxSeqSteps, p.seq.stepCount); ++st)
                stepsArr.add(static_cast<int>(ln.steps[static_cast<size_t>(st)]));
            lObj->setProperty("steps", stepsArr);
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
            sObj->setProperty("relativeWavPath", s.relativeWavPath);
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
            sObj->setProperty("hasAudio", s.hasAudio() && !s.isBuiltInFallback);
            slotsArr.add(juce::var(sObj));
        }
        pObj->setProperty("slots", slotsArr);
        presetsArr.add(juce::var(pObj));
    }
    root->setProperty("presets", presetsArr);

    webView->emitEventIfBrowserIsVisible("fullState", juce::var(root.get()));
}

void PanchathuryaAudioProcessorEditor::handleWebCommand(const juce::var& v)
{
    if (!v.isObject()) return;
    const auto cmd = v["cmd"].toString();
    auto& apvts = audioProcessor.getAPVTS();

    if (cmd == "ready")
    {
        webReady = true;
        pushFullState();
        return;
    }

    if (cmd == "padOn")
    {
        const int slot = static_cast<int>(v["slot"]);
        const float vel = static_cast<float>(v.getProperty("vel", 0.9));
        audioProcessor.triggerPadFromUI(slot, true, vel);
        return;
    }
    if (cmd == "padOff")
    {
        audioProcessor.triggerPadFromUI(static_cast<int>(v["slot"]), false);
        return;
    }
    if (cmd == "stopAll")
    {
        audioProcessor.stopAllVoices();
        return;
    }
    if (cmd == "selectPreset")
    {
        audioProcessor.selectPreset(static_cast<int>(v["idx"]));
        pushFullState();
        return;
    }
    if (cmd == "toggleFavorite")
    {
        audioProcessor.togglePresetFavorite(static_cast<int>(v["idx"]));
        pushFullState();
        return;
    }
    if (cmd == "setKey")
    {
        setParamRawNormalized(apvts, "keyRoot", static_cast<float>(static_cast<int>(v["keyRoot"])));
        setParamRawNormalized(apvts, "keyScale", static_cast<float>(static_cast<int>(v["keyScale"])));
        return;
    }
    if (cmd == "setSpeed")
    {
        setParamRawNormalized(apvts, "speedIndex", static_cast<float>(static_cast<int>(v["speedIndex"])));
        return;
    }
    if (cmd == "setMacros")
    {
        if (v.hasProperty("lofi"))
        {
            const float lf = static_cast<float>(v["lofi"]);
            setParamRawNormalized(apvts, "lofi", lf);
            setParamRawNormalized(apvts, "lofiFreq", lf);
        }
        if (v.hasProperty("transient")) setParamRawNormalized(apvts, "transient", static_cast<float>(v["transient"]));
        if (v.hasProperty("width"))     setParamRawNormalized(apvts, "width", static_cast<float>(v["width"]));
        if (v.hasProperty("reverb"))    setParamRawNormalized(apvts, "reverb", static_cast<float>(v["reverb"]));
        return;
    }
    if (cmd == "setFxDetail")
    {
        if (v.hasProperty("lofiBit"))      setParamRawNormalized(apvts, "lofi", static_cast<float>(v["lofiBit"]));
        if (v.hasProperty("lofiFreq"))     setParamRawNormalized(apvts, "lofiFreq", static_cast<float>(v["lofiFreq"]));
        if (v.hasProperty("lofiFlutter"))  setParamRawNormalized(apvts, "lofiFlutter", static_cast<float>(v["lofiFlutter"]));
        if (v.hasProperty("lofiDrive"))    setParamRawNormalized(apvts, "lofiDrive", static_cast<float>(v["lofiDrive"]));
        if (v.hasProperty("transAttack"))  setParamRawNormalized(apvts, "transient", static_cast<float>(v["transAttack"]));
        if (v.hasProperty("transSustain")) setParamRawNormalized(apvts, "transSustain", static_cast<float>(v["transSustain"]));
        if (v.hasProperty("transGain"))    setParamRawNormalized(apvts, "transGain", static_cast<float>(v["transGain"]));
        if (v.hasProperty("transClip"))    setParamRawNormalized(apvts, "transClip", static_cast<float>(v["transClip"]));
        if (v.hasProperty("width"))        setParamRawNormalized(apvts, "width", static_cast<float>(v["width"]));
        if (v.hasProperty("monoBass"))     setParamRawNormalized(apvts, "monoBass", static_cast<float>(v["monoBass"]));
        if (v.hasProperty("haasMs"))       setParamRawNormalized(apvts, "haasMs", static_cast<float>(v["haasMs"]));
        if (v.hasProperty("revMix"))       setParamRawNormalized(apvts, "reverb", static_cast<float>(v["revMix"]));
        if (v.hasProperty("revEarly"))     setParamRawNormalized(apvts, "revEarly", static_cast<float>(v["revEarly"]));
        if (v.hasProperty("revSize"))      setParamRawNormalized(apvts, "revSize", static_cast<float>(v["revSize"]));
        if (v.hasProperty("revLpf"))       setParamRawNormalized(apvts, "revLpf", static_cast<float>(v["revLpf"]));
        if (v.hasProperty("revPreDelay"))  setParamRawNormalized(apvts, "revPreDelay", static_cast<float>(v["revPreDelay"]));
        if (v.hasProperty("revHpf"))       setParamRawNormalized(apvts, "revHpf", static_cast<float>(v["revHpf"]));
        return;
    }
    if (cmd == "setBusFx")
    {
        if (v.hasProperty("delayMix"))   setParamRawNormalized(apvts, "delayMix", juce::jlimit(0.0f, 0.85f, static_cast<float>(v["delayMix"])));
        if (v.hasProperty("delayFb"))    setParamRawNormalized(apvts, "delayFeedback", juce::jlimit(0.0f, 0.82f, static_cast<float>(v["delayFb"])));
        if (v.hasProperty("delayDiv"))   setParamRawNormalized(apvts, "delayDiv", static_cast<float>(static_cast<int>(v["delayDiv"])));
        if (v.hasProperty("compThresh")) setParamRawNormalized(apvts, "compAmount", juce::jlimit(0.0f, 1.0f, static_cast<float>(v["compThresh"])));
        if (v.hasProperty("resDrive"))   setParamRawNormalized(apvts, "drive", juce::jlimit(0.0f, 1.0f, static_cast<float>(v["resDrive"])));
        if (v.hasProperty("eqAir"))      setParamRawNormalized(apvts, "eqHigh", (static_cast<float>(v["eqAir"]) - 0.5f) * 24.0f);
        return;
    }
    if (cmd == "setModifiers")
    {
        PerformanceModifiers mods;
        mods.halfTime     = static_cast<bool>(v.getProperty("halfTime", false));
        mods.doubleTime   = static_cast<bool>(v.getProperty("doubleTime", false));
        mods.reverse      = static_cast<bool>(v.getProperty("reverse", false));
        mods.pitchDrop    = static_cast<bool>(v.getProperty("pitchDrop", false));
        mods.octaveUp     = static_cast<bool>(v.getProperty("octaveUp", false));
        mods.stutter8     = static_cast<bool>(v.getProperty("stutter8", false));
        mods.stutter16    = static_cast<bool>(v.getProperty("stutter16", false));
        mods.variation    = static_cast<int>(v.getProperty("variation", 0));
        mods.tapeStop     = static_cast<bool>(v.getProperty("tapeStop", false));
        mods.pitchRise    = static_cast<bool>(v.getProperty("pitchRise", false));
        mods.articulation = static_cast<int>(v.getProperty("articulation", 0));
        audioProcessor.setModifiersFromUI(mods);
        return;
    }
    if (cmd == "setMasterGain")
    {
        const float gainDb = juce::jlimit(-60.0f, 6.0f, static_cast<float>(v.getProperty("gainDb", 0.0)));
        setParamRawNormalized(apvts, "outputGain", gainDb);
        return;
    }
    if (cmd == "setTempo")
    {
        const float bpm = juce::jlimit(40.0f, 240.0f, static_cast<float>(v.getProperty("bpm", 120.0)));
        const bool isMan = v["mode"].toString() == "manual";
        setParamRawNormalized(apvts, "manualBpm", bpm);
        setParamRawNormalized(apvts, "tempoMode", isMan ? 1.0f : 0.0f);
        return;
    }
    if (cmd == "setOctaveShift")
    {
        setParamRawNormalized(apvts, "octaveShift", static_cast<float>(static_cast<int>(v["offset"])));
        return;
    }
    if (cmd == "setSeqPlay")
    {
        if (auto* p = apvts.getParameter("seqPlay"))
            p->setValueNotifyingHost(static_cast<bool>(v["playing"]) ? 1.0f : 0.0f);
        return;
    }
    if (cmd == "loadThalaStyle")
    {
        audioProcessor.loadThalaStyle(static_cast<int>(v["style"]));
        pushFullState();
        return;
    }
    if (cmd == "updateSeq")
    {
        auto seqVar = v["sequencer"];
        if (seqVar.isObject())
        {
            SequencerPattern seq = audioProcessor.getActivePresetSnapshot().seq;
            seq.rateDivision = static_cast<int>(seqVar.getProperty("rateDivision", 1));
            seq.swing = static_cast<float>(seqVar.getProperty("swing", 0.08));
            seq.stepCount = juce::jlimit(2, kMaxSeqSteps, static_cast<int>(seqVar.getProperty("stepCount", 16)));
            seq.timeSignature = seqVar.getProperty("timeSignature", "4/4").toString();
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
            audioProcessor.updateSequencerPattern(seq);
        }
        return;
    }
    if (cmd == "setScale")
    {
        const float sc = juce::jlimit(0.75f, 1.35f, static_cast<float>(v.getProperty("scale", 1.0)));
        setSize(juce::roundToInt(1280.0f * sc), juce::roundToInt(820.0f * sc));
        return;
    }
    if (cmd == "openFalconAccess")
    {
        if (panchathurya::LicenseManager::launchFalconAccess())
            pushFullState("Falcon Access opened. Sign in and activate this product — plugin unlocks automatically.");
        else
            pushFullState("Please open the Falcon Access app manually, sign in, and activate this product.");
        return;
    }
    if (cmd == "copyMachineId")
    {
        juce::SystemClipboard::copyTextToClipboard(panchathurya::LicenseManager::getMachineId());
        return;
    }
    if (cmd == "checkFalconActivation")
    {
        if (audioProcessor.refreshActivationStatus())
        {
            lastActivatedState = true;
            ensureLicenseWatchdogStarted();
            pushFullState("Activated via Falcon Access!");
        }
        else
        {
            pushFullState("Not yet activated. Activate Product ID '" + audioProcessor.getLicenseManager().getProductId() + "' in Falcon Access.");
        }
        return;
    }

    // Authoring commands (only when unlocked)
    if (!audioProcessor.getPackConfig().customerLocked)
    {
        if (cmd == "pickSlotWav")      promptLoadWavForSlot(static_cast<int>(v["slot"]));
        else if (cmd == "importFolder") promptImportWavFolder();
        else if (cmd == "loadPack")    promptLoadPackFolder();
        else if (cmd == "savePack")    promptSavePackFolder();
        else if (cmd == "pickStageBg") promptCustomBackgroundImage();
        else if (cmd == "updateSlot")
        {
            auto sv = v["slot"];
            if (sv.isObject())
            {
                const int idx = static_cast<int>(sv["slotIndex"]);
                if (idx >= 0 && idx < kNumSlots)
                {
                    SlotData s = audioProcessor.getActivePresetSnapshot().slots[static_cast<size_t>(idx)];
                    s.name = sv.getProperty("name", s.name).toString();
                    s.instrument = sv.getProperty("instrument", s.instrument).toString();
                    s.variation = sv.getProperty("variation", s.variation).toString();
                    s.rootMidiNote = static_cast<int>(sv.getProperty("rootMidiNote", s.rootMidiNote));
                    s.isLoop = static_cast<bool>(sv.getProperty("isLoop", s.isLoop));
                    s.isPitched = static_cast<bool>(sv.getProperty("isPitched", s.isPitched));
                    s.reverse = static_cast<bool>(sv.getProperty("reverse", s.reverse));
                    s.gainDb = static_cast<float>(sv.getProperty("gainDb", s.gainDb));
                    s.pan = static_cast<float>(sv.getProperty("pan", s.pan));
                    s.tuneSemitones = static_cast<float>(sv.getProperty("tuneSemitones", s.tuneSemitones));
                    s.slotSpeed = juce::jlimit(0.25f, 4.0f, static_cast<float>(sv.getProperty("slotSpeed", s.slotSpeed)));
                    s.startNorm = static_cast<float>(sv.getProperty("startNorm", s.startNorm));
                    s.endNorm = static_cast<float>(sv.getProperty("endNorm", s.endNorm));
                    s.attackMs = static_cast<float>(sv.getProperty("attackMs", s.attackMs));
                    s.releaseMs = static_cast<float>(sv.getProperty("releaseMs", s.releaseMs));
                    s.loCutHz = juce::jlimit(20.0f, 2000.0f, static_cast<float>(sv.getProperty("loCutHz", s.loCutHz)));
                    s.cutoffHz = static_cast<float>(sv.getProperty("cutoffHz", s.cutoffHz));
                    s.resonance = static_cast<float>(sv.getProperty("resonance", s.resonance));
                    s.chokeGroup = static_cast<int>(sv.getProperty("chokeGroup", s.chokeGroup));
                    audioProcessor.updateSlotParams(idx, s);
                }
            }
        }
    }
}

void PanchathuryaAudioProcessorEditor::timerCallback()
{
    if (++licensePollTickCounter >= 30)
    {
        licensePollTickCounter = 0;
        if (audioProcessor.isLicenseRequired())
            audioProcessor.refreshActivationStatus();
    }

    const bool nowActivated = audioProcessor.isPluginActivated();
    if (nowActivated != lastActivatedState)
    {
        lastActivatedState = nowActivated;
        if (nowActivated)
            ensureLicenseWatchdogStarted();
        pushFullState(nowActivated ? "Activated via Falcon Access!" : "");
    }

    if (audioProcessor.packChangedFlag.exchange(false))
        pushFullState();

    if (!webView || !webReady)
        return;

    const float pL = audioProcessor.getPeakLeft();
    const float pR = audioProcessor.getPeakRight();
    meterLevelL = pL > meterLevelL ? pL : meterLevelL * 0.85f;
    meterLevelR = pR > meterLevelR ? pR : meterLevelR * 0.85f;

    juce::Array<juce::var> phArr;
    for (int i = 0; i < kNumSlots; ++i)
        phArr.add(audioProcessor.getSlotPlayhead(i));

    juce::Array<juce::var> barsArr;
    for (int i = 0; i < 16; ++i)
        barsArr.add(audioProcessor.getVizBar(i));

    const uint64_t mask = audioProcessor.getActiveSlotMask();
    juce::DynamicObject::Ptr rt = new juce::DynamicObject();
    rt->setProperty("activeMask", static_cast<int>(mask & 0xffffffffULL));
    rt->setProperty("activeMaskLo", static_cast<int64_t>(mask & 0xffffffffULL));
    rt->setProperty("activeMaskHi", static_cast<int64_t>((mask >> 32) & 0xffffffffULL));
    rt->setProperty("playheads", phArr);
    rt->setProperty("meterL", meterLevelL);
    rt->setProperty("meterR", meterLevelR);
    rt->setProperty("bars", barsArr);
    rt->setProperty("seqStep", audioProcessor.getCurrentSeqStep());
    rt->setProperty("bpm", audioProcessor.getEffectiveBpm());

    webView->emitEventIfBrowserIsVisible("rtTick", juce::var(rt.get()));
}

void PanchathuryaAudioProcessorEditor::promptLoadWavForSlot(int slotIndex)
{
    activeChooser = std::make_unique<juce::FileChooser>(
        "Select WAV Sample(s) starting at Pad " + juce::String(slotIndex + 1),
        juce::File::getSpecialLocation(juce::File::userDesktopDirectory),
        "*.wav;*.aif;*.aiff;*.flac");

    juce::Component::SafePointer<PanchathuryaAudioProcessorEditor> safeThis(this);
    activeChooser->launchAsync(juce::FileBrowserComponent::openMode
                               | juce::FileBrowserComponent::canSelectFiles
                               | juce::FileBrowserComponent::canSelectMultipleItems,
                               [safeThis, slotIndex](const juce::FileChooser& fc) {
        if (safeThis == nullptr) return;
        const auto results = fc.getResults();
        bool anyLoaded = false;
        for (int i = 0; i < results.size() && (slotIndex + i) < kNumSlots; ++i)
            if (safeThis->audioProcessor.loadWavIntoSlot(slotIndex + i, results.getReference(i)))
                anyLoaded = true;
        if (anyLoaded) safeThis->pushFullState();
    });
}

void PanchathuryaAudioProcessorEditor::promptImportWavFolder()
{
    activeChooser = std::make_unique<juce::FileChooser>(
        "Select Folder Containing WAV Samples",
        juce::File::getSpecialLocation(juce::File::userDesktopDirectory));

    juce::Component::SafePointer<PanchathuryaAudioProcessorEditor> safeThis(this);
    activeChooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                               [safeThis](const juce::FileChooser& fc) {
        if (safeThis == nullptr) return;
        auto dir = fc.getResult();
        if (dir.isDirectory() && safeThis->audioProcessor.importWavFolder(dir) > 0)
            safeThis->pushFullState();
    });
}

void PanchathuryaAudioProcessorEditor::promptLoadPackFolder()
{
    activeChooser = std::make_unique<juce::FileChooser>(
        "Select Panchathurya Pack Folder (containing pack.json)",
        juce::File::getSpecialLocation(juce::File::userDesktopDirectory));

    juce::Component::SafePointer<PanchathuryaAudioProcessorEditor> safeThis(this);
    activeChooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                               [safeThis](const juce::FileChooser& fc) {
        if (safeThis == nullptr) return;
        auto dir = fc.getResult();
        if (dir.isDirectory())
            safeThis->audioProcessor.loadExternalPack(dir);
    });
}

void PanchathuryaAudioProcessorEditor::promptSavePackFolder()
{
    activeChooser = std::make_unique<juce::FileChooser>(
        "Choose Folder to Save Pack",
        juce::File::getSpecialLocation(juce::File::userDesktopDirectory));

    juce::Component::SafePointer<PanchathuryaAudioProcessorEditor> safeThis(this);
    activeChooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectDirectories,
                               [safeThis](const juce::FileChooser& fc) {
        if (safeThis == nullptr) return;
        auto dir = fc.getResult();
        if (dir != juce::File())
            safeThis->audioProcessor.saveCurrentPackTo(dir);
    });
}

void PanchathuryaAudioProcessorEditor::promptCustomBackgroundImage()
{
    activeChooser = std::make_unique<juce::FileChooser>(
        "Select Custom Background Image (PNG / JPG)",
        juce::File::getSpecialLocation(juce::File::userPicturesDirectory),
        "*.png;*.jpg;*.jpeg");

    juce::Component::SafePointer<PanchathuryaAudioProcessorEditor> safeThis(this);
    activeChooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                               [safeThis](const juce::FileChooser& fc) {
        if (safeThis == nullptr) return;
        auto f = fc.getResult();
        if (f.existsAsFile() && safeThis->audioProcessor.setCustomStageBackground(f))
            safeThis->pushFullState();
    });
}

#else

void PanchathuryaAudioProcessorEditor::timerCallback() {}

#endif

} // namespace panchathurya
