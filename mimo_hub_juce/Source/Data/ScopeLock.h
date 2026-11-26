#pragma once

#include <juce_core/juce_core.h>
#include <vector>

namespace mimo::data
{

enum class ScopeLockMode
{
    All = 0,
    Folder,
    Tag,
    Favorites
};

struct ScopeLockItem
{
    juce::String id;         // Unique path or preset ID
    juce::String label;      // Display name
    juce::String folder;     // Folder / category path
    juce::StringArray tags;  // Associated tags (e.g. "KickCaldo", "Ambient")
};

/**
 * Reusable "Recinto sulla Rotella" (Scope Lock) state & deterministic mapper.
 * Locks 0%..100% of a modulatable selector knob onto a Folder, Tag, or Favorites list.
 */
struct ScopeLockState
{
    ScopeLockMode mode = ScopeLockMode::All;
    juce::String filterValue;
    bool locked = false;
    juce::StringArray favorites;

    bool isItemFavorite(const juce::String& itemId) const noexcept;
    void toggleFavorite(const juce::String& itemId);

    std::vector<ScopeLockItem> filterItems(const std::vector<ScopeLockItem>& allItems) const;
    int resolveIndex(float normalized01, int filteredCount) const noexcept;
    juce::String getSummaryBadge() const;

    static juce::String modeToString(ScopeLockMode m) noexcept;
    static ScopeLockMode stringToMode(const juce::String& s) noexcept;
    juce::var toVar() const;
    static ScopeLockState fromVar(const juce::var& v);
};

} // namespace mimo::data
