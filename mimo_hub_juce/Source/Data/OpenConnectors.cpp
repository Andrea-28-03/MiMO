#include "OpenConnectors.h"

namespace mimo::data
{

juce::String OpenConnectors::buildFreesoundCC0SearchUrl(const juce::String& query,
                                                        const juce::String& apiToken)
{
    const juce::String q = juce::URL::addEscapeChars(query.trim().isNotEmpty() ? query.trim() : "drum", true);
    juce::String url = "https://freesound.org/apiv2/search/text/?query=" + q
        + "&filter=license:%22Creative%20Commons%200%22"
        + "&fields=id,name,username,license,tags,previews";
    if (apiToken.trim().isNotEmpty())
        url += "&token=" + juce::URL::addEscapeChars(apiToken.trim(), true);
    return url;
}

std::vector<OpenConnectorAsset> OpenConnectors::parseFreesoundResultsJson(const juce::String& jsonText)
{
    std::vector<OpenConnectorAsset> out;
    const auto parsed = juce::JSON::parse(jsonText);
    auto* root = parsed.getDynamicObject();
    if (root == nullptr)
        return out;

    auto* results = root->getProperty("results").getArray();
    if (results == nullptr)
        return out;

    for (const auto& entry : *results)
    {
        auto* obj = entry.getDynamicObject();
        if (obj == nullptr)
            continue;

        const juce::String lic = obj->getProperty("license").toString();
        if (!lic.containsIgnoreCase("zero") && !lic.containsIgnoreCase("cc0"))
            continue; // Strict commercial-safe CC0 gate

        OpenConnectorAsset a;
        a.id = "fs-" + obj->getProperty("id").toString();
        a.title = obj->getProperty("name").toString();
        a.author = obj->getProperty("username").toString();
        a.license = "CC0";
        a.provider = OpenSourceProvider::FreesoundCC0;
        a.assetKind = LibraryAssetKind::Samples;

        if (auto* tagsArr = obj->getProperty("tags").getArray())
        {
            for (const auto& t : *tagsArr)
                a.tags.add(t.toString());
        }
        a.subCategory = a.tags.isEmpty() ? "Freesound_CC0" : ("Freesound_CC0/" + a.tags[0]);

        if (auto* prev = obj->getProperty("previews").getDynamicObject())
        {
            a.previewUrl = prev->getProperty("preview-lq-mp3").toString();
            a.downloadUrl = prev->getProperty("preview-hq-mp3").toString();
            if (a.downloadUrl.isEmpty())
                a.downloadUrl = a.previewUrl;
        }
        out.push_back(std::move(a));
    }
    return out;
}

std::vector<OpenConnectorAsset> OpenConnectors::getCuratedOpenDirectory()
{
    return {
        {
            "openair-york-minster", "York Minster Impulse Response", "OpenAIR Library", "CC-BY / CC0",
            OpenSourceProvider::OpenAirImpulse, LibraryAssetKind::ImpulseResponses, "Cathedrals",
            {}, "https://www.openair.hosted.york.ac.uk/", { "reverb", "cathedral", "ir" }
        },
        {
            "gh-surge-xt", "Surge XT (Synth Open-Source)", "Surge Synth Team", "GPLv3 / Free",
            OpenSourceProvider::OpenPluginDirectory, LibraryAssetKind::Vst3Plugins, "Synths",
            {}, "https://github.com/surge-synthesizer/releases", { "vst3", "clap", "synth" }
        },
        {
            "gh-vitalium-open", "Odin 2 / ChowDSP Open Plugins", "Chowdhury DSP", "BSD-3 / MIT",
            OpenSourceProvider::OpenPluginDirectory, LibraryAssetKind::Vst3Plugins, "Effects",
            {}, "https://github.com/Chowdhury-DSP/ChowTapeModel/releases", { "vst3", "clap", "tape", "mit" }
        },
        {
            "gh-generaluser-sf2", "FluidR3 / TimGM6mb CC0 SoundFont", "Open SF2 Registry", "MIT / CC0",
            OpenSourceProvider::GitHubOpenRegistry, LibraryAssetKind::SoundFonts, "GeneralMIDI",
            {}, "https://github.com/mimo-open-registry/index.json", { "sf2", "piano", "cc0" }
        }
    };
}

juce::File OpenConnectors::autoSortDestinationForAsset(const OpenConnectorAsset& asset,
                                                       const juce::String& fileName)
{
    juce::String sub = asset.subCategory;
    if (sub.isEmpty() && !asset.tags.isEmpty())
        sub = asset.tags[0];
    const juce::File dir = LibraryManager::instance().getAutoSortTargetDir(asset.assetKind, sub);
    dir.createDirectory();
    const juce::String safeName = juce::File::createLegalFileName(fileName.isNotEmpty() ? fileName : (asset.id + ".wav"));
    return dir.getChildFile(safeName);
}

bool OpenConnectors::downloadAndAutoSortAsset(const OpenConnectorAsset& asset,
                                              juce::File& outSavedFile,
                                              juce::String& outMessage)
{
    if (asset.downloadUrl.trim().isEmpty())
    {
        outMessage = "URL di download assente.";
        return false;
    }

    const juce::String ext = asset.downloadUrl.containsIgnoreCase(".mp3") ? ".mp3"
        : (asset.downloadUrl.containsIgnoreCase(".sf2") ? ".sf2" : ".wav");
    outSavedFile = autoSortDestinationForAsset(asset, asset.title + ext);

    const juce::URL url(asset.downloadUrl);
    if (auto stream = url.createInputStream(juce::URL::InputStreamOptions(juce::URL::ParameterHandling::inAddress)
                                                .withConnectionTimeoutMs(6000)))
    {
        juce::FileOutputStream fos(outSavedFile);
        if (fos.openedOk() && fos.writeFromInputStream(*stream, -1) > 0)
        {
            fos.flush();
            LibraryManager::instance().rescanKind(asset.assetKind);
            outMessage = "Scaricato e auto-smistato in " + outSavedFile.getParentDirectory().getFileName();
            return true;
        }
    }

    outMessage = "Download offline/non raggiungibile per " + asset.title;
    return false;
}

} // namespace mimo::data
