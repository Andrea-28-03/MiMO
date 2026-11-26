#pragma once

#include <juce_core/juce_core.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include <vector>

namespace mimo::dsp
{

// ============================================================================
// Tipi di formato plugin esterni supportati (VST3 nativo + slot CLAP predisposto)
// ============================================================================
enum class ExternalPluginFormatKind
{
    Unknown = 0,
    VST3 = 1,
    CLAP = 2
};

struct ExternalPluginDescriptor
{
    ExternalPluginFormatKind format = ExternalPluginFormatKind::VST3;
    juce::String identifier;        // PluginDescription::createIdentifierString()
    juce::String name;
    juce::String vendor;
    juce::String category;
    juce::String version;
    juce::String fileOrIdentifier;
    bool isInstrument = false;
    int numInputChannels = 2;
    int numOutputChannels = 2;
    juce::PluginDescription juceDesc;
};

// ============================================================================
// PluginHostManager: Catalogo, Scanner Asincrono e Istanziazione VST3 (+ CLAP hook)
// ============================================================================
class PluginHostManager
{
public:
    static PluginHostManager& instance();
    static void shutdown();

    static bool isFormatSupported(ExternalPluginFormatKind fmt) noexcept;
    static juce::String formatToString(ExternalPluginFormatKind fmt);

    // Gestione cartelle di scansione (.vst3)
    juce::StringArray getSearchPaths() const;
    bool addSearchPath(const juce::File& dir);
    bool removeSearchPath(const juce::File& dir);
    void resetDefaultSearchPaths();

    // Scansione asincrona sicura con Dead Man's Pedal
    void startBackgroundScan(bool rescanAll = false);
    void cancelScan();
    bool isScanning() const noexcept { return scanning.load(std::memory_order_acquire); }
    float getScanProgress() const noexcept { return scanProgress.load(std::memory_order_acquire); }
    juce::String getScanStatusText() const;
    int getScanVersion() const noexcept { return catalogVersion.load(std::memory_order_acquire); }

    // Scansione diretta di un singolo file o bundle .vst3 selezionato manualmente
    bool scanSingleFile(const juce::File& pluginFile,
                        ExternalPluginDescriptor& outDesc,
                        juce::String& outError);

    // Query catalogo noto (thread-safe)
    std::vector<ExternalPluginDescriptor> getKnownPlugins() const;
    std::vector<ExternalPluginDescriptor> getKnownInstruments() const;
    std::vector<ExternalPluginDescriptor> getKnownEffects() const;
    std::vector<juce::String> getBlacklistedFiles() const;
    void clearBlacklist();

    bool findPluginByIdOrPath(const juce::String& idOrPath,
                              ExternalPluginDescriptor& outDesc) const;

    // Istanziazione asincrona (consigliata su GUI / Message Thread) o sincrona
    void createInstanceAsync(const ExternalPluginDescriptor& desc,
                             double sampleRate,
                             int maxBlockSize,
                             juce::AudioPluginFormat::PluginCreationCallback callback);
    std::unique_ptr<juce::AudioPluginInstance> createInstanceSync(const ExternalPluginDescriptor& desc,
                                                                    double sampleRate,
                                                                    int maxBlockSize,
                                                                    juce::String& outError);

    juce::File getSettingsFile() const;
    juce::File getCatalogXmlFile() const;
    juce::File getDeadMansPedalFile() const;

private:
    friend struct std::default_delete<PluginHostManager>;
    class ScanWorkerThread;

    PluginHostManager();
    ~PluginHostManager();

    PluginHostManager(const PluginHostManager&) = delete;
    PluginHostManager& operator=(const PluginHostManager&) = delete;

    void loadSettingsAndCatalog();
    void saveSettings() const;
    void saveCatalog() const;
    void rebuildDescriptorCacheLocked();
    static ExternalPluginDescriptor toExternalDesc(const juce::PluginDescription& d);

    static std::mutex singletonMutex;
    static std::unique_ptr<PluginHostManager> singletonInstance;

    mutable std::mutex stateMutex;
    juce::AudioPluginFormatManager formatManager;
    juce::KnownPluginList knownList;
    juce::StringArray searchPaths;
    std::vector<ExternalPluginDescriptor> cachedDescriptors;

    std::unique_ptr<ScanWorkerThread> scanThread;
    mutable std::mutex statusMutex;
    juce::String scanStatusText { "Pronto" };
    std::atomic<bool> scanning { false };
    std::atomic<bool> cancelRequested { false };
    std::atomic<float> scanProgress { 0.0f };
    std::atomic<int> catalogVersion { 1 };
};

} // namespace mimo::dsp
