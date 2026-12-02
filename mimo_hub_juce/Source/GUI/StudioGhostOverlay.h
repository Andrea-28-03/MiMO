#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace mimo
{

class MainComponent;

/**
 * StudioGhostOverlay (Step 4 — Micro-Timeline & Ghost Hands in STUDIO)
 * - Disattivato di default (attivabile dal toggle "Ghost" nella Dock / tasto 'G').
 * - Barra Micro-Timeline top da 38px con Scrubber, Sezioni, Loop A-B & "Ripristina Ghost".
 * - Feedback Ghost Hands in coordinate world sopra i moduli automatizzati (stati GHOST / OVERRIDE / WRITE).
 */
class StudioGhostOverlay
{
public:
    static juce::Rectangle<float> getBarBounds(const MainComponent& comp) noexcept;

    static void paintHudBar(juce::Graphics& g, MainComponent& comp);
    static void paintWorldGhostIndicators(juce::Graphics& g, MainComponent& comp);

    static bool handleMouseDown(MainComponent& comp, const juce::Point<float>& pt);
    static bool handleMouseDrag(MainComponent& comp, const juce::Point<float>& pt);
    static bool handleMouseUp(MainComponent& comp);

private:
    static inline bool scrubbingBar = false;
};

} // namespace mimo
