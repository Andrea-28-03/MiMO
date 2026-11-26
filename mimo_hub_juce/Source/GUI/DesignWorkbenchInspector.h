#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace mimo
{

class MainComponent;

// =============================================================================
// DesignWorkbenchInspector: Pannello Destro Interattivo & Automazioni (V4.3.3)
// =============================================================================
class DesignWorkbenchInspector
{
public:
    static void paint(juce::Graphics& g, MainComponent& comp, const juce::Rectangle<float>& inspectorBody);
    static bool handleMouseDown(MainComponent& comp, const juce::Rectangle<float>& inspectorBody, const juce::Point<float>& pt);
    static bool handleMouseWheel(MainComponent& comp, const juce::Rectangle<float>& inspectorBody, float deltaY);
    static bool handleKeyPressed(MainComponent& comp, const juce::KeyPress& key);
};

} // namespace mimo
