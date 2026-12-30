; Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
; SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
; Draw1 v0.7.0 portable self-extracting launcher.
; ============================================================================
; Draw1 v0.7.0 portable single-file launcher (NSIS 3)
; This is a self-extracting launcher, not a statically linked one-file app.
; It runs as the current user, unpacks beside NSIS' temporary plugin files,
; waits for Draw1 to close, then lets NSIS remove that temporary bundle.
; User settings and artwork remain in their normal user-selected locations.
;
; Build:
;   makensis -DAPP_VERSION=0.7.0 -DSOURCE_DIR=<portable package folder>
;     -DOUT_FILE=<portable.exe> Draw1-Portable.nsi
; ============================================================================

Unicode true
!include "MUI2.nsh"
!include "x64.nsh"
!include "FileFunc.nsh"

!ifndef APP_VERSION
  !define APP_VERSION "0.0.0"
!endif
!ifndef SOURCE_DIR
  !error "Pass -DSOURCE_DIR=<folder that contains Draw1.exe>"
!endif
!ifndef OUT_FILE
  !define OUT_FILE "Draw1-v${APP_VERSION}-windows-x64-portable.exe"
!endif

Name "Draw1 ${APP_VERSION} Portable"
OutFile "${OUT_FILE}"
RequestExecutionLevel user
ShowInstDetails show
SetCompressor /SOLID lzma
BrandingText "SarkCore Systems - v0.7.0 Portable"

VIProductVersion "${APP_VERSION}.0"
VIAddVersionKey "ProductName" "Draw1 Portable"
VIAddVersionKey "CompanyName" "SarkCore Systems"
VIAddVersionKey "FileDescription" "Draw1 self-extracting v0.7.0 portable launcher"
VIAddVersionKey "FileVersion" "${APP_VERSION}"
VIAddVersionKey "ProductVersion" "${APP_VERSION}"
VIAddVersionKey "LegalCopyright" "Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox."

!define MUI_PAGE_HEADER_TEXT "Starting Draw1 Portable"
!define MUI_PAGE_HEADER_SUBTEXT "The app will open after its files are unpacked."
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_LANGUAGE "English"

Function .onInit
  ${IfNot} ${RunningX64}
    MessageBox MB_ICONSTOP "Draw1 needs 64-bit Windows."
    Abort
  ${EndIf}
FunctionEnd

Section "Launch Draw1"
  InitPluginsDir
  SetOutPath "$PLUGINSDIR\Draw1"
  DetailPrint "Unpacking the Draw1 v0.7.0 files..."
  File /r "${SOURCE_DIR}\*.*"

  ${GetParameters} $0
  DetailPrint "Starting Draw1. The temporary files will be removed when Draw1 closes."
  HideWindow
  ExecWait '"$PLUGINSDIR\Draw1\Draw1.exe" $0' $1
  SetErrorLevel $1
SectionEnd


