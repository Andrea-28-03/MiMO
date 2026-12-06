#pragma once

#include "HardwareConsoleTypes.h"
#include <juce_core/juce_core.h>
#include <array>

namespace mimo
{

/**
 * Interfaccia astratta agnostica per il trasporto verso la Base Centrale hardware.
 * Oggi implementata da Esp32SerialTransport (MiMO Core, USB CDC); in futuro estendibile a MiMO Pro (OSC).
 */
class IConsoleTransport
{
public:
    virtual ~IConsoleTransport() = default;

    virtual bool start() = 0;
    virtual void stop() = 0;
    virtual bool isConnected() const = 0;
    virtual juce::String getStatusText() const = 0;

    virtual bool sendSystemState(const ConsoleSystemState& st) = 0;
    virtual bool sendMacroSlot(const ConsoleMacroSlot& slot) = 0;
    virtual bool sendLedSync(const ConsoleLedState& leds) = 0;
    virtual bool sendMeterFast(const ConsoleMeterFrame& meter) = 0;
    virtual bool sendHeartbeat(uint32_t uptimeMs) = 0;

    bool popInboundEvent(ConsoleInboundEvent& out) noexcept
    {
        int start1 = 0, size1 = 0, start2 = 0, size2 = 0;
        inboundFifo.prepareToRead(1, start1, size1, start2, size2);
        if (size1 <= 0)
            return false;
        out = inboundRing[static_cast<size_t>(start1)];
        inboundFifo.finishedRead(1);
        return true;
    }

protected:
    bool pushInboundEvent(const ConsoleInboundEvent& ev) noexcept
    {
        int start1 = 0, size1 = 0, start2 = 0, size2 = 0;
        inboundFifo.prepareToWrite(1, start1, size1, start2, size2);
        if (size1 <= 0)
            return false;
        inboundRing[static_cast<size_t>(start1)] = ev;
        inboundFifo.finishedWrite(1);
        return true;
    }

private:
    static constexpr int kInboundCapacity = 256;
    juce::AbstractFifo inboundFifo { kInboundCapacity };
    std::array<ConsoleInboundEvent, kInboundCapacity> inboundRing {};
};

} // namespace mimo
