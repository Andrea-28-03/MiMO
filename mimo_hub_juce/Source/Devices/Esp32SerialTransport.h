#pragma once

#include "IConsoleTransport.h"
#include <atomic>
#include <deque>
#include <mutex>
#include <vector>

namespace mimo
{

/**
 * Trasporto USB CDC binario (MiMO Wire v1: COBS + CRC-8) per MiMO Core (ESP32-S3).
 * Auto-discovery tramite VID_303A (Espressif) su Windows + riconnessione hot-plug automatica.
 */
class Esp32SerialTransport final : public IConsoleTransport,
                                   private juce::Thread
{
public:
    explicit Esp32SerialTransport(juce::String preferredPort = {});
    ~Esp32SerialTransport() override;

    bool start() override;
    void stop() override;
    bool isConnected() const override;
    juce::String getStatusText() const override;

    void setPreferredPort(const juce::String& portName);

    bool sendSystemState(const ConsoleSystemState& st) override;
    bool sendMacroSlot(const ConsoleMacroSlot& slot) override;
    bool sendLedSync(const ConsoleLedState& leds) override;
    bool sendMeterFast(const ConsoleMeterFrame& meter) override;
    bool sendHeartbeat(uint32_t uptimeMs) override;

private:
    void run() override;
    bool enqueueFrame(WireMsgType type, const uint8_t* payload, uint8_t len);
    void processDecodedFrame(const uint8_t* raw, size_t rawLen);
    juce::String discoverEsp32Port() const;
    void setStatusText(const juce::String& text);

    mutable std::mutex statusLock;
    juce::String preferredComPort;
    juce::String activePortName;
    juce::String statusText { "MiMO Core: in attesa USB" };
    std::atomic<bool> connectedFlag { false };

    std::mutex txLock;
    std::deque<std::vector<uint8_t>> txQueue;
    std::atomic<uint8_t> txSeq { 0 };
};

} // namespace mimo
