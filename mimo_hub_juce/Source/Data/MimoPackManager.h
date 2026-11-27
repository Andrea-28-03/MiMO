#pragma once

#include <juce_core/juce_core.h>

namespace mimo::data
{

struct MimoPackExportResult
{
    bool success = false;
    int bundledSampleCount = 0;
    juce::String message;
};

struct MimoPackImportResult
{
    bool success = false;
    juce::File extractedDir;
    juce::String patchJson;
    juce::StringArray extractedSamples;
    juce::StringArray missingPlugins;
    juce::StringArray suggestedSubstitutes;
    juce::String message;
};

/**
 * Self-contained .mimopack (ZIP) exporter/importer with bundled samples
 * and graceful degradation ("Degradazione Elegante") for missing commercial VST3s.
 */
class MimoPackManager
{
public:
    static MimoPackExportResult exportSelfContainedPack(const juce::File& targetPackFile,
                                                        const juce::String& packName,
                                                        const juce::String& patchJson,
                                                        const juce::StringArray& referencedSamplePaths,
                                                        const juce::StringArray& requiredPluginNames);

    static MimoPackImportResult importSelfContainedPack(const juce::File& packFile);

    static juce::String suggestGracefulSubstitute(const juce::String& missingPluginName,
                                                  bool isInstrument);
};

} // namespace mimo::data
