#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "VisualLightEngine.h"
#include <memory>
#include <vector>

namespace mimo::visual
{

enum class VisualSourceKind
{
    None = 0,
    CameraFeed,
    ClipImage,
    GeneratorOnly,
    ProprietaryGenerator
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

    // Generatore Scenico Proprietario (vis-synth-gen)
    int generatorStyle = 0;
    float generatorSpeed = 1.0f;
    float generatorEnergy = 0.75f;
    float generatorHue = 0.55f;
    float generatorPulse = 0.0f;

    // Regia Colore & Atmosfera (vis-color-palette)
    bool hasPaletteTint = false;
    juce::Colour palettePrimary { 0xFF4BA3C7 };
    juce::Colour paletteSecondary { 0xFF8B5CF6 };
    float paletteSat = 1.0f;
    float paletteBright = 1.0f;

    // Video Mixer A/B & Blend (vis-layer-mixer)
    bool hasMixer = false;
    std::shared_ptr<VisualPipelineSpec> secondaryBranch;
    float mixerCrossfade = 0.5f;
    float mixerOpacity = 1.0f;
    int mixerBlendMode = 0; // 0=Mix, 1=Additivo, 2=Schermo, 3=Differenza
};

/**
 * Clean-room real-time visual pipeline & pixel-effect engine (Message Thread, 60 FPS).
 * Evaluates Camera / Clip / Proprietary Generator inputs through ordered ISF/Shader,
 * Palette, and Mixer stages for both live card previews and external Stage Projector.
 */
class VisualEffectProcessor
{
public:
    static juce::StringArray getEffectNames();
    static juce::StringArray getPulseModeNames();
    static juce::StringArray getGeneratorStyleNames();
    static juce::StringArray getPaletteNames();
    static juce::StringArray getBlendModeNames();
    static std::pair<juce::Colour, juce::Colour> getPaletteColours(int idx, float hueShiftNorm = 0.0f);
    static VisualOutputFrame applyPaletteToFrame(const VisualOutputFrame& frame, const VisualPipelineSpec& spec);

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
