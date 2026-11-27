#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "../GUI/CanvasGraph.h"
#include "VisualLightEngine.h"
#include <vector>

namespace mimo::visual
{

struct IsfInputSpec
{
    juce::String name;
    juce::String label;
    juce::String type = "float";
    float defaultVal = 0.5f;
    float minVal = 0.0f;
    float maxVal = 1.0f;
};

struct IsfShaderDocument
{
    bool valid = false;
    juce::String name;
    juce::String description;
    juce::String credit;
    std::vector<IsfInputSpec> inputs;
    std::vector<mimo::KnobParam> toKnobParams(int maxCount = 4) const;
};

/**
 * Interactive Shader Format (ISF - MIT) JSON header parser & 60 FPS preview renderer (V4.6.2).
 */
class IsfShaderParser
{
public:
    static IsfShaderDocument parseSource(const juce::String& shaderText, const juce::String& fallbackName = {});
    static IsfShaderDocument parseFile(const juce::File& file);

    static juce::StringArray getBuiltinPresetNames();
    static std::vector<mimo::KnobParam> getBuiltinPresetParams(int presetIdx);

    static void renderPreview(juce::Graphics& g,
                              const juce::Rectangle<float>& box,
                              const VisualOutputFrame& frame,
                              int presetIdx,
                              float intensity,
                              float speed,
                              float hueShift,
                              bool mirror = false);
};

} // namespace mimo::visual
