#ifndef SourceDir
#error SourceDir must be supplied by Package-Desktop.ps1
#endif
#ifndef OutputDir
#error OutputDir must be supplied by Package-Desktop.ps1
#endif
#ifndef OutputBaseFilename
#define OutputBaseFilename "OrbitDesk-1.2.0-x64"
#endif
#ifndef IconFile
#error IconFile must be supplied by Package-Desktop.ps1
#endif
#ifndef ShutdownHelperFile
#error ShutdownHelperFile must be supplied by Package-Desktop.ps1
#endif
#ifndef UiIntegrityChecksFile
#error UiIntegrityChecksFile must be supplied by Package-Desktop.ps1
#endif
#if FileExists(SourceDir + "\notification-identity\Lume.NotificationIdentity.msix")
  #ifndef NotificationIdentityPackageSha256
    #error Signed notification identity must have its packaging-verified hash
  #endif
  #if Len(NotificationIdentityPackageSha256) != 64
    #error Invalid signed notification identity package hash
  #endif
  #define SignedNotificationIdentity
#endif

[Setup]
#ifdef LumeCodeSigning
SignTool=LumeSign
SignedUninstaller=yes
SignedUninstallerDir={#SignedUninstallerDirectory}
SignToolRetryCount=1
#endif
AppId={{D520D7E4-55C8-4F7C-A3AB-708A990BAA03}
AppName=OrbitDesk
AppVersion=1.2.0
AppPublisher=fmjj-ai
AppPublisherURL=https://github.com/fmjj-ai/Lumedesktop
AppSupportURL=https://github.com/fmjj-ai/Lumedesktop
AppUpdatesURL=https://github.com/fmjj-ai/Lumedesktop
DefaultDirName={localappdata}\Programs\OrbitDesk
UsePreviousAppDir=yes
UsePreviousTasks=yes
UninstallLogMode=overwrite
DefaultGroupName=OrbitDesk
DisableProgramGroupPage=yes
OutputDir={#OutputDir}
OutputBaseFilename={#OutputBaseFilename}
SetupIconFile={#IconFile}
UninstallDisplayIcon={app}\LumeShell.exe
Compression=lzma2/ultra64
SolidCompression=yes
#ifdef LumeParallelCompression
; Quick packages only: the stream is cut into 192 MB blocks that are compressed
; side by side. Each block thread needs several hundred megabytes at this level,
; more than the 32-bit compiler can address, so the compressor runs in its own
; 64-bit process.
LZMANumBlockThreads=3
LZMABlockSize=196608
LZMAUseSeparateProcess=yes
#endif
WizardStyle=modern
ArchitecturesAllowed=x64compatible
PrivilegesRequired=lowest
ChangesAssociations=no
DisableDirPage=no
DirExistsWarning=no
CloseApplications=no
RestartApplications=no
LanguageDetectionMethod=uilanguage
ShowLanguageDialog=yes
VersionInfoVersion=1.2.0
VersionInfoCompany=fmjj-ai
VersionInfoDescription=OrbitDesk Setup
VersionInfoProductName=OrbitDesk
VersionInfoProductVersion=1.2.0

[Languages]
Name: "chinesesimp"; MessagesFile: "{#SourcePath}\installer-languages\ChineseSimplified.isl"

[Dirs]
; Downloaded wallpapers live beside the program. OrbitDesk runs as the signed-in user,
; so that user must be able to write here; uninstalling keeps the library.
Name: "{app}\Wallpapers"; Flags: uninsneveruninstall
; Default settings and to-dos for a new profile. Keep data across upgrades
; and uninstall. Windows sign-in storage stays in its original location.
Name: "{app}\Data"; Flags: uninsneveruninstall

[Files]
Source: "{#SourceDir}\SOURCE.txt"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#SourceDir}\wallpaper-runtime\lume-mpv-stream.dll"; DestDir: "{app}\wallpaper-runtime"; Flags: ignoreversion
Source: "{#ShutdownHelperFile}"; DestDir: "{tmp}"; DestName: "LumeSetupShutdown.exe"; Flags: dontcopy
Source: "{#SourceDir}\LumeLauncher.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#SourceDir}\LumeShell.exe"; DestDir: "{app}"; Flags: ignoreversion
#if DirExists(SourceDir + "\notification-identity")
; A signed identity is registered for the original user before launch.
Source: "{#SourceDir}\notification-identity\*"; DestDir: "{app}\notification-identity"; Flags: ignoreversion recursesubdirs createallsubdirs
#endif
#if DirExists(SourceDir + "\Assets")
; Sparse application logos are looked up relative to the installation root.
Source: "{#SourceDir}\Assets\Square44x44Logo.png"; DestDir: "{app}\Assets"; Flags: ignoreversion
Source: "{#SourceDir}\Assets\Square150x150Logo.png"; DestDir: "{app}\Assets"; Flags: ignoreversion
Source: "{#SourceDir}\Assets\StoreLogo.png"; DestDir: "{app}\Assets"; Flags: ignoreversion
#endif
#if FileExists(SourceDir + "\LumeGlass.dll")
Source: "{#SourceDir}\LumeGlass.dll"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#SourceDir}\LumeGlass.NOTICE"; DestDir: "{app}"; Flags: ignoreversion
#endif
Source: "{#SourceDir}\LumeIconHost.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#SourceDir}\LumeMinimizeHost32.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#SourceDir}\LumeMinimizeHost64.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#SourceDir}\LumeMinimizeHook32.dll"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#SourceDir}\LumeMinimizeHook64.dll"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#SourceDir}\LumeMinimize.NOTICE.md"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#SourceDir}\LumeMinimize.SOURCES.md"; DestDir: "{app}"; Flags: ignoreversion
#if FileExists(SourceDir + "\wallpaper-runtime\mpv.exe")
Source: "{#SourceDir}\wallpaper-runtime\mpv.exe"; DestDir: "{app}\wallpaper-runtime"; Flags: ignoreversion
Source: "{#SourceDir}\wallpaper-runtime\d3dcompiler_43.dll"; DestDir: "{app}\wallpaper-runtime"; Flags: ignoreversion
Source: "{#SourceDir}\wallpaper-runtime\VALIDATION-ONLY.txt"; DestDir: "{app}\wallpaper-runtime"; Flags: ignoreversion
#endif
Source: "{#SourceDir}\taskbar-runtime\*"; DestDir: "{app}\taskbar-runtime"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#SourceDir}\AcceptanceNotes.txt"; DestDir: "{app}"; Flags: ignoreversion
#if FileExists(SourceDir + "\WidgetUI-LICENSE.txt")
Source: "{#SourceDir}\WidgetUI-LICENSE.txt"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#SourceDir}\WidgetUI-SOURCES.md"; DestDir: "{app}"; Flags: ignoreversion
#endif
#if DirExists(SourceDir + "\licenses")
Source: "{#SourceDir}\licenses\*"; DestDir: "{app}\licenses"; Flags: ignoreversion recursesubdirs createallsubdirs
#endif
#if FileExists(SourceDir + "\WebView2Loader.dll")
Source: "{#SourceDir}\WebView2Loader.dll"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#SourceDir}\WebView2-LICENSE.txt"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#SourceDir}\WebView2-NOTICE.txt"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#SourceDir}\ui\*"; DestDir: "{app}\ui"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#SourceDir}\ui-recovery\*"; DestDir: "{app}\ui-recovery"; Flags: ignoreversion recursesubdirs createallsubdirs
; Finish both UI verification and identity registration before ANY [Run] entry.
; ssPostInstall is too late for the silent-update Run entry.
Source: "{#SourceDir}\ui-integrity.stamp"; DestDir: "{app}"; Flags: ignoreversion; AfterInstall: PrepareInstalledLume
#endif

[Tasks]
Name: "desktopicon"; Description: "创建桌面快捷方式"; GroupDescription: "附加快捷方式："

[UninstallDelete]
; Hook DLLs moved aside during an update while another process still had them loaded.
Type: files; Name: "{app}\LumeMinimizeHook*.dll.*.old"

[Icons]
Name: "{group}\OrbitDesk"; Filename: "{app}\LumeShell.exe"; WorkingDir: "{app}"; IconFilename: "{app}\LumeShell.exe"
Name: "{autodesktop}\OrbitDesk"; Filename: "{app}\LumeShell.exe"; WorkingDir: "{app}"; IconFilename: "{app}\LumeShell.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\LumeShell.exe"; Description: "运行 OrbitDesk"; Flags: postinstall nowait skipifsilent; Check: IsVerifiedLumeStart
Filename: "{app}\LumeShell.exe"; Flags: nowait skipifnotsilent runasoriginaluser; Check: IsVerifiedLumeUpdate

[Code]
function IsLumeUpdate: Boolean;
begin
  Result := ExpandConstant('{param:LUMEUPDATE|0}') = '1';
end;

function IsVerifiedLumeUpdate: Boolean; forward;
function IsVerifiedLumeStart: Boolean; forward;

#include "installer_shutdown.iss"
#include "installer_ui_integrity.iss"
#include "installer_retired_music.iss"

var InstallPreparedForLaunch: Boolean;

function IsVerifiedLumeStart: Boolean;
begin
  Result := UiWasVerified and InstallPreparedForLaunch;
end;

function IsVerifiedLumeUpdate: Boolean;
begin
  Result := IsLumeUpdate and IsVerifiedLumeStart;
end;

procedure RegisterSignedNotificationIdentity;
var
  PackageFile: String;
  ResultCode: Integer;
begin
  #ifdef SignedNotificationIdentity
  PackageFile := ExpandConstant('{app}\notification-identity\Lume.NotificationIdentity.msix');
  if CompareText(GetSHA256OfFile(PackageFile), '{#NotificationIdentityPackageSha256}') <> 0 then
    RaiseException('通知身份安装文件校验失败，OrbitDesk 尚未启动。请重新下载安装包。');
  Log('Registering the verified signed notification identity as the original user before Shell launch.');
  if not ExecAsOriginalUser(ExpandConstant('{sys}\WindowsPowerShell\v1.0\powershell.exe'),
    '-NoLogo -NoProfile -NonInteractive -WindowStyle Hidden -ExecutionPolicy Bypass -File "' +
    ExpandConstant('{app}\notification-identity\Register-NotificationIdentity.ps1') +
    '" -IdentityPackagePath "' + PackageFile + '" -InstallDirectory "' + ExpandConstant('{app}') + '" -CloseRunningLume',
    ExpandConstant('{app}'), SW_HIDE, ewWaitUntilTerminated, ResultCode) then
  begin
    Log('Notification identity registration could not start (Windows error ' + IntToStr(ResultCode) + '). Continuing with desktop fallback.');
    Exit;
  end;
  Log('Signed notification identity registration result: ' + IntToStr(ResultCode));
  if ResultCode <> 0 then
  begin
    Log('Notification identity unavailable. Continuing with desktop fallback. See %LOCALAPPDATA%\OrbitDesk\Logs\notification-identity-install.log for registration details.');
    Exit;
  end;
  Log('notification-identity=signed-auto-registration; original-user registration completed before launch.');
  #else
  Log('notification-identity=metadata-only-not-user-ready; no signed package, registration skipped, desktop fallback retained.');
  #endif
end;

procedure PrepareInstalledLume;
begin
  InstallPreparedForLaunch := False;
  VerifyAllInstalledUi;
  RemoveRetiredMusicRuntime;
  RegisterSignedNotificationIdentity;
  InstallPreparedForLaunch := True;
end;

function WebView2RuntimeVersion(RootKey: Integer; const Key: String): String;
begin
  if not RegQueryStringValue(RootKey, Key, 'pv', Result) then
    Result := '';
  if Result = '0.0.0.0' then
    Result := '';
end;

<event('PrepareToInstall')>
function PrepareWebView2Runtime(var NeedsRestart: Boolean): String;
var
  Key: String;
begin
  Result := '';
  Key := 'SOFTWARE\Microsoft\EdgeUpdate\Clients\{F3017226-FE2A-4295-8BDF-00C3A9A7E4C5}';
  if (WebView2RuntimeVersion(HKLM32, Key) = '') and (WebView2RuntimeVersion(HKCU, Key) = '') then
    Result := '请先安装 Microsoft Edge WebView2 Evergreen 运行时，再重新运行安装程序。';
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
var
  RunCommand: String;
  ResultCode: Integer;
begin
  if CurUninstallStep = usUninstall then
  begin
    { Remove only the current user's identity with this exact external location.
      The script preserves registrations belonging to other installs/users. }
    if FileExists(ExpandConstant('{app}\notification-identity\Remove-NotificationIdentity.ps1')) then
    begin
      if not Exec(ExpandConstant('{sys}\WindowsPowerShell\v1.0\powershell.exe'),
        '-NoLogo -NoProfile -NonInteractive -WindowStyle Hidden -ExecutionPolicy Bypass -File "' +
        ExpandConstant('{app}\notification-identity\Remove-NotificationIdentity.ps1') +
        '" -InstallDirectory "' + ExpandConstant('{app}') + '"', '', SW_HIDE, ewWaitUntilTerminated, ResultCode) then
        Log('Unable to launch optional notification identity cleanup.')
      else if ResultCode <> 0 then
        Log('Optional notification identity cleanup did not complete; preserved unmatched registrations.');
    end;
    if RegQueryStringValue(HKCU, 'Software\Microsoft\Windows\CurrentVersion\Run', 'OrbitDesk', RunCommand) then
    begin
      if CompareText(RunCommand, '"' + ExpandConstant('{app}\LumeShell.exe') + '" --tray-only') = 0 then
        RegDeleteValue(HKCU, 'Software\Microsoft\Windows\CurrentVersion\Run', 'OrbitDesk');
    end;
    { The logon task OrbitDesk keeps beside the Run entry (startup_task.cpp). }
    Exec(ExpandConstant('{sys}\schtasks.exe'),
      '/Delete /TN "OrbitDesk Startup (' + GetUserNameString + ')" /F', '', SW_HIDE,
      ewWaitUntilTerminated, ResultCode);
  end;
end;
