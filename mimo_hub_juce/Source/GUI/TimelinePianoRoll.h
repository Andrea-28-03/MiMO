#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "../Data/TimelineModel.h"
#include <vector>

namespace mimo
{

class MainComponent;
struct TimelineLayout;
struct TimelineUiState;

struct PrLayout
{
    juce::Rectangle<float> titleArea;
    juce::Rectangle<float> clusterTools, btnDraw, btnSelect, btnSlice, btnMute;
    juce::Rectangle<float> clusterGrid, btnSnap, btnFold, btnGhost, btnTransform;
    juce::Rectangle<float> clusterView, btnZoomOut, btnZoomFit, btnZoomIn, btnVZoomOut, btnVZoomIn, btnExpand, btnClose;
    juce::Rectangle<float> rulerCorner, ruler, keyCol, grid, vScroll, hScroll, velHeader, velLane;
    bool compactToolbar = false;

    static PrLayout build(const juce::Rectangle<float>& r, const juce::Rectangle<float>& head);
};

/**
 * TimelinePianoRoll (Piano Roll Pro modulare: Layout & Rendering in TimelinePianoRoll.cpp,
 * Interazione/Zoom/Trasformazioni/Shortcut in TimelinePianoRollInteraction.cpp).
 */
class TimelinePianoRoll
{
public:
    static void paint(juce::Graphics& g, MainComponent& comp, const TimelineLayout& lay, const TimelineUiState& st,
                      const juce::Rectangle<float>& r, const juce::Rectangle<float>& head,
                      const mimo::data::TimelineTrack* trk, const mimo::data::TimelineClip* clip, double playRelBeat);

    static bool handleMouseMove(MainComponent& comp, const TimelineLayout& lay, TimelineUiState& st,
                                const juce::Rectangle<float>& r, const juce::Rectangle<float>& head,
                                const mimo::data::TimelineTrack* trk, const mimo::data::TimelineClip* clip,
                                const juce::Point<float>& pt);

    static bool handleMouseDown(MainComponent& comp, const TimelineLayout& lay, TimelineUiState& st,
                                const juce::Rectangle<float>& r, const juce::Rectangle<float>& head,
                                mimo::data::TimelineTrack* trk, mimo::data::TimelineClip* clip,
                                const juce::Point<float>& pt, const juce::MouseEvent& e);

    static bool handleMouseDrag(MainComponent& comp, const TimelineLayout& lay, TimelineUiState& st,
                                const juce::Rectangle<float>& r, const juce::Rectangle<float>& head,
                                mimo::data::TimelineTrack* trk, mimo::data::TimelineClip* clip,
                                const juce::Point<float>& pt, const juce::MouseEvent& e);

    static bool handleMouseDoubleClick(MainComponent& comp, const TimelineLayout& lay, TimelineUiState& st,
                                       const juce::Rectangle<float>& r, const juce::Rectangle<float>& head,
                                       mimo::data::TimelineClip* clip, const juce::Point<float>& pt);

    static bool handleWheel(MainComponent& comp, const TimelineLayout& lay, TimelineUiState& st,
                            const juce::Rectangle<float>& r, const juce::Rectangle<float>& head,
                            const mimo::data::TimelineClip* clip, const juce::Point<float>& pt,
                            const juce::MouseWheelDetails& wheel, bool ctrlDown, bool shiftDown, bool altDown);

    static bool handleKeyPressed(MainComponent& comp, TimelineUiState& st, const juce::KeyPress& key);

private:
    struct HitNoteResult
    {
        int noteIdx = -1;
        uint64_t noteId = 0;
        int edge = 0; // 0=none, 1=left, 2=body, 3=right
        juce::Rectangle<float> rect;
    };

    static bool isBlackKey(int midiPitch) noexcept;
    static bool isPitchInProjectScale(int midiPitch, int rootPc, int scaleIdx) noexcept;
    static std::vector<int> buildVisiblePitchList(const TimelineUiState& st, int rootPc, int scaleIdx);
    static juce::String midiNoteName(int pitch);
    static juce::String formatBarBeat(double relBeat, int beatsPerBar);
    static juce::String formatPrSnapLabel(double snapBeats);

    static double resolvePrSnapBeats(const MainComponent& comp, const TimelineUiState& st) noexcept;
    static double computePrPxPerBeat(const TimelineUiState& st, float gridW, double clipLen) noexcept;
    static double clampPrScrollBeat(double scrollBeat, float gridW, double pxPerBeat, double clipLen) noexcept;
    static void syncPianoRollClipView(TimelineUiState& st, const mimo::data::TimelineClip& clip);
    static void fitPianoRollView(TimelineUiState& st, const mimo::data::TimelineClip& clip);

    static juce::Rectangle<float> computeHScrollThumb(const PrLayout& m, const TimelineUiState& st,
                                                      double clipLen, double pxPerBeat) noexcept;
    static juce::Rectangle<float> computeVScrollThumb(const PrLayout& m, const TimelineUiState& st) noexcept;
    static HitNoteResult findHitNote(const mimo::data::TimelineClip& clip, const TimelineUiState& st,
                                     const PrLayout& m, const std::vector<int>& pitches,
                                     double scrollBeat, double pxPerBeat, const juce::Point<float>& pt) noexcept;

    static void auditionPitch(MainComponent& comp, TimelineUiState& st, const mimo::data::TimelineTrack* trk,
                              int pitch, float velocity = 0.85f);
    static void stopAudition(MainComponent& comp, TimelineUiState& st);

    static void applyTransformQuantize(MainComponent& comp, mimo::data::TimelineClip& clip, const TimelineUiState& st, float strength);
    static void applyTransformStrum(MainComponent& comp, mimo::data::TimelineClip& clip, const TimelineUiState& st);
    static void applyTransformHumanize(MainComponent& comp, mimo::data::TimelineClip& clip, const TimelineUiState& st);
    static void applyTransformLegato(MainComponent& comp, mimo::data::TimelineClip& clip, const TimelineUiState& st);
    static void applyTransformInvert(MainComponent& comp, mimo::data::TimelineClip& clip, const TimelineUiState& st);
    static void applyTransformReverse(MainComponent& comp, mimo::data::TimelineClip& clip, const TimelineUiState& st);
    static void applyTransformScaleTime(MainComponent& comp, mimo::data::TimelineClip& clip, const TimelineUiState& st, double factor);
    static void applyTransformTranspose(MainComponent& comp, mimo::data::TimelineClip& clip, const TimelineUiState& st, int semis);
    static void insertChordAt(MainComponent& comp, mimo::data::TimelineClip& clip, TimelineUiState& st,
                              double startBeat, int rootPitch, int chordType);

    static void showPrSnapPopup(MainComponent& comp, TimelineUiState& st, const juce::Point<float>& screenPt);
    static void showTransformPopup(MainComponent& comp, TimelineUiState& st, const juce::String& clipId, const juce::Point<float>& screenPt);
    static void showGridContextMenu(MainComponent& comp, TimelineUiState& st, const juce::String& clipId,
                                    double beatAt, int pitchAt, const juce::Point<float>& screenPt);
};

} // namespace mimo
