#include "VisualModuleUi.h"
#include "MainComponent.h"
#include "CanvasRenderer.h"
#include "ScopeLockWidget.h"
#include "MiMOLookAndFeel.h"
#include "../Data/LibraryManager.h"
#include "../Visual/VisualLightEngine.h"
#include "../Visual/IsfShaderParser.h"
#include "../Visual/StageOutputs.h"

namespace mimo
{

namespace
{
std::vector<mimo::data::ScopeLockItem> collectVisualItems(juce::StringArray& outFolders, juce::StringArray& outTags)
{
    auto& lib = mimo::data::LibraryManager::instance();
    auto files = lib.getIndexedFiles(mimo::data::LibraryAssetKind::Visuals);
    if (files.isEmpty())
    {
        lib.rescanKind(mimo::data::LibraryAssetKind::Visuals);
        files = lib.getIndexedFiles(mimo::data::LibraryAssetKind::Visuals);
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

float findParamVal(const CanvasNode& node, const juce::String& key, float fallback) noexcept
{
    for (const auto& p : node.directParams)
        if (p.key == key)
            return p.value;
    return fallback;
}
} // namespace

bool VisualModuleUi::isCameraInId(const juce::String& id) noexcept   { return id.startsWithIgnoreCase("vis-camera-in"); }
bool VisualModuleUi::isFolderDeckId(const juce::String& id) noexcept { return id.startsWithIgnoreCase("vis-folder-deck"); }
bool VisualModuleUi::isIsfShaderId(const juce::String& id) noexcept  { return id.startsWithIgnoreCase("vis-isf-shader"); }
bool VisualModuleUi::isStageOutId(const juce::String& id) noexcept   { return id.startsWithIgnoreCase("vis-stage-out"); }
bool VisualModuleUi::isWledOutId(const juce::String& id) noexcept    { return id.startsWithIgnoreCase("vis-wled-out"); }
bool VisualModuleUi::isArtNetOutId(const juce::String& id) noexcept  { return id.startsWithIgnoreCase("vis-artnet-out"); }
bool VisualModuleUi::isHandledId(const juce::String& id) noexcept
{
    return isCameraInId(id) || isFolderDeckId(id) || isIsfShaderId(id)
        || isStageOutId(id) || isWledOutId(id) || isArtNetOutId(id);
}

juce::StringArray VisualModuleUi::getFilteredVisualPaths(const CanvasNode& node)
{
    juce::StringArray folders, tags;
    const auto allItems = collectVisualItems(folders, tags);
    const auto filtered = node.scopeLock.filterItems(allItems);
    juce::StringArray out;
    for (const auto& it : filtered)
        out.add(it.id);
    return out;
}

void VisualModuleUi::paintIfHandled(juce::Graphics& g,
                                    MainComponent& comp,
                                    const CanvasNode& node,
                                    const juce::Rectangle<float>& box,
                                    int seed,
                                    bool isNodeSelected,
                                    juce::Colour glow)
{
    const juce::Colour visCol = MiMOLookAndFeel::familyVisual;
    MiMOLookAndFeel::drawNeutralFamilyCard(g, box, seed, ModuleFamily::VisualLight, visCol,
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

    const auto frame = mimo::visual::VisualLightEngine::instance().getLatestFrame();

    if (isCameraInId(node.id))
    {
        g.setColour(MiMOLookAndFeel::inkMuted);
        g.setFont(juce::Font(10.0f, juce::Font::plain));
        g.drawText("Riutilizzo feed webcam live (0 latenza audio)",
                   static_cast<int>(box.getX() + 26), static_cast<int>(box.getY() + 23),
                   static_cast<int>(box.getWidth() - 62), 14, juce::Justification::centredLeft, true);

        const juce::Rectangle<float> previewBox(box.getX() + 14.0f, box.getY() + 44.0f, box.getWidth() - 28.0f, 82.0f);
        g.setColour(juce::Colour(0xFF0E1016));
        g.fillRoundedRectangle(previewBox, 6.0f);
        if (comp.latestWebcamImage.isValid())
        {
            g.setOpacity(1.0f);
            g.drawImageWithin(comp.latestWebcamImage,
                              static_cast<int>(previewBox.getX()), static_cast<int>(previewBox.getY()),
                              static_cast<int>(previewBox.getWidth()), static_cast<int>(previewBox.getHeight()),
                              juce::RectanglePlacement::centred);
        }
        else
        {
            g.setColour(visCol.withAlpha(0.75f));
            g.setFont(juce::Font(10.0f, juce::Font::bold));
            g.drawText("Feed Webcam (attiva da Vision / Camera)", previewBox.toNearestInt(), juce::Justification::centred, true);
        }
        g.setColour(visCol.withAlpha(0.8f));
        g.drawRoundedRectangle(previewBox, 6.0f, 1.2f);

        const juce::Rectangle<float> mirBtn(box.getX() + 14.0f, box.getY() + 132.0f, 92.0f, 20.0f);
        MiMOLookAndFeel::drawSketchBox(g, mirBtn, seed + 12, node.visualMirror ? visCol : MiMOLookAndFeel::paperBg,
                                       node.visualMirror ? 0.50f : 0.70f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(9.5f, juce::Font::bold));
        g.drawText(node.visualMirror ? "Mirror ON" : "Mirror OFF", mirBtn.toNearestInt(), juce::Justification::centred);
    }
    else if (isFolderDeckId(node.id))
    {
        const auto paths = getFilteredVisualPaths(node);
        const float idxNorm = findParamVal(node, "clip_idx", 0.0f);
        const int idx = node.scopeLock.resolveIndex(idxNorm, paths.size());
        const juce::String activePath = (idx >= 0 && idx < paths.size()) ? paths[idx] : node.visualClipPath;
        const juce::String activeName = activePath.isNotEmpty()
            ? juce::File(activePath).getFileName()
            : ("Nessuna clip (" + juce::String(paths.size()) + ")");

        g.setColour(MiMOLookAndFeel::inkMuted);
        g.setFont(juce::Font(10.0f, juce::Font::plain));
        g.drawText(activeName + " [" + juce::String(paths.size()) + "]",
                   static_cast<int>(box.getX() + 26), static_cast<int>(box.getY() + 23),
                   static_cast<int>(box.getWidth() - 62), 14, juce::Justification::centredLeft, true);

        const juce::Rectangle<float> dropBar(box.getX() + 14.0f, box.getY() + 44.0f, box.getWidth() - 28.0f, 22.0f);
        const juce::Rectangle<float> scopeBar(box.getX() + 14.0f, box.getY() + 70.0f, box.getWidth() - 28.0f, 22.0f);
        const juce::Rectangle<float> thumbBox(box.getX() + 14.0f, box.getY() + 97.0f, box.getWidth() - 28.0f, 36.0f);

        MiMOLookAndFeel::drawSketchBox(g, dropBar, seed + 15, MiMOLookAndFeel::paperBg, 0.72f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(9.5f, juce::Font::bold));
        g.drawText(juce::String::fromUTF8("\xf0\x9f\x8e\xac ") + activeName + "  v", dropBar.reduced(6.0f, 1.0f).toNearestInt(),
                   juce::Justification::centredLeft, true);

        ScopeLockWidget::paint(g, scopeBar, node.scopeLock, activePath, visCol, seed + 20);
        mimo::visual::IsfShaderParser::renderPreview(g, thumbBox, frame, node.visualPresetIdx,
                                                     0.65f + frame.energy * 0.35f, 1.0f, 0.0f, node.visualMirror);
    }
    else if (isIsfShaderId(node.id))
    {
        const auto presets = mimo::visual::IsfShaderParser::getBuiltinPresetNames();
        const int pIdx = juce::jlimit(0, presets.size() - 1, node.visualPresetIdx);
        const juce::String title = node.visualClipPath.isNotEmpty()
            ? juce::File(node.visualClipPath).getFileName()
            : ("Preset ISF: " + presets[pIdx]);

        g.setColour(MiMOLookAndFeel::inkMuted);
        g.setFont(juce::Font(10.0f, juce::Font::plain));
        g.drawText(title, static_cast<int>(box.getX() + 26), static_cast<int>(box.getY() + 23),
                   static_cast<int>(box.getWidth() - 62), 14, juce::Justification::centredLeft, true);

        const juce::Rectangle<float> presetBtn(box.getX() + 14.0f, box.getY() + 44.0f, box.getWidth() - 96.0f, 20.0f);
        const juce::Rectangle<float> loadIsfBtn(presetBtn.getRight() + 5.0f, box.getY() + 44.0f, 63.0f, 20.0f);
        const juce::Rectangle<float> shaderBox(box.getX() + 14.0f, box.getY() + 69.0f, box.getWidth() - 28.0f, 62.0f);

        MiMOLookAndFeel::drawSketchBox(g, presetBtn, seed + 15, visCol, 0.30f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(9.5f, juce::Font::bold));
        g.drawText(presets[pIdx] + " >", presetBtn.toNearestInt(), juce::Justification::centred);

        MiMOLookAndFeel::drawSketchBox(g, loadIsfBtn, seed + 16, MiMOLookAndFeel::paperBg, 0.72f);
        g.drawText(".ISF/.FS", loadIsfBtn.toNearestInt(), juce::Justification::centred);

        mimo::visual::IsfShaderParser::renderPreview(
            g, shaderBox, frame, pIdx,
            findParamVal(node, "intensity", 0.75f),
            findParamVal(node, "speed", 1.0f),
            findParamVal(node, "hue_shift", 0.0f),
            node.visualMirror);
    }
    else if (isStageOutId(node.id))
    {
        const bool isOpen = mimo::visual::StageOutputRouter::instance().isProjectorOpen();
        mimo::visual::StageOutputRouter::instance().updateProjectorParams(
            node.visualPresetIdx, 0.85f, 1.0f, 0.0f, node.visualMirror, comp.latestWebcamImage);

        g.setColour(MiMOLookAndFeel::inkMuted);
        g.setFont(juce::Font(10.0f, juce::Font::plain));
        g.drawText(isOpen ? "Proiettore Attivo (F11 Fullscreen)" : "Finestra Palco (Spout/Syphon Ready)",
                   static_cast<int>(box.getX() + 26), static_cast<int>(box.getY() + 23),
                   static_cast<int>(box.getWidth() - 62), 14, juce::Justification::centredLeft, true);

        const juce::Rectangle<float> openBtn(box.getX() + 14.0f, box.getY() + 44.0f, 134.0f, 22.0f);
        const juce::Rectangle<float> fsBtn(openBtn.getRight() + 6.0f, box.getY() + 44.0f, 132.0f, 22.0f);
        const juce::Rectangle<float> miniBox(box.getX() + 14.0f, box.getY() + 72.0f, box.getWidth() - 28.0f, 140.0f);

        MiMOLookAndFeel::drawSketchBox(g, openBtn, seed + 30, isOpen ? visCol : MiMOLookAndFeel::paperBg, isOpen ? 0.55f : 0.72f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(9.5f, juce::Font::bold));
        g.drawText(isOpen ? "Chiudi Finestra" : "Apri Proiettore", openBtn.toNearestInt(), juce::Justification::centred);

        MiMOLookAndFeel::drawSketchBox(g, fsBtn, seed + 31, visCol, 0.30f);
        g.drawText("Fullscreen F11", fsBtn.toNearestInt(), juce::Justification::centred);

        mimo::visual::IsfShaderParser::renderPreview(g, miniBox, frame, node.visualPresetIdx, 0.85f, 1.0f, 0.0f, node.visualMirror);
    }
    else if (isWledOutId(node.id))
    {
        mimo::visual::StageOutputRouter::instance().configureWled(
            node.visualOutputEnabled, node.visualTargetIp, findParamVal(node, "brightness", 0.85f));

        g.setColour(MiMOLookAndFeel::inkMuted);
        g.setFont(juce::Font(10.0f, juce::Font::plain));
        g.drawText("UDP :21324  IP: " + node.visualTargetIp,
                   static_cast<int>(box.getX() + 26), static_cast<int>(box.getY() + 23),
                   static_cast<int>(box.getWidth() - 62), 14, juce::Justification::centredLeft, true);

        const juce::Rectangle<float> txBtn(box.getX() + 14.0f, box.getY() + 44.0f, 110.0f, 22.0f);
        const juce::Rectangle<float> ipBtn(txBtn.getRight() + 6.0f, box.getY() + 44.0f, 156.0f, 22.0f);
        const juce::Rectangle<float> ledStrip(box.getX() + 14.0f, box.getY() + 74.0f, box.getWidth() - 28.0f, 34.0f);

        MiMOLookAndFeel::drawSketchBox(g, txBtn, seed + 40, node.visualOutputEnabled ? MiMOLookAndFeel::crayonMint : MiMOLookAndFeel::paperBg,
                                       node.visualOutputEnabled ? 0.65f : 0.72f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(9.5f, juce::Font::bold));
        g.drawText(node.visualOutputEnabled ? "TX WLED: ON" : "TX WLED: OFF", txBtn.toNearestInt(), juce::Justification::centred);

        MiMOLookAndFeel::drawSketchBox(g, ipBtn, seed + 41, MiMOLookAndFeel::paperBg, 0.72f);
        g.drawText("IP: " + node.visualTargetIp + " >", ipBtn.toNearestInt(), juce::Justification::centred, true);

        g.setColour(juce::Colour(0xFF10131A));
        g.fillRoundedRectangle(ledStrip, 5.0f);
        for (int led = 0; led < 16; ++led)
        {
            const float lx = ledStrip.getX() + 6.0f + static_cast<float>(led) * ((ledStrip.getWidth() - 12.0f) / 16.0f);
            const auto lc = juce::Colour::fromFloatRGBA(frame.r, frame.g, frame.b, node.visualOutputEnabled ? 0.95f : 0.35f);
            g.setColour(lc);
            g.fillEllipse(lx + 2.0f, ledStrip.getCentreY() - 5.0f, 10.0f, 10.0f);
        }
    }
    else if (isArtNetOutId(node.id))
    {
        mimo::visual::StageOutputRouter::instance().configureArtNet(
            node.visualOutputEnabled, node.visualTargetIp, node.visualUniverse, findParamVal(node, "dimmer", 0.90f));

        g.setColour(MiMOLookAndFeel::inkMuted);
        g.setFont(juce::Font(10.0f, juce::Font::plain));
        g.drawText("Art-Net UDP :6454  Universo " + juce::String(node.visualUniverse),
                   static_cast<int>(box.getX() + 26), static_cast<int>(box.getY() + 23),
                   static_cast<int>(box.getWidth() - 62), 14, juce::Justification::centredLeft, true);

        const juce::Rectangle<float> txBtn(box.getX() + 14.0f, box.getY() + 44.0f, 118.0f, 22.0f);
        const juce::Rectangle<float> uniBtn(txBtn.getRight() + 6.0f, box.getY() + 44.0f, 148.0f, 22.0f);
        const juce::Rectangle<float> dmxBars(box.getX() + 14.0f, box.getY() + 74.0f, box.getWidth() - 28.0f, 34.0f);

        MiMOLookAndFeel::drawSketchBox(g, txBtn, seed + 50, node.visualOutputEnabled ? MiMOLookAndFeel::crayonMint : MiMOLookAndFeel::paperBg,
                                       node.visualOutputEnabled ? 0.65f : 0.72f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(9.5f, juce::Font::bold));
        g.drawText(node.visualOutputEnabled ? "DMX TX: ON" : "DMX TX: OFF", txBtn.toNearestInt(), juce::Justification::centred);

        MiMOLookAndFeel::drawSketchBox(g, uniBtn, seed + 51, visCol, 0.30f);
        g.drawText("Universo: " + juce::String(node.visualUniverse) + " >", uniBtn.toNearestInt(), juce::Justification::centred);

        g.setColour(juce::Colour(0xFF10131A));
        g.fillRoundedRectangle(dmxBars, 5.0f);
        const float chVals[6] = { frame.brightness, frame.r, frame.g, frame.b, frame.strobe ? 1.0f : 0.0f, frame.energy };
        const float bw = (dmxBars.getWidth() - 16.0f) / 6.0f;
        for (int c = 0; c < 6; ++c)
        {
            const float bh = std::max(3.0f, chVals[c] * (dmxBars.getHeight() - 8.0f));
            g.setColour(visCol.withAlpha(0.85f));
            g.fillRoundedRectangle(dmxBars.getX() + 8.0f + static_cast<float>(c) * bw,
                                   dmxBars.getBottom() - 4.0f - bh, bw - 4.0f, bh, 2.0f);
        }
    }

    for (const auto& kh : comp.collectCanvasKnobs())
    {
        if (kh.nodeId != node.id) continue;
        for (const auto& p : node.directParams)
        {
            if (p.key != kh.paramKey) continue;
            MiMOLookAndFeel::drawCrayonKnob(g, kh.worldBounds, p.getNormalized(), visCol,
                                            p.label, p.getFormattedValue(), (node.id + p.key).hashCode());
            break;
        }
    }
}

bool VisualModuleUi::handleMouseDownIfHandled(MainComponent& comp,
                                              CanvasNode& node,
                                              const juce::Point<float>& worldPt)
{
    if (!isHandledId(node.id))
        return false;

    const juce::Rectangle<float> box(node.pos.x, node.pos.y, node.size.x, node.size.y);
    if (isCameraInId(node.id))
    {
        const juce::Rectangle<float> mirBtn(box.getX() + 14.0f, box.getY() + 132.0f, 92.0f, 20.0f);
        if (mirBtn.contains(worldPt))
        {
            node.visualMirror = !node.visualMirror;
            comp.repaint();
            return true;
        }
        return false;
    }

    if (isFolderDeckId(node.id))
    {
        const juce::Rectangle<float> dropBar(box.getX() + 14.0f, box.getY() + 44.0f, box.getWidth() - 28.0f, 22.0f);
        const juce::Rectangle<float> scopeBar(box.getX() + 14.0f, box.getY() + 70.0f, box.getWidth() - 28.0f, 22.0f);
        juce::StringArray folders, tags;
        const auto allItems = collectVisualItems(folders, tags);
        const auto filtered = node.scopeLock.filterItems(allItems);
        const float idxNorm = findParamVal(node, "clip_idx", 0.0f);
        const int idx = node.scopeLock.resolveIndex(idxNorm, static_cast<int>(filtered.size()));
        const juce::String activePath = (idx >= 0 && idx < static_cast<int>(filtered.size()))
            ? filtered[static_cast<size_t>(idx)].id
            : node.visualClipPath;

        const juce::String targetId = node.id;
        if (ScopeLockWidget::handleMouseDown(scopeBar, worldPt, node.scopeLock, activePath, folders, tags,
                                             [&comp, targetId](const mimo::data::ScopeLockState& updated)
        {
            for (auto& n : comp.nodes)
                if (n.id == targetId) { n.scopeLock = updated; comp.repaint(); break; }
        }))
        {
            return true;
        }

        if (dropBar.contains(worldPt))
        {
            juce::PopupMenu menu;
            if (allItems.empty())
            {
                menu.addItem(9999, "Nessun file nella cartella Visuals", false, false);
            }
            else
            {
                for (int i = 0; i < static_cast<int>(allItems.size()) && i < 64; ++i)
                    menu.addItem(100 + i, allItems[static_cast<size_t>(i)].label, true, allItems[static_cast<size_t>(i)].id == activePath);
            }
            menu.showMenuAsync(juce::PopupMenu::Options(), [&comp, targetId, allItems](int choice)
            {
                const int chosen = choice - 100;
                if (chosen < 0 || chosen >= static_cast<int>(allItems.size()))
                    return;
                for (auto& n : comp.nodes)
                {
                    if (n.id == targetId)
                    {
                        n.visualClipPath = allItems[static_cast<size_t>(chosen)].id;
                        comp.repaint();
                        break;
                    }
                }
            });
            return true;
        }
        return false;
    }

    if (isIsfShaderId(node.id))
    {
        const juce::Rectangle<float> presetBtn(box.getX() + 14.0f, box.getY() + 44.0f, box.getWidth() - 96.0f, 20.0f);
        const juce::Rectangle<float> loadIsfBtn(presetBtn.getRight() + 5.0f, box.getY() + 44.0f, 63.0f, 20.0f);
        if (presetBtn.contains(worldPt))
        {
            const int cnt = mimo::visual::IsfShaderParser::getBuiltinPresetNames().size();
            node.visualPresetIdx = (node.visualPresetIdx + 1) % std::max(1, cnt);
            node.visualClipPath.clear();
            comp.repaint();
            return true;
        }
        if (loadIsfBtn.contains(worldPt))
        {
            const juce::String targetId = node.id;
            auto chooser = std::make_shared<juce::FileChooser>(
                "Carica Shader ISF / GLSL (.fs, .isf, .glsl)",
                mimo::data::LibraryManager::instance().getAutoSortTargetDir(mimo::data::LibraryAssetKind::Visuals),
                "*.fs;*.isf;*.glsl");
            chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                 [&comp, chooser, targetId](const juce::FileChooser& fc)
            {
                const auto f = fc.getResult();
                if (!f.existsAsFile())
                    return;
                const auto doc = mimo::visual::IsfShaderParser::parseFile(f);
                for (auto& n : comp.nodes)
                {
                    if (n.id == targetId)
                    {
                        n.visualClipPath = f.getFullPathName();
                        if (doc.valid)
                        {
                            const auto kps = doc.toKnobParams(4);
                            if (!kps.empty())
                                n.directParams = kps;
                        }
                        comp.repaint();
                        break;
                    }
                }
            });
            return true;
        }
    }

    if (isStageOutId(node.id))
    {
        const juce::Rectangle<float> openBtn(box.getX() + 14.0f, box.getY() + 44.0f, 134.0f, 22.0f);
        const juce::Rectangle<float> fsBtn(openBtn.getRight() + 6.0f, box.getY() + 44.0f, 132.0f, 22.0f);
        if (openBtn.contains(worldPt))
        {
            if (mimo::visual::StageOutputRouter::instance().isProjectorOpen())
                mimo::visual::StageOutputRouter::instance().closeProjector();
            else
                mimo::visual::StageOutputRouter::instance().openOrFocusProjector();
            comp.repaint();
            return true;
        }
        if (fsBtn.contains(worldPt))
        {
            mimo::visual::StageOutputRouter::instance().toggleProjectorFullscreen();
            comp.repaint();
            return true;
        }
    }

    if (isWledOutId(node.id))
    {
        const juce::Rectangle<float> txBtn(box.getX() + 14.0f, box.getY() + 44.0f, 110.0f, 22.0f);
        const juce::Rectangle<float> ipBtn(txBtn.getRight() + 6.0f, box.getY() + 44.0f, 156.0f, 22.0f);
        if (txBtn.contains(worldPt))
        {
            node.visualOutputEnabled = !node.visualOutputEnabled;
            mimo::visual::StageOutputRouter::instance().configureWled(
                node.visualOutputEnabled, node.visualTargetIp, findParamVal(node, "brightness", 0.85f));
            comp.repaint();
            return true;
        }
        if (ipBtn.contains(worldPt))
        {
            static const char* ips[] = { "192.168.4.1", "192.168.1.50", "192.168.1.100", "127.0.0.1" };
            int nextIdx = 0;
            for (int i = 0; i < 4; ++i)
                if (node.visualTargetIp == ips[i]) { nextIdx = (i + 1) % 4; break; }
            node.visualTargetIp = ips[nextIdx];
            mimo::visual::StageOutputRouter::instance().configureWled(
                node.visualOutputEnabled, node.visualTargetIp, findParamVal(node, "brightness", 0.85f));
            comp.repaint();
            return true;
        }
    }

    if (isArtNetOutId(node.id))
    {
        const juce::Rectangle<float> txBtn(box.getX() + 14.0f, box.getY() + 44.0f, 118.0f, 22.0f);
        const juce::Rectangle<float> uniBtn(txBtn.getRight() + 6.0f, box.getY() + 44.0f, 148.0f, 22.0f);
        if (txBtn.contains(worldPt))
        {
            node.visualOutputEnabled = !node.visualOutputEnabled;
            mimo::visual::StageOutputRouter::instance().configureArtNet(
                node.visualOutputEnabled, node.visualTargetIp, node.visualUniverse, findParamVal(node, "dimmer", 0.90f));
            comp.repaint();
            return true;
        }
        if (uniBtn.contains(worldPt))
        {
            node.visualUniverse = (node.visualUniverse + 1) % 8;
            mimo::visual::StageOutputRouter::instance().configureArtNet(
                node.visualOutputEnabled, node.visualTargetIp, node.visualUniverse, findParamVal(node, "dimmer", 0.90f));
            comp.repaint();
            return true;
        }
    }

    return false;
}

} // namespace mimo
