; Kachi Wars (Unreal Engine 5.9) — Full Windows Installer with Interactive Install Path Browser
; Built with Inno Setup 6 (ISCC.exe) via Tools\Build_Windows_Installer.ps1

#ifndef AppVersion
  #define AppVersion "1.1.0"
#endif
#ifndef SourceDir
  #define SourceDir "..\Builds\Windows"
#endif
#ifndef OutputDir
  #define OutputDir "..\Builds"
#endif
#ifndef OutputBaseName
  #define OutputBaseName "KachiWars_Setup_v1.1.0"
#endif

[Setup]
AppId={{8D6B4F92-4E2A-4D71-9E55-18C7A6B29F40}
AppName=Kachi Wars — PC Worth MOBA Arena
AppVerName=Kachi Wars v{#AppVersion}
AppVersion={#AppVersion}
AppPublisher=PC Worth
AppPublisherURL=https://github.com/jawogonzaga0-commits/KachiWarsUE
AppSupportURL=https://github.com/jawogonzaga0-commits/KachiWarsUE/releases
AppUpdatesURL=https://github.com/jawogonzaga0-commits/KachiWarsUE/releases
; Default to user-local Programs folder so built-in GitHub OTA Auto-Updater can patch files silently without UAC prompts;
; users can still browse to ANY drive or folder (e.g. D:\Games\Kachi Wars or C:\Program Files\Kachi Wars)!
DefaultDirName={autopf}\Kachi Wars
DefaultGroupName=Kachi Wars
DisableDirPage=no
DisableProgramGroupPage=auto
DirExistsWarning=auto
AllowNoIcons=yes
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputDir={#OutputDir}
OutputBaseFilename={#OutputBaseName}
Compression=lzma2/fast
SolidCompression=no
DiskSpanning=no
WizardStyle=modern
; upgrading over a running game: close it first (the installer asks)
CloseApplications=yes
RestartApplications=no
ChangesEnvironment=no
UninstallDisplayName=Kachi Wars — PC Worth MOBA Arena (v{#AppVersion})
UninstallDisplayIcon={app}\KachiWars.exe
#ifdef SetupIconPath
SetupIconFile={#SetupIconPath}
#endif
#ifdef LicenseFilePath
InfoBeforeFile={#LicenseFilePath}
#endif

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "Create a &Desktop shortcut for Kachi Wars"; GroupDescription: "Additional shortcuts:"
Name: "startmenuicon"; Description: "Create a &Start Menu folder for Kachi Wars"; GroupDescription: "Additional shortcuts:"

[Files]
; .pak / .ucas / .utoc are already Oodle-compressed by UE — store them as they are (fast build and install)
Source: "{#SourceDir}\*.pak"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs nocompression
Source: "{#SourceDir}\*.ucas"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs nocompression
Source: "{#SourceDir}\*.utoc"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs nocompression
Source: "{#SourceDir}\*"; Excludes: "*.pak,*.ucas,*.utoc,KachiWarsUE\Saved\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{autodesktop}\Kachi Wars"; Filename: "{app}\KachiWars.exe"; WorkingDir: "{app}"; Comment: "Launch Kachi Wars — PC Worth MOBA Arena (with GitHub OTA Auto-Update)"; Tasks: desktopicon
Name: "{group}\Kachi Wars"; Filename: "{app}\KachiWars.exe"; WorkingDir: "{app}"; Comment: "Launch Kachi Wars — PC Worth MOBA Arena"; Tasks: startmenuicon
Name: "{group}\LAN & OTA Guide"; Filename: "{app}\README_LAN.txt"; Tasks: startmenuicon
Name: "{group}\Uninstall Kachi Wars"; Filename: "{uninstallexe}"; Tasks: startmenuicon

[Run]
Filename: "{app}\KachiWars.exe"; Description: "Launch Kachi Wars now"; Flags: nowait postinstall skipifsilent

[UninstallDelete]
Type: filesandordirs; Name: "{app}\KachiWarsUE\Saved\OTA"
Type: filesandordirs; Name: "{app}\KachiWarsUE\Saved\Logs"
Type: filesandordirs; Name: "{app}\KachiWarsUE\Saved\Crashes"
