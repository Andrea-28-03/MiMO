#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "CanvasGraph.h"

namespace mimo::dsp
{
class WindscapeVoice;
class AeolianHarpVoice;
class EoloHybridVoice;
}

namespace mimo
{

class MainComponent;

// ============================================================================
// WindModuleUi — UI interattiva e animata sul Canvas per la categoria "Eolo & Vento"
// Moduli:
// - Windscape 3D (ins-wind-theremin): vento gestuale, uccelli, raffiche
// - Arpa Eolica (ins-aeolian-harp): 6 corde fisiche + armonici + sync accordi
// - Eolo Hybrid (ins-wind-hybrid): morph continuo Natura ↔ Musica
// Tutti supportano i toggle rapidi DITA (flessione falangi MediaPipe) e MIC (soffio).
// ============================================================================
class WindModuleUi
{
public:
    static bool isWindscapeId(const juce::String& id) noexcept;
    static bool isAeolianHarpId(const juce::String& id) noexcept;
    static bool isWindHybridId(const juce::String& id) noexcept;
    static bool isHandledId(const juce::String& id) noexcept;

    static bool paintIfHandled(juce::Graphics& g,
                               MainComponent& comp,
                               const CanvasNode& node,
                               const juce::Rectangle<float>& box,
                               int seed,
                               bool isNodeSelected,
                               juce::Colour glow);

    static bool handleMouseDownIfHandled(MainComponent& comp,
                                         CanvasNode& node,
                                         const juce::Point<float>& worldPt,
                                         const juce::MouseEvent& e);

    static bool handleMouseDragIfHandled(MainComponent& comp,
                                         CanvasNode& node,
                                         const juce::Point<float>& worldPt,
                                         const juce::MouseEvent& e);

    static void handleMouseUpIfHandled(MainComponent& comp,
                                       CanvasNode& node);

    static bool handleDoubleClickIfHandled(MainComponent& comp,
                                           CanvasNode& node,
                                           const juce::Point<float>& worldPt);

private:
    static dsp::WindscapeVoice* findWindProc(MainComponent& comp, const juce::String& nodeId) noexcept;
    static dsp::AeolianHarpVoice* findHarpProc(MainComponent& comp, const juce::String& nodeId) noexcept;
    static dsp::EoloHybridVoice* findHybridProc(MainComponent& comp, const juce::String& nodeId) noexcept;
};

} // namespace mimo
