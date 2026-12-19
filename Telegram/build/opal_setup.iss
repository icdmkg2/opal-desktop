; Inno Setup script for Opal, an unofficial Telegram Desktop fork.
;
; Build it after a Release build of the Telegram target:
;   ISCC.exe Telegram\build\opal_setup.iss
; The installer is written to out\Release\OpalSetup-x64-<version>.exe.
;
; Opal installs into its own folder and keeps its data there, so it never
; touches an installed Telegram Desktop or its tdata.

#define MyAppShortName "Opal"
#define MyAppName "Opal"
#define MyAppVersion "1.3.2"
#define MyAppPublisher "Opal contributors"
#define MyAppURL "https://github.com/icdmkg2/opal-desktop"
#define MyAppExeName "Opal.exe"
#define MyAppId "9E2B7C41-5D3A-4F86-A1C7-0B8E6F2D4A93"
#define ReleasePath SourcePath + "..\..\out\Release"
#define ModulesFolder "modules\x64"

[Setup]
AppId={{{#MyAppId}}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppVerName={#MyAppName} {#MyAppVersion}
AppPublisher={#MyAppPublisher}
AppPublisherURL={#MyAppURL}
AppSupportURL={#MyAppURL}/issues
AppUpdatesURL={#MyAppURL}/releases
DefaultDirName={userappdata}\{#MyAppName}
DefaultGroupName={#MyAppName}
AllowNoIcons=yes
OutputDir={#ReleasePath}
OutputBaseFilename=OpalSetup-x64-{#MyAppVersion}
SetupIconFile={#SourcePath}..\Resources\art\icon256.ico
UninstallDisplayName={#MyAppName}
UninstallDisplayIcon={app}\{#MyAppExeName}
LicenseFile={#SourcePath}..\..\LICENSE
Compression=lzma2/max
SolidCompression=yes
DisableStartupPrompt=yes
ShowLanguageDialog=no
PrivilegesRequired=lowest
VersionInfoVersion={#MyAppVersion}.0
VersionInfoProductName={#MyAppName}
CloseApplications=force
DisableDirPage=no
DisableProgramGroupPage=yes
DisableWelcomePage=no
WizardStyle=modern dynamic
WizardImageFile=..\Resources\art\opal_setup_wizard.png
WizardSmallImageFile=..\Resources\art\logo_256_no_margin.png
RestartApplications=no
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"
Name: "russian"; MessagesFile: "compiler:Languages\Russian.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"

[Files]
Source: "{#ReleasePath}\{#MyAppExeName}"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#ReleasePath}\{#ModulesFolder}\TelegramWidgetHelper.exe"; DestDir: "{app}\{#ModulesFolder}"; Flags: ignoreversion skipifsourcedoesntexist
Source: "{#ReleasePath}\{#ModulesFolder}\d3d\d3dcompiler_47.dll"; DestDir: "{app}\{#ModulesFolder}\d3d"; Flags: ignoreversion skipifsourcedoesntexist

[InstallDelete]
; Opal 1.0 was Telegram.exe; later versions are Opal.exe.
Type: files; Name: "{app}\Telegram.exe"

[Icons]
Name: "{group}\{#MyAppShortName}"; Filename: "{app}\{#MyAppExeName}"; AppUserModelID: "Opal.OpalDesktop"; AppUserModelToastActivatorCLSID: "2A72F4FB-193D-4E51-9056-B382CE66A8B5"
Name: "{group}\{cm:UninstallProgram,{#MyAppShortName}}"; Filename: "{uninstallexe}"
Name: "{userdesktop}\{#MyAppShortName}"; Filename: "{app}\{#MyAppExeName}"; Tasks: desktopicon

[Run]
; Silent updates launch directly after successful installation.
Filename: "{app}\{#MyAppExeName}"; Parameters: "{code:UpdateLaunchArgs}"; WorkingDir: "{app}"; Flags: nowait skipifnotsilent runasoriginaluser
Filename: "{app}\{#MyAppExeName}"; Description: "{cm:LaunchProgram,{#MyAppShortName}}"; WorkingDir: "{app}"; Flags: nowait postinstall skipifsilent

[UninstallDelete]
Type: files; Name: "{app}\log*.txt"
Type: filesandordirs; Name: "{app}\DebugLogs"
Type: filesandordirs; Name: "{app}\tdata"
Type: filesandordirs; Name: "{app}\tcache"
Type: filesandordirs; Name: "{app}\tdumps"
Type: filesandordirs; Name: "{app}\modules"
Type: dirifempty; Name: "{app}"

[Code]
function UpdateLaunchArgs(Param: String): String;
var
  ProfileDir: String;
begin
  ProfileDir := ExpandConstant('{param:OPALWORKDIR|}');
  if ProfileDir = '' then
    Result := ''
  else
    Result := '-workdir ' + AddQuotes(ProfileDir);
end;
