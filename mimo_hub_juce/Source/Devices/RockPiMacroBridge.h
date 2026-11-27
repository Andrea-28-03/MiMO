#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "../GUI/CanvasGraph.h"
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
 * Ponte Macro Unificato Rock Pi 3.5" (480x320 SPI + 8 Encoder) & Avviso Offline MiMO Lite (V4.6.4).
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

} // namespace mimo
