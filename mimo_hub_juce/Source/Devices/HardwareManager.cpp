#include "HardwareManager.h"
#include "MimoLightProcessor.h"
#include "../GUI/MainComponent.h"
#include "../GUI/MiMOEyeDrawer.h"
#include <algorithm>
#include <cmath>

namespace mimo
{

void HardwareManager::processWebcamImage(MainComponent& comp, const juce::Image& image)
{
    if (!image.isValid())
        return;

    const int srcW = image.getWidth();
    const int srcH = image.getHeight();
    if (srcW <= 0 || srcH <= 0)
        return;

    // Misura FPS reali di cattura hardware (EMA leggera)
    const juce::int64 nowCapMs = juce::Time::currentTimeMillis();
    const juce::int64 prevCapMs = comp.lastCameraFrameMs.exchange(nowCapMs, std::memory_order_relaxed);
    if (prevCapMs > 0 && nowCapMs > prevCapMs)
    {
        const float dtMs = static_cast<float>(nowCapMs - prevCapMs);
        if (dtMs >= 4.0f && dtMs <= 500.0f)
        {
            const float instFps = 1000.0f / dtMs;
            const float prevFps = comp.cameraCaptureFps.load(std::memory_order_relaxed);
            const float emaFps = (prevFps > 0.5f) ? (prevFps * 0.85f + instFps * 0.15f) : instFps;
            comp.cameraCaptureFps.store(emaFps, std::memory_order_relaxed);
        }
    }

    auto makeScaledMirrored = [&](int maxEdge, juce::Graphics::ResamplingQuality q) -> juce::Image
    {
        int tw = srcW;
        int th = srcH;
        if (srcW >= srcH)
        {
            tw = std::min(srcW, maxEdge);
            th = std::max(1, (tw * srcH) / srcW);
        }
        else
        {
            th = std::min(srcH, maxEdge);
            tw = std::max(1, (th * srcW) / srcH);
        }
        tw = std::max(64, tw);
        th = std::max(64, th);

        juce::Image out(juce::Image::RGB, tw, th, false);
        juce::Graphics mg(out);
        mg.setImageResamplingQuality(q);
        if (comp.cameraMirror)
        {
            const float sx = -static_cast<float>(tw) / static_cast<float>(srcW);
            const float sy = static_cast<float>(th) / static_cast<float>(srcH);
            mg.drawImageTransformed(image, juce::AffineTransform::scale(sx, sy).translated(static_cast<float>(tw), 0.0f));
        }
        else
        {
            mg.drawImageWithin(image, 0, 0, tw, th, juce::RectanglePlacement::centred);
        }
        return out;
    };

    // Dual-Stream leggero: HD solo quando Full Monitor o Vision Studio sono aperti
    const int aiMaxEdge = comp.visionFastRes ? 480 : 640;
    const bool needHdPreview = comp.visionFullMonitorOpen || comp.eyeDrawerOpen;
    const juce::Image analysisFrame = makeScaledMirrored(aiMaxEdge, juce::Graphics::lowResamplingQuality);
    const juce::Image previewFrame = needHdPreview
        ? makeScaledMirrored(comp.visionFullMonitorOpen ? 1280 : 960, juce::Graphics::lowResamplingQuality)
        : analysisFrame;

    // 2. Pubblica il fotogramma alla GUI
    {
        const juce::ScopedLock sl(comp.cameraLock);
        comp.latestWebcamImage = previewFrame;
        comp.cameraFrameCounter.fetch_add(1);
        comp.hasNewWebcamFrame.store(true);
        comp.cameraState.store(static_cast<int>(HwState::Running));
        comp.cameraStatusText = "Attiva: " + getCameraDeviceLabel(comp);
    }

    // 3. Correzione Luce AI unificata (C++ LUT) applicata SOLO a una COPIA per l'AI (zero impatto su preview e Stage!)
    if (comp.eyeServer != nullptr)
    {
        static LightStats sEmaLight;
        const LightStats curStats = measureLightStats(analysisFrame);
        updateLightStatsEma(sEmaLight, curStats, 0.12f);
        const LightLutResult lut = buildLightLut(
            sEmaLight,
            comp.eyeServer->isLightAutoMode(),
            comp.eyeServer->getLightGamma(),
            comp.eyeServer->getLightClahe(),
            comp.eyeServer->getLightWbNeutralize());
        juce::Image aiFrame = lut.active ? analysisFrame.createCopy() : analysisFrame;
        if (lut.active)
            applyLightLutInPlace(aiFrame, lut);

        syncVisionConfig(comp);
        comp.eyeServer->pushVideoFrameForAnalysis(aiFrame);
    }

    // 4. Telemetria ottica leggera (Motion/Light) — nessun fallback pelle falsa!
    juce::Image small = analysisFrame.rescaled(160, 90, juce::Graphics::lowResamplingQuality);
    float totalBrightness = 0.0f;
    float motionDiff = 0.0f;
    float weightedX = 0.0f;
    float weightedY = 0.0f;
    float motionWeightTotal = 0.0f;

    const int w = small.getWidth();
    const int h = small.getHeight();
    const float invW = 1.0f / static_cast<float>(std::max(1, w));
    const float invH = 1.0f / static_cast<float>(std::max(1, h));

    juce::Image::BitmapData currentBmp(small, juce::Image::BitmapData::readOnly);
    const bool hasPrev = (comp.prevWebcamImage.isValid() && comp.prevWebcamImage.getWidth() == w && comp.prevWebcamImage.getHeight() == h);
    std::unique_ptr<juce::Image::BitmapData> prevBmpPtr;
    if (hasPrev)
        prevBmpPtr = std::make_unique<juce::Image::BitmapData>(comp.prevWebcamImage, juce::Image::BitmapData::readOnly);

    for (int y = 0; y < h; y += 2)
    {
        for (int x = 0; x < w; x += 2)
        {
            const auto cCurr = currentBmp.getPixelColour(x, y);
            const float bCurr = cCurr.getBrightness();
            totalBrightness += bCurr;

            if (prevBmpPtr != nullptr)
            {
                const auto cPrev = prevBmpPtr->getPixelColour(x, y);
                const float d = std::abs(bCurr - cPrev.getBrightness());
                if (d > 0.045f)
                {
                    motionDiff += d;
                    weightedX += static_cast<float>(x) * d;
                    weightedY += static_cast<float>(y) * d;
                    motionWeightTotal += d;
                }
            }
        }
    }

    const float sampleCount = static_cast<float>((w / 2) * (h / 2));
    comp.realCameraBrightness.store(sampleCount > 0.0f ? (totalBrightness / sampleCount) : 0.0f);
    const float normMotion = juce::jlimit(0.0f, 1.0f, (sampleCount > 0.0f ? (motionDiff / sampleCount) : 0.0f) * 12.0f * comp.cameraSensitivity);
    comp.realCameraMotion.store(normMotion);

    if (motionWeightTotal > 0.01f)
    {
        const float cx = (weightedX / motionWeightTotal) * invW;
        const float cy = (weightedY / motionWeightTotal) * invH;
        comp.realCameraCentroidX.store(cx * 2.0f - 1.0f);
        comp.realCameraCentroidY.store(cy * 2.0f - 1.0f);
    }

    comp.prevWebcamImage = small;
}

void HardwareManager::updateHardwareDeviceStates(MainComponent& comp)
{
    const bool micConsumerInCanvas = std::any_of(comp.nodes.begin(), comp.nodes.end(), [](const CanvasNode& n) {
        return n.id.startsWithIgnoreCase("buddy-vocal-sketch")
            || n.id.startsWithIgnoreCase("ins-single-sampler")
            || n.id.startsWithIgnoreCase("ins-beat-slicer")
            || n.id.startsWithIgnoreCase("ins-granular-cloud")
            || n.id.startsWithIgnoreCase("inst-vocal-track");
    });
    const bool micInCanvasNow = comp.isMicInCanvas();
    comp.micInCanvasAtomic.store(micInCanvasNow, std::memory_order_release);
    comp.micConsumerPresentAtomic.store(micConsumerInCanvas, std::memory_order_release);

    const bool micInCanvas = micInCanvasNow
                          || comp.samplerRecordingActive.load(std::memory_order_relaxed)
                          || comp.audioStudioModalOpen
                          || micConsumerInCanvas;
    const bool cameraInCanvas = comp.isCameraInCanvas();

    if (micInCanvas && !comp.isMicRecording)
        startRealMicrophone(comp);
    else if (!micInCanvas && comp.isMicRecording)
        stopRealMicrophone(comp);

    if (cameraInCanvas && !comp.isCameraRecording)
        startRealCamera(comp);
    else if (!cameraInCanvas && comp.isCameraRecording)
        stopRealCamera(comp);

    if (cameraInCanvas)
        syncVisionConfig(comp);
}

void HardwareManager::startRealMicrophone(MainComponent& comp)
{
    comp.isMicRecording = true;
    setMicStatus(comp, HwState::Starting, "Avvio microfono...");
    if (comp.micWorker != nullptr)
        comp.micWorker->setWanted(true);
}

void HardwareManager::stopRealMicrophone(MainComponent& comp)
{
    comp.isMicRecording = false;
    if (comp.micWorker != nullptr)
        comp.micWorker->setWanted(false);
}

void HardwareManager::cycleMicDevice(MainComponent& comp)
{
    juce::StringArray list;
    {
        const juce::ScopedLock sl(comp.micInfoLock);
        list = comp.micDeviceList;
    }
    if (list.isEmpty())
    {
        if (comp.micWorker != nullptr && comp.isMicRecording)
            comp.micWorker->requestReopen();
        return;
    }

    const int nextIdx = (std::max(0, comp.micDeviceIndex.load()) + 1) % list.size();
    comp.micDeviceIndex.store(nextIdx);
    comp.preferredMicName = list[nextIdx];
    {
        const juce::ScopedLock sl(comp.micInfoLock);
        comp.micDeviceName = list[nextIdx];
    }
    if (comp.micWorker != nullptr && comp.isMicRecording)
        comp.micWorker->requestReopen();
    comp.repaint();
}

void HardwareManager::setMicStatus(MainComponent& comp, HwState st, const juce::String& text)
{
    {
        const juce::ScopedLock sl(comp.micInfoLock);
        comp.micStatusText = text;
    }
    comp.micStateAtomic.store(static_cast<int>(st));
}

juce::String HardwareManager::getMicStatusText(const MainComponent& comp)
{
    const juce::ScopedLock sl(comp.micInfoLock);
    return comp.micStatusText.isNotEmpty() ? comp.micStatusText : juce::String("In ascolto");
}

juce::String HardwareManager::getMicDeviceLabel(const MainComponent& comp)
{
    const juce::ScopedLock sl(comp.micInfoLock);
    if (comp.micDeviceName.isNotEmpty())
        return comp.micDeviceName;
    if (comp.micDeviceList.size() > 0)
        return comp.micDeviceList[juce::jlimit(0, comp.micDeviceList.size() - 1, std::max(0, comp.micDeviceIndex.load()))];
    return "Microfono predefinito";
}

void HardwareManager::startRealCamera(MainComponent& comp)
{
    comp.isCameraRecording = true;
    const juce::String label = getCameraDeviceLabel(comp);
    setCameraStatus(comp, HwState::Starting, "Avvio videocamera: " + label);
    syncVisionConfig(comp);
    if (comp.eyeServer != nullptr && comp.eyeServer->getWorkerState() == MiMOEyeServer::WorkerState::Error)
        comp.eyeServer->restartWorker();
    if (comp.cameraWorker != nullptr)
    {
        comp.cameraWorker->setWanted(true);
        comp.cameraWorker->requestReopen();
    }
}

void HardwareManager::stopRealCamera(MainComponent& comp)
{
    comp.isCameraRecording = false;
    if (comp.cameraWorker != nullptr)
        comp.cameraWorker->setWanted(false);
    if (comp.eyeServer != nullptr)
        comp.eyeServer->clearTrackingStates();
    comp.latestEyeState = mimo::HandTrackingState{};
    comp.latestFaceState = mimo::FaceTrackingState{};
}

void HardwareManager::refreshCameraDevices(MainComponent& comp)
{
    if (comp.cameraWorker != nullptr)
        comp.cameraWorker->requestRefreshDevices();
}

void HardwareManager::cycleCameraDevice(MainComponent& comp)
{
    juce::StringArray list;
    {
        const juce::ScopedLock sl(comp.cameraInfoLock);
        list = comp.cameraDeviceList;
    }
    if (list.isEmpty())
    {
        refreshCameraDevices(comp);
        return;
    }
    if (list.size() == 1)
    {
        selectVideoSource(comp, 0, list[0]);
        return;
    }

    const int nextIdx = (std::max(0, comp.cameraDeviceIndex.load()) + 1) % list.size();
    selectVideoSource(comp, nextIdx, list[nextIdx]);
}

void HardwareManager::setCameraStatus(MainComponent& comp, HwState st, const juce::String& text)
{
    {
        const juce::ScopedLock sl(comp.cameraInfoLock);
        comp.cameraStatusText = text;
    }
    comp.cameraState.store(static_cast<int>(st));
}

juce::String HardwareManager::getCameraStatusText(const MainComponent& comp)
{
    const juce::ScopedLock sl(comp.cameraInfoLock);
    return comp.cameraStatusText.isNotEmpty() ? comp.cameraStatusText : juce::String("Avvio videocamera...");
}

juce::String HardwareManager::getCameraDeviceLabel(const MainComponent& comp)
{
    const juce::ScopedLock sl(comp.cameraInfoLock);
    juce::String name = comp.cameraDeviceName;
    if (name.isEmpty() && comp.cameraDeviceList.size() > 0)
        name = comp.cameraDeviceList[juce::jlimit(0, comp.cameraDeviceList.size() - 1, std::max(0, comp.cameraDeviceIndex.load()))];
    if (name.isEmpty())
    {
        if (comp.preferredCameraName.isNotEmpty())
            return comp.preferredCameraName;
        return "Auto (Camo / Webcam)";
    }

    if (name.containsIgnoreCase("camo"))
        return "Camo (Smartphone)";
    if (name.containsIgnoreCase("phone link") || name.containsIgnoreCase("collegamento"))
        return "Phone Link (Win11)";
    if (name.containsIgnoreCase("hp") || name.containsIgnoreCase("wide vision") || name.containsIgnoreCase("nvidia"))
        return "HP Wide Vision (PC)";
    return name;
}

static juce::String formatCameraFriendlyLabel(const juce::String& rawName)
{
    if (rawName.containsIgnoreCase("camo"))
        return "Camo - Smartphone USB/Wi-Fi (" + rawName + ")";
    if (rawName.containsIgnoreCase("phone link") || rawName.containsIgnoreCase("collegamento"))
        return "Collegamento al telefono Win11 (" + rawName + ")";
    if (rawName.containsIgnoreCase("droidcam") || rawName.containsIgnoreCase("iriun"))
        return "Smartphone Virtual Cam (" + rawName + ")";
    if (rawName.containsIgnoreCase("hp") || rawName.containsIgnoreCase("wide vision"))
        return rawName + " (Webcam PC)";
    return rawName;
}

std::vector<VideoSourceItem> HardwareManager::getVideoSourceItems(const MainComponent& comp)
{
    std::vector<VideoSourceItem> items;

    juce::StringArray devList;
    {
        const juce::ScopedLock sl(comp.cameraInfoLock);
        devList = comp.cameraDeviceList;
    }
    if (devList.isEmpty())
        devList = juce::CameraDevice::getAvailableDevices();

    items.push_back({ "Auto (Camo / Webcam migliore)", {}, -1, false });

    std::vector<int> sortedIndices;
    sortedIndices.reserve(static_cast<size_t>(devList.size()));
    for (int i = 0; i < devList.size(); ++i)
        sortedIndices.push_back(i);

    std::sort(sortedIndices.begin(), sortedIndices.end(), [&](int a, int b)
    {
        return scoreCameraDeviceName(devList[a]) > scoreCameraDeviceName(devList[b]);
    });

    for (int idx : sortedIndices)
    {
        const auto& rawName = devList[idx];
        const bool isPhoneVirtual = rawName.containsIgnoreCase("camo")
                                 || rawName.containsIgnoreCase("phone link")
                                 || rawName.containsIgnoreCase("collegamento")
                                 || rawName.containsIgnoreCase("droidcam")
                                 || rawName.containsIgnoreCase("iriun");
        items.push_back({ formatCameraFriendlyLabel(rawName), rawName, idx, isPhoneVirtual });
    }

    return items;
}

void HardwareManager::selectVideoSource(MainComponent& comp, int pcDeviceIdx, const juce::String& pcDeviceName)
{
    {
        const juce::ScopedLock sl(comp.cameraLock);
        comp.latestWebcamImage = juce::Image();
        comp.prevWebcamImage = juce::Image();
        comp.hasNewWebcamFrame.store(false);
    }

    comp.latestEyeState = mimo::HandTrackingState{};
    comp.latestFaceState = mimo::FaceTrackingState{};

    comp.cameraDeviceIndex.store(pcDeviceIdx);
    comp.preferredCameraName = (pcDeviceIdx >= 0) ? pcDeviceName : juce::String();

    {
        const juce::ScopedLock sl(comp.cameraInfoLock);
        comp.cameraDeviceName = (pcDeviceIdx >= 0 && pcDeviceName.isNotEmpty()) ? pcDeviceName : juce::String();
    }

    if (comp.isCameraInCanvas())
    {
        comp.isCameraRecording = true;
        if (comp.cameraWorker != nullptr)
        {
            comp.cameraWorker->setWanted(true);
            comp.cameraWorker->requestReopen();
        }
        const juce::String label = getCameraDeviceLabel(comp);
        setCameraStatus(comp, HwState::Starting, "Avvio videocamera: " + label);
    }

    comp.saveSettings();
    comp.repaint();
}

juce::StringArray HardwareManager::getCameraDropdownOptions(MainComponent& comp)
{
    const auto items = getVideoSourceItems(comp);
    juce::StringArray opts;
    for (const auto& it : items)
        opts.add(it.label);
    return opts;
}

juce::StringArray HardwareManager::getMicDropdownOptions(const MainComponent& comp)
{
    juce::StringArray opts;
    {
        const juce::ScopedLock sl(comp.micInfoLock);
        opts = comp.micDeviceList;
    }
    if (opts.isEmpty())
        opts.add("Microfono Integrato PC");
    return opts;
}

void HardwareManager::syncVisionConfig(MainComponent& comp)
{
    if (comp.eyeServer == nullptr)
        return;

    const bool needHands = comp.isAnyHandModuleInCanvas();
    const bool needFace  = comp.isAnyFaceModuleInCanvas();
    const bool needBody  = comp.isAnyBodyModuleInCanvas();
    const bool needCrowd = comp.isAnyCrowdModuleInCanvas();

    const bool hasSocial = std::any_of(comp.nodes.begin(), comp.nodes.end(),
                                       [](const CanvasNode& n) { return n.id == "hw-gest-social"; });

    int wiredMask = 0;
    for (const auto& c : comp.cables)
    {
        if (c.sourceNodeId == "hw-eye" || c.sourceNodeId == "hw-webcam" || c.sourceNodeId.startsWithIgnoreCase("hw-eye"))
        {
            if (c.sourcePinId.startsWith("mod:dx_") || c.sourcePinId == "mod:x" || c.sourcePinId == "mod:y"
                || c.sourcePinId == "mod:z" || c.sourcePinId == "mod:fist" || c.sourcePinId == "mod:tilt"
                || c.sourcePinId.startsWith("trigger:dx_"))
                wiredMask |= 1;
            else if (c.sourcePinId.startsWith("mod:sx_") || c.sourcePinId.startsWith("trigger:sx_"))
                wiredMask |= 2;
        }
    }

    comp.eyeServer->setVisionConfig(needHands, needFace, needBody, comp.cameraMirror, comp.eyeInvertSides, comp.eyePinchSensitivity, needCrowd);
    comp.eyeServer->setSocialMultiPerson(hasSocial);
    comp.eyeServer->setSpatialZoneMode(comp.eyeSpatialZoneMode);
    comp.eyeServer->setWiredHandsMask(wiredMask);
    comp.eyeServer->setHandFilter(comp.eyeHandFilter);
    comp.eyeServer->setPinchTriggerEnabled(comp.eyeGesturePinchTrig);
}

void HardwareManager::syncEyeNodeOutputsWithDetailSettings(MainComponent& comp)
{
    syncVisionConfig(comp);

    for (auto& n : comp.nodes)
    {
        if (n.isIntegratedCamera || n.id == "hw-webcam" || n.id == "hw-eye")
        {
            MiMOEyeDrawer::syncEyeNodeOutputsWithDetailSettings(n, comp.eyePhalanxDetail, comp.eyeHandFilter,
                                                               comp.eyeGesturePos3D, comp.eyeGestureFistTilt,
                                                               comp.eyeGestureFingerFlex, comp.eyeGesturePinchTrig);
        }
    }
}

} // namespace mimo
