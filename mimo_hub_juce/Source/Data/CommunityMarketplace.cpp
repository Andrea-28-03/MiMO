#include "CommunityMarketplace.h"
#include "MimoPackManager.h"
#include <juce_events/juce_events.h>
#include <map>

namespace mimo::data
{

// ============================================================================
// Worker asincrono opzionale per aggiornamento catalogo remoto via HTTPS
// ============================================================================
class CommunityMarketplace::RefreshWorker : public juce::Thread
{
public:
    RefreshWorker(CommunityMarketplace& ownerRef,
                  std::shared_ptr<std::atomic<bool>> token,
                  const juce::String& urlToFetch)
        : juce::Thread("MiMO Community Sync"),
          owner(ownerRef),
          alive(std::move(token)),
          feedUrl(urlToFetch)
    {
    }

    void run() override
    {
        juce::String downloadedJson;
        bool remoteAttempted = feedUrl.startsWithIgnoreCase("https://");
        bool remoteOk = false;
        juce::String remoteError;

        if (remoteAttempted && !threadShouldExit())
        {
            juce::URL url(feedUrl);
            auto opts = juce::URL::InputStreamOptions(juce::URL::ParameterHandling::inAddress)
                            .withConnectionTimeoutMs(3500);
            if (auto stream = url.createInputStream(opts))
            {
                downloadedJson = stream->readEntireStreamAsString();
                if (downloadedJson.trim().startsWith("{"))
                {
                    auto parsed = juce::JSON::parse(downloadedJson);
                    if (auto* obj = parsed.getDynamicObject())
                    {
                        if (obj->getProperty("entries").isArray())
                            remoteOk = true;
                        else
                            remoteError = "Manifest JSON remoto privo di campo 'entries'.";
                    }
                    else
                    {
                        remoteError = "Risposta remota non valida (JSON malformato).";
                    }
                }
                else
                {
                    remoteError = "Contenuto remoto vuoto o non JSON.";
                }
            }
            else
            {
                remoteError = "Host remoto non raggiungibile (uso cache locale).";
            }
        }

        if (threadShouldExit() || !alive || !alive->load(std::memory_order_acquire))
            return;

        auto aliveCopy = alive;
        CommunityMarketplace* ptr = &owner;
        juce::MessageManager::callAsync([aliveCopy, ptr, remoteAttempted, remoteOk, downloadedJson, remoteError]()
        {
            if (!aliveCopy || !aliveCopy->load(std::memory_order_acquire))
                return;

            {
                std::lock_guard<std::mutex> lock(ptr->dataLock);
                if (remoteAttempted && remoteOk)
                {
                    ptr->cachedRemoteJsonText = downloadedJson;
                    ptr->loadCatalogJsonLocked(downloadedJson, true);
                    ptr->syncStatus.store(MarketplaceSyncStatus::LocalReady, std::memory_order_release);
                    ptr->syncStatusText = "Indice remoto sincronizzato";
                }
                else
                {
                    ptr->loadCatalogJsonLocked({}, false);
                    if (remoteAttempted && !remoteOk)
                    {
                        ptr->syncStatus.store(MarketplaceSyncStatus::OfflineFallback, std::memory_order_release);
                        ptr->syncStatusText = remoteError.isNotEmpty()
                                                ? remoteError
                                                : "Modalita offline: attivo catalogo locale";
                    }
                    else
                    {
                        ptr->syncStatus.store(MarketplaceSyncStatus::LocalReady, std::memory_order_release);
                        ptr->syncStatusText = "Catalogo Locale + Pack verificati";
                    }
                }

                ptr->scanLocalPacksLocked();
                ptr->buildScannedVst3Locked();
                ptr->rebuildMergedLocked();
                ptr->lastUpdatedText = juce::Time::getCurrentTime().formatted("%d/%m %H:%M");
                ptr->saveCacheMetadataLocked();
            }

            ptr->refreshInFlight.store(false, std::memory_order_release);
            ptr->catalogVersion.fetch_add(1, std::memory_order_acq_rel);
        });
    }

private:
    CommunityMarketplace& owner;
    std::shared_ptr<std::atomic<bool>> alive;
    juce::String feedUrl;
};

// ============================================================================
// Lifecycle & Paths
// ============================================================================
CommunityMarketplace::CommunityMarketplace()
    : aliveToken(std::make_shared<std::atomic<bool>>(true))
{
    reloadAll();
}

CommunityMarketplace::~CommunityMarketplace()
{
    if (aliveToken)
        aliveToken->store(false, std::memory_order_release);

    if (refreshWorker != nullptr)
    {
        refreshWorker->stopThread(2500);
        refreshWorker.reset();
    }
}

juce::File CommunityMarketplace::findResourcesDirectory()
{
    const auto exeDir = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
    const juce::File candidates[] = {
        exeDir.getChildFile("Resources"),
        exeDir.getParentDirectory().getChildFile("Resources"),
        exeDir.getParentDirectory().getParentDirectory().getChildFile("Resources"),
        exeDir.getParentDirectory().getParentDirectory().getParentDirectory().getChildFile("Resources"),
        juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("MiMOHub").getChildFile("Resources")
    };
    for (const auto& c : candidates)
    {
        if (c.isDirectory() && (c.getChildFile("community_catalog.json").existsAsFile()
                                || c.getChildFile("soundfonts").isDirectory()))
            return c;
    }
    return exeDir.getChildFile("Resources");
}

juce::File CommunityMarketplace::getCommunityPacksDirectory()
{
    auto dir = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
                   .getChildFile("MiMOHub")
                   .getChildFile("CommunityPacks");
    if (!dir.exists())
        dir.createDirectory();
    dir.getChildFile("packs").createDirectory();
    dir.getChildFile("scripts").createDirectory();
    dir.getChildFile("soundfonts").createDirectory();
    return dir;
}

juce::File CommunityMarketplace::getCacheFile()
{
    auto dir = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
                   .getChildFile("MiMOHub");
    if (!dir.exists())
        dir.createDirectory();
    return dir.getChildFile("community_cache.json");
}

// ============================================================================
// Caricamento Offline-First + Cache + Scan Cartella Locale + VST3
// ============================================================================
void CommunityMarketplace::reloadAll()
{
    std::lock_guard<std::mutex> lock(dataLock);

    juce::String cachedRemoteJson;
    loadCacheMetadataLocked(cachedRemoteJson);
    loadCatalogJsonLocked(cachedRemoteJson, cachedRemoteJson.isNotEmpty());
    scanLocalPacksLocked();
    buildScannedVst3Locked();
    rebuildMergedLocked();

    if (syncStatus.load(std::memory_order_acquire) != MarketplaceSyncStatus::SyncError)
    {
        syncStatus.store(MarketplaceSyncStatus::LocalReady, std::memory_order_release);
        syncStatusText = "Catalogo Locale Pronto";
    }
    if (lastUpdatedText.isEmpty())
        lastUpdatedText = juce::Time::getCurrentTime().formatted("%d/%m %H:%M");
    catalogVersion.fetch_add(1, std::memory_order_acq_rel);
}

void CommunityMarketplace::syncScannedVst3Plugins()
{
    std::lock_guard<std::mutex> lock(dataLock);
    buildScannedVst3Locked();
    rebuildMergedLocked();
    catalogVersion.fetch_add(1, std::memory_order_acq_rel);
}

void CommunityMarketplace::refreshIndexAsync(const juce::String& optionalRemoteFeedUrl)
{
    if (refreshInFlight.load(std::memory_order_acquire))
        return;

    if (refreshWorker != nullptr)
    {
        refreshWorker->stopThread(1500);
        refreshWorker.reset();
    }

    juce::String urlToUse;
    {
        std::lock_guard<std::mutex> lock(dataLock);
        if (optionalRemoteFeedUrl.trim().isNotEmpty())
            remoteFeedUrl = optionalRemoteFeedUrl.trim();
        urlToUse = remoteFeedUrl;
        syncStatus.store(MarketplaceSyncStatus::Refreshing, std::memory_order_release);
        syncStatusText = urlToUse.startsWithIgnoreCase("https://")
                             ? "Sincronizzazione catalogo remoto..."
                             : "Verifica pacchetti e plugin locali...";
    }

    refreshInFlight.store(true, std::memory_order_release);
    catalogVersion.fetch_add(1, std::memory_order_acq_rel);

    refreshWorker = std::make_unique<RefreshWorker>(*this, aliveToken, urlToUse);
    refreshWorker->startThread(juce::Thread::Priority::normal);
}

void CommunityMarketplace::clearSyncError()
{
    std::lock_guard<std::mutex> lock(dataLock);
    syncStatus.store(MarketplaceSyncStatus::LocalReady, std::memory_order_release);
    syncStatusText = "Catalogo Locale Pronto";
}

void CommunityMarketplace::loadCatalogJsonLocked(const juce::String& remoteJsonText, bool fromRemoteCache)
{
    catalogItems.clear();

    juce::String jsonText;
    if (fromRemoteCache && remoteJsonText.trim().startsWith("{"))
    {
        jsonText = remoteJsonText;
    }
    else
    {
        const auto resDir = findResourcesDirectory();
        const auto localFile = resDir.getChildFile("community_catalog.json");
        if (localFile.existsAsFile())
            jsonText = localFile.loadFileAsString();
    }

    if (jsonText.isEmpty())
        return;

    const auto parsed = juce::JSON::parse(jsonText);
    auto* root = parsed.getDynamicObject();
    if (root == nullptr)
        return;

    auto* arr = root->getProperty("entries").getArray();
    if (arr == nullptr)
        return;

    for (const auto& entryVar : *arr)
    {
        auto* obj = entryVar.getDynamicObject();
        if (obj == nullptr)
            continue;

        CommunityItem item;
        item.id = obj->getProperty("id").toString().trim();
        item.name = obj->getProperty("name").toString().trim();
        item.author = obj->getProperty("author").toString().trim();
        item.version = obj->getProperty("version").toString().trim();
        item.type = obj->getProperty("type").toString().trim();
        item.category = obj->getProperty("category").toString().trim();
        item.license = obj->getProperty("license").toString().trim();
        item.summary = obj->getProperty("summary").toString().trim();
        item.description = obj->getProperty("description").toString().trim();
        item.requirements = obj->getProperty("requirements").toString().trim();
        item.bundledRelativePath = obj->getProperty("bundled_path").toString().trim();
        item.sourceUrl = obj->getProperty("source_url").toString().trim();
        item.isBuiltin = static_cast<bool>(obj->getProperty("installed_builtin"));
        item.isInstalled = item.isBuiltin;
        if (item.isBuiltin && item.bundledRelativePath.isNotEmpty())
            item.localInstalledPath = findResourcesDirectory().getChildFile(item.bundledRelativePath).getFullPathName();

        if (item.id.isNotEmpty() && item.name.isNotEmpty())
            catalogItems.push_back(std::move(item));
    }
}

void CommunityMarketplace::scanLocalPacksLocked()
{
    customInstalledItems.clear();

    const auto root = getCommunityPacksDirectory();
    std::map<juce::String, juce::File> installedFilesByName;

    auto collectDir = [&](const juce::File& subDir, const juce::String& ext)
    {
        if (!subDir.isDirectory())
            return;
        for (const auto& f : subDir.findChildFiles(juce::File::findFiles, false, "*" + ext))
            installedFilesByName[f.getFileName().toLowerCase()] = f;
    };

    collectDir(root.getChildFile("packs"), ".mimo");
    collectDir(root.getChildFile("scripts"), ".lua");
    collectDir(root.getChildFile("soundfonts"), ".sf2");
    collectDir(root, ".mimo");
    collectDir(root, ".lua");
    collectDir(root, ".sf2");

    std::vector<juce::String> matchedPaths;
    for (auto& catItem : catalogItems)
    {
        if (catItem.isBuiltin || catItem.bundledRelativePath.isEmpty())
            continue;
        const juce::String fname = juce::File(catItem.bundledRelativePath).getFileName().toLowerCase();
        auto it = installedFilesByName.find(fname);
        if (it != installedFilesByName.end())
        {
            catItem.isInstalled = true;
            catItem.localInstalledPath = it->second.getFullPathName();
            matchedPaths.push_back(it->second.getFullPathName().toLowerCase());
        }
        else
        {
            catItem.isInstalled = false;
            catItem.localInstalledPath.clear();
        }
    }

    for (const auto& kv : installedFilesByName)
    {
        const auto& file = kv.second;
        const juce::String lowerPath = file.getFullPathName().toLowerCase();
        if (std::find(matchedPaths.begin(), matchedPaths.end(), lowerPath) != matchedPaths.end())
            continue;

        CommunityItem custom;
        const juce::String ext = file.getFileExtension().toLowerCase();
        custom.id = "local-" + file.getFileNameWithoutExtension().replaceCharacter(' ', '-').toLowerCase();
        custom.localInstalledPath = file.getFullPathName();
        custom.isInstalled = true;
        custom.author = "Importazione Locale";
        custom.version = "1.0";

        if (ext == ".mimo")
        {
            ParsedMimoPack parsed;
            juce::String err;
            if (validateAndParseMimoJson(file.loadFileAsString(), parsed, err))
            {
                custom.name = parsed.name;
                if (parsed.author.isNotEmpty()) custom.author = parsed.author;
                if (parsed.version.isNotEmpty()) custom.version = parsed.version;
                if (parsed.packageId.isNotEmpty()) custom.id = "local-" + parsed.packageId;
            }
            else
            {
                custom.name = file.getFileNameWithoutExtension();
            }
            custom.type = "mimo_pack";
            custom.category = "Live Pack Locale (.mimo)";
            custom.license = "Locale";
            custom.summary = "Pacchetto .mimo importato dall'utente in CommunityPacks.";
            custom.description = custom.summary + "\nPercorso: " + file.getFullPathName();
            custom.requirements = "MiMO Hub >= 0.9";
        }
        else if (ext == ".lua")
        {
            juce::String luaName, luaAuthor, luaLic, luaMode;
            parseLuaMetadata(file.loadFileAsString(), luaName, luaAuthor, luaLic, luaMode);
            custom.name = luaName.isNotEmpty() ? luaName : file.getFileNameWithoutExtension();
            if (luaAuthor.isNotEmpty()) custom.author = luaAuthor;
            custom.license = luaLic.isNotEmpty() ? luaLic : "Locale (Lua)";
            custom.type = "lua_script";
            custom.category = "Script Lua Locale (.lua)";
            custom.summary = "Script Lua 5.4 personalizzato importato in CommunityPacks.";
            custom.description = custom.summary + "\nModalita: " + (luaMode.isNotEmpty() ? luaMode : "custom")
                               + "\nPercorso: " + file.getFullPathName();
            custom.requirements = "Motore Lua 5.4 (Moduli C)";
        }
        else if (ext == ".sf2")
        {
            custom.name = file.getFileNameWithoutExtension();
            custom.type = "sf2_bank";
            custom.category = "SoundFont Locale (.sf2)";
            custom.license = "Locale (.sf2)";
            custom.summary = "Banco SoundFont .sf2 importato dall'utente.";
            custom.description = "File SF2 verificato nella cartella CommunityPacks/soundfonts.\nPercorso: "
                               + file.getFullPathName();
            custom.requirements = "TinySoundFont Integrato";
        }

        if (custom.name.isNotEmpty())
            customInstalledItems.push_back(std::move(custom));
    }
}

void CommunityMarketplace::buildScannedVst3Locked()
{
    scannedVst3Items.clear();
    const auto plugins = mimo::dsp::PluginHostManager::instance().getKnownPlugins();
    for (const auto& d : plugins)
    {
        CommunityItem item;
        item.id = "vst3-" + juce::String::toHexString(d.identifier.hashCode64());
        item.name = d.name;
        item.author = d.vendor.isNotEmpty() ? d.vendor : "Vendor Esterno";
        item.version = d.version.isNotEmpty() ? d.version : "1.0";
        item.type = "vst3_scanned";
        item.category = d.isInstrument ? "VST3 Synth Locale" : "VST3 FX Locale";
        item.license = "Plugin VST3 Installato";
        item.summary = (d.isInstrument ? "Strumento VST3 pronto " : "Effetto VST3 pronto ")
                     + juce::String("(") + item.author + ")";
        item.description = "Plugin VST3 rilevato dallo scanner di sistema.\nCanali I/O: "
                         + juce::String(d.numInputChannels) + " in / " + juce::String(d.numOutputChannels) + " out\n"
                         + "Percorso: " + d.fileOrIdentifier;
        item.requirements = "Bridge VST3 MiMO Hub (Moduli B)";
        item.localInstalledPath = d.fileOrIdentifier;
        item.vst3Identifier = d.identifier;
        item.isInstalled = true;
        item.isExternalScanItem = true;
        item.isInstrument = d.isInstrument;
        scannedVst3Items.push_back(std::move(item));
    }
}

void CommunityMarketplace::rebuildMergedLocked()
{
    mergedItems.clear();
    mergedItems.reserve(catalogItems.size() + customInstalledItems.size() + scannedVst3Items.size());

    for (const auto& it : scannedVst3Items)
        mergedItems.push_back(it);
    for (const auto& it : customInstalledItems)
        mergedItems.push_back(it);
    for (const auto& it : catalogItems)
        mergedItems.push_back(it);
}

std::vector<CommunityItem> CommunityMarketplace::getFilteredItems(CommunityFilterKind filter,
                                                                  const juce::String& searchQuery) const
{
    std::lock_guard<std::mutex> lock(dataLock);
    std::vector<CommunityItem> out;
    const juce::String q = searchQuery.trim().toLowerCase();

    for (const auto& item : mergedItems)
    {
        bool matchFilter = true;
        switch (filter)
        {
            case CommunityFilterKind::Installed:
                matchFilter = item.isInstalled;
                break;
            case CommunityFilterKind::MimoPack:
                matchFilter = (item.type == "mimo_pack");
                break;
            case CommunityFilterKind::LuaScript:
                matchFilter = (item.type == "lua_script");
                break;
            case CommunityFilterKind::Vst3:
                matchFilter = (item.type == "vst3_scanned" || item.type == "vst3_directory");
                break;
            case CommunityFilterKind::SoundFont:
                matchFilter = (item.type == "sf2_bank");
                break;
            case CommunityFilterKind::All:
            default:
                break;
        }
        if (!matchFilter)
            continue;

        if (q.isNotEmpty())
        {
            const bool textHit = item.name.toLowerCase().contains(q)
                              || item.author.toLowerCase().contains(q)
                              || item.category.toLowerCase().contains(q)
                              || item.license.toLowerCase().contains(q)
                              || item.summary.toLowerCase().contains(q);
            if (!textHit)
                continue;
        }

        out.push_back(item);
    }

    return out;
}

bool CommunityMarketplace::getItemById(const juce::String& id, CommunityItem& outItem) const
{
    std::lock_guard<std::mutex> lock(dataLock);
    for (const auto& item : mergedItems)
    {
        if (item.id == id)
        {
            outItem = item;
            return true;
        }
    }
    return false;
}

bool CommunityMarketplace::installCatalogEntry(const juce::String& id, juce::String& outMessage)
{
    CommunityItem target;
    bool found = false;
    {
        std::lock_guard<std::mutex> lock(dataLock);
        for (const auto& it : mergedItems)
        {
            if (it.id == id)
            {
                target = it;
                found = true;
                break;
            }
        }
    }

    if (!found)
    {
        outMessage = "Elemento non trovato nel catalogo.";
        return false;
    }

    if (target.isInstalled && target.localInstalledPath.isNotEmpty())
    {
        outMessage = "Gia installato: " + target.name;
        return true;
    }

    if (target.bundledRelativePath.isEmpty())
    {
        outMessage = "Plugin esterno installabile dal sito ufficiale dello sviluppatore.";
        return false;
    }

    const juce::File src = findResourcesDirectory().getChildFile(target.bundledRelativePath);
    if (!src.existsAsFile())
    {
        outMessage = "Risorsa locale mancante: " + src.getFullPathName();
        return false;
    }

    const juce::File root = getCommunityPacksDirectory();
    const juce::String subFolder = (target.type == "lua_script") ? "scripts"
                                 : (target.type == "sf2_bank") ? "soundfonts"
                                 : "packs";
    const juce::File dst = root.getChildFile(subFolder).getChildFile(src.getFileName());
    if (!src.copyFileTo(dst))
    {
        outMessage = "Impossibile copiare in CommunityPacks: verifica permessi cartella.";
        return false;
    }

    reloadAll();
    outMessage = "Installato '" + target.name + "' in CommunityPacks/" + subFolder + "/";
    return true;
}

bool CommunityMarketplace::removeInstalledEntry(const juce::String& id, juce::String& outMessage)
{
    CommunityItem target;
    bool found = false;
    {
        std::lock_guard<std::mutex> lock(dataLock);
        for (const auto& it : mergedItems)
        {
            if (it.id == id)
            {
                target = it;
                found = true;
                break;
            }
        }
    }

    if (!found)
    {
        outMessage = "Voce non trovata.";
        return false;
    }
    if (target.isBuiltin || target.isExternalScanItem)
    {
        outMessage = "Le risorse integrate o plugin di sistema VST3 non possono essere eliminati da qui.";
        return false;
    }

    const juce::File packsRoot = getCommunityPacksDirectory();
    const juce::File localFile(target.localInstalledPath);
    if (!localFile.existsAsFile() || !localFile.isAChildOf(packsRoot))
    {
        outMessage = "Rimozione consentita solo per file nella cartella CommunityPacks.";
        return false;
    }

    if (!localFile.deleteFile())
    {
        outMessage = "Impossibile eliminare il file (in uso).";
        return false;
    }

    reloadAll();
    outMessage = "Rimosso '" + target.name + "' dalla libreria utente.";
    return true;
}

bool CommunityMarketplace::importLocalFile(const juce::File& file,
                                           juce::String& outImportedId,
                                           juce::String& outMessage)
{
    if (!file.existsAsFile())
    {
        outMessage = "File selezionato non esistente.";
        return false;
    }

    const juce::String ext = file.getFileExtension().toLowerCase();
    const juce::File packsRoot = getCommunityPacksDirectory();
    juce::File dst;

    if (ext == ".mimopack")
    {
        const auto imp = MimoPackManager::importSelfContainedPack(file);
        outMessage = imp.message;
        if (!imp.success)
            return false;
        outImportedId = "mimopack-" + file.getFileNameWithoutExtension();
        reloadAll();
        return true;
    }
    if (ext == ".mimo")
    {
        ParsedMimoPack parsed;
        juce::String err;
        if (!validateAndParseMimoJson(file.loadFileAsString(), parsed, err))
        {
            outMessage = err;
            return false;
        }
        dst = packsRoot.getChildFile("packs").getChildFile(file.getFileName());
        if (!file.copyFileTo(dst))
        {
            outMessage = "Errore copia file .mimo in CommunityPacks/packs.";
            return false;
        }
        outImportedId = parsed.packageId.isNotEmpty()
                            ? ("local-" + parsed.packageId)
                            : ("local-" + file.getFileNameWithoutExtension().replaceCharacter(' ', '-').toLowerCase());
        outMessage = "Pack .mimo importato: " + parsed.name;
    }
    else if (ext == ".sf2")
    {
        if (!isValidSoundFontFile(file))
        {
            outMessage = "File .sf2 non valido (firma RIFF/sfbk mancante).";
            return false;
        }
        dst = packsRoot.getChildFile("soundfonts").getChildFile(file.getFileName());
        if (!file.copyFileTo(dst))
        {
            outMessage = "Errore copia file .sf2 in CommunityPacks/soundfonts.";
            return false;
        }
        outImportedId = "local-" + file.getFileNameWithoutExtension().replaceCharacter(' ', '-').toLowerCase();
        outMessage = "SoundFont .sf2 importato: " + file.getFileNameWithoutExtension();
    }
    else if (ext == ".lua")
    {
        const juce::String text = file.loadFileAsString();
        if (text.trim().isEmpty() || text.length() > 262144)
        {
            outMessage = "Script .lua vuoto o superiore a 256 KB.";
            return false;
        }
        dst = packsRoot.getChildFile("scripts").getChildFile(file.getFileName());
        if (!file.copyFileTo(dst))
        {
            outMessage = "Errore copia script .lua in CommunityPacks/scripts.";
            return false;
        }
        outImportedId = "local-" + file.getFileNameWithoutExtension().replaceCharacter(' ', '-').toLowerCase();
        outMessage = "Script .lua importato: " + file.getFileName();
    }
    else
    {
        outMessage = "Formato non supportato (ammessi: .mimo, .sf2, .lua).";
        return false;
    }

    reloadAll();
    return true;
}

bool CommunityMarketplace::validateAndParseMimoJson(const juce::String& jsonText,
                                                    ParsedMimoPack& outPack,
                                                    juce::String& outError)
{
    if (jsonText.trim().isEmpty())
    {
        outError = "File .mimo vuoto.";
        return false;
    }

    const auto parsed = juce::JSON::parse(jsonText);
    auto* root = parsed.getDynamicObject();
    if (root == nullptr)
    {
        outError = "File .mimo non valido: sintassi JSON non corretta.";
        return false;
    }

    if (auto* manifest = root->getProperty("manifest").getDynamicObject())
        outPack.packageId = manifest->getProperty("package_id").toString().trim();
    if (outPack.packageId.isEmpty())
        outPack.packageId = root->getProperty("id").toString().trim();

    if (auto* info = root->getProperty("package_info").getDynamicObject())
    {
        outPack.name = info->getProperty("name").toString().trim();
        outPack.author = info->getProperty("author").toString().trim();
        outPack.version = info->getProperty("version").toString().trim();
    }
    if (outPack.name.isEmpty())
        outPack.name = root->getProperty("name").toString().trim();

    if (outPack.name.isEmpty())
    {
        outError = "File .mimo non valido: manca 'package_info.name'.";
        return false;
    }

    auto* liveScenes = root->getProperty("live_scenes").getDynamicObject();
    auto* instruments = root->getProperty("instruments").getDynamicObject();
    if (liveScenes == nullptr && instruments == nullptr)
    {
        outError = "File .mimo non valido: deve contenere almeno 'live_scenes' o 'instruments'.";
        return false;
    }

    if (root->hasProperty("studio_bpm"))
        outPack.studioBpm = juce::jlimit(40, 220, static_cast<int>(root->getProperty("studio_bpm")));

    if (instruments != nullptr)
    {
        const char* ports[5] = { "port_1", "port_2", "port_3", "port_4", "port_5" };
        for (const char* p : ports)
        {
            if (auto* portObj = instruments->getProperty(p).getDynamicObject())
            {
                const auto pname = portObj->getProperty("preset_name").toString().trim();
                const auto sf2 = portObj->getProperty("sf2_url").toString().trim();
                if (pname.isNotEmpty() || sf2.isNotEmpty())
                {
                    outPack.primaryInstrumentName = pname;
                    outPack.primarySf2Path = sf2;
                    break;
                }
            }
        }
    }

    outPack.sceneNames.clear();
    outPack.sceneFxIds.clear();
    if (liveScenes != nullptr)
    {
        for (int i = 1; i <= 5; ++i)
        {
            const juce::String key = "scene_" + juce::String(i);
            if (auto* sObj = liveScenes->getProperty(key).getDynamicObject())
            {
                outPack.sceneNames.add(sObj->getProperty("name").toString().trim());
                juce::String firstFx;
                if (auto* fxArr = sObj->getProperty("effects_state").getArray(); fxArr != nullptr && !fxArr->isEmpty())
                {
                    if (auto* fxObj = (*fxArr)[0].getDynamicObject())
                        firstFx = fxObj->getProperty("effect_id").toString().trim();
                }
                outPack.sceneFxIds.add(firstFx);
            }
        }
    }

    return true;
}

bool CommunityMarketplace::isValidSoundFontFile(const juce::File& file)
{
    juce::FileInputStream in(file);
    if (!in.openedOk() || in.getTotalLength() < 24)
        return false;
    char hdr[12] = {};
    if (in.read(hdr, 12) != 12)
        return false;
    const bool isRiff = (hdr[0] == 'R' && hdr[1] == 'I' && hdr[2] == 'F' && hdr[3] == 'F');
    const bool isSfbk = (hdr[8] == 's' && hdr[9] == 'f' && hdr[10] == 'b' && hdr[11] == 'k');
    return isRiff && isSfbk;
}

void CommunityMarketplace::parseLuaMetadata(const juce::String& luaText,
                                            juce::String& outName,
                                            juce::String& outAuthor,
                                            juce::String& outLicense,
                                            juce::String& outMode)
{
    juce::StringArray lines;
    lines.addLines(luaText.substring(0, 2048));
    for (int i = 0; i < juce::jmin(16, lines.size()); ++i)
    {
        const juce::String line = lines[i].trim();
        if (!line.startsWith("--"))
            continue;
        const juce::String body = line.fromFirstOccurrenceOf("--", false, false).trim();
        if (body.startsWithIgnoreCase("mimo:name"))
            outName = body.substring(9).trim();
        else if (body.startsWithIgnoreCase("mimo:author"))
            outAuthor = body.substring(11).trim();
        else if (body.startsWithIgnoreCase("mimo:license"))
            outLicense = body.substring(12).trim();
        else if (body.startsWithIgnoreCase("mimo:mode"))
            outMode = body.substring(9).trim();
    }
}

juce::String CommunityMarketplace::getSyncStatusText() const
{
    std::lock_guard<std::mutex> lock(dataLock);
    return syncStatusText;
}

juce::String CommunityMarketplace::getLastUpdatedText() const
{
    std::lock_guard<std::mutex> lock(dataLock);
    return lastUpdatedText;
}

juce::String CommunityMarketplace::getRemoteFeedUrl() const
{
    std::lock_guard<std::mutex> lock(dataLock);
    return remoteFeedUrl;
}

void CommunityMarketplace::setRemoteFeedUrl(const juce::String& url)
{
    std::lock_guard<std::mutex> lock(dataLock);
    remoteFeedUrl = url.trim();
    saveCacheMetadataLocked();
}

void CommunityMarketplace::saveCacheMetadataLocked() const
{
    auto* root = new juce::DynamicObject();
    root->setProperty("last_updated", lastUpdatedText);
    root->setProperty("remote_feed_url", remoteFeedUrl);
    if (cachedRemoteJsonText.isNotEmpty())
        root->setProperty("remote_catalog_json", cachedRemoteJsonText);
    getCacheFile().replaceWithText(juce::JSON::toString(juce::var(root), false));
}

void CommunityMarketplace::loadCacheMetadataLocked(juce::String& outCachedRemoteJson)
{
    outCachedRemoteJson.clear();
    const auto f = getCacheFile();
    if (!f.existsAsFile())
        return;
    const auto parsed = juce::JSON::parse(f.loadFileAsString());
    if (auto* obj = parsed.getDynamicObject())
    {
        lastUpdatedText = obj->getProperty("last_updated").toString();
        remoteFeedUrl = obj->getProperty("remote_feed_url").toString();
        const auto cachedJson = obj->getProperty("remote_catalog_json").toString();
        if (cachedJson.isNotEmpty())
        {
            cachedRemoteJsonText = cachedJson;
            outCachedRemoteJson = cachedJson;
        }
    }
}

juce::String CommunityMarketplace::getCategory7Label(CommunityCategory7 cat)
{
    switch (cat)
    {
        case CommunityCategory7::Instruments:  return "Strumenti";
        case CommunityCategory7::Effects:      return "Effetti";
        case CommunityCategory7::TempoBuddy:   return "Tempo & Buddy";
        case CommunityCategory7::SamplesKits:  return "Sample & Kit";
        case CommunityCategory7::VisualLights: return "Visual & Luci";
        case CommunityCategory7::PatchScenes:  return "Patch & Scene";
        case CommunityCategory7::ThemesSkins:  return "Temi & Skin";
        case CommunityCategory7::All:
        default:                               return "Tutte";
    }
}

std::vector<CommunityItem> CommunityMarketplace::filterByCategory7(const std::vector<CommunityItem>& items,
                                                                   CommunityCategory7 cat)
{
    if (cat == CommunityCategory7::All)
        return items;

    std::vector<CommunityItem> out;
    for (const auto& it : items)
    {
        const juce::String blob = (it.type + " " + it.category + " " + it.name + " " + it.summary).toLowerCase();
        bool match = false;
        switch (cat)
        {
            case CommunityCategory7::Instruments:
                match = it.isInstrument || blob.contains("synth") || blob.contains("piano") || blob.contains("sf2") || blob.contains("strument");
                break;
            case CommunityCategory7::Effects:
                match = (!it.isInstrument && (it.type.contains("vst3") || blob.contains("reverb") || blob.contains("delay") || blob.contains("effett") || blob.contains("ir ")));
                break;
            case CommunityCategory7::TempoBuddy:
                match = blob.contains("sequenc") || blob.contains("tempo") || blob.contains("buddy") || blob.contains("chord") || blob.contains("midi");
                break;
            case CommunityCategory7::SamplesKits:
                match = blob.contains("sample") || blob.contains("drum") || blob.contains("kit") || blob.contains("freesound") || blob.contains("wav");
                break;
            case CommunityCategory7::VisualLights:
                match = blob.contains("visual") || blob.contains("shader") || blob.contains("isf") || blob.contains("dmx") || blob.contains("wled") || blob.contains("luci");
                break;
            case CommunityCategory7::PatchScenes:
                match = it.type == "mimo_pack" || blob.contains("patch") || blob.contains("scene") || blob.contains("mimopack");
                break;
            case CommunityCategory7::ThemesSkins:
                match = blob.contains("tema") || blob.contains("theme") || blob.contains("skin");
                break;
            case CommunityCategory7::All:
            default:
                match = true;
                break;
        }
        if (match)
            out.push_back(it);
    }
    return out;
}

} // namespace mimo::data
