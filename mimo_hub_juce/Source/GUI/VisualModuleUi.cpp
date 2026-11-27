#include "VisualModuleUi.h"
#include "MainComponent.h"
#include "CanvasRenderer.h"
#include "ScopeLockWidget.h"
#include "MiMOLookAndFeel.h"
#include "../Data/LibraryManager.h"
#include "../Visual/VisualLightEngine.h"
#include "../Visual/VisualCameraInput.h"
#include "../Visual/VisualEffectProcessor.h"
#include "../Visual/IsfShaderParser.h"
#include "../Visual/StageOutputs.h"
#include <algorithm>
#include <vector>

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

juce::Image loadClipImageIfSupported(const juce::String& path)
{
    if (path.isEmpty())
        return {};
    const juce::File f(path);
    if (!f.existsAsFile())
        return {};
    const juce::String ext = f.getFileExtension().toLowerCase();
    if (ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".gif" || ext == ".bmp")
        return juce::ImageCache::getFromFile(f);
    return {};
}

juce::String resolveFolderDeckClipPath(const CanvasNode& node)
{
    const auto paths = VisualModuleUi::getFilteredVisualPaths(node);
    const float idxNorm = findParamVal(node, "clip_idx", 0.0f);
    const int idx = node.scopeLock.resolveIndex(idxNorm, paths.size());
    if (idx >= 0 && idx < paths.size())
        return paths[idx];
    return node.visualClipPath;
}

const CanvasNode* findNodeById(const std::vector<CanvasNode>& nodes, const juce::String& id) noexcept
{
    for (const auto& n : nodes)
        if (n.id == id)
            return &n;
    return nullptr;
}

const CanvasCable* findIncomingVisualCable(const std::vector<CanvasCable>& cables, const juce::String& targetNodeId) noexcept
{
    for (const auto& c : cables)
    {
        if (c.targetNodeId != targetNodeId)
            continue;
        if (c.targetPinId.startsWithIgnoreCase("visual:") || c.sourcePinId.startsWithIgnoreCase("visual:"))
            return &c;
    }
    return nullptr;
}

mimo::visual::VisualEffectStage makeStageFromNode(const CanvasNode& node, bool isPulse)
{
    mimo::visual::VisualEffectStage st;
    st.presetIdx = node.visualPresetIdx;
    st.intensity = findParamVal(node, "intensity", isPulse ? 0.85f : 0.72f);
    st.speed = findParamVal(node, "speed", 1.0f);
    st.hueShift = findParamVal(node, "hue_shift", 0.0f);
    st.mirror = node.visualMirror;
    st.bypassed = node.isBypassed;
    st.triggerPulse = node.visualPulseValue;
    st.isPulseNode = isPulse;
    return st;
}
} // namespace

juce::Image VisualModuleUi::getWebcamSnapshot(const MainComponent& comp)
{
    const juce::ScopedLock sl(comp.cameraLock);
    return comp.latestWebcamImage;
}

mimo::visual::VisualPipelineSpec VisualModuleUi::resolveUpstreamPipeline(const MainComponent& comp,
                                                                           const juce::String& targetNodeId,
                                                                           bool includeSelfIfShader)
{
    using namespace mimo::visual;
    VisualPipelineSpec spec;

    std::vector<const CanvasNode*> reverseChain;
    juce::StringArray visited;

    juce::String cursorId = targetNodeId;
    if (includeSelfIfShader)
    {
        if (const auto* selfNode = findNodeById(comp.nodes, targetNodeId))
            reverseChain.push_back(selfNode);
    }

    for (int depth = 0; depth < 8; ++depth)
    {
        const auto* cable = findIncomingVisualCable(comp.cables, cursorId);
        if (cable == nullptr)
            break;
        if (visited.contains(cable->sourceNodeId))
            break;
        visited.add(cable->sourceNodeId);

        const auto* srcNode = findNodeById(comp.nodes, cable->sourceNodeId);
        if (srcNode == nullptr)
            break;

        reverseChain.push_back(srcNode);
        cursorId = srcNode->id;
    }

    if (reverseChain.empty())
        return spec;

    spec.hasInputConnection = true;
    const auto effectNames = VisualEffectProcessor::getEffectNames();
    const auto pulseNames = VisualEffectProcessor::getPulseModeNames();
    juce::StringArray labelParts;

    for (auto it = reverseChain.rbegin(); it != reverseChain.rend(); ++it)
    {
        const auto* n = *it;
        if (isCameraInId(n->id))
        {
            spec.sourceKind = VisualSourceKind::CameraFeed;
            const bool useDedicated = (n->visualCameraDeviceIdx >= 0
                                       && n->visualCameraDeviceIdx != comp.cameraDeviceIndex.load());
            spec.sourceImage = useDedicated ? VisualCameraInput::instance().getLatestFrame()
                                            : getWebcamSnapshot(comp);
            spec.sourceMirror = n->visualMirror;
            spec.sourceBypassed = n->isBypassed;
            labelParts.add(useDedicated ? "Camera 2" : "Camera");
        }
        else if (isFolderDeckId(n->id))
        {
            const juce::String clipPath = resolveFolderDeckClipPath(*n);
            spec.sourceKind = VisualSourceKind::ClipImage;
            spec.sourceImage = loadClipImageIfSupported(clipPath);
            spec.sourceMirror = n->visualMirror;
            spec.sourceBypassed = n->isBypassed;
            const juce::String clipName = clipPath.isNotEmpty()
                ? juce::File(clipPath).getFileNameWithoutExtension()
                : juce::String("Deck");
            labelParts.add("Clip: " + clipName);
        }
        else if (isIsfShaderId(n->id))
        {
            if (spec.sourceKind == VisualSourceKind::None)
                spec.sourceKind = VisualSourceKind::GeneratorOnly;
            spec.stages.push_back(makeStageFromNode(*n, false));
            const int pIdx = juce::jlimit(0, std::max(0, effectNames.size() - 1), n->visualPresetIdx);
            const juce::String fxName = effectNames.isEmpty() ? juce::String("FX") : effectNames[pIdx];
            labelParts.add(fxName);
        }
        else if (isBeatPulseId(n->id))
        {
            if (spec.sourceKind == VisualSourceKind::None)
                spec.sourceKind = VisualSourceKind::GeneratorOnly;
            spec.stages.push_back(makeStageFromNode(*n, true));
            const int pIdx = juce::jlimit(0, std::max(0, pulseNames.size() - 1), n->visualPresetIdx);
            const juce::String pName = pulseNames.isEmpty() ? juce::String("Pulse") : pulseNames[pIdx];
            labelParts.add("Beat: " + pName);
        }
    }

    spec.sourceLabel = labelParts.joinIntoString(" -> ");
    return spec;
}

bool VisualModuleUi::isCameraInId(const juce::String& id) noexcept   { return id.startsWithIgnoreCase("vis-camera-in"); }
bool VisualModuleUi::isFolderDeckId(const juce::String& id) noexcept { return id.startsWithIgnoreCase("vis-folder-deck"); }
bool VisualModuleUi::isIsfShaderId(const juce::String& id) noexcept  { return id.startsWithIgnoreCase("vis-isf-shader"); }
bool VisualModuleUi::isBeatPulseId(const juce::String& id) noexcept  { return id.startsWithIgnoreCase("vis-beat-pulse"); }
bool VisualModuleUi::isStageOutId(const juce::String& id) noexcept   { return id.startsWithIgnoreCase("vis-stage-out"); }
bool VisualModuleUi::isWledOutId(const juce::String& id) noexcept    { return id.startsWithIgnoreCase("vis-wled-out"); }
bool VisualModuleUi::isArtNetOutId(const juce::String& id) noexcept  { return id.startsWithIgnoreCase("vis-artnet-out"); }
bool VisualModuleUi::isHandledId(const juce::String& id) noexcept
{
    return isCameraInId(id) || isFolderDeckId(id) || isIsfShaderId(id) || isBeatPulseId(id)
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

void VisualModuleUi::syncStageProjectorFromGraph(MainComponent& comp)
{
    const double nowMs = juce::Time::getMillisecondCounterHiRes();
    auto& engine = mimo::visual::VisualLightEngine::instance();

    for (auto& n : comp.nodes)
    {
        if (isIsfShaderId(n.id))
        {
            n.visualPulseValue = engine.consumeNodePulse(n.id, 0.08f);
        }
        else if (isBeatPulseId(n.id))
        {
            const float decayStep = findParamVal(n, "decay", 0.08f);
            float pulse = engine.consumeNodePulse(n.id, decayStep);

            if (n.visualAutoBeat && !n.isBypassed)
            {
                const float syncedBpm = engine.getNodeBpm(n.id, findParamVal(n, "bpm", 120.0f));
                const double intervalMs = 60000.0 / std::max(30.0, static_cast<double>(syncedBpm));
                if (n.visualLastBeatMs <= 0.0 || (nowMs - n.visualLastBeatMs) >= intervalMs)
                {
                    n.visualLastBeatMs = nowMs;
                    engine.pushNodeTrigger(n.id, 1.0f);
                    pulse = 1.0f;
                }
            }
            n.visualPulseValue = pulse;
        }
    }

    for (const auto& n : comp.nodes)
    {
        if (isStageOutId(n.id))
        {
            auto spec = resolveUpstreamPipeline(comp, n.id, false);
            if (n.isBypassed)
                spec.sourceBypassed = true;
            mimo::visual::StageOutputRouter::instance().updateProjectorPipeline(spec);
            return;
        }
    }

    if (mimo::visual::StageOutputRouter::instance().isProjectorOpen())
        mimo::visual::StageOutputRouter::instance().updateProjectorPipeline({});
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
        const bool useDedicated = (node.visualCameraDeviceIdx >= 0
                                   && node.visualCameraDeviceIdx != comp.cameraDeviceIndex.load());
        const juce::Image camSnap = useDedicated
            ? mimo::visual::VisualCameraInput::instance().getLatestFrame()
            : getWebcamSnapshot(comp);
        const bool camLive = camSnap.isValid();
        const bool camBusy = useDedicated ? mimo::visual::VisualCameraInput::instance().isActive() : comp.isCameraRecording;

        const auto devNames = mimo::visual::VisualCameraInput::getAvailableCameraNames();
        juce::String srcLabel = "Condivisa (MiMO Eye)";
        if (node.visualCameraDeviceIdx >= 0 && node.visualCameraDeviceIdx < devNames.size())
            srcLabel = devNames[node.visualCameraDeviceIdx];

        const juce::String camSub = camLive
            ? ("LIVE: " + srcLabel)
            : (camBusy ? juce::String("Avvio videocamera...") : juce::String("Webcam spenta — premi Attiva Cam"));

        g.setColour(MiMOLookAndFeel::inkMuted);
        g.setFont(juce::Font(10.0f, juce::Font::plain));
        g.drawText(camSub,
                   static_cast<int>(box.getX() + 26), static_cast<int>(box.getY() + 23),
                   static_cast<int>(box.getWidth() - 62), 14, juce::Justification::centredLeft, true);

        const juce::Rectangle<float> srcBtn(box.getX() + 14.0f, box.getY() + 44.0f, box.getWidth() - 28.0f, 20.0f);
        const juce::Rectangle<float> previewBox(box.getX() + 14.0f, box.getY() + 68.0f, box.getWidth() - 28.0f, 122.0f);
        const juce::Rectangle<float> camBtn(box.getX() + 14.0f, box.getY() + 196.0f, 132.0f, 24.0f);
        const juce::Rectangle<float> mirBtn(camBtn.getRight() + 8.0f, box.getY() + 196.0f, 132.0f, 24.0f);

        MiMOLookAndFeel::drawSketchBox(g, srcBtn, seed + 10, MiMOLookAndFeel::paperBg, 0.74f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(9.5f, juce::Font::bold));
        g.drawText("Ingresso: " + srcLabel + "  v", srcBtn.reduced(6.0f, 0.0f).toNearestInt(),
                   juce::Justification::centredLeft, true);

        mimo::visual::VisualPipelineSpec camSpec;
        camSpec.hasInputConnection = true;
        camSpec.sourceKind = mimo::visual::VisualSourceKind::CameraFeed;
        camSpec.sourceImage = camSnap;
        camSpec.sourceMirror = node.visualMirror;
        camSpec.sourceBypassed = node.isBypassed;
        mimo::visual::VisualEffectProcessor::renderPipeline(g, previewBox, camSpec, frame, false);

        g.setColour(visCol.withAlpha(0.8f));
        g.drawRoundedRectangle(previewBox, 6.0f, 1.2f);

        MiMOLookAndFeel::drawSketchBox(g, camBtn, seed + 11,
                                       camLive || camBusy ? MiMOLookAndFeel::crayonMint : visCol,
                                       camLive || camBusy ? 0.55f : 0.35f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(9.5f, juce::Font::bold));
        g.drawText(camLive || camBusy ? "Stop Cam" : "Attiva Cam",
                   camBtn.toNearestInt(), juce::Justification::centred);

        MiMOLookAndFeel::drawSketchBox(g, mirBtn, seed + 12,
                                       node.visualMirror ? visCol : MiMOLookAndFeel::paperBg,
                                       node.visualMirror ? 0.50f : 0.70f);
        g.drawText(node.visualMirror ? "Mirror ON" : "Mirror OFF",
                   mirBtn.toNearestInt(), juce::Justification::centred);
    }
    else if (isFolderDeckId(node.id))
    {
        const auto paths = getFilteredVisualPaths(node);
        const juce::String activePath = resolveFolderDeckClipPath(node);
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
        g.drawText(juce::String::fromUTF8("\xf0\x9f\x8e\xac ") + activeName + "  v",
                   dropBar.reduced(6.0f, 1.0f).toNearestInt(), juce::Justification::centredLeft, true);

        ScopeLockWidget::paint(g, scopeBar, node.scopeLock, activePath, visCol, seed + 20);

        mimo::visual::VisualPipelineSpec deckSpec;
        deckSpec.hasInputConnection = true;
        deckSpec.sourceKind = mimo::visual::VisualSourceKind::ClipImage;
        deckSpec.sourceImage = loadClipImageIfSupported(activePath);
        deckSpec.sourceMirror = node.visualMirror;
        deckSpec.sourceBypassed = node.isBypassed;
        if (!deckSpec.sourceImage.isValid())
        {
            deckSpec.sourceKind = mimo::visual::VisualSourceKind::GeneratorOnly;
            deckSpec.stages.push_back({ node.visualPresetIdx, 0.75f, findParamVal(node, "speed", 1.0f), 0.0f, node.visualMirror, false, 0.0f, false });
        }
        mimo::visual::VisualEffectProcessor::renderPipeline(g, thumbBox, deckSpec, frame, false);
    }
    else if (isIsfShaderId(node.id))
    {
        const auto presets = mimo::visual::VisualEffectProcessor::getEffectNames();
        const int pIdx = juce::jlimit(0, std::max(0, presets.size() - 1), node.visualPresetIdx);
        auto shaderSpec = resolveUpstreamPipeline(comp, node.id, true);
        const bool hasUpstreamSource = (shaderSpec.sourceKind == mimo::visual::VisualSourceKind::CameraFeed
                                     || shaderSpec.sourceKind == mimo::visual::VisualSourceKind::ClipImage);

        const juce::String fxLabel = presets.isEmpty() ? juce::String("FX") : presets[pIdx];
        const juce::String title = node.visualClipPath.isNotEmpty()
            ? juce::File(node.visualClipPath).getFileName()
            : (hasUpstreamSource ? ("FX su " + shaderSpec.sourceLabel) : ("Generativo: " + fxLabel));

        g.setColour(MiMOLookAndFeel::inkMuted);
        g.setFont(juce::Font(10.0f, juce::Font::plain));
        g.drawText(title, static_cast<int>(box.getX() + 26), static_cast<int>(box.getY() + 23),
                   static_cast<int>(box.getWidth() - 78), 14, juce::Justification::centredLeft, true);

        // Beat / Trigger LED indicator
        const float ledAlpha = juce::jlimit(0.18f, 1.0f, 0.18f + node.visualPulseValue * 0.82f);
        g.setColour(juce::Colour(0xFFFF7A18).withAlpha(ledAlpha));
        g.fillEllipse(box.getRight() - 40.0f, box.getY() + 12.0f, 9.0f, 9.0f);

        const juce::Rectangle<float> prevBtn(box.getX() + 14.0f, box.getY() + 44.0f, 20.0f, 20.0f);
        const float centerW = box.getWidth() - 28.0f - 20.0f - 20.0f - 48.0f - 9.0f;
        const juce::Rectangle<float> presetBtn(prevBtn.getRight() + 3.0f, box.getY() + 44.0f, centerW, 20.0f);
        const juce::Rectangle<float> nextBtn(presetBtn.getRight() + 3.0f, box.getY() + 44.0f, 20.0f, 20.0f);
        const juce::Rectangle<float> loadIsfBtn(nextBtn.getRight() + 3.0f, box.getY() + 44.0f, 48.0f, 20.0f);
        const juce::Rectangle<float> shaderBox(box.getX() + 14.0f, box.getY() + 69.0f, box.getWidth() - 28.0f, 64.0f);

        MiMOLookAndFeel::drawSketchBox(g, prevBtn, seed + 14, MiMOLookAndFeel::paperBg, 0.72f);
        MiMOLookAndFeel::drawSketchBox(g, presetBtn, seed + 15, visCol, 0.30f);
        MiMOLookAndFeel::drawSketchBox(g, nextBtn, seed + 17, MiMOLookAndFeel::paperBg, 0.72f);
        MiMOLookAndFeel::drawSketchBox(g, loadIsfBtn, seed + 16, MiMOLookAndFeel::paperBg, 0.72f);

        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(9.5f, juce::Font::bold));
        g.drawText("<", prevBtn.toNearestInt(), juce::Justification::centred);
        g.drawText(fxLabel + "  v", presetBtn.reduced(4.0f, 0.0f).toNearestInt(), juce::Justification::centred, true);
        g.drawText(">", nextBtn.toNearestInt(), juce::Justification::centred);
        g.drawText(".ISF", loadIsfBtn.toNearestInt(), juce::Justification::centred);

        mimo::visual::VisualEffectProcessor::renderPipeline(g, shaderBox, shaderSpec, frame, false);
        g.setColour(visCol.withAlpha(0.75f));
        g.drawRoundedRectangle(shaderBox, 5.0f, 1.0f);
    }
    else if (isBeatPulseId(node.id))
    {
        const auto modes = mimo::visual::VisualEffectProcessor::getPulseModeNames();
        const int mIdx = juce::jlimit(0, std::max(0, modes.size() - 1), node.visualPresetIdx);
        const juce::String modeLabel = modes.isEmpty() ? juce::String("Zoom Punch") : modes[mIdx];
        const float syncedBpm = mimo::visual::VisualLightEngine::instance().getNodeBpm(node.id, findParamVal(node, "bpm", 120.0f));

        g.setColour(MiMOLookAndFeel::inkMuted);
        g.setFont(juce::Font(10.0f, juce::Font::plain));
        g.drawText((node.visualAutoBeat ? ("Auto " + juce::String(juce::roundToInt(syncedBpm)) + " BPM") : juce::String("Solo Trigger IN"))
                       + " — " + modeLabel,
                   static_cast<int>(box.getX() + 26), static_cast<int>(box.getY() + 23),
                   static_cast<int>(box.getWidth() - 78), 14, juce::Justification::centredLeft, true);

        const float ledAlpha = juce::jlimit(0.18f, 1.0f, 0.18f + node.visualPulseValue * 0.82f);
        g.setColour(juce::Colour(0xFFFF7A18).withAlpha(ledAlpha));
        g.fillEllipse(box.getRight() - 40.0f, box.getY() + 12.0f, 9.0f, 9.0f);

        const juce::Rectangle<float> modeBtn(box.getX() + 14.0f, box.getY() + 44.0f, 128.0f, 20.0f);
        const juce::Rectangle<float> autoBtn(modeBtn.getRight() + 4.0f, box.getY() + 44.0f, 76.0f, 20.0f);
        const juce::Rectangle<float> tapBtn(autoBtn.getRight() + 4.0f, box.getY() + 44.0f, 60.0f, 20.0f);
        const juce::Rectangle<float> pulseBox(box.getX() + 14.0f, box.getY() + 69.0f, box.getWidth() - 28.0f, 64.0f);

        MiMOLookAndFeel::drawSketchBox(g, modeBtn, seed + 61, visCol, 0.30f);
        MiMOLookAndFeel::drawSketchBox(g, autoBtn, seed + 62,
                                       node.visualAutoBeat ? MiMOLookAndFeel::crayonMint : MiMOLookAndFeel::paperBg,
                                       node.visualAutoBeat ? 0.55f : 0.72f);
        MiMOLookAndFeel::drawSketchBox(g, tapBtn, seed + 63, juce::Colour(0xFFFF7A18),
                                       0.35f + node.visualPulseValue * 0.45f);

        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(9.5f, juce::Font::bold));
        g.drawText(modeLabel + " v", modeBtn.reduced(4.0f, 0.0f).toNearestInt(), juce::Justification::centred, true);
        g.drawText(node.visualAutoBeat ? "Auto ON" : "Auto OFF", autoBtn.toNearestInt(), juce::Justification::centred);
        g.drawText("PULSE!", tapBtn.toNearestInt(), juce::Justification::centred);

        auto pulseSpec = resolveUpstreamPipeline(comp, node.id, true);
        mimo::visual::VisualEffectProcessor::renderPipeline(g, pulseBox, pulseSpec, frame, false);
        g.setColour(juce::Colour(0xFFFF7A18).withAlpha(0.45f + node.visualPulseValue * 0.50f));
        g.drawRoundedRectangle(pulseBox, 5.0f, 1.2f);
    }
    else if (isStageOutId(node.id))
    {
        auto stageSpec = resolveUpstreamPipeline(comp, node.id, false);
        if (node.isBypassed)
            stageSpec.sourceBypassed = true;
        mimo::visual::StageOutputRouter::instance().updateProjectorPipeline(stageSpec);

        const bool isOpen = mimo::visual::StageOutputRouter::instance().isProjectorOpen();
        const juce::String sub = stageSpec.hasInputConnection
            ? ("IN: " + stageSpec.sourceLabel + (isOpen ? " (Proiettore ON)" : ""))
            : (isOpen ? juce::String("Proiettore ON (Nessun ingresso collegato)")
                      : juce::String("Collega Camera, Clip o Shader al pin VIS IN"));

        g.setColour(MiMOLookAndFeel::inkMuted);
        g.setFont(juce::Font(10.0f, juce::Font::plain));
        g.drawText(sub,
                   static_cast<int>(box.getX() + 26), static_cast<int>(box.getY() + 23),
                   static_cast<int>(box.getWidth() - 62), 14, juce::Justification::centredLeft, true);

        const juce::Rectangle<float> openBtn(box.getX() + 14.0f, box.getY() + 44.0f, 134.0f, 22.0f);
        const juce::Rectangle<float> fsBtn(openBtn.getRight() + 6.0f, box.getY() + 44.0f, 132.0f, 22.0f);
        const juce::Rectangle<float> miniBox(box.getX() + 14.0f, box.getY() + 72.0f, box.getWidth() - 28.0f, 158.0f);

        MiMOLookAndFeel::drawSketchBox(g, openBtn, seed + 30, isOpen ? visCol : MiMOLookAndFeel::paperBg, isOpen ? 0.55f : 0.72f);
        g.setColour(MiMOLookAndFeel::fountainInk);
        g.setFont(juce::Font(9.5f, juce::Font::bold));
        g.drawText(isOpen ? "Chiudi Finestra" : "Apri Proiettore", openBtn.toNearestInt(), juce::Justification::centred);

        MiMOLookAndFeel::drawSketchBox(g, fsBtn, seed + 31, visCol, 0.30f);
        g.drawText("Fullscreen F11", fsBtn.toNearestInt(), juce::Justification::centred);

        mimo::visual::VisualEffectProcessor::renderPipeline(g, miniBox, stageSpec, frame, false);
        g.setColour(visCol.withAlpha(0.75f));
        g.drawRoundedRectangle(miniBox, 5.0f, 1.0f);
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
        const juce::Rectangle<float> srcBtn(box.getX() + 14.0f, box.getY() + 44.0f, box.getWidth() - 28.0f, 20.0f);
        const juce::Rectangle<float> camBtn(box.getX() + 14.0f, box.getY() + 196.0f, 132.0f, 24.0f);
        const juce::Rectangle<float> mirBtn(camBtn.getRight() + 8.0f, box.getY() + 196.0f, 132.0f, 24.0f);

        if (srcBtn.contains(worldPt))
        {
            const auto devNames = mimo::visual::VisualCameraInput::getAvailableCameraNames();
            juce::PopupMenu menu;
            menu.addItem(100, "Condivisa con MiMO Eye (Default)", true, node.visualCameraDeviceIdx < 0);
            for (int i = 0; i < devNames.size(); ++i)
                menu.addItem(200 + i, devNames[i], true, node.visualCameraDeviceIdx == i);

            const juce::String targetId = node.id;
            const int eyeCamIdx = comp.cameraDeviceIndex.load();
            menu.showMenuAsync(juce::PopupMenu::Options(), [&comp, targetId, eyeCamIdx](int choice)
            {
                if (choice == 0)
                    return;
                const int chosenIdx = (choice == 100) ? -1 : (choice - 200);
                for (auto& n : comp.nodes)
                {
                    if (n.id == targetId)
                    {
                        n.visualCameraDeviceIdx = chosenIdx;
                        if (chosenIdx >= 0 && chosenIdx != eyeCamIdx)
                            mimo::visual::VisualCameraInput::instance().selectAndStart(chosenIdx);
                        else
                            mimo::visual::VisualCameraInput::instance().stop();
                        comp.repaint();
                        break;
                    }
                }
            });
            return true;
        }
        if (camBtn.contains(worldPt))
        {
            const bool useDedicated = (node.visualCameraDeviceIdx >= 0
                                       && node.visualCameraDeviceIdx != comp.cameraDeviceIndex.load());
            if (useDedicated)
            {
                auto& vci = mimo::visual::VisualCameraInput::instance();
                if (vci.isActive())
                    vci.stop();
                else
                    vci.selectAndStart(node.visualCameraDeviceIdx);
            }
            else
            {
                const bool active = comp.isCameraRecording || getWebcamSnapshot(comp).isValid();
                if (active)
                    comp.stopRealCamera();
                else
                    comp.startRealCamera();
            }
            comp.repaint();
            return true;
        }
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
        const juce::String activePath = resolveFolderDeckClipPath(node);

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
        const juce::Rectangle<float> prevBtn(box.getX() + 14.0f, box.getY() + 44.0f, 20.0f, 20.0f);
        const float centerW = box.getWidth() - 28.0f - 20.0f - 20.0f - 48.0f - 9.0f;
        const juce::Rectangle<float> presetBtn(prevBtn.getRight() + 3.0f, box.getY() + 44.0f, centerW, 20.0f);
        const juce::Rectangle<float> nextBtn(presetBtn.getRight() + 3.0f, box.getY() + 44.0f, 20.0f, 20.0f);
        const juce::Rectangle<float> loadIsfBtn(nextBtn.getRight() + 3.0f, box.getY() + 44.0f, 48.0f, 20.0f);

        const auto presets = mimo::visual::VisualEffectProcessor::getEffectNames();
        const int cnt = std::max(1, presets.size());

        if (prevBtn.contains(worldPt))
        {
            node.visualPresetIdx = (node.visualPresetIdx - 1 + cnt) % cnt;
            node.visualClipPath.clear();
            comp.repaint();
            return true;
        }
        if (nextBtn.contains(worldPt))
        {
            node.visualPresetIdx = (node.visualPresetIdx + 1) % cnt;
            node.visualClipPath.clear();
            comp.repaint();
            return true;
        }
        if (presetBtn.contains(worldPt))
        {
            juce::PopupMenu menu;
            for (int i = 0; i < presets.size(); ++i)
                menu.addItem(100 + i, presets[i], true, i == node.visualPresetIdx);
            const juce::String targetId = node.id;
            menu.showMenuAsync(juce::PopupMenu::Options(), [&comp, targetId, cnt](int choice)
            {
                const int picked = choice - 100;
                if (picked < 0 || picked >= cnt)
                    return;
                for (auto& n : comp.nodes)
                {
                    if (n.id == targetId)
                    {
                        n.visualPresetIdx = picked;
                        n.visualClipPath.clear();
                        syncStageProjectorFromGraph(comp);
                        comp.repaint();
                        break;
                    }
                }
            });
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

    if (isBeatPulseId(node.id))
    {
        const juce::Rectangle<float> modeBtn(box.getX() + 14.0f, box.getY() + 44.0f, 128.0f, 20.0f);
        const juce::Rectangle<float> autoBtn(modeBtn.getRight() + 4.0f, box.getY() + 44.0f, 76.0f, 20.0f);
        const juce::Rectangle<float> tapBtn(autoBtn.getRight() + 4.0f, box.getY() + 44.0f, 60.0f, 20.0f);

        if (modeBtn.contains(worldPt))
        {
            const auto modes = mimo::visual::VisualEffectProcessor::getPulseModeNames();
            juce::PopupMenu menu;
            for (int i = 0; i < modes.size(); ++i)
                menu.addItem(100 + i, modes[i], true, i == node.visualPresetIdx);
            const juce::String targetId = node.id;
            menu.showMenuAsync(juce::PopupMenu::Options(), [&comp, targetId, modes](int choice)
            {
                const int picked = choice - 100;
                if (picked < 0 || picked >= modes.size())
                    return;
                for (auto& n : comp.nodes)
                    if (n.id == targetId) { n.visualPresetIdx = picked; syncStageProjectorFromGraph(comp); comp.repaint(); break; }
            });
            return true;
        }
        if (autoBtn.contains(worldPt))
        {
            node.visualAutoBeat = !node.visualAutoBeat;
            node.visualLastBeatMs = juce::Time::getMillisecondCounterHiRes();
            comp.repaint();
            return true;
        }
        if (tapBtn.contains(worldPt))
        {
            mimo::visual::VisualLightEngine::instance().pushNodeTrigger(node.id, 1.0f);
            node.visualPulseValue = 1.0f;
            syncStageProjectorFromGraph(comp);
            comp.repaint();
            return true;
        }
        return false;
    }

    if (isStageOutId(node.id))
    {
        const juce::Rectangle<float> openBtn(box.getX() + 14.0f, box.getY() + 44.0f, 134.0f, 22.0f);
        const juce::Rectangle<float> fsBtn(openBtn.getRight() + 6.0f, box.getY() + 44.0f, 132.0f, 22.0f);
        if (openBtn.contains(worldPt))
        {
            syncStageProjectorFromGraph(comp);
            if (mimo::visual::StageOutputRouter::instance().isProjectorOpen())
                mimo::visual::StageOutputRouter::instance().closeProjector();
            else
                mimo::visual::StageOutputRouter::instance().openOrFocusProjector();
            comp.repaint();
            return true;
        }
        if (fsBtn.contains(worldPt))
        {
            syncStageProjectorFromGraph(comp);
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
