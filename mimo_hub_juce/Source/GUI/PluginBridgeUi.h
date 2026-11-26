#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "CanvasGraph.h"

namespace mimo
{

class MainComponent;

// ============================================================================
// UI Renderer & Click Handler dedicato alle card Plugin VST3 (Moduli B - 15.1)
// ============================================================================
class PluginBridgeUi
{
public:
    static bool isVst3Node(const CanvasNode& node) noexcept
    {
        return CanvasGraphHelper::isVst3NodeId(node.id);
    }

    static juce::Rectangle<float> getStripBounds(const CanvasNode& node, const juce::Rectangle<float>& box) noexcept;
    static juce::Rectangle<float> getPickerButtonBounds(const CanvasNode& node, const juce::Rectangle<float>& box) noexcept;
    static juce::Rectangle<float> getGuiButtonBounds(const CanvasNode& node, const juce::Rectangle<float>& box) noexcept;
    static juce::Rectangle<float> getLearnButtonBounds(const CanvasNode& node, const juce::Rectangle<float>& box) noexcept;
    static juce::Rectangle<float> getMacroToggleBounds(const CanvasNode& node, const juce::Rectangle<float>& box) noexcept;

    static void paintVst3Controls(juce::Graphics& g,
                                  MainComponent& comp,
                                  const CanvasNode& node,
                                  const juce::Rectangle<float>& box,
                                  int seed);

    static bool handleMouseDown(MainComponent& comp,
                                CanvasNode& node,
                                const juce::Rectangle<float>& box,
                                const juce::Point<float>& worldPt,
                                const juce::MouseEvent& e);

    // Gestione stato, scelta file .vst3, editor e sync UI (mantiene MainComponent compatto)
    static void openFilePickerForNode(MainComponent& comp, const juce::String& nodeId);
    static void captureAllVst3NodeStates(MainComponent& comp);
    static void pollVst3NodesUiSync(MainComponent& comp, bool& needsRepaint);
};

} // namespace mimo
