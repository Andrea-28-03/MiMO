#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "CanvasGraph.h"
#include "../Data/MimoModSchema.h"
#include <vector>

namespace mimo
{

class MainComponent;

// =============================================================================
// AutoModuleRenderer: Renderer Unificato Data-Driven (.mimomod) V4.2.2
// =============================================================================
class AutoModuleRenderer
{
public:
    static juce::Point<float> computeCardSize(const mimo::data::MimoModManifest& manifest, bool showExpert);
    static juce::Rectangle<float> getTierToggleBounds(const juce::Rectangle<float>& box) noexcept;
    static juce::Rectangle<float> getBypassPillBounds(const juce::Rectangle<float>& box) noexcept;
    static juce::Rectangle<float> getCloseBtnBounds(const juce::Rectangle<float>& box) noexcept;

    static bool isWidgetVisible(const mimo::data::MimoModManifest& manifest,
                                const mimo::data::MimoLayoutWidget& widget,
                                bool showExpert);
    static juce::Rectangle<float> getWidgetWorldBounds(const CanvasNode& node,
                                                       const mimo::data::MimoModManifest& manifest,
                                                       const mimo::data::MimoLayoutWidget& widget,
                                                       bool showExpert);

    static bool paintNodeIfHandled(juce::Graphics& g, MainComponent& comp, const CanvasNode& node,
                                   const juce::Rectangle<float>& box, int seed,
                                   bool isNodeSelected, juce::Colour glow);

    static bool collectPinsForNode(const CanvasNode& node, std::vector<PinHit>& outPins);
    static bool collectKnobsForNode(const CanvasNode& node, std::vector<KnobHit>& outKnobs);

    static bool handleMouseDown(MainComponent& comp, CanvasNode& node,
                                const juce::Point<float>& worldPt, const juce::MouseEvent& e);
    static bool handleDoubleClick(MainComponent& comp, CanvasNode& node,
                                  const juce::Point<float>& worldPt);
};

} // namespace mimo
