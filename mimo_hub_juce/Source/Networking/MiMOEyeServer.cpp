#include "MiMOEyeServer.h"
#include <cstring>

#if JUCE_WINDOWS
extern "C"
{
    __declspec(dllimport) void* __stdcall CreateFileMappingW(void* hFile, void* lpAttributes, unsigned long flProtect,
                                                               unsigned long dwMaximumSizeHigh, unsigned long dwMaximumSizeLow, const wchar_t* lpName);
    __declspec(dllimport) void* __stdcall MapViewOfFile(void* hFileMappingObject, unsigned long dwDesiredAccess,
                                                        unsigned long dwFileOffsetHigh, unsigned long dwFileOffsetLow, size_t dwNumberOfBytesToMap);
    __declspec(dllimport) int __stdcall UnmapViewOfFile(const void* lpBaseAddress);
    __declspec(dllimport) void* __stdcall CreateEventW(void* lpEventAttributes, int bManualReset, int bInitialState, const wchar_t* lpName);
    __declspec(dllimport) int __stdcall SetEvent(void* hEvent);
    __declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void* hHandle, unsigned long dwMilliseconds);
    __declspec(dllimport) int __stdcall CloseHandle(void* hObject);
}
#endif

namespace mimo
{

namespace
{
constexpr uint32_t kShmMagic = 0x4D494D32u; // "MIM2"
constexpr size_t kShmHeaderSize = 32u;
constexpr size_t kShmMaxBytes = kShmHeaderSize + 1280u * 960u * 3u;

constexpr uint32_t kResShmMagic = 0x4D495253u; // "MIRS"
constexpr size_t kResShmHeaderSize = 16u;
constexpr size_t kResShmMaxBytes = 65536u;
}

const std::array<GestureTriggerSpec, GestureTrackingState::kNumTriggers>& MiMOEyeServer::getGestureTriggerSpecs()
{
    static const std::array<GestureTriggerSpec, GestureTrackingState::kNumTriggers> specs {{
        // 0..12: Gesture Mani DX (hw-gest-hands)
        { "g_dx_fist",       "hw-gest-hands",  "trigger:g_dx_fist",       "Pugno DX",           0 },
        { "g_dx_open",       "hw-gest-hands",  "trigger:g_dx_open",       "Mano Aperta DX",     1 },
        { "g_dx_thumb_up",   "hw-gest-hands",  "trigger:g_dx_thumb_up",   "Pollice Su DX",      2 },
        { "g_dx_thumb_down", "hw-gest-hands",  "trigger:g_dx_thumb_down", "Pollice Giu' DX",    3 },
        { "g_dx_victory",    "hw-gest-hands",  "trigger:g_dx_victory",    "Vittoria DX",        4 },
        { "g_dx_point",      "hw-gest-hands",  "trigger:g_dx_point",      "Indice Puntato DX",  5 },
        { "g_dx_gun",        "hw-gest-hands",  "trigger:g_dx_gun",        "Pistola / L DX",     6 },
        { "g_dx_shaka",      "hw-gest-hands",  "trigger:g_dx_shaka",      "Shaka / Surf DX",    7 },
        { "g_dx_rock",       "hw-gest-hands",  "trigger:g_dx_rock",       "Rock / Corna DX",    8 },
        { "g_dx_ok",         "hw-gest-hands",  "trigger:g_dx_ok",         "OK / Cerchio DX",    9 },
        { "g_dx_snap",       "hw-gest-hands",  "trigger:g_dx_snap",       "Colpo Aria DX",     10 },
        { "g_dx_swipe",      "hw-gest-hands",  "trigger:g_dx_swipe",      "Swipe Rapido DX",   11 },
        { "g_dx_wave",       "hw-gest-hands",  "trigger:g_dx_wave",       "Onda / Saluto DX",  12 },
        // 13..25: Gesture Mani SX (hw-gest-hands)
        { "g_sx_fist",       "hw-gest-hands",  "trigger:g_sx_fist",       "Pugno SX",          13 },
        { "g_sx_open",       "hw-gest-hands",  "trigger:g_sx_open",       "Mano Aperta SX",    14 },
        { "g_sx_thumb_up",   "hw-gest-hands",  "trigger:g_sx_thumb_up",   "Pollice Su SX",     15 },
        { "g_sx_thumb_down", "hw-gest-hands",  "trigger:g_sx_thumb_down", "Pollice Giu' SX",   16 },
        { "g_sx_victory",    "hw-gest-hands",  "trigger:g_sx_victory",    "Vittoria SX",       17 },
        { "g_sx_point",      "hw-gest-hands",  "trigger:g_sx_point",      "Indice Puntato SX", 18 },
        { "g_sx_gun",        "hw-gest-hands",  "trigger:g_sx_gun",        "Pistola / L SX",    19 },
        { "g_sx_shaka",      "hw-gest-hands",  "trigger:g_sx_shaka",      "Shaka / Surf SX",   20 },
        { "g_sx_rock",       "hw-gest-hands",  "trigger:g_sx_rock",       "Rock / Corna SX",   21 },
        { "g_sx_ok",         "hw-gest-hands",  "trigger:g_sx_ok",         "OK / Cerchio SX",   22 },
        { "g_sx_snap",       "hw-gest-hands",  "trigger:g_sx_snap",       "Colpo Aria SX",     23 },
        { "g_sx_swipe",      "hw-gest-hands",  "trigger:g_sx_swipe",      "Swipe Rapido SX",   24 },
        { "g_sx_wave",       "hw-gest-hands",  "trigger:g_sx_wave",       "Onda / Saluto SX",  25 },
        // 26: Gesture a 2 Mani
        { "g_clap",          "hw-gest-hands",  "trigger:g_clap",          "Battimani DX+SX",   26 },
        // 27..36: Gesture Volto & Testa (hw-gest-face)
        { "gf_wink_dx",      "hw-gest-face",   "trigger:gf_wink_dx",      "Occhiolino DX",      0 },
        { "gf_wink_sx",      "hw-gest-face",   "trigger:gf_wink_sx",      "Occhiolino SX",      1 },
        { "gf_surprise",     "hw-gest-face",   "trigger:gf_surprise",     "Stupore Volto",      2 },
        { "gf_frown",        "hw-gest-face",   "trigger:gf_frown",        "Corruccio",          3 },
        { "gf_smile",        "hw-gest-face",   "trigger:gf_smile",        "Sorriso Deciso",     4 },
        { "gf_mouth_o",      "hw-gest-face",   "trigger:gf_mouth_o",      "Bocca O / Pop",      5 },
        { "gf_kiss",         "hw-gest-face",   "trigger:gf_kiss",         "Bacio / Pucker",     6 },
        { "gf_smirk",        "hw-gest-face",   "trigger:gf_smirk",        "Smorfia Baffi",      7 },
        { "gf_nod",          "hw-gest-face",   "trigger:gf_nod",          "Cenno Si' (Nod)",    8 },
        { "gf_shake",        "hw-gest-face",   "trigger:gf_shake",        "Cenno No (Shake)",   9 },
        // 37..44: Gesture Corpo & Sport (hw-gest-body)
        { "gb_arm_dx_up",    "hw-gest-body",   "trigger:gb_arm_dx_up",    "Braccio DX Alzato",  0 },
        { "gb_arm_sx_up",    "hw-gest-body",   "trigger:gb_arm_sx_up",    "Braccio SX Alzato",  1 },
        { "gb_arms_both_up", "hw-gest-body",   "trigger:gb_arms_both_up", "Entrambe Braccia Su",2 },
        { "gb_tpose",        "hw-gest-body",   "trigger:gb_tpose",        "T-Pose Aperta",      3 },
        { "gb_jump",         "hw-gest-body",   "trigger:gb_jump",         "Salto / Stacco",     4 },
        { "gb_squat",        "hw-gest-body",   "trigger:gb_squat",        "Squat / Giù",        5 },
        { "gb_step_dx",      "hw-gest-body",   "trigger:gb_step_dx",      "Passo / Gin. DX",    6 },
        { "gb_step_sx",      "hw-gest-body",   "trigger:gb_step_sx",      "Passo / Gin. SX",    7 },
        // 45..51: Gesture Social / Interazione Multi-Persona (hw-gest-social)
        { "sc_high_five",    "hw-gest-social", "trigger:sc_high_five",    "Batti il Cinque",    0 },
        { "sc_fist_bump",    "hw-gest-social", "trigger:sc_fist_bump",    "Pugno contro Pugno", 1 },
        { "sc_hands_touch",  "hw-gest-social", "trigger:sc_hands_touch",  "Tocco Mani",         2 },
        { "sc_handshake",    "hw-gest-social", "trigger:sc_handshake",    "Mani Unite (Hold)",  3 },
        { "sc_shoulder_tap", "hw-gest-social", "trigger:sc_shoulder_tap", "Tocco Spalla",       4 },
        { "sc_head_pat",     "hw-gest-social", "trigger:sc_head_pat",     "Tocco Testa",        5 },
        { "sc_hug_close",    "hw-gest-social", "trigger:sc_hug_close",    "Abbraccio / Vicini", 6 },
        // 52..54: Gesture Mani Intuitive V2 (hw-gest-hands)
        { "g_dx_finger_snap", "hw-gest-hands", "trigger:g_dx_finger_snap", "Schiocco Dita DX",  27 },
        { "g_sx_finger_snap", "hw-gest-hands", "trigger:g_sx_finger_snap", "Schiocco Dita SX",  28 },
        { "g_hands_up_hold",  "hw-gest-hands", "trigger:g_hands_up_hold",  "Mani Alzate (Hold)",29 },
        // 55..65: Crowd / Spazio & Pubblico (hw-crowd-space)
        { "cr_surge",         "hw-crowd-space", "trigger:cr_surge",    "Surge / Salto Folla",  0 },
        { "cr_wave_lr",       "hw-crowd-space", "trigger:cr_wave_lr",  "Onda Folla SX -> DX",  1 },
        { "cr_wave_rl",       "hw-crowd-space", "trigger:cr_wave_rl",  "Onda Folla DX -> SX",  2 },
        { "cr_z1_enter",      "hw-crowd-space", "trigger:cr_z1_enter", "Ingresso Zona 1",      3 },
        { "cr_z2_enter",      "hw-crowd-space", "trigger:cr_z2_enter", "Ingresso Zona 2",      4 },
        { "cr_z3_enter",      "hw-crowd-space", "trigger:cr_z3_enter", "Ingresso Zona 3",      5 },
        { "cr_z4_enter",      "hw-crowd-space", "trigger:cr_z4_enter", "Ingresso Zona 4",      6 },
        { "cr_z1_pulse",      "hw-crowd-space", "trigger:cr_z1_pulse", "Impulso Zona 1",       7 },
        { "cr_z2_pulse",      "hw-crowd-space", "trigger:cr_z2_pulse", "Impulso Zona 2",       8 },
        { "cr_z3_pulse",      "hw-crowd-space", "trigger:cr_z3_pulse", "Impulso Zona 3",       9 },
        { "cr_z4_pulse",      "hw-crowd-space", "trigger:cr_z4_pulse", "Impulso Zona 4",      10 },
    }};
    return specs;
}

static juce::File resolveMediaPipeAssetFile(const juce::String& fileName)
{
    const juce::String localAppData = juce::SystemStats::getEnvironmentVariable("LOCALAPPDATA", "");
    juce::Array<juce::File> searchDirs;

    if (localAppData.isNotEmpty())
        searchDirs.add(juce::File(localAppData).getChildFile("MiMOHub/Resources/mediapipe"));

    searchDirs.add(juce::File::getSpecialLocation(juce::File::currentApplicationFile).getParentDirectory().getChildFile("Resources/mediapipe"));
    searchDirs.add(juce::File::getSpecialLocation(juce::File::currentApplicationFile).getParentDirectory().getParentDirectory().getChildFile("Resources/mediapipe"));
    searchDirs.add(juce::File("H:/Il mio Drive/5. Programmazione MIMO/MiMO_Project/mimo_hub_juce/Resources/mediapipe"));
    searchDirs.add(juce::File::getCurrentWorkingDirectory().getChildFile("Resources/mediapipe"));
    searchDirs.add(juce::File::getCurrentWorkingDirectory().getChildFile("mimo_hub_juce/Resources/mediapipe"));

    for (const auto& dir : searchDirs)
    {
        if (dir.exists())
        {
            const auto candidate = dir.getChildFile(fileName);
            if (candidate.existsAsFile())
                return candidate;
        }
    }

    return {};
}

static juce::File resolveEmbeddedPythonExe()
{
    const juce::String localAppData = juce::SystemStats::getEnvironmentVariable("LOCALAPPDATA", "");
    juce::Array<juce::File> candidates;

    if (localAppData.isNotEmpty())
        candidates.add(juce::File(localAppData).getChildFile("MiMOHub/eye_env/Scripts/python.exe"));

    candidates.add(juce::File::getSpecialLocation(juce::File::currentApplicationFile).getParentDirectory().getChildFile("eye_env/Scripts/python.exe"));
    candidates.add(juce::File("H:/Il mio Drive/5. Programmazione MIMO/MiMO_Project/mimo_hub_juce/eye_env/Scripts/python.exe"));
    candidates.add(juce::File::getCurrentWorkingDirectory().getChildFile("eye_env/Scripts/python.exe"));

    for (const auto& f : candidates)
    {
        if (f.existsAsFile())
            return f;
    }

    return {};
}

static void writeAllToSocket(juce::StreamingSocket& client, const char* data, int totalBytes)
{
    int written = 0;
    while (written < totalBytes)
    {
        const int n = client.write(data + written, totalBytes - written);
        if (n <= 0)
            break;
        written += n;
    }
}

// =============================================================================
// Worker MediaPipe Locale (Python HandLandmarker + FaceLandmarker)
// =============================================================================
class MiMOEyeServer::LocalMediaPipeWorker : public juce::Thread
{
public:
    LocalMediaPipeWorker(MiMOEyeServer& ownerServer, int targetLocalPort)
        : juce::Thread("MiMOLocalMediaPipeWorker"),
          owner(ownerServer),
          localPort(targetLocalPort)
    {
        startThread();
    }

    ~LocalMediaPipeWorker() override
    {
        signalThreadShouldExit();
#if JUCE_WINDOWS
        if (owner.resShmEvent != nullptr)
            SetEvent(owner.resShmEvent);
#endif
        if (child.isRunning())
            child.kill();
        stopThread(1500);
    }

    void requestRestart()
    {
        restartRequested.store(true);
#if JUCE_WINDOWS
        if (owner.resShmEvent != nullptr)
            SetEvent(owner.resShmEvent);
#endif
    }

private:
    void run() override
    {
        int crashRestarts = 0;

        while (!threadShouldExit())
        {
            restartRequested.store(false);

            const auto pyExe = resolveEmbeddedPythonExe();
            const auto workerScript = resolveMediaPipeAssetFile("mediapipe_worker.py");
            const auto handTask = resolveMediaPipeAssetFile("hand_landmarker.task");
            const auto faceTask = resolveMediaPipeAssetFile("face_landmarker.task");
            const auto poseTask = resolveMediaPipeAssetFile("pose_landmarker_lite.task");

            if (!pyExe.existsAsFile())
            {
                owner.setWorkerHealth(WorkerState::Error, "Ambiente Python AI (eye_env) non trovato");
                juce::Thread::sleep(1500);
                continue;
            }

            if (!workerScript.existsAsFile())
            {
                owner.setWorkerHealth(WorkerState::Error, "Script mediapipe_worker.py non trovato");
                juce::Thread::sleep(1500);
                continue;
            }

            if (!handTask.existsAsFile() && !faceTask.existsAsFile() && !poseTask.existsAsFile())
            {
                owner.setWorkerHealth(WorkerState::Error, "Modelli .task MediaPipe mancanti in Resources/mediapipe");
                juce::Thread::sleep(1500);
                continue;
            }

            owner.setWorkerHealth(WorkerState::Starting, "Avvio motore MediaPipe AI...");

            juce::StringArray pyCmd;
            pyCmd.add(pyExe.getFullPathName());
            pyCmd.add("-O");
            pyCmd.add(workerScript.getFullPathName());
            pyCmd.add(juce::String(localPort));

            if (!child.start(pyCmd, juce::ChildProcess::wantStdErr | juce::ChildProcess::wantStdOut))
            {
                owner.setWorkerHealth(WorkerState::Error, "Impossibile avviare processo Python AI");
                juce::Thread::sleep(1500);
                continue;
            }

            while (!threadShouldExit() && !restartRequested.load())
            {
                if (!child.isRunning())
                {
                    const juce::String procOut = child.readAllProcessOutput().trim();
                    if (procOut.isNotEmpty())
                    {
                        const auto logFile = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
                            .getParentDirectory().getChildFile("Local/MiMOHub/worker.log");
                        logFile.getParentDirectory().createDirectory();
                        logFile.appendText("[ChildOutput] " + procOut + "\n");
                    }
                    ++crashRestarts;
                    owner.handsModelReady.store(false);
                    owner.faceModelReady.store(false);
                    owner.poseModelReady.store(false);
                    owner.shmWorkerAttached.store(false);
                    if (crashRestarts > 3)
                    {
                        owner.setWorkerHealth(WorkerState::Error, "Motore AI arrestato piu' volte — premi Riavvia AI");
                        while (!threadShouldExit() && !restartRequested.load())
                            juce::Thread::sleep(400);
                        crashRestarts = 0;
                    }
                    else
                    {
                        owner.setWorkerHealth(WorkerState::Error, "Motore AI interrotto — riavvio automatico (" + juce::String(crashRestarts) + "/3)");
                        juce::Thread::sleep(900);
                    }
                    break;
                }

                // Se il worker ha iniziato a rispondere, azzera contatore crash
                if (owner.getWorkerState() == WorkerState::Ready)
                    crashRestarts = 0;

                owner.waitAndConsumeResultSharedMemory(120);
            }

            if (child.isRunning())
                child.kill();
        }
    }

    MiMOEyeServer& owner;
    int localPort = 47810;
    std::atomic<bool> restartRequested { false };
    juce::ChildProcess child;
};

// =============================================================================
// MiMOEyeServer Implementazione
// =============================================================================
MiMOEyeServer::MiMOEyeServer(int httpPortToUse, int oscPortToUse)
    : juce::Thread("MiMOEyeServerThread"),
      httpPort(httpPortToUse),
      oscPort(oscPortToUse)
{
    juce::OSCReceiver::addListener(this, "/mimo/eye/palm");
    juce::OSCReceiver::addListener(this, "/mimo/eye/hand");
    juce::OSCReceiver::addListener(this, "/mimo/eye/pinch");
}

MiMOEyeServer::~MiMOEyeServer()
{
    stopServer();
}

void MiMOEyeServer::startServer()
{
    initSharedMemory();
    connect(oscPort);
    startThread();
}

void MiMOEyeServer::stopServer()
{
    signalThreadShouldExit();
    disconnect();

    mpWorker.reset();

    if (serverSocket != nullptr)
    {
        serverSocket->close();
        serverSocket.reset();
    }

    httpPool.removeAllJobs(true, 1000);
    stopThread(1500);
    shutdownSharedMemory();
}

void MiMOEyeServer::initSharedMemory()
{
#if JUCE_WINDOWS
    shutdownSharedMemory();
    const juce::String shmName = "MiMO_Vision_SHM_" + juce::String(httpPort);
    const juce::String evtName = "MiMO_Vision_Evt_" + juce::String(httpPort);
    shmHandle = CreateFileMappingW(reinterpret_cast<void*>(-1), nullptr, 0x04 /*PAGE_READWRITE*/,
                                   0, static_cast<unsigned long>(kShmMaxBytes), shmName.toWideCharPointer());
    if (shmHandle != nullptr)
    {
        shmPtr = MapViewOfFile(shmHandle, 0x000F001F /*FILE_MAP_ALL_ACCESS*/, 0, 0, kShmMaxBytes);
        if (shmPtr != nullptr)
        {
            std::memset(shmPtr, 0, kShmHeaderSize);
            shmEvent = CreateEventW(nullptr, 0 /*auto-reset*/, 0, evtName.toWideCharPointer());
            writeSharedMemoryHeaderOnly();
        }
    }

    const juce::String resShmName = "MiMO_Vision_ResSHM_" + juce::String(httpPort);
    const juce::String resEvtName = "MiMO_Vision_ResEvt_" + juce::String(httpPort);
    resShmHandle = CreateFileMappingW(reinterpret_cast<void*>(-1), nullptr, 0x04 /*PAGE_READWRITE*/,
                                      0, static_cast<unsigned long>(kResShmMaxBytes), resShmName.toWideCharPointer());
    if (resShmHandle != nullptr)
    {
        resShmPtr = MapViewOfFile(resShmHandle, 0x000F001F /*FILE_MAP_ALL_ACCESS*/, 0, 0, kResShmMaxBytes);
        if (resShmPtr != nullptr)
        {
            std::memset(resShmPtr, 0, kResShmHeaderSize);
            resShmEvent = CreateEventW(nullptr, 0 /*auto-reset*/, 0, resEvtName.toWideCharPointer());
            lastResShmSeq = 0;
        }
    }
#endif
}

void MiMOEyeServer::shutdownSharedMemory()
{
#if JUCE_WINDOWS
    if (resShmEvent != nullptr)
    {
        CloseHandle(resShmEvent);
        resShmEvent = nullptr;
    }
    if (resShmPtr != nullptr)
    {
        UnmapViewOfFile(resShmPtr);
        resShmPtr = nullptr;
    }
    if (resShmHandle != nullptr)
    {
        CloseHandle(resShmHandle);
        resShmHandle = nullptr;
    }
    if (shmEvent != nullptr)
    {
        CloseHandle(shmEvent);
        shmEvent = nullptr;
    }
    if (shmPtr != nullptr)
    {
        UnmapViewOfFile(shmPtr);
        shmPtr = nullptr;
    }
    if (shmHandle != nullptr)
    {
        CloseHandle(shmHandle);
        shmHandle = nullptr;
    }
#endif
}

void MiMOEyeServer::writeSharedMemoryHeaderOnly()
{
#if JUCE_WINDOWS
    if (shmPtr == nullptr)
        return;
    uint32_t hdr[8] {};
    hdr[0] = kShmMagic;
    hdr[1] = latestFrameSeq.load();
    hdr[2] = static_cast<uint32_t>(lastFrameW.load());
    hdr[3] = static_cast<uint32_t>(lastFrameH.load());
    uint32_t flags = 0;
    if (visionHandsEnabled.load())  flags |= 1u;
    if (visionFaceEnabled.load())   flags |= 2u;
    if (visionPoseEnabled.load())   flags |= 4u;
    if (visionMirror.load())        flags |= 8u;
    if (visionInvertSides.load())   flags |= 16u;
    if (visionCrowdEnabled.load())  flags |= 64u;
    if (visionKinematicLead.load()) flags |= 256u;
    flags |= (static_cast<uint32_t>(visionBackendMode.load() & 3) << 9);
    if (lightAutoMode.load())       flags |= 2048u;
    if (crowdExhibitionMode.load()) flags |= 4096u;
    if (crowdFreezeHold.load())     flags |= 8192u;
    flags |= 16384u; // light/crowd pack config valid
    hdr[4] = flags;
    hdr[5] = static_cast<uint32_t>(juce::roundToInt(visionPinchSensitivity.load() * 1000.0f));

    const uint32_t gU8   = static_cast<uint32_t>(juce::jlimit(40, 240, juce::roundToInt(lightGamma.load() * 100.0f)));
    const uint32_t clU8  = static_cast<uint32_t>(juce::jlimit(0, 100, juce::roundToInt(lightClahe.load() * 100.0f)));
    const uint32_t dnU8  = static_cast<uint32_t>(juce::jlimit(0, 100, juce::roundToInt(lightDenoise.load() * 100.0f)));
    const uint32_t shU8  = static_cast<uint32_t>(juce::jlimit(0, 100, juce::roundToInt(lightSharpen.load() * 100.0f)));
    hdr[6] = gU8 | (clU8 << 8) | (dnU8 << 16) | (shU8 << 24);

    const uint32_t wbU8  = static_cast<uint32_t>(juce::jlimit(0, 100, juce::roundToInt(lightWbNeutralize.load() * 100.0f)));
    const uint32_t csU8  = static_cast<uint32_t>(juce::jlimit(5, 100, juce::roundToInt(crowdSensitivity.load() * 100.0f)));
    const uint32_t bgU8  = crowdBgCaptureSeq.load() & 0xFFu;
    const uint32_t exU8  = crowdExcludeTopStrip.load() ? 1u : 0u;
    hdr[7] = wbU8 | (csU8 << 8) | (bgU8 << 16) | (exU8 << 24);

    std::memcpy(shmPtr, hdr, sizeof(hdr));
#endif
}

void MiMOEyeServer::waitAndConsumeResultSharedMemory(unsigned long waitMs)
{
#if JUCE_WINDOWS
    if (resShmEvent == nullptr || resShmPtr == nullptr)
    {
        juce::Thread::sleep(static_cast<int>(waitMs));
        return;
    }

    const unsigned long wr = WaitForSingleObject(resShmEvent, waitMs);
    if (wr != 0 && wr != 0x00000102UL /*WAIT_TIMEOUT*/)
        return;

    uint32_t hdr[4] {};
    std::memcpy(hdr, resShmPtr, sizeof(hdr));
    const uint32_t slotOff = (hdr[3] >= kResShmHeaderSize) ? hdr[3] : static_cast<uint32_t>(kResShmHeaderSize);
    if (hdr[0] != kResShmMagic || hdr[1] == lastResShmSeq || hdr[2] == 0
        || static_cast<size_t>(slotOff) + static_cast<size_t>(hdr[2]) > kResShmMaxBytes)
        return;

    lastResShmSeq = hdr[1];
    resShmActive.store(true);
    const char* jsonPtr = reinterpret_cast<const char*>(static_cast<const uint8_t*>(resShmPtr) + slotOff);
    const juce::String jsonText = juce::String::fromUTF8(jsonPtr, static_cast<int>(hdr[2]));
    if (jsonText.isNotEmpty())
        parseIncomingVisionJson(jsonText);
#else
    juce::Thread::sleep(static_cast<int>(waitMs));
#endif
}

juce::String MiMOEyeServer::getActiveBackendName() const
{
    const juce::ScopedLock sl(healthLock);
    return activeBackendName;
}

void MiMOEyeServer::restartWorker()
{
    setWorkerHealth(WorkerState::Starting, "Riavvio motore AI in corso...");
    if (!isThreadRunning() || serverSocket == nullptr || mpWorker == nullptr)
    {
        stopServer();
        startServer();
        return;
    }
    mpWorker->requestRestart();
}

void MiMOEyeServer::setWorkerHealth(WorkerState state, const juce::String& statusMsg)
{
    workerStateInt.store(static_cast<int>(state));
    const juce::ScopedLock sl(healthLock);
    workerStatusText = statusMsg;
}

MiMOEyeServer::WorkerState MiMOEyeServer::getWorkerState() const
{
    return static_cast<WorkerState>(workerStateInt.load());
}

juce::String MiMOEyeServer::getWorkerStatusText() const
{
    const juce::ScopedLock sl(healthLock);
    return workerStatusText;
}

bool MiMOEyeServer::isClientConnected() const
{
    const juce::int64 now = juce::Time::currentTimeMillis();
    const juce::int64 lastMs = lastMediaPipeDataMs.load();
    return clientConnected.load() && (lastMs > 0) && ((now - lastMs) < 3000);
}

int MiMOEyeServer::getClientFps() const
{
    return isClientConnected() ? clientFps.load() : 0;
}

juce::String MiMOEyeServer::getClientTypeDescription() const
{
    const auto ws = getWorkerState();
    if (ws == WorkerState::Error)
        return "Errore AI";
    if (isMediaPipeActive())
        return "MediaPipe AI (" + juce::String(juce::jmax(1, clientFps.load())) + " FPS)";
    if (ws == WorkerState::Starting)
        return "Avvio AI...";
    return "In attesa";
}

bool MiMOEyeServer::isMediaPipeActive() const
{
    const juce::int64 now = juce::Time::currentTimeMillis();
    const juce::int64 lastData = lastMediaPipeDataMs.load();
    return (lastData > 0) && ((now - lastData) < 2500);
}

HandTrackingState MiMOEyeServer::getLatestState()
{
    juce::ScopedLock sl(stateLock);
    // Se il worker AI non risponde da oltre 1.2s, non esporre mani congelate/fantasma
    const juce::int64 now = juce::Time::currentTimeMillis();
    if (currentState.lastTimestamp > 0 && (now - currentState.lastTimestamp) > 1200)
    {
        currentState.hasHand = false;
        currentState.hasSecondaryHand = false;
        currentState.dxConfidence = 0.0f;
        currentState.sxConfidence = 0.0f;
        currentState.extraHands.clear();
    }
    return currentState;
}

FaceTrackingState MiMOEyeServer::getLatestFaceState()
{
    juce::ScopedLock sl(stateLock);
    const juce::int64 now = juce::Time::currentTimeMillis();
    if (currentFaceState.lastTimestamp > 0 && (now - currentFaceState.lastTimestamp) > 1200)
    {
        currentFaceState.detected = false;
    }
    return currentFaceState;
}

BodyTrackingState MiMOEyeServer::getLatestBodyState()
{
    juce::ScopedLock sl(stateLock);
    const juce::int64 now = juce::Time::currentTimeMillis();
    if (currentBodyState.lastTimestamp > 0 && (now - currentBodyState.lastTimestamp) > 1200)
    {
        currentBodyState.detected = false;
        currentBodyState.extraPoses.clear();
    }
    return currentBodyState;
}

GestureTrackingState MiMOEyeServer::getLatestGestureState()
{
    juce::ScopedLock sl(stateLock);
    const juce::int64 now = juce::Time::currentTimeMillis();
    if (currentGestureState.lastTimestamp > 0 && (now - currentGestureState.lastTimestamp) > 1200)
    {
        currentGestureState.activeTriggers.fill(false);
        currentGestureState.gDxConf = 0.0f;
        currentGestureState.gSxConf = 0.0f;
        currentGestureState.gHandsSpeed = 0.0f;
        currentGestureState.gRubEnergy = 0.0f;
        currentGestureState.gbEnergy = 0.0f;
        currentGestureState.scHandsDist = 0.0f;
        currentGestureState.scPeopleDist = 0.0f;
        currentGestureState.scPeopleCount = 0.0f;
        currentGestureState.crEnergy = 0.0f;
        currentGestureState.crDensity = 0.0f;
        currentGestureState.crSync = 0.0f;
        currentGestureState.crZones.fill(0.0f);
        currentGestureState.touchLinks.clear();
    }
    return currentGestureState;
}

void MiMOEyeServer::clearTrackingStates()
{
    juce::ScopedLock sl(stateLock);
    currentState = HandTrackingState{};
    currentFaceState = FaceTrackingState{};
    currentBodyState = BodyTrackingState{};
    currentGestureState = GestureTrackingState{};
    prevPinchActiveState.fill(false);
    prevSecondaryPinchActiveState.fill(false);
    prevFaceTriggerState.fill(false);
    prevGestureTriggerState.fill(false);
    pendingPinchEvents.clear();
    pendingVisionEvents.clear();
}

std::vector<MiMOEyeServer::PinchEvent> MiMOEyeServer::consumePinchTriggers()
{
    juce::ScopedLock sl(stateLock);
    auto events = pendingPinchEvents;
    pendingPinchEvents.clear();
    for (auto& t : currentState.pinchTrigger)
        t = false;
    for (auto& t : currentState.secondaryPinchTrigger)
        t = false;
    return events;
}

std::vector<MiMOEyeServer::VisionTriggerEvent> MiMOEyeServer::consumeVisionTriggers()
{
    juce::ScopedLock sl(stateLock);
    auto events = pendingVisionEvents;
    pendingVisionEvents.clear();
    return events;
}

void MiMOEyeServer::setVisionConfig(bool enableHands, bool enableFace, bool enablePose,
                                    bool mirror, bool invertSides, float pinchSensitivity,
                                    bool enableCrowd)
{
    visionHandsEnabled.store(enableHands);
    visionFaceEnabled.store(enableFace);
    visionPoseEnabled.store(enablePose);
    visionCrowdEnabled.store(enableCrowd);
    visionMirror.store(mirror);
    visionInvertSides.store(invertSides);
    visionPinchSensitivity.store(juce::jlimit(0.65f, 1.60f, pinchSensitivity));
    writeSharedMemoryHeaderOnly();
}

void MiMOEyeServer::setLightConfig(bool autoMode, float gamma, float clahe, float denoise, float sharpen, float wbNeutralize)
{
    lightAutoMode.store(autoMode);
    lightGamma.store(juce::jlimit(0.40f, 2.40f, gamma));
    lightClahe.store(juce::jlimit(0.0f, 1.0f, clahe));
    lightDenoise.store(juce::jlimit(0.0f, 1.0f, denoise));
    lightSharpen.store(juce::jlimit(0.0f, 1.0f, sharpen));
    lightWbNeutralize.store(juce::jlimit(0.0f, 1.0f, wbNeutralize));
    writeSharedMemoryHeaderOnly();
}

void MiMOEyeServer::setCrowdConfig(bool exhibitionMode, bool freezeHold, float sensitivity, bool excludeTopStrip)
{
    crowdExhibitionMode.store(exhibitionMode);
    crowdFreezeHold.store(freezeHold);
    crowdSensitivity.store(juce::jlimit(0.05f, 1.0f, sensitivity));
    crowdExcludeTopStrip.store(excludeTopStrip);
    writeSharedMemoryHeaderOnly();
}

void MiMOEyeServer::triggerCrowdCaptureBg()
{
    crowdBgCaptureSeq.fetch_add(1);
    writeSharedMemoryHeaderOnly();
}

void MiMOEyeServer::pushVideoFrameForAnalysis(const juce::Image& frame)
{
    if (!frame.isValid())
        return;

    const int fw = frame.getWidth();
    const int fh = frame.getHeight();
    if (fw <= 0 || fh <= 0 || fw > 1280 || fh > 960)
        return;

    uint32_t nextSeq = latestFrameSeq.load() + 1;
    if (nextSeq == 0)
        nextSeq = 1;

    bool shmWrote = false;
#if JUCE_WINDOWS
    if (shmPtr != nullptr)
    {
        const size_t nBytes = static_cast<size_t>(fw) * static_cast<size_t>(fh) * 3u;
        if (kShmHeaderSize + nBytes <= kShmMaxBytes)
        {
            const juce::ScopedLock sl(frameLock);
            uint8_t* dstPixels = static_cast<uint8_t*>(shmPtr) + kShmHeaderSize;
            juce::Image::BitmapData bd(frame, juce::Image::BitmapData::readOnly);
            for (int y = 0; y < fh; ++y)
            {
                const auto* srcLine = reinterpret_cast<const juce::PixelRGB*>(bd.getLinePointer(y));
                uint8_t* dstRow = dstPixels + static_cast<size_t>(y) * static_cast<size_t>(fw) * 3u;
                for (int x = 0; x < fw; ++x)
                {
                    dstRow[x * 3 + 0] = srcLine[x].getRed();
                    dstRow[x * 3 + 1] = srcLine[x].getGreen();
                    dstRow[x * 3 + 2] = srcLine[x].getBlue();
                }
            }
            std::atomic_thread_fence(std::memory_order_release);
            lastFrameW.store(fw);
            lastFrameH.store(fh);
            latestFrameSeq.store(nextSeq);
            writeSharedMemoryHeaderOnly();
            if (shmEvent != nullptr)
                SetEvent(shmEvent);
            shmWrote = true;
        }
    }
#endif

    // Salta la compressione JPEG quando il worker e' agganciato via SharedMemory (zero-copy latency!)
    const juce::int64 nowMs = juce::Time::currentTimeMillis();
    const juce::int64 lastPull = lastHttpFramePullMs.load();
    const bool needJpeg = !shmWrote || !shmWorkerAttached.load() || (lastPull > 0 && (nowMs - lastPull) < 3000);
    if (needJpeg)
    {
        juce::MemoryOutputStream mos;
        juce::JPEGImageFormat jpegFmt;
        jpegFmt.setQuality(0.80f);
        if (jpegFmt.writeImageToStream(frame, mos))
        {
            const juce::ScopedLock sl(frameLock);
            latestFrameJpeg.replaceAll(mos.getData(), mos.getDataSize());
            if (!shmWrote)
                latestFrameSeq.store(nextSeq);
        }
    }
}

void MiMOEyeServer::injectTestPinch(int fingerIdx, float velocity)
{
    if (fingerIdx < 0 || fingerIdx >= 4)
        return;

    {
        juce::ScopedLock sl(stateLock);
        currentState.hasHand = true;
        currentState.dxConfidence = 1.0f;
        currentState.pinchTrigger[static_cast<size_t>(fingerIdx)] = true;
        currentState.pinchVelocity[static_cast<size_t>(fingerIdx)] = velocity;
        currentState.pinches[static_cast<size_t>(fingerIdx)] = 1.0f;
        currentState.lastTimestamp = juce::Time::currentTimeMillis();
        pendingPinchEvents.push_back({ fingerIdx, velocity, false });
    }

    if (onPinchTrigger)
        onPinchTrigger(fingerIdx, velocity, false);
}

void MiMOEyeServer::injectTestHandMove(float normX, float normY, float normZ)
{
    juce::ScopedLock sl(stateLock);
    currentState.hasHand = true;
    currentState.dxConfidence = 1.0f;
    currentState.palmX = juce::jlimit(0.0f, 1.0f, normX);
    currentState.palmY = juce::jlimit(0.0f, 1.0f, normY);
    currentState.palmZ = juce::jlimit(0.0f, 1.0f, normZ);
    currentState.lastTimestamp = juce::Time::currentTimeMillis();
}

void MiMOEyeServer::injectTestFaceTrigger(const juce::String& sourceNodeId, const juce::String& triggerPinId,
                                          int subVoice, float velocity)
{
    {
        juce::ScopedLock sl(stateLock);
        pendingVisionEvents.push_back({ sourceNodeId, triggerPinId, subVoice, velocity });
    }
    if (onVisionTrigger)
        onVisionTrigger(sourceNodeId, triggerPinId, subVoice, velocity);
}

void MiMOEyeServer::oscMessageReceived(const juce::OSCMessage& message)
{
    const juce::String addr = message.getAddressPattern().toString();
    clientConnected.store(true);
    lastMediaPipeDataMs.store(juce::Time::currentTimeMillis());

    if (addr == "/mimo/eye/palm" && message.size() >= 2)
    {
        juce::ScopedLock sl(stateLock);
        currentState.hasHand = true;
        currentState.dxConfidence = 0.9f;
        currentState.palmX = message[0].getFloat32();
        currentState.palmY = message[1].getFloat32();
        if (message.size() >= 3)
            currentState.palmZ = message[2].getFloat32();
        currentState.lastTimestamp = juce::Time::currentTimeMillis();
    }
    else if (addr == "/mimo/eye/hand" && message.size() >= 3)
    {
        juce::ScopedLock sl(stateLock);
        currentState.hasHand = true;
        currentState.dxConfidence = 0.9f;
        currentState.palmX = message[0].getFloat32();
        currentState.palmY = message[1].getFloat32();
        currentState.palmZ = message[2].getFloat32();
        if (message.size() >= 4)
            currentState.fist = message[3].getFloat32();
        currentState.lastTimestamp = juce::Time::currentTimeMillis();
    }
    else if (addr == "/mimo/eye/pinch" && message.size() >= 1)
    {
        const int finger = message[0].getInt32();
        const float vel = (message.size() >= 2) ? message[1].getFloat32() : 0.85f;
        if (finger >= 0 && finger < 4)
            injectTestPinch(finger, vel);
    }
}

void MiMOEyeServer::run()
{
    serverSocket = std::make_unique<juce::StreamingSocket>();
    const int candidatePorts[] = { httpPort, 47811, 47812, 47813, 47814, 47815, 0 };
    bool bound = false;
    for (int candPort : candidatePorts)
    {
        if (serverSocket->createListener(candPort, "127.0.0.1") || serverSocket->createListener(candPort, ""))
        {
            const int actualPort = serverSocket->getBoundPort();
            if (actualPort > 0 && actualPort != httpPort)
            {
                httpPort = actualPort;
                initSharedMemory();
            }
            bound = true;
            break;
        }
    }

    if (!bound)
    {
        setWorkerHealth(WorkerState::Error, "Porta locale occupata (premi Riavvia AI)");
        return;
    }

    mpWorker = std::make_unique<LocalMediaPipeWorker>(*this, httpPort);

    while (!threadShouldExit())
    {
        auto* rawClient = serverSocket->waitForNextConnection();
        if (rawClient == nullptr)
        {
            if (threadShouldExit())
                break;
            juce::Thread::sleep(10);
            continue;
        }

        httpPool.addJob([this, rawClient]() {
            handleIncomingConnection(std::unique_ptr<juce::StreamingSocket>(rawClient));
        });
    }
}

void MiMOEyeServer::handleIncomingConnection(std::unique_ptr<juce::StreamingSocket> client)
{
    if (client == nullptr)
        return;

    char buffer[8192];

    while (!threadShouldExit() && client->isConnected())
    {
        if (client->waitUntilReady(true, 2500) != 1)
        {
            client->close();
            return;
        }

        juce::MemoryBlock reqData;
        int headerEndPos = -1;
        int contentLength = 0;

        for (int attempt = 0; attempt < 25 && !threadShouldExit(); ++attempt)
        {
            if (attempt > 0 && client->waitUntilReady(true, 100) != 1)
                break;

            const int n = client->read(buffer, sizeof(buffer), false);
            if (n <= 0)
                break;

            reqData.append(buffer, static_cast<size_t>(n));
            const juce::String partial = juce::String::fromUTF8(static_cast<const char*>(reqData.getData()),
                                                               static_cast<int>(reqData.getSize()));
            headerEndPos = partial.indexOf("\r\n\r\n");
            if (headerEndPos >= 0)
            {
                auto lines = juce::StringArray::fromLines(partial.substring(0, headerEndPos));
                for (const auto& l : lines)
                {
                    if (l.startsWithIgnoreCase("Content-Length:"))
                    {
                        contentLength = l.fromFirstOccurrenceOf(":", false, false).trim().getIntValue();
                        break;
                    }
                }
                break;
            }
        }

        if (reqData.getSize() == 0)
        {
            client->close();
            return;
        }

        if (headerEndPos >= 0 && contentLength > 0 && contentLength < 512 * 1024)
        {
            const juce::String currentStr = juce::String::fromUTF8(static_cast<const char*>(reqData.getData()),
                                                                  static_cast<int>(reqData.getSize()));
            const int bodyStartByte = currentStr.substring(0, headerEndPos + 4).getNumBytesAsUTF8();
            while (static_cast<int>(reqData.getSize()) - bodyStartByte < contentLength && !threadShouldExit())
            {
                if (client->waitUntilReady(true, 250) != 1)
                    break;
                const int n = client->read(buffer, sizeof(buffer), false);
                if (n <= 0)
                    break;
                reqData.append(buffer, static_cast<size_t>(n));
            }
        }

        const juce::String request = juce::String::fromUTF8(static_cast<const char*>(reqData.getData()),
                                                            static_cast<int>(reqData.getSize()));

        handleHttpRequest(*client, request);
    }
}

void MiMOEyeServer::handleHttpRequest(juce::StreamingSocket& client, const juce::String& request)
{
    const juce::String firstLine = request.upToFirstOccurrenceOf("\r\n", false, false);

    if (firstLine.containsIgnoreCase("GET /frame.jpg"))
    {
        lastHttpFramePullMs.store(juce::Time::currentTimeMillis());
        // Legge eventuale ?last=N per evitare re-invio di frame duplicati
        int workerLastSeq = -1;
        const int qPos = firstLine.indexOf("?last=");
        if (qPos >= 0)
        {
            const juce::String tail = firstLine.substring(qPos + 6).upToFirstOccurrenceOf(" ", false, false);
            workerLastSeq = tail.getIntValue();
        }

        juce::MemoryBlock jpegCopy;
        uint32_t seq = 0;
        {
            const juce::ScopedLock sl(frameLock);
            seq = latestFrameSeq.load();
            if (static_cast<int>(seq) != workerLastSeq)
                jpegCopy = latestFrameJpeg;
        }

        juce::String configHeaders;
        configHeaders << "X-MiMO-Hands: " << (visionHandsEnabled.load() ? "1" : "0") << "\r\n"
                      << "X-MiMO-Face: " << (visionFaceEnabled.load() ? "1" : "0") << "\r\n"
                      << "X-MiMO-Pose: " << (visionPoseEnabled.load() ? "1" : "0") << "\r\n"
                      << "X-MiMO-Crowd: " << (visionCrowdEnabled.load() ? "1" : "0") << "\r\n"
                      << "X-MiMO-Mirror: " << (visionMirror.load() ? "1" : "0") << "\r\n"
                      << "X-MiMO-InvertSides: " << (visionInvertSides.load() ? "1" : "0") << "\r\n"
                      << "X-MiMO-Lead: " << (visionKinematicLead.load() ? "1" : "0") << "\r\n"
                      << "X-MiMO-LightAuto: " << (lightAutoMode.load() ? "1" : "0") << "\r\n"
                      << "X-MiMO-Backend: " << visionBackendMode.load() << "\r\n"
                      << "X-MiMO-PinchSens: " << juce::String(visionPinchSensitivity.load(), 2) << "\r\n";

        if (jpegCopy.getSize() > 0)
        {
            juce::String hdr;
            hdr << "HTTP/1.1 200 OK\r\n"
                << "Content-Type: image/jpeg\r\n"
                << "Cache-Control: no-store\r\n"
                << "X-Frame-Seq: " << static_cast<int>(seq) << "\r\n"
                << configHeaders
                << "Content-Length: " << static_cast<int>(jpegCopy.getSize()) << "\r\n"
                << "Connection: keep-alive\r\n\r\n";

            juce::MemoryBlock packet;
            packet.append(hdr.toRawUTF8(), hdr.getNumBytesAsUTF8());
            packet.append(jpegCopy.getData(), jpegCopy.getSize());
            writeAllToSocket(client, static_cast<const char*>(packet.getData()), static_cast<int>(packet.getSize()));
        }
        else
        {
            juce::String emptyResp;
            emptyResp << "HTTP/1.1 204 No Content\r\n"
                      << "X-Frame-Seq: " << static_cast<int>(seq) << "\r\n"
                      << configHeaders
                      << "Connection: keep-alive\r\n\r\n";
            writeAllToSocket(client, emptyResp.toRawUTF8(), emptyResp.getNumBytesAsUTF8());
        }
        return;
    }
    else if (firstLine.startsWithIgnoreCase("POST /data"))
    {
        const auto body = request.fromFirstOccurrenceOf("\r\n\r\n", false, false);
        parseIncomingVisionJson(body);

        const char resp[] =
            "HTTP/1.1 200 OK\r\n"
            "Content-Type: text/plain\r\n"
            "Content-Length: 2\r\n"
            "Connection: keep-alive\r\n\r\nOK";
        writeAllToSocket(client, resp, static_cast<int>(sizeof(resp) - 1));
        return;
    }

    const char notFound[] =
        "HTTP/1.1 404 Not Found\r\n"
        "Content-Length: 0\r\n"
        "Connection: close\r\n\r\n";
    writeAllToSocket(client, notFound, static_cast<int>(sizeof(notFound) - 1));
    client.close();
}

static void fillPointArray(const juce::var& arrVar, FacePoint* dst, size_t maxCount)
{
    if (!arrVar.isArray())
        return;
    const auto* arr = arrVar.getArray();
    const size_t n = juce::jmin(maxCount, static_cast<size_t>(arr->size()));
    for (size_t i = 0; i < n; ++i)
    {
        const auto& pt = (*arr)[static_cast<int>(i)];
        if (pt.isArray() && pt.size() >= 2)
        {
            dst[i].x = juce::jlimit(0.0f, 1.0f, static_cast<float>(pt[0]));
            dst[i].y = juce::jlimit(0.0f, 1.0f, static_cast<float>(pt[1]));
        }
    }
}

void MiMOEyeServer::parseIncomingVisionJson(const juce::String& jsonText)
{
    auto varParsed = juce::JSON::parse(jsonText);
    if (!varParsed.isObject())
        return;

    auto* obj = varParsed.getDynamicObject();
    if (obj == nullptr)
        return;

    const juce::int64 nowMs = juce::Time::currentTimeMillis();
    const bool ready = static_cast<bool>(obj->getProperty("ready"));
    const bool hReady = static_cast<bool>(obj->getProperty("hands_ready"));
    const bool fReady = static_cast<bool>(obj->getProperty("face_ready"));
    const bool pReady = static_cast<bool>(obj->getProperty("pose_ready"));
    const bool isShm  = static_cast<bool>(obj->getProperty("shm"));
    const bool isResShm = static_cast<bool>(obj->getProperty("res_shm"));
    const juce::String backendStr = obj->getProperty("backend").toString().trim();
    const juce::String errText = obj->getProperty("error").toString().trim();

    handsModelReady.store(hReady);
    faceModelReady.store(fReady);
    poseModelReady.store(pReady);
    shmWorkerAttached.store(isShm);
    if (isResShm)
        resShmActive.store(true);
    if (backendStr.isNotEmpty())
    {
        const juce::ScopedLock sl(healthLock);
        activeBackendName = backendStr;
    }
    if (obj->hasProperty("inference_ms"))
        workerInferenceMs.store(static_cast<float>(obj->getProperty("inference_ms")));
    clientConnected.store(true);
    lastMediaPipeDataMs.store(nowMs);

    if (errText.isNotEmpty())
        setWorkerHealth(WorkerState::Error, errText);
    else if (ready)
    {
        const juce::String bName = backendStr.isNotEmpty() ? backendStr : getActiveBackendName();
        const juce::String trTag = (isResShm || resShmActive.load()) ? " [Dual-SHM Zero-HTTP]" : (isShm ? " [SHM]" : "");
        setWorkerHealth(WorkerState::Ready, bName + trTag);
    }
    else
        setWorkerHealth(WorkerState::Starting, "Caricamento modelli MediaPipe...");

    const juce::String msgType = obj->getProperty("type").toString();
    if (obj->hasProperty("fps"))
        clientFps.store(static_cast<int>(obj->getProperty("fps")));

    if (msgType == "vision_health")
        return;

    std::vector<PinchEvent> newlyTriggeredPinches;
    std::vector<VisionTriggerEvent> newlyTriggeredVision;

    {
        juce::ScopedLock sl(stateLock);

        currentState.lastTimestamp = nowMs;
        currentState.fps = static_cast<float>(clientFps.load());
        currentState.frameCount++;

        const int filter = handFilterMode.load();
        const bool trigOn = pinchTriggerEnabled.load();

        // 1. PARSING MANI: Strict DX ('Right') / SX ('Left') isolation, ZERO swap!
        const juce::DynamicObject* rightObj = nullptr;
        const juce::DynamicObject* leftObj = nullptr;

        auto handsVar = obj->getProperty("hands");
        if (handsVar.isArray())
        {
            const auto* handsArr = handsVar.getArray();
            for (const auto& hv : *handsArr)
            {
                if (auto* hObj = hv.getDynamicObject())
                {
                    const juce::String side = hObj->getProperty("handedness").toString();
                    if (side.equalsIgnoreCase("Right") && filter != 2)
                        rightObj = hObj;
                    else if (side.equalsIgnoreCase("Left") && filter != 1)
                        leftObj = hObj;
                }
            }
        }

        auto populateHandSlot = [&](const juce::DynamicObject* hObj,
                                    bool& hasFlag,
                                    float& confidence,
                                    juce::String& handednessLabel,
                                    const juce::String& fixedSide,
                                    std::array<HandLandmark, 21>& landmarksOut,
                                    float& palmX, float& palmY, float& palmZ,
                                    float& fistOut, float& tiltOut,
                                    std::array<float, 5>& flexOut,
                                    std::array<float, 4>& pinchValsOut,
                                    std::array<bool, 4>& pinchActiveOut,
                                    std::array<bool, 4>& pinchTriggerOut,
                                    std::array<float, 4>& pinchVelOut,
                                    std::array<bool, 4>& prevPinchActive,
                                    bool isSecondarySlot)
        {
            handednessLabel = fixedSide;

            if (hObj == nullptr)
            {
                hasFlag = false;
                confidence = 0.0f;
                pinchActiveOut.fill(false);
                pinchTriggerOut.fill(false);
                pinchValsOut.fill(0.0f);
                prevPinchActive.fill(false);
                return;
            }

            hasFlag = true;
            confidence = hObj->hasProperty("confidence") ? static_cast<float>(hObj->getProperty("confidence")) : 0.9f;

            if (auto* palmObj = hObj->getProperty("palm").getDynamicObject())
            {
                palmX = juce::jlimit(0.0f, 1.0f, static_cast<float>(palmObj->getProperty("x")));
                palmY = juce::jlimit(0.0f, 1.0f, static_cast<float>(palmObj->getProperty("y")));
                palmZ = juce::jlimit(0.0f, 1.0f, static_cast<float>(palmObj->getProperty("z")));
            }

            if (hObj->hasProperty("fist"))
                fistOut = juce::jlimit(0.0f, 1.0f, static_cast<float>(hObj->getProperty("fist")));
            if (hObj->hasProperty("tilt"))
                tiltOut = juce::jlimit(0.0f, 1.0f, static_cast<float>(hObj->getProperty("tilt")));

            if (const auto* fArr = hObj->getProperty("finger_flex").getArray())
            {
                for (int i = 0; i < juce::jmin(5, fArr->size()); ++i)
                    flexOut[static_cast<size_t>(i)] = juce::jlimit(0.0f, 1.0f, static_cast<float>((*fArr)[i]));
            }

            if (const auto* lArr = hObj->getProperty("landmarks").getArray())
            {
                const int nPts = juce::jmin(21, lArr->size());
                for (int i = 0; i < nPts; ++i)
                {
                    const auto& pVar = (*lArr)[i];
                    if (pVar.isArray() && pVar.size() >= 2)
                    {
                        landmarksOut[static_cast<size_t>(i)].x = juce::jlimit(0.0f, 1.0f, static_cast<float>(pVar[0]));
                        landmarksOut[static_cast<size_t>(i)].y = juce::jlimit(0.0f, 1.0f, static_cast<float>(pVar[1]));
                        if (pVar.size() >= 3)
                            landmarksOut[static_cast<size_t>(i)].z = static_cast<float>(pVar[2]);
                    }
                }
            }

            if (const auto* pArr = hObj->getProperty("pinches").getArray())
            {
                for (int i = 0; i < juce::jmin(4, pArr->size()); ++i)
                    pinchValsOut[static_cast<size_t>(i)] = juce::jlimit(0.0f, 1.0f, static_cast<float>((*pArr)[i]));
            }

            const auto* pActArr = hObj->getProperty("pinch_active").getArray();
            const auto* pVelArr = hObj->getProperty("pinch_vel").getArray();

            for (size_t i = 0; i < 4; ++i)
            {
                const bool isAct = (pActArr != nullptr && static_cast<int>(i) < pActArr->size())
                    ? static_cast<bool>((*pActArr)[static_cast<int>(i)])
                    : (pinchValsOut[i] >= 0.85f);
                const float vel = (pVelArr != nullptr && static_cast<int>(i) < pVelArr->size())
                    ? juce::jlimit(0.35f, 1.0f, static_cast<float>((*pVelArr)[static_cast<int>(i)]))
                    : 0.85f;

                pinchActiveOut[i] = isAct;
                pinchVelOut[i] = vel;

                if (trigOn && isAct && !prevPinchActive[i])
                {
                    pinchTriggerOut[i] = true;
                    PinchEvent ev { static_cast<int>(i), vel, isSecondarySlot };
                    pendingPinchEvents.push_back(ev);
                    newlyTriggeredPinches.push_back(ev);
                }
                prevPinchActive[i] = isAct;
            }
        };

        populateHandSlot(rightObj,
                         currentState.hasHand, currentState.dxConfidence, currentState.handedness, "Right",
                         currentState.landmarks,
                         currentState.palmX, currentState.palmY, currentState.palmZ,
                         currentState.fist, currentState.handTilt,
                         currentState.fingerFlex, currentState.pinches,
                         currentState.pinchActive, currentState.pinchTrigger, currentState.pinchVelocity,
                         prevPinchActiveState, false);

        populateHandSlot(leftObj,
                         currentState.hasSecondaryHand, currentState.sxConfidence, currentState.secondaryHandedness, "Left",
                         currentState.secondaryLandmarks,
                         currentState.secondaryPalmX, currentState.secondaryPalmY, currentState.secondaryPalmZ,
                         currentState.secondaryFist, currentState.secondaryHandTilt,
                         currentState.secondaryFingerFlex, currentState.secondaryPinches,
                         currentState.secondaryPinchActive, currentState.secondaryPinchTrigger, currentState.secondaryPinchVelocity,
                         prevSecondaryPinchActiveState, true);

        currentState.extraHands.clear();
        if (const auto* exHandsArr = obj->getProperty("extra_hands").getArray())
        {
            for (const auto& ehv : *exHandsArr)
            {
                if (auto* ehObj = ehv.getDynamicObject())
                {
                    ExtraHandOverlay ex;
                    ex.handedness = ehObj->getProperty("handedness").toString();
                    ex.confidence = ehObj->hasProperty("confidence")
                        ? juce::jlimit(0.0f, 1.0f, static_cast<float>(ehObj->getProperty("confidence")))
                        : 0.85f;
                    if (auto* pObj = ehObj->getProperty("palm").getDynamicObject())
                    {
                        ex.palmX = juce::jlimit(0.0f, 1.0f, static_cast<float>(pObj->getProperty("x")));
                        ex.palmY = juce::jlimit(0.0f, 1.0f, static_cast<float>(pObj->getProperty("y")));
                    }
                    if (const auto* lArr = ehObj->getProperty("landmarks").getArray())
                    {
                        const int nPts = juce::jmin(21, lArr->size());
                        for (int li = 0; li < nPts; ++li)
                        {
                            const auto& pVar = (*lArr)[li];
                            if (pVar.isArray() && pVar.size() >= 2)
                            {
                                ex.landmarks[static_cast<size_t>(li)].x = juce::jlimit(0.0f, 1.0f, static_cast<float>(pVar[0]));
                                ex.landmarks[static_cast<size_t>(li)].y = juce::jlimit(0.0f, 1.0f, static_cast<float>(pVar[1]));
                                if (pVar.size() >= 3)
                                    ex.landmarks[static_cast<size_t>(li)].z = static_cast<float>(pVar[2]);
                            }
                        }
                    }
                    currentState.extraHands.push_back(std::move(ex));
                }
            }
        }

        // 2. PARSING VOLTO: Sopracciglia DX/SX, Occhi DX/SX, Sorriso, Baffi
        currentFaceState.faceReady = fReady;
        currentFaceState.lastTimestamp = nowMs;

        if (auto* faceObj = obj->getProperty("face").getDynamicObject())
        {
            const bool detected = static_cast<bool>(faceObj->getProperty("detected"));
            currentFaceState.detected = detected;

            if (!detected)
            {
                currentFaceState.hasOverlay = false;
                prevFaceTriggerState.fill(false);
            }
            else
            {
                if (auto* br = faceObj->getProperty("brows").getDynamicObject())
                {
                    currentFaceState.browDxLift   = juce::jlimit(0.0f, 1.0f, static_cast<float>(br->getProperty("dx_lift")));
                    currentFaceState.browDxFurrow = juce::jlimit(0.0f, 1.0f, static_cast<float>(br->getProperty("dx_furrow")));
                    currentFaceState.browSxLift   = juce::jlimit(0.0f, 1.0f, static_cast<float>(br->getProperty("sx_lift")));
                    currentFaceState.browSxFurrow = juce::jlimit(0.0f, 1.0f, static_cast<float>(br->getProperty("sx_furrow")));
                    currentFaceState.browsTilt    = juce::jlimit(0.0f, 1.0f, static_cast<float>(br->getProperty("tilt")));
                }

                if (auto* ey = faceObj->getProperty("eyes").getDynamicObject())
                {
                    currentFaceState.eyeDxOpen  = juce::jlimit(0.0f, 1.0f, static_cast<float>(ey->getProperty("dx_open")));
                    currentFaceState.eyeDxBlink = juce::jlimit(0.0f, 1.0f, static_cast<float>(ey->getProperty("dx_blink")));
                    currentFaceState.eyeSxOpen  = juce::jlimit(0.0f, 1.0f, static_cast<float>(ey->getProperty("sx_open")));
                    currentFaceState.eyeSxBlink = juce::jlimit(0.0f, 1.0f, static_cast<float>(ey->getProperty("sx_blink")));
                    currentFaceState.gazeX      = juce::jlimit(0.0f, 1.0f, static_cast<float>(ey->getProperty("gaze_x")));
                    currentFaceState.gazeY      = juce::jlimit(0.0f, 1.0f, static_cast<float>(ey->getProperty("gaze_y")));
                    currentFaceState.eyesWide   = juce::jlimit(0.0f, 1.0f, static_cast<float>(ey->getProperty("wide")));
                }

                if (auto* sm = faceObj->getProperty("smile").getDynamicObject())
                {
                    currentFaceState.smileAmount = juce::jlimit(0.0f, 1.0f, static_cast<float>(sm->getProperty("amount")));
                    currentFaceState.smileWidth  = juce::jlimit(0.0f, 1.0f, static_cast<float>(sm->getProperty("width")));
                    currentFaceState.mouthOpen   = juce::jlimit(0.0f, 1.0f, static_cast<float>(sm->getProperty("mouth_open")));
                    currentFaceState.smileDx     = juce::jlimit(0.0f, 1.0f, static_cast<float>(sm->getProperty("dx")));
                    currentFaceState.smileSx     = juce::jlimit(0.0f, 1.0f, static_cast<float>(sm->getProperty("sx")));
                }

                if (auto* mf = faceObj->getProperty("mustache").getDynamicObject())
                {
                    currentFaceState.baffiCurl   = juce::jlimit(0.0f, 1.0f, static_cast<float>(mf->getProperty("curl")));
                    currentFaceState.baffiWiggle = juce::jlimit(0.0f, 1.0f, static_cast<float>(mf->getProperty("wiggle")));
                    currentFaceState.baffiDx     = juce::jlimit(0.0f, 1.0f, static_cast<float>(mf->getProperty("dx")));
                    currentFaceState.baffiSx     = juce::jlimit(0.0f, 1.0f, static_cast<float>(mf->getProperty("sx")));
                }

                if (auto* ov = faceObj->getProperty("overlay").getDynamicObject())
                {
                    currentFaceState.hasOverlay = true;
                    fillPointArray(ov->getProperty("brow_dx"),  currentFaceState.browDxPts.data(),  currentFaceState.browDxPts.size());
                    fillPointArray(ov->getProperty("brow_sx"),  currentFaceState.browSxPts.data(),  currentFaceState.browSxPts.size());
                    fillPointArray(ov->getProperty("eye_dx"),   currentFaceState.eyeDxPts.data(),   currentFaceState.eyeDxPts.size());
                    fillPointArray(ov->getProperty("eye_sx"),   currentFaceState.eyeSxPts.data(),   currentFaceState.eyeSxPts.size());
                    fillPointArray(ov->getProperty("mouth"),    currentFaceState.mouthPts.data(),    currentFaceState.mouthPts.size());
                    fillPointArray(ov->getProperty("mustache"), currentFaceState.mustachePts.data(), currentFaceState.mustachePts.size());

                    auto readSinglePt = [](const juce::var& v, FacePoint& p)
                    {
                        if (v.isArray() && v.size() >= 2)
                        {
                            p.x = juce::jlimit(0.0f, 1.0f, static_cast<float>(v[0]));
                            p.y = juce::jlimit(0.0f, 1.0f, static_cast<float>(v[1]));
                        }
                    };
                    readSinglePt(ov->getProperty("iris_dx"),   currentFaceState.irisDx);
                    readSinglePt(ov->getProperty("iris_sx"),   currentFaceState.irisSx);
                    readSinglePt(ov->getProperty("subnasale"), currentFaceState.subnasale);
                }

                if (auto* tr = faceObj->getProperty("triggers").getDynamicObject())
                {
                    auto handleFaceTrig = [&](size_t idx, const char* key, bool& stateField,
                                              const char* nodeId, const char* pinId, int subVoice)
                    {
                        const bool active = static_cast<bool>(tr->getProperty(key));
                        stateField = active;
                        if (active && !prevFaceTriggerState[idx])
                        {
                            VisionTriggerEvent ev { nodeId, pinId, subVoice, 0.85f };
                            pendingVisionEvents.push_back(ev);
                            newlyTriggeredVision.push_back(ev);
                        }
                        prevFaceTriggerState[idx] = active;
                    };

                    handleFaceTrig(0,  "brow_dx_raise",     currentFaceState.trigBrowDxRaise,     "hw-brows",    "trigger:brow_dx_raise",     0);
                    handleFaceTrig(1,  "brow_dx_furrow",    currentFaceState.trigBrowDxFurrow,    "hw-brows",    "trigger:brow_dx_furrow",    1);
                    handleFaceTrig(2,  "brow_sx_raise",     currentFaceState.trigBrowSxRaise,     "hw-brows",    "trigger:brow_sx_raise",     2);
                    handleFaceTrig(3,  "brow_sx_furrow",    currentFaceState.trigBrowSxFurrow,    "hw-brows",    "trigger:brow_sx_furrow",    3);
                    handleFaceTrig(4,  "brows_both",        currentFaceState.trigBrowsBoth,       "hw-brows",    "trigger:brows_both",        4);
                    handleFaceTrig(5,  "eye_dx_blink",      currentFaceState.trigEyeDxBlink,      "hw-eyes",     "trigger:eye_dx_blink",      0);
                    handleFaceTrig(6,  "eye_sx_blink",      currentFaceState.trigEyeSxBlink,      "hw-eyes",     "trigger:eye_sx_blink",      1);
                    handleFaceTrig(7,  "eyes_double_blink", currentFaceState.trigEyesDoubleBlink, "hw-eyes",     "trigger:eyes_double_blink", 2);
                    handleFaceTrig(8,  "smile_snap",        currentFaceState.trigSmileSnap,       "hw-smile",    "trigger:smile_snap",        0);
                    handleFaceTrig(9,  "mouth_pop",         currentFaceState.trigMouthPop,        "hw-smile",    "trigger:mouth_pop",         1);
                    handleFaceTrig(10, "baffi_twitch",      currentFaceState.trigBaffiTwitch,     "hw-mustache", "trigger:baffi_twitch",      0);
                    handleFaceTrig(11, "baffi_dx_snap",     currentFaceState.trigBaffiDxSnap,     "hw-mustache", "trigger:baffi_dx_snap",     1);
                    handleFaceTrig(12, "baffi_sx_snap",     currentFaceState.trigBaffiSxSnap,     "hw-mustache", "trigger:baffi_sx_snap",     2);
                }
            }
        }

        // 3. PARSING CORPO INTERO (PoseLandmarker 33 -> 17 giunti canonici DX/SX + arti + corpi extra)
        currentBodyState.bodyReady = pReady;
        currentBodyState.lastTimestamp = nowMs;
        currentBodyState.extraPoses.clear();

        if (auto* poseObj = obj->getProperty("pose").getDynamicObject())
        {
            const bool pDet = static_cast<bool>(poseObj->getProperty("detected"));
            currentBodyState.detected = pDet;
            if (pDet)
            {
                if (auto* core = poseObj->getProperty("core").getDynamicObject())
                {
                    currentBodyState.bodyX     = juce::jlimit(0.0f, 1.0f, static_cast<float>(core->getProperty("body_x")));
                    currentBodyState.bodyY     = juce::jlimit(0.0f, 1.0f, static_cast<float>(core->getProperty("body_y")));
                    currentBodyState.bodyZ     = juce::jlimit(0.0f, 1.0f, static_cast<float>(core->getProperty("body_z")));
                    currentBodyState.headX     = juce::jlimit(0.0f, 1.0f, static_cast<float>(core->getProperty("head_x")));
                    currentBodyState.headY     = juce::jlimit(0.0f, 1.0f, static_cast<float>(core->getProperty("head_y")));
                    currentBodyState.torsoLean = juce::jlimit(0.0f, 1.0f, static_cast<float>(core->getProperty("torso_lean")));
                }

                auto readArm = [](const juce::DynamicObject* aObj, float& wx, float& wy, float& ex, float& ey,
                                  float& bend, float& raise, float& vis)
                {
                    if (aObj == nullptr) return;
                    wx    = juce::jlimit(0.0f, 1.0f, static_cast<float>(aObj->getProperty("x")));
                    wy    = juce::jlimit(0.0f, 1.0f, static_cast<float>(aObj->getProperty("y")));
                    ex    = juce::jlimit(0.0f, 1.0f, static_cast<float>(aObj->getProperty("elbow_x")));
                    ey    = juce::jlimit(0.0f, 1.0f, static_cast<float>(aObj->getProperty("elbow_y")));
                    bend  = juce::jlimit(0.0f, 1.0f, static_cast<float>(aObj->getProperty("bend")));
                    raise = juce::jlimit(0.0f, 1.0f, static_cast<float>(aObj->getProperty("raise")));
                    vis   = juce::jlimit(0.0f, 1.0f, static_cast<float>(aObj->getProperty("vis")));
                };

                readArm(poseObj->getProperty("arm_dx").getDynamicObject(),
                        currentBodyState.armDxX, currentBodyState.armDxY,
                        currentBodyState.elbowDxX, currentBodyState.elbowDxY,
                        currentBodyState.armDxBend, currentBodyState.armDxRaise, currentBodyState.armDxVis);

                readArm(poseObj->getProperty("arm_sx").getDynamicObject(),
                        currentBodyState.armSxX, currentBodyState.armSxY,
                        currentBodyState.elbowSxX, currentBodyState.elbowSxY,
                        currentBodyState.armSxBend, currentBodyState.armSxRaise, currentBodyState.armSxVis);

                auto readLeg = [](const juce::DynamicObject* lObj, float& hipY, float& kx, float& ky,
                                  float& ax, float& ay, float& vis)
                {
                    if (lObj == nullptr) return;
                    hipY = juce::jlimit(0.0f, 1.0f, static_cast<float>(lObj->getProperty("hip_y")));
                    kx   = juce::jlimit(0.0f, 1.0f, static_cast<float>(lObj->getProperty("knee_x")));
                    ky   = juce::jlimit(0.0f, 1.0f, static_cast<float>(lObj->getProperty("knee_y")));
                    ax   = juce::jlimit(0.0f, 1.0f, static_cast<float>(lObj->getProperty("ankle_x")));
                    ay   = juce::jlimit(0.0f, 1.0f, static_cast<float>(lObj->getProperty("ankle_y")));
                    vis  = juce::jlimit(0.0f, 1.0f, static_cast<float>(lObj->getProperty("vis")));
                };

                readLeg(poseObj->getProperty("leg_dx").getDynamicObject(),
                        currentBodyState.hipDxY, currentBodyState.kneeDxX, currentBodyState.kneeDxY,
                        currentBodyState.ankleDxX, currentBodyState.ankleDxY, currentBodyState.legDxVis);

                readLeg(poseObj->getProperty("leg_sx").getDynamicObject(),
                        currentBodyState.hipSxY, currentBodyState.kneeSxX, currentBodyState.kneeSxY,
                        currentBodyState.ankleSxX, currentBodyState.ankleSxY, currentBodyState.legSxVis);

                if (const auto* jArr = poseObj->getProperty("joints").getArray())
                {
                    const size_t nJ = juce::jmin(currentBodyState.joints.size(), static_cast<size_t>(jArr->size()));
                    for (size_t ji = 0; ji < nJ; ++ji)
                    {
                        const auto& pt = (*jArr)[static_cast<int>(ji)];
                        if (pt.isArray() && pt.size() >= 2)
                        {
                            currentBodyState.joints[ji].x = juce::jlimit(0.0f, 1.0f, static_cast<float>(pt[0]));
                            currentBodyState.joints[ji].y = juce::jlimit(0.0f, 1.0f, static_cast<float>(pt[1]));
                            currentBodyState.jointVis[ji] = (pt.size() >= 3)
                                ? juce::jlimit(0.0f, 1.0f, static_cast<float>(pt[2]))
                                : 0.8f;
                        }
                    }
                }

                if (const auto* epArr = poseObj->getProperty("extra_poses").getArray())
                {
                    for (const auto& epv : *epArr)
                    {
                        if (const auto* ejArr = epv.getArray())
                        {
                            BodyTrackingState::ExtraPoseOverlay ep;
                            const size_t nJ = juce::jmin(ep.joints.size(), static_cast<size_t>(ejArr->size()));
                            for (size_t ji = 0; ji < nJ; ++ji)
                            {
                                const auto& pt = (*ejArr)[static_cast<int>(ji)];
                                if (pt.isArray() && pt.size() >= 2)
                                {
                                    ep.joints[ji].x = juce::jlimit(0.0f, 1.0f, static_cast<float>(pt[0]));
                                    ep.joints[ji].y = juce::jlimit(0.0f, 1.0f, static_cast<float>(pt[1]));
                                    ep.jointVis[ji] = (pt.size() >= 3)
                                        ? juce::jlimit(0.0f, 1.0f, static_cast<float>(pt[2]))
                                        : 0.7f;
                                }
                            }
                            currentBodyState.extraPoses.push_back(std::move(ep));
                        }
                    }
                }
            }
        }

        // 4. PARSING GESTURE CATEGORIZZATE (Mani DX/SX, Volto/Testa, Corpo, Social, Crowd, Luce)
        currentGestureState.lastTimestamp = nowMs;
        currentGestureState.touchLinks.clear();
        if (auto* lObj = obj->getProperty("light").getDynamicObject())
        {
            if (lObj->hasProperty("mean_y"))
                currentGestureState.lightMeanY = static_cast<float>(lObj->getProperty("mean_y"));
            if (lObj->hasProperty("status"))
                currentGestureState.lightStatus = lObj->getProperty("status").toString();
        }
        if (auto* gObj = obj->getProperty("gestures").getDynamicObject())
        {
            if (gObj->hasProperty("dx_conf"))         currentGestureState.gDxConf       = juce::jlimit(0.0f, 1.0f, static_cast<float>(gObj->getProperty("dx_conf")));
            if (gObj->hasProperty("sx_conf"))         currentGestureState.gSxConf       = juce::jlimit(0.0f, 1.0f, static_cast<float>(gObj->getProperty("sx_conf")));
            if (gObj->hasProperty("hands_speed"))     currentGestureState.gHandsSpeed   = juce::jlimit(0.0f, 1.0f, static_cast<float>(gObj->getProperty("hands_speed")));
            if (gObj->hasProperty("clap_vel"))        currentGestureState.gClapVel      = juce::jlimit(0.1f, 1.0f, static_cast<float>(gObj->getProperty("clap_vel")));
            if (gObj->hasProperty("rub_energy"))      currentGestureState.gRubEnergy    = juce::jlimit(0.0f, 1.0f, static_cast<float>(gObj->getProperty("rub_energy")));
            if (gObj->hasProperty("air_knob_dx"))     currentGestureState.gAirKnobDx    = juce::jlimit(0.0f, 1.0f, static_cast<float>(gObj->getProperty("air_knob_dx")));
            if (gObj->hasProperty("air_knob_sx"))     currentGestureState.gAirKnobSx    = juce::jlimit(0.0f, 1.0f, static_cast<float>(gObj->getProperty("air_knob_sx")));
            if (gObj->hasProperty("head_tilt"))       currentGestureState.gfHeadTilt    = juce::jlimit(0.0f, 1.0f, static_cast<float>(gObj->getProperty("head_tilt")));
            if (gObj->hasProperty("head_yaw"))        currentGestureState.gfHeadYaw     = juce::jlimit(0.0f, 1.0f, static_cast<float>(gObj->getProperty("head_yaw")));
            if (gObj->hasProperty("head_pitch"))      currentGestureState.gfHeadPitch   = juce::jlimit(0.0f, 1.0f, static_cast<float>(gObj->getProperty("head_pitch")));
            if (gObj->hasProperty("lean_x"))          currentGestureState.gbLeanX       = juce::jlimit(0.0f, 1.0f, static_cast<float>(gObj->getProperty("lean_x")));
            if (gObj->hasProperty("energy"))          currentGestureState.gbEnergy      = juce::jlimit(0.0f, 1.0f, static_cast<float>(gObj->getProperty("energy")));
            if (gObj->hasProperty("sc_hands_dist"))   currentGestureState.scHandsDist   = juce::jlimit(0.0f, 1.0f, static_cast<float>(gObj->getProperty("sc_hands_dist")));
            if (gObj->hasProperty("sc_people_dist"))  currentGestureState.scPeopleDist  = juce::jlimit(0.0f, 1.0f, static_cast<float>(gObj->getProperty("sc_people_dist")));
            if (gObj->hasProperty("sc_people_count")) currentGestureState.scPeopleCount = juce::jlimit(0.0f, 1.0f, static_cast<float>(gObj->getProperty("sc_people_count")));
            if (gObj->hasProperty("cr_energy"))       currentGestureState.crEnergy      = juce::jlimit(0.0f, 1.0f, static_cast<float>(gObj->getProperty("cr_energy")));
            if (gObj->hasProperty("cr_density"))      currentGestureState.crDensity     = juce::jlimit(0.0f, 1.0f, static_cast<float>(gObj->getProperty("cr_density")));
            if (gObj->hasProperty("cr_flow_x"))       currentGestureState.crFlowX       = juce::jlimit(0.0f, 1.0f, static_cast<float>(gObj->getProperty("cr_flow_x")));
            if (gObj->hasProperty("cr_flow_y"))       currentGestureState.crFlowY       = juce::jlimit(0.0f, 1.0f, static_cast<float>(gObj->getProperty("cr_flow_y")));
            if (gObj->hasProperty("cr_sync"))         currentGestureState.crSync        = juce::jlimit(0.0f, 1.0f, static_cast<float>(gObj->getProperty("cr_sync")));
            if (const auto* czArr = gObj->getProperty("cr_zones").getArray())
            {
                for (int zi = 0; zi < 4 && zi < czArr->size(); ++zi)
                    currentGestureState.crZones[static_cast<size_t>(zi)] = juce::jlimit(0.0f, 1.0f, static_cast<float>((*czArr)[zi]));
            }

            if (const auto* tlArr = gObj->getProperty("touch_links").getArray())
            {
                for (const auto& tlv : *tlArr)
                {
                    if (const auto* tArr = tlv.getArray())
                    {
                        if (tArr->size() >= 5)
                        {
                            TouchLink tl;
                            tl.x1 = juce::jlimit(0.0f, 1.0f, static_cast<float>((*tArr)[0]));
                            tl.y1 = juce::jlimit(0.0f, 1.0f, static_cast<float>((*tArr)[1]));
                            tl.x2 = juce::jlimit(0.0f, 1.0f, static_cast<float>((*tArr)[2]));
                            tl.y2 = juce::jlimit(0.0f, 1.0f, static_cast<float>((*tArr)[3]));
                            tl.kind = (*tArr)[4].toString();
                            currentGestureState.touchLinks.push_back(std::move(tl));
                        }
                    }
                }
            }

            if (auto* gTr = gObj->getProperty("triggers").getDynamicObject())
            {
                const auto& specs = getGestureTriggerSpecs();
                for (size_t gi = 0; gi < specs.size(); ++gi)
                {
                    const bool active = static_cast<bool>(gTr->getProperty(specs[gi].jsonKey));
                    currentGestureState.activeTriggers[gi] = active;
                    if (active && !prevGestureTriggerState[gi])
                    {
                        currentGestureState.lastTriggerMs[gi] = nowMs;
                        const float trigVel = (specs[gi].jsonKey == "g_clap") ? currentGestureState.gClapVel : 0.88f;
                        VisionTriggerEvent ev { specs[gi].sourceNodeId, specs[gi].pinId, specs[gi].subVoice, trigVel };
                        pendingVisionEvents.push_back(ev);
                        newlyTriggeredVision.push_back(ev);
                    }
                    prevGestureTriggerState[gi] = active;
                }
            }
        }
    }

    if (onPinchTrigger)
    {
        for (const auto& ev : newlyTriggeredPinches)
            onPinchTrigger(ev.fingerIndex, ev.velocity, ev.isSecondary);
    }

    if (onVisionTrigger)
    {
        for (const auto& ev : newlyTriggeredVision)
            onVisionTrigger(ev.sourceNodeId, ev.triggerPinId, ev.subVoice, ev.velocity);
    }
}

} // namespace mimo
