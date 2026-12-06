#include "Esp32SerialTransport.h"
#include <array>
#include <cstring>

#if defined(_WIN32)
 #ifndef WIN32_LEAN_AND_MEAN
  #define WIN32_LEAN_AND_MEAN
 #endif
 #include <windows.h>
#endif

namespace mimo
{

namespace
{
#if defined(_WIN32)
juce::String extractComPortFromFriendlyName(const juce::String& friendly)
{
    const int openIdx = friendly.lastIndexOf("(COM");
    if (openIdx < 0)
        return {};
    const int closeIdx = friendly.indexOfChar(openIdx, ')');
    if (closeIdx <= openIdx + 4)
        return {};
    return friendly.substring(openIdx + 1, closeIdx).trim().toUpperCase();
}

void scanUsbRegistryForEsp32(HKEY rootUsbKey, juce::StringArray& candidates)
{
    char vidKeyName[256] {};
    DWORD idx = 0;
    while (true)
    {
        DWORD nameLen = sizeof(vidKeyName);
        if (RegEnumKeyExA(rootUsbKey, idx++, vidKeyName, &nameLen, nullptr, nullptr, nullptr, nullptr) != ERROR_SUCCESS)
            break;

        const juce::String keyStr(vidKeyName);
        if (!keyStr.startsWithIgnoreCase("VID_303A"))
            continue;

        HKEY vidKey = nullptr;
        if (RegOpenKeyExA(rootUsbKey, vidKeyName, 0, KEY_READ, &vidKey) != ERROR_SUCCESS)
            continue;

        char instName[256] {};
        DWORD instIdx = 0;
        while (true)
        {
            DWORD instLen = sizeof(instName);
            if (RegEnumKeyExA(vidKey, instIdx++, instName, &instLen, nullptr, nullptr, nullptr, nullptr) != ERROR_SUCCESS)
                break;

            HKEY instKey = nullptr;
            if (RegOpenKeyExA(vidKey, instName, 0, KEY_READ, &instKey) != ERROR_SUCCESS)
                continue;

            char friendlyBuf[256] {};
            DWORD friendlyLen = sizeof(friendlyBuf);
            DWORD type = 0;
            if (RegQueryValueExA(instKey, "FriendlyName", nullptr, &type, reinterpret_cast<LPBYTE>(friendlyBuf), &friendlyLen) == ERROR_SUCCESS)
            {
                const auto com = extractComPortFromFriendlyName(juce::String(friendlyBuf));
                if (com.isNotEmpty())
                    candidates.addIfNotAlreadyThere(com);
            }

            HKEY devParamsKey = nullptr;
            if (RegOpenKeyExA(instKey, "Device Parameters", 0, KEY_READ, &devParamsKey) == ERROR_SUCCESS)
            {
                char portBuf[64] {};
                DWORD portLen = sizeof(portBuf);
                if (RegQueryValueExA(devParamsKey, "PortName", nullptr, &type, reinterpret_cast<LPBYTE>(portBuf), &portLen) == ERROR_SUCCESS)
                {
                    const auto port = juce::String(portBuf).trim().toUpperCase();
                    if (port.startsWith("COM"))
                        candidates.addIfNotAlreadyThere(port);
                }
                RegCloseKey(devParamsKey);
            }

            RegCloseKey(instKey);
        }
        RegCloseKey(vidKey);
    }
}

bool isComPortPresentNow(const juce::String& comPort)
{
    char targetPath[256] {};
    return QueryDosDeviceA(comPort.toRawUTF8(), targetPath, sizeof(targetPath)) > 0;
}

HANDLE openWin32SerialPort(const juce::String& comPort)
{
    const juce::String fullPath = "\\\\.\\" + comPort;
    HANDLE h = CreateFileA(fullPath.toRawUTF8(),
                           GENERIC_READ | GENERIC_WRITE,
                           0,
                           nullptr,
                           OPEN_EXISTING,
                           FILE_ATTRIBUTE_NORMAL,
                           nullptr);
    if (h == INVALID_HANDLE_VALUE)
        return INVALID_HANDLE_VALUE;

    SetupComm(h, 4096, 4096);

    DCB dcb {};
    dcb.DCBlength = sizeof(DCB);
    if (!GetCommState(h, &dcb))
    {
        CloseHandle(h);
        return INVALID_HANDLE_VALUE;
    }

    dcb.BaudRate = 921600;
    dcb.ByteSize = 8;
    dcb.Parity = NOPARITY;
    dcb.StopBits = ONESTOPBIT;
    dcb.fDtrControl = DTR_CONTROL_ENABLE;
    dcb.fRtsControl = RTS_CONTROL_ENABLE;
    dcb.fOutxCtsFlow = FALSE;
    dcb.fOutxDsrFlow = FALSE;
    dcb.fOutX = FALSE;
    dcb.fInX = FALSE;

    if (!SetCommState(h, &dcb))
    {
        CloseHandle(h);
        return INVALID_HANDLE_VALUE;
    }

    COMMTIMEOUTS timeouts {};
    timeouts.ReadIntervalTimeout = MAXDWORD;
    timeouts.ReadTotalTimeoutMultiplier = 0;
    timeouts.ReadTotalTimeoutConstant = 8;
    timeouts.WriteTotalTimeoutMultiplier = 0;
    timeouts.WriteTotalTimeoutConstant = 20;
    SetCommTimeouts(h, &timeouts);

    PurgeComm(h, PURGE_RXCLEAR | PURGE_TXCLEAR);
    return h;
}
#endif
} // namespace

Esp32SerialTransport::Esp32SerialTransport(juce::String preferredPort)
    : juce::Thread("MiMO_ESP32_Serial"),
      preferredComPort(std::move(preferredPort))
{
}

Esp32SerialTransport::~Esp32SerialTransport()
{
    stop();
}

bool Esp32SerialTransport::start()
{
    if (isThreadRunning())
        return true;
    startThread(juce::Thread::Priority::high);
    return true;
}

void Esp32SerialTransport::stop()
{
    signalThreadShouldExit();
    if (isThreadRunning())
        stopThread(1500);
    connectedFlag.store(false, std::memory_order_relaxed);
    setStatusText("MiMO Core: disconnesso");
}

bool Esp32SerialTransport::isConnected() const
{
    return connectedFlag.load(std::memory_order_relaxed);
}

juce::String Esp32SerialTransport::getStatusText() const
{
    const std::scoped_lock sl(statusLock);
    return statusText;
}

void Esp32SerialTransport::setStatusText(const juce::String& text)
{
    const std::scoped_lock sl(statusLock);
    statusText = text;
}

void Esp32SerialTransport::setPreferredPort(const juce::String& portName)
{
    const std::scoped_lock sl(statusLock);
    preferredComPort = portName.trim().toUpperCase();
}

juce::String Esp32SerialTransport::discoverEsp32Port() const
{
    {
        const std::scoped_lock sl(statusLock);
        if (preferredComPort.isNotEmpty())
        {
#if defined(_WIN32)
            if (isComPortPresentNow(preferredComPort))
                return preferredComPort;
#else
            return preferredComPort;
#endif
        }
    }

#if defined(_WIN32)
    HKEY usbRoot = nullptr;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SYSTEM\\CurrentControlSet\\Enum\\USB", 0, KEY_READ, &usbRoot) == ERROR_SUCCESS)
    {
        juce::StringArray candidates;
        scanUsbRegistryForEsp32(usbRoot, candidates);
        RegCloseKey(usbRoot);
        for (const auto& port : candidates)
            if (isComPortPresentNow(port))
                return port;
    }
#endif
    return {};
}

bool Esp32SerialTransport::enqueueFrame(WireMsgType type, const uint8_t* payload, uint8_t len)
{
    if (!connectedFlag.load(std::memory_order_relaxed))
        return false;

    const uint8_t seq = txSeq.fetch_add(1, std::memory_order_relaxed);
    auto frame = buildWireFrame(type, seq, payload, len);

    const std::scoped_lock sl(txLock);
    if (txQueue.size() >= 128)
        txQueue.pop_front();
    txQueue.push_back(std::move(frame));
    return true;
}

bool Esp32SerialTransport::sendSystemState(const ConsoleSystemState& st)
{
    std::array<uint8_t, 26> p {};
    p[0] = st.mode;
    p[1] = st.sceneIdx;
    p[2] = st.activeSlot;
    p[3] = static_cast<uint8_t>(st.bpmX10 & 0xFF);
    p[4] = static_cast<uint8_t>((st.bpmX10 >> 8) & 0xFF);
    p[5] = st.looperFlags;
    copyFixedAscii(p.data() + 6, 20, st.sceneName);
    return enqueueFrame(WireMsgType::SysState, p.data(), static_cast<uint8_t>(p.size()));
}

bool Esp32SerialTransport::sendMacroSlot(const ConsoleMacroSlot& slot)
{
    std::array<uint8_t, 30> p {};
    p[0] = slot.slot;
    p[1] = static_cast<uint8_t>(slot.normVal & 0xFF);
    p[2] = static_cast<uint8_t>((slot.normVal >> 8) & 0xFF);
    p[3] = static_cast<uint8_t>(slot.rgb565 & 0xFF);
    p[4] = static_cast<uint8_t>((slot.rgb565 >> 8) & 0xFF);
    p[5] = slot.flags;
    copyFixedAscii(p.data() + 6, 14, slot.label);
    copyFixedAscii(p.data() + 20, 10, slot.valText);
    return enqueueFrame(WireMsgType::MacroSlot, p.data(), static_cast<uint8_t>(p.size()));
}

bool Esp32SerialTransport::sendLedSync(const ConsoleLedState& leds)
{
    const uint8_t p[3] = { leds.ledMask, leds.blinkMask, leds.beatPhase };
    return enqueueFrame(WireMsgType::LedSync, p, 3);
}

bool Esp32SerialTransport::sendMeterFast(const ConsoleMeterFrame& meter)
{
    const uint8_t p[3] = { meter.peakL, meter.peakR, meter.piezoMask };
    return enqueueFrame(WireMsgType::MeterFast, p, 3);
}

bool Esp32SerialTransport::sendHeartbeat(uint32_t uptimeMs)
{
    const uint8_t p[4] = {
        static_cast<uint8_t>(uptimeMs & 0xFF),
        static_cast<uint8_t>((uptimeMs >> 8) & 0xFF),
        static_cast<uint8_t>((uptimeMs >> 16) & 0xFF),
        static_cast<uint8_t>((uptimeMs >> 24) & 0xFF)
    };
    return enqueueFrame(WireMsgType::Heartbeat, p, 4);
}

void Esp32SerialTransport::processDecodedFrame(const uint8_t* raw, size_t rawLen)
{
    if (rawLen < 4)
        return;

    const uint8_t type = raw[0];
    const uint8_t len = raw[2];
    if (static_cast<size_t>(len) + 4u != rawLen)
        return;

    const uint8_t expectedCrc = crc8Ccitt(raw, 3u + static_cast<size_t>(len));
    if (raw[3u + static_cast<size_t>(len)] != expectedCrc)
        return;

    const uint8_t* payload = raw + 3;
    ConsoleInboundEvent ev {};
    ev.type = static_cast<WireMsgType>(type);

    switch (ev.type)
    {
        case WireMsgType::Hello:
            if (len < 4) return;
            ev.rawU16 = static_cast<uint16_t>(payload[0] | (static_cast<uint16_t>(payload[1]) << 8));
            ev.id = payload[2];
            ev.flagsOrAction = payload[3];
            break;

        case WireMsgType::EncDelta:
            if (len < 3) return;
            ev.id = payload[0];
            ev.delta = static_cast<int8_t>(payload[1]);
            ev.flagsOrAction = payload[2];
            break;

        case WireMsgType::BtnEvent:
            if (len < 2) return;
            ev.id = payload[0];
            ev.flagsOrAction = payload[1];
            break;

        case WireMsgType::PedalVal:
            if (len < 3) return;
            ev.id = payload[0];
            ev.rawU16 = static_cast<uint16_t>(payload[1] | (static_cast<uint16_t>(payload[2]) << 8));
            break;

        case WireMsgType::ExtI2c:
            if (len < 7) return;
            ev.id = payload[0];
            ev.flagsOrAction = payload[1];
            std::memcpy(&ev.valueF32, payload + 3, sizeof(float));
            break;

        default:
            return;
    }

    pushInboundEvent(ev);
}

void Esp32SerialTransport::run()
{
#if defined(_WIN32)
    HANDLE handle = INVALID_HANDLE_VALUE;
    std::array<uint8_t, 512> rxCobsBuf {};
    size_t rxCobsLen = 0;
    std::array<uint8_t, 512> rxDecoded {};
    std::array<uint8_t, 256> readScratch {};

    while (!threadShouldExit())
    {
        if (handle == INVALID_HANDLE_VALUE)
        {
            const auto port = discoverEsp32Port();
            if (port.isNotEmpty())
            {
                handle = openWin32SerialPort(port);
                if (handle != INVALID_HANDLE_VALUE)
                {
                    rxCobsLen = 0;
                    {
                        const std::scoped_lock sl(txLock);
                        txQueue.clear();
                    }
                    activePortName = port;
                    connectedFlag.store(true, std::memory_order_relaxed);
                    setStatusText("MiMO Core connesso (" + port + ")");
                    continue;
                }
            }

            connectedFlag.store(false, std::memory_order_relaxed);
            setStatusText("MiMO Core: in attesa USB");

            for (int step = 0; step < 30 && !threadShouldExit(); ++step)
                wait(50);
            continue;
        }

        // 1. Svuota eventuale coda outbound
        while (!threadShouldExit())
        {
            std::vector<uint8_t> frame;
            {
                const std::scoped_lock sl(txLock);
                if (txQueue.empty())
                    break;
                frame = std::move(txQueue.front());
                txQueue.pop_front();
            }

            DWORD written = 0;
            if (!WriteFile(handle, frame.data(), static_cast<DWORD>(frame.size()), &written, nullptr))
            {
                CloseHandle(handle);
                handle = INVALID_HANDLE_VALUE;
                connectedFlag.store(false, std::memory_order_relaxed);
                setStatusText("MiMO Core: cavo scollegato");
                break;
            }
        }

        if (handle == INVALID_HANDLE_VALUE)
            continue;

        // 2. Legge eventuali byte inbound (timeout 8 ms)
        DWORD bytesRead = 0;
        if (!ReadFile(handle, readScratch.data(), static_cast<DWORD>(readScratch.size()), &bytesRead, nullptr))
        {
            CloseHandle(handle);
            handle = INVALID_HANDLE_VALUE;
            connectedFlag.store(false, std::memory_order_relaxed);
            setStatusText("MiMO Core: disconnesso");
            continue;
        }

        for (DWORD i = 0; i < bytesRead; ++i)
        {
            const uint8_t b = readScratch[i];
            if (b == 0x00)
            {
                if (rxCobsLen > 0)
                {
                    const size_t decLen = cobsDecode(rxCobsBuf.data(), rxCobsLen, rxDecoded.data());
                    if (decLen > 0)
                        processDecodedFrame(rxDecoded.data(), decLen);
                    rxCobsLen = 0;
                }
            }
            else if (rxCobsLen < rxCobsBuf.size())
            {
                rxCobsBuf[rxCobsLen++] = b;
            }
            else
            {
                rxCobsLen = 0;
            }
        }

        if (bytesRead == 0)
            wait(2);
    }

    if (handle != INVALID_HANDLE_VALUE)
        CloseHandle(handle);
    connectedFlag.store(false, std::memory_order_relaxed);
#else
    setStatusText("MiMO Core: trasporto seriale non implementato su questa piattaforma");
    while (!threadShouldExit())
        wait(250);
#endif
}

} // namespace mimo
