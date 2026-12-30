#include "HardwareWorkers.h"
#include "../GUI/MainComponent.h"
#include <cmath>

#if JUCE_WINDOWS
extern "C" __declspec(dllimport) long __stdcall CoInitializeEx(void* pvReserved, unsigned long dwCoInit);
extern "C" __declspec(dllimport) void __stdcall CoUninitialize();
#endif

namespace mimo
{

int scoreCameraDeviceName(const juce::String& name)
{
    const auto s = name.toLowerCase();
    // Camo e Smartphone USB/Wi-Fi hanno alta priorita' insieme alle webcam integrate
    if (s.contains("camo"))
        return 480;
    if (s.contains("hp") || s.contains("wide vision"))
        return 500;
    if (s.contains("phone link") || s.contains("collegamento") || s.contains("microsoft") && s.contains("camera"))
        return 420;
    if (s.contains("integrated") || s.contains("webcam") || s.contains("hd camera") || s.contains("uvc")
        || s.contains("logitech") || s.contains("brio") || s.contains("front") || s.contains("internal"))
        return 350;

    // NVIDIA Broadcast fa da bridge per la webcam fisica
    if (s.contains("nvidia"))
        return 250;

    if (s.contains("droidcam") || s.contains("iriun") || s.contains("epoccam"))
        return 220;

    // Camere virtuali generiche (OBS, ManyCam, ecc.): priorita' bassa all'avvio Auto
    if (s.contains("obs") || s.contains("virtual")
        || s.contains("manycam") || s.contains("snap")
        || s.contains("vcam") || s.contains("splitcam") || s.contains("xsplit"))
        return -200;

    return 40;
}

bool isSkinPixel(int r, int g, int b)
{
    // Spazio colore YCbCr: segmentazione cromatica robusta per tutte le tonalita di pelle e condizioni di luce
    const float cb = 128.0f - 0.168736f * static_cast<float>(r) - 0.331264f * static_cast<float>(g) + 0.500000f * static_cast<float>(b);
    const float cr = 128.0f + 0.500000f * static_cast<float>(r) - 0.418688f * static_cast<float>(g) - 0.081312f * static_cast<float>(b);

    if (cb >= 75.0f && cb <= 135.0f && cr >= 128.0f && cr <= 182.0f)
        return true;

    // Fallback RGB (copre illuminazione calda, tungsteno o forte contrasto)
    if (r > 60 && g > 35 && b > 20 && r >= g && (r - b) >= 8)
        return true;

    return false;
}

int scoreMicDeviceName(const juce::String& name)
{
    const auto s = name.toLowerCase();
    if (s.contains("camo") || s.contains("nvidia") || s.contains("virtual")
        || s.contains("cable") || s.contains("stereo mix") || s.contains("missaggio")
        || s.contains("loopback") || s.contains("what u hear"))
        return -100;

    // Evita di forzare le cuffie Bluetooth in modalità telefonica Hands-Free se c'è il mic integrato
    if (s.contains("hands-free") || s.contains("ag audio"))
        return -30;

    if (s.contains("gruppo microfoni") || s.contains("microphone array")
        || s.contains("smart sound") || s.contains("intel")
        || s.contains("realtek") || s.contains("interno") || s.contains("internal")
        || s.contains("array"))
        return 100;

    return 25;
}

// =============================================================================
// MicWorker
// =============================================================================
MicWorker::MicWorker(MainComponent& o)
    : juce::Thread("MiMO Mic Worker"), owner(o)
{
}

MicWorker::~MicWorker()
{
    wanted.store(false);
    signalThreadShouldExit();
    notify();
    stopThread(4000);
}

void MicWorker::setWanted(bool shouldRun)
{
    if (shouldRun && !wanted.load())
        reopenGen.fetch_add(1);
    wanted.store(shouldRun);
    notify();
}

void MicWorker::requestReopen()
{
    reopenGen.fetch_add(1);
    notify();
}

void MicWorker::run()
{
   #if JUCE_WINDOWS
    const long hr = CoInitializeEx(nullptr, 0x2 /* COINIT_APARTMENTTHREADED */);
   #endif

    int handledGen = -1;
    int silentCheckCounter = 0;
    int deadStreamTicks = 0;
    bool deadReopenAttempted = false;
    uint64_t lastObservedCallbacks = owner.micCallbackCounter.load(std::memory_order_relaxed);

    while (!threadShouldExit())
    {
        const bool want = wanted.load();
        const int gen = reopenGen.load();

        if (!want)
        {
            if (inDevice != nullptr || owner.micStateAtomic.load() != static_cast<int>(HwState::Off))
            {
                closeDevices();
                owner.setMicStatus(HwState::Off, "Microfono spento");
            }
            handledGen = -1;
            silentCheckCounter = 0;
            deadStreamTicks = 0;
            deadReopenAttempted = false;
            owner.micSilentWarning.store(false, std::memory_order_relaxed);
            owner.micLowQualityWarning.store(false, std::memory_order_relaxed);
        }
        else if (gen != handledGen)
        {
            handledGen = gen;
            silentCheckCounter = 0;
            deadStreamTicks = 0;
            lastObservedCallbacks = owner.micCallbackCounter.load(std::memory_order_relaxed);
            closeDevices();
            openDevices();
        }
        else if (inDevice != nullptr && owner.micStateAtomic.load() == static_cast<int>(HwState::Running))
        {
            const uint64_t curCallbacks = owner.micCallbackCounter.load(std::memory_order_relaxed);
            const bool engineUsingPhysical = owner.audioEngine.getMicBus().isPhysicalEngineInputActive();

            if (!engineUsingPhysical && curCallbacks == lastObservedCallbacks)
            {
                if (++deadStreamTicks >= 15) // ~2.25s senza callback WASAPI
                {
                    deadStreamTicks = 0;
                    if (!deadReopenAttempted)
                    {
                        deadReopenAttempted = true;
                        owner.setMicStatus(HwState::Starting, "Riconnessione microfono...");
                        reopenGen.fetch_add(1);
                    }
                    else
                    {
                        owner.setMicStatus(HwState::Error, "Stream microfono fermo (controlla cavo o Privacy)");
                    }
                }
            }
            else
            {
                lastObservedCallbacks = curCallbacks;
                deadStreamTicks = 0;
                deadReopenAttempted = false;

                // Non cambiare mai il microfono dell'utente di nascosto: segnala solo silenzio prolungato
                if (owner.realMicPeakRaw.load(std::memory_order_relaxed) <= 0.00001f)
                {
                    if (++silentCheckCounter >= 20)
                        owner.micSilentWarning.store(true, std::memory_order_relaxed);
                }
                else
                {
                    silentCheckCounter = 0;
                    owner.micSilentWarning.store(false, std::memory_order_relaxed);
                }
            }
        }

        wait(150);
    }

    closeDevices();

   #if JUCE_WINDOWS
    if (hr >= 0)
        CoUninitialize();
   #endif
}

void MicWorker::openDevices()
{
    owner.setMicStatus(HwState::Starting, "Avvio microfono...");
    owner.micSilentWarning.store(false, std::memory_order_relaxed);
    owner.micLowQualityWarning.store(false, std::memory_order_relaxed);

    if (wasapiType == nullptr)
        wasapiType.reset(juce::AudioIODeviceType::createAudioIODeviceType_WASAPI(juce::WASAPIDeviceMode::shared));

    if (wasapiType == nullptr)
    {
        owner.setMicStatus(HwState::Error, "Driver audio WASAPI non disponibile");
        return;
    }

    wasapiType->scanForDevices();
    const auto inNames = wasapiType->getDeviceNames(true);

    {
        const juce::ScopedLock sl(owner.micInfoLock);
        owner.micDeviceList = inNames;
    }

    if (inNames.isEmpty())
    {
        owner.setMicStatus(HwState::Error, "Nessun microfono rilevato");
        return;
    }

    int desiredIdx = owner.micDeviceIndex.load();
    if (owner.preferredMicName.isNotEmpty())
    {
        for (int i = 0; i < inNames.size(); ++i)
        {
            if (inNames[i].equalsIgnoreCase(owner.preferredMicName))
            {
                desiredIdx = i;
                break;
            }
        }
    }

    if (desiredIdx < 0 || desiredIdx >= inNames.size())
    {
        int bestScore = -9999;
        int bestIdx = 0;
        for (int i = 0; i < inNames.size(); ++i)
        {
            const int sc = scoreMicDeviceName(inNames[i]);
            if (sc > bestScore)
            {
                bestScore = sc;
                bestIdx = i;
            }
        }
        desiredIdx = bestIdx;
        owner.micDeviceIndex.store(desiredIdx);
    }

    // Prova prima il dispositivo scelto, poi eventuali alternative se fallisce l'apertura
    int openedIdx = -1;
    for (int attempt = 0; attempt < inNames.size() && !threadShouldExit(); ++attempt)
    {
        const int cand = (desiredIdx + attempt) % inNames.size();
        if (attempt > 0 && scoreMicDeviceName(inNames[cand]) <= -100)
            continue;

        std::unique_ptr<juce::AudioIODevice> dev(wasapiType->createDevice({}, inNames[cand]));
        if (dev != nullptr)
        {
            const int availCh = std::max(1, dev->getInputChannelNames().size());
            juce::BigInteger inChans;
            inChans.setRange(0, juce::jlimit(1, 4, availCh), true);
            juce::BigInteger outChans;

            // Scegli sample rate preferendo 48 kHz -> 44.1 kHz -> default OS
            double targetSr = 0.0;
            const auto rates = dev->getAvailableSampleRates();
            for (double r : rates)
                if (std::abs(r - 48000.0) < 1.0) { targetSr = r; break; }
            if (targetSr <= 0.0)
            {
                for (double r : rates)
                    if (std::abs(r - 44100.0) < 1.0) { targetSr = r; break; }
            }

            // Buffer size compatto a bassa latenza se supportato dal driver
            int targetBuf = 0;
            const auto bufSizes = dev->getAvailableBufferSizes();
            for (int bs : bufSizes)
            {
                if (bs == 256 || bs == 480 || bs == 512)
                {
                    targetBuf = bs;
                    if (bs == 256) break;
                }
            }

            auto err = dev->open(inChans, outChans, targetSr, targetBuf);
            if (err.isNotEmpty() && (targetSr > 0.0 || targetBuf > 0))
                err = dev->open(inChans, outChans, 0.0, 0);

            if (err.isEmpty() && dev->isOpen())
            {
                const double actualSr = dev->getCurrentSampleRate();
                if (actualSr > 0.0 && actualSr <= 22050.0)
                    owner.micLowQualityWarning.store(true, std::memory_order_relaxed);

                dev->start(&owner);
                inDevice = std::move(dev);
                openedIdx = cand;
                break;
            }
        }
    }

    if (inDevice == nullptr)
    {
        owner.setMicStatus(HwState::Error, "Accesso microfono negato (verifica Privacy Windows)");
        return;
    }

    owner.micDeviceIndex.store(openedIdx);
    owner.preferredMicName = inNames[openedIdx];
    {
        const juce::ScopedLock sl(owner.micInfoLock);
        owner.micDeviceName = inNames[openedIdx];
    }
    owner.setMicStatus(HwState::Running, "In ascolto");
}

void MicWorker::closeDevices()
{
    if (inDevice != nullptr)
    {
        inDevice->stop();
        inDevice->close();
        inDevice.reset();
    }
    owner.realMicLevel.store(0.0f);
    owner.realMicPeakRaw.store(0.0f);
    owner.realMicTriggered.store(false);
    owner.micSilentWarning.store(false, std::memory_order_relaxed);
}

// =============================================================================
// CameraWorker
// =============================================================================
CameraWorker::CameraWorker(MainComponent& o)
    : juce::Thread("MiMO Camera Worker"), owner(o)
{
}

CameraWorker::~CameraWorker()
{
    wanted.store(false);
    signalThreadShouldExit();
    notify();
    stopThread(5000);
}

void CameraWorker::setWanted(bool shouldRun)
{
    if (shouldRun && !wanted.load())
        reopenGen.fetch_add(1);
    wanted.store(shouldRun);
    notify();
}

void CameraWorker::requestReopen()
{
    reopenGen.fetch_add(1);
    notify();
}

void CameraWorker::requestRefreshDevices()
{
    refreshGen.fetch_add(1);
    notify();
}

void CameraWorker::setFastShutter(bool enabled)
{
    if (mfCapture != nullptr)
        mfCapture->setFastShutter(enabled);
}

void CameraWorker::refreshDeviceListIfNeeded()
{
    const auto names = juce::CameraDevice::getAvailableDevices();
    bool listChanged = false;
    {
        const juce::ScopedLock sl(owner.cameraInfoLock);
        listChanged = (owner.cameraDeviceList != names);
        owner.cameraDeviceList = names;
    }
    juce::ignoreUnused(listChanged);
}

void CameraWorker::run()
{
   #if JUCE_WINDOWS
    const long hr = CoInitializeEx(nullptr, 0x2 /* COINIT_APARTMENTTHREADED */);
   #endif

    // Popola subito la lista dispositivi all'avvio
    refreshDeviceListIfNeeded();

    int handledGen = -1;
    int noFrameTicks = 0;
    int stalledTicks = 0;
    int hotplugTicks = 0;
    bool hadFrames = false;
    int lastSeenFrameCount = 0;

    while (!threadShouldExit())
    {
        const bool want = wanted.load();
        const int gen = reopenGen.load();
        const int rGen = refreshGen.load();

        if (rGen != lastHandledRefreshGen)
        {
            lastHandledRefreshGen = rGen;
            refreshDeviceListIfNeeded();
        }

        if (!want)
        {
            if (device != nullptr || owner.cameraState.load() != static_cast<int>(HwState::Off))
            {
                closeDevice();
                owner.setCameraStatus(HwState::Off, "Videocamera spenta");
            }
            if (owner.eyeServer != nullptr)
                owner.eyeServer->setCameraReconnecting(false);
            handledGen = -1;
            noFrameTicks = 0;
            stalledTicks = 0;
            hotplugTicks = 0;
            hadFrames = false;
            lastSeenFrameCount = 0;
        }
        else if (gen != handledGen)
        {
            handledGen = gen;
            noFrameTicks = 0;
            stalledTicks = 0;
            hotplugTicks = 0;
            hadFrames = false;
            lastSeenFrameCount = 0;
            closeDevice();
            openDevice();
        }
        else if (mfCapture != nullptr && mfCapture->needsReconnect())
        {
            // Self-Healing rapido (<300ms): disconnessione USB/Wi-Fi rilevata da MediaFoundation!
            if (owner.eyeServer != nullptr)
                owner.eyeServer->setCameraReconnecting(true);
            owner.setCameraStatus(HwState::Starting, "Riconnessione camera in corso...");
            noFrameTicks = 0;
            stalledTicks = 0;
            hadFrames = false;
            closeDevice();
            openDevice();
        }
        else if (device != nullptr || (mfCapture != nullptr && mfCapture->isOpen()))
        {
            const int fc = owner.cameraFrameCounter.load(std::memory_order_relaxed);
            if (fc > 0)
            {
                noFrameTicks = 0;
                if (fc != lastSeenFrameCount)
                {
                    lastSeenFrameCount = fc;
                    stalledTicks = 0;
                    hadFrames = true;
                    if (owner.eyeServer != nullptr)
                        owner.eyeServer->setCameraReconnecting(false);
                }
                else if (hadFrames && ++stalledTicks >= 15) // ~1.2s senza nuovi frame dopo avvio attivo
                {
                    stalledTicks = 0;
                    if (owner.eyeServer != nullptr)
                        owner.eyeServer->setCameraReconnecting(true);
                    owner.setCameraStatus(HwState::Starting, "Riconnessione stream camera...");
                    reopenGen.fetch_add(1);
                }
            }
            else
            {
                if (++noFrameTicks == 24)
                {
                    juce::ScopedLock sl(owner.cameraInfoLock);
                    const juce::String dName = owner.cameraDeviceName;
                    if (dName.containsIgnoreCase("camo"))
                        owner.setCameraStatus(HwState::Starting, "Camo attiva - apri l'app Camo sul telefono");
                    else
                        owner.setCameraStatus(HwState::Starting, "In attesa fotogrammi da: " + dName);
                }
                else if (noFrameTicks >= 60)
                {
                    noFrameTicks = 0;
                    reopenGen.fetch_add(1);
                }
            }
        }
        else
        {
            // Nessuna videocamera aperta (o scollegata): polling hot-plug ogni ~1.1s
            if (++hotplugTicks >= 14)
            {
                hotplugTicks = 0;
                const auto names = juce::CameraDevice::getAvailableDevices();
                {
                    const juce::ScopedLock sl(owner.cameraInfoLock);
                    owner.cameraDeviceList = names;
                }
                if (!names.isEmpty())
                    openDevice();
                else
                    owner.setCameraStatus(HwState::Error, "Nessuna videocamera rilevata (collega webcam o avvia Camo)");
            }
        }

        wait(80);
    }

    closeDevice();

   #if JUCE_WINDOWS
    if (hr >= 0)
        CoUninitialize();
   #endif
}

bool CameraWorker::openDevice()
{
    owner.setCameraStatus(HwState::Starting, "Avvio videocamera...");
    owner.cameraFrameCounter.store(0);

    const auto names = juce::CameraDevice::getAvailableDevices();
    {
        const juce::ScopedLock sl(owner.cameraInfoLock);
        owner.cameraDeviceList = names;
    }

    if (names.isEmpty())
    {
        owner.setCameraStatus(HwState::Error, "Nessuna videocamera rilevata (collega webcam o avvia Camo)");
        return false;
    }

    int desiredIdx = owner.cameraDeviceIndex.load();

    // Se l'utente ha salvato una videocamera per nome (es. Camo), riconnettila anche se l'indice USB cambia
    if (owner.preferredCameraName.isNotEmpty())
    {
        for (int i = 0; i < names.size(); ++i)
        {
            if (names[i].equalsIgnoreCase(owner.preferredCameraName)
                || names[i].containsIgnoreCase(owner.preferredCameraName))
            {
                desiredIdx = i;
                break;
            }
        }
    }

    if (desiredIdx < 0 || desiredIdx >= names.size())
    {
        int bestScore = -9999;
        int bestIdx = 0;
        for (int i = 0; i < names.size(); ++i)
        {
            const int sc = scoreCameraDeviceName(names[i]);
            if (sc > bestScore)
            {
                bestScore = sc;
                bestIdx = i;
            }
        }
        desiredIdx = bestIdx;
        owner.cameraDeviceIndex.store(desiredIdx);
    }

    auto tryOpenAtIndex = [&](int idx) -> std::unique_ptr<juce::CameraDevice>
    {
        const int fov = owner.cameraFovMode;
        std::unique_ptr<juce::CameraDevice> d;
        if (fov == 1) // 4:3 Alta (Corpo Intero - Zero Crop Top/Bottom)
        {
            d.reset(juce::CameraDevice::openDevice(idx, 640, 480, 960, 720, false));
            if (d == nullptr && !threadShouldExit())
                d.reset(juce::CameraDevice::openDevice(idx, 320, 240, 640, 480, false));
        }
        else if (fov == 2) // 16:9 Wide (Sensore Nativo Wide)
        {
            d.reset(juce::CameraDevice::openDevice(idx, 640, 360, 960, 540, false));
            if (d == nullptr && !threadShouldExit())
                d.reset(juce::CameraDevice::openDevice(idx, 640, 360, 1280, 720, false));
        }
        else if (fov == 3) // Verticale Telefono (Portrait Camo / Phone Link)
        {
            d.reset(juce::CameraDevice::openDevice(idx, 320, 480, 720, 1280, false));
            if (d == nullptr && !threadShouldExit())
                d.reset(juce::CameraDevice::openDevice(idx, 160, 240, 1080, 1920, false));
        }
        else // 0 = Auto Intera (FOV Max 16:9 / 4:3 nativo prima di portrait)
        {
            d.reset(juce::CameraDevice::openDevice(idx, 640, 360, 1280, 720, false));
            if (d == nullptr && !threadShouldExit())
                d.reset(juce::CameraDevice::openDevice(idx, 480, 360, 800, 600, false));
            if (d == nullptr && !threadShouldExit())
                d.reset(juce::CameraDevice::openDevice(idx, 320, 480, 720, 1280, false));
        }
        if (d == nullptr && !threadShouldExit())
            d.reset(juce::CameraDevice::openDevice(idx, 160, 120, 1920, 1440, false));
        return d;
    };

    // 1. Backend primario: Windows Media Foundation (MJPG/NV12 @ 60 FPS + Fast-Shutter UVC)
    if (mfCapture == nullptr)
        mfCapture = std::make_unique<MimoMfCameraCapture>();

    if (mfCapture->open(owner.preferredCameraName, desiredIdx, owner.cameraFovMode, owner.cameraFastShutter,
                        [this](const RawCameraFrame& raw) { HardwareManager::processRawWebcamFrame(owner, raw); }))
    {
        const juce::String openedName = mfCapture->getDeviceName().isNotEmpty()
            ? mfCapture->getDeviceName()
            : names[desiredIdx];
        owner.cameraDeviceIndex.store(desiredIdx);
        {
            const juce::ScopedLock sl(owner.cameraInfoLock);
            owner.cameraDeviceName = openedName;
            owner.cameraCaptureFormatDesc = mfCapture->getFormatDescription();
        }
        owner.setCameraStatus(HwState::Running, "Attiva: " + openedName + " (" + mfCapture->getFormatDescription() + ")");
        return true;
    }

    // 2. Fallback compatibilita': DirectShow / juce::CameraDevice
    if (auto d = tryOpenAtIndex(desiredIdx))
    {
        d->addListener(&owner);
        device = std::move(d);
        owner.cameraDeviceIndex.store(desiredIdx);
        {
            const juce::ScopedLock sl(owner.cameraInfoLock);
            owner.cameraDeviceName = names[desiredIdx];
            owner.cameraCaptureFormatDesc = "DirectShow Legacy";
        }
        owner.setCameraStatus(HwState::Running, "Attiva: " + names[desiredIdx]);
        return true;
    }

    // Fallback sulle altre videocamere disponibili solo se quella richiesta e' occupata o assente
    for (int i = 0; i < names.size() && !threadShouldExit(); ++i)
    {
        if (i == desiredIdx)
            continue;

        if (auto d = tryOpenAtIndex(i))
        {
            d->addListener(&owner);
            device = std::move(d);
            owner.cameraDeviceIndex.store(i);
            {
                const juce::ScopedLock sl(owner.cameraInfoLock);
                owner.cameraDeviceName = names[i];
                owner.cameraCaptureFormatDesc = "DirectShow Legacy";
            }
            owner.setCameraStatus(HwState::Running, "Attiva (fallback): " + names[i]);
            return true;
        }
    }

    owner.setCameraStatus(HwState::Error, "Videocamera occupata o bloccata (" + names[desiredIdx] + ")");
    return false;
}

void CameraWorker::closeDevice()
{
    if (mfCapture != nullptr)
        mfCapture->close();

    if (device != nullptr)
    {
        device->removeListener(&owner);
        device.reset();
    }

    const juce::ScopedLock sl(owner.cameraLock);
    owner.latestWebcamImage = juce::Image();
    owner.prevWebcamImage = juce::Image();
    owner.realCameraMotion.store(0.0f);
    owner.realCameraBrightness.store(0.0f);
    owner.cameraCaptureFps.store(0.0f);
    owner.lastCameraFrameMs.store(0);
    owner.hasNewWebcamFrame.store(false);
    owner.cameraFrameCounter.store(0);
}

} // namespace mimo
