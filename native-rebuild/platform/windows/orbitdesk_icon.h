#pragma once
#include "platform/windows/lume_resource.h"
#include <windows.h>
#include <memory>
#include <type_traits>

namespace lume::platform::windows {
// 从当前进程的图标组按尺寸取帧，不经由文件路径或 Shell 图标缓存。
inline auto LoadOrbitDeskIcon(int pixels) {
    using Icon = std::unique_ptr<std::remove_pointer_t<HICON>, decltype(&DestroyIcon)>;
    return Icon(static_cast<HICON>(LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDI_LUME_APP),
                                             IMAGE_ICON, pixels, pixels, LR_DEFAULTCOLOR)), &DestroyIcon);
}
}
