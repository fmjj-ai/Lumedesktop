#define RemakeName "OrbitDesk"
#define RemakeAppId "OrbitDesk.Native.Settings"

#if FileExists(RemakeBin + "\notification-identity\Lume.NotificationIdentity.msix")
  #ifndef NotificationIdentityPackageSha256
    #error Signed notification identity must have its verified hash
  #endif
  #if Len(NotificationIdentityPackageSha256) != 64
    #error Invalid notification identity package hash
  #endif
  #define SignedNotificationIdentity
#endif
#ifdef LumeCodeSigning
  #ifndef SignedNotificationIdentity
    #error A signed OrbitDesk installer requires the production notification identity
  #endif
#endif

[Setup]
#ifdef LumeCodeSigning
SignTool=LumeSign
SignedUninstaller=yes
SignedUninstallerDir={#SignedUninstallerDirectory}
SignToolRetryCount=1
#endif
; 沿用原版的安装记录和卸载日志，产品名称、发布者和图标仍属于定制版。
AppId={{8B29B016-65A4-4F35-8F0A-F6D7B9C10101}
UninstallLogMode=append
AppName={#RemakeName}
AppVersion={#RemakeVersion}
AppPublisher={#RemakeName}
SetupMutex=Local\OrbitDesk.Native.Setup.v1,Local\Lume.Remake.Setup.v1
PrivilegesRequired=admin
ArchitecturesAllowed=x64compatible
DefaultDirName={code:DefaultLumeDir}
DisableDirPage=yes
UsePreviousAppDir=yes
UsePreviousTasks=yes
UsePreviousGroup=no
DisableProgramGroupPage=yes
DefaultGroupName={#RemakeName}
CloseApplications=no
RestartApplications=no
UninstallDisplayIcon={app}\LumeShell.exe
SetupIconFile=orbitdesk.ico
WizardStyle=modern
Compression=lzma2
SolidCompression=yes
OutputDir={#RemakeOutput}
OutputBaseFilename=OrbitDeskSetup-{#RemakeVersion}
VersionInfoCompany={#RemakeName}
VersionInfoVersion={#RemakeVersion}
VersionInfoProductVersion={#RemakeVersion}
VersionInfoProductName={#RemakeName}
VersionInfoDescription={#RemakeName} 安装程序

[Languages]
Name: "chinesesimp"; MessagesFile: "installer-languages\ChineseSimplified.isl"

[Dirs]
; Never apply Permissions to the app or to an existing user directory.
Name: "{app}\Data"; Flags: uninsneveruninstall; BeforeInstall: CreateStorageDirectory('Data')
Name: "{app}\Wallpapers"; Flags: uninsneveruninstall; BeforeInstall: CreateStorageDirectory('Wallpapers')

[InstallDelete]
Type: files; Name: "{app}\midnight\LumeMidnight.exe"
Type: files; Name: "{app}\midnight\ORIGIN.txt"
Type: files; Name: "{app}\midnight\midnight.png"
Type: dirifempty; Name: "{app}\midnight"

[Files]
Source: "{#RemakeBin}\licenses\*"; DestDir: "{app}\licenses"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#RemakeBin}\LumeSetupShutdown.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#RemakeBin}\LumeGlass.dll"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#RemakeBin}\LumeGlass.NOTICE"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#RemakeBin}\LumeMusic.NOTICE"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#RemakeBin}\LumeMembershipQR.NOTICE"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#RemakeBin}\LumeIconHost.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#RemakeBin}\LumeMinimizeHost32.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#RemakeBin}\LumeMinimizeHook32.dll"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#RemakeBin}\LumeMinimizeHost64.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#RemakeBin}\LumeMinimizeHook64.dll"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#RemakeBin}\LumeMinimize.NOTICE.md"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#RemakeBin}\LumeMinimize.SOURCES.md"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#RemakeBin}\ui\assets\dock\launchpad.png"; DestDir: "{app}\ui\assets\dock"; Flags: ignoreversion
Source: "{#RemakeBin}\ui\assets\dock\system-tray.png"; DestDir: "{app}\ui\assets\dock"; Flags: ignoreversion
Source: "{#RemakeBin}\ui\assets\dock\control-center.png"; DestDir: "{app}\ui\assets\dock"; Flags: ignoreversion
Source: "{#RemakeBin}\ui\assets\dock\recycle-bin.png"; DestDir: "{app}\ui\assets\dock"; Flags: ignoreversion
Source: "{#RemakeBin}\ui\assets\cursor-previews\lightning-1.png"; DestDir: "{app}\ui\assets\cursor-previews"; Flags: ignoreversion
Source: "{#RemakeBin}\ui\assets\cursor-previews\the-green-and-blue-trailing-neon.png"; DestDir: "{app}\ui\assets\cursor-previews"; Flags: ignoreversion
Source: "{#RemakeBin}\ui\assets\cursor-previews\the-green-glowing-nuclear.png"; DestDir: "{app}\ui\assets\cursor-previews"; Flags: ignoreversion
Source: "{#RemakeBin}\ui\assets\cursor-previews\curvy-chrome.png"; DestDir: "{app}\ui\assets\cursor-previews"; Flags: ignoreversion
Source: "{#RemakeBin}\ui\assets\cursor-previews\bubbles.png"; DestDir: "{app}\ui\assets\cursor-previews"; Flags: ignoreversion
Source: "{#RemakeBin}\ui\assets\cursor-previews\water-5.png"; DestDir: "{app}\ui\assets\cursor-previews"; Flags: ignoreversion
Source: "{#RemakeBin}\ui\assets\cursor-previews\green-gee-indeed.png"; DestDir: "{app}\ui\assets\cursor-previews"; Flags: ignoreversion
Source: "{#RemakeBin}\ui\assets\cursor-previews\purple-glowing.png"; DestDir: "{app}\ui\assets\cursor-previews"; Flags: ignoreversion
Source: "{#RemakeBin}\ui\assets\cursor-previews\hand-drawn-4.png"; DestDir: "{app}\ui\assets\cursor-previews"; Flags: ignoreversion
Source: "{#RemakeBin}\ui\assets\cursor-previews\glowing-rgb.png"; DestDir: "{app}\ui\assets\cursor-previews"; Flags: ignoreversion
Source: "{#RemakeBin}\ui\assets\cursor-previews\obsidian-8jan2016.png"; DestDir: "{app}\ui\assets\cursor-previews"; Flags: ignoreversion
Source: "{#RemakeBin}\ui\assets\cursor-previews\lightning-plasma.png"; DestDir: "{app}\ui\assets\cursor-previews"; Flags: ignoreversion
Source: "{#RemakeBin}\ui\assets\cursor-previews\internal-combustion-animated.png"; DestDir: "{app}\ui\assets\cursor-previews"; Flags: ignoreversion
Source: "{#RemakeBin}\ui\assets\cursor-previews\hacker.png"; DestDir: "{app}\ui\assets\cursor-previews"; Flags: ignoreversion
Source: "{#RemakeBin}\ui\assets\cursor-previews\bold-cartoon-pixel.png"; DestDir: "{app}\ui\assets\cursor-previews"; Flags: ignoreversion
Source: "{#RemakeBin}\ui\assets\cursor-previews\animated-drawn.png"; DestDir: "{app}\ui\assets\cursor-previews"; Flags: ignoreversion
Source: "{#RemakeBin}\ui\assets\cursor-previews\catalog.json"; DestDir: "{app}\ui\assets\cursor-previews"; Flags: ignoreversion
#ifdef LocalDeskPetRuntime
  #ifdef LumeCodeSigning
    #error Local desk pet bundles are for unsigned acceptance builds only
  #endif
Source: "{#RemakeBin}\ui\assets\desk-pet-local\{#LocalDeskPetRuntime}.zip"; DestDir: "{app}\ui\assets\desk-pet-local"; Flags: ignoreversion
Source: "{#RemakeBin}\ui\assets\desk-pet-local\{#LocalDeskPetPreview}.zip"; DestDir: "{app}\ui\assets\desk-pet-local"; Flags: ignoreversion
#endif
#ifdef LocalMidnightRuntime
  #ifdef LumeCodeSigning
    #error Local Midnight bundles are for unsigned acceptance builds only
  #endif
Source: "{#RemakeBin}\ui\assets\desk-pet-local\{#LocalMidnightRuntime}.zip"; DestDir: "{app}\ui\assets\desk-pet-local"; Flags: ignoreversion
Source: "{#RemakeBin}\ui\assets\desk-pet-local\{#LocalMidnightPreview}.zip"; DestDir: "{app}\ui\assets\desk-pet-local"; Flags: ignoreversion
#endif
Source: "{#RemakeBin}\ui\assets\weather\locations.json"; DestDir: "{app}\ui\assets\weather"; Flags: ignoreversion
Source: "{#RemakeBin}\ui\assets\moments\cover.jpg"; DestDir: "{app}\ui\assets\moments"; Flags: ignoreversion
Source: "{#RemakeBin}\ui\assets\notifications\*.png"; DestDir: "{app}\ui\assets\notifications"; Flags: ignoreversion
Source: "{#RemakeBin}\ui\assets\notifications\off-work-squidward.wav"; DestDir: "{app}\ui\assets\notifications"; Flags: ignoreversion
Source: "{#RemakeBin}\ui\assets\fonts\*"; DestDir: "{app}\ui\assets\fonts"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#RemakeBin}\taskbar-runtime\*"; DestDir: "{app}\taskbar-runtime"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#RemakeBin}\wallpaper-runtime\mpv.exe"; DestDir: "{app}\wallpaper-runtime"; Flags: ignoreversion
Source: "{#RemakeBin}\wallpaper-runtime\d3dcompiler_43.dll"; DestDir: "{app}\wallpaper-runtime"; Flags: ignoreversion
Source: "{#RemakeBin}\wallpaper-runtime\lume-mpv-stream.dll"; DestDir: "{app}\wallpaper-runtime"; Flags: ignoreversion
Source: "{#RemakeBin}\wallpaper-runtime\VALIDATION-ONLY.txt"; DestDir: "{app}\wallpaper-runtime"; Flags: ignoreversion

#ifdef SignedNotificationIdentity
Source: "{#RemakeBin}\notification-identity\*"; DestDir: "{app}\notification-identity"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#RemakeBin}\Assets\*.png"; DestDir: "{app}\Assets"; Flags: ignoreversion
#endif
; The silent [Run] entry precedes ssPostInstall. Install the Shell last so its
; identity, registration scripts and external logos are all in place first.
Source: "{#RemakeBin}\LumeShell.exe"; DestDir: "{app}"; Flags: ignoreversion; AfterInstall: PrepareRemakeLaunch

[Tasks]
Name: "desktopicon"; Description: "创建桌面快捷方式"

[UninstallDelete]
Type: files; Name: "{app}\LumeMinimizeHook*.dll.*.old"

[Icons]
Name: "{group}\{#RemakeName}"; Filename: "{app}\LumeShell.exe"; WorkingDir: "{app}"; AppUserModelID: "{#RemakeAppId}"
Name: "{autodesktop}\{#RemakeName}"; Filename: "{app}\LumeShell.exe"; WorkingDir: "{app}"; AppUserModelID: "{#RemakeAppId}"; Tasks: desktopicon

[Run]
Filename: "{app}\LumeShell.exe"; Description: "运行 {#RemakeName}"; Flags: postinstall nowait skipifsilent runasoriginaluser; Check: CanLaunchRemake
Filename: "{app}\LumeShell.exe"; WorkingDir: "{app}"; Flags: nowait skipifnotsilent runasoriginaluser; Check: IsRemakeUpdate

[Code]
const
  RunKey = 'Software\Microsoft\Windows\CurrentVersion\Run';
  ProductUninstallKey = 'Software\Microsoft\Windows\CurrentVersion\Uninstall\{8B29B016-65A4-4F35-8F0A-F6D7B9C10101}_is1';
  StandaloneUninstallKey = 'Software\Microsoft\Windows\CurrentVersion\Uninstall\{BA1791A5-EBE1-4A2B-91A5-FC1846E00120}_is1';

#include "installer_shutdown_common.iss"
#include "installer_notification_identity.iss"

function GetDriveTypeW(Root: String): Integer;
  external 'GetDriveTypeW@kernel32.dll stdcall';

type
  TStorageSecurity = record
    Length: DWORD;
    Descriptor: THandle;
    Inherit: LongBool;
  end;

function StorageAttributes(Path: String): Integer;
  external 'GetFileAttributesW@kernel32.dll stdcall';
function StorageDescriptor(Sddl: String; Revision: DWORD; var Descriptor: THandle; Size: THandle): Boolean;
  external 'ConvertStringSecurityDescriptorToSecurityDescriptorW@advapi32.dll stdcall';
function CreateStorage(Path: String; var Security: TStorageSecurity): Boolean;
  external 'CreateDirectoryW@kernel32.dll stdcall';
function ReleaseStorageDescriptor(Descriptor: THandle): THandle;
  external 'LocalFree@kernel32.dll stdcall';

function SafeStoragePath(const Path: String; var Missing: Boolean): Boolean;
var
  Current, Parent: String;
  Attributes, Error: Integer;
begin
  Result := False;
  Missing := False;
  Current := Path;
  repeat
    Attributes := StorageAttributes(Current);
    if Attributes = -1 then
    begin
      Error := DLLGetLastError;
      { Do not treat access denied or a blocked link as a missing folder. }
      if (Error <> 2) and (Error <> 3) then Exit;
      if Current = Path then Missing := True;
    end
    else if ((Attributes and FILE_ATTRIBUTE_DIRECTORY) = 0) or
            ((Attributes and FILE_ATTRIBUTE_REPARSE_POINT) <> 0) then Exit;
    Parent := ExtractFileDir(Current);
    if (Parent = '') or (Parent = Current) then Break;
    Current := Parent;
  until False;
  Result := True;
end;

const
  { Users: create subdirectories, traverse, read attributes and synchronize on
    this directory only. Each user's children are private to their creator,
    administrators and SYSTEM, even on a broadly writable installation drive. }
  StorageDacl = 'D:P(A;OICI;FA;;;SY)(A;OICI;FA;;;BA)(A;OICIIO;FA;;;CO)(A;;0x1000A4;;;BU)';

procedure CreateStorageDirectory(const Name: String);
var
  Missing: Boolean;
  Path: String;
  Security: TStorageSecurity;
begin
  Path := ExpandConstant('{app}\') + Name;
  if not SafeStoragePath(Path, Missing) or not Missing then Exit;
  Security.Length := SizeOf(Security);
  Security.Inherit := False;
  if not StorageDescriptor(StorageDacl, 1, Security.Descriptor, 0) then
    RaiseException('无法准备 OrbitDesk 数据目录权限：' + Name);
  try
    { An existing directory is never opened for a permissions change. }
    if not CreateStorage(Path, Security) then
      Log('Could not create storage directory with private child permissions: ' + Name +
        ' (Windows error ' + IntToStr(DLLGetLastError) + ')');
  finally
    ReleaseStorageDescriptor(Security.Descriptor);
  end;
end;

function CanUseFreshDir(const Path: String): Boolean;
var
  Entry: TFindRec;
begin
  Result := False;
  if FileExists(Path) then Exit;
  if not DirExists(Path) then
  begin
    Result := True;
    Exit;
  end;
  if not FindFirst(AddBackslash(Path) + '*', Entry) then Exit;
  try
    repeat
      { Uninstall deliberately keeps these two storage directories. A manual
        reinstall may reuse them, but never adopt another non-empty folder. }
      if (Entry.Name <> '.') and (Entry.Name <> '..') then
      begin
        if (CompareText(Entry.Name, 'Data') <> 0) and
           (CompareText(Entry.Name, 'Wallpapers') <> 0) then Exit;
        if ((Entry.Attributes and FILE_ATTRIBUTE_DIRECTORY) = 0) or
           ((Entry.Attributes and FILE_ATTRIBUTE_REPARSE_POINT) <> 0) then Exit;
      end;
    until not FindNext(Entry);
    Result := True;
  finally
    FindClose(Entry);
  end;
end;

function DefaultLumeDir(Param: String): String;
begin
  if GetDriveTypeW('D:\') = 3 then
  begin
    Result := 'D:\lume';
    Exit;
  end;
  Result := ExpandConstant('{localappdata}\Programs\lume');
end;

function ConfirmReplacement(const Target: String): Boolean;
begin
  if WizardSilent then
    Result := ExpandConstant('{param:REPLACELUME|0}') = '1'
  else
    Result := SuppressibleMsgBox('是否用非官方定制版 OrbitDesk 替换 Lume 1.2.0？' + #13#10#13#10 +
      '安装位置：' + Target + #13#10 +
      '将关闭此目录中的 Lume，沿用现有安装记录，保留 Data 和 Wallpapers。' + #13#10 +
      '安装后请通过 OrbitDesk 快捷方式启动。选择“否”不会更改原安装。',
      mbConfirmation, MB_YESNO or MB_DEFBUTTON2, IDNO) = IDYES;
end;

function CheckDestination(const Target: String): String;
var
  Previous, Publisher, Version, ShellVersion: String;
  Updating, Missing: Boolean;
begin
  Result := '';
  Updating := ExpandConstant('{param:LUMEUPDATE|0}') = '1';
  if RegKeyExists(HKLM32, StandaloneUninstallKey) or RegKeyExists(HKLM64, StandaloneUninstallKey) or
     RegKeyExists(HKCU, StandaloneUninstallKey) then
    Result := '检测到独立安装的 OrbitDesk。请先备份其数据并卸载独立版，保留 Lume 原安装。'
  else if RegKeyExists(HKCU, ProductUninstallKey) or RegKeyExists(HKLM64, ProductUninstallKey) then
    Result := '检测到不同安装范围的 Lume，无法原位升级。原安装未更改。'
  else if (Length(Target) <= 3) or not SafeStoragePath(AddBackslash(Target) + 'Data', Missing) or
          not SafeStoragePath(AddBackslash(Target) + 'Wallpapers', Missing) then
    Result := '无法安全访问安装目录下的 Data 或 Wallpapers。请检查目录权限，并确保路径不是链接。'
  else if not RegKeyExists(HKLM32, ProductUninstallKey) then
  begin
    if Updating then
      Result := '未找到要更新的 OrbitDesk 安装。'
    else if (CompareText(Target, DefaultLumeDir('')) <> 0) or not CanUseFreshDir(Target) then
      Result := '新安装仅允许使用默认位置的空目录或只含 Data、Wallpapers 的目录。';
  end
  else if not RegQueryStringValue(HKLM32, ProductUninstallKey, 'Inno Setup: App Path', Previous) or
          (CompareText(RemoveBackslashUnlessRoot(Previous), Target) <> 0) or
          not RegQueryStringValue(HKLM32, ProductUninstallKey, 'Publisher', Publisher) then
    Result := '安装位置与原安装记录不一致，已停止以避免产生第二套程序。'
  else if Publisher <> '{#RemakeName}' then
  begin
    { 只有已登记的正式版可以交接。自动更新不能代替用户确认。 }
    if Updating or (Publisher <> 'Lume') or
       not RegQueryStringValue(HKLM32, ProductUninstallKey, 'DisplayVersion', Version) or
       (Version <> '1.2.0') or not GetVersionNumbersString(AddBackslash(Target) + 'LumeShell.exe', ShellVersion) or
       (ShellVersion <> '1.2.0.0') or not FileExists(AddBackslash(Target) + 'unins000.dat') then
      Result := '仅支持手动替换已安装的 Lume 1.2.0。未更改原安装。'
    else if not ConfirmReplacement(Target) then
      Result := '没有确认替换 Lume，原安装未更改。';
  end;
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
begin
  Result := CheckDestination(RemoveBackslashUnlessRoot(ExpandConstant('{app}')));
  if Result = '' then Result := PrepareLumeInstallation;
end;

procedure RetireLumeShortcut(const Path: String);
var
  Shell, Link: Variant;
  Target, Arguments: String;
begin
  if not FileExists(Path) then Exit;
  try
    Shell := CreateOleObject('WScript.Shell');
    Link := Shell.CreateShortcut(Path);
    Target := Link.TargetPath;
    Arguments := Link.Arguments;
  except
    Log('无法读取快捷方式，已保留：' + Path + ' ' + GetExceptionMessage);
    Exit;
  end;
  if (Arguments <> '') or (CompareText(Target, ExpandConstant('{app}\LumeShell.exe')) <> 0) then Exit;
  if not DeleteFile(Path) then
    SuppressibleMsgBox('无法移除旧快捷方式，请手动删除：' + Path, mbInformation, MB_OK, IDOK);
end;

procedure CurStepChanged(CurStep: TSetupStep);
begin
  if (CurStep <> ssPostInstall) or not CanLaunchRemake then Exit;
  RetireLumeShortcut(ExpandConstant('{autodesktop}\Lume.lnk'));
  RetireLumeShortcut(ExpandConstant('{userdesktop}\Lume.lnk'));
  RetireLumeShortcut(ExpandConstant('{autoprograms}\Lume\Lume.lnk'));
end;

procedure RemoveOwnedLogonTask(const ProductName, Executable: String);
var
  Scheduler, Root, Task, Definition, Actions, ExecAction: Variant;
  TaskName, TaskPath, Arguments: String;
begin
  TaskName := ProductName + ' Startup (' + GetUserNameString + ')';
  try
    Scheduler := CreateOleObject('Schedule.Service');
    Scheduler.Connect();
    Root := Scheduler.GetFolder('\');
    Task := Root.GetTask(TaskName);
    Definition := Task.Definition;
    Actions := Definition.Actions;
    if Actions.Count <> 1 then Exit;
    ExecAction := Actions.Item(1);
    TaskPath := ExecAction.Path;
    Arguments := ExecAction.Arguments;
    if (CompareText(TaskPath, Executable) = 0) and (Arguments = '--tray-only') then
      Root.DeleteTask(TaskName, 0);
  except
    Log('OrbitDesk logon task absent or unavailable. ' + GetExceptionMessage);
  end;
end;

procedure RemoveOwnedStartup(const ProductName, Executable: String);
var
  RunCommand: String;
begin
  if RegQueryStringValue(HKCU64, RunKey, ProductName, RunCommand) and
     (CompareText(RunCommand, '"' + Executable + '" --tray-only') = 0) then
    RegDeleteValue(HKCU64, RunKey, ProductName);
  if RegQueryStringValue(HKCU32, RunKey, ProductName, RunCommand) and
     (CompareText(RunCommand, '"' + Executable + '" --tray-only') = 0) then
    RegDeleteValue(HKCU32, RunKey, ProductName);
  { StartupApproved records contain the user's Windows choice. Preserve them. }
  RemoveOwnedLogonTask(ProductName, Executable);
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
var
  Executable: String;
  ResultCode: Integer;
begin
  if CurUninstallStep <> usUninstall then Exit;
  if (not Exec(ExpandConstant('{app}\LumeSetupShutdown.exe'),
    '--directory "' + ExpandConstant('{app}\.') + '"',
    ExpandConstant('{app}'), SW_HIDE, ewWaitUntilTerminated, ResultCode)) or
    ((ResultCode <> 0) and (ResultCode <> 10)) then
    RaiseException('无法关闭 OrbitDesk，请退出后重新卸载。');
  RemoveInstalledNotificationIdentity;
  Executable := ExpandConstant('{app}\LumeShell.exe');
  RemoveOwnedStartup('OrbitDesk', Executable);
  RemoveOwnedStartup('Lume', Executable);
end;
