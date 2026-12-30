; Draw1 v0.7.0 P1 Preview: isolated per-user installation.
; Existing Draw1 installations, file associations and unknown files are preserved.
Unicode true
!include "MUI2.nsh"
!include "LogicLib.nsh"
!include "FileFunc.nsh"
!include "x64.nsh"
!ifndef SOURCE_DIR
  !error "SOURCE_DIR is required"
!endif
!ifndef OUT_FILE
  !error "OUT_FILE is required"
!endif
!ifndef DELETE_MANIFEST
  !error "DELETE_MANIFEST is required"
!endif
!define PREVIEW_NAME "Draw1 v0.7.0 P1 Preview"
!define PREVIEW_KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\Draw1-v0.7.0-P1-Preview"
Name "${PREVIEW_NAME}"
OutFile "${OUT_FILE}"
InstallDir "$LOCALAPPDATA\SarkCore Systems\Draw1-v0.7.0-P1-Preview"
RequestExecutionLevel user
SetCompressor zlib
SetOverwrite off
ShowInstDetails show
BrandingText "SarkCore Systems - preview"
VIProductVersion "0.7.0.0"
VIAddVersionKey "ProductName" "Draw1 P1 Preview"
VIAddVersionKey "CompanyName" "SarkCore Systems"
VIAddVersionKey "FileDescription" "Draw1 v0.7.0 P1 Preview installer"
VIAddVersionKey "FileVersion" "0.7.0.0"
VIAddVersionKey "ProductVersion" "0.7.0.0"
VIAddVersionKey "LegalCopyright" "(c) 2025-2026 SarkCore Systems"
!define MUI_ICON "..\assets\draw1.ico"
!define MUI_UNICON "..\assets\draw1.ico"
!define MUI_ABORTWARNING
!define MUI_WELCOMEPAGE_TEXT "This installs a separate Draw1 v0.7.0 P1 preview for your Windows account.$\r$\n$\r$\nYour existing Draw1 installation and picture files are not replaced. This preview may use the same Draw1 preferences."
!define MUI_FINISHPAGE_RUN "$INSTDIR\Draw1.exe"
!define MUI_FINISHPAGE_RUN_TEXT "Open Draw1 preview"
!define MUI_FINISHPAGE_RUN_NOTCHECKED
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_LICENSE "..\LICENSE"
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "English"
Var noRegistration
Function .onInit
    ${IfNot} ${RunningX64}
        MessageBox MB_ICONSTOP "This preview needs 64-bit Windows."
        Abort
    ${EndIf}
    StrCpy $noRegistration 0
    ${GetParameters} $R0
    ClearErrors
    ${GetOptions} $R0 "/NOREG" $R1
    ${IfNot} ${Errors}
        StrCpy $noRegistration 1
    ${EndIf}
FunctionEnd
Function un.onInit
    StrCpy $noRegistration 0
    ${GetParameters} $R0
    ClearErrors
    ${GetOptions} $R0 "/NOREG" $R1
    ${IfNot} ${Errors}
        StrCpy $noRegistration 1
    ${EndIf}
FunctionEnd
Section "Install preview"
    IfFileExists "$INSTDIR\*.*" 0 safeToInstall
    MessageBox MB_ICONEXCLAMATION "The preview folder already contains files. Nothing was replaced. Remove or move the old preview first, then run this installer again." /SD IDOK
    SetErrorLevel 2
    Abort
safeToInstall:
    SetOutPath "$INSTDIR"
    ClearErrors
    File /r "${SOURCE_DIR}\*.*"
    IfErrors installFailed
    WriteUninstaller "$INSTDIR\Uninstall.exe"
    IfErrors installFailed
    ${If} $noRegistration == 0
        SetShellVarContext current
        CreateDirectory "$SMPROGRAMS\SarkCore Systems"
        CreateShortcut "$SMPROGRAMS\SarkCore Systems\${PREVIEW_NAME}.lnk" "$INSTDIR\Draw1.exe" "" "$INSTDIR\Draw1.exe" 0
        WriteRegStr HKCU "${PREVIEW_KEY}" "DisplayName" "${PREVIEW_NAME}"
        WriteRegStr HKCU "${PREVIEW_KEY}" "DisplayVersion" "0.7.0 P1 preview"
        WriteRegStr HKCU "${PREVIEW_KEY}" "Publisher" "SarkCore Systems"
        WriteRegStr HKCU "${PREVIEW_KEY}" "InstallLocation" "$INSTDIR"
        WriteRegStr HKCU "${PREVIEW_KEY}" "UninstallString" '$\"$INSTDIR\Uninstall.exe$\"'
        WriteRegDWORD HKCU "${PREVIEW_KEY}" "NoModify" 1
        WriteRegDWORD HKCU "${PREVIEW_KEY}" "NoRepair" 1
    ${EndIf}
    Goto installDone
installFailed:
    MessageBox MB_ICONSTOP "The preview could not be installed completely. Some files may remain in the separate preview folder." /SD IDOK
    SetErrorLevel 1
    Abort
installDone:
SectionEnd
Section "Uninstall"
    ${If} $noRegistration == 0
        SetShellVarContext current
        ReadRegStr $0 HKCU "${PREVIEW_KEY}" "InstallLocation"
        ${If} $0 == $INSTDIR
            Delete "$SMPROGRAMS\SarkCore Systems\${PREVIEW_NAME}.lnk"
            RMDir "$SMPROGRAMS\SarkCore Systems"
            DeleteRegKey HKCU "${PREVIEW_KEY}"
        ${EndIf}
    ${EndIf}
    !include "${DELETE_MANIFEST}"
    Delete "$INSTDIR\Uninstall.exe"
    RMDir "$INSTDIR"
SectionEnd
