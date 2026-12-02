#include "TimelineModel.h"
#include <algorithm>
#include <cmath>

namespace mimo::data
{

namespace
{
const juce::Colour kSectionPalette[6] = {
    juce::Colour(0xFFD99B26),
    juce::Colour(0xFFE05355),
    juce::Colour(0xFF38BDF8),
    juce::Colour(0xFF6BCB77),
    juce::Colour(0xFFA78BFA),
    juce::Colour(0xFFF59E0B)
};
} // namespace

// ============================================================================
// AutomationSubLane
// ============================================================================
float AutomationSubLane::evaluate(double beatPos) const noexcept
{
    if (points.empty())
        return 0.5f;
    if (points.size() == 1 || beatPos <= points.front().beatPos)
        return juce::jlimit(0.0f, 1.0f, points.front().value);
    if (beatPos >= points.back().beatPos)
        return juce::jlimit(0.0f, 1.0f, points.back().value);

    size_t i1 = 0;
    for (size_t i = 0; i + 1 < points.size(); ++i)
    {
        if (beatPos >= points[i].beatPos && beatPos <= points[i + 1].beatPos)
        {
            i1 = i;
            break;
        }
    }

    const size_t i2 = i1 + 1;
    const auto& p1 = points[i1];
    const auto& p2 = points[i2];
    if (p1.stepHold)
        return juce::jlimit(0.0f, 1.0f, p1.value);

    const double dt = p2.beatPos - p1.beatPos;
    if (dt <= 1e-6)
        return juce::jlimit(0.0f, 1.0f, p2.value);

    float t = static_cast<float>((beatPos - p1.beatPos) / dt);
    if (std::abs(p1.tension) > 0.001f)
    {
        // Exponential curve warp controlled by tension [-1..+1]
        const float expVal = std::pow(2.0f, p1.tension * 2.5f);
        t = std::pow(juce::jlimit(0.0f, 1.0f, t), expVal);
        return juce::jlimit(0.0f, 1.0f, p1.value + (p2.value - p1.value) * t);
    }

    // Smooth Catmull-Rom interpolation across neighbors when linear tension is 0
    const float y0 = (i1 > 0) ? points[i1 - 1].value : p1.value;
    const float y1 = p1.value;
    const float y2 = p2.value;
    const float y3 = (i2 + 1 < points.size()) ? points[i2 + 1].value : y2;

    const float t2 = t * t;
    const float t3 = t2 * t;
    const float val = 0.5f * ((2.0f * y1)
                              + (-y0 + y2) * t
                              + (2.0f * y0 - 5.0f * y1 + 4.0f * y2 - y3) * t2
                              + (-y0 + 3.0f * y1 - 3.0f * y2 + y3) * t3);
    return juce::jlimit(0.0f, 1.0f, val);
}

void AutomationSubLane::insertPoint(double beatPos, float normVal, float tension, bool snapReplaceNear)
{
    const double safeBeat = std::max(0.0, beatPos);
    const float safeVal = juce::jlimit(0.0f, 1.0f, normVal);

    if (snapReplaceNear)
    {
        for (auto& pt : points)
        {
            if (std::abs(pt.beatPos - safeBeat) < 0.05)
            {
                pt.beatPos = safeBeat;
                pt.value = safeVal;
                pt.tension = tension;
                return;
            }
        }
    }

    points.push_back({ safeBeat, safeVal, tension, false });
    std::sort(points.begin(), points.end(), [](const auto& a, const auto& b) {
        return a.beatPos < b.beatPos;
    });
}

void AutomationSubLane::insertOverwritePoint(double beatPos, float normVal)
{
    const double safeBeat = std::max(0.0, beatPos);
    const float safeVal = juce::jlimit(0.0f, 1.0f, normVal);

    if (lastWriteBeat >= 0.0 && safeBeat > lastWriteBeat && (safeBeat - lastWriteBeat) < 2.0)
    {
        const double wStart = lastWriteBeat;
        const double wEnd = safeBeat + 0.02;
        points.erase(std::remove_if(points.begin(), points.end(), [&](const TimelineAutomationPoint& pt)
        {
            return pt.beatPos > wStart && pt.beatPos <= wEnd;
        }), points.end());
    }
    lastWriteBeat = safeBeat;
    insertPoint(safeBeat, safeVal, 0.0f, true);
}

void AutomationSubLane::removePointAt(size_t idx)
{
    if (idx < points.size())
        points.erase(points.begin() + static_cast<std::ptrdiff_t>(idx));
}

void AutomationSubLane::thinPoints(double minBeatDelta, float minValDelta)
{
    if (points.size() <= 2)
        return;

    std::vector<TimelineAutomationPoint> kept;
    kept.reserve(points.size());
    kept.push_back(points.front());

    for (size_t i = 1; i + 1 < points.size(); ++i)
    {
        const auto& prev = kept.back();
        const auto& cur = points[i];
        if ((cur.beatPos - prev.beatPos) >= minBeatDelta || std::abs(cur.value - prev.value) >= minValDelta)
            kept.push_back(cur);
    }
    kept.push_back(points.back());
    points = std::move(kept);
}

void AutomationSubLane::smartSimplify(float toleranceNorm)
{
    if (points.size() <= 3)
        return;

    const float tol = juce::jlimit(0.005f, 0.25f, toleranceNorm);
    const size_t n = points.size();
    std::vector<uint8_t> keep(n, 0);
    keep.front() = 1;
    keep.back() = 1;

    std::vector<std::pair<size_t, size_t>> stack;
    stack.push_back({ 0, n - 1 });

    while (!stack.empty())
    {
        const auto [a, b] = stack.back();
        stack.pop_back();
        if (b <= a + 1)
            continue;

        const double tA = points[a].beatPos;
        const double dt = points[b].beatPos - tA;
        const float yA = points[a].value;
        const float dy = points[b].value - yA;

        float maxErr = 0.0f;
        size_t maxIdx = a;
        for (size_t i = a + 1; i < b; ++i)
        {
            const float frac = (dt > 1e-6) ? static_cast<float>((points[i].beatPos - tA) / dt) : 0.0f;
            const float expected = yA + dy * frac;
            const float err = std::abs(points[i].value - expected);
            if (err > maxErr)
            {
                maxErr = err;
                maxIdx = i;
            }
        }
        if (maxErr > tol && maxIdx > a && maxIdx < b)
        {
            keep[maxIdx] = 1;
            stack.push_back({ a, maxIdx });
            stack.push_back({ maxIdx, b });
        }
    }

    std::vector<TimelineAutomationPoint> simplified;
    simplified.reserve(n);
    for (size_t i = 0; i < n; ++i)
        if (keep[i])
            simplified.push_back(points[i]);
    points = std::move(simplified);
}

// ============================================================================
// TimelineTrack
// ============================================================================
AutomationSubLane* TimelineTrack::findAutomationLane(const juce::String& paramKey, const juce::String& targetNid) noexcept
{
    for (auto& l : automationLanes)
    {
        if (l.paramKey != paramKey) continue;
        if (targetNid.isEmpty() || l.targetNodeId == targetNid || (l.targetNodeId.isEmpty() && targetNid == nodeId))
            return &l;
    }
    return nullptr;
}

const AutomationSubLane* TimelineTrack::findAutomationLane(const juce::String& paramKey, const juce::String& targetNid) const noexcept
{
    for (const auto& l : automationLanes)
    {
        if (l.paramKey != paramKey) continue;
        if (targetNid.isEmpty() || l.targetNodeId == targetNid || (l.targetNodeId.isEmpty() && targetNid == nodeId))
            return &l;
    }
    return nullptr;
}

AutomationSubLane& TimelineTrack::getOrCreateAutomationLane(const juce::String& paramKey,
                                                            const juce::String& label,
                                                            juce::Colour col,
                                                            const juce::String& targetNid,
                                                            const juce::String& srcLbl)
{
    if (auto* existing = findAutomationLane(paramKey, targetNid))
    {
        if (srcLbl.isNotEmpty() && existing->sourceLabel.isEmpty())
            existing->sourceLabel = srcLbl;
        return *existing;
    }

    AutomationSubLane lane;
    const bool isSubTarget = targetNid.isNotEmpty() && targetNid != nodeId;
    lane.id = id + "::" + (isSubTarget ? (targetNid + "::") : juce::String()) + paramKey;
    lane.paramKey = paramKey;
    lane.label = label.isNotEmpty() ? label : paramKey;
    lane.targetNodeId = isSubTarget ? targetNid : juce::String();
    lane.sourceLabel = srcLbl;
    lane.colour = col;
    lane.visible = true;
    automationLanes.push_back(std::move(lane));
    return automationLanes.back();
}

// ============================================================================
// TimelineProject
// ============================================================================
TimelineProject::TimelineProject()
{
    clearAndInitDefaults();
}

void TimelineProject::clearAndInitDefaults()
{
    version = 1;
    ghostHandsEnabled = false; // SPENTO di default
    proMode = false;
    punchInOutEnabled = false;
    punchInBeat = 0.0;
    punchOutBeat = 16.0;
    showAllAutomation = false;
    snapBeats = 0.0;
    snapEnabled = true;
    snapMagnetic = false;
    recMode = 0;
    autoCrossfade = true;
    rippleEdit = false;
    showSectionsTrack = true;
    showChordsTrack = false;
    showTempoTrack = false;
    showMarkersTrack = false;
    nextUid = 1;
    nextTakeGroupId = 1;
    ++revision;
    tracks.clear();
    sections.clear();
    savedGestures.clear();
    ghostVisualStates.clear();

    TimelineSection intro;
    intro.id = "sec-intro";
    intro.name = "Intro";
    intro.startBeat = 0.0;
    intro.lengthBeats = 16.0;
    intro.colour = kSectionPalette[0];
    sections.push_back(std::move(intro));
}

TimelineTrack* TimelineProject::findTrackByNodeId(const juce::String& nodeId) noexcept
{
    for (auto& t : tracks)
        if (t.nodeId == nodeId)
            return &t;
    return nullptr;
}

const TimelineTrack* TimelineProject::findTrackByNodeId(const juce::String& nodeId) const noexcept
{
    for (const auto& t : tracks)
        if (t.nodeId == nodeId)
            return &t;
    return nullptr;
}

TimelineTrack* TimelineProject::findTrackOwningNode(const juce::String& nodeId) noexcept
{
    if (auto* direct = findTrackByNodeId(nodeId))
        return direct;
    for (auto& t : tracks)
    {
        for (const auto& fxId : t.fxNodeIds)
            if (fxId == nodeId)
                return &t;
        for (const auto& instId : t.attachedInstrumentIds)
            if (instId == nodeId)
                return &t;
    }
    return nullptr;
}

const TimelineTrack* TimelineProject::findTrackOwningNode(const juce::String& nodeId) const noexcept
{
    if (const auto* direct = findTrackByNodeId(nodeId))
        return direct;
    for (const auto& t : tracks)
    {
        for (const auto& fxId : t.fxNodeIds)
            if (fxId == nodeId)
                return &t;
        for (const auto& instId : t.attachedInstrumentIds)
            if (instId == nodeId)
                return &t;
    }
    return nullptr;
}

TimelineTrack* TimelineProject::findTrackById(const juce::String& trackId) noexcept
{
    for (auto& t : tracks)
        if (t.id == trackId)
            return &t;
    return nullptr;
}

TimelineTrack& TimelineProject::ensureTrackForNode(const juce::String& nodeId,
                                                   const juce::String& name,
                                                   juce::Colour colour,
                                                   TimelineTrack::Kind kind,
                                                   const juce::String& groupId)
{
    if (auto* existing = findTrackByNodeId(nodeId))
    {
        if (existing->name != name)
        {
            existing->name = name;
            ++revision;
        }
        if (!colour.isTransparent() && existing->colour != colour)
        {
            existing->colour = colour;
            ++revision;
        }
        if (existing->kind != kind)
        {
            existing->kind = kind;
            ++revision;
        }
        if (existing->parentGroupId != groupId)
        {
            existing->parentGroupId = groupId;
            ++revision;
        }
        existing->folderDepth = groupId.isNotEmpty() ? 1 : 0;
        return *existing;
    }

    TimelineTrack t;
    t.id = "trk-" + nodeId;
    t.nodeId = nodeId;
    t.name = name.isNotEmpty() ? name : nodeId;
    t.colour = colour.isTransparent() ? juce::Colour(0xFFD99B26) : colour;
    t.kind = kind;
    t.parentGroupId = groupId;
    t.folderDepth = groupId.isNotEmpty() ? 1 : 0;
    tracks.push_back(std::move(t));
    ++revision;
    return tracks.back();
}

void TimelineProject::removeOrphanTracks(const std::vector<juce::String>& validNodeIds)
{
    const size_t prevCount = tracks.size();
    tracks.erase(std::remove_if(tracks.begin(), tracks.end(), [&](TimelineTrack& t)
    {
        for (const auto& id : validNodeIds)
        {
            if (id == t.nodeId)
            {
                t.disconnectedFromMixer = false;
                return false;
            }
        }
        bool hasData = !t.clips.empty();
        if (!hasData)
            for (const auto& l : t.automationLanes)
                if (!l.points.empty()) { hasData = true; break; }
        if (hasData)
        {
            t.disconnectedFromMixer = true;
            return false; // Preserva dati registrati marcando badge avviso
        }
        return true;
    }), tracks.end());
    if (tracks.size() != prevCount)
        ++revision;
}

double TimelineProject::getMaxBeatLength() const noexcept
{
    double maxB = 32.0; // minimo 8 battute (4/4)
    for (const auto& s : sections)
        maxB = std::max(maxB, s.startBeat + s.lengthBeats);
    for (const auto& t : tracks)
    {
        for (const auto& c : t.clips)
            maxB = std::max(maxB, c.startBeat + c.lengthBeats);
        for (const auto& a : t.automationLanes)
            if (!a.points.empty())
                maxB = std::max(maxB, a.points.back().beatPos);
    }
    return maxB;
}

const TimelineSection* TimelineProject::findSectionAtBeat(double beatPos) const noexcept
{
    for (const auto& s : sections)
    {
        if (beatPos >= s.startBeat && beatPos < (s.startBeat + s.lengthBeats))
            return &s;
    }
    return nullptr;
}

void TimelineProject::addSection(const juce::String& name, double lengthBeats, juce::Colour col)
{
    double endBeat = 0.0;
    for (const auto& s : sections)
        endBeat = std::max(endBeat, s.startBeat + s.lengthBeats);

    TimelineSection sec;
    sec.id = "sec-" + juce::String(static_cast<int>(allocateUid()));
    sec.name = name.isNotEmpty() ? name : ("Parte " + juce::String(static_cast<int>(sections.size()) + 1));
    sec.startBeat = endBeat;
    sec.lengthBeats = std::max(4.0, lengthBeats);
    sec.colour = col.isTransparent() ? kSectionPalette[sections.size() % 6] : col;
    sections.push_back(std::move(sec));
}

void TimelineProject::recordAutomationPoint(const juce::String& nodeId,
                                            const juce::String& paramKey,
                                            const juce::String& label,
                                            juce::Colour colour,
                                            double beatPos,
                                            float normVal,
                                            bool markWriteArmed,
                                            const juce::String& targetNodeId,
                                            const juce::String& sourceLabel)
{
    const juce::String resolvedTarget = targetNodeId.isNotEmpty() ? targetNodeId : nodeId;
    auto* trk = findTrackOwningNode(resolvedTarget);
    if (trk == nullptr)
        return; // Regola 1: mai creare tracce orfane per nodi non collegati al SongMixer

    const bool hadLane = (trk->findAutomationLane(paramKey, resolvedTarget) != nullptr);
    auto& lane = trk->getOrCreateAutomationLane(paramKey, label, colour, resolvedTarget, sourceLabel);
    if (!hadLane)
        trk->expandedAutomation = true;
    if (markWriteArmed)
    {
        lane.armedForWrite = true;
        lane.ghostOverridden = false;
        lane.insertOverwritePoint(beatPos, normVal);
    }
    else
    {
        lane.insertPoint(beatPos, normVal, 0.0f, true);
    }
}

void TimelineProject::setGhostOverride(const juce::String& nodeId,
                                       const juce::String& paramKey,
                                       float liveNormVal,
                                       double beatPos)
{
    auto* trk = findTrackOwningNode(nodeId);
    if (trk == nullptr) return;
    if (auto* lane = trk->findAutomationLane(paramKey, nodeId))
    {
        if (!lane->points.empty() && !lane->bypassed)
        {
            lane->ghostOverridden = true;
            lane->liveOverrideValue = juce::jlimit(0.0f, 1.0f, liveNormVal);
            lane->overrideStartBeat = beatPos;
        }
    }
}

void TimelineProject::clearOverrideForParam(const juce::String& nodeId, const juce::String& paramKey) noexcept
{
    if (auto* trk = findTrackOwningNode(nodeId))
        if (auto* lane = trk->findAutomationLane(paramKey, nodeId))
            lane->ghostOverridden = false;
}

void TimelineProject::clearAllOverrides() noexcept
{
    for (auto& t : tracks)
    {
        for (auto& l : t.automationLanes)
        {
            l.ghostOverridden = false;
            l.armedForWrite = false;
        }
    }
}

void TimelineProject::finalizeRecordedAutomation()
{
    bool anyChanged = false;
    for (auto& t : tracks)
    {
        for (auto& l : t.automationLanes)
        {
            if (l.armedForWrite)
            {
                if (l.points.size() > 6)
                    l.smartSimplify(0.022f);
                l.armedForWrite = false;
                l.lastWriteBeat = -1.0;
                anyChanged = true;
            }
        }
    }
    if (anyChanged)
        ++revision;
}

bool TimelineProject::hasAnyOverride() const noexcept
{
    for (const auto& t : tracks)
        for (const auto& l : t.automationLanes)
            if (l.ghostOverridden)
                return true;
    return false;
}

bool TimelineProject::hasAnyAutomationData() const noexcept
{
    for (const auto& t : tracks)
        for (const auto& l : t.automationLanes)
            if (!l.points.empty())
                return true;
    return false;
}

void TimelineProject::setActiveTakeInGroup(TimelineTrack& track, int takeGroupId, const juce::String& activeClipId)
{
    if (takeGroupId <= 0)
        return;
    for (auto& c : track.clips)
    {
        if (c.takeGroupId == takeGroupId)
            c.isActiveCompTake = (c.id == activeClipId);
    }
}

float TimelineClip::evaluateFadeCurve(double normT, FadeCurveType shape) noexcept
{
    const double t = juce::jlimit(0.0, 1.0, normT);
    switch (shape)
    {
        case FadeCurveType::Linear:
            return static_cast<float>(t);
        case FadeCurveType::ConstantPower:
            return static_cast<float>(std::sin(t * juce::MathConstants<double>::halfPi));
        case FadeCurveType::FastLog:
            return static_cast<float>(1.0 - std::pow(1.0 - t, 2.5));
        case FadeCurveType::SlowExp:
            return static_cast<float>(std::pow(t, 2.5));
        case FadeCurveType::SCurve:
            return static_cast<float>(0.5 - 0.5 * std::cos(t * juce::MathConstants<double>::pi));
    }
    return static_cast<float>(t);
}

bool TimelineProject::isClipLinked(const juce::String& clipId) const noexcept
{
    juce::String patId;
    for (const auto& t : tracks)
    {
        for (const auto& c : t.clips)
        {
            if (c.id == clipId)
            {
                patId = c.sharedPatternId;
                break;
            }
        }
        if (patId.isNotEmpty())
            break;
    }
    if (patId.isEmpty())
        return false;

    int count = 0;
    for (const auto& t : tracks)
    {
        for (const auto& c : t.clips)
        {
            if (c.sharedPatternId == patId && ++count >= 2)
                return true;
        }
    }
    return false;
}

void TimelineProject::syncLinkedPatternFrom(const juce::String& sourceClipId)
{
    const TimelineClip* srcClip = nullptr;
    for (const auto& t : tracks)
    {
        for (const auto& c : t.clips)
        {
            if (c.id == sourceClipId)
            {
                srcClip = &c;
                break;
            }
        }
        if (srcClip != nullptr)
            break;
    }
    if (srcClip == nullptr || srcClip->sharedPatternId.isEmpty() || srcClip->type != TimelineClip::Type::Midi)
        return;

    const juce::String patId = srcClip->sharedPatternId;
    const auto notesCopy = srcClip->midiNotes;
    const double loopCycleCopy = srcClip->loopCycleBeats;
    bool anyUpdated = false;

    for (auto& t : tracks)
    {
        for (auto& c : t.clips)
        {
            if (c.id == sourceClipId || c.sharedPatternId != patId || c.type != TimelineClip::Type::Midi)
                continue;
            c.midiNotes = notesCopy;
            for (auto& mn : c.midiNotes)
                mn.id = allocateUid();
            c.loopCycleBeats = loopCycleCopy;
            anyUpdated = true;
        }
    }
    if (anyUpdated)
        bumpRevision();
}

bool TimelineProject::makeClipUnique(const juce::String& clipId)
{
    for (auto& t : tracks)
    {
        for (auto& c : t.clips)
        {
            if (c.id == clipId)
            {
                if (c.sharedPatternId.isEmpty())
                    return false;
                c.sharedPatternId.clear();
                if (!c.name.endsWith(" (Unica)"))
                    c.name += " (Unica)";
                bumpRevision();
                return true;
            }
        }
    }
    return false;
}

double TimelineProject::computeAdaptiveSnap(double pixelsPerBeat, bool altPressed, double manualSnapBeats) noexcept
{
    if (altPressed)
        return 0.0; // Free micro-editing while Alt is held
    if (manualSnapBeats > 0.0)
        return manualSnapBeats;

    if (pixelsPerBeat < 14.0) return 4.0;   // 1 Bar (4/4)
    if (pixelsPerBeat < 36.0) return 1.0;   // 1/4 Beat
    if (pixelsPerBeat < 90.0) return 0.25;  // 1/16 Step
    return 0.0625;                          // 1/64 Fine
}

double TimelineProject::effectiveSnapGrid(double pixelsPerBeat, bool altPressed) const noexcept
{
    if (!snapEnabled)
        return 0.0;
    return computeAdaptiveSnap(pixelsPerBeat, altPressed, snapBeats);
}

double TimelineProject::snapBeat(double beat, double snapGrid) noexcept
{
    if (snapGrid <= 0.0)
        return std::max(0.0, beat);
    return std::max(0.0, std::round(beat / snapGrid) * snapGrid);
}

juce::String TimelineProject::makeGhostKey(const juce::String& nodeId, const juce::String& paramKey)
{
    return nodeId + "::" + paramKey;
}

} // namespace mimo::data
