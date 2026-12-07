#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "CanvasGraph.h"

namespace mimo::dsp { class VocalSketchBuddyNode; }

namespace mimo
{

class MainComponent;

/**
 * VocalSketchModuleUi (2.0)
 * UI Profilo B per Vocal Sketch Buddy (buddy-vocal-sketch-*):
 * - Stato salute microfono + menu canale/gain/riconnessione
 * - Cattura 1-click (Auto / Melodia / Basso / Beatbox) con Arming & Count-In
 * - Waveform + Overlay trascrizione MIDI/Beatbox + Confronto A/B (Voce vs MIDI)
 * - Match automatico su Band Buddy 2.0 o creazione Da Zero (PianoRoll 3 ottave / Vocal Sampler / Stile Custom)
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
