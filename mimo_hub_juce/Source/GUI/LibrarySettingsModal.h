#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "../Data/LibraryManager.h"

namespace mimo
{

class MainComponent;

// =============================================================================
// LibrarySettingsModal: Pannello Impostazioni Librerie & Wizard Primo Avvio
// =============================================================================
class LibrarySettingsModal
{
public:
    static void paintLibraryManager(juce::Graphics& g, MainComponent& comp);
    static bool handleLibraryManagerMouseDown(MainComponent& comp, const juce::Point<float>& pt);
    static juce::Rectangle<float> getLibraryModalBounds(int compWidth, int compHeight);

    static void paintOnboardingWizard(juce::Graphics& g, MainComponent& comp);
    static bool handleOnboardingWizardMouseDown(MainComponent& comp, const juce::Point<float>& pt);
    static juce::Rectangle<float> getWizardModalBounds(int compWidth, int compHeight);
};

} // namespace mimo
