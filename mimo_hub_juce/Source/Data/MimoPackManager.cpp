#include "MimoPackManager.h"
#include "LibraryManager.h"
#include "../Audio/Modules/Plugins/PluginHostManager.h"

namespace mimo::data
{

MimoPackExportResult MimoPackManager::exportSelfContainedPack(const juce::File& targetPackFile,
                                                              const juce::String& packName,
                                                              const juce::String& patchJson,
                                                              const juce::StringArray& referencedSamplePaths,
                                                              const juce::StringArray& requiredPluginNames)
{
    MimoPackExportResult res;
    if (patchJson.trim().isEmpty())
    {
        res.message = "Patch vuota: impossibile esportare .mimopack.";
        return res;
    }

    const juce::File tempDir = juce::File::getSpecialLocation(juce::File::tempDirectory)
        .getChildFile("mimo_pack_export_" + juce::String(juce::Time::getMillisecondCounter()));
    tempDir.createDirectory();

    const juce::File patchFile = tempDir.getChildFile("patch.mimo");
    patchFile.replaceWithText(patchJson);

    auto* metaObj = new juce::DynamicObject();
    metaObj->setProperty("schemaVersion", "4.5");
    metaObj->setProperty("name", packName.isNotEmpty() ? packName : targetPackFile.getFileNameWithoutExtension());
    metaObj->setProperty("exportedAtUtc", juce::Time::getCurrentTime().toISO8601(true));

    juce::Array<juce::var> reqArr;
    for (const auto& p : requiredPluginNames)
        if (p.isNotEmpty()) reqArr.add(p);
    metaObj->setProperty("requiredPlugins", reqArr);

    juce::ZipFile::Builder builder;
    builder.addFile(patchFile, 6, "patch.mimo");

    juce::Array<juce::var> sampleArr;
    const juce::File samplesTemp = tempDir.getChildFile("samples");
    samplesTemp.createDirectory();
    for (const auto& sp : referencedSamplePaths)
    {
        const juce::File sf(sp);
        if (!sf.existsAsFile())
            continue;
        const juce::String entryName = "samples/" + sf.getFileName();
        builder.addFile(sf, 6, entryName);
        sampleArr.add(entryName);
        res.bundledSampleCount++;
    }
    metaObj->setProperty("bundledSamples", sampleArr);

    const juce::File manifestFile = tempDir.getChildFile("pack_manifest.json");
    manifestFile.replaceWithText(juce::JSON::toString(juce::var(metaObj), true));
    builder.addFile(manifestFile, 6, "pack_manifest.json");

    targetPackFile.deleteFile();
    juce::FileOutputStream fos(targetPackFile);
    if (!fos.openedOk() || !builder.writeToStream(fos, nullptr))
    {
        tempDir.deleteRecursively();
        res.message = "Errore scrittura archivio .mimopack.";
        return res;
    }
    fos.flush();
    tempDir.deleteRecursively();

    res.success = true;
    res.message = "Esportato .mimopack self-contained (" + juce::String(res.bundledSampleCount) + " sample inclusi).";
    return res;
}

MimoPackImportResult MimoPackManager::importSelfContainedPack(const juce::File& packFile)
{
    MimoPackImportResult res;
    if (!packFile.existsAsFile())
    {
        res.message = "File .mimopack non trovato.";
        return res;
    }

    juce::ZipFile zip(packFile);
    if (zip.getNumEntries() <= 0)
    {
        res.message = "Archivio .mimopack non valido o vuoto.";
        return res;
    }

    const juce::String packSlug = packFile.getFileNameWithoutExtension().replaceCharacter(' ', '_');
    const juce::File sampleTargetDir = LibraryManager::instance().getAutoSortTargetDir(
        LibraryAssetKind::Samples, "CommunityPacks/" + packSlug);
    sampleTargetDir.createDirectory();

    const juce::File extractRoot = LibraryManager::instance().getAutoSortTargetDir(
        LibraryAssetKind::Community, packSlug);
    extractRoot.createDirectory();
    res.extractedDir = extractRoot;

    for (int i = 0; i < zip.getNumEntries(); ++i)
    {
        const auto* entry = zip.getEntry(i);
        if (entry == nullptr || entry->filename.endsWithChar('/'))
            continue;

        if (entry->filename == "patch.mimo" || entry->filename.endsWithIgnoreCase(".mimo"))
        {
            if (auto stream = std::unique_ptr<juce::InputStream>(zip.createStreamForEntry(i)))
            {
                res.patchJson = stream->readEntireStreamAsString();
                extractRoot.getChildFile("patch.mimo").replaceWithText(res.patchJson);
            }
        }
        else if (entry->filename == "pack_manifest.json")
        {
            if (auto stream = std::unique_ptr<juce::InputStream>(zip.createStreamForEntry(i)))
            {
                const juce::String txt = stream->readEntireStreamAsString();
                extractRoot.getChildFile("pack_manifest.json").replaceWithText(txt);
                const auto parsed = juce::JSON::parse(txt);
                if (auto* obj = parsed.getDynamicObject())
                {
                    if (auto* reqs = obj->getProperty("requiredPlugins").getArray())
                    {
                        for (const auto& r : *reqs)
                        {
                            const juce::String pName = r.toString();
                            mimo::dsp::ExternalPluginDescriptor desc;
                            if (!mimo::dsp::PluginHostManager::instance().findPluginByIdOrPath(pName, desc))
                            {
                                res.missingPlugins.add(pName);
                                res.suggestedSubstitutes.add(suggestGracefulSubstitute(pName, false));
                            }
                        }
                    }
                }
            }
        }
        else if (entry->filename.startsWithIgnoreCase("samples/"))
        {
            const juce::String leaf = entry->filename.fromLastOccurrenceOf("/", false, false);
            const juce::File outFile = sampleTargetDir.getChildFile(leaf);
            if (auto stream = std::unique_ptr<juce::InputStream>(zip.createStreamForEntry(i)))
            {
                juce::FileOutputStream fos(outFile);
                if (fos.openedOk())
                {
                    fos.writeFromInputStream(*stream, -1);
                    fos.flush();
                    res.extractedSamples.add(outFile.getFullPathName());
                }
            }
        }
    }

    LibraryManager::instance().rescanKind(LibraryAssetKind::Samples);
    res.success = res.patchJson.isNotEmpty();
    if (!res.success)
    {
        res.message = "Archivio privo di patch.mimo valida.";
        return res;
    }

    if (!res.missingPlugins.isEmpty())
    {
        res.message = "Importato con Degradazione Elegante: " + juce::String(res.missingPlugins.size())
            + " plugin mancanti sostituiti con moduli nativi MiMO.";
    }
    else
    {
        res.message = "Importato .mimopack (" + juce::String(res.extractedSamples.size()) + " sample auto-smistati).";
    }
    return res;
}

juce::String MimoPackManager::suggestGracefulSubstitute(const juce::String& missingPluginName, bool isInstrument)
{
    const juce::String low = missingPluginName.toLowerCase();
    if (isInstrument || low.contains("synth") || low.contains("serum") || low.contains("vital") || low.contains("piano"))
        return low.contains("piano") ? juce::String("ins-felt-piano") : juce::String("ins-wavetable-synth");
    if (low.contains("reverb") || low.contains("space") || low.contains("valhalla"))
        return "fx-ir-convolver";
    if (low.contains("delay") || low.contains("echo"))
        return "fx-eco-nastro";
    if (low.contains("chorus") || low.contains("ensemble"))
        return "fx-chorus-bbd";
    return "fx-filtro-naif";
}

} // namespace mimo::data
