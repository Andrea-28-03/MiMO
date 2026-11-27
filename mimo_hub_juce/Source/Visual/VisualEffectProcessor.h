#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "VisualLightEngine.h"
#include <vector>

namespace mimo::visual
{

enum class VisualSourceKind
{
    None = 0,
    CameraFeed,
    ClipImage,
    GeneratorOnly
};

struct VisualEffectStage
{
    int presetIdx = 0;
    float intensity = 0.72f;
    float speed = 1.0f;
    float hueShift = 0.0f;
    bool mirror = false;
    bool bypassed = false;
    float triggerPulse = 0.0f;
    bool isPulseNode = false;
};

struct VisualPipelineSpec
{
    bool hasInputConnection = false;
    VisualSourceKind sourceKind = VisualSourceKind::None;
    juce::Image sourceImage;
    bool sourceMirror = false;
    bool sourceBypassed = false;
    juce::String sourceLabel;
    std::vector<VisualEffectStage> stages;
};

/**
 * Clean-room real-time visual pipeline & pixel-effect engine (Message Thread, 60 FPS).
 * Evaluates Camera / Clip inputs through ordered ISF/Shader effect stages and
 * renders both live card previews and the external Stage Projector output.
 */
class VisualEffectProcessor
{
public:
    static juce::StringArray getEffectNames();
    static juce::StringArray getPulseModeNames();

    static juce::Image renderToImage(const VisualPipelineSpec& spec,
                                     const VisualOutputFrame& frame,
                                     int maxWidth,
                                     int maxHeight);

    static void renderPipeline(juce::Graphics& g,
                               const juce::Rectangle<float>& box,
                               const VisualPipelineSpec& spec,
                               const VisualOutputFrame& frame,
                               bool highQuality = false);
};

} // namespace mimo::visual
