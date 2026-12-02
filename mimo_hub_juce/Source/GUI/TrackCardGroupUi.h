#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "CanvasGraph.h"
#include <vector>

namespace mimo
{

class MainComponent;

/**
 * TrackCardGroupUi (Fase V4.9.3 + Standard UX Gruppi 1.7)
 * Gestisce i gruppi/frame sul canvas secondo lo standard completo:
 * - Ridimensionamento a 8 direzioni (4 lati + 4 angoli) con cursori nativi e Fit-to-Content
 * - Spostamento sincronizzato gruppo + membri e auto-adattamento quando si trascinano i membri
 * - Drag-In con evidenziazione drop-target e stacco esplicito (Alt+Drag / menu)
 * - Collassamento in "Track Card" compatta con VU-Meter, Mute, Solo, Volume e 4 Macro
 */
class TrackCardGroupUi
{
public:
    enum ResizeEdgeFlags : int
    {
        EdgeNone   = 0,
        EdgeLeft   = 1,
        EdgeRight  = 2,
        EdgeTop    = 4,
        EdgeBottom = 8
    };

    static juce::Rectangle<float> getCollapsedCardBounds(const CanvasGroup& grp) noexcept;
    static juce::Rectangle<float> getHeaderPillBounds(const CanvasGroup& grp) noexcept;
    static juce::Rectangle<float> getCollapseToggleBounds(const CanvasGroup& grp) noexcept;
    static juce::Rectangle<float> getGroupCloseBounds(const CanvasGroup& grp) noexcept;

    static int hitTestResizeEdges(const CanvasGroup& grp, juce::Point<float> worldPt, float tol = 10.0f) noexcept;
    static juce::MouseCursor cursorForEdgeMask(int mask) noexcept;

    static bool isNodeInGroup(const CanvasGroup& grp, const juce::String& nodeId) noexcept;
    static bool isNodeHiddenByCollapsedGroup(const MainComponent& comp, const juce::String& nodeId) noexcept;
    static const CanvasGroup* findCollapsedGroupForNode(const MainComponent& comp, const juce::String& nodeId) noexcept;
    static CanvasGroup* findGroupForNode(MainComponent& comp, const juce::String& nodeId) noexcept;

    static void addNodeToGroup(CanvasGroup& grp, const juce::String& nodeId);
    static void removeNodeFromAllGroups(MainComponent& comp, const juce::String& nodeId);
    static void fitGroupToMembers(MainComponent& comp, CanvasGroup& grp,
                                  float padX = 24.0f, float padTop = 36.0f, float padBottom = 24.0f);

    static void ungroup(MainComponent& comp, const juce::String& groupId);
    static void selectGroupMembers(MainComponent& comp, const juce::String& groupId);
    static void duplicateGroupWithNodes(MainComponent& comp, const juce::String& groupId);
    static void deleteGroupWithNodes(MainComponent& comp, const juce::String& groupId);
    static void commitGroupRenameIfActive(MainComponent& comp, juce::Point<float> clickWorldPt = { -999999.0f, -999999.0f });

    static void syncGroupsOnMemberMove(MainComponent& comp, const std::vector<juce::String>& movedNodeIds,
                                       juce::Point<float> delta, bool altDetach);
    static void finalizeNodeDropIntoGroup(MainComponent& comp, const std::vector<juce::String>& droppedNodeIds);

    static void paintExpandedGroup(juce::Graphics& g, MainComponent& comp, const CanvasGroup& grp);
    static void paintCollapsedTrackCard(juce::Graphics& g, MainComponent& comp, const CanvasGroup& grp);

    static void toggleGroupCollapse(MainComponent& comp, CanvasGroup& grp);
    static void applyGroupMuteSoloToMembers(MainComponent& comp);

    static bool handleMouseMoveChrome(MainComponent& comp, juce::Point<float> worldPt);
    static bool handleMouseMoveBody(MainComponent& comp, juce::Point<float> worldPt);
    static bool handleCollapsedAndChromeMouseDown(MainComponent& comp, const juce::Point<float>& worldPt, const juce::MouseEvent& e);
    static bool handleExpandedBodyMouseDown(MainComponent& comp, const juce::Point<float>& worldPt, const juce::MouseEvent& e);
    static bool handleMouseDrag(MainComponent& comp, const juce::Point<float>& worldPt);
    static bool handleMouseUp(MainComponent& comp);

private:
    static void startMoveGroup(MainComponent& comp, CanvasGroup& grp, const juce::Point<float>& worldPt);
};

} // namespace mimo
