#include "ScopeLock.h"
#include <algorithm>
#include <cmath>

namespace mimo::data
{

bool ScopeLockState::isItemFavorite(const juce::String& itemId) const noexcept
{
    return itemId.isNotEmpty() && favorites.contains(itemId);
}

void ScopeLockState::toggleFavorite(const juce::String& itemId)
{
    if (itemId.isEmpty())
        return;
    const int idx = favorites.indexOf(itemId);
    if (idx >= 0)
        favorites.remove(idx);
    else
        favorites.add(itemId);
}

std::vector<ScopeLockItem> ScopeLockState::filterItems(const std::vector<ScopeLockItem>& allItems) const
{
    if (!locked || mode == ScopeLockMode::All)
        return allItems;

    std::vector<ScopeLockItem> out;
    out.reserve(allItems.size());

    const juce::String needle = filterValue.trim().toLowerCase();
    for (const auto& it : allItems)
    {
        if (mode == ScopeLockMode::Favorites)
        {
            if (favorites.contains(it.id))
                out.push_back(it);
        }
        else if (mode == ScopeLockMode::Folder)
        {
            if (needle.isEmpty() || it.folder.toLowerCase().contains(needle) || it.id.toLowerCase().contains(needle))
                out.push_back(it);
        }
        else if (mode == ScopeLockMode::Tag)
        {
            if (needle.isEmpty())
            {
                out.push_back(it);
                continue;
            }
            const juce::String cleanNeedle = needle.startsWith("#") ? needle.substring(1) : needle;
            bool matched = false;
            for (const auto& t : it.tags)
            {
                if (t.toLowerCase().contains(cleanNeedle))
                {
                    matched = true;
                    break;
                }
            }
            if (matched || it.label.toLowerCase().contains(cleanNeedle))
                out.push_back(it);
        }
    }

    return out;
}

int ScopeLockState::resolveIndex(float normalized01, int filteredCount) const noexcept
{
    if (filteredCount <= 0)
        return -1;
    if (filteredCount == 1)
        return 0;
    const float clamped = juce::jlimit(0.0f, 1.0f, normalized01);
    const int idx = static_cast<int>(std::floor(clamped * static_cast<float>(filteredCount)));
    return juce::jlimit(0, filteredCount - 1, idx);
}

juce::String ScopeLockState::getSummaryBadge() const
{
    if (!locked || mode == ScopeLockMode::All)
        return "Libero: Tutto";

    switch (mode)
    {
        case ScopeLockMode::Folder:
        {
            const juce::String leaf = filterValue.fromLastOccurrenceOf("/", false, false)
                                                 .fromLastOccurrenceOf("\\", false, false);
            return "Recinto: " + (leaf.isNotEmpty() ? leaf : "Cartella");
        }
        case ScopeLockMode::Tag:
            return "Recinto: #" + (filterValue.isNotEmpty() ? filterValue : "Tag");
        case ScopeLockMode::Favorites:
            return "Recinto: Preferiti (" + juce::String(favorites.size()) + ")";
        case ScopeLockMode::All:
        default:
            return "Libero: Tutto";
    }
}

juce::String ScopeLockState::modeToString(ScopeLockMode m) noexcept
{
    switch (m)
    {
        case ScopeLockMode::Folder:    return "folder";
        case ScopeLockMode::Tag:       return "tag";
        case ScopeLockMode::Favorites: return "favorites";
        case ScopeLockMode::All:
        default:                       return "all";
    }
}

ScopeLockMode ScopeLockState::stringToMode(const juce::String& s) noexcept
{
    const juce::String l = s.trim().toLowerCase();
    if (l == "folder")    return ScopeLockMode::Folder;
    if (l == "tag")       return ScopeLockMode::Tag;
    if (l == "favorites") return ScopeLockMode::Favorites;
    return ScopeLockMode::All;
}

juce::var ScopeLockState::toVar() const
{
    auto* obj = new juce::DynamicObject();
    obj->setProperty("mode", modeToString(mode));
    obj->setProperty("filterValue", filterValue);
    obj->setProperty("locked", locked);
    juce::Array<juce::var> favArr;
    for (const auto& f : favorites)
        favArr.add(f);
    obj->setProperty("favorites", favArr);
    return juce::var(obj);
}

ScopeLockState ScopeLockState::fromVar(const juce::var& v)
{
    ScopeLockState st;
    if (auto* obj = v.getDynamicObject())
    {
        st.mode = stringToMode(obj->getProperty("mode").toString());
        st.filterValue = obj->getProperty("filterValue").toString();
        st.locked = static_cast<bool>(obj->getProperty("locked"));
        if (auto* arr = obj->getProperty("favorites").getArray())
        {
            for (const auto& entry : *arr)
            {
                const juce::String s = entry.toString();
                if (s.isNotEmpty())
                    st.favorites.addIfNotAlreadyThere(s);
            }
        }
    }
    return st;
}

} // namespace mimo::data
