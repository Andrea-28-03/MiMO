#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "../GUI/CanvasGraph.h"
#include "IConsoleTransport.h"
#include <array>
#include <memory>
#include <vector>

namespace mimo
{

class MainComponent;

struct RockPiMacroSlot
{
    int index = 0; // 0..7 -> M1..M8
    juce::String nodeId;
    juce::String paramKey;
    juce::String label;
    float normalizedValue = 0.5f;
    juce::String formattedValue;
    juce::Colour colour;
};

struct MimoLiteCompatibilityReport
{
    bool standaloneReady = true;
    int vst3Count = 0;
    int heavyVisualCount = 0;
    juce::StringArray reasons;

    juce::String getBadgeText() const;
};

/**
 * Ponte Macro Unificato per la Base Centrale (MiMO Core ESP32-S3 & futuro MiMO Pro).
 */
class RockPiMacroBridge
{
public:
    static std::vector<RockPiMacroSlot> collectUnifiedMacros(const std::vector<CanvasNode>& nodes);

    static MimoLiteCompatibilityReport inspectStandaloneCompatibility(const std::vector<CanvasNode>& nodes);

    static bool sendDisplaySnapshotUdp(const std::vector<RockPiMacroSlot>& slots,
                                       const juce::String& sceneName,
                                       const juce::String& host = "127.0.0.1",
                                       int port = 9001);

    static bool applyHardwareEncoderDelta(MainComponent& comp, int slotIndex, float deltaNorm);
};

/**
 * Controller Hardware Agnostico per MiMO Core (3 Encoder EC11 + 5 Switch S1-S5 + Pedale TRS).
 * Comunica tramite IConsoleTransport (Esp32SerialTransport) inviando solo diff al display LVGL (no touch).
 */
class HardwareConsoleController
{
public:
    explicit HardwareConsoleController(std::unique_ptr<IConsoleTransport> customTransport = nullptr);
    ~HardwareConsoleController();

    void start();
    void stop();
    bool isConnected() const;
    juce::String getStatusText() const;

    void processInboundAndSyncDisplay(MainComponent& comp, double nowSec);

private:
    void handleInboundEvent(MainComponent& comp, const ConsoleInboundEvent& ev);
    void syncDisplayDiffs(MainComponent& comp, double nowSec);

    std::unique_ptr<IConsoleTransport> transport;
    bool workspaceUnlocked = false;
    uint8_t activeStudioSlot = 0;
    bool pedalArmed = true;

    bool hasSentInitialSnapshot = false;
    double lastContinuousSyncSec = 0.0;
    double lastHeartbeatSec = 0.0;
    ConsoleSystemState lastSysState {};
    std::array<ConsoleMacroSlot, 3> lastMacroSlots {};
    ConsoleLedState lastLedState {};
};

} // namespace mimo
