@echo off
setlocal enabledelayedexpansion

echo ====================================================================
echo   MiMO Hub - C++ JUCE Standalone Build Script (Fast Parallel)
echo ====================================================================

set "BUILD_CONFIG=Release"
set "FORCE_RECONFIGURE=0"
set "NO_PAUSE=0"

for %%A in (%*) do (
    if /I "%%~A"=="Debug" set "BUILD_CONFIG=Debug"
    if /I "%%~A"=="RelWithDebInfo" set "BUILD_CONFIG=RelWithDebInfo"
    if /I "%%~A"=="Release" set "BUILD_CONFIG=Release"
    if /I "%%~A"=="--reconfigure" set "FORCE_RECONFIGURE=1"
    if /I "%%~A"=="--no-pause" set "NO_PAUSE=1"
)

set "VS_ROOT=C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools"
set "CMAKE_BIN=%VS_ROOT%\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
set "NINJA_DIR=%VS_ROOT%\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja"
set "VCVARS_BAT=%VS_ROOT%\VC\Auxiliary\Build\vcvars64.bat"

if not exist "!CMAKE_BIN!" (
    where cmake >nul 2>nul
    if %errorlevel% equ 0 (
        set "CMAKE_BIN=cmake"
    ) else (
        echo [ERRORE] CMake non trovato in: !CMAKE_BIN!
        echo Assicurati che CMake sia installato o aggiunto al PATH.
        if "!NO_PAUSE!"=="0" pause
        exit /b 1
    )
)

:: Nota: su Google Drive (H:\) Ninja puo andare in loop sui timestamp dei manifest (.ninja);
:: usiamo Visual Studio 18 2026 + --parallel %JOBS% + /MP + PCH per massima stabilita e velocita.
set "USE_NINJA=0"

set "JOBS=%NUMBER_OF_PROCESSORS%"
if "!JOBS!"=="" set "JOBS=8"

echo [1/3] Strumenti pronti. Config: !BUILD_CONFIG! ^| Core: !JOBS! ^| Ninja: !USE_NINJA!

cd /d "%~dp0"
if not exist "build" mkdir "build"
cd build

if "!USE_NINJA!"=="1" (
    set "GEN_NAME=Ninja Multi-Config"
    set "GEN_ARGS=-G "Ninja Multi-Config""
) else (
    set "GEN_NAME=Visual Studio 18 2026"
    set "GEN_ARGS=-G "Visual Studio 18 2026" -A x64"
)

:: Se cambia il generatore (es. da Visual Studio a Ninja), pulisce solo cache/CMakeFiles mantenendo _deps (JUCE)
if exist "CMakeCache.txt" (
    findstr /C:"CMAKE_GENERATOR:INTERNAL=!GEN_NAME!" "CMakeCache.txt" >nul 2>nul
    if errorlevel 1 (
        echo [INFO] Cambio generatore CMake rilevato -> !GEN_NAME!. Pulizia cache mantenendo _deps...
        del /f /q "CMakeCache.txt" >nul 2>&1
        if exist "CMakeFiles" rmdir /s /q "CMakeFiles" >nul 2>&1
        for /d %%D in ("_deps\*-subbuild") do rmdir /s /q "%%~D" >nul 2>&1
        if exist "_deps\juce-build\tools" rmdir /s /q "_deps\juce-build\tools" >nul 2>&1
    )
)

set "NEED_CONFIG=0"
if "!FORCE_RECONFIGURE!"=="1" set "NEED_CONFIG=1"
if not exist "CMakeCache.txt" set "NEED_CONFIG=1"
if "!USE_NINJA!"=="1" if not exist "build-!BUILD_CONFIG!.ninja" set "NEED_CONFIG=1"

if "!NEED_CONFIG!"=="1" (
    echo [2/3] Configurazione CMake ^(!GEN_NAME!^)...
    "!CMAKE_BIN!" .. !GEN_ARGS! -DFETCHCONTENT_UPDATES_DISCONNECTED=ON
    if !errorlevel! neq 0 (
        echo [ERRORE] Configurazione CMake fallita.
        if "!NO_PAUSE!"=="0" pause
        exit /b !errorlevel!
    )
) else (
    echo [2/3] Configurazione CMake gia presente ^(salto riconfigurazione^).
)

echo [3/3] Compilazione MiMO Hub ^(!BUILD_CONFIG!, --parallel !JOBS!^)...
"!CMAKE_BIN!" --build . --config !BUILD_CONFIG! --target MiMOHub --parallel !JOBS!
if !errorlevel! neq 0 (
    echo [ERRORE] Compilazione fallita.
    if "!NO_PAUSE!"=="0" pause
    exit /b !errorlevel!
)

echo ====================================================================
echo   BUILD COMPLETATA CON SUCCESSO!
echo   Eseguibile: mimo_hub_juce\build\MiMOHub_artefacts\!BUILD_CONFIG!\MiMO Hub.exe
echo ====================================================================

set "SRC_EXE=%~dp0build\MiMOHub_artefacts\!BUILD_CONFIG!\MiMO Hub.exe"
set "ROOT_EXE=%~dp0..\MiMO Hub.exe"
set "DST_DIR=%LOCALAPPDATA%\MiMOHub"
set "DST_EXE=!DST_DIR!\MiMO Hub.exe"
if not exist "!DST_DIR!" mkdir "!DST_DIR!"
if not exist "!SRC_EXE!" (
    echo [ERRORE] Eseguibile compilato non trovato: "!SRC_EXE!"
    if "!NO_PAUSE!"=="0" pause
    exit /b 1
)
copy /y "!SRC_EXE!" "!DST_EXE!"
if errorlevel 1 (
    echo [ERRORE] Impossibile copiare "!SRC_EXE!" in "!DST_EXE!" - chiudi eventuali istanze aperte di MiMO Hub.exe e riprova.
    if "!NO_PAUSE!"=="0" pause
    exit /b 1
)
copy /y "!SRC_EXE!" "!ROOT_EXE!"
if errorlevel 1 (
    echo [ERRORE] Impossibile copiare "!SRC_EXE!" in "!ROOT_EXE!" - chiudi eventuali istanze aperte di MiMO Hub.exe e riprova.
    if "!NO_PAUSE!"=="0" pause
    exit /b 1
)
if exist "%~dp0Resources\mediapipe" (
    if not exist "!DST_DIR!\Resources\mediapipe" mkdir "!DST_DIR!\Resources\mediapipe"
    xcopy /y /i /q "%~dp0Resources\mediapipe\*.*" "!DST_DIR!\Resources\mediapipe\"
    if errorlevel 1 (
        echo [ERRORE] Copia Resources\mediapipe fallita in "!DST_DIR!\Resources\mediapipe".
        if "!NO_PAUSE!"=="0" pause
        exit /b 1
    )
)
if exist "%~dp0Resources\themes" (
    if not exist "!DST_DIR!\Resources\themes" mkdir "!DST_DIR!\Resources\themes"
    xcopy /y /i /q "%~dp0Resources\themes\*.*" "!DST_DIR!\Resources\themes\"
    if errorlevel 1 (
        echo [ERRORE] Copia Resources\themes fallita in "!DST_DIR!\Resources\themes".
        if "!NO_PAUSE!"=="0" pause
        exit /b 1
    )
)
if exist "%~dp0Resources\modules" (
    if not exist "!DST_DIR!\Resources\modules" mkdir "!DST_DIR!\Resources\modules"
    xcopy /e /y /i /q "%~dp0Resources\modules\*.*" "!DST_DIR!\Resources\modules\"
    if errorlevel 1 (
        echo [ERRORE] Copia Resources\modules fallita in "!DST_DIR!\Resources\modules".
        if "!NO_PAUSE!"=="0" pause
        exit /b 1
    )
)
if exist "%~dp0Resources\Mascot" (
    if not exist "!DST_DIR!\Resources\Mascot" mkdir "!DST_DIR!\Resources\Mascot"
    xcopy /e /y /i /q "%~dp0Resources\Mascot\*.*" "!DST_DIR!\Resources\Mascot\"
    if errorlevel 1 (
        echo [ERRORE] Copia Resources\Mascot fallita in "!DST_DIR!\Resources\Mascot".
        if "!NO_PAUSE!"=="0" pause
        exit /b 1
    )
)
set "ORT_CAPI=!DST_DIR!\eye_env\Lib\site-packages\onnxruntime\capi"
if exist "!ORT_CAPI!\onnxruntime.dll" (
    if not exist "!DST_DIR!\onnxruntime.dll" copy /y "!ORT_CAPI!\onnxruntime.dll" "!DST_DIR!\onnxruntime.dll" >nul
    if not exist "%~dp0..\onnxruntime.dll" copy /y "!ORT_CAPI!\onnxruntime.dll" "%~dp0..\onnxruntime.dll" >nul
)
if exist "!ORT_CAPI!\DirectML.dll" (
    if not exist "!DST_DIR!\DirectML.dll" copy /y "!ORT_CAPI!\DirectML.dll" "!DST_DIR!\DirectML.dll" >nul
    if not exist "%~dp0..\DirectML.dll" copy /y "!ORT_CAPI!\DirectML.dll" "%~dp0..\DirectML.dll" >nul
)
echo [OK] Copie aggiornate in "!ROOT_EXE!", "!DST_EXE!", Resources\mediapipe e Resources\Mascot
echo.

if "!NO_PAUSE!"=="0" pause
