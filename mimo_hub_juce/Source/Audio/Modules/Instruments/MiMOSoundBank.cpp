#include "MiMOSoundBank.h"
#include "../../../../libs/TinySoundFont/tsf.h"

#include <algorithm>
#include <map>

namespace mimo::dsp
{

namespace
{
    std::mutex gBankSingletonMutex;
    std::unique_ptr<MiMOSoundBank> gBankInstance;
    bool gBankWasShutdown = false;

    struct FallbackCategoryMeta
    {
        int id;
        const char* catalogId;
        const char* name;
        const char* shortName;
        const char* subtitle;
    };

    static const FallbackCategoryMeta kDefaultCategoryMeta[] = {
        {  1, "ins-cat-01", "Piano",                "Piano",   "Steinway B, Kawai, Osiris, Knight, Yamaha, Uprights" },
        {  2, "ins-cat-02", "Electric Keys & Harpsi", "E-Keys", "TX81Z FM, Rhodes, Wurly DX, Clavinet, Harpsichords" },
        {  3, "ins-cat-03", "Mallets, Bells & Glass", "Mallets", "Marimba, Vibraphone, Handpan Hang, Wine Glasses, Chimes" },
        {  4, "ins-cat-04", "Organs & Reed Keys",   "Organs",  "Pipe Organ, Renaissance, Hammond, Accordion, Harmonica" },
        {  5, "ins-cat-05", "Guitars, Harp & Plucked", "Guitars", "Classical, Electric, Concert Harp, Folk Harp, Ukulele, Ganjo" },
        {  6, "ins-cat-06", "Bass Acoustic & Synth", "Bass",   "Double Bass Pizz/Arco, Electric, Lately TX81Z, Growly, Synth" },
        {  7, "ins-cat-07", "Strings & Vocal Choir", "Strings", "Solo Cello, Violin, Orchestral Ensemble, Synth Strings, Choirs" },
        {  8, "ins-cat-08", "Brass, Sax & Winds",   "Winds",   "Tenor Sax, BearSax, War Tuba, Baroque Recorders, Trumpet" },
        {  9, "ins-cat-09", "World & Ethnic",       "World",   "Erhu, Cithara Barbarica, Dan Tranh, Kalimba, Mbira, Didgeridoo" },
        { 10, "ins-cat-10", "Synth Leads & Brass",  "Leads",   "Square, Fifths, Calliope, Synth Brass, Cowsynth, Polysynth" },
        { 11, "ins-cat-11", "Synth Pads & Atmos",   "Pads",    "Sweep, Crystal, Bowed, Choir, New Age, Space & Atmosphere" },
        { 12, "ins-cat-12", "Drums & Percussion",   "Drums",   "Studio Kits, TR-808, Electro, Unruly Kit, VCSL Perc, Timpani" },
        { 13, "ins-cat-13", "Experimental Acoustic", "Exp-Ac", "Anvil, Brake Drum, Flexatone, Ocean Drum, Bowed Vibes, Scary Piano" },
        { 14, "ins-cat-14", "Experimental Synth & FX", "Exp-Syn", "String Cyborgs, Caveman Cosmonaut, Squidpipes, Error Glitch, Sci-Fi" },
    };

    const FallbackCategoryMeta* findFallbackMeta(int catId) noexcept
    {
        for (const auto& m : kDefaultCategoryMeta)
            if (m.id == catId)
                return &m;
        return nullptr;
    }
}

MiMOSoundBank& MiMOSoundBank::instance()
{
    std::lock_guard<std::mutex> lock(gBankSingletonMutex);
    if (!gBankInstance)
    {
        gBankWasShutdown = false;
        gBankInstance.reset(new MiMOSoundBank());
    }
    return *gBankInstance;
}

void MiMOSoundBank::shutdown() noexcept
{
    std::unique_ptr<MiMOSoundBank> doomed;
    {
        std::lock_guard<std::mutex> lock(gBankSingletonMutex);
        gBankWasShutdown = true;
        doomed = std::move(gBankInstance);
    }
    doomed.reset();
}

MiMOSoundBank::MiMOSoundBank()
{
    scanDirectoryInternal();
}

MiMOSoundBank::~MiMOSoundBank()
{
    isShuttingDown.store(true, std::memory_order_release);
    if (preloaderThread != nullptr)
    {
        preloaderThread->signalThreadShouldExit();
        preloaderThread->stopThread(3000);
        preloaderThread.reset();
    }

    std::lock_guard<std::mutex> lock(cacheMutex);
    for (auto*& h : masterHandles)
    {
        if (h != nullptr)
        {
            tsf_close(h);
            h = nullptr;
        }
    }
    cachedMask.store(0, std::memory_order_release);
}

void MiMOSoundBank::rescanIfNeeded()
{
    if (!isAvailable())
        scanDirectoryInternal();
}

juce::File MiMOSoundBank::locateSoundfontsDirectory() const
{
    std::vector<juce::File> candidates;

    const auto exeDir = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
    candidates.push_back(exeDir.getChildFile("Resources").getChildFile("soundfonts"));
    candidates.push_back(exeDir.getParentDirectory().getChildFile("Resources").getChildFile("soundfonts"));

    const auto cwd = juce::File::getCurrentWorkingDirectory();
    candidates.push_back(cwd.getChildFile("Resources").getChildFile("soundfonts"));
    candidates.push_back(cwd.getChildFile("mimo_hub_juce").getChildFile("Resources").getChildFile("soundfonts"));

    // Risale le cartelle dall'eseguibile fino alla root repo (utile in build_vs/.../Release)
    auto probe = exeDir;
    for (int depth = 0; depth < 6; ++depth)
    {
        candidates.push_back(probe.getChildFile("Resources").getChildFile("soundfonts"));
        candidates.push_back(probe.getChildFile("mimo_hub_juce").getChildFile("Resources").getChildFile("soundfonts"));
        probe = probe.getParentDirectory();
    }

    const auto localApp = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory);
    candidates.push_back(localApp.getChildFile("MiMOHub").getChildFile("Resources").getChildFile("soundfonts"));
    candidates.push_back(juce::File::getSpecialLocation(juce::File::userHomeDirectory)
                             .getChildFile("AppData").getChildFile("Local")
                             .getChildFile("MiMOHub").getChildFile("Resources").getChildFile("soundfonts"));

    candidates.push_back(juce::File("H:/Il mio Drive/5. Programmazione MIMO/MiMO_Project/mimo_hub_juce/Resources/soundfonts"));

    for (const auto& dir : candidates)
    {
        if (dir.isDirectory())
        {
            auto sf2s = dir.findChildFiles(juce::File::findFiles, false, "*.sf2");
            if (!sf2s.isEmpty())
                return dir;
        }
    }
    return {};
}

void MiMOSoundBank::computeDefaultEnvelope(int categoryId, bool isDrumKit, const juce::String& presetName,
                                           float& outCutoffHz, float& outDecaySec) noexcept
{
    if (isDrumKit || categoryId == 12)
    {
        outCutoffHz = 13500.0f;
        outDecaySec = 1.35f;
        return;
    }

    switch (categoryId)
    {
        case 1:  outCutoffHz = 9500.0f;  outDecaySec = 2.00f; break; // Piano
        case 2:  outCutoffHz = 10200.0f; outDecaySec = 1.65f; break; // Electric Keys
        case 3:  outCutoffHz = 11800.0f; outDecaySec = 1.60f; break; // Mallets & Bells
        case 4:  outCutoffHz = 8800.0f;  outDecaySec = 1.90f; break; // Organs & Reed
        case 5:  outCutoffHz = 10200.0f; outDecaySec = 1.55f; break; // Guitars & Harp
        case 6:  outCutoffHz = 4400.0f;  outDecaySec = 0.95f; break; // Bass
        case 7:  outCutoffHz = 8200.0f;  outDecaySec = 2.20f; break; // Strings & Choir
        case 8:  outCutoffHz = 8600.0f;  outDecaySec = 1.30f; break; // Brass & Winds
        case 9:  outCutoffHz = 10000.0f; outDecaySec = 1.50f; break; // World & Ethnic
        case 10: outCutoffHz = 11200.0f; outDecaySec = 1.25f; break; // Synth Leads
        case 11: outCutoffHz = 6800.0f;  outDecaySec = 2.85f; break; // Synth Pads
        case 13: outCutoffHz = 12200.0f; outDecaySec = 1.85f; break; // Experimental Acoustic
        case 14: outCutoffHz = 12400.0f; outDecaySec = 1.80f; break; // Experimental Synth
        default: outCutoffHz = 10500.0f; outDecaySec = 1.65f; break;
    }

    if (presetName.containsIgnoreCase("Pluck") || presetName.containsIgnoreCase("Clavi")
        || presetName.containsIgnoreCase("Xylo") || presetName.containsIgnoreCase("Harpsi"))
        outDecaySec = juce::jmin(outDecaySec, 1.05f);
    else if (presetName.containsIgnoreCase("Pad") || presetName.containsIgnoreCase("Atmos")
             || presetName.containsIgnoreCase("Pipe Organ") || presetName.containsIgnoreCase("Glass"))
        outDecaySec = juce::jmax(outDecaySec, 2.45f);
}

void MiMOSoundBank::scanDirectoryInternal()
{
    std::lock_guard<std::mutex> lock(metadataMutex);

    categories.clear();
    flatGlobalPresets.clear();
    totalPresets = 0;

    soundfontsDir = locateSoundfontsDirectory();
    if (!soundfontsDir.isDirectory())
        return;

    std::map<juce::String, bool> manifestCoveredFiles;

    // 1. Legge mimo_soundbank_manifest.json se presente (istantaneo, 0 blob PCM caricati all'avvio)
    const auto manifestFile = soundfontsDir.getChildFile("mimo_soundbank_manifest.json");
    if (manifestFile.existsAsFile())
    {
        const auto parsed = juce::JSON::parse(manifestFile);
        if (auto* root = parsed.getDynamicObject())
        {
            if (auto* catArr = root->getProperty("categories").getArray())
            {
                for (const auto& itemVar : *catArr)
                {
                    auto* cObj = itemVar.getDynamicObject();
                    if (cObj == nullptr)
                        continue;

                    const juce::String fname = cObj->getProperty("filename").toString();
                    const auto sf2 = soundfontsDir.getChildFile(fname);
                    if (!sf2.existsAsFile())
                        continue;

                    SoundBankCategory cat;
                    cat.id = static_cast<int>(cObj->getProperty("id"));
                    if (cat.id <= 0)
                        cat.id = static_cast<int>(categories.size()) + 1;
                    cat.catalogId = "ins-cat-" + juce::String(cat.id).paddedLeft('0', 2);
                    cat.filename = fname;
                    cat.sf2File = sf2;
                    cat.name = cObj->getProperty("name").toString();
                    cat.shortName = cObj->getProperty("shortName").toString();
                    cat.subtitle = cObj->getProperty("subtitle").toString();

                    if (const auto* fb = findFallbackMeta(cat.id))
                    {
                        if (cat.name.isEmpty()) cat.name = fb->name;
                        if (cat.shortName.isEmpty()) cat.shortName = fb->shortName;
                        if (cat.subtitle.isEmpty()) cat.subtitle = fb->subtitle;
                    }

                    if (auto* pArr = cObj->getProperty("presets").getArray())
                    {
                        for (const auto& pVar : *pArr)
                        {
                            auto* pObj = pVar.getDynamicObject();
                            if (pObj == nullptr)
                                continue;

                            SoundBankPreset pr;
                            pr.categoryId = cat.id;
                            pr.localIndex = static_cast<int>(cat.presets.size());
                            pr.bank = static_cast<int>(pObj->getProperty("bank"));
                            pr.program = static_cast<int>(pObj->getProperty("program"));
                            pr.sf2Name = pObj->getProperty("name").toString();
                            pr.displayName = pObj->getProperty("displayName").toString();
                            if (pr.displayName.isEmpty())
                                pr.displayName = pr.sf2Name;
                            pr.license = pObj->getProperty("license").toString();
                            pr.author = pObj->getProperty("author").toString();
                            pr.sourceDesc = pObj->getProperty("source").toString();
                            pr.isDrumKit = static_cast<bool>(pObj->getProperty("isDrumKit"));
                            computeDefaultEnvelope(cat.id, pr.isDrumKit, pr.displayName,
                                                   pr.defaultCutoffHz, pr.defaultDecaySec);
                            cat.presets.push_back(std::move(pr));
                        }
                    }

                    if (!cat.presets.empty())
                    {
                        manifestCoveredFiles[fname.toLowerCase()] = true;
                        categories.push_back(std::move(cat));
                    }
                }
            }
        }
    }

    // 2. Scansiona eventuali file .sf2 extra non presenti nel manifest
    auto sf2Files = soundfontsDir.findChildFiles(juce::File::findFiles, false, "*.sf2");
    sf2Files.sort();
    for (const auto& f : sf2Files)
    {
        if (manifestCoveredFiles.count(f.getFileName().toLowerCase()) > 0)
            continue;
        if (static_cast<int>(categories.size()) >= kMaxCategories - 1)
            break;

        tsf* probe = tsf_load_filename(f.getFullPathName().toRawUTF8());
        if (probe == nullptr)
            continue;

        const int cnt = tsf_get_presetcount(probe);
        if (cnt > 0)
        {
            SoundBankCategory cat;
            int parsedId = f.getFileNameWithoutExtension().upToFirstOccurrenceOf("_", false, false).getIntValue();
            if (parsedId <= 0)
                parsedId = static_cast<int>(categories.size()) + 1;
            while (findCategory(parsedId) != nullptr && parsedId < kMaxCategories)
                ++parsedId;

            cat.id = parsedId;
            cat.catalogId = "ins-cat-" + juce::String(cat.id).paddedLeft('0', 2);
            cat.filename = f.getFileName();
            cat.sf2File = f;
            cat.name = f.getFileNameWithoutExtension().replaceCharacter('_', ' ');
            cat.shortName = cat.name.substring(0, 12);
            cat.subtitle = "Custom / Extra SoundFont2 Bank";

            if (const auto* fb = findFallbackMeta(cat.id))
            {
                cat.name = fb->name;
                cat.shortName = fb->shortName;
                cat.subtitle = fb->subtitle;
            }

            for (int i = 0; i < cnt; ++i)
            {
                SoundBankPreset pr;
                pr.categoryId = cat.id;
                pr.localIndex = i;
                pr.bank = 0;
                pr.program = i;
                const char* rawName = tsf_get_presetname(probe, i);
                pr.sf2Name = rawName != nullptr ? juce::String(rawName) : ("Preset " + juce::String(i + 1));
                pr.displayName = pr.sf2Name;
                pr.license = "User SF2";
                pr.isDrumKit = (cat.id == 12) || pr.displayName.containsIgnoreCase("kit")
                               || pr.displayName.containsIgnoreCase("drum");
                computeDefaultEnvelope(cat.id, pr.isDrumKit, pr.displayName,
                                       pr.defaultCutoffHz, pr.defaultDecaySec);
                cat.presets.push_back(std::move(pr));
            }
            categories.push_back(std::move(cat));
        }
        tsf_close(probe);
    }

    std::sort(categories.begin(), categories.end(),
              [](const SoundBankCategory& a, const SoundBankCategory& b) { return a.id < b.id; });

    // Assegna gli indici globali 1..N contigui in tutte le categorie
    int runningGlobal = 1;
    for (auto& cat : categories)
    {
        cat.firstGlobalIndex = runningGlobal;
        for (auto& pr : cat.presets)
        {
            pr.globalIndex = runningGlobal++;
            flatGlobalPresets.push_back(pr);
        }
    }
    totalPresets = static_cast<int>(flatGlobalPresets.size());
}

const SoundBankCategory* MiMOSoundBank::findCategory(int categoryId) const noexcept
{
    for (const auto& c : categories)
        if (c.id == categoryId)
            return &c;
    return nullptr;
}

const SoundBankCategory* MiMOSoundBank::findCategoryByCatalogId(const juce::String& nodeOrCatalogId) const noexcept
{
    const int catId = resolveCatalogCategoryId(nodeOrCatalogId);
    if (catId <= 0)
        return nullptr;
    return findCategory(catId);
}

const SoundBankPreset* MiMOSoundBank::findGlobalPreset(int globalIndex1Based) const noexcept
{
    if (flatGlobalPresets.empty())
        return nullptr;
    const int clamped = juce::jlimit(1, static_cast<int>(flatGlobalPresets.size()), globalIndex1Based);
    return &flatGlobalPresets[static_cast<size_t>(clamped - 1)];
}

const SoundBankPreset* MiMOSoundBank::findCategoryPreset(int categoryId, int localIndex0Based) const noexcept
{
    const auto* cat = findCategory(categoryId);
    if (cat == nullptr || cat->presets.empty())
        return nullptr;
    const int clamped = juce::jlimit(0, static_cast<int>(cat->presets.size()) - 1, localIndex0Based);
    return &cat->presets[static_cast<size_t>(clamped)];
}

int MiMOSoundBank::toGlobalIndex(int categoryId, int localIndex0Based) const noexcept
{
    if (const auto* pr = findCategoryPreset(categoryId, localIndex0Based))
        return pr->globalIndex;
    return 1;
}

int MiMOSoundBank::toLocalIndex(int categoryId, int globalIndex1Based) const noexcept
{
    const auto* cat = findCategory(categoryId);
    if (cat == nullptr || cat->presets.empty())
        return 0;
    const int local = globalIndex1Based - cat->firstGlobalIndex;
    if (local >= 0 && local < static_cast<int>(cat->presets.size()))
        return local;
    return juce::jlimit(0, static_cast<int>(cat->presets.size()) - 1, globalIndex1Based - 1);
}

int MiMOSoundBank::resolveCatalogCategoryId(const juce::String& nodeIdOrCatalogId) const noexcept
{
    const auto lower = nodeIdOrCatalogId.toLowerCase();
    if (lower.contains("ins-bank-all") || lower.contains("all-sound-bank"))
        return 0;

    if (lower.startsWith("ins-cat-"))
    {
        const auto rest = lower.substring(8);
        const auto numStr = rest.upToFirstOccurrenceOf("-", false, false);
        const int parsed = numStr.getIntValue();
        if (parsed > 0 && findCategory(parsed) != nullptr)
            return parsed;
    }

    // Legacy CT-S200 catalog IDs -> mappa su categoria piu' vicina
    if (lower.startsWith("ins-ct-"))
    {
        const int ctTone = lower.substring(7).upToFirstOccurrenceOf("-", false, false).getIntValue();
        int catId = 1, localIdx = 0;
        mapLegacyTone(ctTone, catId, localIdx);
        return catId;
    }

    return 0;
}

void MiMOSoundBank::mapLegacyTone(int legacyCtTone, int& outCatId, int& outLocalIdx) const noexcept
{
    outLocalIdx = 0;
    if (legacyCtTone <= 20)       outCatId = 1;
    else if (legacyCtTone <= 40)  outCatId = 2;
    else if (legacyCtTone <= 70)  outCatId = 3;
    else if (legacyCtTone <= 100) outCatId = 4;
    else if (legacyCtTone <= 130) outCatId = 5;
    else if (legacyCtTone <= 154) outCatId = 6;
    else if (legacyCtTone <= 184) outCatId = 7;
    else if (legacyCtTone <= 202) outCatId = 8;
    else if (legacyCtTone <= 242) outCatId = 11;
    else if (legacyCtTone <= 266) outCatId = 9;
    else if (legacyCtTone <= 346) outCatId = 1;
    else if (legacyCtTone <= 354) outCatId = 10;
    else if (legacyCtTone <= 370) outCatId = 11;
    else if (legacyCtTone <= 394) outCatId = 14;
    else if (legacyCtTone <= 400) outCatId = 12;
    else                          outCatId = 10;

    if (findCategory(outCatId) == nullptr && !categories.empty())
        outCatId = categories.front().id;
}

tsf* MiMOSoundBank::acquireCategoryCopy(int categoryId, double sampleRate)
{
    if (isShuttingDown.load(std::memory_order_acquire))
        return nullptr;

    const auto* cat = findCategory(categoryId);
    if (cat == nullptr || !cat->sf2File.existsAsFile() || categoryId <= 0 || categoryId >= kMaxCategories)
        return nullptr;

    tsf* copy = nullptr;
    {
        std::lock_guard<std::mutex> lock(cacheMutex);
        if (isShuttingDown.load(std::memory_order_acquire))
            return nullptr;

        tsf*& master = masterHandles[static_cast<size_t>(categoryId)];
        if (master == nullptr)
        {
            master = tsf_load_filename(cat->sf2File.getFullPathName().toRawUTF8());
            if (master != nullptr)
            {
                const uint32_t bit = (categoryId < 31) ? (1u << static_cast<uint32_t>(categoryId)) : 0u;
                cachedMask.fetch_or(bit, std::memory_order_release);
            }
        }
        if (master != nullptr)
            copy = tsf_copy(master);
    }

    if (copy != nullptr)
    {
        const int sr = static_cast<int>(juce::jlimit(22050.0, 192000.0, sampleRate > 1000.0 ? sampleRate : 48000.0));
        tsf_set_output(copy, TSF_STEREO_INTERLEAVED, sr, 0.0f);
        tsf_set_max_voices(copy, 48);
        tsf_channel_set_presetindex(copy, 0, 0);
        tsf_channel_set_volume(copy, 0, 1.0f);
        tsf_channel_set_pan(copy, 0, 0.5f);
    }

    return copy;
}

bool MiMOSoundBank::isCategoryCached(int categoryId) const noexcept
{
    if (categoryId <= 0 || categoryId >= 31)
        return false;
    return (cachedMask.load(std::memory_order_acquire) & (1u << static_cast<uint32_t>(categoryId))) != 0u;
}

void MiMOSoundBank::startBackgroundPreloadAll(double sampleRate)
{
    if (isShuttingDown.load(std::memory_order_acquire) || categories.empty())
        return;

    std::lock_guard<std::mutex> lock(metadataMutex);
    if (preloaderThread == nullptr)
        preloaderThread = std::make_unique<PreloaderThread>(*this);
    preloaderThread->targetSampleRate.store(sampleRate > 1000.0 ? sampleRate : 48000.0, std::memory_order_release);
    if (!preloaderThread->isThreadRunning())
        preloaderThread->startThread(juce::Thread::Priority::background);
}

void MiMOSoundBank::PreloaderThread::run()
{
    std::vector<int> ids;
    {
        std::lock_guard<std::mutex> lock(owner.metadataMutex);
        for (const auto& c : owner.categories)
            ids.push_back(c.id);
    }

    const double sr = targetSampleRate.load(std::memory_order_acquire);
    for (int id : ids)
    {
        if (threadShouldExit() || owner.isShuttingDown.load(std::memory_order_acquire))
            break;
        if (owner.isCategoryCached(id))
            continue;

        // Carica l'istanza master una volta nella cache condivisa e rilascia subito la copia di test
        if (tsf* tmp = owner.acquireCategoryCopy(id, sr))
            tsf_close(tmp);
    }
}

} // namespace mimo::dsp
