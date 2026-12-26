#include "CanvasLayoutSolver.h"
#include "MainComponent.h"
#include "TrackCardGroupUi.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <unordered_map>

namespace mimo
{

namespace
{

constexpr float kNodeGap = 34.0f;

juce::Rectangle<float> nodeWorldBounds(const CanvasNode& n) noexcept
{
    const juce::Point<float> p = n.isAnimatingPos ? n.targetPos : n.pos;
    return { p.x, p.y, n.size.x, n.size.y };
}

bool collidesWithAnyNode(const MainComponent& comp,
                         const std::vector<CanvasNode>& nodes,
                         juce::Rectangle<float> candidate,
                         const juce::String& ignoreId = {}) noexcept
{
    const auto padded = candidate.expanded(kNodeGap * 0.5f);
    for (const auto& n : nodes)
    {
        if (ignoreId.isNotEmpty() && n.id == ignoreId)
            continue;
        if (TrackCardGroupUi::isNodeHiddenByCollapsedGroup(comp, n.id))
            continue;
        if (padded.expanded(kNodeGap * 0.5f).intersects(nodeWorldBounds(n)))
            return true;
    }
    return false;
}

float scoreCandidateSlot(SemanticZone zone,
                         juce::Point<float> anchor,
                         juce::Rectangle<float> rpiBounds,
                         juce::Rectangle<float> safeScreen,
                         juce::Rectangle<float> sr,
                         juce::Rectangle<float> candWorld) noexcept
{
    float score = candWorld.getPosition().getDistanceFrom(anchor);

    const float srArea = juce::jmax(1.0f, sr.getWidth() * sr.getHeight());
    const auto visible = sr.getIntersection(safeScreen);
    const float visArea = visible.getWidth() * visible.getHeight();
    const float clippedRatio = juce::jlimit(0.0f, 1.0f, 1.0f - (visArea / srArea));
    score += clippedRatio * 100000.0f;

    if (zone == SemanticZone::LeftInput && candWorld.getCentreX() > rpiBounds.getX())
        score += 1800.0f;
    if (zone == SemanticZone::LowerLeftInstrument && candWorld.getRight() > rpiBounds.getRight() + 90.0f)
        score += 2200.0f;
    if (zone == SemanticZone::LowerRhythm)
    {
        if (candWorld.getY() < rpiBounds.getBottom())
            score += 2200.0f;
        if (candWorld.getRight() > rpiBounds.getRight() + 325.0f)
            score += 3200.0f;
    }
    if (zone == SemanticZone::CableMidEffect && candWorld.getY() > rpiBounds.getBottom() + 20.0f)
        score += 1400.0f;
    if (zone == SemanticZone::UpperModulator && candWorld.getBottom() > rpiBounds.getY() + 10.0f)
        score += 1500.0f;

    return score;
}

} // namespace

juce::Point<float> CanvasLayoutSolver::findFreeWorldSlot(const MainComponent& comp,
                                                         SemanticZone zone,
                                                         juce::Point<float> nodeSize,
                                                         juce::Point<float> preferredPos,
                                                         const juce::String& anchorNodeId)
{
    juce::Rectangle<float> rpiBounds { -175.0f, -135.0f, 350.0f, 218.0f };
    juce::Rectangle<float> relBounds = rpiBounds;
    bool hasCustomAnchor = false;

    for (const auto& n : comp.nodes)
    {
        if (n.id == "rockpi" || n.type == NodeType::RockPiCentral)
        {
            rpiBounds = nodeWorldBounds(n);
            if (!hasCustomAnchor)
                relBounds = rpiBounds;
        }
        if (anchorNodeId.isNotEmpty() && n.id == anchorNodeId)
        {
            relBounds = nodeWorldBounds(n);
            hasCustomAnchor = true;
        }
    }

    juce::Point<float> anchor = preferredPos;
    if (anchor.isOrigin())
    {
        switch (zone)
        {
            case SemanticZone::LeftInput:
                anchor = { rpiBounds.getX() - nodeSize.x - 110.0f, rpiBounds.getY() };
                break;
            case SemanticZone::LowerLeftInstrument:
                // Sempre in Riga 2 sotto MiMO Core se l'anchor e' una card alta (es. Modulo Mani)
                anchor = (hasCustomAnchor && relBounds.getHeight() <= 250.0f && relBounds.getX() >= rpiBounds.getX() - 40.0f)
                    ? juce::Point<float>(relBounds.getX(), relBounds.getBottom() + 56.0f)
                    : juce::Point<float>(rpiBounds.getX() + 10.0f, rpiBounds.getBottom() + 58.0f);
                break;
            case SemanticZone::CableMidEffect:
                anchor = { rpiBounds.getRight() + 38.0f, rpiBounds.getY() + 26.0f };
                break;
            case SemanticZone::LowerRhythm:
                anchor = { rpiBounds.getRight() + 38.0f, rpiBounds.getBottom() + 58.0f };
                break;
            case SemanticZone::UpperModulator:
                anchor = (hasCustomAnchor && relBounds.getY() >= rpiBounds.getY() - 20.0f)
                    ? juce::Point<float>(relBounds.getCentreX() - nodeSize.x * 0.5f, relBounds.getY() - nodeSize.y - 56.0f)
                    : juce::Point<float>(rpiBounds.getCentreX() - nodeSize.x * 0.5f, rpiBounds.getY() - nodeSize.y - 56.0f);
                break;
        }
    }

    static constexpr std::array<juce::Point<float>, 16> kDirs {{
        {  0.0f,  0.0f }, {  0.0f,  1.0f }, { -1.0f,  0.0f }, {  0.0f, -1.0f },
        {  1.0f,  0.0f }, { -1.0f,  1.0f }, {  1.0f,  1.0f }, { -1.0f, -1.0f },
        {  1.0f, -1.0f }, { -0.5f,  1.0f }, {  0.5f,  1.0f }, { -1.0f,  0.5f },
        { -1.0f, -0.5f }, {  0.5f, -1.0f }, { -0.5f, -1.0f }, {  1.0f,  0.5f }
    }};

    const float fw = static_cast<float>(juce::jmax(800, comp.getWidth()));
    const float fh = static_cast<float>(juce::jmax(600, comp.getHeight()));
    const float safeRight = comp.sidebarOpen ? (fw - 318.0f) : (fw - 18.0f);
    const float safeBottom = fh - (comp.qwertyKeyboardEnabled ? 144.0f : 94.0f);
    const juce::Rectangle<float> safeScreen(18.0f, 66.0f, juce::jmax(160.0f, safeRight - 18.0f), juce::jmax(140.0f, safeBottom - 66.0f));
    const float stepX = (nodeSize.x + 38.0f) * 0.52f;
    const float stepY = (nodeSize.y + 36.0f) * 0.52f;

    bool found = false;
    float bestScore = 1e12f;
    juce::Point<float> bestPos = anchor;

    for (int ring = 0; ring <= 8; ++ring)
    {
        for (size_t d = 0; d < kDirs.size(); ++d)
        {
            if (ring == 0 && d > 0)
                break;
            const juce::Point<float> cand(anchor.x + kDirs[d].x * stepX * static_cast<float>(ring),
                                          anchor.y + kDirs[d].y * stepY * static_cast<float>(ring));
            const juce::Rectangle<float> candRect(cand.x, cand.y, nodeSize.x, nodeSize.y);
            if (collidesWithAnyNode(comp, comp.nodes, candRect))
                continue;

            const auto candScreen = comp.worldToScreenRect(candRect);
            const float s = scoreCandidateSlot(zone, anchor, rpiBounds, safeScreen, candScreen, candRect);
            if (!found || s < bestScore)
            {
                bestScore = s;
                bestPos = cand;
                found = true;
            }
        }
        if (found && bestScore < 4000.0f && ring >= 2)
            break;
    }

    if (found)
        return bestPos;

    for (int extra = 1; extra <= 16; ++extra)
    {
        const juce::Point<float> fallback(anchor.x, anchor.y + static_cast<float>(extra) * (nodeSize.y + 42.0f));
        if (!collidesWithAnyNode(comp, comp.nodes, { fallback.x, fallback.y, nodeSize.x, nodeSize.y }))
            return fallback;
    }
    return anchor + juce::Point<float>(0.0f, nodeSize.y + 48.0f);
}

juce::Point<float> CanvasLayoutSolver::computeCableMidpointSlot(const MainComponent& comp,
                                                                const juce::String& cableId,
                                                                juce::Point<float> nodeSize)
{
    for (const auto& c : comp.cables)
    {
        if (c.id != cableId)
            continue;
        const auto p1 = CanvasGeometry::getPinWorldPos(comp.nodes, c.sourceNodeId, c.sourcePinId);
        const auto p2 = CanvasGeometry::getPinWorldPos(comp.nodes, c.targetNodeId, c.targetPinId);
        juce::Point<float> mid = (p1 + p2) * 0.5f - nodeSize * 0.5f;

        if (!collidesWithAnyNode(comp, comp.nodes, { mid.x, mid.y, nodeSize.x, nodeSize.y }))
            return mid;

        for (const auto& n : comp.nodes)
        {
            if (n.id == "rockpi" || n.type == NodeType::RockPiCentral)
            {
                const auto rpi = nodeWorldBounds(n).expanded(14.0f);
                if (rpi.intersects(juce::Rectangle<float>(mid.x, mid.y, nodeSize.x, nodeSize.y)))
                {
                    const juce::Point<float> aboveMid(mid.x, rpi.getY() - nodeSize.y - 34.0f);
                    if (!collidesWithAnyNode(comp, comp.nodes, { aboveMid.x, aboveMid.y, nodeSize.x, nodeSize.y }))
                        return aboveMid;
                    mid = { rpi.getRight() + 24.0f, rpi.getY() + 34.0f };
                }
                break;
            }
        }
        return findFreeWorldSlot(comp, SemanticZone::CableMidEffect, nodeSize, mid);
    }
    return findFreeWorldSlot(comp, SemanticZone::CableMidEffect, nodeSize);
}

void CanvasLayoutSolver::resolveOverlapsSmoothly(MainComponent& comp, const juce::String& anchorNodeId)
{
    if (comp.nodes.size() < 2)
        return;

    auto isRockPi = [](const CanvasNode& n) noexcept
    {
        return n.id == "rockpi" || n.type == NodeType::RockPiCentral;
    };
    auto isPinned = [&](const CanvasNode& n) noexcept
    {
        return isRockPi(n) || n.id == anchorNodeId;
    };

    float rockPiRight = 175.0f;
    for (auto& n : comp.nodes)
    {
        if (!n.isAnimatingPos)
            n.targetPos = n.pos;
        if (isRockPi(n))
            rockPiRight = n.targetPos.x + n.size.x;
    }

    for (int pass = 0; pass < 12; ++pass)
    {
        bool anyMoved = false;
        for (size_t i = 0; i < comp.nodes.size(); ++i)
        {
            for (size_t j = i + 1; j < comp.nodes.size(); ++j)
            {
                auto& a = comp.nodes[i];
                auto& b = comp.nodes[j];
                if (TrackCardGroupUi::isNodeHiddenByCollapsedGroup(comp, a.id) ||
                    TrackCardGroupUi::isNodeHiddenByCollapsedGroup(comp, b.id))
                    continue;

                const auto ra = juce::Rectangle<float>(a.targetPos.x, a.targetPos.y, a.size.x, a.size.y).expanded(kNodeGap * 0.5f);
                const auto rb = juce::Rectangle<float>(b.targetPos.x, b.targetPos.y, b.size.x, b.size.y).expanded(kNodeGap * 0.5f);
                if (!ra.intersects(rb))
                    continue;

                const float ix = std::min(ra.getRight(), rb.getRight()) - std::max(ra.getX(), rb.getX());
                const float iy = std::min(ra.getBottom(), rb.getBottom()) - std::max(ra.getY(), rb.getY());
                if (ix <= 1.0f || iy <= 1.0f)
                    continue;

                juce::Point<float> push;
                if (ix < iy)
                    push = { ((rb.getCentreX() >= ra.getCentreX()) ? 1.0f : -1.0f) * (ix + 8.0f), 0.0f };
                else
                    push = { 0.0f, ((rb.getCentreY() >= ra.getCentreY()) ? 1.0f : -1.0f) * (iy + 8.0f) };

                const bool rockA = isRockPi(a);
                const bool rockB = isRockPi(b);
                const bool pinA = isPinned(a);
                const bool pinB = isPinned(b);

                if (rockA && !rockB)
                {
                    b.targetPos += push;
                    b.isAnimatingPos = true;
                    anyMoved = true;
                }
                else if (rockB && !rockA)
                {
                    a.targetPos -= push;
                    a.isAnimatingPos = true;
                    anyMoved = true;
                }
                else if (a.type == NodeType::SongMixer && b.type != NodeType::SongMixer)
                {
                    if (push.x < 0.0f) b.targetPos += push;
                    else if (push.x > 0.0f) a.targetPos.x += push.x;
                    else b.targetPos += push;
                    a.isAnimatingPos = true;
                    b.isAnimatingPos = true;
                    anyMoved = true;
                }
                else if (b.type == NodeType::SongMixer && a.type != NodeType::SongMixer)
                {
                    if (push.x > 0.0f) a.targetPos -= push;
                    else if (push.x < 0.0f) b.targetPos.x -= push.x;
                    else a.targetPos -= push;
                    a.isAnimatingPos = true;
                    b.isAnimatingPos = true;
                    anyMoved = true;
                }
                else if (pinA && !pinB)
                {
                    b.targetPos += push;
                    b.isAnimatingPos = true;
                    anyMoved = true;
                }
                else if (pinB && !pinA)
                {
                    a.targetPos -= push;
                    a.isAnimatingPos = true;
                    anyMoved = true;
                }
                else if (!pinA && !pinB)
                {
                    a.targetPos -= push * 0.5f;
                    b.targetPos += push * 0.5f;
                    a.isAnimatingPos = true;
                    b.isAnimatingPos = true;
                    anyMoved = true;
                }
            }
        }
        for (auto& n : comp.nodes)
        {
            if (n.type == NodeType::SongMixer && n.targetPos.x < rockPiRight + 72.0f)
            {
                n.targetPos.x = rockPiRight + 72.0f;
                n.isAnimatingPos = true;
                anyMoved = true;
            }
        }
        if (!anyMoved)
            break;
    }

    for (auto& grp : comp.groups)
        if (!grp.isCollapsed)
            TrackCardGroupUi::fitGroupToMembers(comp, grp);
}

void CanvasLayoutSolver::checkDynamicNodeResizes(MainComponent& comp)
{
    if (comp.dragMode != MainComponent::DragMode::None || comp.nodes.empty())
        return;

    static std::unordered_map<juce::String, juce::Point<float>> sLastSizes;
    juce::String changedId;
    for (const auto& n : comp.nodes)
    {
        auto it = sLastSizes.find(n.id);
        if (it == sLastSizes.end())
        {
            sLastSizes.emplace(n.id, n.size);
        }
        else if (std::abs(it->second.x - n.size.x) > 2.0f || std::abs(it->second.y - n.size.y) > 2.0f)
        {
            it->second = n.size;
            if (changedId.isEmpty() || n.id == "rockpi" || n.type == NodeType::SongMixer)
                changedId = n.id;
        }
    }

    if (sLastSizes.size() > comp.nodes.size() + 16)
    {
        for (auto it = sLastSizes.begin(); it != sLastSizes.end();)
        {
            const bool alive = std::any_of(comp.nodes.begin(), comp.nodes.end(),
                                           [&](const CanvasNode& n) { return n.id == it->first; });
            it = alive ? std::next(it) : sLastSizes.erase(it);
        }
    }

    if (changedId.isNotEmpty())
        resolveOverlapsSmoothly(comp, changedId);
}

juce::Rectangle<float> CanvasLayoutSolver::findFreeScreenRectForCard(const MainComponent& comp,
                                                                     juce::Point<float> cardSize,
                                                                     juce::Rectangle<float> avoidRect,
                                                                     juce::Rectangle<float> dragCorridorRect)
{
    const float fw = static_cast<float>(juce::jmax(800, comp.getWidth()));
    const float fh = static_cast<float>(juce::jmax(600, comp.getHeight()));
    const float rightLimit = comp.sidebarOpen ? (fw - 322.0f) : (fw - 18.0f);
    const float leftLimit = 18.0f;
    const float topSafe = 66.0f;
    const float botSafe = fh - (comp.qwertyKeyboardEnabled ? 144.0f : 94.0f);

    const float cw = juce::jmin(cardSize.x, juce::jmax(220.0f, rightLimit - leftLimit));
    const float ch = cardSize.y;

    const float maxX = juce::jmax(leftLimit, rightLimit - cw);
    const float midX = juce::jlimit(leftLimit, maxX, leftLimit + (maxX - leftLimit) * 0.42f);
    const float minY = topSafe;
    const float maxY = juce::jmax(topSafe, botSafe - ch);
    const float midY = juce::jlimit(minY, maxY, (minY + maxY) * 0.5f);

    const std::array<juce::Rectangle<float>, 8> candidates {{
        { leftLimit, minY, cw, ch },
        { leftLimit, maxY, cw, ch },
        { maxX, minY, cw, ch },
        { maxX, maxY, cw, ch },
        { leftLimit, midY, cw, ch },
        { maxX, midY, cw, ch },
        { midX, minY, cw, ch },
        { midX, maxY, cw, ch }
    }};

    float bestPenalty = 1e12f;
    juce::Rectangle<float> best = candidates[0];

    for (const auto& c : candidates)
    {
        float penalty = 0.0f;
        if (!avoidRect.isEmpty())
        {
            const auto inter = c.getIntersection(avoidRect.expanded(14.0f));
            penalty += inter.getWidth() * inter.getHeight() * 5.0f;
        }
        if (!dragCorridorRect.isEmpty())
        {
            const auto inter = c.getIntersection(dragCorridorRect.expanded(10.0f));
            penalty += inter.getWidth() * inter.getHeight() * 3.0f;
        }
        for (const auto& n : comp.nodes)
        {
            if (TrackCardGroupUi::isNodeHiddenByCollapsedGroup(comp, n.id))
                continue;
            const auto sr = comp.worldToScreenRect({ n.pos.x, n.pos.y, n.size.x, n.size.y });
            const auto inter = c.getIntersection(sr.expanded(8.0f));
            penalty += inter.getWidth() * inter.getHeight() * 1.2f;
        }
        if (comp.sidebarOpen && c.getX() > leftLimit + 10.0f)
            penalty += 2200.0f;

        if (penalty < bestPenalty)
        {
            bestPenalty = penalty;
            best = c;
        }
    }
    return best;
}

} // namespace mimo
