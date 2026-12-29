# 仅在一次性的云端 Windows 机器上模拟安装登记；不执行官方安装器或客户端。
$ErrorActionPreference = 'Stop'
if ($env:RUNNER_ENVIRONMENT -ne 'github-hosted' -or $env:RUNNER_OS -ne 'Windows') {
    throw '覆盖安装测试仅允许在 GitHub 托管的 Windows 机器上运行。'
}
$uninstall = 'HKLM:\SOFTWARE\WOW6432Node\Microsoft\Windows\CurrentVersion\Uninstall'
$key = Join-Path $uninstall '{8B29B016-65A4-4F35-8F0A-F6D7B9C10101}_is1'
$standalone = Join-Path $uninstall '{BA1791A5-EBE1-4A2B-91A5-FC1846E00120}_is1'
$desktop = [Environment]::GetFolderPath('CommonDesktopDirectory')
$programs = [Environment]::GetFolderPath('CommonPrograms')
$oldLinks = @("$desktop\Lume.lnk", "$programs\Lume\Lume.lnk")
$links = @("$desktop\OrbitDesk.lnk", "$programs\OrbitDesk\OrbitDesk.lnk")
foreach ($entry in @($key, $standalone) + $oldLinks + $links) {
    if (Test-Path -LiteralPath $entry) { throw "测试机已有安装或快捷方式：$entry" }
}
$report = Get-Content -Path 'build-artifacts/native-rebuild/package-remake/*/verification.json' -Raw | ConvertFrom-Json
$root = (New-Item -ItemType Directory -Path "$env:RUNNER_TEMP\inplace-test").FullName
$app = Join-Path $root 'lume'
& $env:LUME_INNOUNP -e -q -b "-d$root" "$env:RUNNER_TEMP\LumeSetup-1.2.0.exe" '{app}\LumeShell.exe'
if ($LASTEXITCODE) { throw '提取旧主程序失败。' }
@'
[Setup]
AppId={{8B29B016-65A4-4F35-8F0A-F6D7B9C10101}
AppName=Lume
AppVersion=1.2.0
AppPublisher=Lume
DefaultDirName={#SourcePath}\lume
DefaultGroupName=Lume
PrivilegesRequired=admin
OutputDir=.
OutputBaseFilename=Fixture
[Files]
Source: "LumeShell.exe"; DestDir: "{app}"
[Tasks]
Name: "desktopicon"; Description: "Desktop"
[Icons]
Name: "{autodesktop}\Lume"; Filename: "{app}\LumeShell.exe"; Tasks: desktopicon
Name: "{group}\Lume"; Filename: "{app}\LumeShell.exe"
'@ | Set-Content -LiteralPath "$root\fixture.iss" -Encoding utf8
& $env:LUME_ISCC /Qp "$root\fixture.iss"
if ($LASTEXITCODE) { throw '模拟安装器编译失败。' }

function Invoke-Setup([string]$Installer, [string]$Case, [string]$Options = '', [switch]$Blocked) {
    $log = Join-Path $root "$Case.log"
    $flags = '/VERYSILENT /SUPPRESSMSGBOXES /NORESTART /LOG="' + $log + '" ' + $Options
    $process = Start-Process -FilePath $Installer -ArgumentList $flags -WindowStyle Hidden -PassThru -Wait
    if (($process.ExitCode -ne 0) -ne $Blocked.IsPresent) {
        Get-Content -LiteralPath $log -Tail 30
        throw "安装场景 $Case 返回异常退出码：$($process.ExitCode)"
    }
}

Invoke-Setup "$root\Fixture.exe" 'original' ('/DIR="' + $app + '"')
foreach ($link in $oldLinks) {
    if (!(Test-Path -LiteralPath $link)) { throw "模拟安装未生成 $link" }
}
foreach ($folder in 'Data', 'Wallpapers') {
    $null = New-Item -ItemType Directory -Path "$app\$folder"
    Set-Content -LiteralPath "$app\$folder\sentinel" -Value $folder -NoNewline
}
Invoke-Setup $report.installer 'no-consent' -Blocked
Invoke-Setup $report.installer 'wrong-directory' ('/REPLACELUME=1 /DIR="' + $root + '\other"') -Blocked
if ((Get-FileHash -LiteralPath "$app\LumeShell.exe").Hash -ne (Get-FileHash -LiteralPath "$root\LumeShell.exe").Hash -or
    (Test-Path -LiteralPath "$root\other\LumeShell.exe")) { throw '被拒绝的安装不应写入程序。' }

$shell = New-Object -ComObject WScript.Shell
foreach ($case in 'replace', 'upgrade') {
    $options = if ($case -eq 'replace') { '/REPLACELUME=1' } else { '' }
    Invoke-Setup $report.installer $case $options
    $record = Get-ItemProperty -LiteralPath $key
    if ($record.Publisher -ne 'OrbitDesk' -or $record.'Inno Setup: App Path' -ne $app -or
        (Test-Path -LiteralPath $standalone) -or @(Get-ChildItem -LiteralPath $app -Filter 'unins*.dat').Count -ne 1 -or
        (Get-FileHash -LiteralPath "$app\LumeShell.exe").Hash -ne $report.payloadSHA256) {
        throw '主程序、安装位置或卸载登记异常。'
    }
    foreach ($folder in 'Data', 'Wallpapers') {
        if ((Get-Content -LiteralPath "$app\$folder\sentinel" -Raw) -cne $folder) { throw "$folder 内容发生变化。" }
    }
    foreach ($old in $oldLinks) {
        if (Test-Path -LiteralPath $old) { throw "残留旧快捷方式：$old" }
    }
    foreach ($link in $links) {
        if ($shell.CreateShortcut($link).TargetPath -ne "$app\LumeShell.exe") { throw "快捷方式异常：$link" }
    }
}
