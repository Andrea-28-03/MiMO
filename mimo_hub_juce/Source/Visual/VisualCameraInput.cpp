#include "VisualCameraInput.h"
#include <algorithm>

namespace mimo::visual
{

VisualCameraInput& VisualCameraInput::instance()
{
    static VisualCameraInput inst;
    return inst;
}

VisualCameraInput::~VisualCameraInput()
{
    stop();
}

juce::StringArray VisualCameraInput::getAvailableCameraNames()
{
    return juce::CameraDevice::getAvailableDevices();
}

void VisualCameraInput::selectAndStart(int deviceIdx)
{
    requestedDeviceIdx.store(deviceIdx, std::memory_order_release);
    wantActive.store(deviceIdx >= 0, std::memory_order_release);
    triggerAsyncUpdate();
}

void VisualCameraInput::stop()
{
    wantActive.store(false, std::memory_order_release);
    requestedDeviceIdx.store(-1, std::memory_order_release);
    active.store(false, std::memory_order_release);
    currentDeviceIdx.store(-1, std::memory_order_release);

    const juce::ScopedLock sl(lock);
    if (device != nullptr)
    {
        device->removeListener(this);
        device.reset();
    }
    latestFrame = juce::Image();
    deviceName.clear();
}

juce::String VisualCameraInput::getSelectedDeviceName() const
{
    const juce::ScopedLock sl(lock);
    return deviceName;
}

juce::Image VisualCameraInput::getLatestFrame() const
{
    const juce::ScopedLock sl(lock);
    return latestFrame;
}

void VisualCameraInput::handleAsyncUpdate()
{
    const int idx = requestedDeviceIdx.load(std::memory_order_acquire);
    const bool shouldRun = wantActive.load(std::memory_order_acquire);
    if (!shouldRun || idx < 0)
    {
        stop();
        return;
    }
    if (device != nullptr && currentDeviceIdx.load(std::memory_order_acquire) == idx)
        return;
    openDeviceOnMessageThread(idx);
}

void VisualCameraInput::openDeviceOnMessageThread(int idx)
{
    {
        const juce::ScopedLock sl(lock);
        if (device != nullptr)
        {
            device->removeListener(this);
            device.reset();
        }
        latestFrame = juce::Image();
    }

    const auto names = juce::CameraDevice::getAvailableDevices();
    if (idx < 0 || idx >= names.size())
    {
        active.store(false, std::memory_order_release);
        currentDeviceIdx.store(-1, std::memory_order_release);
        return;
    }

    std::unique_ptr<juce::CameraDevice> opened(juce::CameraDevice::openDevice(idx, 640, 360, 1280, 720, false));
    if (opened == nullptr)
        opened.reset(juce::CameraDevice::openDevice(idx, 480, 360, 960, 720, false));
    if (opened == nullptr)
        opened.reset(juce::CameraDevice::openDevice(idx, 160, 120, 1920, 1440, false));

    if (opened == nullptr)
    {
        active.store(false, std::memory_order_release);
        currentDeviceIdx.store(-1, std::memory_order_release);
        return;
    }

    opened->addListener(this);
    const juce::ScopedLock sl(lock);
    device = std::move(opened);
    deviceName = names[idx];
    currentDeviceIdx.store(idx, std::memory_order_release);
    active.store(true, std::memory_order_release);
}

void VisualCameraInput::imageReceived(const juce::Image& image)
{
    if (!image.isValid() || image.getWidth() <= 0 || image.getHeight() <= 0)
        return;

    const int srcW = image.getWidth();
    const int srcH = image.getHeight();
    const int maxEdge = 640;
    int dstW = srcW;
    int dstH = srcH;
    if (srcW >= srcH)
    {
        dstW = std::min(srcW, maxEdge);
        dstH = std::max(1, (dstW * srcH) / srcW);
    }
    else
    {
        dstH = std::min(srcH, maxEdge);
        dstW = std::max(1, (dstH * srcW) / srcH);
    }

    juce::Image scaled(juce::Image::RGB, dstW, dstH, false);
    {
        juce::Graphics g(scaled);
        g.setImageResamplingQuality(juce::Graphics::lowResamplingQuality);
        g.drawImageWithin(image, 0, 0, dstW, dstH, juce::RectanglePlacement::centred);
    }

    const juce::ScopedLock sl(lock);
    latestFrame = scaled;
}

} // namespace mimo::visual
