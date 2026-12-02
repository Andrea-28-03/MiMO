#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace mimo
{

namespace dsp { class PianoRollNode; }
class MainComponent;

/**
 * PianoRollDrawer (Fase V4.8.1)
 * Cassetto inferiore espandibile per l'editing polifonico multi-ottava del PianoRollNode:
 * - Tastiera verticale scrollabile su 3 ottave (36 semitoni) con evidenziazione Scala di Progetto
 * - Note polifoniche con trascinamento coda per durata variabile (1..16 step)
 * - Toggle "Blocca in Scala" (Scale Lock), Stamp (1x / Triade / 7a), REC Arm & Humanize
 * - Corsia Velocity per step/nota + barra micro-timing
 */
class PianoRollDrawer
{
public:
    static void paint(juce::Graphics& g, MainComponent& comp);
    static bool handleMouseDown(MainComponent& comp, const juce::Point<float>& pt, const juce::MouseEvent& e);
    static bool handleMouseDrag(MainComponent& comp, const juce::Point<float>& pt, const juce::MouseEvent& e);
    static bool handleMouseUp(MainComponent& comp);
    static bool handleMouseWheel(MainComponent& comp, const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel);
private:
    static dsp::PianoRollNode* findPianoRoll(MainComponent& comp);
};

} // namespace mimo
