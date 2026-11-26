@echo off
setlocal
set "BUILD_EXE=%~dp0mimo_hub_juce\build\MiMOHub_artefacts\Release\MiMO Hub.exe"
set "ROOT_EXE=%~dp0MiMO Hub.exe"
set "LOCAL_DIR=%LOCALAPPDATA%\MiMOHub"
set "DEST_EXE=%LOCAL_DIR%\MiMO Hub.exe"

if not exist "%LOCAL_DIR%" mkdir "%LOCAL_DIR%"

:: Termina istanze precedenti per sbloccare la sovrascrittura del file e liberare la porta 8088
taskkill /F /IM "MiMO Hub.exe" >nul 2>&1
powershell -NoProfile -Command "Get-CimInstance Win32_Process -Filter \"Name = 'python.exe'\" | Where-Object { $_.CommandLine -like '*mediapipe_worker*' } | ForEach-Object { Stop-Process -Id $_.ProcessId -Force -ErrorAction SilentlyContinue }" >nul 2>&1
ping 127.0.0.1 -n 2 >nul

:: Se esiste la build fresca compilata da CMake, aggiorna sia la root che LocalAppData
if exist "%BUILD_EXE%" (
    copy /y "%BUILD_EXE%" "%ROOT_EXE%" >nul 2>&1
    copy /y "%BUILD_EXE%" "%DEST_EXE%" >nul 2>&1
)

if exist "%ROOT_EXE%" (
    start "" /D "%~dp0" "%ROOT_EXE%"
) else if exist "%DEST_EXE%" (
    start "" /D "%~dp0" "%DEST_EXE%"
) else if exist "%BUILD_EXE%" (
    start "" /D "%~dp0" "%BUILD_EXE%"
) else (
    echo [ERRORE] Eseguibile MiMO Hub non trovato.
    pause
)
