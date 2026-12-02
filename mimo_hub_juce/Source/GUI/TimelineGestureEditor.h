#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "../Data/TimelineModel.h"

namespace mimo
{

class MainComponent;

/**
 * TimelineGestureEditor (M3 — Modificatori Non Distruttivi Curve Gesti 3D & Ricollegamento 1-Click)
 */
class TimelineGestureEditor
{
public:
    static void applySmooth(mimo::data::AutomationSubLane& lane);
    static void applyFadeEdges(mimo::data::AutomationSubLane& lane, double fadeInBeats, double fadeOutBeats, float restVal = 0.5f);
    static void applyScaleRange(mimo::data::AutomationSubLane& lane, float minOut, float maxOut);
    static void applyQuantizeSteps(mimo::data::AutomationSubLane& lane, double stepBeats);
    static void applyInvert(mimo::data::AutomationSubLane& lane);
    static void applyOverlayLfo(mimo::data::AutomationSubLane& lane, double cyclesPerBeat, float depth);

    static void saveLaneToGesturePicker(MainComponent& comp, int trackIdx, int laneIdx);
    static void applyGestureClipToTrack(MainComponent& comp, int trackIdx,
                                        const mimo::data::SavedGestureClip& gesture, double atBeat);

    static void showLaneModifiersMenu(MainComponent& comp, int trackIdx, int laneIdx,
                                      const juce::Point<float>& screenPt);
};

} // namespace mimo
