#pragma once
#include "core/menu_bar/menu_bar.h"
#include "platform/windows/control_center/control_center_window.h"
#include "platform/windows/control_center/status_strip.h"
#include <optional>

namespace lume::platform::windows::menu_bar_actions {
constexpr ControlCenterWindow::Material ControlMaterial(menu_bar::PopupMaterial material) noexcept {
    using Look = ControlCenterWindow::Material;
    return material == menu_bar::PopupMaterial::Liquid ? Look::Liquid : Look::Frosted;
}
inline std::optional<ControlCenterWindow::Page> ControlPage(control_center::StatusStrip::Icon icon) {
    using Icon = control_center::StatusStrip::Icon;
    using Page = ControlCenterWindow::Page;
    switch (icon) {
    case Icon::Wifi: return Page::Wifi;
    case Icon::Bluetooth: return Page::Bluetooth;
    case Icon::Sound: return Page::Sound;
    case Icon::Battery: return Page::Battery;
    case Icon::Center: return Page::Home;
    default: return std::nullopt;
    }
}
}
