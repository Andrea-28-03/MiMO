#include "IsfShaderParser.h"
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
    return { "Neon Pulse", "Audio Tunnel", "Kaleido Hand", "Strobe Grid" };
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
    juce::Graphics::ScopedSaveState sss(g);
    g.reduceClipRegion(box.toNearestInt());

    const float t = frame.shaderTime * std::max(0.1f, speed);
    const float hue = std::fmod(frame.hue + hueShift + t * 0.05f, 1.0f);
    const float bri = juce::jlimit(0.18f, 1.0f, 0.25f + (frame.energy + frame.beatPulse * 0.5f) * intensity);

    g.setColour(juce::Colour(0xFF0E1016));
    g.fillRoundedRectangle(box, 5.0f);

    const float cx = mirror ? (box.getCentreX() - (frame.energy - 0.5f) * 18.0f) : box.getCentreX();
    const float cy = box.getCentreY();
    const int p = ((presetIdx % 4) + 4) % 4;

    if (p == 0) // Neon Pulse
    {
        for (int ring = 1; ring <= 4; ++ring)
        {
            const float rad = (static_cast<float>(ring) * 0.22f + std::fmod(t * 0.35f, 0.22f)) * std::min(box.getWidth(), box.getHeight()) * 0.5f;
            const auto col = juce::Colour::fromHSV(std::fmod(hue + static_cast<float>(ring) * 0.08f, 1.0f), 0.85f, bri, 0.82f);
            g.setColour(col);
            g.drawEllipse(cx - rad, cy - rad, rad * 2.0f, rad * 2.0f, 2.2f);
        }
    }
    else if (p == 1) // Audio Tunnel
    {
        for (int i = 0; i < 6; ++i)
        {
            const float frac = std::fmod(static_cast<float>(i) / 6.0f + t * 0.25f, 1.0f);
            const float rw = box.getWidth() * frac;
            const float rh = box.getHeight() * frac;
            g.setColour(juce::Colour::fromHSV(std::fmod(hue + frac * 0.3f, 1.0f), 0.82f, bri, 0.78f));
            g.drawRoundedRectangle(cx - rw * 0.5f, cy - rh * 0.5f, rw, rh, 4.0f, 1.6f);
        }
    }
    else if (p == 2) // Kaleido Hand
    {
        const int spokes = 8;
        const float maxR = std::min(box.getWidth(), box.getHeight()) * 0.44f * (0.55f + 0.45f * bri);
        for (int s = 0; s < spokes; ++s)
        {
            const float ang = static_cast<float>(s) * 0.785398f + t * 0.9f;
            const float px = cx + std::cos(ang) * maxR;
            const float py = cy + std::sin(ang) * maxR;
            g.setColour(juce::Colour::fromHSV(std::fmod(hue + static_cast<float>(s) * 0.1f, 1.0f), 0.88f, bri, 0.85f));
            g.drawLine(cx, cy, px, py, 2.0f);
            g.fillEllipse(px - 3.5f, py - 3.5f, 7.0f, 7.0f);
        }
    }
    else // Strobe Grid
    {
        const int cols = 6, rows = 3;
        const float cw = box.getWidth() / static_cast<float>(cols);
        const float ch = box.getHeight() / static_cast<float>(rows);
        for (int r = 0; r < rows; ++r)
        {
            for (int c = 0; c < cols; ++c)
            {
                const float wave = 0.5f + 0.5f * std::sin(t * 3.0f + static_cast<float>(c + r) * 0.9f);
                g.setColour(juce::Colour::fromHSV(std::fmod(hue + wave * 0.18f, 1.0f), 0.80f, bri * wave, 0.85f));
                g.fillRect(box.getX() + static_cast<float>(c) * cw + 2.0f,
                           box.getY() + static_cast<float>(r) * ch + 2.0f,
                           cw - 4.0f, ch - 4.0f);
            }
        }
    }
}

} // namespace mimo::visual
