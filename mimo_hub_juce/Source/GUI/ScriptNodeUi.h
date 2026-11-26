#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "CanvasGraph.h"

namespace mimo
{

class MainComponent;

// ============================================================================
// UI Renderer, Floating Quick-Editor & Sync per Nodi Scripting Lua 5.4 (15.3)
// ============================================================================
class ScriptNodeUi
{
public:
    static bool isLuaNode(const CanvasNode& node) noexcept
    {
        return CanvasGraphHelper::isLuaScriptNodeId(node.id);
    }

    static juce::Rectangle<float> getStripBounds(const juce::Rectangle<float>& box) noexcept;
    static juce::Rectangle<float> getPickerButtonBounds(const juce::Rectangle<float>& box) noexcept;
    static juce::Rectangle<float> getPlayButtonBounds(const juce::Rectangle<float>& box) noexcept;
    static juce::Rectangle<float> getEditButtonBounds(const juce::Rectangle<float>& box) noexcept;
    static juce::Rectangle<float> getReloadButtonBounds(const juce::Rectangle<float>& box) noexcept;

    static void paintLuaControls(juce::Graphics& g,
                                 MainComponent& comp,
                                 const CanvasNode& node,
                                 const juce::Rectangle<float>& box,
                                 int seed);

    static bool handleMouseDown(MainComponent& comp,
                                CanvasNode& node,
                                const juce::Rectangle<float>& box,
                                const juce::Point<float>& worldPt,
                                const juce::MouseEvent& e);

    static void openScriptFilePickerForNode(MainComponent& comp, const juce::String& nodeId);
    static void openCodeEditorWindowForNode(MainComponent& comp, const juce::String& nodeId);
    static void closeEditorForNode(const juce::String& nodeId);
    static void closeAllEditors();
    static void pollLuaNodesUiSync(MainComponent& comp, bool& needsRepaint);

    // Bridge per editor live flottante (accesso incapsulato a MainComponent::audioEngine)
    static juce::String fetchSourceForEditor(MainComponent& comp, const juce::String& nodeId);
    static bool applySourceFromEditor(MainComponent& comp, const juce::String& nodeId, const juce::String& code);
    static bool reloadDiskForEditor(MainComponent& comp, const juce::String& nodeId, juce::String& outNewSource);
    static void fetchStatusForEditor(MainComponent& comp, const juce::String& nodeId,
                                     juce::String& outMsg, bool& outIsError);
};

} // namespace mimo
