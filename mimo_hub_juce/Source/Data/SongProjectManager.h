#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>

namespace mimo
{
class MainComponent;
}

namespace mimo::data
{

/**
 * SongProjectManager (Fase V4.7.3)
 * Gestione completa dei progetti canzone (.mimosong):
 * - Nuovo / Apri / Salva / Salva con Nome / Salva Versione (v2, v3...)
 * - Indicatore dirty state (•) e conferma anti-perdita alla chiusura
 * - Auto-Save periodico & Crash Recovery al riavvio
 * - "Raccogli Tutti i File" (Collect All & Save) in Audio/, Visuals/, Scripts/
 */
class SongProjectManager
{
public:
    static juce::File getDefaultSongsDirectory();
    static juce::File getAutoSaveFile();
    static bool hasCrashRecovery();
    static void clearAutoSave();

    static bool saveSong(mimo::MainComponent& comp, const juce::File& file, juce::String& outErr, bool isAutoSave = false);
    static bool loadSong(mimo::MainComponent& comp, const juce::File& file, juce::String& outErr, bool isRecoveryLoad = false);
    static void createNewSong(mimo::MainComponent& comp);
    static bool saveNewVersion(mimo::MainComponent& comp, juce::File& outSavedFile, juce::String& outErr);
    static bool collectAllAndSave(mimo::MainComponent& comp, const juce::File& targetSongFile, int& outCopiedFiles, juce::String& outErr);

    // Flussi interattivi con FileChooser / AlertWindow
    static void promptNewSong(mimo::MainComponent& comp);
    static void promptOpenSong(mimo::MainComponent& comp);
    static void saveCurrentOrPrompt(mimo::MainComponent& comp, bool forceSaveAs = false);
    static void promptCollectAllAndSave(mimo::MainComponent& comp);
    static void confirmQuitIfDirty(mimo::MainComponent& comp, std::function<void(bool shouldQuit)> callback);
    static void checkCrashRecoveryOnStartup(mimo::MainComponent& comp);
};

} // namespace mimo::data
