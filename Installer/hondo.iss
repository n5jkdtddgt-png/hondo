; Inno Setup 6. Build the plug-in first, then: ISCC.exe Installer\hondo.iss
[Setup]
AppId={{6B0E2C52-7B1B-4E0C-9C2E-5D3F7A9148A7}
AppName=Hondo
AppVersion=1.0.0
AppPublisher=VD Audio
DefaultDirName={commoncf64}\VST3
DisableDirPage=yes
DisableProgramGroupPage=yes
UninstallFilesDir={commonpf64}\VD Audio\Hondo
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
LicenseFile=..\LICENSE
OutputDir=..\dist
OutputBaseFilename=Hondo-1.0.0-Windows-x64-Setup
Compression=lzma2
SolidCompression=yes

[Languages]
Name: "es"; MessagesFile: "compiler:Languages\Spanish.isl"
Name: "en"; MessagesFile: "compiler:Default.isl"

[Files]
Source: "..\build\Hondo_artefacts\Release\VST3\Hondo.vst3\*"; DestDir: "{commoncf64}\VST3\Hondo.vst3"; Flags: recursesubdirs ignoreversion
Source: "..\LICENSE"; DestDir: "{commonpf64}\VD Audio\Hondo"; Flags: ignoreversion
Source: "..\THIRD_PARTY.txt"; DestDir: "{commonpf64}\VD Audio\Hondo"; Flags: ignoreversion
