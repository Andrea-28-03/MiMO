#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace mimo
{

class MainComponent;

/**
 * TransportBarComponent (Fase V4.7.1 — Integrata nella Console Dock Inferiore)
 * - Icone vettoriali nitide + animazioni (Play pulse, Rec ring, pendolo Metronomo, TAP flash)
 * - Display OLED posizione (Battuta:Beat:16°) + LED beat + Mini-VU Master live
 * - BPM con [-] [+], drag verticale fluido, digitazione diretta & Tap Tempo
 * - Metrica, Tonalità & Scala Globale ("Aria Condivisa" / Ambient Sync)
 * - Metronomo + Count-in (0/1/2B) & Pulsante rosso PANIC
 */
class TransportBarComponent
{
public:
    static void paintInRect(juce::Graphics& g, MainComponent& comp, const juce::Rectangle<float>& zone);
    static bool handleMouseDownInRect(MainComponent& comp, const juce::Point<float>& pt, const juce::MouseEvent& e,
                                      const juce::Rectangle<float>& zone);
    static bool handleMouseMoveInRect(MainComponent& comp, const juce::Point<float>& pt,
                                      const juce::Rectangle<float>& zone);
    static bool handleMouseDrag(MainComponent& comp, const juce::Point<float>& pt, const juce::MouseEvent& e);
    static bool handleMouseUp(MainComponent& comp);
    static bool handleKeyPressed(MainComponent& comp, const juce::KeyPress& key);
};

} // namespace mimo
