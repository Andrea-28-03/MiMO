#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "CanvasGraph.h"

namespace mimo::audio { class NodeAudioProcessor; }

namespace mimo
{

class MainComponent;

/**
 * MixingEffectsUi (Fasi V4.10.1 & V4.10.2)
 * UI dedicata su Canvas STUDIO per:
 * - fx-compressor (Compressor & Sidechain, Gain Reduction Meter, Base | Pro)
 * - fx-parametric-eq (Parametric EQ 5 bande, Spettro RTA live, Assistente Anti-Mascheramento)
 */
class MixingEffectsUi
{
public:
    static bool isCompressorId(const juce::String& id) noexcept;
    static bool isParametricEqId(const juce::String& id) noexcept;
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

    static bool handleMouseDragIfHandled(MainComponent& comp,
                                         CanvasNode& node,
                                         const juce::Point<float>& worldPt);

    static bool handleMouseUpIfHandled(MainComponent& comp,
                                       CanvasNode& node);

    static bool handleMouseWheelIfHandled(MainComponent& comp,
                                          const juce::Point<float>& worldPt,
                                          float deltaY);

    static bool handleDoubleClickIfHandled(MainComponent& comp,
                                           CanvasNode& node,
                                           const juce::Point<float>& worldPt);

    static mimo::audio::NodeAudioProcessor* findRawNodeProcessor(const MainComponent& comp, const juce::String& nodeId);
};

} // namespace mimo
