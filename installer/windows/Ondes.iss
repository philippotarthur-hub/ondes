; Installateur Windows — Ondes (Strangelove)
; Compilé par GitHub Actions : iscc /DAppVersion=x.y.z /DSrcDir=chemin\vers\Release Ondes.iss

#ifndef AppVersion
  #define AppVersion "0.1.0"
#endif
#ifndef SrcDir
  #define SrcDir "..\..\build\Ondes_artefacts\Release"
#endif

[Setup]
AppId={{A3D51E90-7C2B-4F68-B1E4-0D9C6A27F583}
AppName=Ondes
AppVersion={#AppVersion}
AppPublisher=Strangelove
DefaultDirName={autopf}\Strangelove\Ondes
DefaultGroupName=Strangelove
DisableProgramGroupPage=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
OutputBaseFilename=Ondes-{#AppVersion}-Windows
Compression=lzma2
SolidCompression=yes
WizardStyle=modern

[Languages]
Name: "french"; MessagesFile: "compiler:Languages\French.isl"
Name: "english"; MessagesFile: "compiler:Default.isl"

[Types]
Name: "full"; Description: "Installation complète"
Name: "custom"; Description: "Installation personnalisée"; Flags: iscustom

[Components]
Name: "vst3"; Description: "Plugin VST3"; Types: full custom; Flags: fixed
Name: "standalone"; Description: "Application autonome"; Types: full

[Files]
Source: "{#SrcDir}\VST3\Ondes.vst3\*"; DestDir: "{commoncf64}\VST3\Ondes.vst3"; Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#SrcDir}\Standalone\Ondes.exe"; DestDir: "{app}"; Components: standalone; Flags: ignoreversion

[Icons]
Name: "{group}\Ondes"; Filename: "{app}\Ondes.exe"; Components: standalone
Name: "{group}\Désinstaller Ondes"; Filename: "{uninstallexe}"
