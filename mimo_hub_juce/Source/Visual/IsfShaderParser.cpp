#include "IsfShaderParser.h"
#include "VisualEffectProcessor.h"
#include <algorithm>
#include <cmath>

namespace mimo::visual
{

std::vector<mimo::KnobParam> IsfShaderDocument::toKnobParams(int maxCount) const
{
    std::vector<mimo::KnobParam> out;
    for (const auto& inp : inputs)
    {
        if (static_cast<int>(out.size()) >= maxCount)
            break;
        if (!inp.type.equalsIgnoreCase("float") && !inp.type.equalsIgnoreCase("long") && !inp.type.equalsIgnoreCase("bool"))
            continue;
        mimo::KnobParam kp;
        kp.key = inp.name;
        kp.label = inp.label.isNotEmpty() ? inp.label : inp.name;
        kp.minVal = inp.minVal;
        kp.maxVal = (inp.maxVal > inp.minVal) ? inp.maxVal : (inp.minVal + 1.0f);
        kp.defaultVal = juce::jlimit(kp.minVal, kp.maxVal, inp.defaultVal);
        kp.value = kp.defaultVal;
        kp.isExposed = true;
        out.push_back(std::move(kp));
    }
    return out;
}

IsfShaderDocument IsfShaderParser::parseSource(const juce::String& shaderText, const juce::String& fallbackName)
{
    IsfShaderDocument doc;
    doc.name = fallbackName.isNotEmpty() ? fallbackName : "ISF Shader";

    const int start = shaderText.indexOf("/*");
    const int end = (start >= 0) ? shaderText.indexOf(start + 2, "*/") : -1;
    if (start < 0 || end <= start)
        return doc;

    const juce::String jsonBlock = shaderText.substring(start + 2, end).trim();
    const auto parsed = juce::JSON::parse(jsonBlock);
    auto* obj = parsed.getDynamicObject();
    if (obj == nullptr)
        return doc;

    doc.description = obj->getProperty("DESCRIPTION").toString();
    doc.credit = obj->getProperty("CREDIT").toString();

    if (auto* inputsArr = obj->getProperty("INPUTS").getArray())
    {
        for (const auto& entry : *inputsArr)
        {
            auto* io = entry.getDynamicObject();
            if (io == nullptr)
                continue;
            IsfInputSpec spec;
            spec.name = io->getProperty("NAME").toString();
            spec.label = io->getProperty("LABEL").toString();
            spec.type = io->getProperty("TYPE").toString();
            if (spec.type.isEmpty()) spec.type = "float";
            if (io->hasProperty("MIN")) spec.minVal = static_cast<float>(io->getProperty("MIN"));
            if (io->hasProperty("MAX")) spec.maxVal = static_cast<float>(io->getProperty("MAX"));
            if (io->hasProperty("DEFAULT")) spec.defaultVal = static_cast<float>(io->getProperty("DEFAULT"));
            if (spec.name.isNotEmpty())
                doc.inputs.push_back(std::move(spec));
        }
    }
    doc.valid = true;
    return doc;
}

IsfShaderDocument IsfShaderParser::parseFile(const juce::File& file)
{
    if (!file.existsAsFile())
        return {};
    return parseSource(file.loadFileAsString(), file.getFileNameWithoutExtension());
}

juce::StringArray IsfShaderParser::getBuiltinPresetNames()
{
    return VisualEffectProcessor::getEffectNames();
}

std::vector<mimo::KnobParam> IsfShaderParser::getBuiltinPresetParams(int /*presetIdx*/)
{
    return {
        { "intensity", "Intensita", 0.0f, 1.0f, 0.72f, 0.72f, "", true },
        { "speed",     "Speed",     0.1f, 4.0f, 1.00f, 1.00f, "x", true },
        { "hue_shift", "Hue Shift", 0.0f, 1.0f, 0.00f, 0.00f, "", true }
    };
}

void IsfShaderParser::renderPreview(juce::Graphics& g,
                                    const juce::Rectangle<float>& box,
                                    const VisualOutputFrame& frame,
                                    int presetIdx,
                                    float intensity,
                                    float speed,
                                    float hueShift,
                                    bool mirror)
{
    VisualPipelineSpec spec;
    spec.hasInputConnection = true;
    spec.sourceKind = VisualSourceKind::GeneratorOnly;
    spec.stages.push_back({ presetIdx, intensity, speed, hueShift, mirror, false });
    VisualEffectProcessor::renderPipeline(g, box, spec, frame, false);
}

} // namespace mimo::visual
