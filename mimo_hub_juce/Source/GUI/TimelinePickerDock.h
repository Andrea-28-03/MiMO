#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "CanvasGraph.h"

namespace mimo
{

class MainComponent;
struct TimelineLayout;
struct TimelineUiState;

/**
 * TimelinePickerDock (M3+ — Dock Destro Richiudibile 'P': Componenti Drag&Drop / Pattern / Gesti 3D / Mani Live)
 */
class TimelinePickerDock
{
public:
    static void paint(juce::Graphics& g, const MainComponent& comp, const TimelineLayout& lay, const TimelineUiState& st);
    static void paintDragOverlay(juce::Graphics& g, const MainComponent& comp, const TimelineLayout& lay, const TimelineUiState& st);

    static bool handleMouseDown(MainComponent& comp, const TimelineLayout& lay, TimelineUiState& st,
                                const juce::Point<float>& pt, const juce::MouseEvent& e);
    static bool handleMouseDrag(MainComponent& comp, const TimelineLayout& lay, TimelineUiState& st,
                                const juce::Point<float>& pt);
    static bool handleMouseUp(MainComponent& comp, const TimelineLayout& lay, TimelineUiState& st,
                              const juce::Point<float>& pt);
    static bool handleMouseMove(MainComponent& comp, const TimelineLayout& lay, TimelineUiState& st,
                                const juce::Point<float>& pt);
    static bool handleMouseWheel(MainComponent& comp, const TimelineLayout& lay, TimelineUiState& st,
                                 const juce::Point<float>& pt, const juce::MouseWheelDetails& wheel);
    static bool isDraggingModule() noexcept { return pendingDrag || draggingCatalog; }

private:
    static inline float scrollY = 0.0f;
    static inline int moduleFilter = 0; // 0 = Strumenti, 1 = Effetti
    static inline bool pendingDrag = false;
    static inline bool draggingCatalog = false;
    static inline bool dragIsEffect = false;
    static inline CatalogItem dragItem;
    static inline juce::Point<float> dragStartPt;
    static inline juce::Point<float> dragCurPt;
    static inline int dropTrackIdx = -1;
    static inline bool dropValid = false;
};

} // namespace mimo
