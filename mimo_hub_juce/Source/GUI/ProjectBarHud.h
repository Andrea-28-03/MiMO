#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "StudioUiPrimitives.h"
#include "../Data/SongProjectManager.h"

namespace mimo
{

class MainComponent;

/**
 * ProjectBarHud (Fase V4.7.3)
 * Capsula flottante Progetto Canzone in alto a sinistra nello Studio:
 * - Nome progetto + indicatore dirty state (•)
 * - Pulsante Salva rapido (Ctrl+S)
 * - Menu a tendina (Nuovo / Apri / Salva / Salva Versione / Collect All & Save)
 */
class ProjectBarHud
{
public:
    static juce::Rectangle<float> getPillBounds(const MainComponent& comp) noexcept;
    static juce::Rectangle<float> getSaveBtnBounds(const MainComponent& comp) noexcept;

    static void paint(juce::Graphics& g, MainComponent& comp);
    static bool handleMouseDown(MainComponent& comp, const juce::Point<float>& pt);
    static bool handleMouseMove(MainComponent& comp, const juce::Point<float>& pt);
    static void showProjectMenu(MainComponent& comp);
};

} // namespace mimo
