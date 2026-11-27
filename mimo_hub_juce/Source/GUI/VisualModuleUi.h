#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "CanvasGraph.h"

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
};

} // namespace mimo
