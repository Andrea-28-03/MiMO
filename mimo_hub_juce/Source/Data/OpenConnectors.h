#pragma once

#include <juce_core/juce_core.h>
#include "LibraryManager.h"
#include <vector>

namespace mimo::data
{

enum class OpenSourceProvider
{
    FreesoundCC0 = 0,
    GitHubOpenRegistry = 1,
    OpenAirImpulse = 2,
    OpenPluginDirectory = 3
};

struct OpenConnectorAsset
{
    juce::String id;
    juce::String title;
    juce::String author;
    juce::String license;      // Strictly CC0 / MIT / Apache-2.0 / Unlicense
    OpenSourceProvider provider = OpenSourceProvider::GitHubOpenRegistry;
    LibraryAssetKind assetKind = LibraryAssetKind::Samples;
    juce::String subCategory;  // Auto-sort subfolder (e.g. "Drums/Snare", "Churches")
    juce::String previewUrl;
    juce::String downloadUrl;
    juce::StringArray tags;
};

/**
 * Commercial-safe open connectors (V4.5.3):
 * - Freesound.org API (CC0 filter + preview)
 * - GitHub Open Registry (index.json + Releases)
 * - OpenAIR IR & Open-Source VST3/CLAP/SF2 directory
 * - Auto-sorting downloaded files into LibraryManager subfolders
 */
class OpenConnectors
{
public:
    static juce::String buildFreesoundCC0SearchUrl(const juce::String& query,
                                                   const juce::String& apiToken = {});

    static std::vector<OpenConnectorAsset> parseFreesoundResultsJson(const juce::String& jsonText);

    static std::vector<OpenConnectorAsset> getCuratedOpenDirectory();

    static juce::File autoSortDestinationForAsset(const OpenConnectorAsset& asset,
                                                  const juce::String& fileName);

    static bool downloadAndAutoSortAsset(const OpenConnectorAsset& asset,
                                         juce::File& outSavedFile,
                                         juce::String& outMessage);
};

} // namespace mimo::data
