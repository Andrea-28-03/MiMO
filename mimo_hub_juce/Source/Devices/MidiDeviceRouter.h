#pragma once

#include <juce_audio_devices/juce_audio_devices.h>
#include <atomic>
#include <functional>
#include <memory>
#include <vector>

namespace mimo
{

enum class MidiDeviceRole
{
    Keyboard = 0,
    PiezoDrum = 1,
    Generic = 2
};

struct MidiDeviceSnapshot
{
    juce::String deviceId;
    juce::String deviceName;
    MidiDeviceRole role = MidiDeviceRole::Keyboard;
};

/**
 * Router Multi-MIDI simultaneo per MiMO Core (es. Tastiera Casio + Raspberry Pi Pico Piezo).
 * Ogni porta aperta usa un proprio callback dedicato senza mutex o allocazioni sul MIDI thread.
 */
class MidiDeviceRouter
{
public:
    using MessageCallback = std::function<void(const juce::String& deviceId,
                                               const juce::String& deviceName,
                                               MidiDeviceRole role,
                                               const juce::MidiMessage& message)>;

    MidiDeviceRouter() = default;
    ~MidiDeviceRouter();

    void setMessageCallback(MessageCallback cb) { onMessage = std::move(cb); }

    juce::Array<juce::MidiDeviceInfo> refreshAvailableDevices();
    const juce::Array<juce::MidiDeviceInfo>& getAvailableDevices() const noexcept { return availableDevices; }

    bool openDevice(const juce::String& deviceId,
                    const juce::String& deviceName,
                    MidiDeviceRole roleOverride);
    bool openDeviceAutoRole(const juce::String& deviceId, const juce::String& deviceName);
    bool toggleDevice(const juce::String& deviceId, const juce::String& deviceName);
    void closeDevice(const juce::String& deviceId);
    void closeAll();

    int autoConnectAllAvailable();
    bool setDeviceRole(const juce::String& deviceId, MidiDeviceRole newRole);

    bool isDeviceConnected(const juce::String& deviceId) const;
    int getConnectedCount() const;
    std::vector<MidiDeviceSnapshot> getConnectedSnapshots() const;
    juce::String getConnectedSummary() const;

    static MidiDeviceRole inferRoleFromName(const juce::String& deviceName);
    static juce::String roleToLabel(MidiDeviceRole role);
    static int mapPiezoNoteToPad(int midiNote) noexcept;

private:
    struct PortSlot final : public juce::MidiInputCallback
    {
        MidiDeviceRouter& owner;
        juce::String deviceId;
        juce::String deviceName;
        std::atomic<int> roleAtomic { static_cast<int>(MidiDeviceRole::Keyboard) };
        std::unique_ptr<juce::MidiInput> input;

        PortSlot(MidiDeviceRouter& o, juce::String id, juce::String name, MidiDeviceRole r)
            : owner(o), deviceId(std::move(id)), deviceName(std::move(name)),
              roleAtomic(static_cast<int>(r)) {}

        void handleIncomingMidiMessage(juce::MidiInput* source, const juce::MidiMessage& message) override;
    };

    juce::Array<juce::MidiDeviceInfo> availableDevices;
    std::vector<std::unique_ptr<PortSlot>> activePorts;
    MessageCallback onMessage;
};

} // namespace mimo
