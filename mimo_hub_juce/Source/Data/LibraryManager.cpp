#include "LibraryManager.h"
#include "../Audio/Modules/Plugins/PluginHostManager.h"

namespace mimo::data
{

LibraryManager& LibraryManager::instance()
{
    static LibraryManager mgr;
    return mgr;
}

LibraryManager::LibraryManager()
{
    rootDir = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("MiMO");
    {
        const std::lock_guard<std::mutex> lock(mutex);
        initDefaultFoldersLocked();
    }
    loadConfig();
}

juce::String LibraryManager::getKindKey(LibraryAssetKind kind)
{
    switch (kind)
    {
        case LibraryAssetKind::Samples:          return "samples";
        case LibraryAssetKind::SoundFonts:       return "soundfonts";
        case LibraryAssetKind::Midi:             return "midi";
        case LibraryAssetKind::ImpulseResponses: return "impulse_responses";
        case LibraryAssetKind::Visuals:          return "visuals";
        case LibraryAssetKind::Vst3Plugins:      return "vst3_plugins";
        case LibraryAssetKind::Community:        return "community";
        case LibraryAssetKind::Themes:           return "themes";
        default:                                 return "other";
    }
}

juce::String LibraryManager::getKindLabel(LibraryAssetKind kind)
{
    switch (kind)
    {
        case LibraryAssetKind::Samples:          return "Samples";
        case LibraryAssetKind::SoundFonts:       return "SoundFonts";
        case LibraryAssetKind::Midi:             return "MIDI";
        case LibraryAssetKind::ImpulseResponses: return "Impulse Resp.";
        case LibraryAssetKind::Visuals:          return "Visual & Shader";
        case LibraryAssetKind::Vst3Plugins:      return "VST3 / CLAP";
        case LibraryAssetKind::Community:        return "Community";
        case LibraryAssetKind::Themes:           return "Temi";
        default:                                 return "Altro";
    }
}

juce::String LibraryManager::getKindDefaultSubfolder(LibraryAssetKind kind)
{
    switch (kind)
    {
        case LibraryAssetKind::Samples:          return "Samples";
        case LibraryAssetKind::SoundFonts:       return "SoundFonts";
        case LibraryAssetKind::Midi:             return "MIDI";
        case LibraryAssetKind::ImpulseResponses: return "ImpulseResponses";
        case LibraryAssetKind::Visuals:          return "Visuals";
        case LibraryAssetKind::Vst3Plugins:      return {};
        case LibraryAssetKind::Community:        return "Community";
        case LibraryAssetKind::Themes:           return "Themes";
        default:                                 return {};
    }
}

juce::String LibraryManager::getKindExtensionsPattern(LibraryAssetKind kind)
{
    switch (kind)
    {
        case LibraryAssetKind::Samples:          return "*.wav;*.mp3;*.flac;*.ogg;*.aif;*.aiff";
        case LibraryAssetKind::SoundFonts:       return "*.sf2;*.sfz";
        case LibraryAssetKind::Midi:             return "*.mid;*.midi";
        case LibraryAssetKind::ImpulseResponses: return "*.wav;*.aif;*.aiff;*.flac";
        case LibraryAssetKind::Visuals:          return "*.mp4;*.gif;*.png;*.jpg;*.fs;*.glsl";
        case LibraryAssetKind::Vst3Plugins:      return "*.vst3;*.clap";
        case LibraryAssetKind::Community:        return "*.mimomod;*.mimopack;*.mimo;*.lua";
        case LibraryAssetKind::Themes:           return "*.json";
        default:                                 return "*.*";
    }
}

juce::StringArray LibraryManager::getDetectedSystemVst3Folders() const
{
    juce::StringArray dirs;
   #if JUCE_WINDOWS
    const auto commonFiles = juce::File::getSpecialLocation(juce::File::commonApplicationDataDirectory).getChildFile("VST3");
    if (commonFiles.isDirectory())
        dirs.addIfNotAlreadyThere(commonFiles.getFullPathName());

    const juce::File progFilesVst("C:\\Program Files\\Common Files\\VST3");
    if (progFilesVst.isDirectory())
        dirs.addIfNotAlreadyThere(progFilesVst.getFullPathName());

    const juce::File localVst = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
                                    .getParentDirectory().getChildFile("Local/Programs/Common/VST3");
    if (localVst.isDirectory())
        dirs.addIfNotAlreadyThere(localVst.getFullPathName());
   #else
    const auto sysVst = juce::File("/Library/Audio/Plug-Ins/VST3");
    if (sysVst.isDirectory())
        dirs.addIfNotAlreadyThere(sysVst.getFullPathName());
   #endif

    const auto hostDirs = mimo::dsp::PluginHostManager::instance().getSearchPaths();
    for (const auto& d : hostDirs)
        if (d.isNotEmpty())
            dirs.addIfNotAlreadyThere(d);

    return dirs;
}

void LibraryManager::initDefaultFoldersLocked()
{
    for (size_t i = 0; i < kNumKinds; ++i)
    {
        foldersByKind[i].clear();
        const auto kind = static_cast<LibraryAssetKind>(i);
        if (kind == LibraryAssetKind::Vst3Plugins)
        {
            foldersByKind[i] = getDetectedSystemVst3Folders();
        }
        else
        {
            const auto sub = getKindDefaultSubfolder(kind);
            if (sub.isNotEmpty())
                foldersByKind[i].add(rootDir.getChildFile(sub).getFullPathName());
        }
    }
}

juce::File LibraryManager::getRootDirectory() const
{
    const std::lock_guard<std::mutex> lock(mutex);
    return rootDir;
}

void LibraryManager::setRootDirectory(const juce::File& newRoot)
{
    if (newRoot.getFullPathName().isEmpty())
        return;
    {
        const std::lock_guard<std::mutex> lock(mutex);
        rootDir = newRoot;
        for (size_t i = 0; i < kNumKinds; ++i)
        {
            const auto kind = static_cast<LibraryAssetKind>(i);
            const auto sub = getKindDefaultSubfolder(kind);
            if (sub.isNotEmpty())
                foldersByKind[i].insert(0, rootDir.getChildFile(sub).getFullPathName());
            foldersByKind[i].removeDuplicates(true);
        }
    }
    saveConfig();
}

bool LibraryManager::ensureDefaultHierarchy()
{
    bool ok = true;
    juce::File r;
    {
        const std::lock_guard<std::mutex> lock(mutex);
        r = rootDir;
    }

    if (!r.isDirectory())
        ok &= r.createDirectory().wasOk();

    for (size_t i = 0; i < kNumKinds; ++i)
    {
        const auto kind = static_cast<LibraryAssetKind>(i);
        const auto sub = getKindDefaultSubfolder(kind);
        if (sub.isNotEmpty())
        {
            const auto subDir = r.getChildFile(sub);
            if (!subDir.isDirectory())
                ok &= subDir.createDirectory().wasOk();
        }
    }
    saveConfig();
    return ok;
}

juce::StringArray LibraryManager::getFolders(LibraryAssetKind kind) const
{
    const std::lock_guard<std::mutex> lock(mutex);
    return foldersByKind[static_cast<size_t>(kind)];
}

bool LibraryManager::addFolder(LibraryAssetKind kind, const juce::File& dir)
{
    if (!dir.isDirectory())
        return false;

    const auto path = dir.getFullPathName();
    bool added = false;
    {
        const std::lock_guard<std::mutex> lock(mutex);
        auto& list = foldersByKind[static_cast<size_t>(kind)];
        if (!list.contains(path, true))
        {
            list.add(path);
            added = true;
        }
    }

    if (added)
    {
        if (kind == LibraryAssetKind::Vst3Plugins)
            syncVst3PathsWithHost();
        rescanKind(kind);
        saveConfig();
    }
    return added;
}

bool LibraryManager::removeFolder(LibraryAssetKind kind, int index)
{
    bool removed = false;
    juce::String removedPath;
    {
        const std::lock_guard<std::mutex> lock(mutex);
        auto& list = foldersByKind[static_cast<size_t>(kind)];
        if (index >= 0 && index < list.size())
        {
            removedPath = list[index];
            list.remove(index);
            removed = true;
        }
    }

    if (removed)
    {
        if (kind == LibraryAssetKind::Vst3Plugins && removedPath.isNotEmpty())
            mimo::dsp::PluginHostManager::instance().removeSearchPath(juce::File(removedPath));
        rescanKind(kind);
        saveConfig();
    }
    return removed;
}

void LibraryManager::syncVst3PathsWithHost() const
{
    const auto vstDirs = getFolders(LibraryAssetKind::Vst3Plugins);
    auto& host = mimo::dsp::PluginHostManager::instance();
    for (const auto& d : vstDirs)
    {
        const juce::File f(d);
        if (f.isDirectory())
            host.addSearchPath(f);
    }
}

void LibraryManager::rescanKind(LibraryAssetKind kind)
{
    const auto idx = static_cast<size_t>(kind);
    const auto dirs = getFolders(kind);
    const auto pattern = getKindExtensionsPattern(kind);
    const bool lookForDirs = (kind == LibraryAssetKind::Vst3Plugins || kind == LibraryAssetKind::Community);

    juce::StringArray found;
    for (const auto& d : dirs)
    {
        const juce::File dir(d);
        if (!dir.isDirectory())
            continue;

        const int flags = lookForDirs ? (juce::File::findFilesAndDirectories) : (juce::File::findFiles);
        for (const auto& f : dir.findChildFiles(flags, true, pattern))
            found.addIfNotAlreadyThere(f.getFullPathName());
    }

    const std::lock_guard<std::mutex> lock(mutex);
    indexedFilesByKind[idx] = std::move(found);
}

void LibraryManager::rescanAll()
{
    for (size_t i = 0; i < kNumKinds; ++i)
        rescanKind(static_cast<LibraryAssetKind>(i));
    syncVst3PathsWithHost();
}

int LibraryManager::getIndexedFileCount(LibraryAssetKind kind) const
{
    const std::lock_guard<std::mutex> lock(mutex);
    return indexedFilesByKind[static_cast<size_t>(kind)].size();
}

juce::StringArray LibraryManager::getIndexedFiles(LibraryAssetKind kind) const
{
    const std::lock_guard<std::mutex> lock(mutex);
    return indexedFilesByKind[static_cast<size_t>(kind)];
}

juce::File LibraryManager::getAutoSortTargetDir(LibraryAssetKind kind, const juce::String& subCategory) const
{
    juce::File base;
    {
        const std::lock_guard<std::mutex> lock(mutex);
        const auto& list = foldersByKind[static_cast<size_t>(kind)];
        if (!list.isEmpty())
            base = juce::File(list[0]);
        else
            base = rootDir.getChildFile(getKindDefaultSubfolder(kind));
    }

    const juce::String safeSub = juce::File::createLegalFileName(subCategory.trim());
    if (safeSub.isNotEmpty())
        base = base.getChildFile(safeSub);

    if (!base.isDirectory())
        base.createDirectory();
    return base;
}

juce::File LibraryManager::resolveFileOrReportMissing(const juce::String& storedPath, bool& outExists) const
{
    const juce::File direct(storedPath);
    if (direct.exists())
    {
        outExists = true;
        return direct;
    }

    const juce::String fname = direct.getFileName();
    if (fname.isNotEmpty())
    {
        const std::lock_guard<std::mutex> lock(mutex);
        for (size_t i = 0; i < kNumKinds; ++i)
        {
            for (const auto& candidate : indexedFilesByKind[i])
            {
                const juce::File cf(candidate);
                if (cf.getFileName().equalsIgnoreCase(fname) && cf.exists())
                {
                    outExists = true;
                    return cf;
                }
            }
        }
    }

    outExists = false;
    return direct;
}

bool LibraryManager::isFirstRunCompleted() const
{
    const std::lock_guard<std::mutex> lock(mutex);
    return firstRunCompleted;
}

void LibraryManager::markFirstRunCompleted(bool completed)
{
    {
        const std::lock_guard<std::mutex> lock(mutex);
        firstRunCompleted = completed;
    }
    saveConfig();
}

juce::File LibraryManager::getSettingsFile() const
{
    const auto dir = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("MiMOHub");
    if (!dir.isDirectory())
        dir.createDirectory();
    return dir.getChildFile("library_paths.json");
}

void LibraryManager::saveConfig() const
{
    auto* rootObj = new juce::DynamicObject();
    {
        const std::lock_guard<std::mutex> lock(mutex);
        rootObj->setProperty("schema_version", "4.0");
        rootObj->setProperty("firstRunCompleted", firstRunCompleted);
        rootObj->setProperty("rootDir", rootDir.getFullPathName());

        auto* foldersObj = new juce::DynamicObject();
        for (size_t i = 0; i < kNumKinds; ++i)
        {
            juce::Array<juce::var> arr;
            for (const auto& p : foldersByKind[i])
                arr.add(p);
            foldersObj->setProperty(getKindKey(static_cast<LibraryAssetKind>(i)), arr);
        }
        rootObj->setProperty("folders", juce::var(foldersObj));
    }

    const auto f = getSettingsFile();
    f.replaceWithText(juce::JSON::toString(juce::var(rootObj), false));
}

void LibraryManager::loadConfig()
{
    const auto f = getSettingsFile();
    if (!f.existsAsFile())
    {
        rescanAll();
        return;
    }

    const auto parsed = juce::JSON::parse(f.loadFileAsString());
    if (!parsed.isObject())
    {
        rescanAll();
        return;
    }

    {
        const std::lock_guard<std::mutex> lock(mutex);
        if (parsed.hasProperty("firstRunCompleted"))
            firstRunCompleted = static_cast<bool>(parsed["firstRunCompleted"]);

        if (parsed.hasProperty("rootDir"))
        {
            const auto rd = parsed["rootDir"].toString().trim();
            if (rd.isNotEmpty())
                rootDir = juce::File(rd);
        }

        const auto foldersVar = parsed["folders"];
        if (foldersVar.isObject())
        {
            for (size_t i = 0; i < kNumKinds; ++i)
            {
                const juce::Identifier key(getKindKey(static_cast<LibraryAssetKind>(i)));
                if (foldersVar.hasProperty(key) && foldersVar[key].isArray())
                {
                    foldersByKind[i].clear();
                    for (const auto& item : *foldersVar[key].getArray())
                    {
                        const auto p = item.toString().trim();
                        if (p.isNotEmpty())
                            foldersByKind[i].addIfNotAlreadyThere(p);
                    }
                }
            }
        }
    }

    rescanAll();
}

} // namespace mimo::data
