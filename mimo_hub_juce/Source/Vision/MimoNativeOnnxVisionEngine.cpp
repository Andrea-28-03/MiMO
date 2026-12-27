#include "MimoNativeOnnxVisionEngine.h"
#include <algorithm>
#include <cmath>
#include <cstring>

#if JUCE_WINDOWS && defined(MIMO_HAS_NATIVE_ONNX_C_API)
 #ifndef WIN32_LEAN_AND_MEAN
  #define WIN32_LEAN_AND_MEAN
 #endif
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
 #include <onnxruntime_c_api.h>
#endif

namespace mimo
{

namespace
{
constexpr float kPi = 3.14159265358979323846f;

struct OneEuro1D
{
    float minCutoff = 1.0f;
    float beta = 7.5f;
    float dCutoff = 1.0f;
    float xPrev = 0.0f;
    float dxPrev = 0.0f;
    double tPrev = 0.0;
    bool initialized = false;

    void reset() noexcept
    {
        initialized = false;
        dxPrev = 0.0f;
        tPrev = 0.0;
    }

    static float alpha(float cutoff, float dt) noexcept
    {
        const float tau = 1.0f / (2.0f * kPi * std::max(1e-4f, cutoff));
        return 1.0f / (1.0f + tau / std::max(1e-4f, dt));
    }

    float filter(float x, double t, float leadSec = 0.0f, float maxLead = 0.045f) noexcept
    {
        if (!initialized)
        {
            initialized = true;
            xPrev = x;
            dxPrev = 0.0f;
            tPrev = t;
            return x;
        }
        // Micro-deadzone morbida da fermo: assorbe il ronzio sub-millimetrico di SimCC senza perdere scatti veloci
        if (std::abs(x - xPrev) < 0.0012f && std::abs(dxPrev) < 0.08f)
            x = xPrev + 0.15f * (x - xPrev);

        const float dt = juce::jlimit(0.001f, 0.25f, static_cast<float>(t - tPrev));
        tPrev = t;
        const float dx = (x - xPrev) / dt;
        const float ad = alpha(dCutoff, dt);
        const float dxHat = ad * dx + (1.0f - ad) * dxPrev;
        dxPrev = dxHat;
        const float cutoff = minCutoff + beta * std::abs(dxHat);
        const float a = alpha(cutoff, dt);
        const float xHat = a * x + (1.0f - a) * xPrev;
        xPrev = xHat;
        if (leadSec > 0.0f && std::abs(dxHat) > 0.45f)
            return xHat + juce::jlimit(-maxLead, maxLead, dxHat * leadSec);
        return xHat;
    }
};

struct HandFilterBank
{
    std::array<std::array<OneEuro1D, 2>, 21> lm {};
    std::array<OneEuro1D, 5> flex {};
    std::array<OneEuro1D, 4> pinch {};
    OneEuro1D fist;
    OneEuro1D tilt;
    std::array<bool, 4> pinchState {};
    std::array<double, 4> lastPinchFireT {};
    std::array<float, 4> prevPinchDist { 0.6f, 0.6f, 0.6f, 0.6f };
    std::array<HandLandmark, 21> prevLms {};
    std::array<float, 21> prevRelX {};
    std::array<float, 21> prevRelY {};
    bool hasPrevLms = false;
    int lockedFrames = 0;
    int lostFrames = 0;
    int oppVotes = 0;
    NativeHandOutput lastOutput {};
    float lastPalmX = 0.5f;
    float lastPalmY = 0.5f;
    double lastT = 0.0;
    float vx = 0.0f;
    float vy = 0.0f;
    bool active = false;

    HandFilterBank()
    {
        for (auto& pt : lm)
        {
            pt[0].minCutoff = 0.75f; pt[0].beta = 4.5f; pt[0].dCutoff = 1.0f;
            pt[1].minCutoff = 0.75f; pt[1].beta = 4.5f; pt[1].dCutoff = 1.0f;
        }
        for (auto& f : flex) { f.minCutoff = 3.2f; f.beta = 4.5f; }
        for (auto& p : pinch) { p.minCutoff = 3.2f; p.beta = 6.0f; }
        fist.minCutoff = 3.2f; fist.beta = 4.0f;
        tilt.minCutoff = 2.8f; tilt.beta = 3.0f;
    }

    void reset() noexcept
    {
        for (auto& pt : lm) { pt[0].reset(); pt[1].reset(); }
        for (auto& f : flex) f.reset();
        for (auto& p : pinch) p.reset();
        fist.reset();
        tilt.reset();
        pinchState.fill(false);
        prevPinchDist.fill(0.6f);
        prevRelX.fill(0.0f);
        prevRelY.fill(0.0f);
        hasPrevLms = false;
        lockedFrames = 0;
        lostFrames = 0;
        oppVotes = 0;
        lastOutput = NativeHandOutput {};
        vx = 0.0f;
        vy = 0.0f;
        active = false;
    }
};

struct BBoxF
{
    float x1 = 0.0f, y1 = 0.0f, x2 = 0.0f, y2 = 0.0f, score = 0.0f;
};

static float dist2d(float x1, float y1, float x2, float y2) noexcept
{
    return std::hypot(x2 - x1, y2 - y1);
}

static float angle2dDeg(const HandLandmark& a, const HandLandmark& b, const HandLandmark& c, float aspect) noexcept
{
    const float v1x = (a.x - b.x) * aspect, v1y = a.y - b.y;
    const float v2x = (c.x - b.x) * aspect, v2y = c.y - b.y;
    const float n1 = std::hypot(v1x, v1y) + 1e-6f;
    const float n2 = std::hypot(v2x, v2y) + 1e-6f;
    const float dot = juce::jlimit(-1.0f, 1.0f, (v1x * v2x + v1y * v2y) / (n1 * n2));
    return std::acos(dot) * (180.0f / kPi);
}

static float bboxIoU(const BBoxF& a, const BBoxF& b) noexcept
{
    const float xx1 = std::max(a.x1, b.x1);
    const float yy1 = std::max(a.y1, b.y1);
    const float xx2 = std::min(a.x2, b.x2);
    const float yy2 = std::min(a.y2, b.y2);
    const float inter = std::max(0.0f, xx2 - xx1) * std::max(0.0f, yy2 - yy1);
    const float areaA = std::max(0.0f, a.x2 - a.x1) * std::max(0.0f, a.y2 - a.y1);
    const float areaB = std::max(0.0f, b.x2 - b.x1) * std::max(0.0f, b.y2 - b.y1);
    return inter / (areaA + areaB - inter + 1e-6f);
}

static void blendBbox(BBoxF& cur, bool& hasCur, const BBoxF& target, float alpha, float deadbandPx) noexcept
{
    if (!hasCur)
    {
        cur = target;
        hasCur = true;
        return;
    }
    if (bboxIoU(cur, target) < 0.35f)
    {
        cur = target;
        return;
    }
    const float maxDiff = std::max({
        std::abs(target.x1 - cur.x1),
        std::abs(target.y1 - cur.y1),
        std::abs(target.x2 - cur.x2),
        std::abs(target.y2 - cur.y2)
    });
    // Deadband rigida: evita che la finestra di crop oscilli continuamente ridimensionando tutti i 133 keypoint
    if (maxDiff < deadbandPx)
        return;

    cur.x1 += alpha * (target.x1 - cur.x1);
    cur.y1 += alpha * (target.y1 - cur.y1);
    cur.x2 += alpha * (target.x2 - cur.x2);
    cur.y2 += alpha * (target.y2 - cur.y2);
    cur.score = target.score;
}

static std::vector<BBoxF> nmsBoxes(std::vector<BBoxF>& boxes, float iouThr = 0.45f)
{
    std::sort(boxes.begin(), boxes.end(), [](const BBoxF& a, const BBoxF& b) { return a.score > b.score; });
    std::vector<BBoxF> kept;
    kept.reserve(boxes.size());
    for (const auto& b : boxes)
    {
        bool drop = false;
        const float areaB = std::max(0.0f, b.x2 - b.x1) * std::max(0.0f, b.y2 - b.y1);
        for (const auto& k : kept)
        {
            const float xx1 = std::max(b.x1, k.x1);
            const float yy1 = std::max(b.y1, k.y1);
            const float xx2 = std::min(b.x2, k.x2);
            const float yy2 = std::min(b.y2, k.y2);
            const float inter = std::max(0.0f, xx2 - xx1) * std::max(0.0f, yy2 - yy1);
            const float areaK = std::max(0.0f, k.x2 - k.x1) * std::max(0.0f, k.y2 - k.y1);
            const float iou = inter / (areaB + areaK - inter + 1e-6f);
            if (iou > iouThr) { drop = true; break; }
        }
        if (!drop) kept.push_back(b);
    }
    return kept;
}
} // namespace

struct MimoNativeOnnxVisionEngine::Impl
{
    std::array<HandFilterBank, 2> handFilters {};
    bool hasTrackedBbox = false;
    BBoxF trackedBbox {};
    bool hasSmoothBbox = false;
    BBoxF smoothBbox {};
    int frameIdx = 0;
    int missFrames = 0;

#if JUCE_WINDOWS && defined(MIMO_HAS_NATIVE_ONNX_C_API)
    using GetApiBaseFn = const OrtApiBase* (ORT_API_CALL*)(void);
    using AppendDmlFn = OrtStatus* (ORT_API_CALL*)(OrtSessionOptions*, int);

    HMODULE ortDll = nullptr;
    const OrtApi* api = nullptr;
    OrtEnv* env = nullptr;
    OrtMemoryInfo* memInfo = nullptr;
    OrtSession* detSess = nullptr;
    OrtSession* poseSess = nullptr;

    std::string detInName;
    std::string detOutName;
    std::string poseInName;
    std::string poseOutNameX;
    std::string poseOutNameY;

    int detH = 416, detW = 416;
    int poseW = 192, poseH = 256;

    std::vector<float> detInputBuf;
    std::vector<float> poseInputBuf;
    std::vector<float> yoloxGridX, yoloxGridY, yoloxStride;

    static juce::File findDllFile(const juce::String& name)
    {
        const juce::File exeDir = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
        const juce::String localApp = juce::SystemStats::getEnvironmentVariable("LOCALAPPDATA", "");
        juce::Array<juce::File> dirs;
        dirs.add(exeDir);
        if (localApp.isNotEmpty())
        {
            dirs.add(juce::File(localApp).getChildFile("MiMOHub"));
            dirs.add(juce::File(localApp).getChildFile("MiMOHub/eye_env/Lib/site-packages/onnxruntime/capi"));
        }
        for (const auto& d : dirs)
        {
            const auto f = d.getChildFile(name);
            if (f.existsAsFile()) return f;
        }
        return {};
    }

    static juce::File findModelFile(const juce::String& name)
    {
        const juce::String localApp = juce::SystemStats::getEnvironmentVariable("LOCALAPPDATA", "");
        const juce::File exeDir = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
        juce::Array<juce::File> dirs;
        if (localApp.isNotEmpty())
            dirs.add(juce::File(localApp).getChildFile("MiMOHub/Resources/onnx_models"));
        dirs.add(exeDir.getChildFile("Resources/onnx_models"));
        for (const auto& d : dirs)
        {
            const auto f = d.getChildFile(name);
            if (f.existsAsFile()) return f;
        }
        return {};
    }

    void checkAndRelease(OrtStatus* st)
    {
        if (st != nullptr && api != nullptr)
            api->ReleaseStatus(st);
    }

    bool init(bool& outGpu, juce::String& outErr, juce::String& outLabel)
    {
        outGpu = false;
        const auto dllFile = findDllFile("onnxruntime.dll");
        const auto detFile = findModelFile("det_person.onnx");
        const auto poseFile = findModelFile("rtmw_wholebody.onnx");
        if (!dllFile.existsAsFile())
        {
            outErr = "onnxruntime.dll non trovata";
            return false;
        }
        if (!detFile.existsAsFile() || !poseFile.existsAsFile())
        {
            outErr = "Modelli ONNX mancanti in Resources/onnx_models";
            return false;
        }

        // Assicura che DirectML.dll nella stessa cartella venga risolta dal loader Windows
        SetDllDirectoryW(dllFile.getParentDirectory().getFullPathName().toWideCharPointer());
        ortDll = LoadLibraryW(dllFile.getFullPathName().toWideCharPointer());
        SetDllDirectoryW(nullptr);
        if (ortDll == nullptr)
        {
            outErr = "LoadLibrary onnxruntime.dll fallito";
            return false;
        }

        auto getBase = reinterpret_cast<GetApiBaseFn>(GetProcAddress(ortDll, "OrtGetApiBase"));
        if (getBase == nullptr)
        {
            outErr = "OrtGetApiBase mancante";
            return false;
        }
        api = getBase()->GetApi(17);
        if (api == nullptr)
            api = getBase()->GetApi(ORT_API_VERSION);
        if (api == nullptr)
        {
            outErr = "OrtApi non disponibile";
            return false;
        }

        OrtStatus* st = api->CreateEnv(ORT_LOGGING_LEVEL_ERROR, "MiMONativeOnnx", &env);
        if (st != nullptr || env == nullptr)
        {
            checkAndRelease(st);
            outErr = "CreateEnv fallito";
            return false;
        }

        st = api->CreateCpuMemoryInfo(OrtArenaAllocator, OrtMemTypeDefault, &memInfo);
        if (st != nullptr)
        {
            checkAndRelease(st);
            outErr = "CreateCpuMemoryInfo fallito";
            return false;
        }

        auto appendDml = reinterpret_cast<AppendDmlFn>(GetProcAddress(ortDll, "OrtSessionOptionsAppendExecutionProvider_DML"));
        auto makeSession = [&](const juce::File& modelFile, OrtSession** outSess, bool tryGpu) -> bool
        {
            OrtSessionOptions* opts = nullptr;
            if (auto* s = api->CreateSessionOptions(&opts); s != nullptr || opts == nullptr)
            {
                checkAndRelease(s);
                return false;
            }
            checkAndRelease(api->SetSessionGraphOptimizationLevel(opts, ORT_ENABLE_ALL));
            checkAndRelease(api->SetSessionExecutionMode(opts, ORT_SEQUENTIAL));
            checkAndRelease(api->DisableMemPattern(opts));
            if (tryGpu && appendDml != nullptr)
            {
                OrtStatus* dmlSt = appendDml(opts, 0);
                if (dmlSt == nullptr)
                    outGpu = true;
                else
                    checkAndRelease(dmlSt);
            }
            OrtStatus* cs = api->CreateSession(env, modelFile.getFullPathName().toWideCharPointer(), opts, outSess);
            api->ReleaseSessionOptions(opts);
            if (cs != nullptr || *outSess == nullptr)
            {
                checkAndRelease(cs);
                return false;
            }
            return true;
        };

        if (!makeSession(detFile, &detSess, true) || !makeSession(poseFile, &poseSess, true))
        {
            outGpu = false;
            if (detSess != nullptr) { api->ReleaseSession(detSess); detSess = nullptr; }
            if (poseSess != nullptr) { api->ReleaseSession(poseSess); poseSess = nullptr; }
            if (!makeSession(detFile, &detSess, false) || !makeSession(poseFile, &poseSess, false))
            {
                outErr = "CreateSession ONNX fallito";
                return false;
            }
        }

        OrtAllocator* alloc = nullptr;
        checkAndRelease(api->GetAllocatorWithDefaultOptions(&alloc));
        auto readName = [&](OrtSession* s, size_t idx, bool isInput) -> std::string
        {
            char* namePtr = nullptr;
            OrtStatus* ns = isInput ? api->SessionGetInputName(s, idx, alloc, &namePtr)
                                    : api->SessionGetOutputName(s, idx, alloc, &namePtr);
            if (ns != nullptr || namePtr == nullptr) { checkAndRelease(ns); return {}; }
            std::string out(namePtr);
            checkAndRelease(api->AllocatorFree(alloc, namePtr));
            return out;
        };

        detInName = readName(detSess, 0, true);
        detOutName = readName(detSess, 0, false);
        poseInName = readName(poseSess, 0, true);
        poseOutNameX = readName(poseSess, 0, false);
        poseOutNameY = readName(poseSess, 1, false);

        // Read dynamic/fixed spatial dims safely
        detInputBuf.assign(static_cast<size_t>(3 * detH * detW), 0.0f);
        poseInputBuf.assign(static_cast<size_t>(3 * poseH * poseW), 0.0f);

        yoloxGridX.clear();
        yoloxGridY.clear();
        yoloxStride.clear();
        for (int stride : { 8, 16, 32 })
        {
            const int hs = detH / stride;
            const int ws = detW / stride;
            for (int yy = 0; yy < hs; ++yy)
            {
                for (int xx = 0; xx < ws; ++xx)
                {
                    yoloxGridX.push_back(static_cast<float>(xx));
                    yoloxGridY.push_back(static_cast<float>(yy));
                    yoloxStride.push_back(static_cast<float>(stride));
                }
            }
        }

        // Warm-up singolo per compilare gli shader DirectML
        std::vector<uint8_t> dummy(static_cast<size_t>(640 * 360 * 3), 0);
        detectPerson(dummy.data(), 640, 360);
        std::array<float, 133 * 2> kpDummy {};
        std::array<float, 133> scDummy {};
        runRtmwCrop(dummy.data(), 640, 360, { 120.0f, 40.0f, 520.0f, 340.0f, 1.0f }, kpDummy.data(), scDummy.data());

        outLabel = outGpu ? "C++ Native DirectML GPU (RTMW 133pt)" : "C++ Native ONNX CPU (RTMW 133pt)";
        return true;
    }

    BBoxF detectPerson(const uint8_t* rgb, int w, int h)
    {
        BBoxF best {};
        if (detSess == nullptr || rgb == nullptr || w < 16 || h < 16)
            return best;

        const float ratio = std::min(static_cast<float>(detH) / static_cast<float>(h),
                                     static_cast<float>(detW) / static_cast<float>(w));
        const int nw = std::max(1, static_cast<int>(w * ratio));
        const int nh = std::max(1, static_cast<int>(h * ratio));
        const int plane = detH * detW;
        std::fill(detInputBuf.begin(), detInputBuf.end(), 114.0f);

        // Letterbox RGB -> BGR NCHW raw [0..255]
        for (int dy = 0; dy < nh; ++dy)
        {
            const int sy = std::min(h - 1, static_cast<int>(static_cast<float>(dy) / ratio));
            const uint8_t* srcRow = rgb + static_cast<size_t>(sy * w * 3);
            for (int dx = 0; dx < nw; ++dx)
            {
                const int sx = std::min(w - 1, static_cast<int>(static_cast<float>(dx) / ratio));
                const uint8_t* px = srcRow + sx * 3;
                const int dstIdx = dy * detW + dx;
                detInputBuf[dstIdx]             = static_cast<float>(px[2]); // B
                detInputBuf[plane + dstIdx]     = static_cast<float>(px[1]); // G
                detInputBuf[2 * plane + dstIdx] = static_cast<float>(px[0]); // R
            }
        }

        const int64_t inShape[4] = { 1, 3, detH, detW };
        OrtValue* inTensor = nullptr;
        if (auto* s = api->CreateTensorWithDataAsOrtValue(memInfo, detInputBuf.data(), detInputBuf.size() * sizeof(float),
                                                           inShape, 4, ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT, &inTensor);
            s != nullptr || inTensor == nullptr)
        {
            checkAndRelease(s);
            return best;
        }

        const char* inNames[1] = { detInName.c_str() };
        const char* outNames[1] = { detOutName.c_str() };
        OrtValue* outTensor = nullptr;
        OrtStatus* rs = api->Run(detSess, nullptr, inNames, &inTensor, 1, outNames, 1, &outTensor);
        api->ReleaseValue(inTensor);
        if (rs != nullptr || outTensor == nullptr)
        {
            checkAndRelease(rs);
            return best;
        }

        OrtTensorTypeAndShapeInfo* info = nullptr;
        api->GetTensorTypeAndShape(outTensor, &info);
        size_t dimCount = 0;
        api->GetDimensionsCount(info, &dimCount);
        std::vector<int64_t> dims(dimCount, 0);
        api->GetDimensions(info, dims.data(), dimCount);
        api->ReleaseTensorTypeAndShapeInfo(info);

        float* outData = nullptr;
        api->GetTensorMutableData(outTensor, reinterpret_cast<void**>(&outData));
        if (outData != nullptr && dimCount == 3)
        {
            const int64_t nAnc = dims[1];
            const int64_t nCh = dims[2];
            std::vector<BBoxF> cands;
            const float invRatio = 1.0f / std::max(1e-5f, ratio);

            if (nCh == 5)
            {
                for (int64_t i = 0; i < nAnc; ++i)
                {
                    const float sc = outData[i * 5 + 4];
                    if (sc <= 0.38f) continue;
                    BBoxF b;
                    b.x1 = juce::jlimit(0.0f, static_cast<float>(w - 1), outData[i * 5 + 0] * invRatio);
                    b.y1 = juce::jlimit(0.0f, static_cast<float>(h - 1), outData[i * 5 + 1] * invRatio);
                    b.x2 = juce::jlimit(1.0f, static_cast<float>(w), outData[i * 5 + 2] * invRatio);
                    b.y2 = juce::jlimit(1.0f, static_cast<float>(h), outData[i * 5 + 3] * invRatio);
                    b.score = sc;
                    cands.push_back(b);
                }
            }
            else if (nCh > 5 && static_cast<size_t>(nAnc) == yoloxGridX.size())
            {
                for (int64_t i = 0; i < nAnc; ++i)
                {
                    const float* row = outData + i * nCh;
                    const float sc = row[4] * row[5];
                    if (sc <= 0.38f) continue;
                    const float stVal = yoloxStride[static_cast<size_t>(i)];
                    const float cx = (row[0] + yoloxGridX[static_cast<size_t>(i)]) * stVal;
                    const float cy = (row[1] + yoloxGridY[static_cast<size_t>(i)]) * stVal;
                    const float bw = std::exp(juce::jlimit(-8.0f, 8.0f, row[2])) * stVal;
                    const float bh = std::exp(juce::jlimit(-8.0f, 8.0f, row[3])) * stVal;
                    BBoxF b;
                    b.x1 = juce::jlimit(0.0f, static_cast<float>(w - 1), (cx - bw * 0.5f) * invRatio);
                    b.y1 = juce::jlimit(0.0f, static_cast<float>(h - 1), (cy - bh * 0.5f) * invRatio);
                    b.x2 = juce::jlimit(1.0f, static_cast<float>(w), (cx + bw * 0.5f) * invRatio);
                    b.y2 = juce::jlimit(1.0f, static_cast<float>(h), (cy + bh * 0.5f) * invRatio);
                    b.score = sc;
                    cands.push_back(b);
                }
            }

            auto kept = nmsBoxes(cands, 0.45f);
            float bestRank = -1.0f;
            for (const auto& kb : kept)
            {
                const float area = (kb.x2 - kb.x1) * (kb.y2 - kb.y1);
                const float rank = area * (0.4f + 0.6f * kb.score);
                if (rank > bestRank) { bestRank = rank; best = kb; }
            }
        }
        api->ReleaseValue(outTensor);
        return best;
    }

    bool runRtmwCrop(const uint8_t* rgb, int w, int h, const BBoxF& bbox, float* outKptsNorm, float* outScores)
    {
        if (poseSess == nullptr || rgb == nullptr || w < 16 || h < 16)
            return false;

        const float cx = 0.5f * (bbox.x1 + bbox.x2);
        const float cy = 0.5f * (bbox.y1 + bbox.y2);
        float bw = std::max(24.0f, (bbox.x2 - bbox.x1) * 1.25f);
        float bh = std::max(24.0f, (bbox.y2 - bbox.y1) * 1.25f);
        const float aspect = static_cast<float>(poseW) / static_cast<float>(poseH);
        if (bw > bh * aspect) bh = bw / aspect;
        else bw = bh * aspect;

        const float x0 = cx - bw * 0.5f;
        const float y0 = cy - bh * 0.5f;
        const float stepX = bw / static_cast<float>(poseW);
        const float stepY = bh / static_cast<float>(poseH);
        const int plane = poseW * poseH;

        static constexpr float mean[3] = { 123.675f, 116.28f, 103.53f };
        static constexpr float invStd[3] = { 1.0f / 58.395f, 1.0f / 57.12f, 1.0f / 57.375f };

        // Crop bilineare 4-tap: elimina l'aliasing nearest-neighbor sulle dita sottili
        for (int dy = 0; dy < poseH; ++dy)
        {
            const float syf = y0 + (static_cast<float>(dy) + 0.5f) * stepY - 0.5f;
            const int y0i = static_cast<int>(std::floor(syf));
            const float fy = syf - static_cast<float>(y0i);
            const int y1i = y0i + 1;
            const bool validY = (y0i >= -1 && y0i < h);
            for (int dx = 0; dx < poseW; ++dx)
            {
                const float sxf = x0 + (static_cast<float>(dx) + 0.5f) * stepX - 0.5f;
                const int x0i = static_cast<int>(std::floor(sxf));
                const float fx = sxf - static_cast<float>(x0i);
                const int x1i = x0i + 1;
                const int dstIdx = dy * poseW + dx;
                if (validY && x0i >= -1 && x0i < w)
                {
                    const int cy0 = juce::jlimit(0, h - 1, y0i);
                    const int cy1 = juce::jlimit(0, h - 1, y1i);
                    const int cx0 = juce::jlimit(0, w - 1, x0i);
                    const int cx1 = juce::jlimit(0, w - 1, x1i);
                    const uint8_t* p00 = rgb + static_cast<size_t>((cy0 * w + cx0) * 3);
                    const uint8_t* p10 = rgb + static_cast<size_t>((cy0 * w + cx1) * 3);
                    const uint8_t* p01 = rgb + static_cast<size_t>((cy1 * w + cx0) * 3);
                    const uint8_t* p11 = rgb + static_cast<size_t>((cy1 * w + cx1) * 3);
                    const float w00 = (1.0f - fx) * (1.0f - fy);
                    const float w10 = fx * (1.0f - fy);
                    const float w01 = (1.0f - fx) * fy;
                    const float w11 = fx * fy;
                    const float r = w00 * p00[0] + w10 * p10[0] + w01 * p01[0] + w11 * p11[0];
                    const float g = w00 * p00[1] + w10 * p10[1] + w01 * p01[1] + w11 * p11[1];
                    const float b = w00 * p00[2] + w10 * p10[2] + w01 * p01[2] + w11 * p11[2];
                    // OpenMMLab BGR channel order
                    poseInputBuf[dstIdx]             = (b - mean[0]) * invStd[0];
                    poseInputBuf[plane + dstIdx]     = (g - mean[1]) * invStd[1];
                    poseInputBuf[2 * plane + dstIdx] = (r - mean[2]) * invStd[2];
                }
                else
                {
                    poseInputBuf[dstIdx]             = -mean[0] * invStd[0];
                    poseInputBuf[plane + dstIdx]     = -mean[1] * invStd[1];
                    poseInputBuf[2 * plane + dstIdx] = -mean[2] * invStd[2];
                }
            }
        }

        const int64_t inShape[4] = { 1, 3, poseH, poseW };
        OrtValue* inTensor = nullptr;
        if (auto* s = api->CreateTensorWithDataAsOrtValue(memInfo, poseInputBuf.data(), poseInputBuf.size() * sizeof(float),
                                                           inShape, 4, ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT, &inTensor);
            s != nullptr || inTensor == nullptr)
        {
            checkAndRelease(s);
            return false;
        }

        const char* inNames[1] = { poseInName.c_str() };
        const char* outNames[2] = { poseOutNameX.c_str(), poseOutNameY.c_str() };
        OrtValue* outTensors[2] = { nullptr, nullptr };
        OrtStatus* rs = api->Run(poseSess, nullptr, inNames, &inTensor, 1, outNames, 2, outTensors);
        api->ReleaseValue(inTensor);
        if (rs != nullptr || outTensors[0] == nullptr || outTensors[1] == nullptr)
        {
            checkAndRelease(rs);
            if (outTensors[0]) api->ReleaseValue(outTensors[0]);
            if (outTensors[1]) api->ReleaseValue(outTensors[1]);
            return false;
        }

        OrtTensorTypeAndShapeInfo* ix = nullptr;
        OrtTensorTypeAndShapeInfo* iy = nullptr;
        api->GetTensorTypeAndShape(outTensors[0], &ix);
        api->GetTensorTypeAndShape(outTensors[1], &iy);
        int64_t dxDims[3] {}, dyDims[3] {};
        api->GetDimensions(ix, dxDims, 3);
        api->GetDimensions(iy, dyDims, 3);
        api->ReleaseTensorTypeAndShapeInfo(ix);
        api->ReleaseTensorTypeAndShapeInfo(iy);

        const int nKpts = static_cast<int>(std::min<int64_t>(133, dxDims[1]));
        const int wx = static_cast<int>(dxDims[2]);
        const int wy = static_cast<int>(dyDims[2]);
        float* sxData = nullptr;
        float* syData = nullptr;
        api->GetTensorMutableData(outTensors[0], reinterpret_cast<void**>(&sxData));
        api->GetTensorMutableData(outTensors[1], reinterpret_cast<void**>(&syData));

        const float invW = 1.0f / static_cast<float>(std::max(1, w));
        const float invH = 1.0f / static_cast<float>(std::max(1, h));
        for (int k = 0; k < nKpts; ++k)
        {
            const float* rowX = sxData + k * wx;
            const float* rowY = syData + k * wy;
            int bestX = 0, bestY = 0;
            float maxX = rowX[0], maxY = rowY[0];
            for (int j = 1; j < wx; ++j) if (rowX[j] > maxX) { maxX = rowX[j]; bestX = j; }
            for (int j = 1; j < wy; ++j) if (rowY[j] > maxY) { maxY = rowY[j]; bestY = j; }

            // Raffinamento sub-pixel parabolico a 3 punti sui picchi SimCC (elimina la quantizzazione a scatti)
            float subX = static_cast<float>(bestX);
            if (bestX > 0 && bestX < wx - 1)
            {
                const float l = rowX[bestX - 1], c = rowX[bestX], r = rowX[bestX + 1];
                const float denom = l - 2.0f * c + r;
                if (std::abs(denom) > 1e-5f)
                    subX += juce::jlimit(-0.5f, 0.5f, 0.5f * (l - r) / denom);
            }
            float subY = static_cast<float>(bestY);
            if (bestY > 0 && bestY < wy - 1)
            {
                const float l = rowY[bestY - 1], c = rowY[bestY], r = rowY[bestY + 1];
                const float denom = l - 2.0f * c + r;
                if (std::abs(denom) > 1e-5f)
                    subY += juce::jlimit(-0.5f, 0.5f, 0.5f * (l - r) / denom);
            }

            const float px = (subX * 0.5f) / static_cast<float>(poseW) * bw + x0;
            const float py = (subY * 0.5f) / static_cast<float>(poseH) * bh + y0;
            outKptsNorm[k * 2 + 0] = juce::jlimit(0.0f, 1.0f, px * invW);
            outKptsNorm[k * 2 + 1] = juce::jlimit(0.0f, 1.0f, py * invH);
            outScores[k] = 0.5f * (maxX + maxY);
        }

        api->ReleaseValue(outTensors[0]);
        api->ReleaseValue(outTensors[1]);
        return (nKpts >= 133);
    }

    void release()
    {
        if (api != nullptr)
        {
            if (detSess != nullptr) { api->ReleaseSession(detSess); detSess = nullptr; }
            if (poseSess != nullptr) { api->ReleaseSession(poseSess); poseSess = nullptr; }
            if (memInfo != nullptr) { api->ReleaseMemoryInfo(memInfo); memInfo = nullptr; }
            if (env != nullptr) { api->ReleaseEnv(env); env = nullptr; }
            api = nullptr;
        }
        if (ortDll != nullptr)
        {
            FreeLibrary(ortDll);
            ortDll = nullptr;
        }
    }
#else
    bool init(bool&, juce::String& outErr, juce::String&)
    {
        outErr = "Supporto ONNX C API non compilato";
        return false;
    }
    void release() {}
#endif
};

MimoNativeOnnxVisionEngine::MimoNativeOnnxVisionEngine(ResultCallback cb)
    : juce::Thread("MiMONativeOnnxVision"),
      onResult(std::move(cb)),
      impl(std::make_unique<Impl>())
{
}

MimoNativeOnnxVisionEngine::~MimoNativeOnnxVisionEngine()
{
    stopEngine();
}

void MimoNativeOnnxVisionEngine::startEngine()
{
    if (!isThreadRunning())
        startThread(juce::Thread::Priority::high);
}

void MimoNativeOnnxVisionEngine::stopEngine()
{
    signalThreadShouldExit();
    frameEvent.signal();
    stopThread(2500);
}

juce::String MimoNativeOnnxVisionEngine::getBackendLabel() const
{
    const juce::ScopedLock sl(infoLock);
    return backendLabel;
}

juce::String MimoNativeOnnxVisionEngine::getLastError() const
{
    const juce::ScopedLock sl(infoLock);
    return lastError;
}

void MimoNativeOnnxVisionEngine::resetTracker()
{
    resetRequested.store(true, std::memory_order_release);
}

void MimoNativeOnnxVisionEngine::submitFrame(const juce::Image& frame,
                                             bool mirror,
                                             bool invertSides,
                                             float pinchSens,
                                             bool wantPose)
{
    if (!ready.load(std::memory_order_acquire) || !frame.isValid())
        return;

    const int fw = frame.getWidth();
    const int fh = frame.getHeight();
    if (fw < 32 || fh < 32)
        return;

    {
        const juce::ScopedLock sl(frameLock);
        const size_t nBytes = static_cast<size_t>(fw * fh * 3);
        if (pendingFrame.rgb.size() != nBytes)
            pendingFrame.rgb.resize(nBytes);
        juce::Image::BitmapData bd(frame, juce::Image::BitmapData::readOnly);
        uint8_t* dst = pendingFrame.rgb.data();
        const int ps = bd.pixelStride;
        for (int y = 0; y < fh; ++y)
        {
            const uint8_t* srcRow = bd.getLinePointer(y);
            for (int x = 0; x < fw; ++x)
            {
                const auto* px = reinterpret_cast<const juce::PixelRGB*>(srcRow + x * ps);
                dst[0] = px->getRed();
                dst[1] = px->getGreen();
                dst[2] = px->getBlue();
                dst += 3;
            }
        }
        pendingFrame.w = fw;
        pendingFrame.h = fh;
        pendingFrame.mirror = mirror;
        pendingFrame.invertSides = invertSides;
        pendingFrame.pinchSens = pinchSens;
        pendingFrame.wantPose = wantPose;
        pendingFrame.seq = submittedSeq.fetch_add(1, std::memory_order_relaxed) + 1;
    }
    frameEvent.signal();
}

void MimoNativeOnnxVisionEngine::run()
{
#if JUCE_WINDOWS && defined(MIMO_HAS_NATIVE_ONNX_C_API)
    bool isGpu = false;
    juce::String err, lbl;
    const bool ok = impl->init(isGpu, err, lbl);
    {
        const juce::ScopedLock sl(infoLock);
        lastError = err;
        backendLabel = ok ? lbl : ("Fallback Python (" + err + ")");
    }
    usingGpu.store(isGpu, std::memory_order_release);
    ready.store(ok, std::memory_order_release);
    initFinished.store(true, std::memory_order_release);

    if (!ok)
        return;

    FrameSlot local;
    uint64_t lastSeq = 0;
    std::array<float, 133 * 2> kptsNorm {};
    std::array<float, 133> scores {};
    double fpsTimer = juce::Time::getMillisecondCounterHiRes() * 0.001;
    int frameCnt = 0;
    float curFps = 0.0f;

    while (!threadShouldExit())
    {
        if (resetRequested.exchange(false, std::memory_order_acq_rel))
        {
            impl->hasTrackedBbox = false;
            impl->hasSmoothBbox = false;
            impl->missFrames = 0;
            impl->frameIdx = 0;
            impl->handFilters[0].reset();
            impl->handFilters[1].reset();
        }

        frameEvent.wait(40);
        if (threadShouldExit())
            break;

        {
            const juce::ScopedLock sl(frameLock);
            if (pendingFrame.seq == lastSeq || pendingFrame.w < 32 || pendingFrame.h < 32)
                continue;
            local = pendingFrame;
            lastSeq = pendingFrame.seq;
        }

        const double t0 = juce::Time::getMillisecondCounterHiRes();
        const double nowSec = t0 * 0.001;
        impl->frameIdx++;

        // BBox smorzato con deadband 14px: YOLOX ogni 12 frame, keypoint crop sui frame intermedi
        const bool needDet = (!impl->hasTrackedBbox) || ((impl->frameIdx % 12) == 1) || (impl->missFrames >= 3);
        if (needDet)
        {
            const BBoxF dBox = impl->detectPerson(local.rgb.data(), local.w, local.h);
            if (dBox.score > 0.0f)
            {
                blendBbox(impl->smoothBbox, impl->hasSmoothBbox, dBox, 0.25f, 14.0f);
                impl->trackedBbox = impl->smoothBbox;
                impl->hasTrackedBbox = true;
                impl->missFrames = 0;
            }
            else if (!impl->hasTrackedBbox)
            {
                impl->trackedBbox = { 0.0f, 0.0f, static_cast<float>(local.w), static_cast<float>(local.h), 0.5f };
                impl->smoothBbox = impl->trackedBbox;
                impl->hasSmoothBbox = true;
            }
        }

        const bool poseOk = impl->runRtmwCrop(local.rgb.data(), local.w, local.h, impl->trackedBbox, kptsNorm.data(), scores.data());
        if (!poseOk)
            continue;

        // Smart BBox update dai keypoint corpo+mani con margine 1.40x (0.70*2) e deadband anti-tremolio
        {
            float minX = 1.0f, maxX = 0.0f, minY = 1.0f, maxY = 0.0f;
            int good = 0;
            auto accum = [&](int idx)
            {
                if (scores[idx] >= 0.30f)
                {
                    minX = std::min(minX, kptsNorm[idx * 2 + 0]);
                    maxX = std::max(maxX, kptsNorm[idx * 2 + 0]);
                    minY = std::min(minY, kptsNorm[idx * 2 + 1]);
                    maxY = std::max(maxY, kptsNorm[idx * 2 + 1]);
                    good++;
                }
            };
            for (int i = 0; i < 17; ++i) accum(i);
            for (int i = 91; i < 133; ++i) accum(i);
            if (good >= 4 && maxX > minX && maxY > minY)
            {
                const float bw = std::max(64.0f, (maxX - minX) * static_cast<float>(local.w));
                const float bh = std::max(64.0f, (maxY - minY) * static_cast<float>(local.h));
                const float cx = 0.5f * (minX + maxX) * static_cast<float>(local.w);
                const float cy = 0.5f * (minY + maxY) * static_cast<float>(local.h);
                const BBoxF kpBox {
                    juce::jlimit(0.0f, static_cast<float>(local.w - 1), cx - bw * 0.70f),
                    juce::jlimit(0.0f, static_cast<float>(local.h - 1), cy - bh * 0.70f),
                    juce::jlimit(1.0f, static_cast<float>(local.w), cx + bw * 0.70f),
                    juce::jlimit(1.0f, static_cast<float>(local.h), cy + bh * 0.70f),
                    1.0f
                };
                blendBbox(impl->smoothBbox, impl->hasSmoothBbox, kpBox, 0.16f, 14.0f);
                impl->trackedBbox = impl->smoothBbox;
                impl->hasTrackedBbox = true;
                impl->missFrames = 0;
            }
            else
            {
                impl->missFrames++;
            }
        }

        NativeVisionOutput out;
        out.isGpu = isGpu;
        out.wantPose = local.wantPose;
        const float aspect = static_cast<float>(local.w) / static_cast<float>(std::max(1, local.h));
        const bool swapLr = (local.mirror != local.invertSides);

        const float bodyCenterX = (scores[0] >= 0.30f) ? kptsNorm[0]
                                : (scores[5] >= 0.30f && scores[6] >= 0.30f) ? 0.5f * (kptsNorm[10] + kptsNorm[12])
                                : 0.5f;

        struct RawHandCand
        {
            bool valid = false;
            int startIdx = 0;
            float meanSc = 0.0f;
            float coreSc = 0.0f;
            int goodCnt = 0;
            float palmX = 0.5f;
            float palmY = 0.5f;
            float wristX = 0.5f;
            float wristY = 0.5f;
            float handScale = 0.12f;
            float bodyWristDist = 9.9f;
            float bodyWristScore = 0.0f;
        };

        auto extractCand = [&](size_t slotIdx, int startIdx, int bodyWriIdx) -> RawHandCand
        {
            RawHandCand c;
            c.startIdx = startIdx;
            float sumSc = 0.0f;
            int goodCnt = 0;
            for (int i = 0; i < 21; ++i)
            {
                const float sc = scores[startIdx + i];
                sumSc += sc;
                if (sc >= 0.28f) goodCnt++;
            }
            c.meanSc = sumSc / 21.0f;
            c.goodCnt = goodCnt;

            static constexpr int kCore[6] = { 0, 1, 5, 9, 13, 17 };
            float coreSum = 0.0f;
            for (int ci : kCore)
                coreSum += scores[startIdx + ci];
            c.coreSc = coreSum / 6.0f;

            const bool wasActive = impl->handFilters[slotIdx].active;
            // Isteresi di Schmitt ingresso/permanenza: blocca mani fantasma deboli ma non perde mani agganciate
            const bool passScore = wasActive
                ? (c.meanSc >= 0.30f && c.goodCnt >= 8 && c.coreSc >= 0.28f)
                : (c.meanSc >= 0.42f && c.goodCnt >= 11 && c.coreSc >= 0.38f);
            if (!passScore)
                return c;

            c.wristX = kptsNorm[startIdx * 2];
            c.wristY = kptsNorm[startIdx * 2 + 1];
            c.palmX = 0.25f * (kptsNorm[(startIdx + 0) * 2] + kptsNorm[(startIdx + 5) * 2]
                             + kptsNorm[(startIdx + 9) * 2] + kptsNorm[(startIdx + 17) * 2]);
            c.palmY = 0.25f * (kptsNorm[(startIdx + 0) * 2 + 1] + kptsNorm[(startIdx + 5) * 2 + 1]
                             + kptsNorm[(startIdx + 9) * 2 + 1] + kptsNorm[(startIdx + 17) * 2 + 1]);
            c.handScale = std::max(
                dist2d(kptsNorm[(startIdx + 0) * 2], kptsNorm[(startIdx + 0) * 2 + 1],
                       kptsNorm[(startIdx + 9) * 2], kptsNorm[(startIdx + 9) * 2 + 1]),
                dist2d(kptsNorm[(startIdx + 5) * 2], kptsNorm[(startIdx + 5) * 2 + 1],
                       kptsNorm[(startIdx + 17) * 2], kptsNorm[(startIdx + 17) * 2 + 1]) * 1.2f);
            if (c.palmX < 0.01f || c.palmX > 0.99f || c.palmY < 0.01f || c.palmY > 0.99f
                || c.handScale < 0.036f || c.handScale > 0.42f)
                return c;

            c.bodyWristScore = scores[bodyWriIdx];
            if (c.bodyWristScore >= 0.20f)
                c.bodyWristDist = dist2d(c.wristX, c.wristY, kptsNorm[bodyWriIdx * 2], kptsNorm[bodyWriIdx * 2 + 1]);
            c.valid = true;
            return c;
        };

        const int rStart = swapLr ? 91 : 112;
        const int lStart = swapLr ? 112 : 91;
        const int rWriIdx = swapLr ? 9 : 10;
        const int lWriIdx = swapLr ? 10 : 9;

        RawHandCand candR = extractCand(0, rStart, rWriIdx);
        RawHandCand candL = extractCand(1, lStart, lWriIdx);

        const bool prevR = impl->handFilters[0].active;
        const bool prevL = impl->handFilters[1].active;

        // 1) Elimina allucinazioni sovrapposte dual-head (RTMW che accende DX e SX sulla stessa identica mano)
        if (candR.valid && candL.valid)
        {
            const float palmDist = dist2d(candR.palmX, candR.palmY, candL.palmX, candL.palmY);
            const float wriDist = dist2d(candR.wristX, candR.wristY, candL.wristX, candL.wristY);
            const float minSc = std::max(0.036f, std::min(candR.handScale, candL.handScale));
            static constexpr int kTips[5] = { 4, 8, 12, 16, 20 };
            float tipSum = 0.0f;
            for (int ti : kTips)
                tipSum += dist2d(kptsNorm[(candR.startIdx + ti) * 2], kptsNorm[(candR.startIdx + ti) * 2 + 1],
                                 kptsNorm[(candL.startIdx + ti) * 2], kptsNorm[(candL.startIdx + ti) * 2 + 1]);
            const float meanTipDist = tipSum * 0.2f;

            if (palmDist < 0.62f * minSc && wriDist < 0.65f * minSc
                && (meanTipDist < 0.70f * minSc || std::min(candR.bodyWristScore, candL.bodyWristScore) < 0.48f || (prevR != prevL)))
            {
                if (prevR && !prevL && impl->handFilters[0].lockedFrames >= 2)
                {
                    candL.valid = false;
                }
                else if (prevL && !prevR && impl->handFilters[1].lockedFrames >= 2)
                {
                    candR.valid = false;
                }
                else
                {
                    const float sideR = swapLr ? ((candR.palmX >= bodyCenterX) ? 0.10f : -0.10f)
                                               : ((candR.palmX < bodyCenterX) ? 0.10f : -0.10f);
                    const float sideL = swapLr ? ((candL.palmX < bodyCenterX) ? 0.10f : -0.10f)
                                               : ((candL.palmX >= bodyCenterX) ? 0.10f : -0.10f);
                    const float rankR = candR.meanSc + 0.35f * candR.bodyWristScore - 1.4f * std::min(0.4f, candR.bodyWristDist) + sideR;
                    const float rankL = candL.meanSc + 0.35f * candL.bodyWristScore - 1.4f * std::min(0.4f, candL.bodyWristDist) + sideL;
                    if (rankR >= rankL) candL.valid = false;
                    else candR.valid = false;
                }
            }
        }

        // 2) Scudo anti-flip a mano singola: se c'e' 1 sola mano attiva, non permettere mai scambi istantanei DX <-> SX
        if (prevR && !prevL && !candR.valid && candL.valid)
        {
            auto& fbR = impl->handFilters[0];
            if (dist2d(candL.palmX, candL.palmY, fbR.lastPalmX, fbR.lastPalmY) < 0.25f)
            {
                const float spd = std::hypot(fbR.vx, fbR.vy);
                const bool strongLeft = (spd < 0.25f && candL.bodyWristScore > 0.65f && candL.bodyWristDist < 0.08f && scores[rWriIdx] < 0.35f);
                if (strongLeft)
                {
                    fbR.oppVotes++;
                    if (fbR.oppVotes < 10)
                    {
                        candR = candL;
                        candL.valid = false;
                    }
                    else
                    {
                        fbR.oppVotes = 0;
                    }
                }
                else
                {
                    fbR.oppVotes = 0;
                    candR = candL;
                    candL.valid = false;
                }
            }
        }
        else if (prevL && !prevR && !candL.valid && candR.valid)
        {
            auto& fbL = impl->handFilters[1];
            if (dist2d(candR.palmX, candR.palmY, fbL.lastPalmX, fbL.lastPalmY) < 0.25f)
            {
                const float spd = std::hypot(fbL.vx, fbL.vy);
                const bool strongRight = (spd < 0.25f && candR.bodyWristScore > 0.65f && candR.bodyWristDist < 0.08f && scores[lWriIdx] < 0.35f);
                if (strongRight)
                {
                    fbL.oppVotes++;
                    if (fbL.oppVotes < 10)
                    {
                        candL = candR;
                        candR.valid = false;
                    }
                    else
                    {
                        fbL.oppVotes = 0;
                    }
                }
                else
                {
                    fbL.oppVotes = 0;
                    candL = candR;
                    candR.valid = false;
                }
            }
        }
        else
        {
            impl->handFilters[0].oppVotes = 0;
            impl->handFilters[1].oppVotes = 0;
        }

        auto finalizeHand = [&](size_t slotIdx, const RawHandCand& cand, NativeHandOutput& ho)
        {
            auto& fb = impl->handFilters[slotIdx];
            if (!cand.valid)
            {
                // Ghost hold 4 frame con smorzamento: evita blink e reset improvvisi su drop di 1-4 frame
                if (fb.active && fb.lostFrames < 4)
                {
                    fb.lostFrames++;
                    fb.vx *= 0.6f;
                    fb.vy *= 0.6f;
                    ho = fb.lastOutput;
                    ho.pinchActive.fill(false);
                    ho.vx = fb.vx;
                    ho.vy = fb.vy;
                    return;
                }
                fb.reset();
                ho.active = false;
                return;
            }

            // Ancora robusta sui giunti del palmo con score alto
            static constexpr int kCore[6] = { 0, 1, 5, 9, 13, 17 };
            float axSum = 0.0f, aySum = 0.0f;
            int axCnt = 0;
            for (int ci : kCore)
            {
                if (scores[cand.startIdx + ci] >= 0.28f)
                {
                    axSum += kptsNorm[(cand.startIdx + ci) * 2];
                    aySum += kptsNorm[(cand.startIdx + ci) * 2 + 1];
                    axCnt++;
                }
            }
            const float anchorX = (axCnt > 0) ? (axSum / static_cast<float>(axCnt)) : cand.palmX;
            const float anchorY = (axCnt > 0) ? (aySum / static_cast<float>(axCnt)) : cand.palmY;
            const float maxRadius = 2.70f * juce::jlimit(0.045f, 0.35f, cand.handScale);

            ho.active = true;
            ho.confidence = juce::jlimit(0.0f, 1.0f, cand.meanSc);
            for (int i = 0; i < 21; ++i)
            {
                float rx = kptsNorm[(cand.startIdx + i) * 2];
                float ry = kptsNorm[(cand.startIdx + i) * 2 + 1];
                const float sc = scores[cand.startIdx + i];
                const float rad = dist2d(rx, ry, anchorX, anchorY);

                // Gate anti-esplosione per singolo keypoint: nessun dito debole puo' schizzare via!
                if (sc < 0.24f || rad > maxRadius)
                {
                    if (fb.hasPrevLms)
                    {
                        rx = juce::jlimit(0.0f, 1.0f, anchorX + fb.prevRelX[static_cast<size_t>(i)]);
                        ry = juce::jlimit(0.0f, 1.0f, anchorY + fb.prevRelY[static_cast<size_t>(i)]);
                    }
                    else if (rad > maxRadius && rad > 1e-4f)
                    {
                        const float kScale = maxRadius / rad;
                        rx = juce::jlimit(0.0f, 1.0f, anchorX + (rx - anchorX) * kScale);
                        ry = juce::jlimit(0.0f, 1.0f, anchorY + (ry - anchorY) * kScale);
                    }
                }
                else if (fb.hasPrevLms && sc < 0.45f)
                {
                    const float pxPrev = fb.prevLms[static_cast<size_t>(i)].x;
                    const float pyPrev = fb.prevLms[static_cast<size_t>(i)].y;
                    const float stepD = dist2d(rx, ry, pxPrev, pyPrev);
                    if (stepD > 0.12f)
                    {
                        const float kStep = 0.12f / stepD;
                        rx = juce::jlimit(0.0f, 1.0f, pxPrev + (rx - pxPrev) * kStep);
                        ry = juce::jlimit(0.0f, 1.0f, pyPrev + (ry - pyPrev) * kStep);
                    }
                }

                // Micro-deadband spaziale pre-OneEuro: azzera il tremolio SimCC a mano ferma senza lag
                if (fb.hasPrevLms)
                {
                    const auto& prevPt = fb.prevLms[static_cast<size_t>(i)];
                    if (dist2d(rx, ry, prevPt.x, prevPt.y) < 0.0022f)
                    {
                        rx = prevPt.x;
                        ry = prevPt.y;
                    }
                }

                // leadSec = 0.0f: evita il doppio anticipo con MiMOEyeServer::applyHermiteLead!
                ho.landmarks[static_cast<size_t>(i)].x = juce::jlimit(0.0f, 1.0f, fb.lm[static_cast<size_t>(i)][0].filter(rx, nowSec, 0.0f));
                ho.landmarks[static_cast<size_t>(i)].y = juce::jlimit(0.0f, 1.0f, fb.lm[static_cast<size_t>(i)][1].filter(ry, nowSec, 0.0f));
                ho.landmarks[static_cast<size_t>(i)].z = 0.0f;
            }

            ho.palmX = juce::jlimit(0.0f, 1.0f, 0.25f * (ho.landmarks[0].x + ho.landmarks[5].x + ho.landmarks[9].x + ho.landmarks[17].x));
            ho.palmY = juce::jlimit(0.0f, 1.0f, 0.25f * (ho.landmarks[0].y + ho.landmarks[5].y + ho.landmarks[9].y + ho.landmarks[17].y));
            ho.palmZ = juce::jlimit(0.0f, 1.0f, (cand.handScale - 0.08f) / 0.22f);

            for (int i = 0; i < 21; ++i)
            {
                const size_t idx = static_cast<size_t>(i);
                fb.prevLms[idx] = ho.landmarks[idx];
                fb.prevRelX[idx] = ho.landmarks[idx].x - ho.palmX;
                fb.prevRelY[idx] = ho.landmarks[idx].y - ho.palmY;
            }
            fb.hasPrevLms = true;

            if (fb.active && nowSec > fb.lastT)
            {
                const float dt = juce::jlimit(0.004f, 0.20f, static_cast<float>(nowSec - fb.lastT));
                const float rawVx = juce::jlimit(-4.5f, 4.5f, (ho.palmX - fb.lastPalmX) / dt);
                const float rawVy = juce::jlimit(-4.5f, 4.5f, (ho.palmY - fb.lastPalmY) / dt);
                fb.vx = fb.vx + 0.28f * (rawVx - fb.vx);
                fb.vy = fb.vy + 0.28f * (rawVy - fb.vy);
                if (std::hypot(fb.vx, fb.vy) < 0.04f)
                {
                    fb.vx = 0.0f;
                    fb.vy = 0.0f;
                }
            }
            fb.lastPalmX = ho.palmX;
            fb.lastPalmY = ho.palmY;
            fb.lastT = nowSec;
            fb.active = true;
            fb.lostFrames = 0;
            fb.lockedFrames++;
            ho.vx = fb.vx;
            ho.vy = fb.vy;

            const float rawTilt = juce::jlimit(0.0f, 1.0f, 0.5f + std::atan2(ho.landmarks[17].x - ho.landmarks[5].x,
                                                                                -(ho.landmarks[17].y - ho.landmarks[5].y)) / kPi);
            ho.tilt = juce::jlimit(0.0f, 1.0f, fb.tilt.filter(rawTilt, nowSec));

            const float thumbA = 0.5f * (angle2dDeg(ho.landmarks[1], ho.landmarks[2], ho.landmarks[3], aspect)
                                       + angle2dDeg(ho.landmarks[2], ho.landmarks[3], ho.landmarks[4], aspect));
            ho.fingerFlex[0] = juce::jlimit(0.0f, 1.0f, fb.flex[0].filter((170.0f - thumbA) / 65.0f, nowSec));
            const int mcp[4] = { 5, 9, 13, 17 };
            for (int f = 0; f < 4; ++f)
            {
                const int b = mcp[f];
                const float avgA = 0.5f * (angle2dDeg(ho.landmarks[b], ho.landmarks[b + 1], ho.landmarks[b + 2], aspect)
                                         + angle2dDeg(ho.landmarks[b + 1], ho.landmarks[b + 2], ho.landmarks[b + 3], aspect));
                ho.fingerFlex[static_cast<size_t>(f + 1)] = juce::jlimit(0.0f, 1.0f, fb.flex[static_cast<size_t>(f + 1)].filter((170.0f - avgA) / 96.0f, nowSec));
            }
            const float rawFist = 0.25f * (ho.fingerFlex[1] + ho.fingerFlex[2] + ho.fingerFlex[3] + ho.fingerFlex[4]);
            ho.fist = juce::jlimit(0.0f, 1.0f, fb.fist.filter(rawFist, nowSec));

            // Scala mano calcolata nello STESSO spazio aspect-corretto di rawD (fix bug pinch orizzontale!)
            const float pinchScale = std::max(0.05f, std::max(
                dist2d(ho.landmarks[0].x * aspect, ho.landmarks[0].y,
                       ho.landmarks[9].x * aspect, ho.landmarks[9].y),
                dist2d(ho.landmarks[5].x * aspect, ho.landmarks[5].y,
                       ho.landmarks[17].x * aspect, ho.landmarks[17].y) * 1.2f));

            const float sens = juce::jlimit(0.65f, 1.60f, local.pinchSens);
            const float onThr = 0.40f / sens;
            const float offThr = 0.52f / sens;
            const int tips[4] = { 8, 12, 16, 20 };
            for (int pi = 0; pi < 4; ++pi)
            {
                const float rawD = dist2d(ho.landmarks[4].x * aspect, ho.landmarks[4].y,
                                          ho.landmarks[static_cast<size_t>(tips[pi])].x * aspect,
                                          ho.landmarks[static_cast<size_t>(tips[pi])].y) / pinchScale;
                const float ds = fb.pinch[static_cast<size_t>(pi)].filter(rawD, nowSec);
                const float closing = std::max(0.0f, fb.prevPinchDist[static_cast<size_t>(pi)] - rawD);
                fb.prevPinchDist[static_cast<size_t>(pi)] = rawD;
                const float dTrig = (closing > 0.03f)
                    ? std::min(ds, rawD - std::min(0.06f, closing * 0.35f))
                    : ds;
                ho.pinches[static_cast<size_t>(pi)] = juce::jlimit(0.0f, 1.0f, (0.75f - ds) / 0.40f);
                if (!fb.pinchState[static_cast<size_t>(pi)])
                {
                    if (dTrig <= onThr && (nowSec - fb.lastPinchFireT[static_cast<size_t>(pi)]) >= 0.055)
                    {
                        fb.pinchState[static_cast<size_t>(pi)] = true;
                        fb.lastPinchFireT[static_cast<size_t>(pi)] = nowSec;
                    }
                }
                else if (ds >= offThr)
                {
                    fb.pinchState[static_cast<size_t>(pi)] = false;
                }
                ho.pinchActive[static_cast<size_t>(pi)] = fb.pinchState[static_cast<size_t>(pi)];
                ho.pinchVel[static_cast<size_t>(pi)] = juce::jlimit(0.45f, 1.0f, 0.55f + closing * 2.5f);
            }

            fb.lastOutput = ho;
        };

        finalizeHand(0, candR, out.rightHand);
        finalizeHand(1, candL, out.leftHand);

        if (local.wantPose)
        {
            const int dxMap[8] = { swapLr ? 5 : 6, swapLr ? 7 : 8, swapLr ? 9 : 10, swapLr ? 11 : 12,
                                   swapLr ? 13 : 14, swapLr ? 15 : 16, swapLr ? 17 : 20, swapLr ? 3 : 4 };
            const int sxMap[8] = { swapLr ? 6 : 5, swapLr ? 8 : 7, swapLr ? 10 : 9, swapLr ? 12 : 11,
                                   swapLr ? 14 : 13, swapLr ? 16 : 15, swapLr ? 20 : 17, swapLr ? 4 : 3 };
            const int order[17] = {
                0, dxMap[0], sxMap[0], dxMap[1], sxMap[1], dxMap[2], sxMap[2],
                dxMap[3], sxMap[3], dxMap[4], sxMap[4], dxMap[5], sxMap[5],
                dxMap[6], sxMap[6], dxMap[7], sxMap[7]
            };
            for (int ji = 0; ji < 17; ++ji)
            {
                const int src = order[ji];
                out.poseJoints[static_cast<size_t>(ji)] = { kptsNorm[src * 2], kptsNorm[src * 2 + 1] };
                out.poseVis[static_cast<size_t>(ji)] = juce::jlimit(0.0f, 1.0f, scores[src]);
            }
            out.poseDetected = (std::min(out.poseVis[1], out.poseVis[2]) > 0.28f || out.poseVis[0] > 0.35f);
        }

        out.inferenceMs = static_cast<float>(juce::Time::getMillisecondCounterHiRes() - t0);
        frameCnt++;
        if ((nowSec - fpsTimer) >= 1.0)
        {
            curFps = static_cast<float>(frameCnt) / static_cast<float>(nowSec - fpsTimer);
            frameCnt = 0;
            fpsTimer = nowSec;
        }
        out.fps = std::max(1.0f, curFps);

        if (onResult)
            onResult(out);
    }

    ready.store(false, std::memory_order_release);
    impl->release();
#else
    juce::ignoreUnused(onResult);
#endif
}

} // namespace mimo
