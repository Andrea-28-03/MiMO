#pragma once

#include "../../DSPUtils.h"
#include "../../NodeAudioProcessor.h"
#include "../Effects/SVFFilter.h"
#include "CT200SoundBank.h"
#include "CT200ToneProfiles.h"
#include "CT200PolyVoice.h"
#include "CT200DrumKit.h"
#include "MiMOSoundBank.h"
#include <array>
#include <atomic>
#include <mutex>

struct tsf;

namespace mimo::dsp
{

// ============================================================================
// Gestore Cache Condivisa per file SoundFont custom esterni (.sf2)
// ============================================================================
class SoundFontBankCache
{
public:
    static tsf* acquireCopy(const juce::File& sf2File, double sampleRate, juce::String& outInfo);
    static juce::File findDefaultSoundFont();
    static void releaseAllCached();
};

// ============================================================================
// Processore Strumento Polifonico Multi-Categoria MiMO (TinySoundFont .sf2)
// - lockedCategoryId == 0  -> ALL SOUND BANK (tutte le 14 categorie + Bank/Prog)
// - lockedCategoryId == 1..N -> Modulo Categoria isolato (solo i suoni interni)
// - Supporta anche file .sf2 esterni custom caricati dall'utente (tasto SF2)
// ============================================================================
class SoundFontInstrumentProcessor final : public NodeAudioProcessor
{
public:
    static constexpr int kMaxPolyphony = 16;
    static constexpr int kMaxCategories = MiMOSoundBank::kMaxCategories;
    static constexpr int kMaxFlatPresets = 512;

    explicit SoundFontInstrumentProcessor(int initialLockedCategoryId = 0);
    ~SoundFontInstrumentProcessor() override;

    void reset(double sampleRate) noexcept override;
    void processBlock(float* left, float* right, int numSamples) noexcept override;

    void trigger(int subVoice, float velocity) noexcept override;
    void noteOff() noexcept override;
    void allNotesOffPanic() noexcept override;
    void triggerMidiNote(int midiNote, float velocity) noexcept override;
    void releaseMidiNote(int midiNote) noexcept override;
    void setTargetMidiNote(int midiNote) noexcept override;
    void setParameter(const juce::String& paramKey, float normalizedValue) override;

    // Configura isolamento categoria (0 = ALL SOUND BANK, 1..14 = Categoria specifica)
    void setLockedCategoryId(int catId);
    int getLockedCategoryId() const noexcept { return lockedCategoryId.load(std::memory_order_acquire); }

    // Controllo timbro:
    // - lockedCategoryId > 0 : 1..N_cat (indice locale 1-based nella categoria)
    // - lockedCategoryId == 0: 1..N_all (indice globale 1-based tra tutte le categorie)
    void setToneNumber(int toneNum, bool applyDefaultEnvelope = true);
    int getToneNumber() const noexcept { return currentToneNumber.load(std::memory_order_acquire); }
    int getCategoryId() const noexcept { return currentCategoryId.load(std::memory_order_acquire); }
    int getLocalPresetIndex() const noexcept { return currentLocalIndex.load(std::memory_order_acquire); }
    void setMidiBankAndProgram(int bank, int program0To127);

    // File .sf2 custom esterno opzionale
    bool loadSoundFontFile(const juce::File& file, juce::String& outSummary);
    void clearSoundFont();
    bool hasLoadedSoundFont() const noexcept { return sfLoaded.load(std::memory_order_acquire); }
    bool hasCustomSoundFont() const noexcept { return customUserSf2.load(std::memory_order_acquire); }
    juce::String getLoadedSoundFontPath() const;
    juce::String getLoadedSoundFontName() const;
    int getSoundFontPresetCount() const noexcept { return sfPresetCount.load(std::memory_order_acquire); }

    // Attacca sul message thread le copie leggere delle categorie gia' pre-caricate in background
    void attachReadyCategoryHandles();

private:
    struct FastPresetSlot
    {
        int categoryId = 1;
        int localIndex = 0;
        int bank = 0;
        int program = 0;
        bool isDrumKit = false;
        float defaultCutoffHz = 10500.0f;
        float defaultDecaySec = 1.65f;
    };

    struct FastCategorySlot
    {
        int id = 0;
        int firstGlobalIndex = 1;
        int presetCount = 0;
    };

    void rebuildFastLookupTables();
    void ensureCategoryLoadedSync(int catId);
    tsf* getActiveSfHandleLocked() const noexcept;
    void switchCategoryHandleLocked(int prevCatId, int newCatId, int newLocalIdx) noexcept;
    void noteOnVoiceInternal(int midiNote, float velocity, float autoGateSec) noexcept;
    void applyTonePresetLocked(bool applyDefaultEnvelope) noexcept;
    bool isActivePresetDrumKit() const noexcept;
    void tryAutoLoadSoundBanks();
    static uint32_t nextRand(uint32_t& state) noexcept;

    double sr = 48000.0;
    std::atomic<int> lockedCategoryId { 0 };
    std::atomic<int> currentToneNumber { 1 };
    std::atomic<int> currentCategoryId { 1 };
    std::atomic<int> currentLocalIndex { 0 };
    std::atomic<int> currentMidiBank { 0 };
    std::atomic<int> currentMidiProgram { 0 };
    std::atomic<bool> sfLoaded { false };
    std::atomic<bool> customUserSf2 { false };
    std::atomic<int> sfPresetCount { 0 };

    // Tabelle lock-free O(1) popolate al init (usate dall'audio thread in setParameter)
    std::array<FastPresetSlot, kMaxFlatPresets> fastPresets {};
    int fastPresetCount = 0;
    std::array<FastCategorySlot, kMaxCategories> fastCategories {};
    int fastCategoryCount = 0;
    bool useCuratedMiMOBank = false;

    float masterGain = 0.85f;
    float macroCutoffHz = 10500.0f;
    float macroResonance = 1.0f;
    float macroDecaySec = 1.65f;
    float decayNormalized = 0.385f;
    float timbreMorph = 0.25f;
    float customPitchNorm = 0.5f;
    bool hasCustomPitch = false;
    std::atomic<bool> userTouchedCutoff { false };
    std::atomic<uint64_t> pendingNoteOffLow { 0 };
    std::atomic<uint64_t> pendingNoteOffHigh { 0 };
    std::atomic<bool> pendingPanicAll { false };
    uint64_t blockCounter = 0;
    std::array<uint64_t, 128> lastNoteOnBlock {};
    std::atomic<int> currentPitchWheel14Bit { 8192 };
    int appliedPitchWheel14Bit = 8192;

    SVF_ZDF filterL;
    SVF_ZDF filterR;
    ct200::CT200DrumKit drumKit;
    std::array<ct200::CT200PolyVoice, kMaxPolyphony> voices;
    uint32_t rngState = 135792468u;
    int lastTriggeredNote = 60;

    mutable std::mutex sfSwapMutex;
    tsf* customSfHandle = nullptr;
    std::array<tsf*, kMaxCategories> categoryHandles {};
    std::array<float, 128> sfAutoGateRemainingSec {};
    int activeCategoryHandleId = 0;
    int lastAppliedCategoryId = -1;
    int lastAppliedPresetIndex = -1;
    int lastAppliedFallbackTone = -1;
    juce::String loadedSf2Path;
    juce::String loadedSf2Name;
    bool autoScanAttempted = false;

    std::array<float, 2048> sfWorkBuffer {};
};

} // namespace mimo::dsp
