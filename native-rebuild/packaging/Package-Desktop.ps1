# 使用旧版 Inno Setup 工程，仅打包当前构建，绝不读取已安装程序或用户数据。
$ErrorActionPreference = 'Stop'
$PSNativeCommandUseErrorActionPreference = $true
$src = (Resolve-Path -LiteralPath "$PSScriptRoot/..").Path
$root = (Resolve-Path -LiteralPath "$src/..").Path
$bin = (Resolve-Path -LiteralPath "$root/build-artifacts/native-rebuild/release").Path
$out = Join-Path $root 'dist'
$stage = Join-Path $out 'OrbitDesk'
if (Test-Path -LiteralPath $stage) { throw "请先移走已有的打包目录：$stage" }
$revision = git -C $root rev-parse HEAD
$versionLine = Select-String -LiteralPath "$src/CMakeLists.txt" -Pattern '^project\(OrbitDesk VERSION ([\d.]+) '
$version = $versionLine.Matches[0].Groups[1].Value
$base = "OrbitDesk-$version-x64"
New-Item -ItemType Directory -Path $stage | Out-Null
foreach ($name in @('LumeLauncher.exe','LumeShell.exe','LumeIconHost.exe','LumeGlass.dll','LumeGlass.NOTICE',
    'WebView2Loader.dll','WebView2-LICENSE.txt','WebView2-NOTICE.txt',
    'LumeMinimizeHost32.exe','LumeMinimizeHost64.exe','LumeMinimizeHook32.dll','LumeMinimizeHook64.dll',
    'LumeMinimize.NOTICE.md','LumeMinimize.SOURCES.md')) {
    Copy-Item -LiteralPath "$bin/$name" -Destination $stage
}
# 与 CMake 构建共用任务栏文件白名单。
cmake "-DTASKBAR_SOURCE=$bin/taskbar-runtime" "-DTASKBAR_DESTINATION=$stage/taskbar-runtime" -P "$src/cmake/StageTaskbar.cmake"
New-Item -ItemType Directory -Path "$stage/wallpaper-runtime" | Out-Null
Copy-Item -LiteralPath "$bin/lume-mpv-stream.dll" -Destination "$stage/wallpaper-runtime"
Copy-Item -LiteralPath "$src/licenses" -Destination "$stage/licenses" -Recurse
Copy-Item -LiteralPath "$root/LICENSE","$root/THIRD-PARTY.md" -Destination "$stage/licenses"
Copy-Item -LiteralPath "$src/platform/windows/widget_ui/LICENSE" -Destination "$stage/WidgetUI-LICENSE.txt"
Copy-Item -LiteralPath "$src/platform/windows/widget_ui/SOURCES.md" -Destination "$stage/WidgetUI-SOURCES.md"
Copy-Item -LiteralPath "$root/BUILDING.md" -Destination "$stage/AcceptanceNotes.txt"

# 免安装版和安装版使用同一份 UI 清单与校验数据。
$checks = Join-Path $out 'ui-integrity-checks.iss'
$rows = foreach ($file in Get-Content -LiteralPath "$bin/ui/payload-manifest.txt") {
    if (!$file -or $file -match '(^/|(^|/)\.\.(/|$)|:|\\)') { throw "无效 UI 路径：$file" }
    $built = "$bin/ui/$file"
    $digest = (Get-FileHash -LiteralPath $built -Algorithm SHA256).Hash
    if ($digest -ne (Get-FileHash -LiteralPath "$src/ui/$file" -Algorithm SHA256).Hash) { throw "UI 构建已过期：$file" }
    foreach ($folder in 'ui','ui-recovery') {
        $dest = "$stage/$folder/$file"
        [IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($dest)) | Out-Null
        Copy-Item -LiteralPath $built -Destination $dest
        $relative = $file.Replace('/','\').Replace("'","''")
        "  VerifyInstalledUiFile('$folder\$relative', '$digest');"
    }
}
if (!$rows -or !(Test-Path -LiteralPath "$stage/ui/index.html")) { throw 'UI 清单缺少主界面。' }
$rows | Set-Content -LiteralPath $checks -Encoding utf8
'OrbitDesk UI integrity boundary' | Set-Content -LiteralPath "$stage/ui-integrity.stamp" -Encoding ascii
"OrbitDesk $version | AGPL-3.0 | https://github.com/fmjj-ai/Lumedesktop/tree/$revision" | Set-Content -LiteralPath "$stage/SOURCE.txt" -Encoding utf8
$compiler = Join-Path ([Environment]::GetFolderPath('ProgramFilesX86')) 'Inno Setup 6/ISCC.exe'
& $compiler /Qp "/DSourceDir=$stage" "/DOutputDir=$out" "/DOutputBaseFilename=$base" "/DIconFile=$src/packaging/orbitdesk.ico" "/DShutdownHelperFile=$bin/LumeSetupShutdown.exe" "/DUiIntegrityChecksFile=$checks" "$src/packaging/LumeSetup.iss"
$hash = (Get-FileHash -LiteralPath "$out/$base.exe" -Algorithm SHA256).Hash
"$hash  $base.exe" | Set-Content -LiteralPath "$out/SHA256SUMS.txt" -Encoding ascii
