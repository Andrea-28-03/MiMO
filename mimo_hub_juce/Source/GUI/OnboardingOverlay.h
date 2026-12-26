#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "OnboardingModel.h"

namespace mimo
{

struct CanvasNode;
class MainComponent;

class OnboardingOverlay
{
public:
    static void paint(juce::Graphics& g, MainComponent& comp);
    static bool handleMouseDown(MainComponent& comp, const juce::Point<float>& pt);
    static bool handleMouseMove(MainComponent& comp, const juce::Point<float>& pt);
    static bool handleKeyPressed(MainComponent& comp, const juce::KeyPress& key);
    static std::vector<juce::String> getCurrentSpeechChunks(MainComponent& comp);

private:
    struct OverlayLayout;
    static const CanvasNode* findNodeByIdLocal(const MainComponent& comp, const juce::String& id) noexcept;
    static juce::Rectangle<float> resolveNodeScreenRect(const MainComponent& comp, const juce::String& id) noexcept;
    static juce::Rectangle<float> resolveTargetSpotlight(const MainComponent& comp, bool& outHasSpot);
    static OverlayLayout computeOverlayLayout(MainComponent& comp);
};

} // namespace mimo
