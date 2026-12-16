; Damascus Widener - Windows installer (NSIS 3)
; Copyright (C) 2026 Damascus authors - SPDX-License-Identifier: GPL-3.0-or-later
; Build: makensis installer/damascus.nsi  (from ../build.sh, after the Windows build)

Unicode true
!include "MUI2.nsh"
!include "x64.nsh"

!define NAME     "Damascus Widener"
!define VERSION  "1.0.0"
!define BUNDLE   "damascus_widener"
!define MANUAL   "Damascus-Widener-manuel.pdf"
!define MANUAL_EN "Damascus-Widener-manual.pdf"
!define UNINSTKEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\DamascusWidener"

Name "${NAME} ${VERSION}"
OutFile "../bin/Damascus-Widener-${VERSION}-setup.exe"
RequestExecutionLevel admin
InstallDir "$COMMONFILES64\VST3"
SetCompressor /SOLID lzma

!define MUI_ABORTWARNING
!insertmacro MUI_PAGE_LICENSE "../COPYING"
!insertmacro MUI_PAGE_COMPONENTS
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "English"
!insertmacro MUI_LANGUAGE "French"

Function .onInit
    ${IfNot} ${RunningX64}
        MessageBox MB_ICONSTOP "${NAME} needs 64-bit Windows."
        Abort
    ${EndIf}
    SetRegView 64
FunctionEnd

Function un.onInit
    SetRegView 64
FunctionEnd

Section "VST3" SecVST3
    SectionIn RO
    SetOutPath "$COMMONFILES64\VST3"
    File /r "../bin/windows/${BUNDLE}.vst3"
    SetOutPath "$PROGRAMFILES64\Damascus"
    File "../COPYING"
    File "../THIRD_PARTY_LICENSES.txt"
    WriteUninstaller "$PROGRAMFILES64\Damascus\uninstall.exe"
    WriteRegStr HKLM "${UNINSTKEY}" "DisplayName" "${NAME}"
    WriteRegStr HKLM "${UNINSTKEY}" "DisplayVersion" "${VERSION}"
    WriteRegStr HKLM "${UNINSTKEY}" "Publisher" "Damascus"
    WriteRegStr HKLM "${UNINSTKEY}" "UninstallString" '"$PROGRAMFILES64\Damascus\uninstall.exe"'
    WriteRegDWORD HKLM "${UNINSTKEY}" "NoModify" 1
    WriteRegDWORD HKLM "${UNINSTKEY}" "NoRepair" 1
SectionEnd

Section "CLAP" SecCLAP
    SetOutPath "$COMMONFILES64\CLAP"
    File "../bin/windows/${BUNDLE}.clap"
SectionEnd

; user manuals (English and French, PDF) next to the licence, with Start menu shortcuts for all
; users
Section "User manuals (PDF)" SecManual
    SetShellVarContext all
    SetOutPath "$PROGRAMFILES64\Damascus"
    File "/oname=${MANUAL_EN}" "../doc/manual.pdf"
    File "/oname=${MANUAL}" "../doc/manuel.pdf"
    CreateDirectory "$SMPROGRAMS\${NAME}"
    CreateShortcut "$SMPROGRAMS\${NAME}\${NAME} - manual.lnk" "$PROGRAMFILES64\Damascus\${MANUAL_EN}"
    CreateShortcut "$SMPROGRAMS\${NAME}\${NAME} - manuel.lnk" "$PROGRAMFILES64\Damascus\${MANUAL}"
SectionEnd

Section "Uninstall"
    SetShellVarContext all
    Delete "$SMPROGRAMS\${NAME}\${NAME} - manual.lnk"
    Delete "$SMPROGRAMS\${NAME}\${NAME} - manuel.lnk"
    RMDir "$SMPROGRAMS\${NAME}"
    Delete "$PROGRAMFILES64\Damascus\${MANUAL_EN}"
    Delete "$PROGRAMFILES64\Damascus\${MANUAL}"
    RMDir /r "$COMMONFILES64\VST3\${BUNDLE}.vst3"
    Delete "$COMMONFILES64\CLAP\${BUNDLE}.clap"
    Delete "$PROGRAMFILES64\Damascus\COPYING"
    Delete "$PROGRAMFILES64\Damascus\THIRD_PARTY_LICENSES.txt"
    Delete "$PROGRAMFILES64\Damascus\uninstall.exe"
    RMDir "$PROGRAMFILES64\Damascus"
    DeleteRegKey HKLM "${UNINSTKEY}"
SectionEnd
