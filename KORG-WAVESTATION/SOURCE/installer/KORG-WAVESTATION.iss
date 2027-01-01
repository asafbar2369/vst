; Inno Setup 6. Built by the workflow: iscc /DStage=<folder with the package> /DOut=<folder> KORG-WAVESTATION.iss
; Contains no ROM, sample or factory sound. The user's own folder (Documents\KORG WAVESTATION) is never touched, not even when uninstalling.
#ifndef Version
  #define Version "0.2.0"
#endif
[Setup]
AppId={{6B0E4C59-3B9B-4C7E-9C1D-57A5D2F0E1A2}
AppName=KORG WAVESTATION
AppVersion={#Version}
AppVerName=KORG WAVESTATION {#Version}
AppPublisher=Independent project, not affiliated with KORG Inc.
VersionInfoVersion={#Version}
DefaultDirName={autopf}\KORG WAVESTATION
DisableProgramGroupPage=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
PrivilegesRequired=admin
LicenseFile={#Stage}\AGPL-3.0.txt
OutputDir={#Out}
OutputBaseFilename=KORG-WAVESTATION-{#Version}-Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayIcon={app}\KORG WAVESTATION.exe
[Types]
Name: "full"; Description: "Everything"
Name: "custom"; Description: "Choose"; Flags: iscustom
[Components]
Name: "vst3"; Description: "VST3 plug-in"; Types: full custom
Name: "app"; Description: "Standalone program"; Types: full
Name: "ab"; Description: "Comparison tools (for measuring against another instrument)"; Types: full
[InstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\KORG WAVESTATION.vst3"; Components: vst3
[Files]
Source: "{#Stage}\KORG WAVESTATION.vst3\*"; DestDir: "{commoncf64}\VST3\KORG WAVESTATION.vst3"; Components: vst3; Flags: recursesubdirs ignoreversion
Source: "{#Stage}\KORG WAVESTATION.exe"; DestDir: "{app}"; Components: app; Flags: ignoreversion
Source: "{#Stage}\AB-TOOLS\*"; DestDir: "{app}\AB-TOOLS"; Components: ab; Flags: recursesubdirs ignoreversion
Source: "{#Stage}\*.md"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#Stage}\*.txt"; DestDir: "{app}"; Excludes: "SHA256SUMS.txt"; Flags: ignoreversion
Source: "{#Stage}\*.json"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#Stage}\LICENSE"; DestDir: "{app}"; Flags: ignoreversion
[Icons]
Name: "{autoprograms}\KORG WAVESTATION"; Filename: "{app}\KORG WAVESTATION.exe"; Components: app
[Run]
Filename: "{app}\README.md"; Description: "Read me"; Flags: postinstall shellexec skipifsilent unchecked nowait
