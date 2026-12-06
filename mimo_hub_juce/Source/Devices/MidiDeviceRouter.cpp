#include "MidiDeviceRouter.h"

namespace mimo
{

MidiDeviceRouter::~MidiDeviceRouter()
{
    closeAll();
}

void MidiDeviceRouter::PortSlot::handleIncomingMidiMessage(juce::MidiInput* /*source*/, const juce::MidiMessage& message)
{
    if (owner.onMessage)
    {
        const auto role = static_cast<MidiDeviceRole>(roleAtomic.load(std::memory_order_relaxed));
        owner.onMessage(deviceId, deviceName, role, message);
    }
}

juce::Array<juce::MidiDeviceInfo> MidiDeviceRouter::refreshAvailableDevices()
{
    availableDevices = juce::MidiInput::getAvailableDevices();
    return availableDevices;
}

MidiDeviceRole MidiDeviceRouter::inferRoleFromName(const juce::String& deviceName)
{
    if (deviceName.containsIgnoreCase("piezo") ||
        deviceName.containsIgnoreCase("pico") ||
        deviceName.containsIgnoreCase("mimo drum") ||
        deviceName.containsIgnoreCase("mimo_drum"))
    {
        return MidiDeviceRole::PiezoDrum;
    }

    if (deviceName.containsIgnoreCase("casio") ||
        deviceName.containsIgnoreCase("key") ||
        deviceName.containsIgnoreCase("piano") ||
        deviceName.containsIgnoreCase("synth"))
    {
        return MidiDeviceRole::Keyboard;
    }

    return MidiDeviceRole::Keyboard;
}

juce::String MidiDeviceRouter::roleToLabel(MidiDeviceRole role)
{
    switch (role)
    {
        case MidiDeviceRole::PiezoDrum: return "Piezo";
        case MidiDeviceRole::Generic:   return "Generic";
        case MidiDeviceRole::Keyboard:
        default:                        return "Tastiera";
    }
}

int MidiDeviceRouter::mapPiezoNoteToPad(int midiNote) noexcept
{
    if (midiNote >= 0 && midiNote <= 4)
        return midiNote;

    switch (midiNote)
    {
        case 36: return 0; // Kick / Pad 1
        case 37:
        case 38: return 1; // Snare / Pad 2
        case 39:
        case 40:
        case 42: return 2; // Hi-Hat / Pad 3
        case 41:
        case 43:
        case 45:
        case 46: return 3; // Tom / Open Hat / Pad 4
        case 47:
        case 48:
        case 49:
        case 50:
        case 51: return 4; // Crash / Ride / Pad 5
        default: return ((midiNote % 5) + 5) % 5;
    }
}

bool MidiDeviceRouter::openDeviceAutoRole(const juce::String& deviceId, const juce::String& deviceName)
{
    return openDevice(deviceId, deviceName, inferRoleFromName(deviceName));
}

bool MidiDeviceRouter::openDevice(const juce::String& deviceId,
                                  const juce::String& deviceName,
                                  MidiDeviceRole roleOverride)
{
    if (deviceId.isEmpty())
        return false;

    for (const auto& port : activePorts)
    {
        if (port->deviceId == deviceId)
        {
            port->roleAtomic.store(static_cast<int>(roleOverride), std::memory_order_relaxed);
            return true;
        }
    }

    auto slot = std::make_unique<PortSlot>(*this, deviceId, deviceName, roleOverride);
    auto opened = juce::MidiInput::openDevice(deviceId, slot.get());
    if (opened == nullptr)
        return false;

    slot->input = std::move(opened);
    slot->input->start();
    activePorts.push_back(std::move(slot));
    return true;
}

bool MidiDeviceRouter::toggleDevice(const juce::String& deviceId, const juce::String& deviceName)
{
    if (isDeviceConnected(deviceId))
    {
        closeDevice(deviceId);
        return false;
    }
    return openDeviceAutoRole(deviceId, deviceName);
}

void MidiDeviceRouter::closeDevice(const juce::String& deviceId)
{
    for (auto it = activePorts.begin(); it != activePorts.end(); ++it)
    {
        if ((*it)->deviceId == deviceId)
        {
            if ((*it)->input != nullptr)
                (*it)->input->stop();
            activePorts.erase(it);
            return;
        }
    }
}

void MidiDeviceRouter::closeAll()
{
    for (auto& port : activePorts)
    {
        if (port && port->input != nullptr)
            port->input->stop();
    }
    activePorts.clear();
}

int MidiDeviceRouter::autoConnectAllAvailable()
{
    refreshAvailableDevices();
    int connected = 0;
    for (const auto& dev : availableDevices)
    {
        if (openDeviceAutoRole(dev.identifier, dev.name))
            ++connected;
    }
    return connected;
}

bool MidiDeviceRouter::setDeviceRole(const juce::String& deviceId, MidiDeviceRole newRole)
{
    for (const auto& port : activePorts)
    {
        if (port->deviceId == deviceId)
        {
            port->roleAtomic.store(static_cast<int>(newRole), std::memory_order_relaxed);
            return true;
        }
    }
    return false;
}

bool MidiDeviceRouter::isDeviceConnected(const juce::String& deviceId) const
{
    for (const auto& port : activePorts)
        if (port->deviceId == deviceId)
            return true;
    return false;
}

int MidiDeviceRouter::getConnectedCount() const
{
    return static_cast<int>(activePorts.size());
}

std::vector<MidiDeviceSnapshot> MidiDeviceRouter::getConnectedSnapshots() const
{
    std::vector<MidiDeviceSnapshot> out;
    out.reserve(activePorts.size());
    for (const auto& port : activePorts)
    {
        MidiDeviceSnapshot snap;
        snap.deviceId = port->deviceId;
        snap.deviceName = port->deviceName;
        snap.role = static_cast<MidiDeviceRole>(port->roleAtomic.load(std::memory_order_relaxed));
        out.push_back(std::move(snap));
    }
    return out;
}

juce::String MidiDeviceRouter::getConnectedSummary() const
{
    if (activePorts.empty())
        return {};
    if (activePorts.size() == 1)
        return activePorts.front()->deviceName + " [" +
               roleToLabel(static_cast<MidiDeviceRole>(activePorts.front()->roleAtomic.load(std::memory_order_relaxed))) + "]";

    juce::StringArray names;
    for (const auto& port : activePorts)
        names.add(port->deviceName);
    return juce::String(activePorts.size()) + " attivi: " + names.joinIntoString(" + ");
}

} // namespace mimo
