#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_core/juce_core.h>
#include "VisualLightEngine.h"
#include "VisualEffectProcessor.h"
#include <atomic>
#include <functional>
#include <memory>
#include <mutex>

namespace mimo::visual
{

/**
 * Non-blocking WLED DRGB UDP transmitter (port 21324).
 */
class WledUdpSender
{
public:
    WledUdpSender();
    void sendFrame(const juce::String& targetIp, const VisualOutputFrame& frame, int numLeds = 60);

private:
    juce::DatagramSocket socket { false };
};

/**
 * Non-blocking Art-Net ArtDmx UDP transmitter (port 6454, OpCode 0x5000).
 */
class ArtNetDmxSender
{
public:
    ArtNetDmxSender();
    void sendDmxFrame(const juce::String& targetIp, int universe, const VisualOutputFrame& frame, float dimmer = 1.0f);

private:
    juce::DatagramSocket socket { false };
    uint8_t sequenceCounter = 1;
};

/**
 * Secondary clean window for Stage Projector / TV output (Spout/Syphon ready hook).
 */
class StageProjectorWindow : public juce::DocumentWindow
{
public:
    StageProjectorWindow();
    ~StageProjectorWindow() override;

    void closeButtonPressed() override;
    bool keyPressed(const juce::KeyPress& key) override;

    void toggleFullscreenMode();
    void setPipelineSpec(const VisualPipelineSpec& spec);
    void setActivePreset(int presetIdx, float intensity, float speed, float hueShift, bool mirror);
    void setWebcamFallbackImage(const juce::Image& img);
    void setExternalFrameHook(std::function<void(const juce::Image&)> hook);

private:
    class ContentView;
    std::unique_ptr<ContentView> contentView;
};

/**
 * Singleton router connecting VisualLightEngine 60 FPS frames to Stage Projector, WLED, and Art-Net DMX.
 */
class StageOutputRouter
{
public:
    static StageOutputRouter& instance();

    void openOrFocusProjector();
    void toggleProjectorFullscreen();
    void closeProjector();
    bool isProjectorOpen() const noexcept;

    void updateProjectorPipeline(const VisualPipelineSpec& spec);
    void updateProjectorParams(int presetIdx, float intensity, float speed, float hueShift, bool mirror,
                               const juce::Image& webcamImg);

    void configureWled(bool enabled, const juce::String& targetIp, float brightness = 1.0f);
    void configureArtNet(bool enabled, const juce::String& targetIp, int universe, float dimmer = 1.0f);
    void setColorTintOverride(bool enabled, juce::Colour primary, juce::Colour secondary, float saturation = 1.0f, float brightness = 1.0f);
    void shutdownAll();

private:
    StageOutputRouter();
    void onVisualFrame(const VisualOutputFrame& frame);

    std::unique_ptr<StageProjectorWindow> projectorWindow;
    VisualPipelineSpec latestPipelineSpec;
    WledUdpSender wledSender;
    ArtNetDmxSender artNetSender;

    std::mutex cfgMutex;
    bool wledEnabled = false;
    juce::String wledIp = "192.168.4.1";
    float wledBrightness = 1.0f;

    bool artNetEnabled = false;
    juce::String artNetIp = "255.255.255.255";
    int artNetUniverse = 0;
    float artNetDimmer = 1.0f;

    bool tintOverrideEnabled = false;
    juce::Colour tintPrimary { 0xFF4BA3C7 };
    juce::Colour tintSecondary { 0xFF8B5CF6 };
    float tintSat = 1.0f;
    float tintBright = 1.0f;

    std::atomic<uint64_t> lastNetworkTxFrame { 0 };
};

} // namespace mimo::visual
