@echo off
rem Draw1 - configure, build and run the automated tests in an isolated build folder.
setlocal EnableExtensions EnableDelayedExpansion
cd /d "%~dp0"
set "QT_DIR=%DRAW1_QT_DIR%"
if not defined QT_DIR set "QT_DIR=D:\QT\6.12.0\msvc2022_64"
if not exist "%QT_DIR%\lib\cmake\Qt6\Qt6Config.cmake" (
    echo [ERROR] Qt 6.12+ MSVC 2022 was not found at "%QT_DIR%".
    echo         Set DRAW1_QT_DIR to a complete Qt 6.12+ MSVC 2022 kit.
    goto :fail
)

set "PF86=%ProgramFiles(x86)%"
set "VSWHERE=%PF86%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" (
    echo [ERROR] Visual Studio 2022 was not found ^(vswhere.exe is missing^).
    goto :fail
)
set "VS_DIR="
set "VS_DIR_FILE=%TEMP%\Draw1-test-vswhere-%RANDOM%.txt"
"%VSWHERE%" -latest -version "[17.0,18.0)" -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath >"%VS_DIR_FILE%"
if exist "%VS_DIR_FILE%" (
    set /p VS_DIR=<"%VS_DIR_FILE%"
    del "%VS_DIR_FILE%" >nul 2>nul
)
if not defined VS_DIR (
    echo [ERROR] Visual Studio 2022 with the C++ workload was not found.
    goto :fail
)
call "%VS_DIR%\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 goto :fail

set "CMAKE_EXE=cmake"
where cmake >nul 2>nul
if errorlevel 1 if exist "%ProgramFiles%\CMake\bin\cmake.exe" set "CMAKE_EXE=%ProgramFiles%\CMake\bin\cmake.exe"
set "CTEST_EXE=ctest"
where ctest >nul 2>nul
if errorlevel 1 if exist "%ProgramFiles%\CMake\bin\ctest.exe" set "CTEST_EXE=%ProgramFiles%\CMake\bin\ctest.exe"

echo [1/3] Configure Qt 6.12 test build: %QT_DIR%
"%CMAKE_EXE%" -S . -B build\windows-tests -G "Visual Studio 17 2022" -A x64 "-DCMAKE_PREFIX_PATH=%QT_DIR%" -DDRAW1_DEMO=OFF -DDRAW1_BUILD_TESTS=ON
if errorlevel 1 goto :fail
echo [2/3] Build test targets ...
"%CMAKE_EXE%" --build build\windows-tests --config Release --parallel
if errorlevel 1 goto :fail

set "PATH=%QT_DIR%\bin;%PATH%"
if defined VCToolsRedistDir if exist "%VCToolsRedistDir%x64\Microsoft.VC143.CRT" set "PATH=%VCToolsRedistDir%x64\Microsoft.VC143.CRT;%PATH%"
set "QT_QPA_PLATFORM=offscreen"
set "QT_QUICK_BACKEND=software"
set "QT_QPA_FONTDIR=%WINDIR%\Fonts"
echo [3/3] Run CTest suites ...
"%CTEST_EXE%" --test-dir build\windows-tests -C Release --output-on-failure
if errorlevel 1 goto :fail
echo.
echo ALL TESTS PASSED
if not defined DRAW1_NO_PAUSE pause
exit /b 0

:fail
echo.
echo TEST BUILD OR TESTS FAILED - review the output above.
if not defined DRAW1_NO_PAUSE pause
exit /b 1
