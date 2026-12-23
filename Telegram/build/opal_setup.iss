; Inno Setup script for Opal, an unofficial Telegram Desktop fork.
;
; Build it after a Release build of the Telegram target:
;   ISCC.exe Telegram\build\opal_setup.iss
; The installer is written to out\Release\OpalSetup-x64-<version>.exe.
;
; Opal installs into its own folder and keeps its data there, so it never
; touches an installed Telegram Desktop or its tdata.

#define MyAppName "Opal"
#define MyAppVersion "1.3.3"
#define MyAppPublisher "Opal contributors"
#define MyAppURL "https://github.com/icdmkg2/opal-desktop"
#define MyAppExeName "Opal.exe"
#define MyAppId "9E2B7C41-5D3A-4F86-A1C7-0B8E6F2D4A93"
#define ReleasePath SourcePath + "..\..\out\Release"
#define ModulesFolder "modules\x64"
#define StartShortcut "{group}\Opal"
#define LegacyStartShortcut "{userprograms}\Opal"
#define StartupShortcut "{userstartup}\Opal"
#define DesktopShortcut "{userdesktop}\Opal"
#define InstallOptionsFile "opal-install.ini"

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
ShowLanguageDialog=yes
PrivilegesRequired=lowest
VersionInfoVersion={#MyAppVersion}.0
VersionInfoProductName={#MyAppName}
CloseApplications=force
DisableDirPage=no
DisableProgramGroupPage=yes
DisableWelcomePage=no
DisableReadyPage=yes
UsePreviousTasks=no
WizardStyle=modern dynamic
WizardSizePercent=118,128
RestartApplications=no
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"
Name: "russian"; MessagesFile: "compiler:Languages\Russian.isl"

[Messages]
english.WelcomeLabel1=Welcome to Opal
russian.WelcomeLabel1=Добро пожаловать в Opal
english.WelcomeLabel2=Install Opal {#MyAppVersion} for Windows.
russian.WelcomeLabel2=Установка Opal {#MyAppVersion} для Windows.
english.WizardSelectTasks=Make Opal easier to open
russian.WizardSelectTasks=Быстрый доступ к Opal
english.SelectTasksDesc=Choose how to open Opal from Windows.
russian.SelectTasksDesc=Выберите, как открывать Opal в Windows.
english.FinishedHeadingLabel=Opal is ready
russian.FinishedHeadingLabel=Opal готов к работе
english.FinishedLabel=Opal has been installed.
russian.FinishedLabel=Приложение Opal установлено.
english.FinishedLabelNoIcons=Opal has been installed.
russian.FinishedLabelNoIcons=Приложение Opal установлено.

[CustomMessages]
english.StartupOption=Launch Opal when I sign in to Windows
russian.StartupOption=Запускать Opal при входе в Windows
english.StartOption=Add an Opal shortcut to the Start menu
russian.StartOption=Добавить ярлык Opal в меню «Пуск»
english.TaskbarOption=Show me how to pin Opal to the taskbar
russian.TaskbarOption=Показать, как закрепить Opal на панели задач
english.DesktopOption=Add an Opal shortcut to the desktop
russian.DesktopOption=Добавить ярлык Opal на рабочий стол
english.StartNote=With a Start menu shortcut, Opal can use Windows notifications.
russian.StartNote=Ярлык в меню «Пуск» позволяет Opal использовать уведомления Windows.
english.PinInstructions=Leave “Launch Opal” selected and click Finish. When Opal opens, right-click its taskbar icon and choose “Pin to taskbar”.
russian.PinInstructions=Оставьте флажок «Запустить Opal» и нажмите «Завершить». Когда Opal откроется, нажмите правой кнопкой мыши на его значок на панели задач и выберите «Закрепить на панели задач».
english.LaunchOpal=Launch Opal
russian.LaunchOpal=Запустить Opal

[Tasks]
Name: "startup"; Description: "{cm:StartupOption}"; Flags: unchecked
Name: "startmenu"; Description: "{cm:StartOption}"
Name: "taskbarhelp"; Description: "{cm:TaskbarOption}"; Flags: unchecked
Name: "desktopicon"; Description: "{cm:DesktopOption}"; Flags: unchecked

[Files]
Source: "..\Resources\art\opal_setup_banner.png"; Flags: dontcopy
Source: "{#ReleasePath}\{#MyAppExeName}"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#ReleasePath}\{#ModulesFolder}\TelegramWidgetHelper.exe"; DestDir: "{app}\{#ModulesFolder}"; Flags: ignoreversion skipifsourcedoesntexist
Source: "{#ReleasePath}\{#ModulesFolder}\d3d\d3dcompiler_47.dll"; DestDir: "{app}\{#ModulesFolder}\d3d"; Flags: ignoreversion skipifsourcedoesntexist

[InstallDelete]
; Opal 1.0 was Telegram.exe; later versions are Opal.exe.
Type: files; Name: "{app}\Telegram.exe"; Check: IsLegacyInstall

[Icons]
Name: "{#StartShortcut}"; Filename: "{app}\{#MyAppExeName}"; WorkingDir: "{app}"; AppUserModelID: "Opal.OpalDesktop"; AppUserModelToastActivatorCLSID: "2A72F4FB-193D-4E51-9056-B382CE66A8B5"; Check: CreateStartMenuShortcut
Name: "{#DesktopShortcut}"; Filename: "{app}\{#MyAppExeName}"; WorkingDir: "{app}"; AppUserModelID: "Opal.OpalDesktop"; Check: CreateDesktopShortcut
Name: "{#StartupShortcut}"; Filename: "{app}\{#MyAppExeName}"; WorkingDir: "{app}"; Parameters: "{code:StartupLaunchArgs}"; Flags: preventpinning; Check: CreateStartupShortcut

[INI]
Filename: "{app}\{#InstallOptionsFile}"; Section: "Integration"; Key: "StartMenuShortcut"; String: "{code:StartMenuPreference}"; Check: WriteIntegrationSettings

[Run]
; Silent updates launch directly after successful installation.
Filename: "{app}\{#MyAppExeName}"; Parameters: "{code:UpdateLaunchArgs}"; WorkingDir: "{app}"; Flags: nowait skipifnotsilent runasoriginaluser
Filename: "{app}\{#MyAppExeName}"; Description: "{cm:LaunchOpal}"; Parameters: "{code:UpdateLaunchArgs}"; WorkingDir: "{app}"; Flags: nowait postinstall skipifsilent

[UninstallDelete]
Type: files; Name: "{app}\{#InstallOptionsFile}"
Type: files; Name: "{app}\log*.txt"
Type: filesandordirs; Name: "{app}\DebugLogs"
Type: filesandordirs; Name: "{app}\tdata"
Type: filesandordirs; Name: "{app}\tcache"
Type: filesandordirs; Name: "{app}\tdumps"
Type: filesandordirs; Name: "{app}\modules"
Type: dirifempty; Name: "{app}"

[Code]
var
  OptionsDir: String;
  ExistingInstall, LegacyInstall: Boolean;
  ReplaceLegacyStart, ReplaceLegacyDesktop, ReplaceLegacyStartup: Boolean;

function ShortcutTarget(LinkName: String): String;
var
  Shell, Shortcut: Variant;
begin
  Result := '';
  LinkName := ExpandConstant(LinkName) + '.lnk';
  if not FileExists(LinkName) then
    Exit;
  try
    Shell := CreateOleObject('WScript.Shell');
    Shortcut := Shell.CreateShortcut(LinkName);
    Result := Shortcut.TargetPath;
  except
    Log('Could not inspect ' + LinkName + ': ' + GetExceptionMessage);
  end;
end;

function GetLongPathName(ShortPath: String; LongPath: String; BufferSize: Cardinal): Cardinal;
  external 'GetLongPathNameW@kernel32.dll stdcall';

function LongDirectory(Dir: String): String;
var
  Buffer: String;
  Count: Cardinal;
begin
  Result := Dir;
  SetLength(Buffer, 32768);
  Count := GetLongPathName(Dir, Buffer, Length(Buffer));
  if (Count > 0) and (Count < Length(Buffer)) then
    Result := Copy(Buffer, 1, Count);
end;

function MatchesExecutable(Target, InstallDir, ExeName: String): Boolean;
begin
  Result := (CompareText(ExtractFileName(Target), ExeName) = 0)
    and (CompareText(LongDirectory(ExtractFileDir(Target)), LongDirectory(InstallDir)) = 0);
end;

function ShortcutMatches(LinkName, InstallDir: String; AllowLegacy: Boolean): Boolean;
var
  Target: String;
begin
  Target := ShortcutTarget(LinkName);
  Result := MatchesExecutable(Target, InstallDir, '{#MyAppExeName}')
    or (AllowLegacy and MatchesExecutable(Target, InstallDir, 'Telegram.exe'));
end;

function CanWriteShortcut(LinkName: String): Boolean;
begin
  Result := not FileExists(ExpandConstant(LinkName) + '.lnk')
    or ShortcutMatches(LinkName, ExpandConstant('{app}'), LegacyInstall);
end;

function CreateStartMenuShortcut: Boolean;
begin
  if WizardSilent then
    Result := not ExistingInstall or ReplaceLegacyStart
  else
    Result := WizardIsTaskSelected('startmenu');
  Result := Result and CanWriteShortcut('{#StartShortcut}');
end;

function CreateDesktopShortcut: Boolean;
begin
  if WizardSilent then
    Result := ReplaceLegacyDesktop
  else
    Result := WizardIsTaskSelected('desktopicon');
  Result := Result and CanWriteShortcut('{#DesktopShortcut}');
end;

function CreateStartupShortcut: Boolean;
begin
  if WizardSilent then
    Result := ReplaceLegacyStartup
  else
    Result := WizardIsTaskSelected('startup');
  Result := Result and CanWriteShortcut('{#StartupShortcut}')
    and not MatchesExecutable(ShortcutTarget('{#StartupShortcut}'),
      ExpandConstant('{app}'), '{#MyAppExeName}');
end;

function WriteIntegrationSettings: Boolean;
begin
  Result := not WizardSilent or not ExistingInstall;
end;

function StartMenuPreference(Param: String): String;
begin
  if CreateStartMenuShortcut then
    Result := '1'
  else
    Result := '0';
end;

function IsLegacyDirectory(InstallDir: String): Boolean;
begin
  Result := (WizardForm.PrevAppDir <> '')
    and (CompareText(LongDirectory(WizardForm.PrevAppDir), LongDirectory(InstallDir)) = 0)
    and FileExists(AddBackslash(InstallDir) + 'Telegram.exe');
end;

function IsLegacyInstall: Boolean;
begin
  Result := LegacyInstall;
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
var
  InstallDir: String;
begin
  InstallDir := ExpandConstant('{app}');
  LegacyInstall := IsLegacyDirectory(InstallDir);
  ExistingInstall := LegacyInstall
    or FileExists(ExpandConstant('{app}\{#MyAppExeName}'))
    or FileExists(ExpandConstant('{app}\{#InstallOptionsFile}'));
  ReplaceLegacyStart := LegacyInstall
    and MatchesExecutable(ShortcutTarget('{#StartShortcut}'), InstallDir, 'Telegram.exe');
  ReplaceLegacyDesktop := LegacyInstall
    and MatchesExecutable(ShortcutTarget('{#DesktopShortcut}'), InstallDir, 'Telegram.exe');
  ReplaceLegacyStartup := LegacyInstall
    and MatchesExecutable(ShortcutTarget('{#StartupShortcut}'), InstallDir, 'Telegram.exe');
  Result := '';
end;

procedure InitializeWizard;
var
  Banner, Margin, ContentWidth: Integer;
  StartNote: TNewStaticText;
  BannerImage: TBitmapImage;
begin
  if WizardSilent then
    Exit;

  Banner := ScaleY(94);
  Margin := WizardForm.InnerNotebook.Left;
  ContentWidth := WizardForm.ClientWidth - 2 * Margin;

  ExtractTemporaryFile('opal_setup_banner.png');
  BannerImage := TBitmapImage.Create(WizardForm);
  BannerImage.Parent := WizardForm;
  BannerImage.SetBounds(0, 0, WizardForm.ClientWidth, Banner);
  BannerImage.Anchors := [akLeft, akTop, akRight];
  BannerImage.Stretch := True;
  BannerImage.Center := False;
  BannerImage.PngImage.LoadFromFile(ExpandConstant('{tmp}\opal_setup_banner.png'));

  with WizardForm do
  begin
    WizardBitmapImage.Hide;
    WizardBitmapImage2.Hide;
    WizardSmallBitmapImage.Hide;
    IncTopDecHeight(OuterNotebook, Banner);
    PageNameLabel.SetBounds(Margin, ScaleY(8), ContentWidth, ScaleY(23));
    PageNameLabel.Font.Size := 12;
    PageDescriptionLabel.SetBounds(Margin, ScaleY(33), ContentWidth, ScaleY(24));

    WelcomeLabel1.Left := Margin;
    WelcomeLabel1.Width := ContentWidth;
    AdjustLabelHeight(WelcomeLabel1);
    WelcomeLabel2.Left := Margin;
    WelcomeLabel2.Width := ContentWidth;
    WelcomeLabel2.Top := WelcomeLabel1.Top + WelcomeLabel1.Height;

    FinishedHeadingLabel.Left := Margin;
    FinishedHeadingLabel.Width := ContentWidth;
    AdjustLabelHeight(FinishedHeadingLabel);
    FinishedLabel.Left := Margin;
    FinishedLabel.Width := ContentWidth;
    FinishedLabel.Top := FinishedHeadingLabel.Top + FinishedHeadingLabel.Height;
    RunList.Left := Margin;
    RunList.Width := ContentWidth;
    YesRadio.Left := Margin;
    YesRadio.Width := ContentWidth;
    NoRadio.Left := Margin;
    NoRadio.Width := ContentWidth;
    SelectTasksLabel.Hide;
    TasksList.Top := 0;
    TasksList.MinItemHeight := ScaleY(29);
  end;

  StartNote := TNewStaticText.Create(WizardForm);
  StartNote.Parent := WizardForm.SelectTasksPage;
  StartNote.SetBounds(0, WizardForm.TasksList.Top + ScaleY(124), ContentWidth, 0);
  StartNote.AutoSize := False;
  StartNote.WordWrap := True;
  StartNote.Caption := CustomMessage('StartNote');
  WizardForm.AdjustLabelHeight(StartNote);
  WizardForm.TasksList.Height := StartNote.Top - WizardForm.TasksList.Top;
end;

procedure SetTaskDefault(TaskName: String; Selected: Boolean);
begin
  if not Selected then
    TaskName := '!' + TaskName;
  WizardSelectTasks(TaskName);
end;

procedure SetIntegrationDefaults(InstallDir: String);
var
  IsLegacy: Boolean;
begin
  if (CompareText(OptionsDir, InstallDir) = 0)
    or (ExpandConstant('{param:TASKS|}') <> '')
    or (ExpandConstant('{param:MERGETASKS|}') <> '')
    or (ExpandConstant('{param:LOADINF|}') <> '') then
    Exit;
  OptionsDir := InstallDir;
  IsLegacy := IsLegacyDirectory(InstallDir);
  SetTaskDefault('startup', ShortcutMatches('{#StartupShortcut}', InstallDir, IsLegacy));
  SetTaskDefault('startmenu', ShortcutMatches('{#StartShortcut}', InstallDir, IsLegacy)
    or ShortcutMatches('{#LegacyStartShortcut}', InstallDir, IsLegacy)
    or (not IsLegacy and not FileExists(AddBackslash(InstallDir) + '{#MyAppExeName}')));
  SetTaskDefault('desktopicon', ShortcutMatches('{#DesktopShortcut}', InstallDir, IsLegacy));
end;

procedure CurPageChanged(CurPageID: Integer);
begin
  if WizardSilent then
    Exit;
  if CurPageID = wpSelectTasks then
  begin
    SetIntegrationDefaults(WizardDirValue);
    WizardForm.NextButton.Caption := SetupMessage(msgButtonInstall);
  end;
  if (CurPageID = wpFinished) and WizardIsTaskSelected('taskbarhelp')
    and WizardForm.RunList.Visible then
  begin
    WizardForm.FinishedLabel.Caption := CustomMessage('PinInstructions');
    WizardForm.AdjustLabelHeight(WizardForm.FinishedLabel);
    WizardForm.IncTopDecHeight(WizardForm.RunList,
      WizardForm.FinishedLabel.Top + WizardForm.FinishedLabel.Height + ScaleY(12)
        - WizardForm.RunList.Top);
  end;
end;

procedure RemoveShortcut(LinkName: String; AllowLegacy: Boolean);
var
  FileName: String;
begin
  if not ShortcutMatches(LinkName, ExpandConstant('{app}'), AllowLegacy) then
    Exit;
  FileName := ExpandConstant(LinkName) + '.lnk';
  if not DeleteFile(FileName) then
    Log('Could not remove ' + FileName);
end;

procedure RemoveLegacyUninstallShortcuts;
var
  Links: TFindRec;
  GroupDir, LinkName, Target: String;
begin
  GroupDir := AddBackslash(ExpandConstant('{group}'));
  if not FindFirst(GroupDir + '*.lnk', Links) then
    Exit;
  try
    repeat
      LinkName := GroupDir + ChangeFileExt(Links.Name, '');
      Target := ShortcutTarget(LinkName);
      if (CompareText(Copy(ExtractFileName(Target), 1, 5), 'unins') = 0)
        and MatchesExecutable(Target, ExpandConstant('{app}'), ExtractFileName(Target)) then
        DeleteFile(GroupDir + Links.Name);
    until not FindNext(Links);
  finally
    FindClose(Links);
  end;
end;

procedure CurStepChanged(CurStep: TSetupStep);
begin
  if (CurStep <> ssPostInstall) or WizardSilent then
    Exit;
  if not WizardIsTaskSelected('startup') then
    RemoveShortcut('{#StartupShortcut}', LegacyInstall);
  if not WizardIsTaskSelected('startmenu') then
  begin
    RemoveShortcut('{#StartShortcut}', LegacyInstall);
    RemoveLegacyUninstallShortcuts;
    RemoveDir(ExpandConstant('{group}'));
  end;
  if not WizardIsTaskSelected('startmenu')
    or ShortcutMatches('{#StartShortcut}', ExpandConstant('{app}'), False) then
    RemoveShortcut('{#LegacyStartShortcut}', LegacyInstall);
  if not WizardIsTaskSelected('desktopicon') then
    RemoveShortcut('{#DesktopShortcut}', LegacyInstall);
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
begin
  if CurUninstallStep = usUninstall then
  begin
    RemoveShortcut('{#StartupShortcut}', False);
    RemoveShortcut('{#LegacyStartShortcut}', False);
  end;
end;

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

function StartupLaunchArgs(Param: String): String;
var
  ProfileArgs: String;
begin
  ProfileArgs := UpdateLaunchArgs(Param);
  Result := '-autostart';
  if ProfileArgs <> '' then
    Result := Result + ' ' + ProfileArgs;
end;
