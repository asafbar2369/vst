; Installs the VST3 and the standalone application. The public build contains no ROM data: it takes
; the files of a ROMs folder next to the setup program, if there is one. For a private build, run
; tools/embed_roms.py on the two staged binaries first; the setup program is then complete in itself.
#define Name "Prophet-5 Rev 3.0"
#define Product "Prophet-5"
#ifndef Stage
  #define Stage "..\stage"
#endif
[Setup]
AppId={{6E7D9C52-5B0E-4C43-9B0B-7D0F5A3C5E31}
AppName={#Name}
AppVersion=1.3.1
AppPublisher=Independent Audio Research
DefaultDirName={autopf}\{#Name}
UsePreviousAppDir=no
DisableProgramGroupPage=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
OutputBaseFilename=Prophet-5-Rev-3.0-Setup-x64
LicenseFile={#Stage}\LICENSE.txt
Compression=lzma2
SolidCompression=yes
UninstallDisplayIcon={app}\{#Product}.exe
[Components]
Name: vst3; Description: VST3 instrument; Types: full custom; Flags: fixed
Name: app; Description: Standalone application; Types: full custom
; Up to version 1.1.0 the files were called P5 Rev 3. Programs and settings are not touched here; the
; new version takes them over by itself.
[InstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\P5 Rev 3.vst3"
Type: files; Name: "{autoprograms}\P5 Rev 3.lnk"
Type: files; Name: "{autopf}\P5 Rev 3\P5 Rev 3.exe"
Type: files; Name: "{autopf}\P5 Rev 3\LICENSE.txt"
Type: files; Name: "{autopf}\P5 Rev 3\unins000.*"
Type: filesandordirs; Name: "{autopf}\P5 Rev 3\docs"
Type: dirifempty; Name: "{autopf}\P5 Rev 3"
[Files]
Source: "{#Stage}\VST3\{#Product}.vst3\*"; DestDir: "{commoncf64}\VST3\{#Product}.vst3"; Components: vst3; Flags: recursesubdirs ignoreversion
Source: "{#Stage}\Standalone\{#Product}.exe"; DestDir: "{app}"; Components: app; Flags: ignoreversion
Source: "{#Stage}\docs\*"; DestDir: "{app}\docs"; Flags: recursesubdirs ignoreversion
Source: "{#Stage}\LICENSE.txt"; DestDir: "{app}"; Flags: ignoreversion
Source: "{src}\ROMs\*"; DestDir: "{commonappdata}\{#Name}\ROMs"; Flags: external skipifsourcedoesntexist ignoreversion
[Icons]
Name: "{autoprograms}\{#Name}"; Filename: "{app}\{#Product}.exe"; Components: app
[Run]
Filename: "{app}\{#Product}.exe"; Description: "Start {#Name}"; Components: app; Flags: nowait postinstall skipifsilent
