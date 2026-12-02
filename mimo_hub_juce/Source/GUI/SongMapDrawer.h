#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace mimo
{

class MainComponent;

/**
 * SongMapDrawer (Fase V4.9.1 & V4.9.2)
 * Cassetto inferiore espandibile in stile sketchbook pastello con due viste:
 * - Tab 0 (🗺️ Mappa Canzone): timeline sezioni illimitate, accordi multi-battuta & matrice presenza/varianti A-D
 * - Tab 1 (📈 Automazioni): corsia curve dipinte & gestuali con bypass per parametro
 */
class SongMapDrawer
{
public:
    static juce::Rectangle<float> getDrawerBounds(const MainComponent& comp) noexcept;
    static void paint(juce::Graphics& g, MainComponent& comp);
    static bool handleMouseDown(MainComponent& comp, const juce::Point<float>& pt, const juce::MouseEvent& e);
    static bool handleMouseDrag(MainComponent& comp, const juce::Point<float>& pt, const juce::MouseEvent& e);
    static bool handleMouseUp(MainComponent& comp);
    static bool handleMouseWheel(MainComponent& comp, const juce::MouseWheelDetails& wheel);
};

} // namespace mimo
