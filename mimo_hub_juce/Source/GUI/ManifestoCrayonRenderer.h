#pragma once

#include "ManifestoPosterView.h"

namespace mimo
{

class ManifestoCrayonRenderer
{
public:
    static void ensurePaperTooth(ManifestoPosterState& st);
    static void ensureCrayonLayerSized(ManifestoPosterState& st, int w, int h);
    static void fadeCrayonLayer(ManifestoPosterState& st, int alphaDecay);
    static void rasterizeCrayonSegment(ManifestoPosterState& st, const CrayonStrokeCue& s, float tFrom, float tTo);
    static void drawPhysicalTape(juce::Graphics& g, juce::Point<float> topCenter, int posterIdx);
    static void drawPhysicalPushpin(juce::Graphics& g, juce::Point<float> pinPos, juce::Colour accent);
};

} // namespace mimo
