#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "CanvasGraph.h"
#include "../Networking/MiMOEyeServer.h"

namespace mimo
{

class MainComponent;

namespace MiMOEyeDrawer
{
    void drawModernFlatEyeModal(juce::Graphics& g, MainComponent& comp);
    bool handleMouseDown(MainComponent& comp, const juce::Point<float>& pt);

    void drawFullCameraMonitor(juce::Graphics& g, MainComponent& comp);
    bool handleFullMonitorMouseDown(MainComponent& comp, const juce::Point<float>& pt);

    void drawHandSkeleton(juce::Graphics& g, juce::Rectangle<float> bounds,
                          const mimo::HandTrackingState& state, bool overVideo,
                          bool handEnabledPrim, bool handEnabledSec,
                          bool trigsEnabledPrim, bool trigsEnabledSec);

    void drawFaceModuleOverlay(juce::Graphics& g, juce::Rectangle<float> bounds,
                               const juce::String& moduleId,
                               const mimo::FaceTrackingState& face,
                               bool overVideo);

    void drawBodySkeletonOverlay(juce::Graphics& g, juce::Rectangle<float> bounds,
                                 const mimo::BodyTrackingState& body,
                                 bool overVideo);

    void drawSocialTouchOverlay(juce::Graphics& g, juce::Rectangle<float> bounds,
                                const mimo::GestureTrackingState& gs,
                                bool overVideo);

    void paintCanvasDropdowns(juce::Graphics& g, MainComponent& comp);

    void syncEyeNodeOutputsWithDetailSettings(CanvasNode& eyeNode,
                                              int detail, int filter,
                                              bool pos3D, bool fistTilt,
                                              bool fingerFlex, bool pinchTrig);

    juce::Rectangle<float> getEyeCardConfigButtonBounds(const juce::Rectangle<float>& nodeBox);
    juce::Rectangle<float> getEyeCardViewToggleButtonBounds(const juce::Rectangle<float>& nodeBox);
    juce::Rectangle<float> getEyeCardFullMonitorButtonBounds(const juce::Rectangle<float>& nodeBox);
}

} // namespace mimo
