#pragma once

#include <juce_core/juce_core.h>

#if JUCE_WINDOWS
 #ifndef WIN32_LEAN_AND_MEAN
  #define WIN32_LEAN_AND_MEAN
 #endif
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
#endif

namespace mimo
{

/**
 * Helper RAII per Windows Multimedia Class Scheduler Service (MMCSS).
 * Carica dinamicamente avrt.dll senza aggiungere dipendenze statiche in CMake.
 * Riduce il jitter di scheduling sui thread "Capture" e "Pro Audio".
 */
class ScopedMmcssTask
{
public:
    explicit ScopedMmcssTask(const wchar_t* taskName) noexcept
    {
       #if JUCE_WINDOWS
        if (taskName == nullptr)
            return;
        using SetTaskFn = HANDLE (WINAPI*)(LPCWSTR, LPDWORD);
        using RevertTaskFn = BOOL (WINAPI*)(HANDLE);
        avrtModule = LoadLibraryW(L"avrt.dll");
        if (avrtModule == nullptr)
            return;
        auto setFn = reinterpret_cast<SetTaskFn>(GetProcAddress(avrtModule, "AvSetMmThreadCharacteristicsW"));
        revertFn = reinterpret_cast<void*>(GetProcAddress(avrtModule, "AvRevertMmThreadCharacteristics"));
        if (setFn != nullptr)
        {
            DWORD taskIdx = 0;
            taskHandle = setFn(taskName, &taskIdx);
        }
        juce::ignoreUnused(sizeof(RevertTaskFn));
       #else
        juce::ignoreUnused(taskName);
       #endif
    }

    ~ScopedMmcssTask() noexcept
    {
       #if JUCE_WINDOWS
        using RevertTaskFn = BOOL (WINAPI*)(HANDLE);
        if (taskHandle != nullptr && revertFn != nullptr)
            reinterpret_cast<RevertTaskFn>(revertFn)(taskHandle);
        if (avrtModule != nullptr)
            FreeLibrary(avrtModule);
       #endif
    }

    bool isActive() const noexcept
    {
       #if JUCE_WINDOWS
        return taskHandle != nullptr;
       #else
        return false;
       #endif
    }

private:
   #if JUCE_WINDOWS
    HMODULE avrtModule = nullptr;
    HANDLE taskHandle = nullptr;
    void* revertFn = nullptr;
   #endif

    JUCE_DECLARE_NON_COPYABLE(ScopedMmcssTask)
};

} // namespace mimo
