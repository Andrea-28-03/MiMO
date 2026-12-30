#include "MimoMfCameraCapture.h"
#include "HardwareWorkers.h"
#include "Win32MmcssGuard.h"

#if JUCE_WINDOWS

#ifndef WIN32_LEAN_AND_MEAN
 #define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
 #define NOMINMAX
#endif
#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <mferror.h>
#include <strmif.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>

namespace mimo
{

namespace
{
template <typename T>
struct ComRef
{
    T* ptr = nullptr;
    ComRef() = default;
    ~ComRef() { reset(); }
    ComRef(const ComRef&) = delete;
    ComRef& operator=(const ComRef&) = delete;
    void reset(T* p = nullptr)
    {
        if (ptr != nullptr)
            ptr->Release();
        ptr = p;
    }
    T** put() { reset(); return &ptr; }
    T* get() const noexcept { return ptr; }
    T* operator->() const noexcept { return ptr; }
    explicit operator bool() const noexcept { return ptr != nullptr; }
};

struct MfScopedSession
{
    bool comInited = false;
    bool mfStarted = false;

    MfScopedSession()
    {
        const HRESULT hrCom = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        comInited = (hrCom == S_OK || hrCom == S_FALSE);
        if (SUCCEEDED(MFStartup(MF_VERSION, MFSTARTUP_NOSOCKET)))
            mfStarted = true;
    }

    ~MfScopedSession()
    {
        if (mfStarted)
            MFShutdown();
        if (comInited)
            CoUninitialize();
    }
};

static juce::String getActivateFriendlyName(IMFActivate* act)
{
    if (act == nullptr)
        return {};
    WCHAR* str = nullptr;
    UINT32 len = 0;
    juce::String out;
    if (SUCCEEDED(act->GetAllocatedString(MF_DEVSOURCE_ATTRIBUTE_FRIENDLY_NAME, &str, &len)) && str != nullptr)
    {
        out = juce::String(str);
        CoTaskMemFree(str);
    }
    return out;
}

static void applyUvcFastShutter(IMFMediaSource* source, bool /*enableFast*/)
{
    // NON impostare MAI esposizione/gain manuali sul driver hardware della webcam:
    // su Windows questi registri UVC restano salvati globalmente per OBS, WhatsApp, Teams, ecc.!
    // Ripristiniamo solo ad Auto/Default se il driver fosse rimasto bloccato in manuale.
    if (source == nullptr)
        return;

    ComRef<IAMCameraControl> camCtrl;
    if (SUCCEEDED(source->QueryInterface(__uuidof(IAMCameraControl), reinterpret_cast<void**>(camCtrl.put()))) && camCtrl)
    {
        const long props[] = { CameraControl_Exposure, CameraControl_Focus, CameraControl_Iris };
        for (long prop : props)
        {
            long minV = 0, maxV = 0, stepV = 1, defV = 0, capFlags = 0;
            if (SUCCEEDED(camCtrl->GetRange(prop, &minV, &maxV, &stepV, &defV, &capFlags)))
            {
                if ((capFlags & CameraControl_Flags_Auto) != 0)
                    camCtrl->Set(prop, defV, CameraControl_Flags_Auto);
            }
        }
    }

    ComRef<IAMVideoProcAmp> procAmp;
    if (SUCCEEDED(source->QueryInterface(__uuidof(IAMVideoProcAmp), reinterpret_cast<void**>(procAmp.put()))) && procAmp)
    {
        const long vProps[] = {
            VideoProcAmp_Brightness, VideoProcAmp_Contrast, VideoProcAmp_Hue,
            VideoProcAmp_Saturation, VideoProcAmp_Sharpness, VideoProcAmp_Gamma,
            VideoProcAmp_WhiteBalance, VideoProcAmp_BacklightCompensation, VideoProcAmp_Gain
        };
        for (long prop : vProps)
        {
            long minV = 0, maxV = 0, stepV = 1, defV = 0, capFlags = 0;
            if (SUCCEEDED(procAmp->GetRange(prop, &minV, &maxV, &stepV, &defV, &capFlags)))
            {
                const long flag = ((capFlags & VideoProcAmp_Flags_Auto) != 0)
                    ? VideoProcAmp_Flags_Auto
                    : VideoProcAmp_Flags_Manual;
                procAmp->Set(prop, defV, flag);
            }
        }
    }
}

static int scoreNativeMediaType(UINT32 w, UINT32 h, double fps, const GUID& sub, int fovMode)
{
    if (w < 320 || h < 240)
        return -10000;

    int score = 0;

    // Priorita' assoluta a 50-60 FPS reali!
    if (fps >= 48.0)
        score += 10000;
    else if (fps >= 28.0)
        score += 3000;
    else
        score += static_cast<int>(fps * 40.0);

    // Formato: NV12 / MJPG battono nettamente YUY2 compresso su USB
    if (sub == MFVideoFormat_NV12)
        score += 2500;
    else if (sub == MFVideoFormat_MJPG)
        score += 2400;
    else if (sub == MFVideoFormat_RGB32 || sub == MFVideoFormat_ARGB32 || sub == MFVideoFormat_RGB24)
        score += 1800;
    else if (sub == MFVideoFormat_YUY2 || sub == MFVideoFormat_UYVY)
        score += 400;
    else
        return -5000;

    const double aspect = static_cast<double>(w) / static_cast<double>(std::max<UINT32>(1, h));
    const bool isPortrait = (h > w);
    const bool is4by3 = std::abs(aspect - (4.0 / 3.0)) < 0.14;
    const bool is16by9 = std::abs(aspect - (16.0 / 9.0)) < 0.14;

    if (fovMode == 1) // 4:3 Alta (Corpo Intero)
    {
        if (is4by3) score += 1600;
        else if (!isPortrait) score += 200;
    }
    else if (fovMode == 2) // 16:9 Wide
    {
        if (is16by9) score += 1600;
        else if (!isPortrait) score += 200;
    }
    else if (fovMode == 3) // Verticale Telefono
    {
        if (isPortrait) score += 2200;
    }
    else // Auto Intera
    {
        if (is16by9 || is4by3) score += 1200;
    }

    // Sweet spot risoluzione: 1280x720 o 640x480 / 960x720 (evita 4K troppo pesante su CPU copy)
    if (w == 1280 && h == 720) score += 900;
    else if (w == 960 && h == 720) score += 850;
    else if (w == 640 && h == 480) score += 800;
    else if (w == 640 && h == 360) score += 720;
    else if (w == 720 && h == 1280 && fovMode == 3) score += 900;
    else if (w <= 1280 && h <= 1280) score += 500;
    else if (w >= 1920 || h >= 1920) score += 150;

    return score;
}

static const char* subtypeShortName(const GUID& sub)
{
    if (sub == MFVideoFormat_MJPG) return "MJPG";
    if (sub == MFVideoFormat_NV12) return "NV12";
    if (sub == MFVideoFormat_YUY2) return "YUY2";
    if (sub == MFVideoFormat_UYVY) return "UYVY";
    if (sub == MFVideoFormat_RGB32 || sub == MFVideoFormat_ARGB32) return "RGB32";
    if (sub == MFVideoFormat_RGB24) return "RGB24";
    return "RAW";
}

} // namespace

class MimoMfCameraCapture::Impl : public juce::Thread
{
public:
    Impl() : juce::Thread("MiMOMfCameraReader") {}

    ~Impl() override
    {
        close();
    }

    bool open(const juce::String& preferredDeviceName,
              int deviceIdxFallback,
              int fovMode,
              bool fastShutterInit,
              FrameCallback cb)
    {
        close();

        requestedName = preferredDeviceName;
        requestedIdx = deviceIdxFallback;
        requestedFov = fovMode;
        fastShutterRequested.store(fastShutterInit, std::memory_order_release);
        lastAppliedFastShutter = fastShutterInit;
        callback = std::move(cb);
        rawCallback = nullptr;
        reconnectNeeded.store(false, std::memory_order_release);
        openDoneEvent.reset();
        openSucceeded.store(false, std::memory_order_release);

        startThread(juce::Thread::Priority::high);
        openDoneEvent.wait(1500);
        return openSucceeded.load(std::memory_order_acquire);
    }

    bool openRaw(const juce::String& preferredDeviceName,
                 int deviceIdxFallback,
                 int fovMode,
                 bool fastShutterInit,
                 RawFrameCallback cb)
    {
        close();

        requestedName = preferredDeviceName;
        requestedIdx = deviceIdxFallback;
        requestedFov = fovMode;
        fastShutterRequested.store(fastShutterInit, std::memory_order_release);
        lastAppliedFastShutter = fastShutterInit;
        callback = nullptr;
        rawCallback = std::move(cb);
        reconnectNeeded.store(false, std::memory_order_release);
        openDoneEvent.reset();
        openSucceeded.store(false, std::memory_order_release);

        startThread(juce::Thread::Priority::high);
        openDoneEvent.wait(1500);
        return openSucceeded.load(std::memory_order_acquire);
    }

    void close()
    {
        signalThreadShouldExit();
        stopThread(3000);
        opened.store(false, std::memory_order_release);
        reconnectNeeded.store(false, std::memory_order_release);
    }

    void setFastShutter(bool enabled)
    {
        fastShutterRequested.store(enabled, std::memory_order_release);
    }

    bool isOpen() const noexcept { return opened.load(std::memory_order_acquire); }
    bool needsReconnect() const noexcept { return reconnectNeeded.load(std::memory_order_acquire); }
    int getNegotiatedFps() const noexcept { return negotiatedFps.load(std::memory_order_relaxed); }

    juce::String getDeviceName() const
    {
        const juce::ScopedLock sl(infoLock);
        return deviceName;
    }

    juce::String getFormatDescription() const
    {
        const juce::ScopedLock sl(infoLock);
        return formatDesc;
    }

private:
    void run() override
    {
        ScopedMmcssTask mmcss(L"Capture");
        MfScopedSession session;
        if (!session.mfStarted)
        {
            openDoneEvent.signal();
            return;
        }

        ComRef<IMFAttributes> enumAttrs;
        if (FAILED(MFCreateAttributes(enumAttrs.put(), 1)))
        {
            openDoneEvent.signal();
            return;
        }
        enumAttrs->SetGUID(MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE, MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE_VIDCAP_GUID);

        IMFActivate** devices = nullptr;
        UINT32 count = 0;
        if (FAILED(MFEnumDeviceSources(enumAttrs.get(), &devices, &count)) || count == 0 || devices == nullptr)
        {
            openDoneEvent.signal();
            return;
        }

        int targetIdx = -1;
        if (requestedName.isNotEmpty())
        {
            for (UINT32 i = 0; i < count; ++i)
            {
                const juce::String name = getActivateFriendlyName(devices[i]);
                if (name.equalsIgnoreCase(requestedName) || name.containsIgnoreCase(requestedName))
                {
                    targetIdx = static_cast<int>(i);
                    break;
                }
            }
        }
        if (targetIdx < 0 && requestedIdx >= 0 && requestedIdx < static_cast<int>(count))
            targetIdx = requestedIdx;
        if (targetIdx < 0)
        {
            int bestSc = -9999;
            for (UINT32 i = 0; i < count; ++i)
            {
                const int sc = scoreCameraDeviceName(getActivateFriendlyName(devices[i]));
                if (sc > bestSc)
                {
                    bestSc = sc;
                    targetIdx = static_cast<int>(i);
                }
            }
        }

        ComRef<IMFMediaSource> source;
        juce::String chosenName;
        if (targetIdx >= 0 && targetIdx < static_cast<int>(count))
        {
            chosenName = getActivateFriendlyName(devices[targetIdx]);
            devices[targetIdx]->ActivateObject(__uuidof(IMFMediaSource), reinterpret_cast<void**>(source.put()));
        }

        for (UINT32 i = 0; i < count; ++i)
            devices[i]->Release();
        CoTaskMemFree(devices);

        if (!source)
        {
            openDoneEvent.signal();
            return;
        }

        // Ripristina sempre Auto Exposure/Gain se Fast-Shutter e' OFF (evita webcam bloccata scura!)
        applyUvcFastShutter(source.get(), lastAppliedFastShutter);

        // Helper per creare SourceReader con conversione colore hardware/software attiva (NV12/YUY2/MJPG -> RGB32)
        // Cosi' Windows Media Foundation NON fallisce cadendo nel vecchio DirectShow a 3-4 frame di buffer!
        static constexpr GUID kAdvVideoProc = { 0x0f81ef2c, 0xb7d7, 0x4929, { 0xa7, 0xf6, 0x46, 0xf2, 0x7e, 0x9d, 0x9b, 0x52 } };
        auto createReaderWithMode = [&](bool useAdvanced, ComRef<IMFSourceReader>& outReader,
                                        int& outBestIdx, UINT32& outBestW, UINT32& outBestH,
                                        double& outBestFps, GUID& outBestSub) -> bool
        {
            outReader.reset();
            ComRef<IMFAttributes> readerAttrs;
            MFCreateAttributes(readerAttrs.put(), 3);
            if (readerAttrs)
            {
                readerAttrs->SetUINT32(MF_LOW_LATENCY, TRUE);
                if (useAdvanced)
                {
                    readerAttrs->SetUINT32(MF_READWRITE_ENABLE_HARDWARE_TRANSFORMS, TRUE);
                    readerAttrs->SetUINT32(kAdvVideoProc, TRUE);
                }
                else
                {
                    readerAttrs->SetUINT32(MF_SOURCE_READER_ENABLE_VIDEO_PROCESSING, TRUE);
                }
            }

            if (FAILED(MFCreateSourceReaderFromMediaSource(source.get(), readerAttrs.get(), outReader.put())) || !outReader)
                return false;

            outBestIdx = -1;
            int bestTypeScore = -999999;
            outBestW = 0; outBestH = 0; outBestFps = 0.0; outBestSub = MFVideoFormat_NV12;

            for (DWORD idx = 0; idx < 128; ++idx)
            {
                ComRef<IMFMediaType> mt;
                if (FAILED(outReader->GetNativeMediaType(MF_SOURCE_READER_FIRST_VIDEO_STREAM, idx, mt.put())) || !mt)
                    break;
                GUID sub = {};
                if (FAILED(mt->GetGUID(MF_MT_SUBTYPE, &sub)))
                    continue;
                UINT32 w = 0, h = 0;
                if (FAILED(MFGetAttributeSize(mt.get(), MF_MT_FRAME_SIZE, &w, &h)))
                    continue;
                UINT32 fpsNum = 30, fpsDen = 1;
                double fps = 30.0;
                if (SUCCEEDED(MFGetAttributeRatio(mt.get(), MF_MT_FRAME_RATE, &fpsNum, &fpsDen)) && fpsDen > 0)
                    fps = static_cast<double>(fpsNum) / static_cast<double>(fpsDen);
                const int sc = scoreNativeMediaType(w, h, fps, sub, requestedFov);
                if (sc > bestTypeScore)
                {
                    bestTypeScore = sc;
                    outBestIdx = static_cast<int>(idx);
                    outBestW = w; outBestH = h; outBestFps = fps; outBestSub = sub;
                }
            }

            if (outBestIdx >= 0)
            {
                ComRef<IMFMediaType> chosenMt;
                if (SUCCEEDED(outReader->GetNativeMediaType(MF_SOURCE_READER_FIRST_VIDEO_STREAM, static_cast<DWORD>(outBestIdx), chosenMt.put())) && chosenMt)
                    outReader->SetCurrentMediaType(MF_SOURCE_READER_FIRST_VIDEO_STREAM, nullptr, chosenMt.get());
            }

            ComRef<IMFMediaType> outMt;
            MFCreateMediaType(outMt.put());
            if (!outMt)
                return false;
            outMt->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video);
            outMt->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_RGB32);
            return SUCCEEDED(outReader->SetCurrentMediaType(MF_SOURCE_READER_FIRST_VIDEO_STREAM, nullptr, outMt.get()));
        };

        ComRef<IMFSourceReader> reader;
        int bestTypeIdx = -1;
        UINT32 bestW = 0, bestH = 0;
        double bestFps = 0.0;
        GUID bestSub = MFVideoFormat_NV12;

        if (!createReaderWithMode(true, reader, bestTypeIdx, bestW, bestH, bestFps, bestSub))
        {
            if (!createReaderWithMode(false, reader, bestTypeIdx, bestW, bestH, bestFps, bestSub))
            {
                source->Shutdown();
                openDoneEvent.signal();
                return;
            }
        }

        ComRef<IMFMediaType> actualMt;
        UINT32 outW = bestW, outH = bestH;
        LONG defaultStride = 0;
        if (SUCCEEDED(reader->GetCurrentMediaType(MF_SOURCE_READER_FIRST_VIDEO_STREAM, actualMt.put())) && actualMt)
        {
            MFGetAttributeSize(actualMt.get(), MF_MT_FRAME_SIZE, &outW, &outH);
            UINT32 stVal = 0;
            if (SUCCEEDED(actualMt->GetUINT32(MF_MT_DEFAULT_STRIDE, &stVal)))
                defaultStride = static_cast<LONG>(stVal);
        }

        if (outW == 0 || outH == 0)
        {
            source->Shutdown();
            openDoneEvent.signal();
            return;
        }
        if (defaultStride == 0)
            defaultStride = static_cast<LONG>(outW * 4u);

        {
            const juce::ScopedLock sl(infoLock);
            deviceName = chosenName;
            formatDesc = juce::String("MF ") + subtypeShortName(bestSub) + " "
                       + juce::String(static_cast<int>(outW)) + "x" + juce::String(static_cast<int>(outH))
                       + " @ " + juce::String(juce::roundToInt(bestFps)) + "fps";
        }
        negotiatedFps.store(juce::roundToInt(bestFps), std::memory_order_relaxed);
        opened.store(true, std::memory_order_release);
        openSucceeded.store(true, std::memory_order_release);
        openDoneEvent.signal();

        int consecutiveErrors = 0;
        while (!threadShouldExit())
        {
            DWORD streamIdx = 0;
            DWORD flags = 0;
            LONGLONG llTimestamp = 0;
            ComRef<IMFSample> sample;
            const HRESULT hr = reader->ReadSample(MF_SOURCE_READER_FIRST_VIDEO_STREAM, 0,
                                                  &streamIdx, &flags, &llTimestamp, sample.put());
            if (hr == MF_E_VIDEO_RECORDING_DEVICE_INVALIDATED
                || (flags & (MF_SOURCE_READERF_ERROR | MF_SOURCE_READERF_ENDOFSTREAM)) != 0)
            {
                if (!threadShouldExit())
                    reconnectNeeded.store(true, std::memory_order_release);
                break;
            }
            if (FAILED(hr))
            {
                if (threadShouldExit())
                    break;
                if (++consecutiveErrors >= 8)
                {
                    reconnectNeeded.store(true, std::memory_order_release);
                    break;
                }
                juce::Thread::sleep(5);
                continue;
            }
            consecutiveErrors = 0;
            if ((flags & MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED) != 0)
            {
                ComRef<IMFMediaType> newMt;
                if (SUCCEEDED(reader->GetCurrentMediaType(MF_SOURCE_READER_FIRST_VIDEO_STREAM, newMt.put())) && newMt)
                {
                    MFGetAttributeSize(newMt.get(), MF_MT_FRAME_SIZE, &outW, &outH);
                    UINT32 stVal = 0;
                    if (SUCCEEDED(newMt->GetUINT32(MF_MT_DEFAULT_STRIDE, &stVal)))
                        defaultStride = static_cast<LONG>(stVal);
                }
            }
            if (!sample)
                continue;

            ComRef<IMFMediaBuffer> buf;
            if (FAILED(sample->ConvertToContiguousBuffer(buf.put())) || !buf)
                continue;

            BYTE* rawBytes = nullptr;
            LONG actualStride = defaultStride;
            DWORD curLen = 0;
            bool locked2D = false;

            ComRef<IMF2DBuffer> buf2D;
            if (SUCCEEDED(buf->QueryInterface(__uuidof(IMF2DBuffer), reinterpret_cast<void**>(buf2D.put()))) && buf2D)
            {
                if (SUCCEEDED(buf2D->Lock2D(&rawBytes, &actualStride)))
                    locked2D = true;
            }

            if (!locked2D)
            {
                DWORD maxLen = 0;
                if (FAILED(buf->Lock(&rawBytes, &maxLen, &curLen)) || rawBytes == nullptr)
                    continue;
            }

            if (rawBytes != nullptr && outW > 0 && outH > 0)
            {
                const uint64_t capTsUs = (llTimestamp > 0)
                    ? static_cast<uint64_t>(llTimestamp / 10LL)
                    : static_cast<uint64_t>(juce::Time::getMillisecondCounterHiRes() * 1000.0);

                if (rawCallback)
                {
                    // Zero-copy raw BGRA callback (con gestione sicura top-down / bottom-up stride)
                    const uint8_t* topPtr = rawBytes;
                    int signedStride = static_cast<int>(actualStride);
                    if (!locked2D && actualStride < 0)
                    {
                        const int absStride = std::abs(static_cast<int>(actualStride));
                        topPtr = rawBytes + static_cast<ptrdiff_t>(outH - 1) * static_cast<ptrdiff_t>(absStride);
                        signedStride = -absStride;
                    }
                    RawCameraFrame raw;
                    raw.bgraBytes = topPtr;
                    raw.width = static_cast<int>(outW);
                    raw.height = static_cast<int>(outH);
                    raw.strideBytes = signedStride;
                    raw.captureTimestampUs = capTsUs;
                    rawCallback(raw);
                }
                else if (callback)
                {
                    juce::Image frame(juce::Image::RGB, static_cast<int>(outW), static_cast<int>(outH), false);
                    {
                        juce::Image::BitmapData bd(frame, juce::Image::BitmapData::writeOnly);
                        const int absStride = std::abs(static_cast<int>(actualStride));
                        for (UINT32 y = 0; y < outH; ++y)
                        {
                            const BYTE* srcLine = nullptr;
                            if (locked2D)
                                srcLine = rawBytes + static_cast<ptrdiff_t>(y) * static_cast<ptrdiff_t>(actualStride);
                            else if (actualStride < 0)
                                srcLine = rawBytes + static_cast<ptrdiff_t>(outH - 1 - y) * static_cast<ptrdiff_t>(absStride);
                            else
                                srcLine = rawBytes + static_cast<ptrdiff_t>(y) * static_cast<ptrdiff_t>(absStride);
                            auto* dstLine = reinterpret_cast<juce::PixelRGB*>(bd.getLinePointer(static_cast<int>(y)));
                            for (UINT32 x = 0; x < outW; ++x)
                            {
                                const BYTE b = srcLine[x * 4 + 0];
                                const BYTE g = srcLine[x * 4 + 1];
                                const BYTE r = srcLine[x * 4 + 2];
                                dstLine[x].setARGB(255, r, g, b);
                            }
                        }
                    }
                    callback(frame);
                }
            }

            if (locked2D && buf2D)
                buf2D->Unlock2D();
            else
                buf->Unlock();
        }

        if (lastAppliedFastShutter)
            applyUvcFastShutter(source.get(), false);
        opened.store(false, std::memory_order_release);
        reader.reset();
        source->Shutdown();
    }

    juce::String requestedName;
    int requestedIdx = -1;
    int requestedFov = 0;
    std::atomic<bool> fastShutterRequested { false };
    bool lastAppliedFastShutter = false;
    FrameCallback callback;
    RawFrameCallback rawCallback;

    juce::WaitableEvent openDoneEvent;
    std::atomic<bool> openSucceeded { false };
    std::atomic<bool> opened { false };
    std::atomic<bool> reconnectNeeded { false };
    std::atomic<int> negotiatedFps { 0 };

    mutable juce::CriticalSection infoLock;
    juce::String deviceName;
    juce::String formatDesc;
};

MimoMfCameraCapture::MimoMfCameraCapture() : impl(std::make_unique<Impl>()) {}
MimoMfCameraCapture::~MimoMfCameraCapture() = default;

bool MimoMfCameraCapture::open(const juce::String& preferredDeviceName,
                               int deviceIdxFallback,
                               int fovMode,
                               bool fastShutter,
                               FrameCallback onFrame)
{
    return impl->open(preferredDeviceName, deviceIdxFallback, fovMode, fastShutter, std::move(onFrame));
}

bool MimoMfCameraCapture::open(const juce::String& preferredDeviceName,
                               int deviceIdxFallback,
                               int fovMode,
                               bool fastShutter,
                               RawFrameCallback onRawFrame)
{
    return impl->openRaw(preferredDeviceName, deviceIdxFallback, fovMode, fastShutter, std::move(onRawFrame));
}

void MimoMfCameraCapture::close() { impl->close(); }
void MimoMfCameraCapture::setFastShutter(bool enabled) { impl->setFastShutter(enabled); }
bool MimoMfCameraCapture::isOpen() const noexcept { return impl->isOpen(); }
bool MimoMfCameraCapture::needsReconnect() const noexcept { return impl->needsReconnect(); }
juce::String MimoMfCameraCapture::getDeviceName() const { return impl->getDeviceName(); }
juce::String MimoMfCameraCapture::getFormatDescription() const { return impl->getFormatDescription(); }
int MimoMfCameraCapture::getNegotiatedFps() const noexcept { return impl->getNegotiatedFps(); }

juce::StringArray MimoMfCameraCapture::getAvailableDeviceNames()
{
    juce::StringArray names;
    MfScopedSession session;
    if (!session.mfStarted)
        return names;

    ComRef<IMFAttributes> enumAttrs;
    if (FAILED(MFCreateAttributes(enumAttrs.put(), 1)))
        return names;
    enumAttrs->SetGUID(MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE, MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE_VIDCAP_GUID);

    IMFActivate** devices = nullptr;
    UINT32 count = 0;
    if (SUCCEEDED(MFEnumDeviceSources(enumAttrs.get(), &devices, &count)) && devices != nullptr)
    {
        for (UINT32 i = 0; i < count; ++i)
        {
            const juce::String n = getActivateFriendlyName(devices[i]);
            if (n.isNotEmpty())
                names.add(n);
            devices[i]->Release();
        }
        CoTaskMemFree(devices);
    }
    return names;
}

} // namespace mimo

#else

namespace mimo
{
class MimoMfCameraCapture::Impl {};
MimoMfCameraCapture::MimoMfCameraCapture() = default;
MimoMfCameraCapture::~MimoMfCameraCapture() = default;
bool MimoMfCameraCapture::open(const juce::String&, int, int, bool, FrameCallback) { return false; }
bool MimoMfCameraCapture::open(const juce::String&, int, int, bool, RawFrameCallback) { return false; }
void MimoMfCameraCapture::close() {}
void MimoMfCameraCapture::setFastShutter(bool) {}
bool MimoMfCameraCapture::isOpen() const noexcept { return false; }
bool MimoMfCameraCapture::needsReconnect() const noexcept { return false; }
juce::String MimoMfCameraCapture::getDeviceName() const { return {}; }
juce::String MimoMfCameraCapture::getFormatDescription() const { return {}; }
int MimoMfCameraCapture::getNegotiatedFps() const noexcept { return 0; }
juce::StringArray MimoMfCameraCapture::getAvailableDeviceNames() { return {}; }
} // namespace mimo

#endif
