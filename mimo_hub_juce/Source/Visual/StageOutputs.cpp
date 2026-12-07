#include "StageOutputs.h"
#include "IsfShaderParser.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace mimo::visual
{

// =============================================================================
// WledUdpSender (Protocollo DRGB: [0x02, timeout=2] + N*3 RGB)
// =============================================================================
WledUdpSender::WledUdpSender()
{
    socket.bindToPort(0);
}

void WledUdpSender::sendFrame(const juce::String& targetIp, const VisualOutputFrame& frame, int numLeds)
{
    const juce::String ip = targetIp.trim();
    if (ip.isEmpty())
        return;

    const int count = juce::jlimit(1, 240, numLeds);
    uint8_t packet[2 + 240 * 3] {};
    packet[0] = 0x02; // DRGB
    packet[1] = 0x02; // 2s timeout before fallback

    const uint8_t baseR = static_cast<uint8_t>(juce::jlimit(0, 255, juce::roundToInt(frame.r * frame.brightness * 255.0f)));
    const uint8_t baseG = static_cast<uint8_t>(juce::jlimit(0, 255, juce::roundToInt(frame.g * frame.brightness * 255.0f)));
    const uint8_t baseB = static_cast<uint8_t>(juce::jlimit(0, 255, juce::roundToInt(frame.b * frame.brightness * 255.0f)));

    for (int i = 0; i < count; ++i)
    {
        const float wave = 0.65f + 0.35f * std::sin(frame.shaderTime * 4.0f + static_cast<float>(i) * 0.25f);
        const int off = 2 + i * 3;
        packet[off + 0] = static_cast<uint8_t>(juce::jlimit(0, 255, juce::roundToInt(static_cast<float>(baseR) * wave)));
        packet[off + 1] = static_cast<uint8_t>(juce::jlimit(0, 255, juce::roundToInt(static_cast<float>(baseG) * wave)));
        packet[off + 2] = static_cast<uint8_t>(juce::jlimit(0, 255, juce::roundToInt(static_cast<float>(baseB) * wave)));
    }

    socket.write(ip, 21324, packet, 2 + count * 3);
}

// =============================================================================
// ArtNetDmxSender (Port 6454, OpOutput = 0x5000, 512 ch)
// =============================================================================
ArtNetDmxSender::ArtNetDmxSender()
{
    socket.bindToPort(0);
    socket.setEnablePortReuse(true);
}

void ArtNetDmxSender::sendDmxFrame(const juce::String& targetIp, int universe, const VisualOutputFrame& frame, float dimmer)
{
    const juce::String ip = targetIp.trim().isNotEmpty() ? targetIp.trim() : juce::String("255.255.255.255");
    uint8_t pkt[18 + 512] {};

    std::memcpy(pkt, "Art-Net\0", 8);
    pkt[8] = 0x00; // OpCode 0x5000 low byte
    pkt[9] = 0x50; // OpCode 0x5000 high byte
    pkt[10] = 0x00; // ProtVer Hi
    pkt[11] = 0x0E; // ProtVer Lo (14)
    pkt[12] = sequenceCounter++;
    if (sequenceCounter == 0) sequenceCounter = 1;
    pkt[13] = 0x00; // Physical
    pkt[14] = static_cast<uint8_t>(universe & 0xFF);
    pkt[15] = static_cast<uint8_t>((universe >> 8) & 0x7F);
    pkt[16] = 0x02; // Length Hi (512)
    pkt[17] = 0x00; // Length Lo

    const float dim = juce::jlimit(0.0f, 1.0f, dimmer);
    pkt[18] = static_cast<uint8_t>(juce::jlimit(0, 255, juce::roundToInt(frame.brightness * dim * 255.0f)));
    pkt[19] = static_cast<uint8_t>(juce::jlimit(0, 255, juce::roundToInt(frame.r * dim * 255.0f)));
    pkt[20] = static_cast<uint8_t>(juce::jlimit(0, 255, juce::roundToInt(frame.g * dim * 255.0f)));
    pkt[21] = static_cast<uint8_t>(juce::jlimit(0, 255, juce::roundToInt(frame.b * dim * 255.0f)));
    pkt[22] = frame.strobe ? 255 : 0;
    pkt[23] = static_cast<uint8_t>(juce::jlimit(0, 255, juce::roundToInt(frame.energy * 255.0f)));

    socket.write(ip, 6454, pkt, static_cast<int>(sizeof(pkt)));
}

// =============================================================================
// StageProjectorWindow
// =============================================================================
class StageProjectorWindow::ContentView : public juce::Component,
                                          private juce::Timer
{
public:
    ContentView()
    {
        setWantsKeyboardFocus(true);
        startTimerHz(60);
    }
    ~ContentView() override { stopTimer(); }

    void setPipelineSpec(const VisualPipelineSpec& spec)
    {
        pipelineSpec = spec;
    }

    void setPreset(int idx, float intens, float spd, float hueS, bool mir) noexcept
    {
        pipelineSpec.hasInputConnection = true;
        pipelineSpec.sourceKind = VisualSourceKind::GeneratorOnly;
        pipelineSpec.stages.clear();
        pipelineSpec.stages.push_back({ idx, intens, spd, hueS, mir, false });
    }

    void setWebcamImage(const juce::Image& img)
    {
        if (img.isValid())
        {
            pipelineSpec.hasInputConnection = true;
            pipelineSpec.sourceKind = VisualSourceKind::CameraFeed;
            pipelineSpec.sourceImage = img;
        }
    }

    void setHook(std::function<void(const juce::Image&)> cb) { externalHook = std::move(cb); }

    void paint(juce::Graphics& g) override
    {
        const auto bounds = getLocalBounds().toFloat();
        g.fillAll(juce::Colours::black);

        const auto frame = VisualLightEngine::instance().getLatestFrame();
        VisualEffectProcessor::renderPipeline(g, bounds, pipelineSpec, frame, true);

        if (externalHook)
        {
            juce::Image snapshot(juce::Image::RGB, std::max(1, getWidth() / 4), std::max(1, getHeight() / 4), true);
            juce::Graphics sg(snapshot);
            VisualEffectProcessor::renderPipeline(sg, snapshot.getBounds().toFloat(), pipelineSpec, frame, false);
            externalHook(snapshot);
        }
    }

private:
    void timerCallback() override { repaint(); }

    VisualPipelineSpec pipelineSpec;
    std::function<void(const juce::Image&)> externalHook;
};

StageProjectorWindow::StageProjectorWindow()
    : juce::DocumentWindow("MiMO Stage Projector Out", juce::Colours::black, juce::DocumentWindow::allButtons)
{
    setUsingNativeTitleBar(true);
    setResizable(true, false);
    contentView = std::make_unique<ContentView>();
    setContentNonOwned(contentView.get(), false);
    centreWithSize(960, 540);
    setVisible(true);
}

StageProjectorWindow::~StageProjectorWindow()
{
    clearContentComponent();
}

void StageProjectorWindow::closeButtonPressed()
{
    setVisible(false);
}

bool StageProjectorWindow::keyPressed(const juce::KeyPress& key)
{
    if (key == juce::KeyPress::F11Key || key == juce::KeyPress::escapeKey)
    {
        if (key == juce::KeyPress::escapeKey && !isFullScreen())
            return false;
        toggleFullscreenMode();
        return true;
    }
    return false;
}

void StageProjectorWindow::toggleFullscreenMode()
{
    setFullScreen(!isFullScreen());
}

void StageProjectorWindow::setPipelineSpec(const VisualPipelineSpec& spec)
{
    if (contentView != nullptr)
        contentView->setPipelineSpec(spec);
}

void StageProjectorWindow::setActivePreset(int presetIdx, float intensity, float speed, float hueShift, bool mirror)
{
    if (contentView != nullptr)
        contentView->setPreset(presetIdx, intensity, speed, hueShift, mirror);
}

void StageProjectorWindow::setWebcamFallbackImage(const juce::Image& img)
{
    if (contentView != nullptr)
        contentView->setWebcamImage(img);
}

void StageProjectorWindow::setExternalFrameHook(std::function<void(const juce::Image&)> hook)
{
    if (contentView != nullptr)
        contentView->setHook(std::move(hook));
}

// =============================================================================
// StageOutputRouter
// =============================================================================
StageOutputRouter& StageOutputRouter::instance()
{
    static StageOutputRouter router;
    return router;
}

StageOutputRouter::StageOutputRouter()
{
    VisualLightEngine::instance().setOutputListener(463, [this](const VisualOutputFrame& f) { onVisualFrame(f); });
}

void StageOutputRouter::openOrFocusProjector()
{
    if (projectorWindow == nullptr)
        projectorWindow = std::make_unique<StageProjectorWindow>();
    projectorWindow->setPipelineSpec(latestPipelineSpec);
    projectorWindow->setVisible(true);
    projectorWindow->toFront(true);
}

void StageOutputRouter::toggleProjectorFullscreen()
{
    openOrFocusProjector();
    if (projectorWindow != nullptr)
        projectorWindow->toggleFullscreenMode();
}

void StageOutputRouter::closeProjector()
{
    projectorWindow.reset();
}

bool StageOutputRouter::isProjectorOpen() const noexcept
{
    return projectorWindow != nullptr && projectorWindow->isVisible();
}

void StageOutputRouter::updateProjectorPipeline(const VisualPipelineSpec& spec)
{
    latestPipelineSpec = spec;
    if (projectorWindow != nullptr)
        projectorWindow->setPipelineSpec(spec);
}

void StageOutputRouter::updateProjectorParams(int presetIdx, float intensity, float speed, float hueShift, bool mirror,
                                              const juce::Image& webcamImg)
{
    VisualPipelineSpec spec;
    spec.hasInputConnection = true;
    spec.sourceKind = webcamImg.isValid() ? VisualSourceKind::CameraFeed : VisualSourceKind::GeneratorOnly;
    spec.sourceImage = webcamImg;
    spec.sourceMirror = mirror;
    spec.stages.push_back({ presetIdx, intensity, speed, hueShift, mirror, false });
    updateProjectorPipeline(spec);
}

void StageOutputRouter::configureWled(bool enabled, const juce::String& targetIp, float brightness)
{
    std::lock_guard<std::mutex> lock(cfgMutex);
    wledEnabled = enabled;
    if (targetIp.trim().isNotEmpty()) wledIp = targetIp.trim();
    wledBrightness = juce::jlimit(0.0f, 1.0f, brightness);
}

void StageOutputRouter::configureArtNet(bool enabled, const juce::String& targetIp, int universe, float dimmer)
{
    std::lock_guard<std::mutex> lock(cfgMutex);
    artNetEnabled = enabled;
    if (targetIp.trim().isNotEmpty()) artNetIp = targetIp.trim();
    artNetUniverse = juce::jlimit(0, 255, universe);
    artNetDimmer = juce::jlimit(0.0f, 1.0f, dimmer);
}

void StageOutputRouter::setColorTintOverride(bool enabled, juce::Colour primary, juce::Colour secondary, float saturation, float brightness)
{
    std::lock_guard<std::mutex> lock(cfgMutex);
    tintOverrideEnabled = enabled;
    tintPrimary = primary;
    tintSecondary = secondary;
    tintSat = juce::jlimit(0.0f, 1.5f, saturation);
    tintBright = juce::jlimit(0.1f, 1.5f, brightness);
}

void StageOutputRouter::onVisualFrame(const VisualOutputFrame& frame)
{
    // Throttle UDP packets to ~30 Hz (every 2nd 60 FPS frame) to keep Wi-Fi smooth
    const uint64_t prev = lastNetworkTxFrame.load(std::memory_order_relaxed);
    if (frame.frameCount - prev < 2)
        return;
    lastNetworkTxFrame.store(frame.frameCount, std::memory_order_relaxed);

    bool doWled = false, doArtNet = false, useTint = false;
    juce::String wIp, aIp;
    float wBri = 1.0f, aDim = 1.0f, tSat = 1.0f, tBri = 1.0f;
    int aUni = 0;
    juce::Colour tPri, tSec;
    {
        std::lock_guard<std::mutex> lock(cfgMutex);
        doWled = wledEnabled; wIp = wledIp; wBri = wledBrightness;
        doArtNet = artNetEnabled; aIp = artNetIp; aUni = artNetUniverse; aDim = artNetDimmer;
        useTint = tintOverrideEnabled; tPri = tintPrimary; tSec = tintSecondary; tSat = tintSat; tBri = tintBright;
    }

    auto effectiveFrame = frame;
    if (useTint)
    {
        VisualPipelineSpec tintSpec;
        tintSpec.hasPaletteTint = true;
        tintSpec.palettePrimary = tPri;
        tintSpec.paletteSecondary = tSec;
        tintSpec.paletteSat = tSat;
        tintSpec.paletteBright = tBri;
        effectiveFrame = VisualEffectProcessor::applyPaletteToFrame(frame, tintSpec);
    }

    if (doWled)
    {
        auto wFrame = effectiveFrame;
        wFrame.brightness *= wBri;
        wledSender.sendFrame(wIp, wFrame);
    }
    if (doArtNet)
        artNetSender.sendDmxFrame(aIp, aUni, effectiveFrame, aDim);
}

void StageOutputRouter::shutdownAll()
{
    VisualLightEngine::instance().clearOutputListener(463);
    {
        std::lock_guard<std::mutex> lock(cfgMutex);
        wledEnabled = false;
        artNetEnabled = false;
    }
    projectorWindow.reset();
}

} // namespace mimo::visual
