#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "../Data/ScopeLock.h"
#include "MiMOLookAndFeel.h"
#include <vector>
#include <array>
#include <cmath>

namespace mimo
{

// =============================================================================
// Enums del Canvas e Workspace
// =============================================================================
enum class NodeType
{
    RockPiCentral,
    HardwareModule,
    NestedEffect,
    InstrumentNode,
    MasterOut,
    SongMixer
};

enum class ActiveTab
{
    Studio,
    Timeline,
    Live,
    Community,
    Design
};

enum class LooperState
{
    Idle,
    Recording,
    Playing,
    Overdubbing
};

enum class DragMode
{
    None,
    PanCanvas,
    MoveNode,
    MoveInnerBlock,
    TurnKnob,
    TurnInnerKnob,
    DrawCable,
    DragSidebarItem,
    DragPolaroid,
    DragMicSensitivity,
    DragCanvasMicSensitivity,
    DragCameraSensitivity,
    DragSettingsVolume,
    DragSidebarScroll,
    LassoSelection,
    MoveGroup,
    ResizeGroup,
    ResizePhraseNode,
    InteractModule
};

// =============================================================================
// Strutture Dati del Grafo a Nodi (STUDIO & Nodi Nested)
// =============================================================================
struct KnobParam
{
    enum class ControlStyle : uint8_t
    {
        Knob = 0,
        ToggleButton = 1,
        Fader = 2
    };

    juce::String key;
    juce::String label;
    float minVal = 0.0f;
    float maxVal = 100.0f;
    float value = 50.0f;
    float defaultVal = 50.0f;
    juce::String unit;
    bool isExposed = true;
    ControlStyle controlStyle = ControlStyle::Knob;

    float getNormalized() const;
    void setFromNormalized(float norm);
    juce::String getFormattedValue() const;
};

struct InnerFaustBlock
{
    juce::String id;
    juce::String label;
    juce::String faustCode;
    juce::Colour colour;
    bool isLfo = false;
    juce::Point<float> pos;
    std::vector<KnobParam> params;
};

struct ModOutputDef
{
    juce::String key;
    juce::String label;
    juce::Colour colour;
};

struct NodeOutputDef
{
    juce::String pinId;       // es. "mod:x", "trigger:out", "trigger:pinch_idx"
    juce::String label;       // es. "Asse X (Orizz.)", "Pinch Indice"
    juce::Colour colour;      // es. crayonCyan, crayonCherry, 0xFFFF7A18
    bool isTrigger = false;   // true -> Diamond pin, false -> Tri pin
    juce::String hint;        // es. "(tira verso manopola)", "(verso TRIG strumento)"
    bool isEnabled = true;    // Abilitazione individuale della singola gesture / pin
};

struct NodeOutputGroup
{
    juce::String id;          // es. "eye_palm", "eye_fingers", "eye_pinches", "eye_sec"
    juce::String name;        // es. "Palmo 3D (DX)", "Dita & Falangi (DX)"
    juce::String parentGroup; // es. "eye_dx" o "eye_sx" (vuoto se gruppo radice)
    bool isExpanded = false;  // Aperto o Chiuso a tendina
    bool isEnabled = true;    // Abilitato o Disabilitato (Interruttore ON/OFF)
    std::vector<NodeOutputDef> items;
};

struct MixerChannel
{
    juce::String id;           // "ch1", "ch2", ...
    juce::String label = "Traccia"; // Editable label (es. "Batteria", "Basso", etc.)
    float volume = 1.0f;       // 0.0 - 1.5
    float pan = 0.0f;          // -1.0 - +1.0
    float eqLow = 0.0f;        // -18 - +18 dB
    float eqMid = 0.0f;        // -18 - +18 dB
    float eqHigh = 0.0f;       // -18 - +18 dB
    bool mute = false;
    bool solo = false;
    bool isAutoMimo = false;           // true = sezione dedicata automatica per modulo collegato a MiMO (senza pin sotto)
    juce::String boundSourceNodeId;    // ID del modulo collegato a MiMO (es. "hw-drum", "hw-eye")
    juce::String inputPinId;           // es. "audio:ch1" per i canali aperti dall'utente
    juce::Colour colour = juce::Colour(0xFFE9B949);

    MixerChannel() = default;
    MixerChannel(const juce::String& chLabel, float low = 0.0f, float mid = 0.0f, float high = 0.0f, float vol = 1.0f, bool m = false, bool s = false, float p = 0.0f)
        : label(chLabel), volume(vol), pan(p), eqLow(low), eqMid(mid), eqHigh(high), mute(m), solo(s) {}
    MixerChannel(const juce::String& chId, const juce::String& chLabel, float vol, float p = 0.0f)
        : id(chId), label(chLabel), volume(vol), pan(p) {}
};

struct CanvasGroup
{
    juce::String id;
    juce::String name = "Nuovo Gruppo";
    juce::Rectangle<float> bounds;
    juce::Colour crayonColour = juce::Colour(0xFF8FB996);
    juce::Colour colour = juce::Colour(0xFF8FB996);
    std::vector<juce::String> memberNodeIds;
    std::vector<juce::String> nodeIds;
    bool isRenaming = false;
    bool isSelected = false;

    // V4.9.3: Gruppi Collassabili ("Track Card")
    bool isCollapsed = false;
    bool isMuted = false;
    bool isSoloed = false;
    float groupVolume = 1.0f;
    juce::Rectangle<float> expandedBounds;
};

struct CanvasNode
{
    juce::String id;
    NodeType type = NodeType::HardwareModule;
    juce::String label;
    juce::String subtitle;
    juce::String portBadge;
    juce::Point<float> pos;         // Coordinate correnti nel Canvas Infinito
    juce::Point<float> targetPos;   // Coordinate target per l'allargamento fluido
    bool isAnimatingPos = false;
    juce::Point<float> size;
    juce::Colour crayonColour = juce::Colours::transparentBlack;
    bool hasInstrument = false;
    juce::String instrumentName;
    juce::String instrumentEngine;
    std::vector<ModOutputDef> modOutputs;
    std::vector<NodeOutputGroup> outputGroups; // Gruppi a tendina espandibili / collassabili
    std::vector<InnerFaustBlock> innerBlocks;
    std::vector<InnerFaustBlock> originalBlocks; // Snapshot di fabbrica per ripristino preset (Fase 9.3)
    std::vector<KnobParam> directParams;       // Usato da MasterOut e nodi strumento
    std::vector<MixerChannel> mixerChannels;   // Canali del Song Part Mixer (P.8)
    int targetNote = 60;                       // Nota MIDI target C3 per nodi strumento e trig (P.10)
    bool isVerticalFlow = false; // Se true: audio:in dal basso, audio:out dall'alto
    bool isIntegratedMic = false;
    bool isIntegratedCamera = false;
    bool isBypassed = false;
    float peakLevel = 0.0f;
    bool isDrumAdvanced = false;
    int drumEditVoice = 0; // 0: Kick, 1: Snare, 2: Hat, 3: Tom
    int drumPresetIdx = 0; // 0: 808 Studio, 1: Acoustic, 2: Electro, 3: Lofi
    bool hasHardwareInstLink = false;  // True se inst:in e' collegato a un Modulo Hardware (nasconde audio:out)
    bool triggerInResetMode = false;   // Selettore sequencers: false = STEP (+1 passo), true = RESET (passo 1)
    int toneNumber = 0;                // 0 = synth legacy, >=1 = Indice preset locale (categoria) o globale (ALL SOUND BANK)
    int bankIndex = 0;                 // Indice categoria 0-based (0..13)
    juce::String sf2FilePath;          // Percorso file .sf2 custom esterno caricato su questo strumento
    juce::String catalogSourceId;      // ID catalogo quando lo strumento viene sostituito live dalla Timeline/Inspector
    int phraseBlockCount = 4;          // Numero blocchi attivi per Phrase-Seq Song Director (2..8)

    // V4.2: Passaporto Unico Data-Driven (.mimomod) & Progressive Disclosure
    juce::String mimoModId;
    bool showExpertParams = false;

    // V4.4: Suite Sampling & Scope Lock
    juce::String sampleFilePath;
    int samplerMode = 0; // 0 = Colpo (One-Shot), 1 = Melodia
    bool samplerReverse = false;
    bool samplerLoop = false;
    bool samplerRecording = false;
    int samplerRecStartIdx = 0;
    int samplerSliceCount = 8;
    bool granularFreeze = false;
    std::array<juce::String, 8> padSamplePaths;
    mimo::data::ScopeLockState scopeLock;

    // V4.6: Visual & Luci (Binario 3 Disaccoppiato)
    juce::String visualClipPath;
    int visualPresetIdx = 0;
    bool visualMirror = false;
    bool visualOutputEnabled = false;
    juce::String visualTargetIp = "192.168.4.1";
    int visualUniverse = 0;
    int visualCameraDeviceIdx = -1;
    bool visualAutoBeat = true;
    float visualPulseValue = 0.0f;
    double visualLastBeatMs = 0.0;
    int seqViewMode = 0;
    int seqOctaveOffset = 1;
    int seqSelectedTrack = 0;
    int drumPage = 0;
    bool drumFillHeld = false;
    bool pianoScaleFold = false;
    int pianoChordStamp = 0;
    int circleRingCount = 4;

    // Moduli B (15.1): Persistenza Plugin Esterni VST3 ("Plugin Bridge")
    juce::String vst3PluginId;
    juce::String vst3PluginPath;
    juce::String vst3StateBase64;
    int vst3MacroCount = 4;
    std::array<int, 8> vst3MacroParamIndices = { -1, -1, -1, -1, -1, -1, -1, -1 };

    // Moduli C (15.3): Persistenza Script Lua 5.4 ("Moduli Community")
    juce::String luaScriptPath;
    juce::String luaScriptInline;
    juce::String luaLastError;
    int luaSyncVersion = 0;
    int luaLastStep = -1;

    // V4.7.4: Confronto rapido A/B su Strumenti ed Effetti
    bool abSlotBActive = false;
    bool hasAbSnapshot = false;
    std::vector<KnobParam> abAltDirectParams;
    std::vector<InnerFaustBlock> abAltInnerBlocks;

    // V4.9.1: Varianti Pattern A-D per arrangiamento Song Map
    int activePatternVariant = 0;
    std::array<juce::String, 4> patternVariantSnapshots;

    // Tastiera PC (QWERTY) integrata nel modulo Tastiera MIDI / PC
    bool pcKeyboardMode = true;

    static constexpr float kVisionCamBoxHeight = 104.0f;
    static constexpr float kVisionOutputsTopOffset = 180.0f;

    bool isHandVisionNode() const
    {
        return isIntegratedCamera || id == "hw-eye" || id == "hw-webcam";
    }

    bool isFaceVisionNode() const
    {
        return id == "hw-brows" || id == "hw-eyes" || id == "hw-smile" || id == "hw-mustache";
    }

    bool isBodyVisionNode() const
    {
        return id == "hw-body";
    }

    bool isGestureVisionNode() const
    {
        return id == "hw-gest-hands" || id == "hw-gest-face" || id == "hw-gest-body"
            || id == "hw-gest-social" || id == "hw-crowd-space";
    }

    bool isAnyVisionNode() const
    {
        return isHandVisionNode() || isFaceVisionNode() || isBodyVisionNode() || isGestureVisionNode();
    }
};

struct CanvasCable
{
    juce::String id;
    juce::String sourceNodeId;
    juce::String sourcePinId;
    juce::String targetNodeId;
    juce::String targetPinId;
    bool isModulation = false;
    juce::Colour colour = MiMOLookAndFeel::fountainInk;
    std::vector<juce::Point<float>> freehandNorm;
    bool isTrigger = false;
    bool isSync = false;

    // V4.9.3: Bus Wireless Nominati
    bool isWirelessBus = false;
    juce::String busName;
};

struct GraphSnapshot
{
    std::vector<CanvasNode> nodes;
    std::vector<CanvasCable> cables;
    std::vector<CanvasGroup> groups;
};

// =============================================================================
// Catalogo Sidebar Destra (Strumenti ed Effetti)
// =============================================================================
struct CatalogItem
{
    juce::String id;
    juce::String category;
    juce::String name;
    juce::String engine;
    juce::String hint;
    juce::Colour colour;
    bool isEffect = false;
    bool isIntegrated = false;
    std::vector<InnerFaustBlock> templateBlocks;
    juce::String subCategory; // Sottocartella per organizzazione gerarchica (P.4)
    juce::String vst3PluginId;
    juce::String vst3PluginPath;
    juce::String luaScriptPath;
};

// =============================================================================
// Sistema Polaroid & Workspace LIVE
// =============================================================================
struct PolaroidItem
{
    juce::String id;
    juce::String autoName;
    juce::String title;
    juce::String timestamp;
    juce::String engineType = "hybrid"; // "sfizz", "faust", "hybrid"
    int bpm = 112;
    float rotationDeg = 0.0f;
    std::vector<std::pair<juce::String, juce::Colour>> badges;
    int nodeCount = 0;
    int cableCount = 0;
    int modCount = 0;
    juce::Image previewImage;
    GraphSnapshot snapshot;
    bool isValid = false;
};

// =============================================================================
// Hit-Test per Pin e Manopole
// =============================================================================
struct PinHit
{
    juce::String nodeId;
    juce::String pinId;
    bool isOutput = false;
    bool isMod = false;
    juce::Colour colour = MiMOLookAndFeel::fountainInk;
    juce::Point<float> worldPos;
    juce::Point<float> normal { 0.0f, 0.0f }; // Direzione di uscita o ingresso presa
    MiMOLookAndFeel::PinShapeType shapeType = MiMOLookAndFeel::PinShapeType::AudioCircle;
};

struct KnobHit
{
    juce::String nodeId;
    juce::String blockId;
    juce::String paramKey;
    juce::Rectangle<float> worldBounds;
};

// =============================================================================
// Metodi di Calcolo Geometrico e Topologico del Canvas
// =============================================================================
struct CanvasGeometry
{
    static juce::Point<float> screenToWorld(juce::Point<float> screenPt, juce::Point<float> offset, float zoom) noexcept;
    static juce::Point<float> worldToScreen(juce::Point<float> worldPt, juce::Point<float> offset, float zoom) noexcept;
    static juce::Rectangle<float> worldToScreenRect(juce::Rectangle<float> worldRect, juce::Point<float> offset, float zoom) noexcept;

    static float getNodeCalculatedHeight(const CanvasNode& node);
    static std::vector<PinHit> collectAllPins(const std::vector<CanvasNode>& nodes);
    static bool arePinsCompatible(const PinHit& pinA, const PinHit& pinB);
    static juce::Point<float> getPinWorldPos(const std::vector<CanvasNode>& nodes, const juce::String& nodeId, const juce::String& pinId);
    static juce::Point<float> getPinNormal(const std::vector<CanvasNode>& nodes, const juce::String& nodeId, const juce::String& pinId);
    static std::vector<KnobHit> collectCanvasKnobs(const std::vector<CanvasNode>& nodes);

    static juce::String findAudioCableNear(const std::vector<CanvasCable>& cables, const std::vector<CanvasNode>& nodes,
                                           juce::Point<float> worldPt, float maxDist = 20.0f);
    static juce::String findHwModuleAt(const std::vector<CanvasNode>& nodes, juce::Point<float> worldPt);
};

// =============================================================================
// Helper di Creazione Nodi dal Catalogo
// =============================================================================
struct CanvasGraphHelper
{
    static CanvasNode createFxNodeFromCatalog(const CatalogItem& fx, juce::Point<float> worldPos, int uniqueSeed, bool isVertical = false);
    static CanvasNode createInstrumentNodeFromCatalog(const CatalogItem& item, juce::Point<float> worldPos, int uniqueSeed = 1);

    static inline juce::Rectangle<float> getBypassButtonBounds(const juce::Rectangle<float>& box) noexcept
    {
        return { box.getRight() - 50.0f, box.getY() + 8.0f, 20.0f, 18.0f };
    }

    static inline juce::Rectangle<float> getTriggerModePillBounds(const juce::Rectangle<float>& box) noexcept
    {
        return { box.getRight() - 88.0f, box.getY() + 8.0f, 58.0f, 18.0f };
    }

    static inline bool supportsTriggerModeSelector(const juce::String& nodeId) noexcept
    {
        return nodeId.containsIgnoreCase("circle-sequencer") || nodeId.containsIgnoreCase("circle_seq") ||
               nodeId.containsIgnoreCase("drum-grid") || nodeId.containsIgnoreCase("drum_grid") ||
               nodeId.containsIgnoreCase("piano-roll") || nodeId.containsIgnoreCase("piano_roll") ||
               nodeId.containsIgnoreCase("sequencer") || nodeId.containsIgnoreCase("arpeggiat") ||
               nodeId.containsIgnoreCase("grids") || nodeId.containsIgnoreCase("marbles") ||
               nodeId.containsIgnoreCase("stochas") || nodeId.containsIgnoreCase("parsimonious") ||
               nodeId.containsIgnoreCase("harmonic-brain") || nodeId.containsIgnoreCase("clocked-master") ||
               nodeId.containsIgnoreCase("master-clock") || nodeId.containsIgnoreCase("phrase-director") ||
               nodeId.startsWithIgnoreCase("buddy-drummer") || nodeId.startsWithIgnoreCase("buddy-bass") ||
               nodeId.startsWithIgnoreCase("buddy-piano") || nodeId.startsWithIgnoreCase("buddy-guitar") ||
               nodeId.startsWithIgnoreCase("buddy-melody");
    }

    static inline bool isVisualNodeId(const juce::String& nodeId) noexcept
    {
        return nodeId.startsWithIgnoreCase("vis-");
    }

    static inline bool isUtilityNodeId(const juce::String& nodeId) noexcept
    {
        return nodeId.startsWithIgnoreCase("ut-") || nodeId.startsWithIgnoreCase("util-") ||
               nodeId.startsWithIgnoreCase("mod-") || nodeId.startsWithIgnoreCase("buddy-") ||
               nodeId.startsWithIgnoreCase("arp-") || nodeId.startsWithIgnoreCase("track-") ||
               nodeId.startsWithIgnoreCase("vis-") ||
               nodeId.containsIgnoreCase("lfo") || nodeId.containsIgnoreCase("follower") ||
               nodeId.containsIgnoreCase("scale") || nodeId.containsIgnoreCase("looper") ||
               nodeId.containsIgnoreCase("sequencer") || nodeId.containsIgnoreCase("arpeggiat") ||
               nodeId.containsIgnoreCase("chord") || nodeId.containsIgnoreCase("clock") ||
               nodeId.containsIgnoreCase("harmonic-brain") || nodeId.containsIgnoreCase("phrase-director") ||
               nodeId.startsWithIgnoreCase("ext-lua-");
    }

    static inline void syncSequencerNodeWidthForSteps(CanvasNode& n, int activeSteps) noexcept
    {
        const int visCols = juce::jlimit(4, 32, activeSteps);
        if (n.id.containsIgnoreCase("drum-grid") || n.id.containsIgnoreCase("drum_grid"))
        {
            const float neededW = 168.0f + static_cast<float>(visCols) * 18.0f;
            n.size.x = std::max(380.0f, neededW);
        }
        else if (n.id.containsIgnoreCase("piano-roll") || n.id.containsIgnoreCase("piano_roll"))
        {
            const float neededW = 100.0f + static_cast<float>(visCols) * 18.5f;
            n.size.x = std::max(360.0f, neededW);
        }
        else if (n.id.containsIgnoreCase("sequencer") && !n.id.containsIgnoreCase("circle") && !n.id.containsIgnoreCase("stochas"))
        {
            const float neededW = 36.0f + static_cast<float>(visCols) * 19.0f;
            n.size.x = std::max(295.0f, neededW);
        }
    }

    static inline juce::Rectangle<float> getVuMeterBounds(const juce::Rectangle<float>& box) noexcept
    {
        return { box.getX() + 14.0f, box.getBottom() - 10.0f, box.getWidth() - 28.0f, 4.0f };
    }

    static inline bool isUniversalBankNode(const CanvasNode& node) noexcept
    {
        return node.id.startsWithIgnoreCase("ins-bank-all")
            || node.instrumentEngine.containsIgnoreCase("MiMO Universal")
            || (node.id.containsIgnoreCase("ins-ct") && !node.id.startsWithIgnoreCase("ins-cat-"));
    }

    static inline int getLockedCategoryId(const CanvasNode& node) noexcept
    {
        if (node.id.startsWithIgnoreCase("ins-cat-"))
        {
            const juce::String tail = node.id.fromFirstOccurrenceOf("ins-cat-", false, true);
            const int catId = tail.upToFirstOccurrenceOf("-", false, false).getIntValue();
            if (catId >= 1 && catId <= 32)
                return catId;
        }
        return 0;
    }

    static inline bool supportsCt200ToneSelector(const CanvasNode& node) noexcept
    {
        const juce::String src = node.catalogSourceId.isNotEmpty() ? node.catalogSourceId : node.id;
        return node.toneNumber > 0
            || src.startsWithIgnoreCase("ins-bank-all")
            || src.startsWithIgnoreCase("ins-cat-")
            || src.containsIgnoreCase("ins-ct")
            || node.instrumentEngine.containsIgnoreCase("MiMO")
            || node.instrumentEngine.containsIgnoreCase("CT-S200");
    }

    static inline juce::Rectangle<float> getTonePrevButtonBounds(const juce::Rectangle<float>& box) noexcept
    {
        return { box.getX() + 42.0f, box.getY() + 58.0f, 20.0f, 21.0f };
    }

    static inline juce::Rectangle<float> getToneLcdBounds(const juce::Rectangle<float>& box) noexcept
    {
        return { box.getX() + 64.0f, box.getY() + 58.0f, box.getWidth() - 134.0f, 21.0f };
    }

    static inline juce::Rectangle<float> getToneNextButtonBounds(const juce::Rectangle<float>& box) noexcept
    {
        return { box.getRight() - 68.0f, box.getY() + 58.0f, 20.0f, 21.0f };
    }

    static inline juce::Rectangle<float> getSf2LoadButtonBounds(const juce::Rectangle<float>& box) noexcept
    {
        return { box.getRight() - 45.0f, box.getY() + 58.0f, 35.0f, 21.0f };
    }

    static inline bool isVst3NodeId(const juce::String& nodeId) noexcept
    {
        return nodeId.startsWithIgnoreCase("ext-vst3-");
    }

    static inline bool isVst3InstrumentNodeId(const juce::String& nodeId) noexcept
    {
        return nodeId.startsWithIgnoreCase("ext-vst3-inst");
    }

    static inline bool isLuaScriptNodeId(const juce::String& nodeId) noexcept
    {
        return nodeId.startsWithIgnoreCase("ext-lua-");
    }
};

} // namespace mimo
