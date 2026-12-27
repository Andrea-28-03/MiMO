#pragma once

#include <juce_core/juce_core.h>
#include <juce_graphics/juce_graphics.h>
#include <functional>
#include <memory>

namespace mimo
{

/**
 * Backend nativo Windows Media Foundation (IMFSourceReader) per cattura camera a bassa latenza (60 FPS MJPG/NV12)
 * con controllo hardware otturatore UVC (Fast-Shutter anti motion-blur).
 * Su piattaforme non-Windows agisce come stub pulito (fallback automatico a juce::CameraDevice).
 */
class MimoMfCameraCapture
{
public:
    using FrameCallback = std::function<void(const juce::Image&)>;

    MimoMfCameraCapture();
    ~MimoMfCameraCapture();

    bool open(const juce::String& preferredDeviceName,
              int deviceIdxFallback,
              int fovMode,
              bool fastShutter,
              FrameCallback onFrame);
    void close();

    void setFastShutter(bool enabled);
    bool isOpen() const noexcept;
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
