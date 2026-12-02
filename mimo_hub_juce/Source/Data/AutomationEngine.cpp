#include "AutomationEngine.h"
#include <algorithm>
#include <cmath>

namespace mimo::data
{

namespace
{
constexpr double kDecimationStepBeats = 0.0625; // 1/16 beat

float catmullRom(float p0, float p1, float p2, float p3, float t) noexcept
{
    const float t2 = t * t;
    const float t3 = t2 * t;
    return 0.5f * ((2.0f * p1)
                 + (-p0 + p2) * t
                 + (2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3) * t2
                 + (-p0 + 3.0f * p1 - 3.0f * p2 + p3) * t3);
}
} // namespace

int AutomationManager::findLaneIndex(const juce::String& nodeId, const juce::String& paramKey) const noexcept
{
    for (int i = 0; i < static_cast<int>(lanes.size()); ++i)
    {
        const auto& l = lanes[static_cast<size_t>(i)];
        if (l.nodeId == nodeId && l.paramKey == paramKey)
            return i;
    }
    return -1;
}

void AutomationManager::recordPoint(const juce::String& nodeId,
                                    const juce::String& paramKey,
                                    const juce::String& label,
                                    juce::Colour colour,
                                    double beatPos,
                                    float normVal)
{
    if (nodeId.isEmpty() || paramKey.isEmpty())
        return;

    const double b = std::max(0.0, beatPos);
    const float v = juce::jlimit(0.0f, 1.0f, normVal);

    int idx = findLaneIndex(nodeId, paramKey);
    if (idx < 0)
    {
        AutomationLane lane;
        lane.nodeId = nodeId;
        lane.paramKey = paramKey;
        lane.label = label.isNotEmpty() ? label : (nodeId + " : " + paramKey);
        lane.colour = colour;
        lanes.push_back(std::move(lane));
        idx = static_cast<int>(lanes.size()) - 1;
        if (selectedLaneIdx < 0)
            selectedLaneIdx = idx;
    }

    auto& pts = lanes[static_cast<size_t>(idx)].points;
    for (auto& p : pts)
    {
        if (std::abs(p.beatPos - b) < kDecimationStepBeats * 0.85)
        {
            p.beatPos = b;
            p.value = v;
            return;
        }
    }

    pts.push_back({ b, v });
    std::sort(pts.begin(), pts.end(),
              [](const AutomationPoint& a, const AutomationPoint& bPt) { return a.beatPos < bPt.beatPos; });
}

float AutomationManager::evaluateLane(const AutomationLane& lane, double beatPos) const noexcept
{
    const auto& pts = lane.points;
    if (pts.empty())
        return 0.5f;
    if (pts.size() == 1 || beatPos <= pts.front().beatPos)
        return pts.front().value;
    if (beatPos >= pts.back().beatPos)
        return pts.back().value;

    auto it = std::upper_bound(pts.begin(), pts.end(), beatPos,
                               [](double val, const AutomationPoint& p) { return val < p.beatPos; });
    const size_t i2 = static_cast<size_t>(std::distance(pts.begin(), it));
    const size_t i1 = (i2 > 0) ? (i2 - 1) : 0;
    const size_t i0 = (i1 > 0) ? (i1 - 1) : i1;
    const size_t i3 = std::min(pts.size() - 1, i2 + 1);

    const double span = pts[i2].beatPos - pts[i1].beatPos;
    if (span <= 1e-6)
        return pts[i1].value;

    const float t = juce::jlimit(0.0f, 1.0f, static_cast<float>((beatPos - pts[i1].beatPos) / span));
    return juce::jlimit(0.0f, 1.0f, catmullRom(pts[i0].value, pts[i1].value, pts[i2].value, pts[i3].value, t));
}

void AutomationManager::paintFreehand(int laneIdx, double beatPos, float normVal)
{
    if (laneIdx < 0 || laneIdx >= static_cast<int>(lanes.size()))
        return;
    const auto& l = lanes[static_cast<size_t>(laneIdx)];
    recordPoint(l.nodeId, l.paramKey, l.label, l.colour, beatPos, normVal);
}

void AutomationManager::toggleBypass(int laneIdx)
{
    if (laneIdx < 0 || laneIdx >= static_cast<int>(lanes.size()))
        return;
    lanes[static_cast<size_t>(laneIdx)].bypassed = !lanes[static_cast<size_t>(laneIdx)].bypassed;
}

void AutomationManager::clearLane(int laneIdx)
{
    if (laneIdx < 0 || laneIdx >= static_cast<int>(lanes.size()))
        return;
    lanes[static_cast<size_t>(laneIdx)].points.clear();
}

void AutomationManager::removeLane(int laneIdx)
{
    if (laneIdx < 0 || laneIdx >= static_cast<int>(lanes.size()))
        return;
    lanes.erase(lanes.begin() + laneIdx);
    if (lanes.empty())
        selectedLaneIdx = -1;
    else
        selectedLaneIdx = juce::jlimit(0, static_cast<int>(lanes.size()) - 1, selectedLaneIdx);
}

double AutomationManager::getMaxBeatLength() const noexcept
{
    double maxB = 16.0;
    for (const auto& l : lanes)
        if (!l.points.empty())
            maxB = std::max(maxB, l.points.back().beatPos);
    return maxB;
}

juce::var AutomationManager::toVar() const
{
    auto* root = new juce::DynamicObject();
    root->setProperty("autoRecordEnabled", autoRecordEnabled);

    juce::Array<juce::var> laneArr;
    for (const auto& l : lanes)
    {
        auto* lo = new juce::DynamicObject();
        lo->setProperty("nodeId", l.nodeId);
        lo->setProperty("paramKey", l.paramKey);
        lo->setProperty("label", l.label);
        lo->setProperty("colour", l.colour.toDisplayString(true));
        lo->setProperty("bypassed", l.bypassed);

        juce::Array<juce::var> ptsArr;
        for (const auto& p : l.points)
        {
            auto* po = new juce::DynamicObject();
            po->setProperty("b", p.beatPos);
            po->setProperty("v", p.value);
            ptsArr.add(juce::var(po));
        }
        lo->setProperty("points", ptsArr);
        laneArr.add(juce::var(lo));
    }
    root->setProperty("lanes", laneArr);
    return juce::var(root);
}

void AutomationManager::fromVar(const juce::var& v)
{
    lanes.clear();
    selectedLaneIdx = -1;
    auto* root = v.getDynamicObject();
    if (root == nullptr)
        return;

    autoRecordEnabled = static_cast<bool>(root->getProperty("autoRecordEnabled"));
    if (auto* laneArr = root->getProperty("lanes").getArray())
    {
        for (const auto& lv : *laneArr)
        {
            auto* lo = lv.getDynamicObject();
            if (lo == nullptr) continue;

            AutomationLane l;
            l.nodeId = lo->getProperty("nodeId").toString();
            l.paramKey = lo->getProperty("paramKey").toString();
            l.label = lo->getProperty("label").toString();
            const juce::String colStr = lo->getProperty("colour").toString().trim();
            if (colStr.isNotEmpty())
                l.colour = juce::Colour::fromString(colStr.length() == 6 ? ("ff" + colStr) : colStr);
            l.bypassed = static_cast<bool>(lo->getProperty("bypassed"));

            if (auto* ptsArr = lo->getProperty("points").getArray())
            {
                for (const auto& pv : *ptsArr)
                {
                    if (auto* po = pv.getDynamicObject())
                    {
                        l.points.push_back({
                            std::max(0.0, static_cast<double>(po->getProperty("b"))),
                            juce::jlimit(0.0f, 1.0f, static_cast<float>(po->getProperty("v")))
                        });
                    }
                }
            }
            std::sort(l.points.begin(), l.points.end(),
                      [](const AutomationPoint& a, const AutomationPoint& b) { return a.beatPos < b.beatPos; });
            lanes.push_back(std::move(l));
        }
    }
    if (!lanes.empty())
        selectedLaneIdx = 0;
}

} // namespace mimo::data
