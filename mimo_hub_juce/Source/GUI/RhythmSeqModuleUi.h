#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "CanvasGraph.h"

namespace mimo::audio { class NodeAudioProcessor; }

namespace mimo
{

class MainComponent;

/**
 * Unified modern MiMO UI & interaction suite for Rhythm, Sequencer & Generative Buddy modules:
 * - FASE R2: util-drum-grid-sequencer, util-circle-sequencer
 * - FASE R3: util-step-sequencer, util-piano-roll, util-arpeggiator
 * - FASE R4: buddy-grids, buddy-marbles, buddy-stochas, buddy-parsimonious
 * - FASE R5: buddy-euclidean, util-trig-router
 */
class RhythmSeqModuleUi
{
public:
    static bool isDrumGridId(const juce::String& id) noexcept;
    static bool isCircleSeqId(const juce::String& id) noexcept;
    static bool isStepSeqId(const juce::String& id) noexcept;
    static bool isPianoRollId(const juce::String& id) noexcept;
    static bool isArpId(const juce::String& id) noexcept;
    static bool isGridsId(const juce::String& id) noexcept;
    static bool isMarblesId(const juce::String& id) noexcept;
    static bool isStochasId(const juce::String& id) noexcept;
    static bool isParsimoniousId(const juce::String& id) noexcept;
    static bool isEuclideanId(const juce::String& id) noexcept;
    static bool isTrigRouterId(const juce::String& id) noexcept;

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

private:
    static mimo::audio::NodeAudioProcessor* findRawProc(MainComponent& comp, const juce::String& nodeId) noexcept;

    template <typename T>
    static T* findProc(MainComponent& comp, const juce::String& nodeId) noexcept
    {
        return dynamic_cast<T*>(findRawProc(comp, nodeId));
    }

    static bool paintGenerativeIfHandled(juce::Graphics& g,
                                         MainComponent& comp,
                                         const CanvasNode& node,
                                         const juce::Rectangle<float>& box,
                                         int seed,
                                         bool isNodeSelected,
                                         juce::Colour glow);

    static bool handleGenerativeMouseDown(MainComponent& comp,
                                          CanvasNode& node,
                                          const juce::Point<float>& worldPt,
                                          const juce::MouseEvent& e);
};

} // namespace mimo
