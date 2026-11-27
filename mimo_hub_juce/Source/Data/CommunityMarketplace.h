#pragma once

#include <juce_core/juce_core.h>
#include "../Audio/Modules/Plugins/PluginHostManager.h"
#include <atomic>
#include <memory>
#include <mutex>
#include <vector>

namespace mimo::data
{

enum class MarketplaceSyncStatus
{
    LocalReady = 0,
    OfflineFallback = 1,
    Refreshing = 2,
    SyncError = 3
};

enum class CommunityFilterKind
{
    All = 0,
    Installed = 1,
    MimoPack = 2,
    LuaScript = 3,
    Vst3 = 4,
    SoundFont = 5
};

enum class CommunityCategory7
{
    All = 0,
    Instruments = 1,
    Effects = 2,
    TempoBuddy = 3,
    SamplesKits = 4,
    VisualLights = 5,
    PatchScenes = 6,
    ThemesSkins = 7
};

struct CommunityItem
{
    juce::String id;
    juce::String name;
    juce::String author;
    juce::String version;
    juce::String type;        // "mimo_pack", "lua_script", "sf2_bank", "vst3_scanned", "vst3_directory"
    juce::String category;
    juce::String license;
    juce::String summary;
    juce::String description;
    juce::String requirements;
    juce::String sourceUrl;
    juce::String bundledRelativePath;
    juce::String localInstalledPath;
    juce::String vst3Identifier;
    bool isInstalled = false;
    bool isBuiltin = false;
    bool isExternalScanItem = false;
    bool isInstrument = false;
    int paramCount = 0;
};

struct ParsedMimoPack
{
    juce::String packageId;
    juce::String name;
    juce::String author;
    juce::String version;
    int studioBpm = 100;
    juce::String primaryInstrumentName;
    juce::String primarySf2Path;
    juce::StringArray sceneNames;
    juce::StringArray sceneFxIds;
};

// ============================================================================
// CommunityMarketplace: Catalogo Offline-First + Cache + Import Locale (.mimo / .sf2 / .lua)
// ============================================================================
class CommunityMarketplace
{
public:
    CommunityMarketplace();
    ~CommunityMarketplace();

    static juce::File findResourcesDirectory();
    static juce::File getCommunityPacksDirectory();
    static juce::File getCacheFile();

    void reloadAll();
    void syncScannedVst3Plugins();
    void refreshIndexAsync(const juce::String& optionalRemoteFeedUrl = {});
    void clearSyncError();

    std::vector<CommunityItem> getFilteredItems(CommunityFilterKind filter, const juce::String& searchQuery) const;
    static std::vector<CommunityItem> filterByCategory7(const std::vector<CommunityItem>& items, CommunityCategory7 cat);
    static juce::String getCategory7Label(CommunityCategory7 cat);
    bool getItemById(const juce::String& id, CommunityItem& outItem) const;

    bool installCatalogEntry(const juce::String& id, juce::String& outMessage);
    bool removeInstalledEntry(const juce::String& id, juce::String& outMessage);
    bool importLocalFile(const juce::File& file, juce::String& outImportedId, juce::String& outMessage);

    MarketplaceSyncStatus getSyncStatus() const noexcept { return syncStatus.load(std::memory_order_acquire); }
    bool isRefreshing() const noexcept { return refreshInFlight.load(std::memory_order_acquire); }
    juce::String getSyncStatusText() const;
    juce::String getLastUpdatedText() const;
    juce::String getRemoteFeedUrl() const;
    void setRemoteFeedUrl(const juce::String& url);
    int getCatalogVersion() const noexcept { return catalogVersion.load(std::memory_order_acquire); }

    static bool validateAndParseMimoJson(const juce::String& jsonText, ParsedMimoPack& outPack, juce::String& outError);
    static bool isValidSoundFontFile(const juce::File& file);
    static void parseLuaMetadata(const juce::String& luaText,
                                 juce::String& outName,
                                 juce::String& outAuthor,
                                 juce::String& outLicense,
                                 juce::String& outMode);

private:
    class RefreshWorker;
    std::unique_ptr<RefreshWorker> refreshWorker;
    std::shared_ptr<std::atomic<bool>> aliveToken;

    mutable std::mutex dataLock;
    std::vector<CommunityItem> catalogItems;
    std::vector<CommunityItem> customInstalledItems;
    std::vector<CommunityItem> scannedVst3Items;
    std::vector<CommunityItem> mergedItems;

    std::atomic<MarketplaceSyncStatus> syncStatus { MarketplaceSyncStatus::LocalReady };
    std::atomic<bool> refreshInFlight { false };
    std::atomic<int> catalogVersion { 1 };
    juce::String syncStatusText { "Catalogo Locale Pronto" };
    juce::String lastUpdatedText;
    juce::String remoteFeedUrl;
    juce::String cachedRemoteJsonText;

    void loadCatalogJsonLocked(const juce::String& jsonText, bool fromRemoteCache);
    void scanLocalPacksLocked();
    void buildScannedVst3Locked();
    void rebuildMergedLocked();
    void saveCacheMetadataLocked() const;
    void loadCacheMetadataLocked(juce::String& outCachedRemoteJson);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CommunityMarketplace)
};

} // namespace mimo::data
