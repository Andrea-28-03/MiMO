#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_video/juce_video.h>
#include <atomic>
#include <memory>

namespace mimo::visual
{

/**
 * Optional secondary camera input for vis-camera-in so stage visuals can use
 * a different webcam/virtual camera than MiMO Eye hand tracking.
 */
class VisualCameraInput : private juce::CameraDevice::Listener,
                          private juce::AsyncUpdater
{
public:
    static VisualCameraInput& instance();

    static juce::StringArray getAvailableCameraNames();

    void selectAndStart(int deviceIdx);
    void stop();

    bool isActive() const noexcept { return active.load(std::memory_order_acquire); }
    int getSelectedDeviceIndex() const noexcept { return currentDeviceIdx.load(std::memory_order_acquire); }
    juce::String getSelectedDeviceName() const;
    juce::Image getLatestFrame() const;

private:
    VisualCameraInput() = default;
    ~VisualCameraInput() override;

    void imageReceived(const juce::Image& image) override;
    void handleAsyncUpdate() override;
    void openDeviceOnMessageThread(int idx);

    mutable juce::CriticalSection lock;
    std::unique_ptr<juce::CameraDevice> device;
    juce::Image latestFrame;
    juce::String deviceName;

    std::atomic<int> requestedDeviceIdx { -1 };
    std::atomic<int> currentDeviceIdx { -1 };
    std::atomic<bool> active { false };
    std::atomic<bool> wantActive { false };
};

} // namespace mimo::visual
