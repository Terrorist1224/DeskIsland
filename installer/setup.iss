#include "..\.tmp\build\version.iss"
#define AppGuid "{9FE9F0C7-F638-46EE-BB99-784591083452}"

[Setup]
AppId={{9FE9F0C7-F638-46EE-BB99-784591083452}
AppName=桌屿 DeskIsland 原生版
AppVersion={#AppVersion}
VersionInfoVersion={#AppVersion}.0
VersionInfoProductVersion={#AppVersion}.0
VersionInfoProductTextVersion={#AppVersion}
DefaultDirName={autopf}\DeskIsland
DisableDirPage=no
AppendDefaultDirName=yes
UsePreviousAppDir=yes
PrivilegesRequired=lowest
SetupArchitecture=x64
AppMutex=Local\DeskIslandNative
OutputDir=..\.tmp\packaging\output
OutputBaseFilename=DeskIsland-{#AppVersion}-Setup
SetupIconFile=..\.tmp\build\DeskIsland.ico
UninstallDisplayIcon={app}\DeskIsland.exe
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
RestartApplications=no

[Languages]
Name: "chinesesimp"; MessagesFile: "compiler:Languages\ChineseSimplified.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"

[Icons]
Name: "{userdesktop}\桌屿 DeskIsland"; Filename: "{app}\DeskIsland.exe"; WorkingDir: "{app}"; Tasks: desktopicon
Name: "{userprograms}\桌屿 DeskIsland"; Filename: "{app}\DeskIsland.exe"; WorkingDir: "{app}"

[Dirs]
Name: "{app}\data"; Flags: uninsneveruninstall

[Files]
Source: "..\.tmp\build\Release\DeskIsland.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\.tmp\build\DeskIsland.ico"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\LICENSE"; DestDir: "{app}"
Source: "..\THIRD_PARTY_NOTICES.md"; DestDir: "{app}"
Source: "..\third_party\micula\LICENSE"; DestDir: "{app}\third_party\micula"

[Code]
var PreviousDirectory: String;

procedure InitializeWizard;
begin
  if RegQueryStringValue(HKCU, 'Software\Microsoft\Windows\CurrentVersion\Uninstall\{#AppGuid}_is1',
                         'InstallLocation', PreviousDirectory) and (PreviousDirectory <> '') then
  begin
    PreviousDirectory := RemoveBackslashUnlessRoot(PreviousDirectory);
    WizardForm.DirEdit.Text := PreviousDirectory;
    WizardForm.DirEdit.Enabled := False;
    WizardForm.DirBrowseButton.Enabled := False;
    WizardForm.SelectDirLabel.Caption := '将在原目录升级，保留已有配置。';
  end;
end;

function FreshDirectoryAllowed(const Folder: String): Boolean;
var Item: TFindRec;
begin
  Result := True;
  if FindFirst(AddBackslash(Folder) + '*', Item) then
  try
    repeat
      if (Item.Name <> '.') and (Item.Name <> '..') and
         (CompareText(Item.Name, 'data') <> 0) and (CompareText(Item.Name, '.tmp') <> 0) and
         (CompareText(Item.Name, 'data-legacy-1.6.4') <> 0) then
      begin
        Result := False;
        Exit;
      end;
    until not FindNext(Item);
  finally
    FindClose(Item);
  end;
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
var
  Folder, DataDir, TempDir, Probe: String;
  ExistingVersion, IncomingVersion: Int64;
begin
  Folder := RemoveBackslashUnlessRoot(ExpandConstant('{app}'));
  DataDir := AddBackslash(Folder) + 'data';
  TempDir := AddBackslash(Folder) + '.tmp\save';
  Result := '请选择独立的空目录，不要覆盖旧版桌屿或其他软件。';
  if (ExtractFileName(Folder) = '') or DirExists(AddBackslash(Folder) + 'resources\app') or
     FileExists(AddBackslash(Folder) + 'resources\app.asar') then Exit;
  if (PreviousDirectory = '') and not FreshDirectoryAllowed(Folder) then Exit;
  if (PreviousDirectory <> '') and (CompareText(Folder, PreviousDirectory) <> 0) then Exit;
  Result := '已安装更高版本，无法降级。';
  if GetPackedVersion(AddBackslash(Folder) + 'DeskIsland.exe', ExistingVersion) and
     StrToVersion('{#AppVersion}.0', IncomingVersion) then
    if ComparePackedVersion(ExistingVersion, IncomingVersion) > 0 then Exit;
  Result := '安装路径过长，请改用较短的路径以便保存配置及备份。';
  if Length(DataDir + '\deskisland.json.{00000000-0000-0000-0000-000000000000}.bak') >= 260 then Exit;
  Result := '无法写入安装目录，请选择当前账号可写的路径。';
  if not ForceDirectories(DataDir) or not ForceDirectories(TempDir) then Exit;
  Probe := GenerateUniqueName(AddBackslash(TempDir), '.tmp');
  if (Probe = '') or not SaveStringToFile(Probe, 'DeskIsland', False) then Exit;
  if not DeleteFile(Probe) then Exit;
  Result := '';
end;

// An upgrade can also encounter the desktop link created manually for 1.0.0.
procedure CurStepChanged(CurStep: TSetupStep);
var
  LinkPath: String;
  Shell, Shortcut: Variant;
begin
  if CurStep <> ssPostInstall then Exit;
  if WizardIsTaskSelected('desktopicon') then Exit;
  LinkPath := ExpandConstant('{userdesktop}\桌屿 DeskIsland.lnk');
  if not FileExists(LinkPath) then Exit;
  Shell := CreateOleObject('WScript.Shell');
  Shortcut := Shell.CreateShortcut(LinkPath);
  if CompareText(Shortcut.TargetPath, ExpandConstant('{app}\DeskIsland.exe')) = 0 then
    DeleteFile(LinkPath);
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
var
  Key, Command: String;
begin
  if CurUninstallStep <> usPostUninstall then Exit;
  Key := 'Software\Microsoft\Windows\CurrentVersion\Run';
  if RegQueryStringValue(HKCU, Key, 'DeskIslandNative', Command) then
    if CompareText(Command, ExpandConstant('"{app}\DeskIsland.exe" --tray')) = 0 then
      RegDeleteValue(HKCU, Key, 'DeskIslandNative');
end;
