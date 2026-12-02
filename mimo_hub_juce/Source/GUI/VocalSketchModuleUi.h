#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "CanvasGraph.h"

namespace mimo::dsp { class VocalSketchBuddyNode; }

namespace mimo
{

class MainComponent;

/**
 * VocalSketchModuleUi
 * UI interattiva sul Canvas per Vocal Sketch Buddy (buddy-vocal-sketch-*).
 * Include cattura ● Canticchia / Stop, selettore Melodia/Beatbox/Idea,
 * waveform live, stato trascrizione ed esplosione in Gruppo Canzone sul Canvas.
 */
class VocalSketchModuleUi
{
public:
    static bool isVocalSketchId(const juce::String& id) noexcept;

    static bool paintIfHandled(juce::Graphics& g,
                               MainComponent& comp,
                               const CanvasNode& node,
                               const juce::Rectangle<float>& box,
                               int seed,
                               bool isNodeSelected,
                               juce::Colour glow);

    static bool handleMouseDownIfHandled(MainComponent& comp,
                                         CanvasNode& node,
                                         const juce::Point<float>& worldPt);

private:
    static dsp::VocalSketchBuddyNode* findProc(MainComponent& comp, const juce::String& nodeId) noexcept;
    static const CatalogItem* findCatalogItem(const MainComponent& comp, const juce::String& idPrefix) noexcept;
    static void explodeToCanvas(MainComponent& comp, CanvasNode& sourceNode, dsp::VocalSketchBuddyNode& proc);
};

} // namespace mimo
