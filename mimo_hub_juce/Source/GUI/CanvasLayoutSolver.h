#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace mimo
{

class MainComponent;

enum class SemanticZone : int
{
    LeftInput = 0,
    LowerLeftInstrument = 1,
    CableMidEffect = 2,
    LowerRhythm = 3,
    UpperModulator = 4
};

class CanvasLayoutSolver
{
public:
    static juce::Point<float> findFreeWorldSlot(const MainComponent& comp,
                                                SemanticZone zone,
                                                juce::Point<float> nodeSize,
                                                juce::Point<float> preferredPos = {},
                                                const juce::String& anchorNodeId = {});

    static juce::Point<float> computeCableMidpointSlot(const MainComponent& comp,
                                                       const juce::String& cableId,
                                                       juce::Point<float> nodeSize);

    static void resolveOverlapsSmoothly(MainComponent& comp, const juce::String& anchorNodeId = {});

    static void checkDynamicNodeResizes(MainComponent& comp);

    static juce::Rectangle<float> findFreeScreenRectForCard(const MainComponent& comp,
                                                            juce::Point<float> cardSize,
                                                            juce::Rectangle<float> avoidRect,
                                                            juce::Rectangle<float> dragCorridorRect = {});
};

} // namespace mimo
