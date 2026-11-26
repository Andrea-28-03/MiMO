#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace mimo
{

class MainComponent;

// =============================================================================
// DesignWorkbenchToolbar: Barra Strumenti stile Sito Web (2 righe compatte)
// =============================================================================
class DesignWorkbenchToolbar
{
public:
    static void paint(juce::Graphics& g, MainComponent& comp, const juce::Rectangle<float>& toolbarRect);
    static bool handleMouseDown(MainComponent& comp, const juce::Rectangle<float>& toolbarRect, const juce::Point<float>& pt);
};

} // namespace mimo
