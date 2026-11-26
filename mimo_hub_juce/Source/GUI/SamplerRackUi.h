#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "CanvasGraph.h"

namespace mimo
{

class MainComponent;

/**
 * Renderer & interaction handler for V4.4.4 sampling instruments:
 * Sample Pad Rack (4-8 pads for Piezo P1), Beat Slicer (4-16 slices), Granular Cloud.
 */
class SamplerRackUi
{
public:
    static bool isPadRackId(const juce::String& id) noexcept;
    static bool isBeatSlicerId(const juce::String& id) noexcept;
    static bool isGranularCloudId(const juce::String& id) noexcept;
    static bool isHandledId(const juce::String& id) noexcept;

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

private:
    static void pickAudioFile(MainComponent& comp, const juce::String& nodeId, int padIdx = -1);
};

} // namespace mimo
