#ifndef MyAppVersion
  #define MyAppVersion "12.0.0"
#endif

#define MyAppName "Grove"
#define MyAppPublisher "iBonei"
#define MyAppExeName "Grove.exe"
#define MyAppURL "https://github.com/iBonei/PrismLauncher-Modern-Ui-ai-Used-"

[Setup]
AppId={{836730DC-AE48-4630-A058-69F75311DBF5}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppPublisher={#MyAppPublisher}
AppPublisherURL={#MyAppURL}
AppSupportURL={#MyAppURL}
AppUpdatesURL={#MyAppURL}
DefaultDirName={localappdata}\Programs\Grove
DefaultGroupName={#MyAppName}
DisableProgramGroupPage=yes
LicenseFile=..\..\LICENSE
OutputDir=..\..\dist
OutputBaseFilename=Grove-Setup-{#MyAppVersion}
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
UninstallDisplayIcon={app}\{#MyAppExeName}
SetupLogging=yes
SetupIconFile=..\..\program_info\prismlauncher.ico
CloseApplications=yes
UsePreviousTasks=no

[Files]
Source: "..\..\install\prismlauncher.exe"; DestDir: "{app}"; DestName: "Grove.exe"; Flags: ignoreversion
Source: "..\..\install\*"; Excludes: "prismlauncher.exe,portable.txt"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{autoprograms}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"
Name: "{autodesktop}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"; Tasks: desktopicon

[Tasks]
Name: "desktopicon"; Description: "Create a &desktop shortcut"; GroupDescription: "Additional icons:"

[Run]
Filename: "{app}\{#MyAppExeName}"; Description: "Launch {#MyAppName}"; Flags: nowait postinstall skipifsilent
