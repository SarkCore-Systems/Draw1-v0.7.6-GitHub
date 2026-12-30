@echo off
rem ============================================================================
rem  Draw1 - one-click Windows build (Visual Studio 2022 + Qt 6, 64-bit)
rem  Result: dist\Draw1-v<version>-windows-x64\Draw1.exe  (folder is portable)
rem  Default Qt kit: D:\QT\6.12.0\msvc2022_64
rem  Override with: set DRAW1_QT_DIR=C:\Qt\6.12.0\msvc2022_64
rem ============================================================================
setlocal EnableExtensions EnableDelayedExpansion
cd /d "%~dp0"
title Draw1 - Windows build
set /p DRAW1_VERSION=<VERSION
set "PF86=%ProgramFiles(x86)%"

rem ---- 1. find Qt ------------------------------------------------------------
rem Use the approved Qt 6.12.0 kit by default for reproducible local builds.
set "QT_DIR="
if defined DRAW1_QT_DIR (
    call :qt_missing "%DRAW1_QT_DIR%"
    if defined MISSING (
        echo [ERROR] DRAW1_QT_DIR points to "%DRAW1_QT_DIR%",
        echo         but that Qt has no!MISSING!.
        echo         Add "Qt Quick" to it in the Qt Maintenance Tool, or point to another Qt.
        goto :fail
    )
    set "QT_DIR=%DRAW1_QT_DIR%"
) else (
    set "QT_DIR=D:\QT\6.12.0\msvc2022_64"
    if not exist "!QT_DIR!\bin\qmake.exe" (
        echo [ERROR] Default Qt 6.12.0 kit was not found at "!QT_DIR!".
        echo         Set DRAW1_QT_DIR to another Qt 6.12+ MSVC 2022 kit.
        goto :fail
    )
    call :qt_missing "!QT_DIR!"
    if defined MISSING (
        echo [ERROR] Default Qt kit has no!MISSING!.
        echo         Install Qt Quick and Qt Quick Controls with Qt Maintenance Tool.
        goto :fail
    )
)
if not defined QT_DIR (
    echo.
    echo [ERROR] Set DRAW1_QT_DIR to a complete Qt 6.12+ MSVC 2022 64-bit kit.
    goto :fail
)
if not exist "%QT_DIR%\bin\windeployqt.exe" (
    echo [ERROR] "%QT_DIR%" does not look like a Qt desktop kit ^(no bin\windeployqt.exe^).
    goto :fail
)
echo [1/5] Qt:            %QT_DIR%
if defined QT_SKIPPED echo       ^(passed over, Qt Quick not installed:!QT_SKIPPED!^)

rem ---- 2. find Visual Studio ---------------------------------------------------
set "VSWHERE=%PF86%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" (
    echo [ERROR] Visual Studio 2022 was not found ^(vswhere.exe is missing^).
    goto :fail
)
set "VS_DIR="
set "VS_DIR_FILE=%TEMP%\Draw1-vswhere-%RANDOM%.txt"
"%VSWHERE%" -latest -version "[17.0,18.0)" -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath >"%VS_DIR_FILE%"
if exist "%VS_DIR_FILE%" (
    set /p VS_DIR=<"%VS_DIR_FILE%"
    del "%VS_DIR_FILE%" >nul 2>nul
)
if not defined VS_DIR (
    echo [ERROR] Visual Studio is installed without the "Desktop development with C++" workload.
    goto :fail
)
echo [2/5] Visual Studio: %VS_DIR%
call "%VS_DIR%\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 goto :fail

rem ---- 3. find CMake -------------------------------------------------------------
set "CMAKE_EXE=cmake"
where cmake >nul 2>nul
if errorlevel 1 (
    if exist "%ProgramFiles%\CMake\bin\cmake.exe" (
        set "CMAKE_EXE=%ProgramFiles%\CMake\bin\cmake.exe"
    ) else (
        echo [ERROR] CMake was not found. Install it from https://cmake.org/download/
        goto :fail
    )
)
echo [3/5] CMake:         %CMAKE_EXE%

rem ---- 4. configure + build ---------------------------------------------------------
echo [4/5] Building Draw1 %DRAW1_VERSION% ^(Release^) ...
rem A build folder made with another Qt remembers that Qt's paths: start it afresh.
set "QT_STAMP=build\windows\draw1-qt-dir.txt"
set "OLD_QT="
if exist "%QT_STAMP%" set /p OLD_QT=<"%QT_STAMP%"
if exist "build\windows\CMakeCache.txt" if /i not "!OLD_QT!"=="%QT_DIR%" (
    echo       Qt is not the one this build folder was made with - starting it afresh.
    del /q "build\windows\CMakeCache.txt"
    if exist "build\windows\CMakeFiles" rmdir /s /q "build\windows\CMakeFiles"
)
"%CMAKE_EXE%" -S . -B "build\windows" -G "Visual Studio 17 2022" -A x64 "-DCMAKE_PREFIX_PATH=%QT_DIR%" -DDRAW1_DEMO=OFF -DDRAW1_BUILD_TESTS=OFF
if errorlevel 1 goto :fail
>"%QT_STAMP%" echo %QT_DIR%
"%CMAKE_EXE%" --build "build\windows" --config Release --parallel
if errorlevel 1 goto :fail

rem ---- 5. gather a portable folder ---------------------------------------------------
set "OUT=dist\Draw1-v%DRAW1_VERSION%-windows-x64"
if not exist "%OUT%" mkdir "%OUT%"
copy /y "build\windows\Release\Draw1.exe" "%OUT%\Draw1.exe" >nul
if errorlevel 1 goto :fail
echo [5/5] Collecting the Qt files Draw1 needs ...
"%QT_DIR%\bin\windeployqt.exe" --release --compiler-runtime --no-translations --qmldir "qml" "%OUT%\Draw1.exe" >"build\windows\windeployqt.log" 2>&1
if errorlevel 1 (
    type "build\windows\windeployqt.log"
    goto :fail
)
rem The installer can install the bundled runtime before replacing app files.
set "VC_REDIST="
if defined VCToolsRedistDir for /r "%VCToolsRedistDir%" %%I in (vc_redist.x64.exe) do if not defined VC_REDIST set "VC_REDIST=%%I"
if not defined VC_REDIST (
    echo [ERROR] The Visual C++ x64 redistributable was not found in the Visual Studio toolchain.
    goto :fail
)
copy /y "%VC_REDIST%" "%OUT%\vc_redist.x64.exe" >nul
if errorlevel 1 goto :fail
copy /y "LICENSE" "%OUT%\" >nul
copy /y "THIRD-PARTY-NOTICES.md" "%OUT%\" >nul
copy /y "portable-run.bat" "%OUT%\run.bat" >nul
copy /y "docs\INSTRUCTIONS.md" "%OUT%\USER-GUIDE.md" >nul
if errorlevel 1 goto :fail
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "scripts\New-ReleaseManifest.ps1" -PackageDirectory "%CD%\%OUT%" -Version "%DRAW1_VERSION%"
if errorlevel 1 goto :fail

echo.
echo ============================================================
echo  BUILD OK
echo  Run:       %OUT%\Draw1.exe      ^(or double-click run.bat^)
echo  Solution:  build\windows\Draw1.sln   ^(open in Visual Studio^)
echo ============================================================
if not defined DRAW1_NO_PAUSE pause
exit /b 0

:find_qt
rem  %1 = a folder holding Qt versions (6.11.2, 6.12.0, ...). Keeps the newest complete one.
if not exist "%~1" exit /b 0
for /f "delims=" %%V in ('dir /b /ad "%~1\6.*" 2^>nul') do call :consider_qt "%~1\%%V\msvc2022_64" "%%V"
exit /b 0

:consider_qt
rem  %1 = kit folder, %2 = version name. Versions are compared as numbers, so 6.12 beats 6.9.
if not exist "%~1\bin\qmake.exe" exit /b 0
call :qt_missing "%~1"
if defined MISSING (
    set "QT_SKIPPED=!QT_SKIPPED! %~2"
    exit /b 0
)
set "VMAJ=0"
set "VMIN=0"
set "VPAT=0"
for /f "tokens=1-3 delims=." %%a in ("%~2") do (
    set "VMAJ=%%a"
    set "VMIN=%%b"
    set "VPAT=%%c"
)
set "VKEY="
set /a "VKEY=VMAJ*10000+VMIN*100+VPAT" 2>nul
if not defined VKEY exit /b 0
if !VKEY! GTR !QT_BEST! (
    set "QT_BEST=!VKEY!"
    set "QT_DIR=%~1"
)
exit /b 0

:qt_missing
rem  %1 = kit folder. Sets MISSING to the Draw1 parts that kit lacks (empty = complete).
set "MISSING="
for %%M in (Qml Quick QuickControls2) do (
    if not exist "%~1\lib\cmake\Qt6%%M\Qt6%%MConfig.cmake" set "MISSING=!MISSING! Qt%%M"
)
exit /b 0

:fail
echo.
echo ============================================================
echo  BUILD FAILED - see the messages above and docs\BUILD.md
echo ============================================================
if not defined DRAW1_NO_PAUSE pause
exit /b 1
