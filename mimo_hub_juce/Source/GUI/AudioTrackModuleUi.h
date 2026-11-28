#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "CanvasGraph.h"

namespace mimo
{

namespace dsp { class VocalAudioTrackNode; }
class MainComponent;

/**
 * AudioTrackModuleUi (Fase V4.8.3)
 * Card sketchbook per `inst-vocal-track` ("Vocal & Audio Track"):
 * - Multi-Take rapido (T1..T4)
 * - Arm REC, Monitoring (OFF / AUTO / DIR), Mute, Clear
 * - Punch-in / Punch-out su battute + Trim & Fade-in/out non distruttivi su waveform
 */
class AudioTrackModuleUi
{
public:
    static bool isVocalTrackId(const juce::String& id) noexcept;
    static void paintVocalTrackNode(juce::Graphics& g,
                                    MainComponent& comp,
                                    const CanvasNode& node,
                                    const juce::Rectangle<float>& box,
                                    int seed,
                                    bool isNodeSelected,
                                    juce::Colour glow);
    static bool handleMouseDown(MainComponent& comp,
                                CanvasNode& node,
                                const juce::Point<float>& worldPt,
                                const juce::MouseEvent& e);
    static bool handleMouseDrag(MainComponent& comp,
                                CanvasNode& node,
                                const juce::Point<float>& worldPt);
private:
    static dsp::VocalAudioTrackNode* findVocalTrack(MainComponent& comp, const juce::String& id);
};

} // namespace mimo
