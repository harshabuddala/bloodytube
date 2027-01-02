; Built by scripts/package-windows, which passes Version.
#define AppId "local.bloodytube.app"

[Setup]
AppId={#AppId}
AppName=BloodyTube
AppVersion={#Version}
VersionInfoVersion={#Version}
AppPublisher=BloodyTube
AppPublisherURL=https://github.com/harshabuddala/bloodytube
DefaultDirName={autopf}\BloodyTube
PrivilegesRequired=lowest
ArchitecturesAllowed=x64os
ArchitecturesInstallIn64BitMode=x64os
MinVersion=10.0
; The app holds this while it runs, so its files are never changed under it.
AppMutex=Local\BloodyTube
CloseApplications=no
DisableProgramGroupPage=yes
SourceDir=..\out\setup
OutputDir=..
OutputBaseFilename=BloodyTube-Setup
SetupIconFile=..\..\packages\gui\bloodytube.ico
UninstallDisplayIcon={app}\bin\BloodyTube.exe
UninstallDisplayName=BloodyTube
WizardStyle=modern dynamic
Compression=lzma2/ultra64
SolidCompression=yes

[Tasks]
Name: desktop; Description: "{cm:CreateDesktopIcon}"; Flags: unchecked
Name: updates; Description: "Check GitHub for new versions"

[InstallDelete]
Type: files; Name: "{app}\bin\*.dll"
Type: files; Name: "{app}\bin\updates-on"

[Files]
Source: "*"; DestDir: "{app}"; Flags: recursesubdirs ignoreversion
Source: "..\..\windows\updates-on"; DestDir: "{app}\bin"; Tasks: updates

[Icons]
Name: "{autoprograms}\BloodyTube"; Filename: "{app}\bin\BloodyTube.exe"; AppUserModelID: "{#AppId}"
Name: "{autodesktop}\BloodyTube"; Filename: "{app}\bin\BloodyTube.exe"; AppUserModelID: "{#AppId}"; Tasks: desktop

[Run]
Filename: "{app}\bin\BloodyTube.exe"; Description: "{cm:LaunchProgram,BloodyTube}"; Flags: nowait postinstall skipifsilent
