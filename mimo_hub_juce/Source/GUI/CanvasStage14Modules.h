#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "CanvasGraph.h"
#include <vector>

namespace mimo
{

class MainComponent;

/**
 * CanvasStage14Modules (Fasi 14.5 & 14.6)
 * Gestisce topologia, creazione, rendering Flat Pastel e interazione mouse
 * dei tre moduli avanzati della suite Moduli A:
 *  - util-harmonic-brain   (14.5 Helio Harmonic Intelligence & Scale Awareness)
 *  - util-clocked-master   (14.6a Impromptu Modular Clocked Master Clock)
 *  - util-phrase-director  (14.6b Impromptu Modular Phrase-Seq Song Director)
 */
class CanvasStage14Modules
{
public:
    static bool isHarmonicDirectorId(const juce::String& id) noexcept;
    static bool isClockedMasterId(const juce::String& id) noexcept;
    static bool isPhraseDirectorId(const juce::String& id) noexcept;
    static bool isStage14ModuleId(const juce::String& id) noexcept;

    static void collectPins(const CanvasNode& node, std::vector<PinHit>& pins);
    static bool collectKnobs(const CanvasNode& node, std::vector<KnobHit>& list);
    static bool initCreatedNode(const CatalogItem& item, CanvasNode& node);

    static bool paintNodeIfHandled(juce::Graphics& g, MainComponent& comp, const CanvasNode& node,
                                   const juce::Rectangle<float>& box, int seed, bool isNodeSelected, juce::Colour glow);

    static bool handleMouseDownIfHandled(MainComponent& comp, CanvasNode& node,
                                         const juce::Rectangle<float>& box, const juce::Point<float>& worldPt,
                                         const juce::MouseEvent& e);

    static void propagateBpmUiFromNode(MainComponent& comp, const juce::String& srcNodeId, float newBpm);
    static void propagateChordUiFromNode(MainComponent& comp, const juce::String& srcNodeId, int root, int chordType);
    static void syncPhraseNodeWidth(CanvasNode& node, int activeBlocks) noexcept;

private:
    static bool handleCommonHeaderClick(MainComponent& comp, CanvasNode& node, const juce::Rectangle<float>& box,
                                        const juce::Point<float>& worldPt);
};

} // namespace mimo
