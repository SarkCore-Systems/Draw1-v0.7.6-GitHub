@echo off
setlocal EnableExtensions
cd /d "%~dp0"

set "DRAW1_VERSION="
set /p DRAW1_VERSION=<VERSION
for /f "delims=abcdefghijklmnopqrstuvwxyz" %%V in ("%DRAW1_VERSION%") do set "DRAW1_NUMERIC_VERSION=%%V"
set "SOURCE_DIR=%CD%\dist\Draw1-v%DRAW1_VERSION%-windows-x64"
set "OUT_FILE=%CD%\dist\Draw1-v%DRAW1_VERSION%-windows-x64-setup.exe"

if not exist "%SOURCE_DIR%\Draw1.exe" (
    echo [ERROR] Portable package not found: "%SOURCE_DIR%"
    echo         Run build-windows.bat first.
    exit /b 1
)

set "MAKENSIS="
where makensis.exe >nul 2>nul
if not errorlevel 1 for /f "delims=" %%I in ('where makensis.exe') do if not defined MAKENSIS set "MAKENSIS=%%I"
if not defined MAKENSIS if exist "%ProgramFiles(x86)%\NSIS\makensis.exe" set "MAKENSIS=%ProgramFiles(x86)%\NSIS\makensis.exe"
if not defined MAKENSIS if exist "%ProgramFiles%\NSIS\makensis.exe" set "MAKENSIS=%ProgramFiles%\NSIS\makensis.exe"
if not defined MAKENSIS (
    echo [ERROR] NSIS 3 makensis.exe was not found.
    exit /b 1
)

echo Building unsigned Draw1 %DRAW1_VERSION% installer.
echo Source: "%SOURCE_DIR%"
echo Output: "%OUT_FILE%"
pushd installer
"%MAKENSIS%" /V3 /DAPP_VERSION=%DRAW1_VERSION% /DAPP_NUMERIC_VERSION=%DRAW1_NUMERIC_VERSION% /DSOURCE_DIR="%SOURCE_DIR%" /DOUT_FILE="%OUT_FILE%" Draw1.nsi
set "RESULT=%ERRORLEVEL%"
popd
if not "%RESULT%"=="0" exit /b %RESULT%
if not exist "%OUT_FILE%" (
    echo [ERROR] NSIS returned success but the installer output is missing.
    exit /b 1
)
echo Installer created: "%OUT_FILE%"
echo The installer is unsigned. Do not distribute it as a customer release.
exit /b 0
