; Installs the VST3 and the standalone application. The public build contains no ROM data: it takes
; the files of a ROMs folder next to the setup program, if there is one. For a private build, run
; tools/embed_roms.py on the two staged binaries first; the setup program is then complete in itself.
#define Name "P5 Rev 3"
#ifndef Stage
  #define Stage "..\stage"
#endif
[Setup]
AppId={{6E7D9C52-5B0E-4C43-9B0B-7D0F5A3C5E31}
AppName={#Name}
AppVersion=1.1.0
AppPublisher=Independent Audio Research
DefaultDirName={autopf}\{#Name}
DisableProgramGroupPage=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
OutputBaseFilename=P5-Rev3-Setup-x64
LicenseFile={#Stage}\LICENSE.txt
Compression=lzma2
SolidCompression=yes
UninstallDisplayIcon={app}\{#Name}.exe
[Components]
Name: vst3; Description: VST3 instrument; Types: full custom; Flags: fixed
Name: app; Description: Standalone application; Types: full custom
[Files]
Source: "{#Stage}\VST3\{#Name}.vst3\*"; DestDir: "{commoncf64}\VST3\{#Name}.vst3"; Components: vst3; Flags: recursesubdirs ignoreversion
Source: "{#Stage}\Standalone\{#Name}.exe"; DestDir: "{app}"; Components: app; Flags: ignoreversion
Source: "{#Stage}\docs\*"; DestDir: "{app}\docs"; Flags: recursesubdirs ignoreversion
Source: "{#Stage}\LICENSE.txt"; DestDir: "{app}"; Flags: ignoreversion
Source: "{src}\ROMs\*"; DestDir: "{commonappdata}\{#Name}\ROMs"; Flags: external skipifsourcedoesntexist ignoreversion
[Icons]
Name: "{autoprograms}\{#Name}"; Filename: "{app}\{#Name}.exe"; Components: app
[Run]
Filename: "{app}\{#Name}.exe"; Description: "Start {#Name}"; Components: app; Flags: nowait postinstall skipifsilent
