#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "CanvasGraph.h"
#include "../Visual/VisualEffectProcessor.h"

namespace mimo
{

class MainComponent;

/**
 * Renderer & interaction handler for Binario 3 Visual & Luci modules (V4.6.2 - V4.6.3):
 * - vis-camera-in (Camera / Video In)
 * - vis-folder-deck (Visual & Clip Folder Deck + Scope Lock)
 * - vis-isf-shader (Shader ISF / GLSL)
 */
class VisualModuleUi
{
public:
    static bool isCameraInId(const juce::String& id) noexcept;
    static bool isFolderDeckId(const juce::String& id) noexcept;
    static bool isIsfShaderId(const juce::String& id) noexcept;
    static bool isBeatPulseId(const juce::String& id) noexcept;
    static bool isSynthGenId(const juce::String& id) noexcept;
    static bool isColorPaletteId(const juce::String& id) noexcept;
    static bool isLayerMixerId(const juce::String& id) noexcept;
    static bool isStageOutId(const juce::String& id) noexcept;
    static bool isWledOutId(const juce::String& id) noexcept;
    static bool isArtNetOutId(const juce::String& id) noexcept;
    static bool isHandledId(const juce::String& id) noexcept;

    static juce::StringArray getFilteredVisualPaths(const CanvasNode& node);

    static void paintIfHandled(juce::Graphics& g,
                               MainComponent& comp,
                               const CanvasNode& node,
                               const juce::Rectangle<float>& box,
                               int seed,
                               bool isNodeSelected,
                               juce::Colour glow);

    static bool handleMouseDownIfHandled(MainComponent& comp,
                                         CanvasNode& node,
                                         const juce::Point<float>& worldPt);

    static void syncStageProjectorFromGraph(MainComponent& comp);

private:
    static juce::Image getWebcamSnapshot(const MainComponent& comp);
    static mimo::visual::VisualPipelineSpec resolvePipelineInternal(const MainComponent& comp,
                                                                    const juce::String& targetNodeId,
                                                                    bool includeSelf,
                                                                    const juce::String& incomingPinFilter,
                                                                    juce::StringArray visited,
                                                                    int depth);
    static mimo::visual::VisualPipelineSpec resolveUpstreamPipeline(const MainComponent& comp,
                                                                    const juce::String& targetNodeId,
                                                                    bool includeSelfIfShader);
};

} // namespace mimo
