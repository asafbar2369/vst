; The Windows installer of K2000 Unofficial: the VST3 into the folder where every DAW looks, the app into Program Files.
; Made by tools/dist.ps1: makensis -DVERSION=1.4.0 -DFROM=<the unpacked release> -DTO=<setup.exe> installer.nsi
; Silent: setup.exe /S. No ROMs go in, and the uninstaller leaves the settings, the memory and the ROMs of the user alone.
Unicode true
SetCompressor /SOLID lzma
!include MUI2.nsh
!include x64.nsh
!define NAME "K2000 Unofficial"
!define KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\K2000Unofficial"
Name "${NAME} ${VERSION}"
OutFile "${TO}"
InstallDir "$PROGRAMFILES64\${NAME}"
RequestExecutionLevel admin
VIProductVersion "${VERSION}.0"
VIAddVersionKey ProductName "${NAME}"
VIAddVersionKey FileDescription "Setup of ${NAME}, an unofficial emulator of the Kurzweil K2000"
VIAddVersionKey FileVersion "${VERSION}"
VIAddVersionKey LegalCopyright "AGPL-3.0. Based on K2000 Reborn, Copyright (C) 2026 Anthony C. Bartman"
!define MUI_WELCOMEPAGE_TEXT "An unofficial emulator of the Kurzweil K2000, as a VST3 and as an app. It is not made or endorsed by Kurzweil.$\r$\n$\r$\nROMs are not included: you need the dumps of your own K2000's chips.$\r$\n$\r$\nClose your DAW before you go on."
!define MUI_FINISHPAGE_SHOWREADME "$INSTDIR\docs\guide.md"
!define MUI_FINISHPAGE_SHOWREADME_TEXT "Show the guide"
!define MUI_FINISHPAGE_SHOWREADME_NOTCHECKED
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_LICENSE "${FROM}\LICENSE"
!insertmacro MUI_PAGE_COMPONENTS
!insertmacro MUI_PAGE_DIRECTORY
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
FunctionEnd

Section "Guide, licence and k2rom" Common
  SectionIn RO
  SetRegView 64
  SetOutPath "$INSTDIR"
  File "${FROM}\LICENSE" "${FROM}\README.md" "${FROM}\CHANGELOG.md" "${FROM}\NOTICE.md"
  File "${FROM}\HARDWARE_ACCURACY_REPORT.md" "${FROM}\KNOWN_LIMITATIONS.md" "${FROM}\QA_REPORT.md" "${FROM}\k2rom.exe"
  SetOutPath "$INSTDIR\docs"
  File "${FROM}\docs\*.*"
  WriteUninstaller "$INSTDIR\uninstall.exe"
  WriteRegStr HKLM "${KEY}" DisplayName "${NAME}"
  WriteRegStr HKLM "${KEY}" DisplayVersion "${VERSION}"
  WriteRegStr HKLM "${KEY}" Publisher "K2000 Unofficial"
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
  Delete "$INSTDIR\CHANGELOG.md"
  Delete "$INSTDIR\NOTICE.md"
  Delete "$INSTDIR\HARDWARE_ACCURACY_REPORT.md"
  Delete "$INSTDIR\KNOWN_LIMITATIONS.md"
  Delete "$INSTDIR\QA_REPORT.md"
  Delete "$INSTDIR\docs\guide.md"
  Delete "$INSTDIR\docs\panel.png"
  RMDir "$INSTDIR\docs"
  Delete "$INSTDIR\uninstall.exe"
  RMDir "$INSTDIR"
  DeleteRegKey HKLM "${KEY}"
SectionEnd
