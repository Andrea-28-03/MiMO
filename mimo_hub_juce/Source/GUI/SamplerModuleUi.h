#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "CanvasGraph.h"

namespace mimo
{

class MainComponent;

/**
 * Renderer & interaction handler for Single Sampler (V4.4.2) in Studio & Design.
 */
class SamplerModuleUi
{
public:
    static bool isSingleSamplerId(const juce::String& id) noexcept;

    static void paintSingleSamplerNode(juce::Graphics& g,
                                       MainComponent& comp,
                                       const CanvasNode& node,
                                       const juce::Rectangle<float>& box,
                                       int seed,
                                       bool isNodeSelected,
                                       juce::Colour glow);

    static bool handleMouseDown(MainComponent& comp,
                                CanvasNode& node,
                                const juce::Point<float>& worldPt);
};

} // namespace mimo
