#pragma once

#include <juce_graphics/juce_graphics.h>
#include <array>
#include <cstdint>
#include <cstring>
#include <vector>

namespace mimo
{

/**
 * Protocollo binario leggero MiMO Wire v1 (ESP32-S3 <-> JUCE su USB CDC + COBS + CRC-8).
 * Zero JSON su MCU, zero eventi touch (UX 100% tattile con 3 Encoder + 5 Switch S1-S5 + Pedale).
 */
enum class WireMsgType : uint8_t
{
    // ESP32-S3 -> JUCE
    Hello     = 0x01,
    EncDelta  = 0x10,
    BtnEvent  = 0x11,
    PedalVal  = 0x12,
    ExtI2c    = 0x13,

    // JUCE -> ESP32-S3
    SysState  = 0x80,
    MacroSlot = 0x81,
    LedSync   = 0x82,
    MeterFast = 0x83,
    Heartbeat = 0xFF
};

enum class ConsoleEncoderId : uint8_t
{
    Workspace   = 0,
    Effects     = 1,
    Instruments = 2
};

enum class ConsoleBtnAction : uint8_t
{
    Down        = 0,
    Up          = 1,
    ShortClick  = 2,
    DoubleClick = 3,
    LongPress   = 4
};

// Evento puro (trivially copyable) trasferito su AbstractFifo lock-free dal thread seriale al Message Thread
struct ConsoleInboundEvent
{
    WireMsgType type = WireMsgType::Heartbeat;
    uint8_t id = 0;            // encId (0..2), btnId (0..4=S1..S5, 5..7=EncSW1..3), pedalId, i2cAddr
    int8_t delta = 0;          // EncDelta firmato
    uint8_t flagsOrAction = 0; // EncDelta: bit0=pressed | BtnEvent: ConsoleBtnAction | ExtI2c: sensorType
    uint16_t rawU16 = 0;       // PedalVal: 0..4095 | Hello: fwVer
    float valueF32 = 0.0f;     // ExtI2c: valore normalizzato
};

struct ConsoleSystemState
{
    uint8_t mode = 0;        // 0=STUDIO, 1=LIVE
    uint8_t sceneIdx = 0;    // 0..4 (S1..S5)
    uint8_t activeSlot = 0;  // 0..4 modulo/slot selezionato in STUDIO
    uint16_t bpmX10 = 1200;  // BPM * 10
    uint8_t looperFlags = 0; // bit0=playing, bit1=recording, bit2=pcConnected
    juce::String sceneName;  // max 20 byte UTF-8

    bool operator==(const ConsoleSystemState& other) const noexcept
    {
        return mode == other.mode &&
               sceneIdx == other.sceneIdx &&
               activeSlot == other.activeSlot &&
               bpmX10 == other.bpmX10 &&
               looperFlags == other.looperFlags &&
               sceneName == other.sceneName;
    }
    bool operator!=(const ConsoleSystemState& other) const noexcept { return !(*this == other); }
};

struct ConsoleMacroSlot
{
    uint8_t slot = 0;      // 0..2 corrispondenti ai 3 encoder fisici
    uint16_t normVal = 0;  // 0..65535
    uint16_t rgb565 = 0;   // colore famiglia V4 in RGB565
    uint8_t flags = 0;     // bit0=active, bit1=bypass
    juce::String label;    // max 14 byte
    juce::String valText;  // max 10 byte

    bool operator==(const ConsoleMacroSlot& other) const noexcept
    {
        return slot == other.slot &&
               normVal == other.normVal &&
               rgb565 == other.rgb565 &&
               flags == other.flags &&
               label == other.label &&
               valText == other.valText;
    }
    bool operator!=(const ConsoleMacroSlot& other) const noexcept { return !(*this == other); }
};

struct ConsoleLedState
{
    uint8_t ledMask = 0;   // bit0=LED1 (Looper/Rec), bit1=LED2 (Beat/Sync)
    uint8_t blinkMask = 0;
    uint8_t beatPhase = 0;

    bool operator==(const ConsoleLedState& other) const noexcept
    {
        return ledMask == other.ledMask &&
               blinkMask == other.blinkMask &&
               beatPhase == other.beatPhase;
    }
    bool operator!=(const ConsoleLedState& other) const noexcept { return !(*this == other); }
};

struct ConsoleMeterFrame
{
    uint8_t peakL = 0;
    uint8_t peakR = 0;
    uint8_t piezoMask = 0;
};

inline uint16_t colourToRgb565(juce::Colour c) noexcept
{
    const uint16_t r = static_cast<uint16_t>((c.getRed() >> 3) & 0x1F);
    const uint16_t g = static_cast<uint16_t>((c.getGreen() >> 2) & 0x3F);
    const uint16_t b = static_cast<uint16_t>((c.getBlue() >> 3) & 0x1F);
    return static_cast<uint16_t>((r << 11) | (g << 5) | b);
}

inline uint8_t crc8Ccitt(const uint8_t* data, size_t len) noexcept
{
    uint8_t crc = 0x00;
    for (size_t i = 0; i < len; ++i)
    {
        crc ^= data[i];
        for (int b = 0; b < 8; ++b)
            crc = (crc & 0x80) ? static_cast<uint8_t>((crc << 1) ^ 0x07) : static_cast<uint8_t>(crc << 1);
    }
    return crc;
}

inline size_t cobsEncode(const uint8_t* input, size_t length, uint8_t* output) noexcept
{
    size_t readIdx = 0;
    size_t writeIdx = 1;
    size_t codeIdx = 0;
    uint8_t code = 1;

    while (readIdx < length)
    {
        if (input[readIdx] == 0)
        {
            output[codeIdx] = code;
            code = 1;
            codeIdx = writeIdx++;
            ++readIdx;
        }
        else
        {
            output[writeIdx++] = input[readIdx++];
            ++code;
            if (code == 0xFF)
            {
                output[codeIdx] = code;
                code = 1;
                codeIdx = writeIdx++;
            }
        }
    }
    output[codeIdx] = code;
    return writeIdx;
}

inline size_t cobsDecode(const uint8_t* input, size_t length, uint8_t* output) noexcept
{
    if (length == 0)
        return 0;

    size_t readIdx = 0;
    size_t writeIdx = 0;

    while (readIdx < length)
    {
        const uint8_t code = input[readIdx];
        if (code == 0 || readIdx + code > length + 1)
            return 0;
        ++readIdx;

        for (uint8_t i = 1; i < code; ++i)
        {
            if (readIdx >= length)
                return 0;
            output[writeIdx++] = input[readIdx++];
        }

        if (code < 0xFF && readIdx < length)
            output[writeIdx++] = 0;
    }
    return writeIdx;
}

inline void copyFixedAscii(uint8_t* dst, size_t maxBytes, const juce::String& src) noexcept
{
    std::memset(dst, 0, maxBytes);
    const char* utf8 = src.toRawUTF8();
    const size_t n = std::min(maxBytes, std::strlen(utf8));
    if (n > 0)
        std::memcpy(dst, utf8, n);
}

inline std::vector<uint8_t> buildWireFrame(WireMsgType type, uint8_t seq, const uint8_t* payload, uint8_t len)
{
    std::array<uint8_t, 260> raw {};
    raw[0] = static_cast<uint8_t>(type);
    raw[1] = seq;
    raw[2] = len;
    if (len > 0 && payload != nullptr)
        std::memcpy(raw.data() + 3, payload, len);
    const size_t bodyLen = 3u + static_cast<size_t>(len);
    raw[bodyLen] = crc8Ccitt(raw.data(), bodyLen);
    const size_t rawLen = bodyLen + 1u;

    std::vector<uint8_t> encoded(rawLen + 4u, 0);
    const size_t encLen = cobsEncode(raw.data(), rawLen, encoded.data());
    encoded.resize(encLen + 1u);
    encoded[encLen] = 0x00; // delimitatore frame COBS
    return encoded;
}

} // namespace mimo
