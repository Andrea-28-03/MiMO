#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace mimo
{

class MainComponent;

// =============================================================================
// DesignWorkbenchSidebar: Colonna Sinistra Unificata con la Sidebar di STUDIO
// =============================================================================
class DesignWorkbenchSidebar
{
public:
    static void paint(juce::Graphics& g, MainComponent& comp,
                      const juce::Rectangle<float>& leftCol,
                      const juce::Rectangle<float>& newModBtn,
                      const juce::Rectangle<float>& searchBox,
                      const juce::Rectangle<float>& listArea,
                      const juce::Rectangle<float>& bricksArea);

    static bool handleMouseDown(MainComponent& comp, const juce::Point<float>& pt,
                                const juce::Rectangle<float>& leftCol,
                                const juce::Rectangle<float>& newModBtn,
                                const juce::Rectangle<float>& searchBox,
                                const juce::Rectangle<float>& listArea,
                                const juce::Rectangle<float>& bricksArea);

    static bool handleMouseWheel(MainComponent& comp,
                                 const juce::Rectangle<float>& listArea,
                                 float deltaY);

    static bool handleKeyPressed(MainComponent& comp, const juce::KeyPress& key);
};

} // namespace mimo
