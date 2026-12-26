#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "StudioUiPrimitives.h"
#include <array>

namespace mimo
{

class MainComponent;

/**
 * QwertyKeyboardController (Fase V4.7.4)
 * Tastiera Musicale QWERTY attivabile con Ctrl+K (suona lo strumento selezionato o il primo nel canvas).
 * Mappa classica 2 righe: A S D F G H J K L (bianchi) + W E T Y U O P (neri), Z/X ottava.
 */
class QwertyKeyboardController
{
public:
    static int semitoneOffsetForChar(juce::juce_wchar ch) noexcept
    {
        switch (juce::CharacterFunctions::toLowerCase(ch))
        {
            case 'a': return 0;   // C
            case 'w': return 1;   // C#
            case 's': return 2;   // D
            case 'e': return 3;   // D#
            case 'd': return 4;   // E
            case 'f': return 5;   // F
            case 't': return 6;   // F#
            case 'g': return 7;   // G
            case 'y': return 8;   // G#
            case 'h': return 9;   // A
            case 'u': return 10;  // A#
            case 'j': return 11;  // B
            case 'k': return 12;  // C+1
            case 'o': return 13;  // C#+1
            case 'l': return 14;  // D+1
            case 'p': return 15;  // D#+1
            default:  return -1;
        }
    }

    static bool isMidiKeyboardConnectedToMixer(const MainComponent& comp, const juce::String& kbdNodeId) noexcept;
    static std::vector<juce::String> findActivePcKeyboardNodes(const MainComponent& comp);
    static void releaseAllActiveNotes(MainComponent& comp);

    static bool handleKeyPressed(MainComponent& comp, const juce::KeyPress& key);
    static void pollKeyReleases(MainComponent& comp);
    static void paintFloatingHud(juce::Graphics& g, MainComponent& comp);
};

} // namespace mimo
