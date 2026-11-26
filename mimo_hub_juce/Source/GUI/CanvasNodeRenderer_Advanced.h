#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "CanvasGraph.h"

namespace mimo
{

class MainComponent;

class CanvasNodeRenderer_Advanced
{
public:
    static void paintMidiKeyboardNode(juce::Graphics& g, MainComponent& comp, const CanvasNode& node,
                                      const juce::Rectangle<float>& box, int seed, bool isNodeSelected, juce::Colour glow);

    static void paintMidiControllerNode(juce::Graphics& g, MainComponent& comp, const CanvasNode& node,
                                        const juce::Rectangle<float>& box, int seed, bool isNodeSelected, juce::Colour glow);

    static void paintSubMasterNode(juce::Graphics& g, MainComponent& comp, const CanvasNode& node,
                                   const juce::Rectangle<float>& box, int seed, bool isNodeSelected, juce::Colour glow);

    static void paintCircleSequencerNode(juce::Graphics& g, MainComponent& comp, const CanvasNode& node,
                                         const juce::Rectangle<float>& box, int seed, bool isNodeSelected, juce::Colour glow);

    static void paintDrumGridSequencerNode(juce::Graphics& g, MainComponent& comp, const CanvasNode& node,
                                           const juce::Rectangle<float>& box, int seed, bool isNodeSelected, juce::Colour glow);

    static void paintPianoRollNode(juce::Graphics& g, MainComponent& comp, const CanvasNode& node,
                                   const juce::Rectangle<float>& box, int seed, bool isNodeSelected, juce::Colour glow);

    static void paintBuddyBpmNode(juce::Graphics& g, MainComponent& comp, const CanvasNode& node,
                                  const juce::Rectangle<float>& box, int seed, bool isNodeSelected, juce::Colour glow);

    static void paintBuddyStepsNode(juce::Graphics& g, MainComponent& comp, const CanvasNode& node,
                                    const juce::Rectangle<float>& box, int seed, bool isNodeSelected, juce::Colour glow);

    static void paintBuddyChordNode(juce::Graphics& g, MainComponent& comp, const CanvasNode& node,
                                    const juce::Rectangle<float>& box, int seed, bool isNodeSelected, juce::Colour glow);

    static void paintBuddyMathNode(juce::Graphics& g, MainComponent& comp, const CanvasNode& node,
                                   const juce::Rectangle<float>& box, int seed, bool isNodeSelected, juce::Colour glow);

    static void paintBuddyInvertNode(juce::Graphics& g, MainComponent& comp, const CanvasNode& node,
                                     const juce::Rectangle<float>& box, int seed, bool isNodeSelected, juce::Colour glow);

    static void paintSongMixerNode(juce::Graphics& g, MainComponent& comp, const CanvasNode& node,
                                   const juce::Rectangle<float>& box, int seed, bool isNodeSelected, juce::Colour glow);
};

} // namespace mimo
