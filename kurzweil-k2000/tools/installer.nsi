; The Windows installer of KURZWEIL K2000: the VST3 into the folder where every DAW looks, the app into Program Files, and the
; user's own ROM files, once, into a folder where every instance finds them.
; Made by tools/dist.ps1: makensis -DVERSION=2.0.0 -DFROM=<the unpacked release> -DTO=<setup.exe> installer.nsi
; Silent: setup.exe /S [/ROMS=<a file, .zip or folder>]. Without /ROMS it looks beside itself: in .zip and .bin files and in a
; folder called ROMs. No ROMs are inside, and the uninstaller leaves the settings, the memory and the ROMs of the user alone.
Unicode true
SetCompressor /SOLID lzma
!include MUI2.nsh
!include x64.nsh
!include nsDialogs.nsh
!include FileFunc.nsh
!include LogicLib.nsh
!define NAME "KURZWEIL K2000"
Var RomFrom
Var RomField
Var RomStore
!define KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\KurzweilK2000Unofficial"
Name "${NAME} ${VERSION}"
OutFile "${TO}"
InstallDir "$PROGRAMFILES64\${NAME}"
RequestExecutionLevel admin
VIProductVersion "${VERSION}.0"
VIAddVersionKey ProductName "${NAME}"
VIAddVersionKey FileDescription "Setup of ${NAME}, an unofficial emulator of the Kurzweil K2000"
VIAddVersionKey FileVersion "${VERSION}"
VIAddVersionKey LegalCopyright "AGPL-3.0. Based on K2000 Reborn, Copyright (C) 2026 Anthony C. Bartman"
!define MUI_WELCOMEPAGE_TEXT "An unofficial emulator of the Kurzweil K2000, as a VST3 and as an app. It is not made or endorsed by Kurzweil.$\r$\n$\r$\nThe original ROMs are not included. On the next pages you choose your own ROM files, once: they are checked, stored, and every instance of the plugin finds them.$\r$\n$\r$\nClose your DAW before you go on."
!define MUI_FINISHPAGE_SHOWREADME "$INSTDIR\docs\guide.md"
!define MUI_FINISHPAGE_SHOWREADME_TEXT "Show the guide"
!define MUI_FINISHPAGE_SHOWREADME_NOTCHECKED
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_LICENSE "${FROM}\LICENSE"
!insertmacro MUI_PAGE_COMPONENTS
!insertmacro MUI_PAGE_DIRECTORY
Page custom RomPage RomPageLeave
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE English

Function .onInit
  ${IfNot} ${RunningX64}
    MessageBox MB_ICONSTOP "${NAME} needs a 64-bit Windows." /SD IDOK
    Abort
  ${EndIf}
  SetShellVarContext all
  StrCpy $RomStore "$APPDATA\${NAME}\ROMs"  ; ProgramData, as in K2Processor::romFolders()
  ${GetParameters} $0
  ${GetOptions} $0 "/ROMS=" $RomFrom
  ${If} $RomFrom == ""
    Call FindRoms
  ${EndIf}
FunctionEnd

; Beside the installer: a folder ROMs, else ....K2000...ROM....zip (when there are several, all of the folder), else loose .bin files.
Function FindRoms
  ${If} ${FileExists} "$EXEDIR\ROMs\*.*"
    StrCpy $RomFrom "$EXEDIR\ROMs"
    Return
  ${EndIf}
  FindFirst $1 $2 "$EXEDIR\*K2000*ROM*.zip"
  ${If} $2 != ""
    StrCpy $RomFrom "$EXEDIR\$2"
    FindNext $1 $2
    ${If} $2 != ""
      StrCpy $RomFrom "$EXEDIR"
    ${EndIf}
  ${ElseIf} ${FileExists} "$EXEDIR\eng387_hi.bin"
    StrCpy $RomFrom "$EXEDIR"
  ${EndIf}
  FindClose $1
FunctionEnd

Function RomPage
  !insertmacro MUI_HEADER_TEXT "Your K2000's ROMs" "Once is enough: they are stored for the plugin, the app and every instance."
  nsDialogs::Create 1018
  Pop $0
  ${NSD_CreateLabel} 0 0 100% 52u "Choose the .zip or the folder with your ROM files. Their names don't matter: each file is recognised and checked by its content.$\r$\n$\r$\nNeeded: the operating system v3.87C (Calvin). For the factory sounds also the setup ROM and the eight sample ROMs, for the effects the effects ROM. What is missing stays an empty socket, and can be added later."
  Pop $0
  ${NSD_CreateText} 0 60u 100% 13u "$RomFrom"
  Pop $RomField
  ${NSD_CreateButton} 0 78u 80u 15u "A .zip or file..."
  Pop $0
  ${NSD_OnClick} $0 RomFile
  ${NSD_CreateButton} 86u 78u 80u 15u "A folder..."
  Pop $0
  ${NSD_OnClick} $0 RomFolder
  ${If} ${FileExists} "$RomStore\eng387_hi.bin"
    ${NSD_CreateLabel} 0 100u 100% 20u "There are ROMs from an earlier installation. They stay; leave this empty to keep them as they are."
    Pop $0
  ${EndIf}
  nsDialogs::Show
FunctionEnd
Function RomFile
  nsDialogs::SelectFileDialog open "$RomFrom" "ROM files|*.zip;*.bin;*.rom|All files|*.*"
  Pop $0
  ${If} $0 != ""
    ${NSD_SetText} $RomField $0
  ${EndIf}
FunctionEnd
Function RomFolder
  nsDialogs::SelectFolderDialog "The folder with your ROM files" "$RomFrom"
  Pop $0
  ${If} $0 != error
    ${NSD_SetText} $RomField $0
  ${EndIf}
FunctionEnd
Function RomPageLeave
  ${NSD_GetText} $RomField $RomFrom
  ${If} $RomFrom != ""
  ${AndIfNot} ${FileExists} "$RomFrom"
  ${AndIfNot} ${FileExists} "$RomFrom\*.*"
    MessageBox MB_ICONEXCLAMATION "This is not there: $RomFrom"
    Abort
  ${EndIf}
FunctionEnd

Section "Guide, licence and k2rom" Common
  SectionIn RO
  SetRegView 64
  SetOutPath "$INSTDIR"
  File "${FROM}\LICENSE" "${FROM}\README.md" "${FROM}\CHANGELOG.md" "${FROM}\NOTICE.md"
  File "${FROM}\HARDWARE_ACCURACY_REPORT.md" "${FROM}\KNOWN_LIMITATIONS.md" "${FROM}\QA_REPORT.md" "${FROM}\CODEX_QA_REPORT.md" "${FROM}\STATUS.md" "${FROM}\k2rom.exe"
  SetOutPath "$INSTDIR\docs"
  File "${FROM}\docs\*.*"
  WriteUninstaller "$INSTDIR\uninstall.exe"
  WriteRegStr HKLM "${KEY}" DisplayName "${NAME}"
  WriteRegStr HKLM "${KEY}" DisplayVersion "${VERSION}"
  WriteRegStr HKLM "${KEY}" Publisher "K2000 Unofficial Emulator Project"
  WriteRegStr HKLM "${KEY}" InstallLocation "$INSTDIR"
  WriteRegStr HKLM "${KEY}" UninstallString '"$INSTDIR\uninstall.exe"'
  WriteRegStr HKLM "${KEY}" QuietUninstallString '"$INSTDIR\uninstall.exe" /S'
  WriteRegDWORD HKLM "${KEY}" NoModify 1
  WriteRegDWORD HKLM "${KEY}" NoRepair 1
SectionEnd

Section "VST3 plugin" Vst3
  RMDir /r "$COMMONFILES64\VST3\${NAME}.vst3"
  SetOutPath "$COMMONFILES64\VST3\${NAME}.vst3"
  File /r "${FROM}\${NAME}.vst3\*.*"
SectionEnd

Section "Standalone app" App
  SetShellVarContext all
  SetOutPath "$INSTDIR"
  File "${FROM}\${NAME}.exe"
  CreateShortcut "$SMPROGRAMS\${NAME}.lnk" "$INSTDIR\${NAME}.exe"
SectionEnd

; Not optional and not listed: nothing happens without files.
Section "-ROMs"
  ${If} $RomFrom != ""
    SetShellVarContext all
    CreateDirectory "$RomStore"
    DetailPrint "ROMs from $RomFrom"
    StrCpy $1 $RomFrom 1 -1
    ${If} $1 == "\"  ; of a whole drive: a \ before the quote would not end the word
      StrCpy $RomFrom "$RomFrom."
    ${EndIf}
    nsExec::ExecToLog '"$INSTDIR\k2rom.exe" "$RomFrom" --into "$RomStore"'
    Pop $0
    ${If} $0 == 0
      DetailPrint "All ROMs are there."
    ${ElseIf} $0 == 3
      MessageBox MB_ICONINFORMATION "The K2000's operating system v3.87C was found and stored. Some of the other ROMs were not there: the Setup page of the plugin lists them, and takes them when you have them." /SD IDOK
    ${Else}
      MessageBox MB_ICONEXCLAMATION "The operating system v3.87C was not found in $RomFrom. Without it nothing plays. You can drop your ROM files on the plugin's window later." /SD IDOK
    ${EndIf}
  ${EndIf}
SectionEnd

!insertmacro MUI_FUNCTION_DESCRIPTION_BEGIN
  !insertmacro MUI_DESCRIPTION_TEXT ${Vst3} "Into Common Files\VST3, where FL Studio and other DAWs look for it."
  !insertmacro MUI_DESCRIPTION_TEXT ${App} "Plays without a DAW, with WASAPI, DirectSound or ASIO."
  !insertmacro MUI_DESCRIPTION_TEXT ${Common} "The documents, and a tool that checks ROM dumps."
!insertmacro MUI_FUNCTION_DESCRIPTION_END

Section Uninstall
  SetRegView 64
  SetShellVarContext all
  RMDir /r "$COMMONFILES64\VST3\${NAME}.vst3"
  Delete "$SMPROGRAMS\${NAME}.lnk"
  Delete "$INSTDIR\${NAME}.exe"
  Delete "$INSTDIR\k2rom.exe"
  Delete "$INSTDIR\LICENSE"
  Delete "$INSTDIR\README.md"
  Delete "$INSTDIR\STATUS.md"
  Delete "$INSTDIR\CHANGELOG.md"
  Delete "$INSTDIR\NOTICE.md"
  Delete "$INSTDIR\HARDWARE_ACCURACY_REPORT.md"
  Delete "$INSTDIR\KNOWN_LIMITATIONS.md"
  Delete "$INSTDIR\QA_REPORT.md"
  Delete "$INSTDIR\CODEX_QA_REPORT.md"
  Delete "$INSTDIR\docs\guide.md"
  Delete "$INSTDIR\docs\panel.png"
  RMDir "$INSTDIR\docs"
  Delete "$INSTDIR\uninstall.exe"
  RMDir "$INSTDIR"
  DeleteRegKey HKLM "${KEY}"
  ${If} ${FileExists} "$APPDATA\${NAME}\ROMs\*.*"
    DetailPrint "Your ROMs stay in $APPDATA\${NAME}\ROMs"
  ${EndIf}
SectionEnd
