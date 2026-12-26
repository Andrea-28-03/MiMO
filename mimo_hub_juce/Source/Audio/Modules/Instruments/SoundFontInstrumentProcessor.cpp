#define TSF_IMPLEMENTATION
#include "SoundFontInstrumentProcessor.h"
#include <algorithm>
#include <cmath>
#include <map>

#ifdef _MSC_VER
 #pragma warning(push, 0)
#endif
#include "../../../../libs/TinySoundFont/tsf.h"
#ifdef _MSC_VER
 #pragma warning(pop)
#endif

namespace mimo::dsp
{

namespace
{
    struct SharedBankEntry
    {
        tsf* master = nullptr;
        juce::String summary;
    };

    std::mutex gBankMutex;
    std::map<juce::String, SharedBankEntry> gBankCache;
}

tsf* SoundFontBankCache::acquireCopy(const juce::File& sf2File, double sampleRate, juce::String& outInfo)
{
    if (!sf2File.existsAsFile())
    {
        outInfo = "File .sf2 non trovato";
        return nullptr;
    }

    const juce::String canonicalPath = sf2File.getFullPathName().toLowerCase();
    tsf* copyHandle = nullptr;

    {
        std::lock_guard<std::mutex> lock(gBankMutex);
        auto it = gBankCache.find(canonicalPath);
        if (it == gBankCache.end())
        {
            const juce::String utf8Path = sf2File.getFullPathName();
            tsf* loaded = tsf_load_filename(utf8Path.toRawUTF8());
            if (loaded == nullptr)
            {
                outInfo = "Formato .sf2 non valido o illeggibile";
                return nullptr;
            }
            const int presetCount = tsf_get_presetcount(loaded);
            SharedBankEntry entry;
            entry.master = loaded;
            entry.summary = sf2File.getFileNameWithoutExtension() + " (" + juce::String(presetCount) + " presets)";
            it = gBankCache.emplace(canonicalPath, entry).first;
        }

        outInfo = it->second.summary;
        copyHandle = tsf_copy(it->second.master);
    }

    if (copyHandle != nullptr)
    {
        const int srInt = static_cast<int>(juce::jlimit(22050.0, 192000.0, sampleRate > 1000.0 ? sampleRate : 48000.0));
        tsf_set_output(copyHandle, TSF_STEREO_INTERLEAVED, srInt, 0.0f);
        tsf_set_max_voices(copyHandle, 48);
        tsf_channel_set_presetindex(copyHandle, 0, 0);
        tsf_channel_set_volume(copyHandle, 0, 1.0f);
        tsf_channel_set_pan(copyHandle, 0, 0.5f);
    }

    return copyHandle;
}

juce::File SoundFontBankCache::findDefaultSoundFont()
{
    auto& bank = MiMOSoundBank::instance();
    if (bank.isAvailable())
    {
        const auto& cats = bank.getCategories();
        if (!cats.empty() && cats.front().sf2File.existsAsFile())
            return cats.front().sf2File;
    }

    std::vector<juce::File> searchDirs;
    const auto exeDir = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
    searchDirs.push_back(exeDir);
    searchDirs.push_back(exeDir.getChildFile("Resources").getChildFile("soundfonts"));
    searchDirs.push_back(exeDir.getParentDirectory().getChildFile("Resources").getChildFile("soundfonts"));

    const auto cwd = juce::File::getCurrentWorkingDirectory();
    searchDirs.push_back(cwd);
    searchDirs.push_back(cwd.getChildFile("Resources").getChildFile("soundfonts"));

    for (const auto& d : searchDirs)
    {
        if (!d.isDirectory())
            continue;
        auto files = d.findChildFiles(juce::File::findFiles, true, "*.sf2");
        if (!files.isEmpty())
        {
            files.sort();
            return files.getFirst();
        }
    }
    return {};
}

void SoundFontBankCache::releaseAllCached()
{
    std::lock_guard<std::mutex> lock(gBankMutex);
    for (auto& kv : gBankCache)
    {
        if (kv.second.master != nullptr)
            tsf_close(kv.second.master);
    }
    gBankCache.clear();
}

// ============================================================================
// SoundFontInstrumentProcessor
// ============================================================================
SoundFontInstrumentProcessor::SoundFontInstrumentProcessor(int initialLockedCategoryId)
{
    lockedCategoryId.store(juce::jmax(0, initialLockedCategoryId), std::memory_order_release);
    rebuildFastLookupTables();

    if (useCuratedMiMOBank)
    {
        const int lockCat = lockedCategoryId.load(std::memory_order_acquire);
        currentCategoryId.store(lockCat > 0 ? lockCat : (fastCategoryCount > 0 ? fastCategories[0].id : 1),
                                std::memory_order_release);
    }

    reset(48000.0);
    setToneNumber(1, true);
    tryAutoLoadSoundBanks();
}

SoundFontInstrumentProcessor::~SoundFontInstrumentProcessor()
{
    std::lock_guard<std::mutex> lock(sfSwapMutex);
    if (customSfHandle != nullptr)
    {
        tsf_close(customSfHandle);
        customSfHandle = nullptr;
    }
    for (auto*& h : categoryHandles)
    {
        if (h != nullptr)
        {
            tsf_close(h);
            h = nullptr;
        }
    }
}

void SoundFontInstrumentProcessor::rebuildFastLookupTables()
{
    auto& bank = MiMOSoundBank::instance();
    bank.rescanIfNeeded();

    fastPresetCount = 0;
    fastCategoryCount = 0;
    useCuratedMiMOBank = bank.isAvailable();
    if (!useCuratedMiMOBank)
        return;

    const auto& cats = bank.getCategories();
    for (const auto& c : cats)
    {
        if (fastCategoryCount < kMaxCategories)
        {
            FastCategorySlot slot;
            slot.id = c.id;
            slot.firstGlobalIndex = c.firstGlobalIndex;
            slot.presetCount = static_cast<int>(c.presets.size());
            fastCategories[static_cast<size_t>(fastCategoryCount++)] = slot;
        }

        for (const auto& p : c.presets)
        {
            if (fastPresetCount >= kMaxFlatPresets)
                break;
            FastPresetSlot ps;
            ps.categoryId = p.categoryId;
            ps.localIndex = p.localIndex;
            ps.bank = p.bank;
            ps.program = p.program;
            ps.isDrumKit = p.isDrumKit;
            ps.defaultCutoffHz = p.defaultCutoffHz;
            ps.defaultDecaySec = p.defaultDecaySec;
            fastPresets[static_cast<size_t>(fastPresetCount++)] = ps;
        }
    }
}

void SoundFontInstrumentProcessor::setLockedCategoryId(int catId)
{
    const int cleanId = juce::jmax(0, catId);
    if (lockedCategoryId.load(std::memory_order_acquire) == cleanId)
        return;

    lockedCategoryId.store(cleanId, std::memory_order_release);
    if (useCuratedMiMOBank && !customUserSf2.load(std::memory_order_acquire))
    {
        if (cleanId > 0)
        {
            ensureCategoryLoadedSync(cleanId);
            setToneNumber(1, true);
        }
        else
        {
            MiMOSoundBank::instance().startBackgroundPreloadAll(sr);
        }
    }
}

void SoundFontInstrumentProcessor::ensureCategoryLoadedSync(int catId)
{
    if (catId <= 0 || catId >= kMaxCategories || !useCuratedMiMOBank)
        return;

    bool alreadyHas = false;
    {
        std::lock_guard<std::mutex> lock(sfSwapMutex);
        alreadyHas = (categoryHandles[static_cast<size_t>(catId)] != nullptr);
    }
    if (alreadyHas)
        return;

    tsf* copy = MiMOSoundBank::instance().acquireCategoryCopy(catId, sr);
    if (copy == nullptr)
        return;

    std::lock_guard<std::mutex> lock(sfSwapMutex);
    tsf*& slot = categoryHandles[static_cast<size_t>(catId)];
    if (slot != nullptr)
    {
        tsf_close(copy);
    }
    else
    {
        slot = copy;
        sfLoaded.store(true, std::memory_order_release);
    }
}

void SoundFontInstrumentProcessor::attachReadyCategoryHandles()
{
    if (!useCuratedMiMOBank || customUserSf2.load(std::memory_order_acquire))
        return;

    auto& bank = MiMOSoundBank::instance();
    const int locked = lockedCategoryId.load(std::memory_order_acquire);

    for (int i = 0; i < fastCategoryCount; ++i)
    {
        const int cId = fastCategories[static_cast<size_t>(i)].id;
        if (locked > 0 && cId != locked)
            continue;
        if (cId <= 0 || cId >= kMaxCategories)
            continue;
        if (!bank.isCategoryCached(cId))
            continue;

        bool needsAttach = false;
        {
            std::lock_guard<std::mutex> lock(sfSwapMutex);
            needsAttach = (categoryHandles[static_cast<size_t>(cId)] == nullptr);
        }
        if (!needsAttach)
            continue;

        if (tsf* copy = bank.acquireCategoryCopy(cId, sr))
        {
            std::lock_guard<std::mutex> lock(sfSwapMutex);
            if (categoryHandles[static_cast<size_t>(cId)] == nullptr)
            {
                categoryHandles[static_cast<size_t>(cId)] = copy;
                sfLoaded.store(true, std::memory_order_release);
            }
            else
            {
                tsf_close(copy);
            }
        }
    }
}

void SoundFontInstrumentProcessor::tryAutoLoadSoundBanks()
{
    if (autoScanAttempted)
        return;
    autoScanAttempted = true;

    if (useCuratedMiMOBank)
    {
        const int locked = lockedCategoryId.load(std::memory_order_acquire);
        const int firstCat = (locked > 0) ? locked : currentCategoryId.load(std::memory_order_acquire);
        ensureCategoryLoadedSync(firstCat);

        if (locked == 0)
            MiMOSoundBank::instance().startBackgroundPreloadAll(sr);

        std::lock_guard<std::mutex> lock(sfSwapMutex);
        activeCategoryHandleId = firstCat;
        applyTonePresetLocked(false);
        return;
    }

    // Fallback se i banchi curati non sono presenti
    const auto sf2 = SoundFontBankCache::findDefaultSoundFont();
    if (sf2.existsAsFile())
    {
        juce::String summary;
        loadSoundFontFile(sf2, summary);
    }
}

void SoundFontInstrumentProcessor::reset(double sampleRate) noexcept
{
    sr = sampleRate > 1000.0 ? sampleRate : 48000.0;
    filterL.reset(sr);
    filterR.reset(sr);
    drumKit.reset(sr);
    for (auto& v : voices)
        v.resetVoice(sr);
    sfAutoGateRemainingSec.fill(0.0f);

    std::lock_guard<std::mutex> lock(sfSwapMutex);
    const int srInt = static_cast<int>(juce::jlimit(22050.0, 192000.0, sr));
    if (customSfHandle != nullptr)
        tsf_set_output(customSfHandle, TSF_STEREO_INTERLEAVED, srInt, 0.0f);
    for (auto* h : categoryHandles)
    {
        if (h != nullptr)
            tsf_set_output(h, TSF_STEREO_INTERLEAVED, srInt, 0.0f);
    }
    applyTonePresetLocked(false);
}

bool SoundFontInstrumentProcessor::loadSoundFontFile(const juce::File& file, juce::String& outSummary)
{
    tsf* nextHandle = SoundFontBankCache::acquireCopy(file, sr, outSummary);
    if (nextHandle == nullptr)
        return false;

    const int count = tsf_get_presetcount(nextHandle);
    {
        std::lock_guard<std::mutex> lock(sfSwapMutex);
        if (customSfHandle != nullptr)
            tsf_close(customSfHandle);
        customSfHandle = nextHandle;
        loadedSf2Path = file.getFullPathName();
        loadedSf2Name = file.getFileNameWithoutExtension();
        customUserSf2.store(true, std::memory_order_release);
        sfPresetCount.store(count, std::memory_order_release);
        sfLoaded.store(true, std::memory_order_release);
        sfAutoGateRemainingSec.fill(0.0f);
        lastAppliedCategoryId = -1;
        lastAppliedPresetIndex = -1;
        currentToneNumber.store(1, std::memory_order_release);
        applyTonePresetLocked(false);
    }
    return true;
}

void SoundFontInstrumentProcessor::clearSoundFont()
{
    std::lock_guard<std::mutex> lock(sfSwapMutex);
    if (customSfHandle != nullptr)
    {
        tsf_channel_sounds_off_all(customSfHandle, 0);
        tsf_close(customSfHandle);
        customSfHandle = nullptr;
    }
    loadedSf2Path.clear();
    loadedSf2Name.clear();
    customUserSf2.store(false, std::memory_order_release);
    sfAutoGateRemainingSec.fill(0.0f);
    lastAppliedCategoryId = -1;
    lastAppliedPresetIndex = -1;

    if (useCuratedMiMOBank)
    {
        sfLoaded.store(getActiveSfHandleLocked() != nullptr, std::memory_order_release);
        applyTonePresetLocked(true);
    }
    else
    {
        sfPresetCount.store(0, std::memory_order_release);
        sfLoaded.store(false, std::memory_order_release);
    }
}

juce::String SoundFontInstrumentProcessor::getLoadedSoundFontPath() const
{
    std::lock_guard<std::mutex> lock(sfSwapMutex);
    if (customUserSf2.load(std::memory_order_acquire))
        return loadedSf2Path;
    if (useCuratedMiMOBank)
    {
        if (const auto* cat = MiMOSoundBank::instance().findCategory(currentCategoryId.load(std::memory_order_acquire)))
            return cat->sf2File.getFullPathName();
    }
    return {};
}

juce::String SoundFontInstrumentProcessor::getLoadedSoundFontName() const
{
    std::lock_guard<std::mutex> lock(sfSwapMutex);
    if (customUserSf2.load(std::memory_order_acquire))
        return loadedSf2Name;
    if (useCuratedMiMOBank)
    {
        const int catId = currentCategoryId.load(std::memory_order_acquire);
        const int localIdx = currentLocalIndex.load(std::memory_order_acquire);
        if (const auto* pr = MiMOSoundBank::instance().findCategoryPreset(catId, localIdx))
            return pr->displayName;
    }
    return {};
}

tsf* SoundFontInstrumentProcessor::getActiveSfHandleLocked() const noexcept
{
    if (customUserSf2.load(std::memory_order_acquire) && customSfHandle != nullptr)
        return customSfHandle;

    const int catId = currentCategoryId.load(std::memory_order_acquire);
    if (catId > 0 && catId < kMaxCategories && categoryHandles[static_cast<size_t>(catId)] != nullptr)
        return categoryHandles[static_cast<size_t>(catId)];

    return nullptr;
}

void SoundFontInstrumentProcessor::switchCategoryHandleLocked(int prevCatId, int newCatId, int /*newLocalIdx*/) noexcept
{
    if (prevCatId == newCatId)
        return;

    if (prevCatId > 0 && prevCatId < kMaxCategories && categoryHandles[static_cast<size_t>(prevCatId)] != nullptr)
        tsf_channel_sounds_off_all(categoryHandles[static_cast<size_t>(prevCatId)], 0);

    if (newCatId > 0 && newCatId < kMaxCategories && categoryHandles[static_cast<size_t>(newCatId)] != nullptr)
        tsf_channel_sounds_off_all(categoryHandles[static_cast<size_t>(newCatId)], 0);

    sfAutoGateRemainingSec.fill(0.0f);
    activeCategoryHandleId = newCatId;
}

void SoundFontInstrumentProcessor::applyTonePresetLocked(bool applyDefaultEnvelope) noexcept
{
    if (customUserSf2.load(std::memory_order_acquire) && customSfHandle != nullptr)
    {
        const int count = juce::jmax(1, tsf_get_presetcount(customSfHandle));
        const int pIdx = juce::jlimit(0, count - 1, currentToneNumber.load(std::memory_order_acquire) - 1);
        sfPresetCount.store(count, std::memory_order_release);
        if (tsf_channel_get_preset_index(customSfHandle, 0) != pIdx || lastAppliedPresetIndex != pIdx)
        {
            tsf_channel_sounds_off_all(customSfHandle, 0);
            sfAutoGateRemainingSec.fill(0.0f);
            lastAppliedPresetIndex = pIdx;
        }
        tsf_channel_set_presetindex(customSfHandle, 0, pIdx);
        tsf_channel_set_volume(customSfHandle, 0, 1.0f);
        tsf_channel_set_pan(customSfHandle, 0, 0.5f);
        return;
    }

    if (useCuratedMiMOBank && fastPresetCount > 0)
    {
        const int catId = currentCategoryId.load(std::memory_order_acquire);
        const int localIdx = currentLocalIndex.load(std::memory_order_acquire);
        int gIdx = 1;
        for (int i = 0; i < fastCategoryCount; ++i)
        {
            if (fastCategories[static_cast<size_t>(i)].id == catId)
            {
                const int cnt = juce::jmax(1, fastCategories[static_cast<size_t>(i)].presetCount);
                gIdx = fastCategories[static_cast<size_t>(i)].firstGlobalIndex + juce::jlimit(0, cnt - 1, localIdx);
                break;
            }
        }
        const auto& slot = fastPresets[static_cast<size_t>(juce::jlimit(0, fastPresetCount - 1, gIdx - 1))];

        if (applyDefaultEnvelope || !userTouchedCutoff.load(std::memory_order_acquire))
            macroCutoffHz = slot.defaultCutoffHz;
        if (applyDefaultEnvelope)
        {
            macroDecaySec = slot.defaultDecaySec;
            decayNormalized = juce::jlimit(0.0f, 1.0f, (macroDecaySec - 0.05f) / 4.15f);
        }

        if (tsf* h = getActiveSfHandleLocked())
        {
            const int cnt = juce::jmax(1, tsf_get_presetcount(h));
            const int clampedLocal = juce::jlimit(0, cnt - 1, slot.localIndex);
            sfPresetCount.store(cnt, std::memory_order_release);

            // Taglia in 10ms eventuali note/loop sostenuti (organi/pad/archi) dello strumento precedente
            const int currentChanPreset = tsf_channel_get_preset_index(h, 0);
            if (catId != lastAppliedCategoryId || clampedLocal != lastAppliedPresetIndex || currentChanPreset != clampedLocal)
            {
                tsf_channel_sounds_off_all(h, 0);
                sfAutoGateRemainingSec.fill(0.0f);
                lastAppliedCategoryId = catId;
                lastAppliedPresetIndex = clampedLocal;
            }

            tsf_channel_set_presetindex(h, 0, clampedLocal);
            tsf_channel_set_volume(h, 0, 1.0f);
            tsf_channel_set_pan(h, 0, 0.5f);
        }
        return;
    }

    // Legacy CT-S200 DSP fallback
    const auto& tone = ct200::findTone(currentToneNumber.load(std::memory_order_acquire));
    if (tone.toneNumber != lastAppliedFallbackTone)
    {
        for (auto& v : voices)
            v.noteOffVoice();
        drumKit.reset(sr);
        lastAppliedFallbackTone = tone.toneNumber;
    }
    if (applyDefaultEnvelope || !userTouchedCutoff.load(std::memory_order_acquire))
        macroCutoffHz = tone.defaultCutoffHz;
    if (applyDefaultEnvelope)
    {
        macroResonance = tone.defaultResonance;
        macroDecaySec = tone.defaultDecaySec;
        timbreMorph = tone.defaultMorph;
        decayNormalized = juce::jlimit(0.0f, 1.0f, (macroDecaySec - 0.05f) / 4.15f);
    }

    if (tone.isDrumKit)
    {
        drumKit.setKitIndex(juce::jlimit(0, 5, tone.toneNumber - 395));
        drumKit.setControls(macroCutoffHz, juce::jlimit(0.25f, 3.0f, macroDecaySec / 1.15f));
    }
}

void SoundFontInstrumentProcessor::setToneNumber(int toneNum, bool applyDefaultEnvelope)
{
    if (customUserSf2.load(std::memory_order_acquire))
    {
        const int maxC = juce::jmax(1, sfPresetCount.load(std::memory_order_acquire));
        const int clamped = juce::jlimit(1, maxC, toneNum);
        currentToneNumber.store(clamped, std::memory_order_release);
        std::lock_guard<std::mutex> lock(sfSwapMutex);
        applyTonePresetLocked(applyDefaultEnvelope);
        return;
    }

    if (useCuratedMiMOBank && fastPresetCount > 0)
    {
        const int locked = lockedCategoryId.load(std::memory_order_acquire);
        int targetCatId = 1;
        int targetLocalIdx = 0;
        int clampedTone = 1;

        if (locked > 0)
        {
            for (int i = 0; i < fastCategoryCount; ++i)
            {
                if (fastCategories[static_cast<size_t>(i)].id == locked)
                {
                    const int maxCat = juce::jmax(1, fastCategories[static_cast<size_t>(i)].presetCount);
                    clampedTone = juce::jlimit(1, maxCat, toneNum);
                    targetCatId = locked;
                    targetLocalIdx = clampedTone - 1;
                    break;
                }
            }
        }
        else
        {
            clampedTone = juce::jlimit(1, fastPresetCount, toneNum);
            const auto& ps = fastPresets[static_cast<size_t>(clampedTone - 1)];
            targetCatId = ps.categoryId;
            targetLocalIdx = ps.localIndex;
        }

        ensureCategoryLoadedSync(targetCatId);

        std::lock_guard<std::mutex> lock(sfSwapMutex);
        const int prevCat = currentCategoryId.load(std::memory_order_acquire);
        currentCategoryId.store(targetCatId, std::memory_order_release);
        currentLocalIndex.store(targetLocalIdx, std::memory_order_release);
        currentToneNumber.store(clampedTone, std::memory_order_release);
        if (prevCat != targetCatId)
            switchCategoryHandleLocked(prevCat, targetCatId, targetLocalIdx);
        applyTonePresetLocked(applyDefaultEnvelope);
        return;
    }

    const int clamped = juce::jlimit(1, ct200::kTotalTones, toneNum);
    const auto& entry = ct200::findTone(clamped);
    currentToneNumber.store(clamped, std::memory_order_release);
    currentCategoryId.store(entry.categoryId, std::memory_order_release);
    currentMidiBank.store(entry.gmBank, std::memory_order_release);
    currentMidiProgram.store(entry.gmProgram, std::memory_order_release);

    std::lock_guard<std::mutex> lock(sfSwapMutex);
    applyTonePresetLocked(applyDefaultEnvelope);
}

void SoundFontInstrumentProcessor::setMidiBankAndProgram(int bank, int program0To127)
{
    if (customUserSf2.load(std::memory_order_acquire))
    {
        const int maxC = juce::jmax(1, sfPresetCount.load(std::memory_order_acquire));
        setToneNumber(1 + (juce::jmax(0, program0To127) % maxC), false);
        return;
    }

    if (useCuratedMiMOBank && fastPresetCount > 0)
    {
        const int locked = lockedCategoryId.load(std::memory_order_acquire);
        if (locked > 0)
        {
            for (int i = 0; i < fastCategoryCount; ++i)
            {
                if (fastCategories[static_cast<size_t>(i)].id == locked && fastCategories[static_cast<size_t>(i)].presetCount > 0)
                {
                    setToneNumber(1 + (juce::jmax(0, program0To127) % fastCategories[static_cast<size_t>(i)].presetCount), true);
                    return;
                }
            }
        }
        else if (bank >= 120)
        {
            // Drum Bank Select 128 -> salta a Categoria 12 (Batterie & Percussioni)
            for (int i = 0; i < fastCategoryCount; ++i)
            {
                if (fastCategories[static_cast<size_t>(i)].id == 12 && fastCategories[static_cast<size_t>(i)].presetCount > 0)
                {
                    const int g = fastCategories[static_cast<size_t>(i)].firstGlobalIndex
                                + (juce::jmax(0, program0To127) % fastCategories[static_cast<size_t>(i)].presetCount);
                    setToneNumber(g, true);
                    return;
                }
            }
        }
        else
        {
            setToneNumber(1 + (juce::jmax(0, program0To127) % fastPresetCount), true);
            return;
        }
    }

    setToneNumber(ct200::findToneByMidiProgram(bank, program0To127), true);
}

void SoundFontInstrumentProcessor::setParameter(const juce::String& paramKey, float normalizedValue)
{
    const float norm = juce::jlimit(0.0f, 1.0f, normalizedValue);

    if (paramKey == "vol" || paramKey == "volume" || paramKey == "gain")
    {
        // Il volume finale del nodo e' gia' gestito in modo lineare da NodeAudioProcessor::outputGain
        // (AudioEngine::setModulation applica v * 1.5f). Manteniamo masterGain calibrato per headroom pulito.
        return;
    }

    if (paramKey == "cutoff" || paramKey == "brightness" || paramKey == "tone_freq")
    {
        userTouchedCutoff.store(true, std::memory_order_release);
        macroCutoffHz = 80.0f * std::pow(14000.0f / 80.0f, norm);
        return;
    }

    if (paramKey == "reso" || paramKey == "resonance" || paramKey == "q")
    {
        macroResonance = 0.7f + norm * 3.8f;
        return;
    }

    if (paramKey == "decay" || paramKey == "release")
    {
        decayNormalized = norm;
        macroDecaySec = 0.05f + norm * 4.15f;
        return;
    }

    if (paramKey == "pitch" || paramKey == "tone" || paramKey == "freq")
    {
        customPitchNorm = norm;
        hasCustomPitch = true;
        return;
    }

    if (paramKey == "pitch_bend" || paramKey == "pitchwheel")
    {
        const int wheel14Bit = (std::abs(norm - 0.5f) < 0.002f)
            ? 8192
            : juce::jlimit(0, 16383, juce::roundToInt(norm * 16383.0f));
        currentPitchWheel14Bit.store(wheel14Bit, std::memory_order_release);
        return;
    }

    if (paramKey == "bank" || paramKey == "category")
    {
        if (customUserSf2.load(std::memory_order_acquire) || lockedCategoryId.load(std::memory_order_acquire) > 0)
            return;

        if (useCuratedMiMOBank && fastCategoryCount > 0)
        {
            const int catSlot = juce::jlimit(0, fastCategoryCount - 1, juce::roundToInt(norm * static_cast<float>(fastCategoryCount - 1)));
            const auto& cat = fastCategories[static_cast<size_t>(catSlot)];
            if (cat.id != currentCategoryId.load(std::memory_order_acquire) && cat.presetCount > 0)
            {
                const int localClamped = juce::jlimit(0, cat.presetCount - 1, currentLocalIndex.load(std::memory_order_acquire));
                const int newGlobal = cat.firstGlobalIndex + localClamped;

                std::unique_lock<std::mutex> lock(sfSwapMutex, std::try_to_lock);
                if (lock.owns_lock())
                {
                    const int prevCat = currentCategoryId.load(std::memory_order_acquire);
                    currentCategoryId.store(cat.id, std::memory_order_release);
                    currentLocalIndex.store(localClamped, std::memory_order_release);
                    currentToneNumber.store(newGlobal, std::memory_order_release);
                    switchCategoryHandleLocked(prevCat, cat.id, localClamped);
                    applyTonePresetLocked(false);
                }
            }
            return;
        }
    }

    if (paramKey == "program" || paramKey == "preset")
    {
        if (customUserSf2.load(std::memory_order_acquire))
        {
            const int count = juce::jmax(1, sfPresetCount.load(std::memory_order_acquire));
            const int idx = 1 + juce::jlimit(0, count - 1, juce::roundToInt(norm * static_cast<float>(count - 1)));
            if (idx != currentToneNumber.load(std::memory_order_acquire))
            {
                std::unique_lock<std::mutex> lock(sfSwapMutex, std::try_to_lock);
                if (lock.owns_lock())
                {
                    currentToneNumber.store(idx, std::memory_order_release);
                    applyTonePresetLocked(false);
                }
            }
            return;
        }

        if (useCuratedMiMOBank && fastPresetCount > 0)
        {
            const int locked = lockedCategoryId.load(std::memory_order_acquire);
            int targetCatId = 1;
            int targetLocalIdx = 0;
            int targetToneNum = 1;

            if (locked > 0)
            {
                for (int i = 0; i < fastCategoryCount; ++i)
                {
                    if (fastCategories[static_cast<size_t>(i)].id == locked)
                    {
                        const int cnt = juce::jmax(1, fastCategories[static_cast<size_t>(i)].presetCount);
                        targetLocalIdx = juce::jlimit(0, cnt - 1, juce::roundToInt(norm * static_cast<float>(cnt - 1)));
                        targetCatId = locked;
                        targetToneNum = targetLocalIdx + 1;
                        break;
                    }
                }
            }
            else
            {
                targetToneNum = 1 + juce::jlimit(0, fastPresetCount - 1, juce::roundToInt(norm * static_cast<float>(fastPresetCount - 1)));
                const auto& ps = fastPresets[static_cast<size_t>(targetToneNum - 1)];
                targetCatId = ps.categoryId;
                targetLocalIdx = ps.localIndex;
            }

            if (targetToneNum != currentToneNumber.load(std::memory_order_acquire)
                || targetCatId != currentCategoryId.load(std::memory_order_acquire))
            {
                std::unique_lock<std::mutex> lock(sfSwapMutex, std::try_to_lock);
                if (lock.owns_lock())
                {
                    const int prevCat = currentCategoryId.load(std::memory_order_acquire);
                    currentCategoryId.store(targetCatId, std::memory_order_release);
                    currentLocalIndex.store(targetLocalIdx, std::memory_order_release);
                    currentToneNumber.store(targetToneNum, std::memory_order_release);
                    if (prevCat != targetCatId)
                        switchCategoryHandleLocked(prevCat, targetCatId, targetLocalIdx);
                    applyTonePresetLocked(false);
                }
            }
            return;
        }

        // Legacy CT-S200 DSP fallback
        const int targetTone = 1 + juce::jlimit(0, ct200::kTotalTones - 1,
            juce::roundToInt(norm * static_cast<float>(ct200::kTotalTones - 1)));
        if (targetTone != currentToneNumber.load(std::memory_order_acquire))
        {
            const auto& entry = ct200::findTone(targetTone);
            currentToneNumber.store(targetTone, std::memory_order_release);
            currentCategoryId.store(entry.categoryId, std::memory_order_release);
        }
    }
}

bool SoundFontInstrumentProcessor::isActivePresetDrumKit() const noexcept
{
    if (customUserSf2.load(std::memory_order_acquire))
        return lockedCategoryId.load(std::memory_order_acquire) == 12;

    if (useCuratedMiMOBank && fastPresetCount > 0)
    {
        const int catId = currentCategoryId.load(std::memory_order_acquire);
        const int localIdx = currentLocalIndex.load(std::memory_order_acquire);
        for (int i = 0; i < fastCategoryCount; ++i)
        {
            if (fastCategories[static_cast<size_t>(i)].id == catId)
            {
                const int gIdx = fastCategories[static_cast<size_t>(i)].firstGlobalIndex
                               + juce::jlimit(0, juce::jmax(1, fastCategories[static_cast<size_t>(i)].presetCount) - 1, localIdx);
                return fastPresets[static_cast<size_t>(juce::jlimit(0, fastPresetCount - 1, gIdx - 1))].isDrumKit;
            }
        }
        return catId == 12;
    }

    return ct200::findTone(currentToneNumber.load(std::memory_order_acquire)).isDrumKit;
}

void SoundFontInstrumentProcessor::noteOnVoiceInternal(int midiNote, float velocity, float autoGateSec) noexcept
{
    const int clamped = juce::jlimit(21, 108, midiNote);
    const float vel = juce::jlimit(0.05f, 1.0f, velocity);
    lastTriggeredNote = clamped;

    const bool isDrum = isActivePresetDrumKit();

    // Evita che un Note-Off pendente cancellato tardi uccida una nota appena suonata
    if (clamped < 64)
        pendingNoteOffLow.fetch_and(~(uint64_t(1) << static_cast<uint32_t>(clamped)), std::memory_order_acq_rel);
    else
        pendingNoteOffHigh.fetch_and(~(uint64_t(1) << static_cast<uint32_t>(clamped - 64)), std::memory_order_acq_rel);

    // Guardia anti-doppio trigger sullo stesso blocco audio (es. se cablati sia trigger:* che midi:in su batteria)
    if (isDrum && lastNoteOnBlock[static_cast<size_t>(clamped)] == blockCounter && blockCounter > 0)
        return;
    lastNoteOnBlock[static_cast<size_t>(clamped)] = blockCounter;

    // 1. Percorso primario TinySoundFont reale (.sf2)
    {
        std::unique_lock<std::mutex> sfLock(sfSwapMutex, std::try_to_lock);
        if (sfLock.owns_lock())
        {
            if (tsf* h = getActiveSfHandleLocked())
            {
                if (isDrum && (clamped == 42 || clamped == 44))
                {
                    // Hi-Hat Choke realistico: Closed/Pedal Hat spegne l'Open Hat (46)
                    tsf_channel_note_off(h, 0, 46);
                    sfAutoGateRemainingSec[46] = 0.0f;
                }

                const float sfGateSec = isDrum ? 0.0f : autoGateSec;
                if (sfGateSec > 0.0f && sfAutoGateRemainingSec[static_cast<size_t>(clamped)] > 0.0f)
                    tsf_channel_note_off(h, 0, clamped);
                tsf_channel_note_on(h, 0, clamped, vel);
                // Fix critico: gestisce autoGateSec su campioni melodici loopati; one-shot naturali per i kit Drum
                sfAutoGateRemainingSec[static_cast<size_t>(clamped)] = sfGateSec > 0.0f ? sfGateSec : 0.0f;
                return;
            }
        }
    }

    // 2. Fallback sintetizzatore DSP CT-S200
    const auto& entry = ct200::findTone(currentToneNumber.load(std::memory_order_acquire));
    if (entry.isDrumKit)
    {
        drumKit.setKitIndex(juce::jlimit(0, 5, entry.toneNumber - 395));
        drumKit.setControls(macroCutoffHz, juce::jlimit(0.25f, 3.0f, macroDecaySec / 1.15f));
        drumKit.triggerMidiNote(clamped, vel);
        return;
    }

    int freeIdx = -1;
    int oldestIdx = 0;
    float maxAge = -1.0f;
    for (int i = 0; i < kMaxPolyphony; ++i)
    {
        const auto& v = voices[static_cast<size_t>(i)];
        if (!v.isActive())
        {
            freeIdx = i;
            break;
        }
        if (v.getAge() > maxAge)
        {
            maxAge = v.getAge();
            oldestIdx = i;
        }
    }
    const int targetIdx = (freeIdx >= 0) ? freeIdx : oldestIdx;
    voices[static_cast<size_t>(targetIdx)].noteOn(
        clamped, vel, entry, sr,
        macroCutoffHz, macroDecaySec, macroResonance, timbreMorph,
        rngState, autoGateSec > 0.0f ? autoGateSec : -1.0f);
}

void SoundFontInstrumentProcessor::trigger(int subVoice, float velocity) noexcept
{
    static constexpr int kSubNotes[8] = { 60, 64, 67, 72, 48, 52, 55, 62 };
    int midiNote = kSubNotes[juce::jlimit(0, 7, subVoice)];

    if (hasCustomPitch)
    {
        midiNote = juce::jlimit(24, 96, static_cast<int>(std::round(36.0f + customPitchNorm * 48.0f)));
        hasCustomPitch = false;
    }

    const bool isDrum = isActivePresetDrumKit();

    if (isDrum)
    {
        // Mappa unificata MiMO: 0=Kick, 1=Snare, 2=ClosedHat, 3=Tom/Perc, 4=Clap, 5=OpenHat, 6=Crash, 7=Ride
        static constexpr int kDrumSubMap[8] = { 36, 38, 42, 48, 39, 46, 49, 51 };
        midiNote = kDrumSubMap[juce::jlimit(0, 7, subVoice)];
    }

    const float gateSec = isDrum ? 0.0f : juce::jlimit(0.24f, 0.90f, macroDecaySec * 0.28f);
    noteOnVoiceInternal(midiNote, velocity, gateSec);
}

void SoundFontInstrumentProcessor::noteOff() noexcept
{
    {
        std::unique_lock<std::mutex> sfLock(sfSwapMutex, std::try_to_lock);
        if (sfLock.owns_lock())
        {
            if (tsf* h = getActiveSfHandleLocked())
                tsf_channel_note_off_all(h, 0);
            sfAutoGateRemainingSec.fill(0.0f);
            pendingNoteOffLow.store(0u, std::memory_order_release);
            pendingNoteOffHigh.store(0u, std::memory_order_release);
            pendingPanicAll.store(false, std::memory_order_release);
        }
        else
        {
            pendingPanicAll.store(true, std::memory_order_release);
        }
    }

    for (auto& v : voices)
        v.noteOffVoice();
}

void SoundFontInstrumentProcessor::allNotesOffPanic() noexcept
{
    {
        std::unique_lock<std::mutex> sfLock(sfSwapMutex, std::try_to_lock);
        if (sfLock.owns_lock())
        {
            if (tsf* h = getActiveSfHandleLocked())
                tsf_channel_sounds_off_all(h, 0);
            sfAutoGateRemainingSec.fill(0.0f);
            pendingNoteOffLow.store(0u, std::memory_order_release);
            pendingNoteOffHigh.store(0u, std::memory_order_release);
            pendingPanicAll.store(false, std::memory_order_release);
        }
        else
        {
            pendingPanicAll.store(true, std::memory_order_release);
        }
    }

    for (auto& v : voices)
        v.noteOffVoice();
    drumKit.reset(sr);
}

void SoundFontInstrumentProcessor::triggerMidiNote(int midiNote, float velocity) noexcept
{
    noteOnVoiceInternal(midiNote, velocity, 0.0f);
}

void SoundFontInstrumentProcessor::releaseMidiNote(int midiNote) noexcept
{
    // I kit di batteria suonano one-shot naturali: il Note-Off breve dei sequencer non deve tagliare piatti/808/tom.
    // Lo Stop/Panic del trasporto usa allNotesOffPanic()/noteOff() per silenziarli in modo pulito.
    if (isActivePresetDrumKit())
        return;

    const int clamped = juce::jlimit(21, 108, midiNote);

    {
        std::unique_lock<std::mutex> sfLock(sfSwapMutex, std::try_to_lock);
        if (sfLock.owns_lock())
        {
            sfAutoGateRemainingSec[static_cast<size_t>(clamped)] = 0.0f;
            if (tsf* h = getActiveSfHandleLocked())
                tsf_channel_note_off(h, 0, clamped);
        }
        else
        {
            if (clamped < 64)
                pendingNoteOffLow.fetch_or(uint64_t(1) << static_cast<uint32_t>(clamped), std::memory_order_acq_rel);
            else
                pendingNoteOffHigh.fetch_or(uint64_t(1) << static_cast<uint32_t>(clamped - 64), std::memory_order_acq_rel);
        }
    }

    for (auto& v : voices)
    {
        if (v.isActive() && v.getMidiNote() == clamped)
            v.noteOffVoice();
    }
}

void SoundFontInstrumentProcessor::setTargetMidiNote(int midiNote) noexcept
{
    lastTriggeredNote = juce::jlimit(21, 108, midiNote);
}

uint32_t SoundFontInstrumentProcessor::nextRand(uint32_t& state) noexcept
{
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return state;
}

void SoundFontInstrumentProcessor::processBlock(float* left, float* right, int numSamples) noexcept
{
    if (numSamples <= 0)
        return;

    ++blockCounter;
    std::fill(left, left + numSamples, 0.0f);
    std::fill(right, right + numSamples, 0.0f);

    bool renderedViaSf2 = false;
    {
        std::unique_lock<std::mutex> sfLock(sfSwapMutex, std::try_to_lock);
        if (sfLock.owns_lock())
        {
            if (tsf* activeHandle = getActiveSfHandleLocked())
            {
                renderedViaSf2 = true;

                // Drena eventuale panic o note-off accodati durante cambio preset (zero note appese)
                if (pendingPanicAll.exchange(false, std::memory_order_acq_rel))
                {
                    tsf_channel_note_off_all(activeHandle, 0);
                    sfAutoGateRemainingSec.fill(0.0f);
                    pendingNoteOffLow.store(0u, std::memory_order_release);
                    pendingNoteOffHigh.store(0u, std::memory_order_release);
                }
                else
                {
                    const uint64_t lo = pendingNoteOffLow.exchange(0u, std::memory_order_acq_rel);
                    const uint64_t hi = pendingNoteOffHigh.exchange(0u, std::memory_order_acq_rel);
                    if (lo != 0u)
                    {
                        for (int k = 21; k < 64; ++k)
                            if ((lo & (uint64_t(1) << static_cast<uint32_t>(k))) != 0u)
                            {
                                sfAutoGateRemainingSec[static_cast<size_t>(k)] = 0.0f;
                                tsf_channel_note_off(activeHandle, 0, k);
                            }
                    }
                    if (hi != 0u)
                    {
                        for (int k = 64; k <= 108; ++k)
                            if ((hi & (uint64_t(1) << static_cast<uint32_t>(k - 64))) != 0u)
                            {
                                sfAutoGateRemainingSec[static_cast<size_t>(k)] = 0.0f;
                                tsf_channel_note_off(activeHandle, 0, k);
                            }
                    }
                }

                const int targetPitchWheel = currentPitchWheel14Bit.load(std::memory_order_acquire);
                if (targetPitchWheel != appliedPitchWheel14Bit)
                {
                    tsf_channel_set_pitchwheel(activeHandle, 0, targetPitchWheel);
                    appliedPitchWheel14Bit = targetPitchWheel;
                }

                // Avanza timer auto-gate per trigger one-shot (evita note loopate bloccate all'infinito)
                const float dtSec = static_cast<float>(numSamples) / static_cast<float>(sr > 1000.0 ? sr : 48000.0);
                for (int k = 21; k <= 108; ++k)
                {
                    float& rem = sfAutoGateRemainingSec[static_cast<size_t>(k)];
                    if (rem > 0.0f)
                    {
                        rem -= dtSec;
                        if (rem <= 0.0f)
                        {
                            rem = 0.0f;
                            tsf_channel_note_off(activeHandle, 0, k);
                        }
                    }
                }

                int done = 0;
                while (done < numSamples)
                {
                    const int chunk = juce::jmin(1024, numSamples - done);
                    tsf_render_float(activeHandle, sfWorkBuffer.data(), chunk, 0);
                    for (int s = 0; s < chunk; ++s)
                    {
                        left[done + s]  += sfWorkBuffer[static_cast<size_t>(s * 2)];
                        right[done + s] += sfWorkBuffer[static_cast<size_t>(s * 2 + 1)];
                    }
                    done += chunk;
                }
            }
        }
    }

    if (renderedViaSf2)
    {
        // Applica filtro SVF solo se l'utente chiude il Cutoff sotto i 13.2 kHz
        const bool applyFilter = (macroCutoffHz < 13200.0f);
        const float maxCut = static_cast<float>(sr * 0.44);
        const float cut = juce::jlimit(60.0f, maxCut, macroCutoffHz);
        if (applyFilter)
        {
            filterL.setParameters(cut, juce::jlimit(0.6f, 4.2f, macroResonance), SVF_ZDF::Mode::LowPass);
            filterR.setParameters(cut, juce::jlimit(0.6f, 4.2f, macroResonance), SVF_ZDF::Mode::LowPass);
        }

        const float gain = masterGain * 1.15f;
        for (int s = 0; s < numSamples; ++s)
        {
            float sl = left[s];
            float srOut = right[s];
            if (applyFilter)
            {
                sl = filterL.process(sl);
                srOut = filterR.process(srOut);
            }
            left[s]  = softClipTanh(sl * gain);
            right[s] = softClipTanh(srOut * gain);
        }
        return;
    }

    // Fallback DSP sintetizzatore (usato solo se nessun .sf2 e' disponibile)
    const int toneNum = currentToneNumber.load(std::memory_order_acquire);
    const auto& entry = ct200::findTone(toneNum);
    if (entry.isDrumKit)
        drumKit.setControls(macroCutoffHz, juce::jlimit(0.25f, 3.0f, macroDecaySec / 1.15f));

    const float g = masterGain * 0.90f;
    for (int s = 0; s < numSamples; ++s)
    {
        float mixL = 0.0f;
        float mixR = 0.0f;
        drumKit.renderSample(mixL, mixR);
        for (auto& v : voices)
        {
            if (v.isActive())
                v.renderSample(entry, sr, macroCutoffHz, macroDecaySec, macroResonance, timbreMorph, mixL, mixR, rngState);
        }
        left[s]  = softClipTanh(mixL * g);
        right[s] = softClipTanh(mixR * g);
    }
}

} // namespace mimo::dsp
