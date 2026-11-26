#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "../Data/ScopeLock.h"
#include <functional>

namespace mimo
{

/**
 * Reusable compact UI bar for Scope Lock ("Recinto sulla Rotella") + Favorite star.
 * Fits cleanly inside library-backed CanvasNode cards (Folder Sampler, Sound Bank, MIDI, IR, Visual).
 */
class ScopeLockWidget
{
public:
    struct BoundsLayout
    {
        juce::Rectangle<float> lockPill;
        juce::Rectangle<float> starBtn;
    };

    static BoundsLayout computeLayout(const juce::Rectangle<float>& barBounds) noexcept;

    static void paint(juce::Graphics& g,
                      const juce::Rectangle<float>& barBounds,
                      const mimo::data::ScopeLockState& state,
                      const juce::String& currentItemId,
                      juce::Colour accentColour,
                      int seed = 441);

    static bool handleMouseDown(const juce::Rectangle<float>& barBounds,
                                const juce::Point<float>& pt,
                                mimo::data::ScopeLockState& state,
                                const juce::String& currentItemId,
                                const juce::StringArray& availableFolders,
                                const juce::StringArray& availableTags,
                                std::function<void(const mimo::data::ScopeLockState&)> onChanged);
};

} // namespace mimo
