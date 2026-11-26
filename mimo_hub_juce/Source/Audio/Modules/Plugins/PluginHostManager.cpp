#include "PluginHostManager.h"

namespace mimo::dsp
{

std::mutex PluginHostManager::singletonMutex;
std::unique_ptr<PluginHostManager> PluginHostManager::singletonInstance;

class PluginHostManager::ScanWorkerThread : public juce::Thread
{
public:
    ScanWorkerThread(PluginHostManager& o, bool rescan)
        : juce::Thread("MiMO-VST3-Scanner"), owner(o), rescanAll(rescan)
    {
    }

    void run() override
    {
        owner.scanning.store(true, std::memory_order_release);
        owner.scanProgress.store(0.0f, std::memory_order_release);
        {
            const std::lock_guard<std::mutex> sl(owner.statusMutex);
            owner.scanStatusText = "Preparazione scansione VST3...";
        }

        juce::FileSearchPath fsp;
        juce::Array<juce::AudioPluginFormat*> formats;
        {
            const std::lock_guard<std::mutex> lock(owner.stateMutex);
            for (const auto& p : owner.searchPaths)
            {
                const juce::File dir(p);
                if (dir.isDirectory())
                    fsp.add(dir);
            }
            formats = owner.formatManager.getFormats();
        }

        if (fsp.getNumPaths() == 0 || formats.isEmpty())
        {
            {
                const std::lock_guard<std::mutex> sl(owner.statusMutex);
                owner.scanStatusText = "Nessuna cartella VST3 valida configurata";
            }
            owner.scanProgress.store(1.0f, std::memory_order_release);
            owner.scanning.store(false, std::memory_order_release);
            return;
        }

        juce::KnownPluginList workingList;
        {
            const std::lock_guard<std::mutex> lock(owner.stateMutex);
            if (!rescanAll)
            {
                if (auto xml = owner.knownList.createXml())
                    workingList.recreateFromXml(*xml);
            }
        }

        const juce::File deadMansPedal = owner.getDeadMansPedalFile();
        juce::PluginDirectoryScanner::applyBlacklistingsFromDeadMansPedal(workingList, deadMansPedal);

        int totalFoundThisRun = 0;
        for (auto* fmt : formats)
        {
            if (fmt == nullptr || threadShouldExit() || owner.cancelRequested.load())
                break;

            juce::PluginDirectoryScanner scanner(workingList, *fmt, fsp, true, deadMansPedal, false);
            juce::String currentPlugin;
            while (!threadShouldExit() && !owner.cancelRequested.load())
            {
                const juce::String nextFile = scanner.getNextPluginFileThatWillBeScanned();
                if (nextFile.isEmpty())
                    break;

                {
                    const std::lock_guard<std::mutex> sl(owner.statusMutex);
                    owner.scanStatusText = "Scansione: " + juce::File(nextFile).getFileName();
                }

                const bool hasMore = scanner.scanNextFile(!rescanAll, currentPlugin);
                owner.scanProgress.store(juce::jlimit(0.0f, 1.0f, scanner.getProgress()), std::memory_order_release);
                ++totalFoundThisRun;

                if (!hasMore)
                    break;
            }
        }

        {
            const std::lock_guard<std::mutex> lock(owner.stateMutex);
            if (auto xml = workingList.createXml())
                owner.knownList.recreateFromXml(*xml);
            owner.rebuildDescriptorCacheLocked();
            owner.saveCatalog();
        }

        if (deadMansPedal.existsAsFile())
            deadMansPedal.deleteFile();

        const int count = static_cast<int>(owner.getKnownPlugins().size());
        {
            const std::lock_guard<std::mutex> sl(owner.statusMutex);
            if (owner.cancelRequested.load())
                owner.scanStatusText = "Scansione annullata (" + juce::String(count) + " plugin in cache)";
            else
                owner.scanStatusText = count > 0
                    ? ("Completato: " + juce::String(count) + " plugin VST3 pronti")
                    : "Nessun plugin .vst3 trovato nelle cartelle configurate";
        }

        owner.scanProgress.store(1.0f, std::memory_order_release);
        owner.catalogVersion.fetch_add(1, std::memory_order_acq_rel);
        owner.scanning.store(false, std::memory_order_release);
        juce::ignoreUnused(totalFoundThisRun);
    }

private:
    PluginHostManager& owner;
    bool rescanAll = false;
};

PluginHostManager& PluginHostManager::instance()
{
    const std::lock_guard<std::mutex> lock(singletonMutex);
    if (singletonInstance == nullptr)
        singletonInstance.reset(new PluginHostManager());
    return *singletonInstance;
}

void PluginHostManager::shutdown()
{
    std::unique_ptr<PluginHostManager> toDestroy;
    {
        const std::lock_guard<std::mutex> lock(singletonMutex);
        toDestroy = std::move(singletonInstance);
    }
    if (toDestroy != nullptr)
    {
        toDestroy->cancelScan();
        if (toDestroy->scanThread != nullptr)
            toDestroy->scanThread->stopThread(4000);
        toDestroy.reset();
    }
}

bool PluginHostManager::isFormatSupported(ExternalPluginFormatKind fmt) noexcept
{
    if (fmt == ExternalPluginFormatKind::VST3)
    {
       #if JUCE_PLUGINHOST_VST3
        return true;
       #else
        return false;
       #endif
    }
    return false; // CLAP hook predisposto per futura integrazione MIT
}

juce::String PluginHostManager::formatToString(ExternalPluginFormatKind fmt)
{
    switch (fmt)
    {
        case ExternalPluginFormatKind::VST3: return "VST3";
        case ExternalPluginFormatKind::CLAP: return "CLAP";
        default: return "Plugin";
    }
}

PluginHostManager::PluginHostManager()
{
   #if JUCE_PLUGINHOST_VST3
    formatManager.addDefaultFormats();
   #endif
    resetDefaultSearchPaths();
    loadSettingsAndCatalog();
}

PluginHostManager::~PluginHostManager()
{
    cancelScan();
    if (scanThread != nullptr)
        scanThread->stopThread(4000);
}

juce::File PluginHostManager::getSettingsFile() const
{
    const juce::File dir = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
        .getParentDirectory().getChildFile("Local").getChildFile("MiMOHub");
    dir.createDirectory();
    return dir.getChildFile("vst3_settings.json");
}

juce::File PluginHostManager::getCatalogXmlFile() const
{
    return getSettingsFile().getParentDirectory().getChildFile("vst3_known_plugins.xml");
}

juce::File PluginHostManager::getDeadMansPedalFile() const
{
    return getSettingsFile().getParentDirectory().getChildFile("vst3_scan_deadmans_pedal.txt");
}

void PluginHostManager::resetDefaultSearchPaths()
{
    const std::lock_guard<std::mutex> lock(stateMutex);
    searchPaths.clear();

    auto addIfValid = [&](const juce::String& path)
    {
        if (path.isNotEmpty() && !searchPaths.contains(path, true))
            searchPaths.add(path);
    };

   #if JUCE_WINDOWS
    const juce::String progCommon = juce::SystemStats::getEnvironmentVariable("CommonProgramFiles", "C:\\Program Files\\Common Files");
    addIfValid(juce::File(progCommon).getChildFile("VST3").getFullPathName());
    addIfValid(juce::File(progCommon).getChildFile("CLAP").getFullPathName());
    const juce::String localApp = juce::SystemStats::getEnvironmentVariable("LOCALAPPDATA", "");
    if (localApp.isNotEmpty())
        addIfValid(juce::File(localApp).getChildFile("Programs").getChildFile("Common").getChildFile("VST3").getFullPathName());
    addIfValid("C:\\Program Files\\VST3");
    addIfValid("C:\\Program Files\\CLAP");
   #elif JUCE_MAC
    addIfValid("/Library/Audio/Plug-Ins/VST3");
    addIfValid("/Library/Audio/Plug-Ins/CLAP");
    addIfValid(juce::File::getSpecialLocation(juce::File::userHomeDirectory).getChildFile("Library/Audio/Plug-Ins/VST3").getFullPathName());
   #else
    addIfValid("/usr/lib/vst3");
    addIfValid("/usr/local/lib/vst3");
    addIfValid(juce::File::getSpecialLocation(juce::File::userHomeDirectory).getChildFile(".vst3").getFullPathName());
   #endif

    const juce::File docsVst = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
        .getChildFile("MiMO Hub").getChildFile("VST3");
    addIfValid(docsVst.getFullPathName());
}

void PluginHostManager::loadSettingsAndCatalog()
{
    const std::lock_guard<std::mutex> lock(stateMutex);
    const juce::File sf = getSettingsFile();
    if (sf.existsAsFile())
    {
        const auto parsed = juce::JSON::parse(sf);
        if (auto* obj = parsed.getDynamicObject())
        {
            if (auto* arr = obj->getProperty("searchPaths").getArray())
            {
                juce::StringArray loaded;
                for (const auto& v : *arr)
                {
                    const juce::String s = v.toString().trim();
                    if (s.isNotEmpty())
                        loaded.addIfNotAlreadyThere(s);
                }
                if (!loaded.isEmpty())
                    searchPaths = loaded;
            }
        }
    }

    const juce::File xmlFile = getCatalogXmlFile();
    if (xmlFile.existsAsFile())
    {
        if (auto xml = juce::XmlDocument::parse(xmlFile))
            knownList.recreateFromXml(*xml);
    }
    rebuildDescriptorCacheLocked();
}

void PluginHostManager::saveSettings() const
{
    auto* root = new juce::DynamicObject();
    juce::Array<juce::var> arr;
    for (const auto& p : searchPaths)
        arr.add(p);
    root->setProperty("searchPaths", arr);

    const juce::File sf = getSettingsFile();
    sf.replaceWithText(juce::JSON::toString(juce::var(root), false));
}

void PluginHostManager::saveCatalog() const
{
    if (auto xml = knownList.createXml())
        xml->writeTo(getCatalogXmlFile());
}

ExternalPluginDescriptor PluginHostManager::toExternalDesc(const juce::PluginDescription& d)
{
    ExternalPluginDescriptor out;
    out.format = d.pluginFormatName.containsIgnoreCase("CLAP")
        ? ExternalPluginFormatKind::CLAP
        : ExternalPluginFormatKind::VST3;
    out.identifier = d.createIdentifierString();
    out.name = d.name.isNotEmpty() ? d.name : juce::File(d.fileOrIdentifier).getFileNameWithoutExtension();
    out.vendor = d.manufacturerName.isNotEmpty() ? d.manufacturerName : "Third-Party";
    out.category = d.category;
    out.version = d.version;
    out.fileOrIdentifier = d.fileOrIdentifier;
    out.isInstrument = d.isInstrument;
    out.numInputChannels = d.numInputChannels;
    out.numOutputChannels = d.numOutputChannels;
    out.juceDesc = d;
    return out;
}

void PluginHostManager::rebuildDescriptorCacheLocked()
{
    cachedDescriptors.clear();
    const auto types = knownList.getTypes();
    cachedDescriptors.reserve(static_cast<size_t>(types.size()));
    for (const auto& t : types)
        cachedDescriptors.push_back(toExternalDesc(t));

    std::sort(cachedDescriptors.begin(), cachedDescriptors.end(),
              [](const ExternalPluginDescriptor& a, const ExternalPluginDescriptor& b) {
                  if (a.isInstrument != b.isInstrument)
                      return a.isInstrument && !b.isInstrument;
                  return a.name.compareIgnoreCase(b.name) < 0;
              });
}

juce::StringArray PluginHostManager::getSearchPaths() const
{
    const std::lock_guard<std::mutex> lock(stateMutex);
    return searchPaths;
}

bool PluginHostManager::addSearchPath(const juce::File& dir)
{
    if (!dir.isDirectory())
        return false;
    const std::lock_guard<std::mutex> lock(stateMutex);
    const juce::String p = dir.getFullPathName();
    if (!searchPaths.contains(p, true))
    {
        searchPaths.add(p);
        saveSettings();
        return true;
    }
    return false;
}

bool PluginHostManager::removeSearchPath(const juce::File& dir)
{
    const std::lock_guard<std::mutex> lock(stateMutex);
    const int idx = searchPaths.indexOf(dir.getFullPathName(), true);
    if (idx >= 0)
    {
        searchPaths.remove(idx);
        saveSettings();
        return true;
    }
    return false;
}

void PluginHostManager::startBackgroundScan(bool rescanAll)
{
    if (scanning.load(std::memory_order_acquire))
        return;

    if (scanThread != nullptr)
    {
        scanThread->stopThread(2000);
        scanThread.reset();
    }

    cancelRequested.store(false, std::memory_order_release);
    scanThread = std::make_unique<ScanWorkerThread>(*this, rescanAll);
    scanThread->startThread();
}

void PluginHostManager::cancelScan()
{
    cancelRequested.store(true, std::memory_order_release);
    if (scanThread != nullptr)
        scanThread->signalThreadShouldExit();
}

juce::String PluginHostManager::getScanStatusText() const
{
    const std::lock_guard<std::mutex> sl(statusMutex);
    return scanStatusText;
}

bool PluginHostManager::scanSingleFile(const juce::File& pluginFile,
                                       ExternalPluginDescriptor& outDesc,
                                       juce::String& outError)
{
    if (!pluginFile.exists())
    {
        outError = "File o bundle VST3 non trovato: " + pluginFile.getFullPathName();
        return false;
    }

    const std::lock_guard<std::mutex> lock(stateMutex);
    if (formatManager.getNumFormats() == 0)
    {
        outError = "Nessun formato plugin abilitato in questa build.";
        return false;
    }

    juce::OwnedArray<juce::PluginDescription> found;
    for (int i = 0; i < formatManager.getNumFormats(); ++i)
    {
        auto* fmt = formatManager.getFormat(i);
        if (fmt != nullptr && fmt->fileMightContainThisPluginType(pluginFile.getFullPathName()))
        {
            knownList.scanAndAddFile(pluginFile.getFullPathName(), false, found, *fmt);
        }
    }

    if (found.isEmpty())
    {
        outError = "Impossibile caricare '" + pluginFile.getFileName() + "' come plugin VST3 valido.";
        return false;
    }

    outDesc = toExternalDesc(*found[0]);
    const juce::File parentDir = pluginFile.getParentDirectory();
    if (parentDir.isDirectory() && !searchPaths.contains(parentDir.getFullPathName(), true))
    {
        searchPaths.add(parentDir.getFullPathName());
        saveSettings();
    }
    rebuildDescriptorCacheLocked();
    saveCatalog();
    catalogVersion.fetch_add(1, std::memory_order_acq_rel);
    return true;
}

std::vector<ExternalPluginDescriptor> PluginHostManager::getKnownPlugins() const
{
    const std::lock_guard<std::mutex> lock(stateMutex);
    return cachedDescriptors;
}

std::vector<ExternalPluginDescriptor> PluginHostManager::getKnownInstruments() const
{
    const std::lock_guard<std::mutex> lock(stateMutex);
    std::vector<ExternalPluginDescriptor> res;
    for (const auto& d : cachedDescriptors)
        if (d.isInstrument)
            res.push_back(d);
    return res;
}

std::vector<ExternalPluginDescriptor> PluginHostManager::getKnownEffects() const
{
    const std::lock_guard<std::mutex> lock(stateMutex);
    std::vector<ExternalPluginDescriptor> res;
    for (const auto& d : cachedDescriptors)
        if (!d.isInstrument)
            res.push_back(d);
    return res;
}

std::vector<juce::String> PluginHostManager::getBlacklistedFiles() const
{
    const std::lock_guard<std::mutex> lock(stateMutex);
    std::vector<juce::String> res;
    for (const auto& s : knownList.getBlacklistedFiles())
        res.push_back(s);
    return res;
}

void PluginHostManager::clearBlacklist()
{
    const std::lock_guard<std::mutex> lock(stateMutex);
    knownList.clearBlacklistedFiles();
    const juce::File dmp = getDeadMansPedalFile();
    if (dmp.existsAsFile())
        dmp.deleteFile();
    saveCatalog();
}

bool PluginHostManager::findPluginByIdOrPath(const juce::String& idOrPath,
                                            ExternalPluginDescriptor& outDesc) const
{
    const juce::String q = idOrPath.trim();
    if (q.isEmpty())
        return false;

    const std::lock_guard<std::mutex> lock(stateMutex);
    for (const auto& d : cachedDescriptors)
    {
        if (d.identifier == q || d.fileOrIdentifier.equalsIgnoreCase(q))
        {
            outDesc = d;
            return true;
        }
    }
    return false;
}

void PluginHostManager::createInstanceAsync(const ExternalPluginDescriptor& desc,
                                            double sampleRate,
                                            int maxBlockSize,
                                            juce::AudioPluginFormat::PluginCreationCallback callback)
{
    const double sr = std::max(8000.0, sampleRate);
    const int bs = juce::jlimit(64, 4096, maxBlockSize);
    formatManager.createPluginInstanceAsync(desc.juceDesc, sr, bs, std::move(callback));
}

std::unique_ptr<juce::AudioPluginInstance> PluginHostManager::createInstanceSync(const ExternalPluginDescriptor& desc,
                                                                                   double sampleRate,
                                                                                   int maxBlockSize,
                                                                                   juce::String& outError)
{
    const std::lock_guard<std::mutex> lock(stateMutex);
    const double sr = std::max(8000.0, sampleRate);
    const int bs = juce::jlimit(64, 4096, maxBlockSize);
    auto inst = formatManager.createPluginInstance(desc.juceDesc, sr, bs, outError);
    if (inst != nullptr)
        inst->prepareToPlay(sr, bs);
    return inst;
}

} // namespace mimo::dsp
