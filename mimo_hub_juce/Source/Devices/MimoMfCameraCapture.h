#pragma once

#include <juce_core/juce_core.h>
#include <juce_graphics/juce_graphics.h>
#include <cstdint>
#include <functional>
#include <memory>

namespace mimo
{

/**
 * Frame BGRA grezzo esposto direttamente dal buffer MediaFoundation (zero allocazione juce::Image).
 * strideBytes puo' essere positivo (top-down) o negativo (bottom-up).
 */
struct RawCameraFrame
{
    const uint8_t* bgraBytes = nullptr;
    int width = 0;
    int height = 0;
    int strideBytes = 0;
    uint64_t captureTimestampUs = 0;
};

/**
 * Backend nativo Windows Media Foundation (IMFSourceReader) per cattura camera a bassa latenza (60 FPS MJPG/NV12)
 * con timestamp hardware, scheduling MMCSS "Capture" e rilevamento rapido disconnessione USB/Wi-Fi.
 * Su piattaforme non-Windows agisce come stub pulito (fallback automatico a juce::CameraDevice).
 */
class MimoMfCameraCapture
{
public:
    using FrameCallback = std::function<void(const juce::Image&)>;
    using RawFrameCallback = std::function<void(const RawCameraFrame&)>;

    MimoMfCameraCapture();
    ~MimoMfCameraCapture();

    bool open(const juce::String& preferredDeviceName,
              int deviceIdxFallback,
              int fovMode,
              bool fastShutter,
              FrameCallback onFrame);

    bool open(const juce::String& preferredDeviceName,
              int deviceIdxFallback,
              int fovMode,
              bool fastShutter,
              RawFrameCallback onRawFrame);

    void close();

    void setFastShutter(bool enabled);
    bool isOpen() const noexcept;
    bool needsReconnect() const noexcept;
    juce::String getDeviceName() const;
    juce::String getFormatDescription() const;
    int getNegotiatedFps() const noexcept;

    static juce::StringArray getAvailableDeviceNames();

private:
    class Impl;
    std::unique_ptr<Impl> impl;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MimoMfCameraCapture)
};

} // namespace mimo
