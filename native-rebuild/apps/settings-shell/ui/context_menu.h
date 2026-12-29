#pragma once

#include "core/menu_bar/menu_bar.h"
#include "platform/windows/material/material_api.h"
#include "platform/windows/widget_ui/LumeWidgetMenu.h"
#include <optional>
#include <string_view>

namespace lume::remake {
class SettingsCanvas;
enum class ContextMenuAppearance { Settings, DesktopStatus, StartMenu };
// 布局和材质独立；桌面状态条默认磨砂，顶部栏在每次打开时传入当前材质。

// Screen coordinates use physical pixels. A null result preserves the native
// fallback, while zero means that the user dismissed the menu.
std::optional<UINT> TrackContextMenu(HWND owner, POINT position,
    const std::vector<LumeWidgetMenu::Entry>& entries, std::string_view language,
    const SettingsCanvas* host = nullptr, bool applicationScope = false,
    bool translateWidgetRoles = true,
    ContextMenuAppearance appearance = ContextMenuAppearance::Settings,
    menu_bar::PopupMaterial material = menu_bar::PopupMaterial::Frosted);
void CancelContextMenus();
// 在菜单线程读取请求；即使未得到材质租约，仍能检查菜单实际选用的材质。
struct ContextMenuMaterial {
    menu_bar::PopupMaterial requested;
    std::optional<LumeMaterialStatus> lease;
};
std::optional<ContextMenuMaterial> InspectContextMenuMaterial(HWND window);
}
