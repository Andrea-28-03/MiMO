#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace mimo
{

class MainComponent;
struct TimelineLayout;
struct TimelineUiState;

/**
 * TimelineInspectorDock (M2 — Dock Sinistro Richiudibile 'I')
 * Mostra contesto traccia selezionata: Sorgenti input, Catena FX (con Bypass 1-click),
 * Channel Strip (Vol dB, Pan, VU live) e Proprieta della Clip selezionata.
 */
class TimelineInspectorDock
{
public:
    static void paint(juce::Graphics& g, const MainComponent& comp, const TimelineLayout& lay, const TimelineUiState& st);

    static bool handleMouseDown(MainComponent& comp, const TimelineLayout& lay, TimelineUiState& st,
                                const juce::Point<float>& pt, const juce::MouseEvent& e);
    static bool handleMouseDrag(MainComponent& comp, const TimelineLayout& lay, TimelineUiState& st,
                                const juce::Point<float>& pt);
    static bool handleMouseUp(MainComponent& comp);
    static bool handleMouseMove(MainComponent& comp, const TimelineLayout& lay, TimelineUiState& st,
                                const juce::Point<float>& pt);
    static bool handleMouseWheel(MainComponent& comp, const TimelineLayout& lay, TimelineUiState& st,
                                 const juce::Point<float>& pt, const juce::MouseWheelDetails& wheel);
    static void showInstrumentSwapMenu(MainComponent& comp, const juce::String& instNodeId, const juce::Point<float>& screenPt);
    static void showAddEffectMenu(MainComponent& comp, const juce::String& trackId, const juce::Point<float>& screenPt);
    static void showAttachInstrumentMenu(MainComponent& comp, const juce::String& hwNodeId, const juce::Point<float>& screenPt);
    static void onNodeIdSwapped(const juce::String& oldId, const juce::String& newId);

private:
    static bool setNodeParamNormalized(MainComponent& comp, const juce::String& nodeId,
                                       const juce::String& paramKey, float norm, bool recordAuto);
    static inline float scrollY = 0.0f;
    static inline juce::String expandedNodeId;
    static inline int activeDragTrackIdx = -1;
    static inline int activeDragControl = 0; // 0 = none, 1 = vol, 2 = pan, 3 = node param
    static inline juce::String activeDragParamNodeId;
    static inline juce::String activeDragParamKey;
};

} // namespace mimo
