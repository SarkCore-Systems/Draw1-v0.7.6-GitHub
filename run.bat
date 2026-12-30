@echo off
rem  Draw1 - one-click run. Uses your own build if there is one, otherwise the
rem  ready-made test build in the release folder, otherwise builds first.
setlocal EnableExtensions
cd /d "%~dp0"
set /p DRAW1_VERSION=<VERSION
set "BUILT=dist\Draw1-v%DRAW1_VERSION%-windows-x64\Draw1.exe"
set "READY=release\Draw1-v%DRAW1_VERSION%-windows-x64-portable\Draw1.exe"

if exist "%BUILT%" (
    start "" "%BUILT%" %*
    exit /b 0
)
if exist "%READY%" (
    start "" "%READY%" %*
    exit /b 0
)
echo No Draw1.exe yet - building it first ...
set DRAW1_NO_PAUSE=1
call "%~dp0build-windows.bat"
if errorlevel 1 (
    pause
    exit /b 1
)
start "" "%BUILT%" %*
exit /b 0
