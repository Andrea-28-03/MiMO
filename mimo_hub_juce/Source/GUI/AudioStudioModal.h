#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace mimo
{

class MainComponent;

/**
 * AudioStudioModal (Fase V4.7.4)
 * Pannello "Impostazioni -> Audio & MIDI Studio":
 * - Driver (WASAPI/ASIO/DirectSound), Sample Rate, Buffer Size
 * - Ingressi Multi-Canale (In 1 Voce, In 2 Chitarra, In 3-4 Synth) + VU live
 * - Uscite Separate (Main 1-2 + Cuffie / Cue 3-4)
 * - CPU DSP %, XRuns (dropout) & Compensazione Latenza (PDC)
 * - Attivazione Tastiera Musicale QWERTY (Ctrl+K)
 */
class AudioStudioModal
{
public:
    static juce::Rectangle<float> getModalBounds(int compWidth, int compHeight) noexcept;
    static void paint(juce::Graphics& g, MainComponent& comp);
    static bool handleMouseDown(MainComponent& comp, const juce::Point<float>& pt);
    static bool handleMouseMove(MainComponent& comp, const juce::Point<float>& pt);
    static bool handleMouseDrag(MainComponent& comp, const juce::Point<float>& pt);
    static bool handleMouseUp(MainComponent& comp);
};

} // namespace mimo
