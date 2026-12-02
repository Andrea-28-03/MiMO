#include "TrackCardGroupUi.h"
#include "CanvasContextMenu.h"
#include "MainComponent.h"
#include "MiMOLookAndFeel.h"
#include <algorithm>
#include <cmath>

namespace mimo
{

namespace
{
struct TrackCardDragState
{
    juce::String groupId;
    int controlKind = 0; // 1 = volume fader, 2 = macro knob
    int macroIdx = -1;
    float startMouseY = 0.0f;
    float startNorm = 0.5f;
};

TrackCardDragState& getCardDrag()
{
    static TrackCardDragState s;
    return s;
}

struct MacroRef
{
    juce::String nodeId;
    juce::String paramKey;
    juce::String label;
    float normVal = 0.5f;
};

std::vector<MacroRef> collectGroupMacros(const std::vector<CanvasNode>& nodes, const CanvasGroup& grp)
{
    std::vector<MacroRef> out;
    for (const auto& nid : grp.nodeIds)
    {
        for (const auto& n : nodes)
        {
            if (n.id != nid) continue;
            for (const auto& dp : n.directParams)
            {
                if (!dp.isExposed) continue;
                out.push_back({ n.id, dp.key, dp.label, dp.getNormalized() });
                if (out.size() >= 4)
                    return out;
            }
        }
    }
    return out;
}
} // namespace

void TrackCardGroupUi::startMoveGroup(MainComponent& comp, CanvasGroup& grp, const juce::Point<float>& worldPt)
{
    comp.selectedGroupId = grp.id;
    comp.clearNodeSelection();
    comp.dragMode = MainComponent::DragMode::MoveGroup;
    comp.draggedGroupId = grp.id;
    comp.dragStartMouse = worldPt;
    comp.dragStartGroupBounds = grp.bounds;
    comp.dragStartNodeOffsets.clear();
    for (const auto& nid : grp.nodeIds)
    {
        for (const auto& n : comp.nodes)
        {
            if (n.id == nid)
            {
                comp.dragStartNodeOffsets[nid] = n.pos;
                break;
            }
        }
    }
    comp.repaint();
}

bool TrackCardGroupUi::isNodeInGroup(const CanvasGroup& grp, const juce::String& nodeId) noexcept
{
    for (const auto& id : grp.nodeIds)
        if (id == nodeId) return true;
    for (const auto& id : grp.memberNodeIds)
        if (id == nodeId) return true;
    return false;
}

bool TrackCardGroupUi::isNodeHiddenByCollapsedGroup(const MainComponent& comp, const juce::String& nodeId) noexcept
{
    return findCollapsedGroupForNode(comp, nodeId) != nullptr;
}

const CanvasGroup* TrackCardGroupUi::findCollapsedGroupForNode(const MainComponent& comp, const juce::String& nodeId) noexcept
{
    for (const auto& grp : comp.groups)
        if (grp.isCollapsed && isNodeInGroup(grp, nodeId))
            return &grp;
    return nullptr;
}

CanvasGroup* TrackCardGroupUi::findGroupForNode(MainComponent& comp, const juce::String& nodeId) noexcept
{
    for (auto it = comp.groups.rbegin(); it != comp.groups.rend(); ++it)
        if (isNodeInGroup(*it, nodeId))
            return &(*it);
    return nullptr;
}

void TrackCardGroupUi::addNodeToGroup(CanvasGroup& grp, const juce::String& nodeId)
{
    if (nodeId.isEmpty()) return;
    if (std::find(grp.nodeIds.begin(), grp.nodeIds.end(), nodeId) == grp.nodeIds.end())
        grp.nodeIds.push_back(nodeId);
    if (std::find(grp.memberNodeIds.begin(), grp.memberNodeIds.end(), nodeId) == grp.memberNodeIds.end())
        grp.memberNodeIds.push_back(nodeId);
}

void TrackCardGroupUi::removeNodeFromAllGroups(MainComponent& comp, const juce::String& nodeId)
{
    if (nodeId.isEmpty()) return;
    for (auto& g : comp.groups)
    {
        g.nodeIds.erase(std::remove(g.nodeIds.begin(), g.nodeIds.end(), nodeId), g.nodeIds.end());
        g.memberNodeIds.erase(std::remove(g.memberNodeIds.begin(), g.memberNodeIds.end(), nodeId), g.memberNodeIds.end());
    }
}

void TrackCardGroupUi::fitGroupToMembers(MainComponent& comp, CanvasGroup& grp,
                                         float padX, float padTop, float padBottom)
{
    float minX = 1e9f, minY = 1e9f, maxX = -1e9f, maxY = -1e9f;
    bool foundAny = false;
    for (const auto& nid : grp.nodeIds)
    {
        for (const auto& n : comp.nodes)
        {
            if (n.id == nid)
            {
                minX = std::min(minX, n.pos.x);
                minY = std::min(minY, n.pos.y);
                maxX = std::max(maxX, n.pos.x + n.size.x);
                maxY = std::max(maxY, n.pos.y + n.size.y);
                foundAny = true;
                break;
            }
        }
    }
    if (!foundAny) return;
    const float w = std::max(180.0f, (maxX - minX) + padX * 2.0f);
    const float h = std::max(110.0f, (maxY - minY) + padTop + padBottom);
    grp.bounds = { minX - padX, minY - padTop, w, h };
    if (!grp.isCollapsed)
        grp.expandedBounds = grp.bounds;
}

juce::Rectangle<float> TrackCardGroupUi::getCollapsedCardBounds(const CanvasGroup& grp) noexcept
{
    return { grp.bounds.getX(), grp.bounds.getY(), 252.0f, 138.0f };
}

juce::Rectangle<float> TrackCardGroupUi::getHeaderPillBounds(const CanvasGroup& grp) noexcept
{
    const float pillW = std::max(146.0f, static_cast<float>(grp.name.length()) * 8.2f + 68.0f);
    return { grp.bounds.getX() + 14.0f, grp.bounds.getY() - 12.0f, pillW, 24.0f };
}

juce::Rectangle<float> TrackCardGroupUi::getCollapseToggleBounds(const CanvasGroup& grp) noexcept
{
    const auto pill = getHeaderPillBounds(grp);
    return { pill.getX() + 4.0f, pill.getY() + 3.0f, 18.0f, 18.0f };
}

juce::Rectangle<float> TrackCardGroupUi::getGroupCloseBounds(const CanvasGroup& grp) noexcept
{
    const auto pill = getHeaderPillBounds(grp);
    return { pill.getRight() - 19.0f, pill.getY() + 3.0f, 16.0f, 18.0f };
}

int TrackCardGroupUi::hitTestResizeEdges(const CanvasGroup& grp, juce::Point<float> worldPt, float tol) noexcept
{
    if (grp.isCollapsed || grp.bounds.isEmpty())
        return EdgeNone;

    const auto pill = getHeaderPillBounds(grp);
    if (pill.expanded(2.0f).contains(worldPt))
        return EdgeNone;

    const auto b = grp.bounds;
    if (!b.expanded(tol).contains(worldPt))
        return EdgeNone;

    int mask = EdgeNone;
    if (std::abs(worldPt.x - b.getX()) <= tol)      mask |= EdgeLeft;
    if (std::abs(worldPt.x - b.getRight()) <= tol)  mask |= EdgeRight;
    if (std::abs(worldPt.y - b.getY()) <= tol)      mask |= EdgeTop;
    if (std::abs(worldPt.y - b.getBottom()) <= tol) mask |= EdgeBottom;
    return mask;
}

juce::MouseCursor TrackCardGroupUi::cursorForEdgeMask(int mask) noexcept
{
    if ((mask == (EdgeLeft | EdgeTop)) || (mask == (EdgeRight | EdgeBottom)))
        return juce::MouseCursor::TopLeftCornerResizeCursor;
    if ((mask == (EdgeRight | EdgeTop)) || (mask == (EdgeLeft | EdgeBottom)))
        return juce::MouseCursor::TopRightCornerResizeCursor;
    if ((mask & (EdgeLeft | EdgeRight)) != 0)
        return juce::MouseCursor::LeftRightResizeCursor;
    if ((mask & (EdgeTop | EdgeBottom)) != 0)
        return juce::MouseCursor::UpDownResizeCursor;
    return juce::MouseCursor::NormalCursor;
}

void TrackCardGroupUi::ungroup(MainComponent& comp, const juce::String& groupId)
{
    for (auto& g : comp.groups)
    {
        if (g.id == groupId && g.isCollapsed)
        {
            if (!g.expandedBounds.isEmpty())
                g.bounds = g.expandedBounds;
            g.isCollapsed = false;
        }
    }
    const size_t before = comp.groups.size();
    comp.groups.erase(std::remove_if(comp.groups.begin(), comp.groups.end(),
        [&](const CanvasGroup& g) { return g.id == groupId; }), comp.groups.end());
    if (comp.selectedGroupId == groupId) comp.selectedGroupId.clear();
    if (comp.hoveredGroupId == groupId)  { comp.hoveredGroupId.clear(); comp.hoveredGroupEdgeMask = 0; }
    if (comp.groups.size() != before)
        comp.pushUndoSnapshot();
    comp.repaint();
}

void TrackCardGroupUi::selectGroupMembers(MainComponent& comp, const juce::String& groupId)
{
    for (auto& g : comp.groups)
    {
        if (g.id != groupId) continue;
        if (g.isCollapsed)
            toggleGroupCollapse(comp, g);
        comp.clearNodeSelection();
        for (const auto& nid : g.nodeIds)
            comp.toggleNodeSelection(nid);
        comp.selectedGroupId = g.id;
        comp.repaint();
        return;
    }
}

void TrackCardGroupUi::duplicateGroupWithNodes(MainComponent& comp, const juce::String& groupId)
{
    CanvasGroup srcGrp;
    bool found = false;
    for (const auto& g : comp.groups)
        if (g.id == groupId) { srcGrp = g; found = true; break; }
    if (!found) return;

    comp.pushUndoSnapshot();
    const juce::Point<float> shift { 48.0f, 48.0f };
    std::unordered_map<juce::String, juce::String> idMap;
    std::vector<juce::String> newIds;

    for (const auto& nid : srcGrp.nodeIds)
    {
        for (const auto& n : comp.nodes)
        {
            if (n.id != nid || n.type == NodeType::RockPiCentral || n.type == NodeType::MasterOut)
                continue;
            CanvasNode copy = n;
            copy.id = n.id + "-copy-" + juce::String(comp.fxCounter++);
            copy.pos += shift;
            copy.targetPos = copy.pos;
            idMap[n.id] = copy.id;
            newIds.push_back(copy.id);
            comp.nodes.push_back(std::move(copy));
            break;
        }
    }

    // Duplica cavi interni tra i membri duplicati
    std::vector<CanvasCable> extraCables;
    for (const auto& c : comp.cables)
    {
        auto itS = idMap.find(c.sourceNodeId);
        auto itT = idMap.find(c.targetNodeId);
        if (itS != idMap.end() && itT != idMap.end())
        {
            CanvasCable nc = c;
            nc.id = "cab-" + juce::String(juce::Time::getMillisecondCounter()) + "-" + juce::String(rand() % 10000);
            nc.sourceNodeId = itS->second;
            nc.targetNodeId = itT->second;
            extraCables.push_back(std::move(nc));
        }
    }
    for (auto& ec : extraCables)
        comp.cables.push_back(std::move(ec));

    CanvasGroup newGrp = srcGrp;
    newGrp.id = "grp-" + juce::String(juce::Time::getMillisecondCounter()) + "-" + juce::String(rand() % 1000);
    newGrp.name = srcGrp.name + " (Copia)";
    newGrp.bounds.translate(shift.x, shift.y);
    if (!newGrp.expandedBounds.isEmpty())
        newGrp.expandedBounds.translate(shift.x, shift.y);
    newGrp.nodeIds = newIds;
    newGrp.memberNodeIds = newIds;

    comp.groups.push_back(newGrp);
    comp.selectedGroupId = newGrp.id;
    comp.clearNodeSelection();
    for (const auto& nid : newIds)
        comp.toggleNodeSelection(nid);

    comp.syncAudioRoutes();
    comp.repaint();
}

void TrackCardGroupUi::deleteGroupWithNodes(MainComponent& comp, const juce::String& groupId)
{
    std::vector<juce::String> toDelete;
    for (const auto& g : comp.groups)
        if (g.id == groupId) { toDelete = g.nodeIds; break; }

    comp.pushUndoSnapshot();
    for (const auto& nid : toDelete)
        comp.deleteNode(nid);
    comp.groups.erase(std::remove_if(comp.groups.begin(), comp.groups.end(),
        [&](const CanvasGroup& g) { return g.id == groupId; }), comp.groups.end());
    if (comp.selectedGroupId == groupId) comp.selectedGroupId.clear();
    comp.syncAudioRoutes();
    comp.repaint();
}

void TrackCardGroupUi::commitGroupRenameIfActive(MainComponent& comp, juce::Point<float> clickWorldPt)
{
    if (!comp.isEditingGroup())
        return;

    for (auto& grp : comp.groups)
    {
        if (grp.id == comp.editingGroupId)
        {
            if (getHeaderPillBounds(grp).contains(clickWorldPt))
                return;
            const juce::String trimmed = comp.editingGroupText.trim();
            if (trimmed.isNotEmpty() && trimmed != grp.name)
            {
                grp.name = trimmed;
                comp.pushUndoSnapshot();
            }
            break;
        }
    }
    comp.editingGroupId.clear();
    comp.editingGroupText.clear();
    comp.repaint();
}

void TrackCardGroupUi::syncGroupsOnMemberMove(MainComponent& comp, const std::vector<juce::String>& movedNodeIds,
                                              juce::Point<float> delta, bool altDetach)
{
    if (movedNodeIds.empty())
        return;

    if (altDetach)
    {
        bool detachedAny = false;
        for (auto& g : comp.groups)
        {
            if (g.isCollapsed) continue;
            bool touched = false;
            for (const auto& nid : movedNodeIds)
            {
                if (isNodeInGroup(g, nid))
                {
                    g.nodeIds.erase(std::remove(g.nodeIds.begin(), g.nodeIds.end(), nid), g.nodeIds.end());
                    g.memberNodeIds.erase(std::remove(g.memberNodeIds.begin(), g.memberNodeIds.end(), nid), g.memberNodeIds.end());
                    touched = true;
                    detachedAny = true;
                }
            }
            if (touched)
                fitGroupToMembers(comp, g);
        }
        if (detachedAny)
            comp.dragStartGroupBoundsMap.clear();
    }
    else
    {
        for (auto& grp : comp.groups)
        {
            if (grp.isCollapsed) continue;

            int memberCount = 0;
            int movedMemberCount = 0;
            for (const auto& nid : grp.nodeIds)
            {
                const bool exists = std::any_of(comp.nodes.begin(), comp.nodes.end(), [&](const CanvasNode& n) { return n.id == nid; });
                if (!exists) continue;
                ++memberCount;
                if (std::find(movedNodeIds.begin(), movedNodeIds.end(), nid) != movedNodeIds.end())
                    ++movedMemberCount;
            }

            if (movedMemberCount == 0)
                continue;

            auto itOrig = comp.dragStartGroupBoundsMap.find(grp.id);
            if (movedMemberCount == memberCount && itOrig != comp.dragStartGroupBoundsMap.end())
            {
                // Tutti i membri (o l'unico membro) si spostano -> il gruppo trasla 1:1 insieme a loro
                grp.bounds = itOrig->second.translated(delta.x, delta.y);
                grp.expandedBounds = grp.bounds;
            }
            else
            {
                // Solo parte dei membri si sposta -> auto-espande/adatta il contenitore per non lasciarli uscire
                float minX = 1e9f, minY = 1e9f, maxX = -1e9f, maxY = -1e9f;
                for (const auto& nid : grp.nodeIds)
                {
                    for (const auto& n : comp.nodes)
                    {
                        if (n.id == nid)
                        {
                            minX = std::min(minX, n.pos.x);
                            minY = std::min(minY, n.pos.y);
                            maxX = std::max(maxX, n.pos.x + n.size.x);
                            maxY = std::max(maxY, n.pos.y + n.size.y);
                            break;
                        }
                    }
                }
                if (minX < maxX)
                {
                    const juce::Rectangle<float> req(minX - 24.0f, minY - 36.0f, (maxX - minX) + 48.0f, (maxY - minY) + 60.0f);
                    const juce::Rectangle<float> base = (itOrig != comp.dragStartGroupBoundsMap.end()) ? itOrig->second : grp.bounds;
                    grp.bounds = base.getUnion(req);
                    grp.expandedBounds = grp.bounds;
                }
            }
        }
    }

    // Rilevamento drop-target per nodi esterni trascinati dentro un gruppo espanso
    comp.dropTargetGroupId.clear();
    for (const auto& nid : movedNodeIds)
    {
        if (findGroupForNode(comp, nid) != nullptr)
            continue;
        for (const auto& n : comp.nodes)
        {
            if (n.id != nid || n.type == NodeType::RockPiCentral || n.type == NodeType::MasterOut)
                continue;
            const auto center = n.pos + n.size * 0.5f;
            for (auto git = comp.groups.rbegin(); git != comp.groups.rend(); ++git)
            {
                if (!git->isCollapsed && git->bounds.contains(center))
                {
                    comp.dropTargetGroupId = git->id;
                    return;
                }
            }
        }
    }
}

void TrackCardGroupUi::finalizeNodeDropIntoGroup(MainComponent& comp, const std::vector<juce::String>& droppedNodeIds)
{
    if (comp.dropTargetGroupId.isEmpty() || droppedNodeIds.empty())
    {
        comp.dropTargetGroupId.clear();
        return;
    }

    for (auto& g : comp.groups)
    {
        if (g.id == comp.dropTargetGroupId && !g.isCollapsed)
        {
            for (const auto& nid : droppedNodeIds)
            {
                if (findGroupForNode(comp, nid) == nullptr)
                    addNodeToGroup(g, nid);
            }
            fitGroupToMembers(comp, g);
            break;
        }
    }
    comp.dropTargetGroupId.clear();
}

void TrackCardGroupUi::paintExpandedGroup(juce::Graphics& g, MainComponent& comp, const CanvasGroup& grp)
{
    const auto b = grp.bounds;
    if (b.isEmpty()) return;

    const bool isSelected = (comp.selectedGroupId == grp.id);
    const bool isHovered = (comp.hoveredGroupId == grp.id);
    const bool isDropTarget = (comp.dropTargetGroupId == grp.id);

    g.setColour(grp.crayonColour.withAlpha(isDropTarget ? 0.26f : (isSelected ? 0.20f : 0.14f)));
    g.fillRoundedRectangle(b, 14.0f);

    if (isDropTarget || isSelected)
    {
        g.setColour(isDropTarget ? MiMOLookAndFeel::crayonSage : grp.crayonColour.withAlpha(0.95f));
        g.drawRoundedRectangle(b, 14.0f, isDropTarget ? 2.6f : 2.1f);
    }
    else
    {
        g.setColour(grp.crayonColour.withAlpha(isHovered ? 0.85f : 0.60f));
        juce::Path borderPath;
        borderPath.addRoundedRectangle(b, 14.0f);
        juce::PathStrokeType stroke(1.8f);
        float dashes[] = { 8.0f, 6.0f };
        stroke.createDashedStroke(borderPath, borderPath, dashes, 2);
        g.strokePath(borderPath, stroke);
    }

    const auto headerPill = getHeaderPillBounds(grp);
    g.setColour(MiMOLookAndFeel::paperCard);
    g.fillRoundedRectangle(headerPill, 6.0f);
    g.setColour(isSelected ? MiMOLookAndFeel::focusRing : grp.crayonColour);
    g.drawRoundedRectangle(headerPill, 6.0f, isSelected ? 1.8f : 1.4f);

    // Pulsante collassa [v]
    const auto colBtn = getCollapseToggleBounds(grp);
    g.setColour(grp.crayonColour.withAlpha(0.28f));
    g.fillRoundedRectangle(colBtn, 4.0f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(10.0f, juce::Font::bold));
    g.drawText("v", colBtn.toNearestInt(), juce::Justification::centred);

    // Nome Gruppo
    g.setFont(juce::Font(11.0f, juce::Font::bold));
    g.setColour(MiMOLookAndFeel::fountainInk);
    const bool isEditing = (comp.isEditingGroup() && comp.editingGroupId == grp.id);
    const juce::String txt = isEditing
        ? (comp.editingGroupText + (((juce::Time::getMillisecondCounter() / 450) % 2 == 0) ? "|" : ""))
        : grp.name;
    g.drawText(txt, static_cast<int>(colBtn.getRight() + 5.0f), static_cast<int>(headerPill.getY()),
               static_cast<int>(headerPill.getWidth() - 48.0f), static_cast<int>(headerPill.getHeight()),
               juce::Justification::centredLeft, true);

    // Tasto Sciogli Gruppo [x]
    const auto closeBtn = getGroupCloseBounds(grp);
    g.setColour(MiMOLookAndFeel::crayonCherry);
    g.setFont(juce::Font(10.0f, juce::Font::bold));
    g.drawText("x", closeBtn.toNearestInt(), juce::Justification::centred);

    // Badge Drop-Target
    if (isDropTarget)
    {
        const juce::Rectangle<float> dropPill(b.getRight() - 142.0f, b.getY() - 11.0f, 128.0f, 22.0f);
        g.setColour(MiMOLookAndFeel::crayonSage);
        g.fillRoundedRectangle(dropPill, 6.0f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(9.5f, juce::Font::bold));
        g.drawText("+ Aggiungi al gruppo", dropPill.toNearestInt(), juce::Justification::centred);
    }

    // 8 Maniglie di ridimensionamento visibili su Hover / Selezione
    if (isSelected || isHovered)
    {
        const float hs = 7.0f;
        const std::array<juce::Point<float>, 8> pts = {{
            { b.getX(), b.getY() }, { b.getCentreX(), b.getY() }, { b.getRight(), b.getY() },
            { b.getRight(), b.getCentreY() }, { b.getRight(), b.getBottom() }, { b.getCentreX(), b.getBottom() },
            { b.getX(), b.getBottom() }, { b.getX(), b.getCentreY() }
        }};
        for (const auto& p : pts)
        {
            const juce::Rectangle<float> hr(p.x - hs * 0.5f, p.y - hs * 0.5f, hs, hs);
            g.setColour(MiMOLookAndFeel::paperCard);
            g.fillRoundedRectangle(hr, 2.0f);
            g.setColour(isSelected ? MiMOLookAndFeel::focusRing : grp.crayonColour);
            g.drawRoundedRectangle(hr, 2.0f, 1.3f);
        }
    }
}

void TrackCardGroupUi::paintCollapsedTrackCard(juce::Graphics& g, MainComponent& comp, const CanvasGroup& grp)
{
    const auto card = getCollapsedCardBounds(grp);
    const int seed = std::abs(grp.id.hashCode()) + 93;
    const bool isSelected = (comp.selectedGroupId == grp.id);

    // Ombra & Card Opaca Sketchbook
    g.setColour(juce::Colours::black.withAlpha(0.22f));
    g.fillRoundedRectangle(card.translated(2.0f, 4.0f), 11.0f);
    MiMOLookAndFeel::drawSketchBox(g, card, seed, grp.crayonColour, grp.isMuted ? 0.14f : 0.30f,
                                   isSelected ? MiMOLookAndFeel::focusRing : grp.crayonColour,
                                   isSelected ? 2.4f : 2.0f, false, MiMOLookAndFeel::paperCard);

    // Header: [>] Espandi + Nome Track Card + M / S + x
    const juce::Rectangle<float> expBtn(card.getX() + 10.0f, card.getY() + 9.0f, 20.0f, 20.0f);
    MiMOLookAndFeel::drawSketchBox(g, expBtn, seed + 1, grp.crayonColour, 0.45f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(10.5f, juce::Font::bold));
    g.drawText(">", expBtn.toNearestInt(), juce::Justification::centred);

    g.setFont(juce::Font(12.0f, juce::Font::bold));
    const bool isEditing = (comp.isEditingGroup() && comp.editingGroupId == grp.id);
    const juce::String titleTxt = isEditing
        ? (comp.editingGroupText + (((juce::Time::getMillisecondCounter() / 450) % 2 == 0) ? "|" : ""))
        : grp.name;
    g.drawText(titleTxt, static_cast<int>(expBtn.getRight() + 6.0f), static_cast<int>(card.getY() + 8.0f),
               126, 22, juce::Justification::centredLeft, true);

    const juce::Rectangle<float> muteBtn(card.getRight() - 68.0f, card.getY() + 9.0f, 20.0f, 20.0f);
    const juce::Rectangle<float> soloBtn(card.getRight() - 45.0f, card.getY() + 9.0f, 20.0f, 20.0f);
    const juce::Rectangle<float> closeBtn(card.getRight() - 22.0f, card.getY() + 9.0f, 14.0f, 20.0f);

    MiMOLookAndFeel::drawSketchBox(g, muteBtn, seed + 2, grp.isMuted ? MiMOLookAndFeel::crayonCherry : MiMOLookAndFeel::paperBg, grp.isMuted ? 0.72f : 0.45f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(9.5f, juce::Font::bold));
    g.drawText("M", muteBtn.toNearestInt(), juce::Justification::centred);

    MiMOLookAndFeel::drawSketchBox(g, soloBtn, seed + 3, grp.isSoloed ? MiMOLookAndFeel::crayonOchre : MiMOLookAndFeel::paperBg, grp.isSoloed ? 0.72f : 0.45f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.drawText("S", soloBtn.toNearestInt(), juce::Justification::centred);

    g.setColour(MiMOLookAndFeel::crayonCherry);
    g.drawText("x", closeBtn.toNearestInt(), juce::Justification::centred);

    // VU-Meter aggregato & Volume Slider
    float maxPeak = 0.0f;
    for (const auto& n : comp.nodes)
        if (isNodeInGroup(grp, n.id))
            maxPeak = std::max(maxPeak, n.peakLevel);

    const juce::Rectangle<float> volTrack(card.getX() + 12.0f, card.getY() + 36.0f, card.getWidth() - 24.0f, 12.0f);
    g.setColour(MiMOLookAndFeel::paperBg);
    g.fillRoundedRectangle(volTrack, 4.0f);
    const float volNorm = juce::jlimit(0.0f, 1.0f, grp.groupVolume / 1.5f);
    g.setColour(grp.isMuted ? MiMOLookAndFeel::inkMuted : MiMOLookAndFeel::crayonSage);
    g.fillRoundedRectangle(volTrack.withWidth(volTrack.getWidth() * volNorm), 4.0f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(8.5f, juce::Font::bold));
    g.drawText("VOL " + juce::String(juce::roundToInt(grp.groupVolume * 100.0f)) + "% (" + juce::String(static_cast<int>(grp.nodeIds.size())) + " nodi)",
               volTrack.toNearestInt(), juce::Justification::centred);

    // 4 Macro Manopole estratte dai nodi membri
    const auto macros = collectGroupMacros(comp.nodes, grp);
    const float ky = card.getY() + 56.0f;
    const float slotW = (card.getWidth() - 20.0f) / 4.0f;
    for (size_t i = 0; i < macros.size(); ++i)
    {
        const float kx = card.getX() + 10.0f + static_cast<float>(i) * slotW;
        const juce::Rectangle<float> kr(kx, ky, slotW, 64.0f);
        MiMOLookAndFeel::drawCrayonKnob(g, kr, macros[i].normVal, grp.crayonColour, macros[i].label,
                                        juce::String(juce::roundToInt(macros[i].normVal * 100.0f)) + "%",
                                        seed + 10 + static_cast<int>(i));
    }

    // VU strip in basso
    const juce::Rectangle<float> vu(card.getX() + 14.0f, card.getBottom() - 10.0f, card.getWidth() - 28.0f, 4.0f);
    g.setColour(MiMOLookAndFeel::borderSubtle.withAlpha(0.55f));
    g.fillRoundedRectangle(vu, 2.0f);
    if (maxPeak > 0.01f && !grp.isMuted)
    {
        g.setColour(maxPeak > 0.85f ? MiMOLookAndFeel::crayonCherry : MiMOLookAndFeel::crayonSage);
        g.fillRoundedRectangle(vu.withWidth(vu.getWidth() * juce::jlimit(0.0f, 1.0f, maxPeak)), 2.0f);
    }
}

void TrackCardGroupUi::toggleGroupCollapse(MainComponent& comp, CanvasGroup& grp)
{
    if (!grp.isCollapsed)
    {
        grp.expandedBounds = grp.bounds;
        grp.isCollapsed = true;
    }
    else
    {
        if (!grp.expandedBounds.isEmpty())
            grp.bounds = grp.expandedBounds;
        grp.isCollapsed = false;
    }
    comp.pushUndoSnapshot();
    comp.repaint();
}

void TrackCardGroupUi::applyGroupMuteSoloToMembers(MainComponent& comp)
{
    bool anySolo = false;
    for (const auto& g : comp.groups)
        if (g.isSoloed) { anySolo = true; break; }

    for (const auto& g : comp.groups)
    {
        const bool shouldMute = g.isMuted || (anySolo && !g.isSoloed);
        for (auto& n : comp.nodes)
        {
            if (isNodeInGroup(g, n.id) && n.type != NodeType::RockPiCentral && n.type != NodeType::MasterOut)
                n.isBypassed = shouldMute;
        }
    }
    comp.syncAudioRoutes();
}

bool TrackCardGroupUi::handleMouseMoveChrome(MainComponent& comp, juce::Point<float> worldPt)
{
    for (auto git = comp.groups.rbegin(); git != comp.groups.rend(); ++git)
    {
        const auto& grp = *git;
        if (grp.isCollapsed)
        {
            if (getCollapsedCardBounds(grp).contains(worldPt))
            {
                comp.hoveredGroupId = grp.id;
                comp.hoveredGroupEdgeMask = 0;
                comp.setMouseCursor(juce::MouseCursor::NormalCursor);
                return true;
            }
            continue;
        }

        const int mask = hitTestResizeEdges(grp, worldPt);
        if (mask != EdgeNone)
        {
            comp.hoveredGroupId = grp.id;
            comp.hoveredGroupEdgeMask = mask;
            comp.setMouseCursor(cursorForEdgeMask(mask));
            comp.repaint();
            return true;
        }
        if (getHeaderPillBounds(grp).contains(worldPt))
        {
            comp.hoveredGroupId = grp.id;
            comp.hoveredGroupEdgeMask = 0;
            comp.setMouseCursor(juce::MouseCursor::PointingHandCursor);
            comp.repaint();
            return true;
        }
    }
    return false;
}

bool TrackCardGroupUi::handleMouseMoveBody(MainComponent& comp, juce::Point<float> worldPt)
{
    for (auto git = comp.groups.rbegin(); git != comp.groups.rend(); ++git)
    {
        const auto& grp = *git;
        if (!grp.isCollapsed && grp.bounds.contains(worldPt))
        {
            comp.hoveredGroupId = grp.id;
            comp.hoveredGroupEdgeMask = 0;
            comp.setMouseCursor(juce::MouseCursor::DraggingHandCursor);
            comp.repaint();
            return true;
        }
    }
    if (comp.hoveredGroupId.isNotEmpty() || comp.hoveredGroupEdgeMask != 0)
    {
        comp.hoveredGroupId.clear();
        comp.hoveredGroupEdgeMask = 0;
        comp.repaint();
    }
    return false;
}

bool TrackCardGroupUi::handleCollapsedAndChromeMouseDown(MainComponent& comp, const juce::Point<float>& worldPt, const juce::MouseEvent& e)
{
    for (auto git = comp.groups.rbegin(); git != comp.groups.rend(); ++git)
    {
        auto& grp = *git;
        if (grp.isCollapsed)
        {
            const auto card = getCollapsedCardBounds(grp);
            if (!card.contains(worldPt))
                continue;

            if (e.mods.isRightButtonDown())
            {
                comp.selectedGroupId = grp.id;
                CanvasContextMenu::showGroupContextMenu(comp, e.position, grp.id);
                return true;
            }

            const juce::Rectangle<float> expBtn(card.getX() + 10.0f, card.getY() + 9.0f, 20.0f, 20.0f);
            const juce::Rectangle<float> muteBtn(card.getRight() - 68.0f, card.getY() + 9.0f, 20.0f, 20.0f);
            const juce::Rectangle<float> soloBtn(card.getRight() - 45.0f, card.getY() + 9.0f, 20.0f, 20.0f);
            const juce::Rectangle<float> closeBtn(card.getRight() - 22.0f, card.getY() + 9.0f, 14.0f, 20.0f);
            const juce::Rectangle<float> volTrack(card.getX() + 12.0f, card.getY() + 36.0f, card.getWidth() - 24.0f, 12.0f);
            const juce::Rectangle<float> titleArea(expBtn.getRight() + 4.0f, card.getY() + 6.0f, 126.0f, 26.0f);

            if (expBtn.contains(worldPt))   { toggleGroupCollapse(comp, grp); return true; }
            if (closeBtn.contains(worldPt)) { ungroup(comp, grp.id); return true; }
            if (muteBtn.contains(worldPt))
            {
                grp.isMuted = !grp.isMuted;
                applyGroupMuteSoloToMembers(comp);
                comp.pushUndoSnapshot(); comp.repaint(); return true;
            }
            if (soloBtn.contains(worldPt))
            {
                grp.isSoloed = !grp.isSoloed;
                applyGroupMuteSoloToMembers(comp);
                comp.pushUndoSnapshot(); comp.repaint(); return true;
            }
            if (titleArea.contains(worldPt) && e.getNumberOfClicks() >= 2)
            {
                comp.editingGroupId = grp.id;
                comp.editingGroupText = grp.name;
                comp.selectedGroupId = grp.id;
                comp.repaint();
                return true;
            }
            if (volTrack.contains(worldPt))
            {
                const float norm = juce::jlimit(0.0f, 1.0f, (worldPt.x - volTrack.getX()) / volTrack.getWidth());
                grp.groupVolume = norm * 1.5f;
                for (auto& n : comp.nodes)
                {
                    if (isNodeInGroup(grp, n.id))
                    {
                        comp.audioEngine.setNodeVolume(n.id, grp.groupVolume);
                        for (auto& dp : n.directParams)
                            if (dp.key == "vol" || dp.key == "volume") { dp.value = grp.groupVolume; break; }
                    }
                }
                getCardDrag() = { grp.id, 1, -1, worldPt.y, norm };
                comp.selectedGroupId = grp.id;
                comp.repaint();
                return true;
            }

            const auto macros = collectGroupMacros(comp.nodes, grp);
            const float ky = card.getY() + 56.0f;
            const float slotW = (card.getWidth() - 20.0f) / 4.0f;
            for (size_t i = 0; i < macros.size(); ++i)
            {
                const juce::Rectangle<float> kr(card.getX() + 10.0f + static_cast<float>(i) * slotW, ky, slotW, 64.0f);
                if (kr.contains(worldPt))
                {
                    getCardDrag() = { grp.id, 2, static_cast<int>(i), worldPt.y, macros[i].normVal };
                    comp.selectedGroupId = grp.id;
                    return true;
                }
            }

            startMoveGroup(comp, grp, worldPt);
            return true;
        }
        else
        {
            const auto colBtn = getCollapseToggleBounds(grp);
            const auto pill = getHeaderPillBounds(grp);
            const auto closeBtn = getGroupCloseBounds(grp);
            const int edgeMask = hitTestResizeEdges(grp, worldPt);

            if (pill.contains(worldPt))
            {
                if (e.mods.isRightButtonDown())
                {
                    comp.selectedGroupId = grp.id;
                    CanvasContextMenu::showGroupContextMenu(comp, e.position, grp.id);
                    return true;
                }
                if (colBtn.contains(worldPt))   { toggleGroupCollapse(comp, grp); return true; }
                if (closeBtn.contains(worldPt)) { ungroup(comp, grp.id); return true; }
                if (e.getNumberOfClicks() >= 2)
                {
                    comp.editingGroupId = grp.id;
                    comp.editingGroupText = grp.name;
                    comp.selectedGroupId = grp.id;
                    comp.repaint();
                    return true;
                }
                startMoveGroup(comp, grp, worldPt);
                return true;
            }

            if (edgeMask != EdgeNone)
            {
                if (e.mods.isRightButtonDown())
                {
                    comp.selectedGroupId = grp.id;
                    CanvasContextMenu::showGroupContextMenu(comp, e.position, grp.id);
                    return true;
                }
                if (e.getNumberOfClicks() >= 2)
                {
                    fitGroupToMembers(comp, grp);
                    comp.pushUndoSnapshot();
                    comp.repaint();
                    return true;
                }
                comp.selectedGroupId = grp.id;
                comp.dragMode = MainComponent::DragMode::ResizeGroup;
                comp.draggedGroupId = grp.id;
                comp.groupResizeEdgeMask = edgeMask;
                comp.dragStartMouse = worldPt;
                comp.dragStartGroupBounds = grp.bounds;
                comp.repaint();
                return true;
            }
        }
    }
    return false;
}

bool TrackCardGroupUi::handleExpandedBodyMouseDown(MainComponent& comp, const juce::Point<float>& worldPt, const juce::MouseEvent& e)
{
    for (auto git = comp.groups.rbegin(); git != comp.groups.rend(); ++git)
    {
        auto& grp = *git;
        if (grp.isCollapsed || !grp.bounds.contains(worldPt))
            continue;

        if (e.mods.isRightButtonDown())
        {
            comp.selectedGroupId = grp.id;
            CanvasContextMenu::showGroupContextMenu(comp, e.position, grp.id);
            return true;
        }
        startMoveGroup(comp, grp, worldPt);
        return true;
    }
    return false;
}

bool TrackCardGroupUi::handleMouseDrag(MainComponent& comp, const juce::Point<float>& worldPt)
{
    auto& d = getCardDrag();
    if (d.groupId.isEmpty() || d.controlKind == 0)
        return false;

    for (auto& grp : comp.groups)
    {
        if (grp.id != d.groupId) continue;
        if (d.controlKind == 1)
        {
            const auto card = getCollapsedCardBounds(grp);
            const juce::Rectangle<float> volTrack(card.getX() + 12.0f, card.getY() + 36.0f, card.getWidth() - 24.0f, 12.0f);
            const float norm = juce::jlimit(0.0f, 1.0f, (worldPt.x - volTrack.getX()) / volTrack.getWidth());
            grp.groupVolume = norm * 1.5f;
            for (auto& n : comp.nodes)
            {
                if (isNodeInGroup(grp, n.id))
                {
                    comp.audioEngine.setNodeVolume(n.id, grp.groupVolume);
                    for (auto& dp : n.directParams)
                        if (dp.key == "vol" || dp.key == "volume") { dp.value = grp.groupVolume; break; }
                }
            }
        }
        else if (d.controlKind == 2 && d.macroIdx >= 0)
        {
            const auto macros = collectGroupMacros(comp.nodes, grp);
            if (d.macroIdx < static_cast<int>(macros.size()))
            {
                const auto& m = macros[static_cast<size_t>(d.macroIdx)];
                const float nextNorm = juce::jlimit(0.0f, 1.0f, d.startNorm + (d.startMouseY - worldPt.y) / 140.0f);
                for (auto& n : comp.nodes)
                {
                    if (n.id == m.nodeId)
                    {
                        for (auto& dp : n.directParams)
                        {
                            if (dp.key == m.paramKey)
                            {
                                dp.setFromNormalized(nextNorm);
                                comp.audioEngine.setModulation(n.id, dp.key, nextNorm);
                                comp.recordAutomationForNodeParam(n.id, dp.key, nextNorm);
                                break;
                            }
                        }
                        break;
                    }
                }
            }
        }
        comp.repaint();
        return true;
    }
    return false;
}

bool TrackCardGroupUi::handleMouseUp(MainComponent& comp)
{
    auto& d = getCardDrag();
    if (d.groupId.isEmpty() || d.controlKind == 0)
        return false;
    d = {};
    comp.pushUndoSnapshot();
    return true;
}

} // namespace mimo
