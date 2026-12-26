#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace mimo
{

class MainComponent;

class DesignWorkbenchHandEditor
{
public:
    static void paintStage(juce::Graphics& g, MainComponent& comp, const juce::Rectangle<float>& stageArea);
    static void paintInspector(juce::Graphics& g, MainComponent& comp, const juce::Rectangle<float>& inspectorBody);

    static bool handleMouseDown(MainComponent& comp, const juce::Point<float>& pt,
                                const juce::Rectangle<float>& stageArea, const juce::Rectangle<float>& inspectorBody);
    static bool handleMouseDrag(MainComponent& comp, const juce::Point<float>& pt, const juce::Rectangle<float>& inspectorBody);
    static bool handleMouseUp(MainComponent& comp);
};

} // namespace mimo
