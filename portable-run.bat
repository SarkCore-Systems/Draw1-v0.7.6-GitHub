@echo off
setlocal EnableExtensions
cd /d "%~dp0"
if not exist "%~dp0Draw1.exe" (
    echo Draw1.exe was not found beside this launcher.
    exit /b 1
)
start "Draw1" "%~dp0Draw1.exe" %*
exit /b 0
