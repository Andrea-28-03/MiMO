#pragma once

#include <juce_core/juce_core.h>
#include <juce_graphics/juce_graphics.h>
#include <array>
#include <vector>

namespace mimo::data
{

enum class BadgeId : int
{
    Manifesto = 0,
    Suono     = 1,
    Ritmo     = 2,
    Corpo     = 3,
    Palco     = 4,
    Maestro   = 5,
    Count     = 6
};

enum class AdaptiveViewLevel : int
{
    Essential    = 0,
    AdaptiveAuto = 1,
    FullPro      = 2
};

struct BadgeMeta
{
    BadgeId id;
    const char* key;
    const char* title;
    const char* subtitle;
    const char* unlockHint;
    juce::Colour primaryCol;
    juce::Colour rimCol;
};

struct UnlockedBadgeEntry
{
    juce::String key;
    juce::String unlockedAtIso;
    juce::String source;
};

class BadgeProgressStore
{
public:
    BadgeProgressStore();

    static juce::File getStorageFile();
    static const BadgeMeta& getMeta(BadgeId id) noexcept;
    static std::array<BadgeMeta, 6> getAllMeta() noexcept;

    void load();
    void save() const;
    void resetAll();

    bool isUnlocked(BadgeId id) const noexcept;
    int getUnlockedCount() const noexcept;
    juce::String getUnlockedDateIso(BadgeId id) const;

    // Restituisce true solo la PRIMA volta che la spilla viene sbloccata
    bool unlockBadge(BadgeId id, const juce::String& source = "onboarding");

    bool isChapterDone(int chapterIdx) const noexcept;
    // Marca il capitolo come completato, sblocca la relativa spilla (e Maestro se tutti e 4 fatti).
    // Restituisce l'elenco delle spille appena sbloccate in questa chiamata.
    std::vector<BadgeId> markChapterDone(int chapterIdx, const juce::String& source = "onboarding");

    bool isManifestoViewed() const noexcept { return manifestoViewed; }
    void setManifestoViewed(bool v);

    bool isOnboardingDismissed() const noexcept { return onboardingDismissed; }
    void setOnboardingDismissed(bool v);

    AdaptiveViewLevel getAdaptiveViewLevel() const noexcept { return adaptiveViewLevel; }
    void setAdaptiveViewLevel(AdaptiveViewLevel lvl);

    bool isAdaptiveProUnlocked() const noexcept { return adaptiveProUnlocked; }
    void setAdaptiveProUnlocked(bool v);

    int getProActionCount() const noexcept { return proActionCount; }
    void setProActionCount(int cnt);

    bool getEffectiveFullView() const noexcept;

private:
    static constexpr int kSchemaVersion = 1;
    bool manifestoViewed = false;
    bool onboardingDismissed = false;
    AdaptiveViewLevel adaptiveViewLevel = AdaptiveViewLevel::AdaptiveAuto;
    bool adaptiveProUnlocked = false;
    int proActionCount = 0;
    std::array<bool, 4> chaptersDone { false, false, false, false };
    std::vector<UnlockedBadgeEntry> unlockedBadges;

    int findEntryIndex(const juce::String& key) const noexcept;
};

} // namespace mimo::data
