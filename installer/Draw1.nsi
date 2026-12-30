; ============================================================================
;  Draw1 - Windows installer (NSIS 3, https://nsis.sourceforge.io)
;  Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
;  SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
;
;  Build it with build-installer.bat (Windows) or scripts/build-installer.sh (Linux):
;    makensis -DAPP_VERSION=0.6.0 -DSOURCE_DIR=<folder with Draw1.exe> -DOUT_FILE=<setup.exe> Draw1.nsi
;
;  What the installer does
;    - copies everything in SOURCE_DIR to  Program Files\SarkCore Systems\Draw1
;    - Start menu shortcut, optional desktop shortcut
;    - optional: double-clicking a .draw1 picture opens it in Draw1
;    - entry in "Apps & features" with a working uninstaller
;    - silent install:  setup.exe /S          silent uninstall:  uninstall.exe /S
;  It never touches the user's pictures or settings, also not when uninstalling.
; ============================================================================

Unicode true
!ifdef X64_STUB
  Target amd64-unicode          ; 64-bit installer program (needs an NSIS build that has it)
!endif

!include "MUI2.nsh"
!include "x64.nsh"
!include "LogicLib.nsh"
!include "FileFunc.nsh"
!include "WordFunc.nsh"

!ifndef APP_VERSION
  !define APP_VERSION "0.0.0"
!endif
!ifndef APP_NUMERIC_VERSION
  !define APP_NUMERIC_VERSION "${APP_VERSION}"
!endif
!ifndef SOURCE_DIR
  !error "Pass -DSOURCE_DIR=<folder that contains Draw1.exe>"
!endif
!ifndef OUT_FILE
  !define OUT_FILE "Draw1-v${APP_VERSION}-windows-x64-setup.exe"
!endif

!define APP_NAME      "Draw1"
!define COMPANY       "SarkCore Systems"
!define APP_EXE       "Draw1.exe"
!define UNINST_EXE    "uninstall.exe"
!define UNINST_KEY    "Software\Microsoft\Windows\CurrentVersion\Uninstall\Draw1"
!define APP_KEY       "Software\SarkCore Systems\Draw1"
!define FILE_CLASS    "Draw1.Picture"

Name "${APP_NAME} ${APP_VERSION}"
OutFile "${OUT_FILE}"
InstallDir "$PROGRAMFILES64\${COMPANY}\${APP_NAME}"
RequestExecutionLevel admin
SetCompressor /SOLID lzma
ShowInstDetails nevershow
ShowUnInstDetails nevershow
BrandingText "${COMPANY}"

VIProductVersion "${APP_NUMERIC_VERSION}.0"
VIAddVersionKey "ProductName" "${APP_NAME}"
VIAddVersionKey "CompanyName" "${COMPANY}"
VIAddVersionKey "FileDescription" "${APP_NAME} installer"
VIAddVersionKey "FileVersion" "${APP_VERSION}"
VIAddVersionKey "ProductVersion" "${APP_VERSION}"
VIAddVersionKey "LegalCopyright" "Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox."

!define MUI_ICON   "..\assets\draw1.ico"
!define MUI_UNICON "..\assets\draw1.ico"
!define MUI_WELCOMEFINISHPAGE_BITMAP "welcome.bmp"   ; SarkCore Systems logo, made by scripts\make-logo-assets.py
!define MUI_ABORTWARNING
!define MUI_WELCOMEPAGE_TEXT "This will install ${APP_NAME} ${APP_VERSION}, a sketching and painting app, on your computer.$\r$\n$\r$\nYour pictures and settings are never changed by installing, updating or removing ${APP_NAME}.$\r$\n$\r$\nClose ${APP_NAME} if it is running, then click Next."
!define MUI_COMPONENTSPAGE_SMALLDESC
!define MUI_FINISHPAGE_RUN "$INSTDIR\${APP_EXE}"
!define MUI_FINISHPAGE_RUN_TEXT "Start ${APP_NAME} now"

!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_LICENSE "..\LICENSE"
!insertmacro MUI_PAGE_COMPONENTS
!define MUI_PAGE_CUSTOMFUNCTION_LEAVE DirectoryLeave
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH

!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES

!insertmacro MUI_LANGUAGE "English"

; ---------------------------------------------------------------------------

Function .onInit
  ${IfNot} ${RunningX64}
    MessageBox MB_ICONSTOP "${APP_NAME} needs 64-bit Windows."
    Abort
  ${EndIf}
  SetRegView 64
  ; updating: offer the folder the previous version was installed in
  ReadRegStr $0 HKLM "${APP_KEY}" "InstallDir"
  ${If} $0 != ""
    StrCpy $INSTDIR $0
  ${EndIf}
FunctionEnd

; Draw1 always gets a folder of its own, so that removing it later can never
; delete anything else (think of someone choosing C:\ or Documents here).
Function OwnFolder
  ${GetFileName} "$INSTDIR" $0
  ${If} $0 != "${APP_NAME}"
    StrCpy $INSTDIR "$INSTDIR\${APP_NAME}"
  ${EndIf}
FunctionEnd

Function DirectoryLeave
  Call OwnFolder
FunctionEnd

Function CheckNotRunning
  ${If} ${FileExists} "$INSTDIR\${APP_EXE}"
    ClearErrors
    FileOpen $0 "$INSTDIR\${APP_EXE}" a
    ${If} ${Errors}
      MessageBox MB_ICONEXCLAMATION "${APP_NAME} is still running.$\r$\n$\r$\nClose it, then run this installer again." /SD IDOK
      Abort
    ${EndIf}
    FileClose $0
  ${EndIf}
FunctionEnd

Section "${APP_NAME} (required)" SecCore
  SectionIn RO
  SetRegView 64
  SetShellVarContext all
  Call OwnFolder
  Call CheckNotRunning

  ; Install the matching MSVC runtime before the app files are staged. The
  ; portable folder still carries this redistributable for standalone use.
  InitPluginsDir
  SetOutPath "$PLUGINSDIR"
  File /oname=vc_redist.x64.exe "${SOURCE_DIR}\vc_redist.x64.exe"
  DetailPrint "Checking the Microsoft Visual C++ runtime..."
  ExecWait '"$PLUGINSDIR\vc_redist.x64.exe" /install /quiet /norestart' $0
  ${If} $0 != 0
  ${AndIf} $0 != 1638
  ${AndIf} $0 != 3010
    Delete "$PLUGINSDIR\vc_redist.x64.exe"
    MessageBox MB_ICONSTOP "The Microsoft Visual C++ runtime could not be installed (code $0). No Draw1 program files were replaced."
    Abort
  ${EndIf}
  ${If} $0 == 3010
    SetRebootFlag true
  ${EndIf}
  Delete "$PLUGINSDIR\vc_redist.x64.exe"

  ; an older Draw1 in this folder is replaced completely (it is Draw1's own folder)
  ${If} ${FileExists} "$INSTDIR\${UNINST_EXE}"
    RMDir /r "$INSTDIR"
  ${EndIf}

  SetOutPath "$INSTDIR"
  File /r "${SOURCE_DIR}\*.*"
  File /oname=LICENSE.txt "..\LICENSE"
  File "..\THIRD-PARTY-NOTICES.md"
  WriteUninstaller "$INSTDIR\${UNINST_EXE}"

  CreateShortcut "$SMPROGRAMS\${APP_NAME}.lnk" "$INSTDIR\${APP_EXE}" "" "$INSTDIR\${APP_EXE}" 0

  ; Record the association only after the user has reached installation and
  ; only for a first install. Upgrades must retain the original backup.
  ReadRegStr $0 HKLM "${APP_KEY}" "InstallDir"
  ${If} $0 == ""
    ReadRegStr $1 HKLM "Software\Classes\.draw1" ""
    WriteRegStr HKLM "${APP_KEY}" "PreviousDraw1ProgId" "$1"
    WriteRegDWORD HKLM "${APP_KEY}" "AssociationBackupValid" 1
  ${EndIf}
  WriteRegStr HKLM "${APP_KEY}" "InstallDir" "$INSTDIR"
  WriteRegStr HKLM "${APP_KEY}" "Version" "${APP_VERSION}"

  WriteRegStr HKLM "${UNINST_KEY}" "DisplayName" "${APP_NAME}"
  WriteRegStr HKLM "${UNINST_KEY}" "DisplayVersion" "${APP_VERSION}"
  WriteRegStr HKLM "${UNINST_KEY}" "Publisher" "${COMPANY}"
  WriteRegStr HKLM "${UNINST_KEY}" "DisplayIcon" "$INSTDIR\${APP_EXE},0"
  WriteRegStr HKLM "${UNINST_KEY}" "InstallLocation" "$INSTDIR"
  WriteRegStr HKLM "${UNINST_KEY}" "UninstallString" '"$INSTDIR\${UNINST_EXE}"'
  WriteRegStr HKLM "${UNINST_KEY}" "QuietUninstallString" '"$INSTDIR\${UNINST_EXE}" /S'
  WriteRegDWORD HKLM "${UNINST_KEY}" "NoModify" 1
  WriteRegDWORD HKLM "${UNINST_KEY}" "NoRepair" 1
  ${GetSize} "$INSTDIR" "/S=0K" $0 $1 $2
  IntFmt $0 "0x%08X" $0
  WriteRegDWORD HKLM "${UNINST_KEY}" "EstimatedSize" "$0"
SectionEnd

Section "Desktop shortcut" SecDesktop
  SetShellVarContext all
  CreateShortcut "$DESKTOP\${APP_NAME}.lnk" "$INSTDIR\${APP_EXE}" "" "$INSTDIR\${APP_EXE}" 0
SectionEnd

Section "Open .draw1 pictures with ${APP_NAME}" SecAssoc
  SetRegView 64
  WriteRegStr HKLM "Software\Classes\.draw1" "" "${FILE_CLASS}"
  ; If the prior association already used Draw1.Picture, preserve its class
  ; registration. This keeps upgrades and uninstall from deleting old state.
  ReadRegStr $0 HKLM "${APP_KEY}" "PreviousDraw1ProgId"
  ${If} $0 != "${FILE_CLASS}"
    WriteRegStr HKLM "Software\Classes\${FILE_CLASS}" "" "Draw1 picture"
    WriteRegStr HKLM "Software\Classes\${FILE_CLASS}\DefaultIcon" "" "$INSTDIR\${APP_EXE},0"
    WriteRegStr HKLM "Software\Classes\${FILE_CLASS}\shell\open\command" "" '"$INSTDIR\${APP_EXE}" "%1"'
  ${EndIf}
  WriteRegStr HKLM "${APP_KEY}" "FileAssociation" "1"
  System::Call 'shell32::SHChangeNotify(i 0x08000000, i 0, p 0, p 0)'
SectionEnd

!insertmacro MUI_FUNCTION_DESCRIPTION_BEGIN
  !insertmacro MUI_DESCRIPTION_TEXT ${SecCore} "The ${APP_NAME} program and a Start menu shortcut."
  !insertmacro MUI_DESCRIPTION_TEXT ${SecDesktop} "Put a ${APP_NAME} icon on the desktop."
  !insertmacro MUI_DESCRIPTION_TEXT ${SecAssoc} "Double-clicking a .draw1 picture opens it in ${APP_NAME}."
!insertmacro MUI_FUNCTION_DESCRIPTION_END

; ---------------------------------------------------------------------------

Function un.onInit
  SetRegView 64
FunctionEnd

Section "Uninstall"
  SetRegView 64
  SetShellVarContext all

  ${If} ${FileExists} "$INSTDIR\${APP_EXE}"
    ClearErrors
    FileOpen $0 "$INSTDIR\${APP_EXE}" a
    ${If} ${Errors}
      MessageBox MB_ICONEXCLAMATION "${APP_NAME} is still running.$\r$\n$\r$\nClose it, then remove it again." /SD IDOK
      Abort
    ${EndIf}
    FileClose $0
  ${EndIf}

  Delete "$SMPROGRAMS\${APP_NAME}.lnk"
  Delete "$DESKTOP\${APP_NAME}.lnk"

  ; Restore the association that existed before Draw1 was first installed.
  ReadRegStr $0 HKLM "Software\Classes\.draw1" ""
  ${If} $0 == "${FILE_CLASS}"
    ReadRegDWORD $1 HKLM "${APP_KEY}" "AssociationBackupValid"
    ${If} $1 == 1
      ReadRegStr $2 HKLM "${APP_KEY}" "PreviousDraw1ProgId"
      ${If} $2 == ""
        DeleteRegValue HKLM "Software\Classes\.draw1" ""
        DeleteRegKey /ifempty HKLM "Software\Classes\.draw1"
      ${Else}
        WriteRegStr HKLM "Software\Classes\.draw1" "" "$2"
      ${EndIf}
      ${If} $2 != "${FILE_CLASS}"
        DeleteRegKey HKLM "Software\Classes\${FILE_CLASS}"
      ${EndIf}
    ${Else}
      ; Older Draw1 versions did not save the previous ProgID. Remove only
      ; their association when it still points to this exact install folder.
      ReadRegStr $2 HKLM "${APP_KEY}" "FileAssociation"
      ReadRegStr $3 HKLM "Software\Classes\${FILE_CLASS}\shell\open\command" ""
      StrCpy $4 '"$INSTDIR\${APP_EXE}" "%1"'
      ${If} $2 == "1"
      ${AndIf} $3 == $4
        DeleteRegValue HKLM "Software\Classes\.draw1" ""
        DeleteRegKey /ifempty HKLM "Software\Classes\.draw1"
        DeleteRegValue HKLM "Software\Classes\${FILE_CLASS}\shell\open\command" ""
        DeleteRegKey /ifempty HKLM "Software\Classes\${FILE_CLASS}\shell\open\command"
        DeleteRegKey /ifempty HKLM "Software\Classes\${FILE_CLASS}\shell\open"
        DeleteRegKey /ifempty HKLM "Software\Classes\${FILE_CLASS}\shell"
        DeleteRegValue HKLM "Software\Classes\${FILE_CLASS}\DefaultIcon" ""
        DeleteRegKey /ifempty HKLM "Software\Classes\${FILE_CLASS}\DefaultIcon"
        DeleteRegValue HKLM "Software\Classes\${FILE_CLASS}" ""
        DeleteRegKey /ifempty HKLM "Software\Classes\${FILE_CLASS}"
      ${EndIf}
    ${EndIf}
  ${EndIf}
  DeleteRegKey HKLM "${UNINST_KEY}"
  DeleteRegKey HKLM "${APP_KEY}"
  DeleteRegKey /ifempty HKLM "Software\SarkCore Systems"
  System::Call 'shell32::SHChangeNotify(i 0x08000000, i 0, p 0, p 0)'

  ; Remove the program folder - but only if it really is Draw1's own folder.
  ${GetFileName} "$INSTDIR" $0
  ${If} $0 == "${APP_NAME}"
  ${AndIf} ${FileExists} "$INSTDIR\${APP_EXE}"
    RMDir /r "$INSTDIR"
    ${GetParent} "$INSTDIR" $1
    RMDir "$1"                 ; "SarkCore Systems": removed only when empty
  ${Else}
    Delete "$INSTDIR\${APP_EXE}"
    Delete "$INSTDIR\${UNINST_EXE}"
  ${EndIf}
  ; Pictures, settings and the Recovered folder in the user's profile are left alone.
SectionEnd

