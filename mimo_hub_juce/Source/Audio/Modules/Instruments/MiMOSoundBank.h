#pragma once

#include <juce_core/juce_core.h>
#include <array>
#include <atomic>
#include <memory>
#include <mutex>
#include <vector>

struct tsf;

namespace mimo::dsp
{

// ============================================================================
// Gestore Dinamico delle 14 Categorie SoundFont2 (.sf2) di MiMO Hub
// Scansiona Resources/soundfonts/ + mimo_soundbank_manifest.json e condivide
// in sicurezza le istanze TinySoundFont tra nodi categoria e ALL SOUND BANK.
// ============================================================================
struct SoundBankPreset
{
    int globalIndex = 1;      // 1..totalPresets across all categories
    int categoryId = 1;       // 1..14
    int localIndex = 0;       // 0..catPresets-1 inside category .sf2
    int bank = 0;
    int program = 0;
    juce::String sf2Name;
    juce::String displayName;
    juce::String license;
    juce::String author;
    juce::String sourceDesc;
    bool isDrumKit = false;
    float defaultCutoffHz = 10500.0f;
    float defaultDecaySec = 1.65f;
};

struct SoundBankCategory
{
    int id = 1;
    juce::String catalogId;   // e.g. "ins-cat-01"
    juce::String filename;    // e.g. "01_Piano.sf2"
    juce::File sf2File;
    juce::String name;
    juce::String shortName;
    juce::String subtitle;
    int firstGlobalIndex = 1;
    std::vector<SoundBankPreset> presets;
};

class MiMOSoundBank
{
public:
    static constexpr int kMaxCategories = 32;

    static MiMOSoundBank& instance();
    static void shutdown() noexcept;
    ~MiMOSoundBank();

    void rescanIfNeeded();

    bool isAvailable() const noexcept { return !categories.empty() && totalPresets > 0; }
    juce::File getSoundfontsDirectory() const { return soundfontsDir; }

    int getCategoryCount() const noexcept { return static_cast<int>(categories.size()); }
    int getTotalPresetCount() const noexcept { return totalPresets; }
    const std::vector<SoundBankCategory>& getCategories() const noexcept { return categories; }

    const SoundBankCategory* findCategory(int categoryId) const noexcept;
    const SoundBankCategory* findCategoryByCatalogId(const juce::String& nodeOrCatalogId) const noexcept;
    const SoundBankPreset* findGlobalPreset(int globalIndex1Based) const noexcept;
    const SoundBankPreset* findCategoryPreset(int categoryId, int localIndex0Based) const noexcept;

    int toGlobalIndex(int categoryId, int localIndex0Based) const noexcept;
    int toLocalIndex(int categoryId, int globalIndex1Based) const noexcept;

    // 0 = Universal ALL SOUND BANK ("ins-bank-all"), 1..N = Locked Single Category ("ins-cat-XX")
    int resolveCatalogCategoryId(const juce::String& nodeIdOrCatalogId) const noexcept;

    // Converte un vecchio timbro Casio CT-S200 (1..412) nella categoria/indice piu' affine
    void mapLegacyTone(int legacyCtTone, int& outCatId, int& outLocalIdx) const noexcept;

    // Restituisce una copia leggera tsf_copy() configurata a sampleRate (o nullptr se non trovata).
    // Thread-safe: l'istanza master per categoria viene caricata una volta sola.
    tsf* acquireCategoryCopy(int categoryId, double sampleRate);

    // Pre-carica asincronamente tutte le categorie su un thread worker dedicato
    // cosi' ALL SOUND BANK puo' modulare istantaneamente tra tutte le 14 categorie senza glitch.
    void startBackgroundPreloadAll(double sampleRate);
    bool isCategoryCached(int categoryId) const noexcept;
    uint32_t getCachedCategoryMask() const noexcept { return cachedMask.load(std::memory_order_acquire); }

private:
    MiMOSoundBank();

    class PreloaderThread : public juce::Thread
    {
    public:
        explicit PreloaderThread(MiMOSoundBank& o) : juce::Thread("MiMOSF2Preloader"), owner(o) {}
        void run() override;
        std::atomic<double> targetSampleRate { 48000.0 };
    private:
        MiMOSoundBank& owner;
    };

    juce::File locateSoundfontsDirectory() const;
    void scanDirectoryInternal();
    static void computeDefaultEnvelope(int categoryId, bool isDrumKit, const juce::String& presetName,
                                       float& outCutoffHz, float& outDecaySec) noexcept;

    mutable std::mutex metadataMutex;
    mutable std::mutex cacheMutex;
    juce::File soundfontsDir;
    std::vector<SoundBankCategory> categories;
    std::vector<SoundBankPreset> flatGlobalPresets;
    int totalPresets = 0;

    std::array<tsf*, kMaxCategories> masterHandles {};
    std::atomic<uint32_t> cachedMask { 0 };
    std::atomic<bool> isShuttingDown { false };
    std::unique_ptr<PreloaderThread> preloaderThread;
};

} // namespace mimo::dsp
