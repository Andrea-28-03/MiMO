#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "../Data/TimelineModel.h"
#include "TimelineToolbar.h"
#include <memory>
#include <tuple>
#include <vector>

namespace mimo
{

class MainComponent;

enum class PianoRollTool
{
    Draw = 0,
    Select,
    Slice,
    Mute
};

enum class TimelineToolMode
{
    Smart,
    Paint,
    Cut,
    Mute,
    Range,
    Slip,
    Scrub
};

enum class TimelineBottomTab
{
    Detail,
    Mixer
};

struct TimelineLayout
{
    juce::Rectangle<float> fullRect;
    juce::Rectangle<float> topBarRect;
    juce::Rectangle<float> minimapRect;
    juce::Rectangle<float> inspectorRect;
    juce::Rectangle<float> inspectorSplitterRect;
    juce::Rectangle<float> pickerRect;
    juce::Rectangle<float> pickerSplitterRect;
    juce::Rectangle<float> headerColRect;
    juce::Rectangle<float> rulerRect;
    juce::Rectangle<float> gridRect;
    juce::Rectangle<float> vScrollRect;
    juce::Rectangle<float> detailSplitterRect;
    juce::Rectangle<float> bottomPanelRect;
    juce::Rectangle<float> bottomTabsRect;
    juce::Rectangle<float> bottomTabDetailRect;
    juce::Rectangle<float> bottomTabMixerRect;
    juce::Rectangle<float> bottomCloseRect;
    juce::Rectangle<float> detailRect;
    juce::Rectangle<float> hintBarRect;

    TimelineToolbarLayout toolbar;

    // Minimap geometry
    double minimapTotalBeats = 64.0;
    juce::Rectangle<float> minimapViewportRect;

    // Empty state CTA pills
    juce::Rectangle<float> emptyBtnMidi;
    juce::Rectangle<float> emptyBtnImport;
    juce::Rectangle<float> emptyBtnGoStudio;

    double scrollBeat = 0.0;
    double pixelsPerBeat = 32.0;
    float totalContentHeight = 0.0f;

    struct VisibleRow
    {
        int trackIdx = -1;
        juce::Rectangle<float> headerRect;
        juce::Rectangle<float> laneRect;
        juce::Rectangle<float> vuMeterRect;
        juce::Rectangle<float> familyBadgeRect;
        juce::Rectangle<float> resizeBottomRect;

        // Header interactive rects
        juce::Rectangle<float> btnRec;
        juce::Rectangle<float> btnMute;
        juce::Rectangle<float> btnSolo;
        juce::Rectangle<float> btnAuto;
        juce::Rectangle<float> btnAddAuto;
        juce::Rectangle<float> btnStudioJump;
        juce::Rectangle<float> btnFolder;
        juce::Rectangle<float> disconnectedBadgeRect;
        std::vector<std::pair<juce::String, juce::Rectangle<float>>> fxPillRects;
        juce::Rectangle<float> volSlider;
        juce::Rectangle<float> panSlider;

        struct SubLaneGeom
        {
            int laneIdx = -1;
            juce::Rectangle<float> headerRect;
            juce::Rectangle<float> curveRect;
            juce::Rectangle<float> btnSimplify;
            juce::Rectangle<float> btnBypass;
        };
        std::vector<SubLaneGeom> autoLanes;
    };

    std::vector<VisibleRow> rows;

    float beatToX(double beat) const noexcept
    {
        return gridRect.getX() + static_cast<float>((beat - scrollBeat) * pixelsPerBeat);
    }

    double xToBeat(float x) const noexcept
    {
        return scrollBeat + static_cast<double>(x - gridRect.getX()) / std::max(4.0, pixelsPerBeat);
    }

    float minimapBeatToX(double beat) const noexcept
    {
        return minimapRect.getX() + static_cast<float>(juce::jlimit(0.0, 1.0, beat / std::max(16.0, minimapTotalBeats))) * minimapRect.getWidth();
    }

    double minimapXToBeat(float x) const noexcept
    {
        const double norm = juce::jlimit(0.0, 1.0, static_cast<double>(x - minimapRect.getX()) / std::max(1.0f, minimapRect.getWidth()));
        return norm * std::max(16.0, minimapTotalBeats);
    }
};

struct TimelineUiState
{
    TimelineToolMode toolMode = TimelineToolMode::Smart;
    bool followPlayhead = true;

    double scrollBeat = 0.0;
    double pixelsPerBeat = 32.0;
    float scrollY = 0.0f;

    juce::String selectedTrackId;
    juce::String selectedClipId;
    std::vector<juce::String> selectedClipIds;
    juce::String hoveredClipId;
    uint64_t selectedNoteId = 0;

    bool marqueeActive = false;
    juce::Point<float> marqueeStart;
    juce::Point<float> marqueeEnd;

    bool detailOpen = false;
    TimelineBottomTab bottomTab = TimelineBottomTab::Detail;
    juce::String detailClipId;
    float detailHeight = 245.0f;
    bool inspectorOpen = false;
    float inspectorWidth = 246.0f;
    bool pickerOpen = false;
    float pickerWidth = 238.0f;
    int pickerTab = 0; // 0 = Pattern, 1 = Gesti 3D, 2 = Audio / Monitor Mani
    bool ghostNotesEnabled = true;
    bool scaleFoldEnabled = false;
    PianoRollTool pianoRollTool = PianoRollTool::Draw;
    double pianoRollSnapBeats = -1.0; // < 0 = Auto (segue Timeline), 0 = Off, > 0 = divisione fissa
    std::vector<uint64_t> selectedNoteIds;
    bool pianoRollMarqueeActive = false;
    juce::Point<float> pianoRollMarqueeStart;
    juce::Point<float> pianoRollMarqueeEnd;
    bool pianoRollExpanded = false;
    double pianoRollLastNoteLen = 0.5;
    int pianoRollHoverPitch = -1;
    double pianoRollHoverBeat = -1.0;
    uint64_t pianoRollHoverNoteId = 0;
    int pianoRollHoverEdge = 0; // 0=none, 1=left, 2=body, 3=right
    bool pianoRollVelRampActive = false;
    juce::Point<float> pianoRollVelRampStart;
    juce::Point<float> pianoRollVelRampEnd;
    std::vector<mimo::data::TimelineMidiNote> pianoRollClipboard;
    juce::String selectedAutoTrackId;
    int selectedAutoLaneIdx = -1;
    int pianoRollLowNote = 48;
    int pianoRollVisibleSemis = 28;
    double pianoRollScrollBeat = 0.0;
    double pianoRollPixelsPerBeat = 0.0; // <= 0.0 = fit full clip width
    juce::String pianoRollLastClipId;
    float pianoRollPanStartLowNote = 48.0f;

    bool rangeSelectActive = false;
    double rangeStartBeat = 0.0;
    double rangeEndBeat = 0.0;
    int rangeTrackStart = -1;
    int rangeTrackEnd = -1;
    bool mutePaintTargetState = true;

    juce::Point<float> lastMousePos;
    juce::String hoveredTip;
    juce::Rectangle<float> hoveredTipRect;
    juce::String dragValueHudText;
    juce::Point<float> dragValueHudPos;

    // Timeline-scoped Undo/Redo snapshots
    std::vector<juce::var> undoStack;
    std::vector<juce::var> redoStack;
    std::unique_ptr<juce::FileChooser> importAudioChooser;

    enum class DragKind
    {
        None,
        ScrubPlayhead,
        CreateLoopRange,
        LoopHandleLeft,
        LoopHandleRight,
        MinimapPan,
        MinimapZoomLeft,
        MinimapZoomRight,
        MarqueeSelect,
        MoveClip,
        TrimLeft,
        TrimRight,
        SlipClip,
        FadeIn,
        FadeOut,
        DragClipGain,
        DrawNewClip,
        PaintBrush,
        MoveAutoPoint,
        DragAutoTension,
        DragVolSlider,
        DragPanSlider,
        ResizeTrackHeight,
        DragVScrollbar,
        ResizeDetailHeight,
        ResizeInspectorWidth,
        ResizePickerWidth,
        DragRangeSelect,
        MutePaintClips,
        ScrubAudition,
        DragDetailNote,
        ResizeDetailNote,
        ResizeDetailNoteLeft,
        DragDetailVelocity,
        BrushDetailVelocity,
        RampDetailVelocity,
        MarqueeDetailNotes,
        EraseDetailNotes,
        PanDetailPianoRoll,
        DragDetailHScrollbar,
        ZoomDetailHScrollLeft,
        ZoomDetailHScrollRight,
        DragDetailVScrollbar,
        ScrubDetailRuler,
        ZoomDetailRuler,
        AuditionDetailKeyboard,
        DetailAudioGain,
        DetailAudioFadeIn,
        DetailAudioFadeOut,
        DetailAudioPitch
    };

    DragKind dragKind = DragKind::None;
    juce::Point<float> dragStartPt;
    double dragStartBeat = 0.0;
    double dragOrigStart = 0.0;
    double dragOrigLen = 4.0;
    double dragOrigOffset = 0.0;
    double dragOrigFade = 0.0;
    double dragOrigViewSpan = 16.0;
    double dragOrigPxPerBeat = 32.0;
    float dragOrigFloat = 1.0f;
    float dragOrigHeight = 72.0f;
    int dragTrackIdx = -1;
    int dragLaneIdx = -1;
    int dragPointIdx = -1;
    int dragNoteIdx = -1;
    int dragOrigNotePitch = 60;
    int dragOrigLowNote = 48;
    int dragOrigLoopStartBar = 1;
    int dragOrigLoopEndBar = 5;
    bool dragDidMutate = false;

    juce::String auditionNodeId;
    int auditionPitch = -1;
    double paintStepBeats = 4.0;
    double paintLastStampedBeat = -1.0;
    juce::String paintTemplateClipId;
    std::vector<double> slipOrigNoteStarts;
    std::vector<std::tuple<uint64_t, double, int>> dragOrigMultiNotes;
    std::vector<std::tuple<uint64_t, double, double>> dragOrigMultiNoteLens;

    bool isNoteSelected(uint64_t nid) const noexcept
    {
        if (nid == 0) return false;
        if (selectedNoteId == nid) return true;
        for (const auto id : selectedNoteIds)
            if (id == nid) return true;
        return false;
    }

    void selectSingleNote(uint64_t nid)
    {
        selectedNoteId = nid;
        selectedNoteIds.clear();
        if (nid != 0)
            selectedNoteIds.push_back(nid);
    }

    // A3: Proportional Editing ("Zona Morbida" regolabile con rotella)
    float autoSoftRadiusBeats = 1.5f;
    int autoDragPointOrigIdx = -1;
    double autoDragAnchorBeat = 0.0;
    float autoDragAnchorVal = 0.5f;
    std::vector<std::pair<double, float>> autoDragOrigPoints;

    bool isClipSelected(const juce::String& clipId) const noexcept
    {
        if (clipId.isEmpty()) return false;
        if (selectedClipId == clipId) return true;
        for (const auto& id : selectedClipIds)
            if (id == clipId) return true;
        return false;
    }

    void selectSingleClip(const juce::String& clipId)
    {
        selectedClipId = clipId;
        selectedClipIds.clear();
        if (clipId.isNotEmpty())
            selectedClipIds.push_back(clipId);
    }
};

/**
 * TimelineView (Workspace DAW Professionale a 6 Zone coerente con MiMO Hub V4)
 * - TimelineView.cpp: Layout, Micro-Toolbar, Minimap Overview, Ruler (Barre + Timecode), Track Headers Console
 * - TimelineTrackRenderer.cpp: Grid adattiva, Clip Audio/MIDI/Loop/Reverse/Xfade, Automation Curves + Tension, Blankslate
 * - TimelineContextMenu.cpp: Undo/Redo, Import Audio, Consolidamento MIDI, Menu contestuali PopupMenu
 * - TimelineInteraction.cpp: Smart/Cut/Draw tools, Marquee, Alt+Clone, Track Resize, Hotkeys & Tooltip
 * - TimelineDetailEditor.cpp: Piano Roll PRO (Velocity Lane, Quantize, Legato, Transpose) + Audio Inspector PRO
 */
class TimelineView
{
public:
    static TimelineUiState& uiState() noexcept;
    static TimelineLayout buildLayout(const MainComponent& comp, const TimelineUiState& st);

    static void paint(juce::Graphics& g, MainComponent& comp);
    static void paintTracksAndClips(juce::Graphics& g, MainComponent& comp,
                                    const TimelineLayout& lay, const TimelineUiState& st);
    static void paintDetailEditor(juce::Graphics& g, MainComponent& comp,
                                  const TimelineLayout& lay, const TimelineUiState& st);

    static bool handleMouseDown(MainComponent& comp, const juce::Point<float>& pt, const juce::MouseEvent& e);
    static void handleMouseMove(MainComponent& comp, const juce::Point<float>& pt);
    static void handleMouseDrag(MainComponent& comp, const juce::Point<float>& pt, const juce::MouseEvent& e);
    static void handleMouseUp(MainComponent& comp, const juce::Point<float>& pt);
    static void handleMouseDoubleClick(MainComponent& comp, const juce::Point<float>& pt, const juce::MouseEvent& e);
    static void handleMouseWheel(MainComponent& comp, const juce::Point<float>& pt,
                                 const juce::MouseWheelDetails& wheel, bool ctrlDown, bool shiftDown, bool altDown = false);
    static bool handleKeyPressed(MainComponent& comp, const juce::KeyPress& key);
    static bool handleFilesDropped(MainComponent& comp, const juce::StringArray& files, const juce::Point<float>& pt);

    // Detail Editor sub-interactions (TimelineDetailEditor.cpp)
    static bool handleDetailMouseMove(MainComponent& comp, const TimelineLayout& lay, TimelineUiState& st,
                                      const juce::Point<float>& pt);
    static bool handleDetailMouseDown(MainComponent& comp, const TimelineLayout& lay, TimelineUiState& st,
                                      const juce::Point<float>& pt, const juce::MouseEvent& e);
    static bool handleDetailMouseDrag(MainComponent& comp, const TimelineLayout& lay, TimelineUiState& st,
                                      const juce::Point<float>& pt, const juce::MouseEvent& e);
    static bool handleDetailMouseDoubleClick(MainComponent& comp, const TimelineLayout& lay, TimelineUiState& st,
                                             const juce::Point<float>& pt);
    static bool handleDetailWheel(MainComponent& comp, const TimelineLayout& lay, TimelineUiState& st,
                                  const juce::Point<float>& pt, const juce::MouseWheelDetails& wheel,
                                  bool ctrlDown, bool shiftDown, bool altDown);
    static bool applyProportionalAutoMove(MainComponent& comp, const TimelineLayout& lay,
                                          TimelineUiState& st, const juce::Point<float>& pt, double snapGrid);

    // Context Menus, Undo/Redo, Import & Pro Utilities (TimelineContextMenu.cpp)
    static void pushUndoState(MainComponent& comp);
    static bool undo(MainComponent& comp);
    static bool redo(MainComponent& comp);
    static void promptImportAudio(MainComponent& comp, int targetTrackIdx, double targetBeat);
    static bool mergeSelectedMidiClips(MainComponent& comp);
    static bool quantizeClip(MainComponent& comp, const juce::String& clipId, double gridStep = 0.25);
    static bool splitClipAtBeat(MainComponent& comp, int trackIdx, int clipIdx, double splitBeat);
    static void splitAllTracksAtBeat(MainComponent& comp, double beatPos);
    static void createEmptyMidiClipAtPlayhead(MainComponent& comp);
    static void deleteSelectedClipsOrRange(MainComponent& comp);
    static void zoomToSelection(MainComponent& comp);
    static void zoomToFitSong(MainComponent& comp);

    static void showClipContextMenu(MainComponent& comp, int trackIdx, int clipIdx, const juce::Point<float>& screenPt);
    static void showTrackContextMenu(MainComponent& comp, int trackIdx, const juce::Point<float>& screenPt);
    static void showAddAutomationMenu(MainComponent& comp, int trackIdx, const juce::Point<float>& screenPt);
    static void showSectionContextMenu(MainComponent& comp, int secIdx, const juce::Point<float>& screenPt);
    static void showAutomationPointMenu(MainComponent& comp, int trackIdx, int laneIdx, int ptIdx, const juce::Point<float>& screenPt);
    static void showEmptyGridContextMenu(MainComponent& comp, int trackIdx, double beatAt, const juce::Point<float>& screenPt);

    static void syncGroupFolders(MainComponent& comp);
    static void loadLayoutPreferences(MainComponent& comp);
    static void saveLayoutPreferences(const MainComponent& comp);
};

} // namespace mimo
