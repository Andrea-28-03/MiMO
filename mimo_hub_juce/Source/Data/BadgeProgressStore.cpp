#include "BadgeProgressStore.h"

namespace mimo::data
{

BadgeProgressStore::BadgeProgressStore() = default;

juce::File BadgeProgressStore::getStorageFile()
{
    const auto dir = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
                         .getChildFile("MiMOHub");
    dir.createDirectory();
    return dir.getChildFile("profile_badges.json");
}

std::array<BadgeMeta, 6> BadgeProgressStore::getAllMeta() noexcept
{
    return {{
        { BadgeId::Manifesto, "badge_manifesto", "Stella Polare",
          "Il Manifesto di MiMO", "Sfoglia i 4 Poster",
          juce::Colour(0xFF1D4ED8), juce::Colour(0xFFEAB308) },
        { BadgeId::Suono,     "badge_suono",     "Primo Suono",
          "Strumento e Timbro", "Completa Capitolo Suono",
          juce::Colour(0xFFE05A47), juce::Colour(0xFFD97757) },
        { BadgeId::Ritmo,     "badge_ritmo",     "Groove & Band",
          "Ritmo e Tempo", "Completa Capitolo Ritmo",
          juce::Colour(0xFFD99B26), juce::Colour(0xFFE5B84B) },
        { BadgeId::Corpo,     "badge_corpo",     "Gesto Vivo",
          "Corpo, Voce e CV", "Completa Capitolo Corpo",
          juce::Colour(0xFF0EA5E9), juce::Colour(0xFF94A3B8) },
        { BadgeId::Palco,     "badge_palco",     "Regia & Palco",
          "Timeline e Live", "Completa Capitolo Palco",
          juce::Colour(0xFF2E9E6B), juce::Colour(0xFFCBD5E1) },
        { BadgeId::Maestro,   "badge_maestro",   "Liutaio Digitale",
          "Tutti i 4 Capitoli", "Sblocca i 4 Capitoli",
          juce::Colour(0xFFEC4899), juce::Colour(0xFFF59E0B) }
    }};
}

const BadgeMeta& BadgeProgressStore::getMeta(BadgeId id) noexcept
{
    static const auto all = getAllMeta();
    const int idx = juce::jlimit(0, 5, static_cast<int>(id));
    return all[static_cast<size_t>(idx)];
}

int BadgeProgressStore::findEntryIndex(const juce::String& key) const noexcept
{
    for (int i = 0; i < static_cast<int>(unlockedBadges.size()); ++i)
        if (unlockedBadges[static_cast<size_t>(i)].key == key)
            return i;
    return -1;
}

bool BadgeProgressStore::isUnlocked(BadgeId id) const noexcept
{
    return findEntryIndex(getMeta(id).key) >= 0;
}

int BadgeProgressStore::getUnlockedCount() const noexcept
{
    int count = 0;
    for (int i = 0; i < static_cast<int>(BadgeId::Count); ++i)
        if (isUnlocked(static_cast<BadgeId>(i)))
            ++count;
    return count;
}

juce::String BadgeProgressStore::getUnlockedDateIso(BadgeId id) const
{
    const int idx = findEntryIndex(getMeta(id).key);
    if (idx < 0)
        return {};
    return unlockedBadges[static_cast<size_t>(idx)].unlockedAtIso;
}

bool BadgeProgressStore::unlockBadge(BadgeId id, const juce::String& source)
{
    const auto& meta = getMeta(id);
    if (findEntryIndex(meta.key) >= 0)
        return false;

    UnlockedBadgeEntry entry;
    entry.key = meta.key;
    entry.unlockedAtIso = juce::Time::getCurrentTime().toISO8601(true);
    entry.source = source.isNotEmpty() ? source : "onboarding";
    unlockedBadges.push_back(entry);
    save();
    return true;
}

bool BadgeProgressStore::isChapterDone(int chapterIdx) const noexcept
{
    if (chapterIdx < 0 || chapterIdx >= 4)
        return false;
    return chaptersDone[static_cast<size_t>(chapterIdx)];
}

std::vector<BadgeId> BadgeProgressStore::markChapterDone(int chapterIdx, const juce::String& source)
{
    std::vector<BadgeId> newlyUnlocked;
    if (chapterIdx < 0 || chapterIdx >= 4)
        return newlyUnlocked;

    const bool changedChapter = !chaptersDone[static_cast<size_t>(chapterIdx)];
    chaptersDone[static_cast<size_t>(chapterIdx)] = true;

    static const BadgeId kChapterBadges[4] = {
        BadgeId::Suono, BadgeId::Ritmo, BadgeId::Corpo, BadgeId::Palco
    };

    if (unlockBadge(kChapterBadges[chapterIdx], source))
        newlyUnlocked.push_back(kChapterBadges[chapterIdx]);

    if (chaptersDone[0] && chaptersDone[1] && chaptersDone[2] && chaptersDone[3])
    {
        if (unlockBadge(BadgeId::Maestro, source))
            newlyUnlocked.push_back(BadgeId::Maestro);
    }

    if (changedChapter && newlyUnlocked.empty())
        save();

    return newlyUnlocked;
}

void BadgeProgressStore::setManifestoViewed(bool v)
{
    if (manifestoViewed == v)
        return;
    manifestoViewed = v;
    save();
}

void BadgeProgressStore::setOnboardingDismissed(bool v)
{
    if (onboardingDismissed == v)
        return;
    onboardingDismissed = v;
    save();
}

void BadgeProgressStore::setAdaptiveViewLevel(AdaptiveViewLevel lvl)
{
    if (adaptiveViewLevel == lvl)
        return;
    adaptiveViewLevel = lvl;
    save();
}

void BadgeProgressStore::setAdaptiveProUnlocked(bool v)
{
    if (adaptiveProUnlocked == v)
        return;
    adaptiveProUnlocked = v;
    save();
}

void BadgeProgressStore::setProActionCount(int cnt)
{
    if (proActionCount == cnt)
        return;
    proActionCount = cnt;
    save();
}

bool BadgeProgressStore::getEffectiveFullView() const noexcept
{
    if (adaptiveViewLevel == AdaptiveViewLevel::FullPro)
        return true;
    if (adaptiveViewLevel == AdaptiveViewLevel::Essential)
        return false;
    return adaptiveProUnlocked;
}

void BadgeProgressStore::load()
{
    const auto f = getStorageFile();
    if (!f.existsAsFile())
        return;

    const auto parsed = juce::JSON::parse(f.loadFileAsString());
    auto* obj = parsed.getDynamicObject();
    if (obj == nullptr)
        return;

    manifestoViewed     = static_cast<bool>(obj->getProperty("manifestoViewed"));
    onboardingDismissed = static_cast<bool>(obj->getProperty("onboardingDismissed"));
    adaptiveProUnlocked = static_cast<bool>(obj->getProperty("adaptiveProUnlocked"));
    proActionCount      = static_cast<int>(obj->getProperty("proActionCount"));

    const int lvlInt = obj->hasProperty("adaptiveViewLevel")
        ? static_cast<int>(obj->getProperty("adaptiveViewLevel"))
        : static_cast<int>(AdaptiveViewLevel::AdaptiveAuto);
    adaptiveViewLevel = static_cast<AdaptiveViewLevel>(juce::jlimit(0, 2, lvlInt));

    chaptersDone = { false, false, false, false };
    if (auto* chArr = obj->getProperty("chaptersDone").getArray())
    {
        for (int i = 0; i < juce::jmin(4, chArr->size()); ++i)
            chaptersDone[static_cast<size_t>(i)] = static_cast<bool>((*chArr)[i]);
    }

    unlockedBadges.clear();
    if (auto* bArr = obj->getProperty("unlockedBadges").getArray())
    {
        for (const auto& item : *bArr)
        {
            if (auto* bo = item.getDynamicObject())
            {
                UnlockedBadgeEntry e;
                e.key = bo->getProperty("id").toString();
                e.unlockedAtIso = bo->getProperty("unlockedAtIso").toString();
                e.source = bo->getProperty("source").toString();
                if (e.key.isNotEmpty() && findEntryIndex(e.key) < 0)
                    unlockedBadges.push_back(e);
            }
        }
    }
}

void BadgeProgressStore::save() const
{
    auto* root = new juce::DynamicObject();
    root->setProperty("schemaVersion", kSchemaVersion);
    root->setProperty("manifestoViewed", manifestoViewed);
    root->setProperty("onboardingDismissed", onboardingDismissed);
    root->setProperty("adaptiveViewLevel", static_cast<int>(adaptiveViewLevel));
    root->setProperty("adaptiveProUnlocked", adaptiveProUnlocked);
    root->setProperty("proActionCount", proActionCount);

    juce::Array<juce::var> chArr;
    for (int i = 0; i < 4; ++i)
        chArr.add(chaptersDone[static_cast<size_t>(i)]);
    root->setProperty("chaptersDone", chArr);

    juce::Array<juce::var> bArr;
    for (const auto& e : unlockedBadges)
    {
        auto* bo = new juce::DynamicObject();
        bo->setProperty("id", e.key);
        bo->setProperty("unlockedAtIso", e.unlockedAtIso);
        bo->setProperty("source", e.source);
        bArr.add(juce::var(bo));
    }
    root->setProperty("unlockedBadges", bArr);

    getStorageFile().replaceWithText(juce::JSON::toString(juce::var(root), false));
}

void BadgeProgressStore::resetAll()
{
    manifestoViewed = false;
    onboardingDismissed = false;
    adaptiveViewLevel = AdaptiveViewLevel::AdaptiveAuto;
    adaptiveProUnlocked = false;
    proActionCount = 0;
    chaptersDone = { false, false, false, false };
    unlockedBadges.clear();
    save();
}

} // namespace mimo::data
