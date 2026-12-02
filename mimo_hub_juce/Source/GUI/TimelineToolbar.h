#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace mimo
{

class MainComponent;
struct TimelineLayout;
struct TimelineUiState;

struct TimelineToolbarLayout
{
    juce::Rectangle<float> barRect;

    // Cluster wells
    juce::Rectangle<float> wellDocks;
    juce::Rectangle<float> wellTools;
    juce::Rectangle<float> wellSnapEdit;
    juce::Rectangle<float> wellCreate;
    juce::Rectangle<float> wellNav;

    // Cluster 1: Docks + Export (Top-Left)
    juce::Rectangle<float> btnExportMenu;
    juce::Rectangle<float> btnDockInspector;
    juce::Rectangle<float> btnDockPicker;
    juce::Rectangle<float> btnDockEditor;
    juce::Rectangle<float> btnDockMixer;

    // Cluster 2: 7 Tools (4 Base + 3 Pro)
    juce::Rectangle<float> btnToolSmart;
    juce::Rectangle<float> btnToolPaint;
    juce::Rectangle<float> btnToolCut;
    juce::Rectangle<float> btnToolMute;
    juce::Rectangle<float> btnToolRange;
    juce::Rectangle<float> btnToolSlip;
    juce::Rectangle<float> btnToolScrub;

    // Cluster 3: Snap Split-Button, Edit & Pro Rec/Xfade
    juce::Rectangle<float> btnSnapMagnet;
    juce::Rectangle<float> btnSnapDrop;
    juce::Rectangle<float> btnEditMenu;
    juce::Rectangle<float> btnRecMode;
    juce::Rectangle<float> btnPunch;
    juce::Rectangle<float> btnXfade;

    // Cluster 4: Crea & Layer
    juce::Rectangle<float> btnCreateMenu;
    juce::Rectangle<float> btnAutoToggle;
    juce::Rectangle<float> btnGlobalTracks;

    // Cluster 5: Storico, Zoom & Vista (allineati a destra)
    juce::Rectangle<float> btnUndo;
    juce::Rectangle<float> btnRedo;
    juce::Rectangle<float> btnFollow;
    juce::Rectangle<float> btnZoomOut;
    juce::Rectangle<float> btnZoomFit;
    juce::Rectangle<float> btnZoomIn;
    juce::Rectangle<float> btnZoomVert;
    juce::Rectangle<float> btnZoomSel;
    juce::Rectangle<float> btnGhost;
    juce::Rectangle<float> btnBasePro;
    juce::Rectangle<float> btnOverflow;

    float leftOverflowLimitX = 0.0f;
    bool hasOverflow = false;
};

/**
 * TimelineToolbar (M2 — Top Bar DAW a 5 Cluster, Icone Vettoriali, Overflow & Hint Bar)
 */
class TimelineToolbar
{
public:
    static TimelineToolbarLayout buildLayout(const MainComponent& comp, const juce::Rectangle<float>& barRect);
    static void paint(juce::Graphics& g, const MainComponent& comp, const TimelineLayout& lay, const TimelineUiState& st);
    static void paintHintBar(juce::Graphics& g, const MainComponent& comp, const TimelineLayout& lay, const TimelineUiState& st);

    static bool handleMouseDown(MainComponent& comp, const TimelineLayout& lay, TimelineUiState& st,
                                const juce::Point<float>& pt, const juce::MouseEvent& e);
    static bool handleMouseMove(MainComponent& comp, const TimelineLayout& lay, TimelineUiState& st,
                                const juce::Point<float>& pt);

    static void showExportMenu(MainComponent& comp, const juce::Point<float>& screenPt);
    static void showSnapMenu(MainComponent& comp, const juce::Point<float>& screenPt);
    static void showEditMenu(MainComponent& comp, const juce::Point<float>& screenPt);
    static void showCreateMenu(MainComponent& comp, const juce::Point<float>& screenPt);
    static void showGlobalTracksMenu(MainComponent& comp, const juce::Point<float>& screenPt);
    static void showOverflowMenu(MainComponent& comp, const TimelineLayout& lay, const juce::Point<float>& screenPt);
};

} // namespace mimo
