#include "SongMapModel.h"
#include "../GUI/MiMOLookAndFeel.h"
#include <algorithm>

namespace mimo::data
{

namespace
{
juce::String colourToHexStr(juce::Colour c)
{
    return c.toDisplayString(true);
}

juce::Colour hexStrToColour(const juce::var& v, juce::Colour fallback)
{
    const juce::String s = v.toString().trim();
    if (s.isEmpty()) return fallback;
    return juce::Colour::fromString(s.length() == 6 ? ("ff" + s) : s);
}

const juce::Colour kSectionPalette[6] = {
    juce::Colour(0xFF38BDF8), // Cyan Input/Intro
    juce::Colour(0xFF4ADE80), // Sage Strofa
    juce::Colour(0xFFF4B942), // Ochre Pre-Rit
    juce::Colour(0xFFE05A47), // Terracotta Ritornello
    juce::Colour(0xFFA78BFA), // Lilac Bridge
    juce::Colour(0xFFF472B6)  // Magenta Outro/Solo
};
} // namespace

SongMapManager::SongMapManager()
{
    initDefaultSections();
}

void SongMapManager::initDefaultSections()
{
    sections.clear();

    auto makeSec = [](const juce::String& sid, const juce::String& sname, int numBars,
                      juce::Colour col, std::initializer_list<ChordStep> chs)
    {
        SongSection s;
        s.id = sid;
        s.name = sname;
        s.bars = numBars;
        s.colour = col;
        s.chords.assign(chs.begin(), chs.end());
        return s;
    };

    sections.push_back(makeSec("sec-1", "Intro", 2, kSectionPalette[0], { { 0, 0, 3 }, { 1, 5, 3 } }));
    sections.push_back(makeSec("sec-2", "Strofa", 4, kSectionPalette[1], { { 0, 9, 4 }, { 1, 5, 3 }, { 2, 0, 0 }, { 3, 7, 0 } }));
    sections.push_back(makeSec("sec-3", "Ritornello", 4, kSectionPalette[3], { { 0, 5, 3 }, { 1, 7, 2 }, { 2, 4, 4 }, { 3, 9, 1 } }));
    sections.push_back(makeSec("sec-4", "Outro", 2, kSectionPalette[5], { { 0, 5, 3 }, { 1, 0, 3 } }));

    currentSectionIdx = 0;
    currentBarInSection = 0;
    queuedSectionIdx = -1;
    selectedSectionIdx = 0;
    lastProcessedGlobalBar = -1;
}

void SongMapManager::addSection(const juce::String& customName)
{
    const int idx = static_cast<int>(sections.size());
    SongSection s;
    s.id = "sec-" + juce::String(juce::Time::getMillisecondCounter()) + "-" + juce::String(idx + 1);
    static const char* kDefaultNames[6] = { "Sezione", "Strofa", "Pre-Rit", "Ritornello", "Bridge", "Outro" };
    s.name = customName.isNotEmpty() ? customName : (juce::String(kDefaultNames[idx % 6]) + " " + juce::String(idx + 1));
    s.bars = 4;
    s.colour = kSectionPalette[idx % 6];
    s.chords = { { 0, 0, 0 }, { 1, 7, 0 }, { 2, 9, 1 }, { 3, 5, 0 } };
    sections.push_back(std::move(s));
    selectedSectionIdx = static_cast<int>(sections.size()) - 1;
}

void SongMapManager::duplicateSection(int idx)
{
    if (idx < 0 || idx >= static_cast<int>(sections.size()))
        return;
    SongSection copy = sections[static_cast<size_t>(idx)];
    copy.id = "sec-" + juce::String(juce::Time::getMillisecondCounter()) + "-d";
    copy.name = copy.name + " (Copia)";
    sections.insert(sections.begin() + idx + 1, std::move(copy));
    selectedSectionIdx = idx + 1;
}

void SongMapManager::removeSection(int idx)
{
    if (sections.size() <= 1 || idx < 0 || idx >= static_cast<int>(sections.size()))
        return;
    sections.erase(sections.begin() + idx);
    const int count = static_cast<int>(sections.size());
    currentSectionIdx = juce::jlimit(0, count - 1, currentSectionIdx);
    selectedSectionIdx = juce::jlimit(0, count - 1, selectedSectionIdx);
    if (queuedSectionIdx >= count) queuedSectionIdx = -1;
}

void SongMapManager::moveSection(int idx, int delta)
{
    const int count = static_cast<int>(sections.size());
    const int target = idx + delta;
    if (idx < 0 || idx >= count || target < 0 || target >= count || idx == target)
        return;
    std::swap(sections[static_cast<size_t>(idx)], sections[static_cast<size_t>(target)]);
    if (selectedSectionIdx == idx) selectedSectionIdx = target;
    else if (selectedSectionIdx == target) selectedSectionIdx = idx;
    if (currentSectionIdx == idx) currentSectionIdx = target;
    else if (currentSectionIdx == target) currentSectionIdx = idx;
}

void SongMapManager::generateChordProgression(int sectionIdx, int styleIdx)
{
    if (sectionIdx < 0 || sectionIdx >= static_cast<int>(sections.size()))
        return;
    auto& sec = sections[static_cast<size_t>(sectionIdx)];
    sec.chords.clear();

    struct ProgStep { int root; int type; };
    static constexpr ProgStep kProgs[4][4] = {
        { { 0, 0 }, { 7, 0 }, { 9, 1 }, { 5, 0 } },   // Pop: I - V - vi - IV
        { { 2, 4 }, { 7, 2 }, { 0, 3 }, { 9, 4 } },   // Neo-Soul: ii7 - V7 - Imaj7 - vi7
        { { 9, 1 }, { 5, 3 }, { 0, 0 }, { 4, 2 } },   // Cinematic: vi - IVmaj7 - I - III7
        { { 0, 4 }, { 5, 5 }, { 10, 0 }, { 7, 4 } }   // Ambient Modal: i7 - IVsus4 - bVII - v7
    };

    const int sIdx = juce::jlimit(0, 3, styleIdx);
    const int nBars = juce::jlimit(1, 32, sec.bars);
    for (int b = 0; b < nBars; ++b)
    {
        const auto& p = kProgs[sIdx][b % 4];
        sec.chords.push_back({ b, p.root, p.type });
    }
}

void SongMapManager::queueSection(int idx)
{
    if (idx < 0 || idx >= static_cast<int>(sections.size()))
        return;
    queuedSectionIdx = idx;
    selectedSectionIdx = idx;
}

void SongMapManager::jumpImmediately(int idx)
{
    if (idx < 0 || idx >= static_cast<int>(sections.size()))
        return;
    currentSectionIdx = idx;
    currentBarInSection = 0;
    queuedSectionIdx = -1;
    selectedSectionIdx = idx;
}

int SongMapManager::getTotalBars() const noexcept
{
    int total = 0;
    for (const auto& s : sections)
        total += std::max(1, s.bars);
    return std::max(1, total);
}

ChordStep SongMapManager::getChordForBar(int secIdx, int barInSec) const noexcept
{
    ChordStep best { 0, 0, 0 };
    if (secIdx < 0 || secIdx >= static_cast<int>(sections.size()))
        return best;
    const auto& sec = sections[static_cast<size_t>(secIdx)];
    int bestOff = -1;
    for (const auto& ch : sec.chords)
    {
        if (ch.barOffset <= barInSec && ch.barOffset >= bestOff)
        {
            best = ch;
            bestOff = ch.barOffset;
        }
    }
    if (bestOff < 0 && !sec.chords.empty())
        best = sec.chords.front();
    return best;
}

void SongMapManager::setChordForBar(int secIdx, int barOffset, int root, int type)
{
    if (secIdx < 0 || secIdx >= static_cast<int>(sections.size()))
        return;
    auto& sec = sections[static_cast<size_t>(secIdx)];
    const int r = ((root % 12) + 12) % 12;
    const int t = juce::jlimit(0, 7, type);
    for (auto& ch : sec.chords)
    {
        if (ch.barOffset == barOffset)
        {
            ch.root = r;
            ch.type = t;
            return;
        }
    }
    sec.chords.push_back({ barOffset, r, t });
    std::sort(sec.chords.begin(), sec.chords.end(),
              [](const ChordStep& a, const ChordStep& b) { return a.barOffset < b.barOffset; });
}

TrackSectionState SongMapManager::getTrackState(int secIdx, const juce::String& nodeId) const
{
    if (secIdx < 0 || secIdx >= static_cast<int>(sections.size()))
        return {};
    const auto& sec = sections[static_cast<size_t>(secIdx)];
    auto it = sec.trackStates.find(nodeId);
    if (it != sec.trackStates.end())
        return it->second;
    return {};
}

void SongMapManager::setTrackActive(int secIdx, const juce::String& nodeId, bool active)
{
    if (secIdx < 0 || secIdx >= static_cast<int>(sections.size()))
        return;
    auto& st = sections[static_cast<size_t>(secIdx)].trackStates[nodeId];
    st.active = active;
}

void SongMapManager::setTrackVariant(int secIdx, const juce::String& nodeId, int variant)
{
    if (secIdx < 0 || secIdx >= static_cast<int>(sections.size()))
        return;
    auto& st = sections[static_cast<size_t>(secIdx)].trackStates[nodeId];
    st.patternVariant = juce::jlimit(0, 3, variant);
}

bool SongMapManager::advanceOneBar(bool& outSectionChanged)
{
    outSectionChanged = false;
    if (!enabled || sections.empty())
        return false;

    const int count = static_cast<int>(sections.size());
    currentSectionIdx = juce::jlimit(0, count - 1, currentSectionIdx);

    if (queuedSectionIdx >= 0 && queuedSectionIdx < count)
    {
        currentSectionIdx = queuedSectionIdx;
        currentBarInSection = 0;
        queuedSectionIdx = -1;
        outSectionChanged = true;
        return true;
    }

    const int secBars = std::max(1, sections[static_cast<size_t>(currentSectionIdx)].bars);
    ++currentBarInSection;
    if (currentBarInSection >= secBars)
    {
        currentBarInSection = 0;
        if (currentSectionIdx + 1 < count)
        {
            ++currentSectionIdx;
        }
        else if (loopSong)
        {
            currentSectionIdx = 0;
        }
        else
        {
            currentSectionIdx = count - 1;
            currentBarInSection = secBars - 1;
            return false;
        }
        outSectionChanged = true;
    }
    return true;
}

juce::var SongMapManager::toVar() const
{
    auto* root = new juce::DynamicObject();
    root->setProperty("enabled", enabled);
    root->setProperty("loopSong", loopSong);
    root->setProperty("currentSectionIdx", currentSectionIdx);

    juce::Array<juce::var> secArr;
    for (const auto& s : sections)
    {
        auto* so = new juce::DynamicObject();
        so->setProperty("id", s.id);
        so->setProperty("name", s.name);
        so->setProperty("bars", s.bars);
        so->setProperty("colour", colourToHexStr(s.colour));
        so->setProperty("sceneSlot", s.sceneSlot);

        juce::Array<juce::var> chArr;
        for (const auto& ch : s.chords)
        {
            auto* co = new juce::DynamicObject();
            co->setProperty("barOffset", ch.barOffset);
            co->setProperty("root", ch.root);
            co->setProperty("type", ch.type);
            chArr.add(juce::var(co));
        }
        so->setProperty("chords", chArr);

        auto* tsObj = new juce::DynamicObject();
        for (const auto& kv : s.trackStates)
        {
            auto* to = new juce::DynamicObject();
            to->setProperty("active", kv.second.active);
            to->setProperty("variant", kv.second.patternVariant);
            tsObj->setProperty(kv.first, juce::var(to));
        }
        so->setProperty("trackStates", juce::var(tsObj));
        secArr.add(juce::var(so));
    }
    root->setProperty("sections", secArr);
    return juce::var(root);
}

void SongMapManager::fromVar(const juce::var& v)
{
    auto* root = v.getDynamicObject();
    if (root == nullptr)
        return;

    enabled = static_cast<bool>(root->getProperty("enabled"));
    loopSong = root->hasProperty("loopSong") ? static_cast<bool>(root->getProperty("loopSong")) : true;

    std::vector<SongSection> loaded;
    if (auto* secArr = root->getProperty("sections").getArray())
    {
        for (const auto& sv : *secArr)
        {
            auto* so = sv.getDynamicObject();
            if (so == nullptr) continue;

            SongSection s;
            s.id = so->getProperty("id").toString();
            s.name = so->getProperty("name").toString();
            s.bars = juce::jlimit(1, 32, static_cast<int>(so->getProperty("bars")));
            s.colour = hexStrToColour(so->getProperty("colour"), kSectionPalette[0]);
            s.sceneSlot = so->hasProperty("sceneSlot") ? static_cast<int>(so->getProperty("sceneSlot")) : -1;

            if (auto* chArr = so->getProperty("chords").getArray())
            {
                for (const auto& cv : *chArr)
                {
                    if (auto* co = cv.getDynamicObject())
                    {
                        ChordStep ch;
                        ch.barOffset = juce::jlimit(0, 31, static_cast<int>(co->getProperty("barOffset")));
                        ch.root = ((static_cast<int>(co->getProperty("root")) % 12) + 12) % 12;
                        ch.type = juce::jlimit(0, 7, static_cast<int>(co->getProperty("type")));
                        s.chords.push_back(ch);
                    }
                }
            }

            if (auto* tsObj = so->getProperty("trackStates").getDynamicObject())
            {
                for (const auto& prop : tsObj->getProperties())
                {
                    if (auto* to = prop.value.getDynamicObject())
                    {
                        TrackSectionState ts;
                        ts.active = to->hasProperty("active") ? static_cast<bool>(to->getProperty("active")) : true;
                        ts.patternVariant = juce::jlimit(0, 3, static_cast<int>(to->getProperty("variant")));
                        s.trackStates[prop.name.toString()] = ts;
                    }
                }
            }
            loaded.push_back(std::move(s));
        }
    }

    if (!loaded.empty())
    {
        sections = std::move(loaded);
        currentSectionIdx = juce::jlimit(0, static_cast<int>(sections.size()) - 1,
                                         static_cast<int>(root->getProperty("currentSectionIdx")));
        selectedSectionIdx = currentSectionIdx;
        currentBarInSection = 0;
        queuedSectionIdx = -1;
    }
}

juce::String SongMapManager::formatChordName(int root, int type)
{
    static const char* kRoots[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    static const char* kTypes[8]  = { "", "m", "7", "maj7", "m7", "sus4", "dim", "aug" };
    return juce::String(kRoots[((root % 12) + 12) % 12]) + kTypes[juce::jlimit(0, 7, type)];
}

const char* SongMapManager::getStyleName(int styleIdx) noexcept
{
    static const char* kStyles[4] = { "Pop", "Neo-Soul", "Cinematic", "Modal" };
    return kStyles[juce::jlimit(0, 3, styleIdx)];
}

} // namespace mimo::data
