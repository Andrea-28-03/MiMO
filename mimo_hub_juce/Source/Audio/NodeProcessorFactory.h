#pragma once

#include "NodeAudioProcessor.h"
#include <juce_core/juce_core.h>
#include <memory>

namespace mimo::audio
{

// ============================================================================
// Factory centralizzata per istanziare il processore DSP/Bridge di un nodo.
// Estratta da AudioEngine.h secondo la regola Anti-Monolite (V4.2.3).
// ============================================================================
class NodeProcessorFactory
{
public:
    static std::unique_ptr<NodeAudioProcessor> createProcessorForNode(
        const juce::String& id,
        const juce::String& label,
        const juce::String& category,
        const juce::String& engine);
};

} // namespace mimo::audio
