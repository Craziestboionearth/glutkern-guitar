; Installer for Windows, built by package.ps1 with Inno Setup 6
#define Files "..\glutkern\build\win"
[Setup]
AppId={{6C0B6B0E-5D0B-4B7C-9C55-61D1F3C7A9E4}
AppName=Glutkern
AppVersion={#Version}
AppVerName=Glutkern {#Version}
AppPublisher=Glutkern
AppPublisherURL=https://github.com/Craziestboionearth/glutkern-guitar
DefaultDirName={autopf}\Glutkern
DisableProgramGroupPage=yes
DisableDirPage=auto
LicenseFile=..\LICENSE
SetupIconFile={#Files}\Glutkern.ico
UninstallDisplayIcon={app}\Glutkern.exe
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0.17763
OutputDir=..\dist
OutputBaseFilename=Glutkern-{#Version}-Windows-x64-Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
CloseApplications=yes
[Languages]
Name: "en"; MessagesFile: "compiler:Default.isl"
Name: "de"; MessagesFile: "compiler:Languages\German.isl"
Name: "fr"; MessagesFile: "compiler:Languages\French.isl"
Name: "es"; MessagesFile: "compiler:Languages\Spanish.isl"
Name: "it"; MessagesFile: "compiler:Languages\Italian.isl"
Name: "pt"; MessagesFile: "compiler:Languages\BrazilianPortuguese.isl"
Name: "nl"; MessagesFile: "compiler:Languages\Dutch.isl"
[CustomMessages]
en.Plugin=VST3 plugin for your DAW
de.Plugin=VST3-Plugin für deine DAW
fr.Plugin=Plugin VST3 pour ta DAW
es.Plugin=Plugin VST3 para tu DAW
it.Plugin=Plugin VST3 per la tua DAW
pt.Plugin=Plugin VST3 para a sua DAW
nl.Plugin=VST3-plugin voor je DAW
[Types]
Name: "full"; Description: "{code:FullName}"
Name: "custom"; Description: "{code:CustomName}"; Flags: iscustom
[Components]
Name: "app"; Description: "Glutkern"; Types: full custom; Flags: fixed
Name: "vst3"; Description: "{cm:Plugin}"; Types: full
[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; Flags: unchecked
[Files]
Source: "{#Files}\Glutkern.exe"; DestDir: "{app}"; Flags: ignoreversion; Components: app
Source: "{#Files}\Licences\*"; DestDir: "{app}\Licences"; Flags: ignoreversion recursesubdirs; Components: app
Source: "{#Files}\Read me - Lies mich.txt"; DestDir: "{app}"; Flags: ignoreversion; Components: app
Source: "{#Files}\Glutkern.vst3\*"; DestDir: "{commoncf64}\VST3\Glutkern.vst3"; Flags: ignoreversion recursesubdirs; Components: vst3
[Icons]
Name: "{autoprograms}\Glutkern"; Filename: "{app}\Glutkern.exe"
Name: "{autodesktop}\Glutkern"; Filename: "{app}\Glutkern.exe"; Tasks: desktopicon
[Run]
Filename: "{app}\Glutkern.exe"; Description: "{cm:LaunchProgram,Glutkern}"; Flags: nowait postinstall skipifsilent
[Code]
function FullName(Param: String): String; begin Result := SetupMessage(msgFullInstallation); end;
function CustomName(Param: String): String; begin Result := SetupMessage(msgCustomInstallation); end;
