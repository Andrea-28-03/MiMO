#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "CanvasGraph.h"

namespace mimo::dsp
{
class BuddyStyleDirectorNode;
class BuddyDrummerNode;
class BuddyBassistNode;
class BuddyPianoNode;
class BuddyGuitaristNode;
class BuddyMelodistNode;
}

namespace mimo
{

class MainComponent;

// ============================================================================
// BuddyBandUi — UI Trasparente "Glass-Box" per l'ecosistema Band Buddy:
// - Buddy Style & Band Director 2.0 (buddy-style-director)
// - Buddy Drummer & Percussions (buddy-drummer)
// - Buddy Bassist (buddy-bass)
// - Buddy Piano & Chords (buddy-piano)
// - Buddy Guitarist (buddy-guitar)
// - Buddy Melodist & Hook (buddy-melody)
// ============================================================================
class BuddyBandUi
{
public:
    static bool isStyleDirectorId(const juce::String& id) noexcept;
    static bool isDrummerId(const juce::String& id) noexcept;
    static bool isBassistId(const juce::String& id) noexcept;
    static bool isPianoId(const juce::String& id) noexcept;
    static bool isGuitaristId(const juce::String& id) noexcept;
    static bool isMelodistId(const juce::String& id) noexcept;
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

    // Sincronizzazione automatica timbri Casiotone quando cambia stile su un Director
    static void pollAutoTimbreUpdates(MainComponent& comp);

private:
    static dsp::BuddyStyleDirectorNode* findDirectorProc(MainComponent& comp, const juce::String& nodeId) noexcept;
    static dsp::BuddyDrummerNode* findDrummerProc(MainComponent& comp, const juce::String& nodeId) noexcept;
    static dsp::BuddyBassistNode* findBassistProc(MainComponent& comp, const juce::String& nodeId) noexcept;
    static dsp::BuddyPianoNode* findPianoProc(MainComponent& comp, const juce::String& nodeId) noexcept;
    static dsp::BuddyGuitaristNode* findGuitarProc(MainComponent& comp, const juce::String& nodeId) noexcept;
    static dsp::BuddyMelodistNode* findMelodistProc(MainComponent& comp, const juce::String& nodeId) noexcept;

    static bool hasOutgoingConnection(MainComponent& comp, const juce::String& nodeId) noexcept;
    static int countLinkedBandBuddies(const MainComponent& comp, const juce::String& directorId) noexcept;
    static void applyStyleTimbreToInstrumentNode(MainComponent& comp, const juce::String& instNodeId,
                                                   int targetCatId, int localPreset1Based);
    static void applyAutoTimbresForDirector(MainComponent& comp, const juce::String& directorId,
                                            int styleIdx, bool forceEvenIfAutoOff);
    static void createFullBandFromDirector(MainComponent& comp, const juce::String& directorId,
                                           int mode, bool addMissingOnly);
    static void realignBandLayout(MainComponent& comp, const juce::String& directorId);
    static void createPairedInstrument(MainComponent& comp, CanvasNode& node);
    static void freezePatternToTimeline(MainComponent& comp, const CanvasNode& node);
    static void drawKnobRow(juce::Graphics& g, MainComponent& comp, const CanvasNode& node, juce::Colour accent);
    static void syncParamFromProcessor(CanvasNode& node, const juce::String& key, float rawVal);
};

} // namespace mimo
