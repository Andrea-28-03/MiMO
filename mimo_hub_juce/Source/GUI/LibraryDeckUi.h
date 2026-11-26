#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "CanvasGraph.h"

namespace mimo
{

class MainComponent;

/**
 * Unified Library-Deck UI for V4.4.5 parallel modules:
 * - util-midi-player (MIDI Groove & Chord Player)
 * - fx-ir-convolver (Space / IR Convolver)
 * - ins-wavetable-synth (Wavetable Morph Synth)
 */
class LibraryDeckUi
{
public:
    static bool isMidiPlayerId(const juce::String& id) noexcept;
    static bool isIrConvolverId(const juce::String& id) noexcept;
    static bool isWavetableSynthId(const juce::String& id) noexcept;
    static bool isHandledId(const juce::String& id) noexcept;

    static juce::StringArray getFilteredPaths(const CanvasNode& node);

    static void paintIfHandled(juce::Graphics& g,
                               MainComponent& comp,
                               const CanvasNode& node,
                               const juce::Rectangle<float>& box,
                               int seed,
                               bool isNodeSelected,
                               juce::Colour glow);

    static bool handleMouseDownIfHandled(MainComponent& comp,
                                         CanvasNode& node,
                                         const juce::Point<float>& worldPt);
};

} // namespace mimo
