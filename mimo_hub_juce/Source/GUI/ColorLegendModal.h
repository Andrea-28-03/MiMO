#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace mimo
{

class MainComponent;

// =============================================================================
// ColorLegendModal: Legenda Interattiva 6 Famiglie Colore & Forme Pin (V4.1.2)
// =============================================================================
class ColorLegendModal
{
public:
    static void paint(juce::Graphics& g, MainComponent& comp);
    static bool handleMouseDown(MainComponent& comp, const juce::Point<float>& pt);
    static juce::Rectangle<float> getModalBounds(int compWidth, int compHeight);
};

} // namespace mimo
