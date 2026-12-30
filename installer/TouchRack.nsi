; Compile with NSIS 3 through Build-Installers.ps1.
Unicode true
!include "MUI2.nsh"
!include "LogicLib.nsh"
!include "x64.nsh"
!ifndef VERSION
    !error "Supply VERSION"
!endif
!ifndef PAYLOAD
    !error "Supply PAYLOAD"
!endif
!ifndef OUTPUT
    !error "Supply OUTPUT"
!endif
!ifdef TARGET_X64
    !define EDITION "x64"
    !define MAIN_EXE "TouchRack.exe"
    InstallDir "$PROGRAMFILES64\Flexstyle\TouchRack"
!else
    !define EDITION "x86"
    !define MAIN_EXE "TouchRack-x86.exe"
    InstallDir "$PROGRAMFILES32\Flexstyle\TouchRack x86"
!endif
!define APP_NAME "TouchRack ${EDITION}"
!define UNINSTALL_KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\TouchRack-${EDITION}"
!define UNINSTALL_EXE "Uninstall-${EDITION}.exe"
Name "${APP_NAME} ${VERSION}"
OutFile "${OUTPUT}"
RequestExecutionLevel admin
SetCompressor /SOLID lzma
ShowInstDetails show
ShowUninstDetails show
VIProductVersion "${VERSION}.0"
VIAddVersionKey /LANG=1033 "ProductName" "${APP_NAME}"
VIAddVersionKey /LANG=1033 "ProductVersion" "${VERSION}"
VIAddVersionKey /LANG=1033 "FileVersion" "${VERSION}.0"
VIAddVersionKey /LANG=1033 "FileDescription" "${APP_NAME} Setup"
VIAddVersionKey /LANG=1033 "CompanyName" "Flexstyle"
VIAddVersionKey /LANG=1033 "LegalCopyright" 'Copyright (C) 2027 Michael "Flexstyle" Birch'

!define MUI_ABORTWARNING
!define MUI_WELCOMEPAGE_TEXT "Install ${APP_NAME} ${VERSION}.$\r$\n$\r$\nPlease close TouchRack and its plug-in editors before installing or updating."
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_COMPONENTS
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "English"

Function .onInit
    SetShellVarContext all
    !ifdef TARGET_X64
        ${IfNot} ${RunningX64}
            MessageBox MB_OK|MB_ICONSTOP "TouchRack x64 requires 64-bit Windows. Use the x86 installer on a 32-bit PC." /SD IDOK
            SetErrorLevel 1
            Abort
        ${EndIf}
        SetRegView 64
    !else
        SetRegView 32
    !endif
    ; Read upgrade location using the selected registry view.
    ReadRegStr $0 HKLM "${UNINSTALL_KEY}" "InstallLocation"
    StrCmp $0 "" done
    StrCpy $INSTDIR $0
    done:
FunctionEnd

Function un.onInit
    SetShellVarContext all
    !ifdef TARGET_X64
        SetRegView 64
    !else
        SetRegView 32
    !endif
FunctionEnd

; Non-destructive writable-file probe. No writes or process termination.
!macro CheckClosed NAME FAILURE
    IfFileExists "$INSTDIR\${NAME}" 0 +5
    ClearErrors
    FileOpen $0 "$INSTDIR\${NAME}" a
    IfErrors ${FAILURE}
    FileClose $0
!macroend

Section "${APP_NAME} (required)" SecMain
    SectionIn RO
    ; Never mix independently installed editions in one directory.
    !ifdef TARGET_X64
        IfFileExists "$INSTDIR\Uninstall-x86.exe" conflict
    !else
        IfFileExists "$INSTDIR\Uninstall-x64.exe" conflict
        IfFileExists "$INSTDIR\TouchRack.exe" conflict
    !endif
    !ifdef TARGET_X64
        !insertmacro CheckClosed "TouchRack.exe" locked
    !endif
    !insertmacro CheckClosed "TouchRack-x86.exe" locked

    SetOutPath "$INSTDIR"
    SetOverwrite on
    ClearErrors
    !ifdef TARGET_X64
        File "${PAYLOAD}\TouchRack.exe"
    !endif
    File "${PAYLOAD}\THIRD_PARTY_LICENSES.txt"
    File "${PAYLOAD}\TouchRack-x86.exe"
    File "${PAYLOAD}\COPYING"
    File "${PAYLOAD}\LICENSE_NOTICE.txt"
    File "${PAYLOAD}\THIRD_PARTY_NOTICES.md"
    SetOutPath "$INSTDIR\licenses"
    File /r "${PAYLOAD}\licenses\*.*"
    IfErrors copyFailed
    SetOutPath "$INSTDIR"
    ; Remove the obsolete architecture-specific notice on a successful upgrade.
    Delete "$INSTDIR\THIRD_PARTY_LICENSES-x86.txt"

    WriteUninstaller "$INSTDIR\${UNINSTALL_EXE}"
    WriteRegStr HKLM "${UNINSTALL_KEY}" "DisplayName" "${APP_NAME}"
    WriteRegStr HKLM "${UNINSTALL_KEY}" "DisplayVersion" "${VERSION}"
    WriteRegStr HKLM "${UNINSTALL_KEY}" "Publisher" "Flexstyle"
    WriteRegStr HKLM "${UNINSTALL_KEY}" "URLInfoAbout" "https://flexstylemusic.com"
    WriteRegStr HKLM "${UNINSTALL_KEY}" "InstallLocation" "$INSTDIR"
    WriteRegStr HKLM "${UNINSTALL_KEY}" "DisplayIcon" "$INSTDIR\${MAIN_EXE},0"
    WriteRegStr HKLM "${UNINSTALL_KEY}" "UninstallString" '"$INSTDIR\${UNINSTALL_EXE}"'
    WriteRegStr HKLM "${UNINSTALL_KEY}" "QuietUninstallString" '"$INSTDIR\${UNINSTALL_EXE}" /S'
    WriteRegDWORD HKLM "${UNINSTALL_KEY}" "NoModify" 1
    WriteRegDWORD HKLM "${UNINSTALL_KEY}" "NoRepair" 1
    CreateShortCut "$SMPROGRAMS\${APP_NAME}.lnk" "$INSTDIR\${MAIN_EXE}" "" "$INSTDIR\${MAIN_EXE}" 0
    Goto installed
    conflict:
        MessageBox MB_OK|MB_ICONSTOP "This directory belongs to the other TouchRack edition. Choose a different installation directory." /SD IDOK
        SetErrorLevel 1
        Abort
    locked:
        MessageBox MB_OK|MB_ICONSTOP "Close TouchRack and its plug-in processes, then run setup again. An executable is in use or not writable." /SD IDOK
        SetErrorLevel 1
        Abort
    copyFailed:
        MessageBox MB_OK|MB_ICONSTOP "Some files could not be copied. Correct the problem and rerun this installer before using TouchRack." /SD IDOK
        SetErrorLevel 1
        Abort
    installed:
SectionEnd

Section /o "Desktop shortcut" SecDesktop
    SetOutPath "$INSTDIR"
    CreateShortCut "$DESKTOP\${APP_NAME}.lnk" "$INSTDIR\${MAIN_EXE}" "" "$INSTDIR\${MAIN_EXE}" 0
SectionEnd

Section "Uninstall"
    ; Leave all per-user racks, catalog entries, scan paths and device settings.
    !ifdef TARGET_X64
        !insertmacro CheckClosed "TouchRack.exe" locked
    !endif
    !insertmacro CheckClosed "TouchRack-x86.exe" locked
    Delete "$SMPROGRAMS\${APP_NAME}.lnk"
    Delete "$DESKTOP\${APP_NAME}.lnk"
    !ifdef TARGET_X64
        Delete "$INSTDIR\TouchRack.exe"
    !endif
    Delete "$INSTDIR\TouchRack-x86.exe"
    Delete "$INSTDIR\THIRD_PARTY_LICENSES.txt"
    Delete "$INSTDIR\THIRD_PARTY_LICENSES-x86.txt"
    Delete "$INSTDIR\COPYING"
    Delete "$INSTDIR\LICENSE_NOTICE.txt"
    Delete "$INSTDIR\THIRD_PARTY_NOTICES.md"
    Delete "$INSTDIR\licenses\Xaymar-vst2sdk-LICENSE.txt"
    Delete "$INSTDIR\licenses\Xaymar-vst2sdk-header-LICENSE.txt"
    Delete "$INSTDIR\licenses\Xaymar-vst2sdk-legacy-declarations-LICENSE.txt"
    RMDir "$INSTDIR\licenses"
    DeleteRegKey HKLM "${UNINSTALL_KEY}"
    Delete "$INSTDIR\${UNINSTALL_EXE}"
    RMDir "$INSTDIR"
    Goto removed
    locked:
        MessageBox MB_OK|MB_ICONSTOP "Close TouchRack and its plug-in processes before uninstalling." /SD IDOK
        SetErrorLevel 1
        Abort
    removed:
SectionEnd
