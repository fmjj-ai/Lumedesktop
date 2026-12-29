# Shared native widget material

每个窗口通过 `WidgetMaterialRuntime` 持有一份 `LumeGlass.dll` 租约。Attach 从程序目录加载 DLL；Detach 先从前台移除租约，再由有界队列异步回收渲染线程和捕获资源。窗口间共享 D3D11 设备和按 HWND 管理的实时捕获会话。`State()`、`Status()` 和 `LumeMaterialStatusChangedMessage` 区分初始化、实际呈现与失败。成功加载 DLL 不代表已有画面。

## 背景来源

磨砂主镜片和独立磨砂面板直接使用对应显示器的壁纸，不创建 WGC 会话。`LumeMaterialSetWallpaper` 和 `LumeMaterialFadeWallpaper` 接收物理屏幕矩形以及本地静帧路径；路径为空指针时恢复系统壁纸，两个指针都为空时重置全部显示器。全屏启动台在模糊前混合新旧壁纸，前景图标不参与淡化。系统壁纸变化由材质窗口通知缓存失效。

实时液态在创建 Windows Graphics Capture 会话之前检查无边框能力和授权。不可用、授权撤销、启动后长期没有像素时，渲染线程释放捕获租约并显示壁纸磨砂，保留原材质选择。短暂失败按 1、2、4 秒递增至 30 秒重试；系统禁用捕获服务（`0x80070422`）时停止自动重试，诊断事件为 `CaptureUnavailable`，原因是 `capture-service-disabled`。只有合成出实时场景后才切回液态。壁纸场景可以 `frameReady` 为真且 `readySources` 为零。

## Build and stage

The main application uses MinGW; the capture DLL uses installed MSVC x64 Build
Tools and Windows SDK C++/WinRT. The boundary is the versioned POD C ABI in
`material_api.h`, and the DLL statically links the MSVC CRT with `/MT`.

Run `build-material.ps1 -OutputDirectory <absolute-output-directory>` with
PowerShell. Build-time tools are discovered with vswhere; the build does not
download dependencies. Add `widget_material_runtime.cpp` to the application
library that owns native widgets. Stage **LumeGlass.dll and LumeGlass.NOTICE**
beside LumeShell.exe; do not stage the `.obj`, `.exp`, or MSVC import `.lib`.

`compile-material-shaders.cpp` compiles the liquid/frosted and scene blit/clear
shaders during the build with the original `D3DCOMPILE_OPTIMIZATION_LEVEL3` flags.
Its generated `material-shader-bytecode.h` stays in the build directory and is
embedded in the DLL. Neither this helper executable nor the generated header is
shipped. Opening a widget or popup only creates shader objects from those bytes;
the runtime DLL no longer imports D3DCompiler. The shader regression compares
embedded material bytes with source compilation and renders the embedded liquid
shader through WARP. This removes repeated compilation without keeping a hidden
window, GPU device or capture session alive after the last lease.

`tests/unit/native_material_test.cpp` dynamically loads an explicit DLL path and
uses isolated temporary windows. It checks invalid handles, actual liquid and
frosted presented frames, shared-device ownership, final resource release
and DLL reload. It requires an interactive Windows desktop with WGC support and is
an opt-in integration check, not a headless unit test.

## Capture and visual scope

The retained native implementation captures only windows below the owner. Its own
surface is excluded by HWND and owner identity; lower material surfaces enter via
shared shader views. There is no desktop/monitor feedback capture and no hiding the
material from screenshots. Rendering uses window-sized composition buffers and a
clipped scene region with the original optical sample margin. The calendar uses
original optical profile 1, original liquid/frosted shader parameters and its
month-picker frosted panel geometry.

## Optical profiles

| profile | user | backdrop |
| --- | --- | --- |
| 0 | liquid widgets / music bar | full-resolution scene |
| 1 | frosted widgets, calendar, editors, **launchpad (frosted)** | full-resolution scene |
| 2 | original frosted panel overlay | full-resolution scene |
| 3 | Dock, **launchpad (liquid)** | full-resolution scene, 3x wider kernel |
| 4 | (reserved) | scene downsampled 4x, then the same kernel |
| 5 | 灵动岛胶囊至贴顶轮廓 | 按当帧高度计算肩部与底部圆角比例 |
| 6 | liquid desktop widgets | profile 1 appearance with a small blend of size-scaled bevel refraction |
| 7 | 磨砂气泡 | `popoverTip` 为尖端横坐标占镜片宽度的比例 |
| 8 | 全屏启动台 | 无圆角、描边和阴影的壁纸模糊场 |

V9 的 `studioScope` 选择组件设置；`glass_scope::Global` 覆盖所有组件，清除后恢复各自设置。V10 的 `lenses` 以镜片原点为基准，单位 DIP，调用期间复制最多 16 个独立主镜片，`lensCount=0` 使用原单镜片。主镜片按所在显示器分别裁剪，再绘制磨砂面板与前景。V11 的 `islandCompactScale` 和 `islandExpandedScale` 是相对屏幕 DPI 的布局倍率，未指定时为 1。统一缩放的宿主应将两个字段设为同一布局倍率，不要再乘 DPI。

液态玻璃 (`LumeMaterialParameters::frosted = 0` or `3`, `materials/liquid-glass-studio.h`) is a
separate pixel shader, not an optical profile: a port of the final render path of
iyinchao/liquid-glass-studio (`fragment-main.glsl`, `fragment-bg.glsl`). The earlier liquid
shader is reachable only through the hidden value `frosted = 4`. The outline and its
constants come from `studio-shape.h` (rounded rectangle, island, annulus); the constant
buffer is 2368 bytes for this shader.

Its controls are `LumeStudioSettings` (`material_api.h`; defaults are the reference
defaults). Every component has its own set: `LumeMaterialParameters::studioScope` names the
set a surface uses (`glass_scope.h`), and `LumeMaterialSetStudioSettings(scope, settings)`
replaces one set while surfaces are live (null restores the defaults). The shell keeps the
sets in `apps/shell/glass_settings_session.cpp` and passes them through
`WidgetMaterialRuntime::SetStudioSettings`, which also replays them when the DLL attaches.

The shadow is subtracted from the captured desktop outside the lens, as in the reference.
The engine widens the window region, swap chain, scissor and capture margin to the
shadow's reach (`SurfaceExtent` in `material_engine.cpp`, at most 160 DIP; 24 px for the
other materials) and makes the surface window layered, so the wide margin does not take
mouse clicks. Overlay discs and panels on such a widget keep the frosted shader.
`lume-material-studio-shader-test` renders the shader on WARP; `--dump <directory>
[background.bmp]` writes composited bitmaps.

The shared Direct3D immediate context is guarded by `context_mutex.h`: a glass thread
still answers z-order requests (`GlassRestackMessage`) while it waits for the lock. A
canvas cut off by a desktop edge is kept during short moves as long as it is no larger
than the unclipped one.
磨砂着色器通过 `motion.xyz` 接收取色、模糊、亮度三个归一化参数。液态镜片上的磨砂覆盖层和独立面板保留原有配色。仅预留的档位 4 使用四分之一分辨率背景；普通启动台按材质使用档位 1 或 3，全屏启动台使用档位 8。全屏背景被普通面板替换且已呈现后，宿主收到 `LumeLaunchpadPanelReadyMessage`。

The original low-power scheduler, interaction springs, DPI geometry and Explorer
host capture remain. Failed initialization/presentation retries after two seconds;
removed shared devices retire before a new generation is acquired. Retry waits are
interruptible by Detach. Full-size source-window WGC buffers still
cost GPU memory, and each active widget has its own render worker. Device removal,
capture-denied windows, mixed GPU monitors and all desktop wallpaper hosts have not
been exhaustively validated. The calendar's separate task editor and date/reminder
dropdowns now lease this runtime and use the original frosted-panel path. They wait
for an actually presented first frame before showing, with an editable opaque
fallback on failure or after three seconds. The month picker inherits its parent's
material state. The scheduled reminder notification window remains opaque. These
integrations do not establish full visual parity across every background, DPI and
monitor.

液态和磨砂材质仅在轮廓附近按物理像素进行
8×8 几何覆盖采样，内部和远离轮廓的像素直接取完整或零覆盖。
阴影按剩余覆盖合成，不新增整窗超采样纹理，也不扩大常驻捕获范围。
`material_shader_test.cpp` 使用独立 64×64 面积参考验证四档 DPI 的边缘，
同时保留中心亮度、预乘透明度和折射检查。

## Source and license

Adapted from the read-only original Lume 1.0.1 native renderer at
`src/lume-electron-shell/native/liquid-glass-window.cc`. N-API entrypoints were
removed and replaced by Attach/Update/Detach/Inspect/Statistics C functions. The
surface window class uses the pinned DLL module identity. Failed-device retirement and retry handling were added;
the swap-chain latency handle now has exception-safe lifetime. `glass-capture.h`, `glass-scene.h`, `glass-wake.h`,
`glass-interaction.h`, `desktop-window.h`, and `materials/*.h` retain the original
native implementation. Original file hashes are in `SOURCE-SHA256.txt`.

The original complete material notices are preserved in `LumeGlass.NOTICE`,
including ybouane/liquidglass, iyinchao/liquid-glass-studio (MIT), and
Kyant0/AndroidLiquidGlass (Apache-2.0) attributions and license text. The notice must
accompany distributed binaries.
