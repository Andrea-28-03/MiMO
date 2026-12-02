#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace mimo
{

class MainComponent;
struct TimelineLayout;
struct TimelineUiState;

/**
 * TimelineMixerDrawer (M2 — Mixer Orizzontale nel Cassetto Basso 'M')
 * Mostra tutti i canali collegati al SongMixer affiancati (Fader verticale, Pan,
 * VU Meter live, R/M/S, mini-EQ) + striscia Master del SongMixer a destra.
 */
class TimelineMixerDrawer
{
public:
    static void paint(juce::Graphics& g, const MainComponent& comp, const TimelineLayout& lay, const TimelineUiState& st);

    static bool handleMouseDown(MainComponent& comp, const TimelineLayout& lay, TimelineUiState& st,
                                const juce::Point<float>& pt, const juce::MouseEvent& e);
    static bool handleMouseDrag(MainComponent& comp, const TimelineLayout& lay, TimelineUiState& st,
                                const juce::Point<float>& pt);
    static bool handleMouseUp(MainComponent& comp);
    static bool handleMouseWheel(MainComponent& comp, const TimelineLayout& lay, TimelineUiState& st,
                                 const juce::Point<float>& pt, const juce::MouseWheelDetails& wheel);

private:
    static inline float scrollX = 0.0f;
    static inline int dragTrackIdx = -1;
    static inline int dragKind = 0; // 0 = none, 1 = ch fader, 2 = ch pan, 3 = master fader
    static inline juce::String dragMixerNodeId;
};

} // namespace mimo
