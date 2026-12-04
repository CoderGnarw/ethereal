; Ethereal - Inno Setup script
; Build with:  iscc /DAppVersion=1.0.0 /DBuildDir=..\build installer\Ethereal.iss

#ifndef AppVersion
  #define AppVersion "1.0.0"
#endif
#ifndef BuildDir
  #define BuildDir "..\build"
#endif

#define AppName "Ethereal"
#define AppPublisher "Ethereal Audio"
#define AppExe "Ethereal.exe"
#define AppUrl "https://github.com/"
#define AppSrc BuildDir + "\Ethereal_artefacts\Release\Ethereal.exe"
#define Vst3Dir BuildDir + "\plugins"

[Setup]
AppId={{DD0DB7F3-8F09-4860-B07E-5B70C6FFE83D}
AppName={#AppName}
AppVersion={#AppVersion}
AppVerName={#AppName} {#AppVersion}
AppPublisher={#AppPublisher}
AppPublisherURL={#AppUrl}
DefaultDirName={autopf}\{#AppName}
DefaultGroupName={#AppName}
DisableProgramGroupPage=yes
LicenseFile=..\LICENSE
OutputDir=..\dist
OutputBaseFilename=Ethereal-Setup-{#AppVersion}
SetupIconFile=..\branding\ethereal.ico
UninstallDisplayIcon={app}\{#AppExe}
WizardStyle=modern
WizardImageFile=wizard_large.bmp
WizardSmallImageFile=wizard_small.bmp
Compression=lzma2/ultra64
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
ChangesAssociations=yes
MinVersion=10.0

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"
Name: "assoc"; Description: "Open .ethereal project files with Ethereal"; GroupDescription: "File associations:"
Name: "vst3"; Description: "Install the Ethereal effects as VST3 plug-ins (for other DAWs)"; GroupDescription: "Plug-ins:"

[Files]
Source: "{#AppSrc}"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\LICENSE"; DestDir: "{app}"; DestName: "LICENSE.txt"; Flags: ignoreversion
Source: "..\README.md"; DestDir: "{app}"; Flags: ignoreversion isreadme
Source: "..\third_party\rnnoise\COPYING"; DestDir: "{app}\licenses"; DestName: "RNNoise-COPYING.txt"; Flags: ignoreversion skipifsourcedoesntexist
Source: "..\third_party\shine\COPYING"; DestDir: "{app}\licenses"; DestName: "Shine-COPYING.txt"; Flags: ignoreversion skipifsourcedoesntexist
Source: "{#Vst3Dir}\*"; DestDir: "{commoncf64}\VST3\Ethereal"; Flags: ignoreversion recursesubdirs createallsubdirs skipifsourcedoesntexist; Tasks: vst3

[Icons]
Name: "{group}\{#AppName}"; Filename: "{app}\{#AppExe}"
Name: "{group}\Uninstall {#AppName}"; Filename: "{uninstallexe}"
Name: "{autodesktop}\{#AppName}"; Filename: "{app}\{#AppExe}"; Tasks: desktopicon

[Registry]
Root: HKA; Subkey: "Software\Classes\.ethereal"; ValueType: string; ValueName: ""; ValueData: "Ethereal.Project"; Flags: uninsdeletevalue; Tasks: assoc
Root: HKA; Subkey: "Software\Classes\Ethereal.Project"; ValueType: string; ValueName: ""; ValueData: "Ethereal Project"; Flags: uninsdeletekey; Tasks: assoc
Root: HKA; Subkey: "Software\Classes\Ethereal.Project\DefaultIcon"; ValueType: string; ValueName: ""; ValueData: "{app}\{#AppExe},0"; Tasks: assoc
Root: HKA; Subkey: "Software\Classes\Ethereal.Project\shell\open\command"; ValueType: string; ValueName: ""; ValueData: """{app}\{#AppExe}"" ""%1"""; Tasks: assoc

[Run]
Filename: "{app}\{#AppExe}"; Description: "{cm:LaunchProgram,{#AppName}}"; Flags: nowait postinstall skipifsilent
