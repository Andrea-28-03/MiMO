#pragma once

#include "../../NodeAudioProcessor.h"
#include "PluginHostManager.h"
#include <array>
#include <atomic>
#include <memory>
#include <mutex>
#include <vector>

namespace mimo::dsp
{

// ============================================================================
// Stati UX espliciti del Bridge Plugin Esterno (Profilo B / ux-architect)
// ============================================================================
enum class PluginBridgeState
{
    Empty = 0,   // Nessun .vst3 selezionato ancora -> CTA "[Scegli Plugin VST3...]"
    Loading = 1, // Istanziazione in corso su thread worker
    Active = 2,  // Plugin operativo in tempo reale
    Error = 3    // File mancante o errore di caricamento -> "[Ricollega]"
};

struct Vst3ParamChoice
{
    int paramIndex = -1;
    juce::String name;
    float normalizedValue = 0.0f;
    juce::String currentText;
};

struct Vst3MacroUiState
{
    int paramIndex = -1;
    juce::String paramName;
    float valueNorm = 0.5f;
    juce::String valueText;
};

// ============================================================================
// Vst3BridgeProcessor: Bridge Real-Time Audio-Safe per Plugin VST3 (Moduli B)
// ============================================================================
class Vst3BridgeProcessor : public mimo::audio::NodeAudioProcessor,
                            private juce::AudioProcessorListener
{
public:
    static constexpr int kMaxMacros = 8;

    explicit Vst3BridgeProcessor(bool defaultAsInstrument = false);
    ~Vst3BridgeProcessor() override;

    // Interfaccia NodeAudioProcessor (chiamate DSP e routing reali)
    void reset(double sampleRate) noexcept override;
    void processBlock(float* left, float* right, int numSamples) noexcept override;
    void trigger(int voiceIndex, float velocity) noexcept override;
    void noteOff() noexcept override;
    void triggerMidiNote(int midiNote, float velocity) noexcept override;
    void releaseMidiNote(int midiNote) noexcept override;
    void allNotesOffPanic() noexcept override;
    bool shouldResetOnPanic() const noexcept override { return false; }
    void setParameter(const juce::String& paramKey, float normalizedValue) override;
    void setBpm(float newBpm) override;

    // Caricamento asincrono / sincrono sicuro di un plugin esterno
    void loadPluginAsync(const ExternalPluginDescriptor& desc,
                         const juce::String& initialBase64State = {},
                         const std::array<int, kMaxMacros>* restoredMacroIndices = nullptr);
    void loadPluginFromIdOrPathAsync(const juce::String& pluginId,
                                     const juce::String& pluginPath,
                                     const juce::String& initialBase64State = {},
                                     const std::array<int, kMaxMacros>* restoredMacroIndices = nullptr);
    void unloadPlugin();

    // Stato UX leggibile dal thread UI
    PluginBridgeState getBridgeState() const noexcept { return bridgeState.load(std::memory_order_acquire); }
    juce::String getStatusMessage() const;
    juce::String getLoadedPluginName() const;
    juce::String getLoadedPluginIdentifier() const;
    juce::String getLoadedPluginPath() const;
    bool isLoadedPluginInstrument() const noexcept { return loadedIsInstrument.load(std::memory_order_acquire); }

    // Gestione 4-8 Macro & Auto-Learn al tocco della GUI originale
    void setMacroCount(int count) noexcept
    {
        activeMacroCount.store(juce::jlimit(1, kMaxMacros, count), std::memory_order_release);
        macroCacheStale.store(true, std::memory_order_release);
        uiSyncDirty.store(true, std::memory_order_release);
    }
    int getMacroCount() const noexcept { return activeMacroCount.load(std::memory_order_acquire); }

    void assignMacroParameter(int macroSlot, int pluginParamIndex);
    void setLearnSlot(int macroSlot) noexcept; // -1 per disattivare Learn
    int getLearnSlot() const noexcept { return learnSlot.load(std::memory_order_acquire); }

    Vst3MacroUiState getMacroUiState(int macroSlot) const;
    std::array<int, kMaxMacros> getMacroParamIndices() const;
    std::vector<Vst3ParamChoice> getAvailableParameters() const;

    // Persistenza stato interno del plugin (Base64)
    juce::String captureStateBase64() const;

    // Accesso protetto per apertura/gestione finestra Editor nativa
    juce::AudioProcessorEditor* createNativeEditorIfSupported();
    bool hasNativeEditor() const;
    void fillStatusSnapshot(PluginBridgeState& outState,
                            juce::String& outName,
                            juce::String& outStatus,
                            juce::String& outId,
                            juce::String& outPath,
                            bool& outIsInst,
                            bool& outHasEd,
                            int& outLearn,
                            int& outMacroCount) const;

    // Flag per sincronizzare la UI della Card (caricamento finito o Learn acquisito)
    bool consumeUiSyncDirty() noexcept { return uiSyncDirty.exchange(false, std::memory_order_acq_rel); }
    void refreshMacroMetadataCacheIfNeeded();

    // Richiesta opzionale da callback pre-distruzione finestra editor (da invocare prima di distruggere il nodo)
    void setBeforePluginUnloadCallback(std::function<void()> cb);

private:
    struct AliveToken
    {
        std::atomic<bool> dead { false };
        std::atomic<uint64_t> generation { 0 };
    };

    struct QueuedMidiMsg
    {
        uint8_t status = 0; // 1 = noteOn, 2 = noteOff, 3 = allNotesOff
        uint8_t note = 60;
        uint8_t velocity = 100;
    };

    void pushMidiEvent(uint8_t status, int note, float velNorm) noexcept;
    void applyDefaultMacrosLocked();
    void updateMacroMetadataCacheLocked();
    void finishPluginAttach(std::unique_ptr<juce::AudioPluginInstance> inst,
                            const ExternalPluginDescriptor& desc,
                            const juce::String& base64State,
                            const std::array<int, kMaxMacros>& macros,
                            bool useRestoredMacros,
                            const juce::String& errorMsg);

    // juce::AudioProcessorListener
    void audioProcessorParameterChanged(juce::AudioProcessor* processor, int parameterIndex, float newValue) override;
    void audioProcessorChanged(juce::AudioProcessor* processor, const ChangeDetails& details) override;

    // Sincronizzazione Audio / UI / Loader
    mutable juce::SpinLock processLock;
    std::unique_ptr<juce::AudioPluginInstance> pluginInstance;
    std::shared_ptr<AliveToken> aliveToken;
    std::function<void()> beforeUnloadCb;
    std::mutex unloadCbMutex;

    // Buffer pre-allocati per rendering a zero allocazioni real-time
    juce::AudioBuffer<float> scratchBuffer;
    juce::MidiBuffer midiBuffer;
    std::array<QueuedMidiMsg, 256> midiRing {};
    std::atomic<int> midiRingHead { 0 };
    std::atomic<int> midiRingTail { 0 };
    juce::SpinLock midiRingWriteLock;

    double currentSampleRate = 48000.0;
    int preparedBlockSize = 512;
    int activePluginInputs = 2;
    int activePluginOutputs = 2;
    int autoGateSamplesRemaining = 0;
    int autoGateNote = 60;
    std::atomic<float> cachedBpm { 120.0f };

    // Stato descrittivo protetto da mutex separato (solo control/UI thread)
    mutable std::mutex metaMutex;
    ExternalPluginDescriptor currentDesc;
    juce::String statusMessage { "Nessun plugin VST3 selezionato" };
    juce::String cachedBase64State;
    std::array<juce::String, kMaxMacros> macroNames;
    std::array<juce::String, kMaxMacros> macroValueTexts;

    std::atomic<PluginBridgeState> bridgeState { PluginBridgeState::Empty };
    std::atomic<bool> loadedIsInstrument { false };
    std::atomic<bool> defaultInstrumentHint { false };
    std::atomic<bool> cachedHasEditor { false };
    std::atomic<bool> uiSyncDirty { false };
    std::atomic<bool> macroCacheStale { false };
    std::atomic<bool> shuttingDown { false };
    std::atomic<bool> panicSilencePending { false };
    std::atomic<double> lastMetaRefreshMs { 0.0 };

    std::atomic<int> activeMacroCount { 4 };
    std::atomic<int> learnSlot { -1 };
    std::array<std::atomic<int>, kMaxMacros> macroParamIndices;
    std::array<std::atomic<float>, kMaxMacros> macroNormalizedValues;
};

} // namespace mimo::dsp
