# 仅在当前进程载入 Visual Studio 环境，不修改机器的 PATH。
$ErrorActionPreference = 'Stop'
$PSNativeCommandUseErrorActionPreference = $true
$vswhere = Join-Path ([Environment]::GetFolderPath('ProgramFilesX86')) 'Microsoft Visual Studio/Installer/vswhere.exe'
$vs = & $vswhere -latest -products '*' -version '[17.0,18.0)' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vs) { throw '构建需要 VS 2022 或 Build Tools 2022 的 x64/x86 C++ 工具。' }
& (Join-Path $vs 'Common7/Tools/Launch-VsDevShell.ps1') -Arch amd64 -HostArch amd64 -SkipAutomaticLocation
$jobs = [Math]::Max(1, [int][Math]::Round([Environment]::ProcessorCount * 0.8))
Push-Location -LiteralPath (Join-Path $PSScriptRoot '..')
try {
    cmake --version
    ninja --version
    cmake --preset windows-release -DLUME_NOTIFICATION_IDENTITY=OFF -DBUILD_TESTING=ON
    cmake --build --preset windows-release --parallel $jobs --target LumeShell LumeLauncher LumeSetupShutdown LumeIconHost lume-island-tools-test lume-island-tools-session-test lume-island-notification-session-test -- -k 8
    ctest --preset windows-release --no-tests=error -R '^lume-island-(clipboard-locks|tools-session|notification-session)-test$'
} finally {
    Pop-Location
}
