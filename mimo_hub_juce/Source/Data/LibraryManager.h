#pragma once

#include <juce_core/juce_core.h>
#include <array>
#include <mutex>
#include <vector>

namespace mimo::data
{

enum class LibraryAssetKind
{
    Samples = 0,
    SoundFonts,
    Midi,
    ImpulseResponses,
    Visuals,
    Vst3Plugins,
    Community,
    Themes,
    Count
};

// =============================================================================
// LibraryManager: Gestore Cartelle Globale V4.1.3 (Multi-percorso + Wizard)
// =============================================================================
class LibraryManager
{
public:
    static LibraryManager& instance();

    static juce::String getKindKey(LibraryAssetKind kind);
    static juce::String getKindLabel(LibraryAssetKind kind);
    static juce::String getKindDefaultSubfolder(LibraryAssetKind kind);
    static juce::String getKindExtensionsPattern(LibraryAssetKind kind);

    // Gerarchia radice Documenti/MiMO/
    juce::File getRootDirectory() const;
    void setRootDirectory(const juce::File& newRoot);
    bool ensureDefaultHierarchy();

    // Percorsi multi-cartella per tipologia
    juce::StringArray getFolders(LibraryAssetKind kind) const;
    bool addFolder(LibraryAssetKind kind, const juce::File& dir);
    bool removeFolder(LibraryAssetKind kind, int index);
    juce::StringArray getDetectedSystemVst3Folders() const;

    // Scansione & Indice File
    void rescanKind(LibraryAssetKind kind);
    void rescanAll();
    int getIndexedFileCount(LibraryAssetKind kind) const;
    juce::StringArray getIndexedFiles(LibraryAssetKind kind) const;

    // Auto-smistamento Community & Resilienza file
    juce::File getAutoSortTargetDir(LibraryAssetKind kind, const juce::String& subCategory = {}) const;
    juce::File resolveFileOrReportMissing(const juce::String& storedPath, bool& outExists) const;

    // Stato Onboarding Wizard (primo avvio)
    bool isFirstRunCompleted() const;
    void markFirstRunCompleted(bool completed);

    juce::File getSettingsFile() const;
    void saveConfig() const;
    void loadConfig();

private:
    LibraryManager();
    void initDefaultFoldersLocked();
    void syncVst3PathsWithHost() const;

    static constexpr size_t kNumKinds = static_cast<size_t>(LibraryAssetKind::Count);

    mutable std::mutex mutex;
    juce::File rootDir;
    bool firstRunCompleted = false;
    std::array<juce::StringArray, kNumKinds> foldersByKind;
    std::array<juce::StringArray, kNumKinds> indexedFilesByKind;
};

} // namespace mimo::data
