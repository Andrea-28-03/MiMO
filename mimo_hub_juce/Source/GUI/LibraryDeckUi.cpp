#include "LibraryDeckUi.h"
#include "MainComponent.h"
#include "CanvasRenderer.h"
#include "ScopeLockWidget.h"
#include "MiMOLookAndFeel.h"
#include "../Data/LibraryManager.h"

namespace mimo
{

namespace
{
mimo::data::LibraryAssetKind kindForNode(const juce::String& id) noexcept
{
    if (LibraryDeckUi::isMidiPlayerId(id))   return mimo::data::LibraryAssetKind::Midi;
    if (LibraryDeckUi::isIrConvolverId(id))  return mimo::data::LibraryAssetKind::ImpulseResponses;
    return mimo::data::LibraryAssetKind::Samples;
}

ModuleFamily familyForNode(const juce::String& id) noexcept
{
    if (LibraryDeckUi::isMidiPlayerId(id))   return ModuleFamily::TempoBuddy;
    if (LibraryDeckUi::isIrConvolverId(id))  return ModuleFamily::Effect;
    return ModuleFamily::Instrument;
}

juce::String selectorParamKeyForNode(const juce::String& id) noexcept
{
    if (LibraryDeckUi::isMidiPlayerId(id))   return "pattern_idx";
    if (LibraryDeckUi::isIrConvolverId(id))  return "ir_idx";
    return "morph";
}

std::vector<mimo::data::ScopeLockItem> collectItems(const juce::String& nodeId,
                                                    juce::StringArray& outFolders,
                                                    juce::StringArray& outTags)
{
    auto& lib = mimo::data::LibraryManager::instance();
    const auto kind = kindForNode(nodeId);
    auto files = lib.getIndexedFiles(kind);
    if (files.isEmpty())
    {
        lib.rescanKind(kind);
        files = lib.getIndexedFiles(kind);
    }

    std::vector<mimo::data::ScopeLockItem> items;
    items.reserve(static_cast<size_t>(files.size()));
    for (const auto& fPath : files)
    {
        const juce::File f(fPath);
        const juce::String folder = f.getParentDirectory().getFileName();
        outFolders.addIfNotAlreadyThere(folder);
        outTags.addIfNotAlreadyThere(folder);
        mimo::data::ScopeLockItem it;
        it.id = fPath;
        it.label = f.getFileNameWithoutExtension();
        it.folder = f.getParentDirectory().getFullPathName();
        it.tags.add(folder);
        items.push_back(std::move(it));
    }
    return items;
}

float findParamNorm(const CanvasNode& node, const juce::String& key, float fallback) noexcept
{
    for (const auto& p : node.directParams)
        if (p.key == key)
            return p.getNormalized();
    return fallback;
}
} // namespace

bool LibraryDeckUi::isMidiPlayerId(const juce::String& id) noexcept     { return id.startsWithIgnoreCase("util-midi-player"); }
bool LibraryDeckUi::isIrConvolverId(const juce::String& id) noexcept    { return id.startsWithIgnoreCase("fx-ir-convolver"); }
bool LibraryDeckUi::isWavetableSynthId(const juce::String& id) noexcept { return id.startsWithIgnoreCase("ins-wavetable-synth"); }
bool LibraryDeckUi::isHandledId(const juce::String& id) noexcept
{
    return isMidiPlayerId(id) || isIrConvolverId(id) || isWavetableSynthId(id);
}

juce::StringArray LibraryDeckUi::getFilteredPaths(const CanvasNode& node)
{
    juce::StringArray folders, tags;
    const auto allItems = collectItems(node.id, folders, tags);
    const auto filtered = node.scopeLock.filterItems(allItems);
    juce::StringArray out;
    for (const auto& it : filtered)
        out.add(it.id);
    return out;
}

void LibraryDeckUi::paintIfHandled(juce::Graphics& g,
                                   MainComponent& comp,
                                   const CanvasNode& node,
                                   const juce::Rectangle<float>& box,
                                   int seed,
                                   bool isNodeSelected,
                                   juce::Colour glow)
{
    const auto fam = familyForNode(node.id);
    MiMOLookAndFeel::drawNeutralFamilyCard(g, box, seed, fam, node.crayonColour,
                                           node.isBypassed, isNodeSelected, glow);
    CanvasRenderer::drawMuteLed(g, box.getX() + 15.0f, box.getY() + 17.0f, node.isBypassed, seed);

    juce::Rectangle<float> closeBtn(box.getRight() - 24.0f, box.getY() + 8.0f, 17.0f, 17.0f);
    MiMOLookAndFeel::drawSketchBox(g, closeBtn, seed + 99, MiMOLookAndFeel::crayonCherry, 0.45f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(10.0f, juce::Font::bold));
    g.drawText("X", closeBtn.toNearestInt(), juce::Justification::centred);

    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(13.5f, juce::Font::bold));
    g.drawText(node.label, static_cast<int>(box.getX() + 26), static_cast<int>(box.getY() + 7),
               static_cast<int>(box.getWidth() - 62), 18, juce::Justification::centredLeft, true);

    const auto paths = getFilteredPaths(node);
    const float selNorm = findParamNorm(node, selectorParamKeyForNode(node.id), 0.0f);
    const int idx = node.scopeLock.resolveIndex(selNorm, paths.size());
    const juce::String activePath = (idx >= 0 && idx < paths.size()) ? paths[idx] : node.sampleFilePath;
    const juce::String activeName = activePath.isNotEmpty()
        ? juce::File(activePath).getFileNameWithoutExtension()
        : (isMidiPlayerId(node.id) ? "Pattern Default" : (isIrConvolverId(node.id) ? "Scegli Impulse (.wav)" : "Wavetable Interna"));

    g.setColour(MiMOLookAndFeel::inkMuted);
    g.setFont(juce::Font(10.0f, juce::Font::plain));
    g.drawText(activeName + " [" + juce::String(paths.size()) + "]",
               static_cast<int>(box.getX() + 26), static_cast<int>(box.getY() + 23),
               static_cast<int>(box.getWidth() - 62), 14, juce::Justification::centredLeft, true);

    const juce::Rectangle<float> dropBar(box.getX() + 14.0f, box.getY() + 44.0f, box.getWidth() - 28.0f, 22.0f);
    const juce::Rectangle<float> scopeBar(box.getX() + 14.0f, box.getY() + 72.0f, box.getWidth() - 28.0f, 22.0f);

    MiMOLookAndFeel::drawSketchBox(g, dropBar, seed + 15, MiMOLookAndFeel::paperBg, 0.72f);
    g.setColour(MiMOLookAndFeel::fountainInk);
    g.setFont(juce::Font(9.5f, juce::Font::bold));
    g.drawText(juce::String::fromUTF8("\xf0\x9f\x93\x81 ") + activeName + "  v", dropBar.reduced(6.0f, 1.0f).toNearestInt(),
               juce::Justification::centredLeft, true);

    ScopeLockWidget::paint(g, scopeBar, node.scopeLock, activePath, node.crayonColour, seed + 20);

    for (const auto& kh : comp.collectCanvasKnobs())
    {
        if (kh.nodeId != node.id) continue;
        for (const auto& p : node.directParams)
        {
            if (p.key != kh.paramKey) continue;
            MiMOLookAndFeel::drawCrayonKnob(g, kh.worldBounds, p.getNormalized(), node.crayonColour,
                                            p.label, p.getFormattedValue(), (node.id + p.key).hashCode());
            break;
        }
    }
}

bool LibraryDeckUi::handleMouseDownIfHandled(MainComponent& comp,
                                             CanvasNode& node,
                                             const juce::Point<float>& worldPt)
{
    if (!isHandledId(node.id))
        return false;

    const juce::Rectangle<float> box(node.pos.x, node.pos.y, node.size.x, node.size.y);
    const juce::Rectangle<float> dropBar(box.getX() + 14.0f, box.getY() + 44.0f, box.getWidth() - 28.0f, 22.0f);
    const juce::Rectangle<float> scopeBar(box.getX() + 14.0f, box.getY() + 72.0f, box.getWidth() - 28.0f, 22.0f);

    juce::StringArray folders, tags;
    const auto allItems = collectItems(node.id, folders, tags);
    const auto filtered = node.scopeLock.filterItems(allItems);
    const float selNorm = findParamNorm(node, selectorParamKeyForNode(node.id), 0.0f);
    const int idx = node.scopeLock.resolveIndex(selNorm, static_cast<int>(filtered.size()));
    const juce::String activePath = (idx >= 0 && idx < static_cast<int>(filtered.size()))
        ? filtered[static_cast<size_t>(idx)].id
        : node.sampleFilePath;

    const juce::String targetId = node.id;
    if (ScopeLockWidget::handleMouseDown(scopeBar, worldPt, node.scopeLock, activePath, folders, tags,
                                         [&comp, targetId](const mimo::data::ScopeLockState& updated)
    {
        for (auto& n : comp.nodes)
        {
            if (n.id == targetId)
            {
                n.scopeLock = updated;
                comp.syncAudioRoutes();
                comp.repaint();
                break;
            }
        }
    }))
    {
        return true;
    }

    if (dropBar.contains(worldPt))
    {
        juce::PopupMenu menu;
        if (allItems.empty())
        {
            menu.addItem(9999, "Nessun file nella cartella libreria", false, false);
        }
        else
        {
            for (int fIdx = 0; fIdx < folders.size(); ++fIdx)
            {
                juce::PopupMenu sub;
                for (int i = 0; i < static_cast<int>(allItems.size()); ++i)
                {
                    if (juce::File(allItems[static_cast<size_t>(i)].id).getParentDirectory().getFileName() == folders[fIdx])
                        sub.addItem(100 + i, allItems[static_cast<size_t>(i)].label, true, allItems[static_cast<size_t>(i)].id == activePath);
                }
                menu.addSubMenu(folders[fIdx], sub);
            }
        }

        menu.showMenuAsync(juce::PopupMenu::Options(), [&comp, targetId, allItems](int choice)
        {
            const int chosenIdx = choice - 100;
            if (chosenIdx < 0 || chosenIdx >= static_cast<int>(allItems.size()))
                return;
            for (auto& n : comp.nodes)
            {
                if (n.id == targetId)
                {
                    n.sampleFilePath = allItems[static_cast<size_t>(chosenIdx)].id;
                    const juce::String key = selectorParamKeyForNode(n.id);
                    for (auto& p : n.directParams)
                    {
                        if (p.key == key && allItems.size() > 1 && key != "morph")
                            p.value = static_cast<float>(chosenIdx) / static_cast<float>(allItems.size() - 1);
                    }
                    comp.syncAudioRoutes();
                    comp.repaint();
                    break;
                }
            }
        });
        return true;
    }

    return false;
}

} // namespace mimo
