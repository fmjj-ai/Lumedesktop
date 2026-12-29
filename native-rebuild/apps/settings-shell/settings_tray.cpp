#include "apps/settings-shell/settings_tray.h"
#include "platform/windows/diagnostics/runtime_log.h"
#include "platform/windows/orbitdesk_icon.h"
#include <shellapi.h>

namespace lume::remake {
namespace {
// “OD” 避开同路径官方版的 UID 1 快照；安装版和便携版不共用绑定路径的 GUID。
constexpr UINT OrbitDeskTrayId = 0x4F44;

NOTIFYICONDATAW TrayIcon(HWND owner) {
    NOTIFYICONDATAW icon{};
    icon.cbSize = sizeof(icon);
    icon.hWnd = owner;
    icon.uID = OrbitDeskTrayId;
    return icon;
}
}

void SettingsTray::Attach(HWND owner) {
    const auto image = platform::windows::LoadOrbitDeskIcon(32);
    if (!image) {
        platform::windows::diag::Log("tray", "OrbitDesk icon load failed, win32=" + std::to_string(GetLastError()));
        available_ = false;
        KillTimer(owner, Retry);
        return;
    }
    auto icon = TrayIcon(owner);
    icon.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    icon.uCallbackMessage = Notify;
    icon.hIcon = image.get();
    lstrcpyW(icon.szTip, L"OrbitDesk");
    available_ = Shell_NotifyIconW(NIM_ADD, &icon) || Shell_NotifyIconW(NIM_MODIFY, &icon);
    // 登录任务可能早于资源管理器的通知区域启动。
    if (available_) KillTimer(owner, Retry);
    else SetTimer(owner, Retry, 3000, nullptr);
}

void SettingsTray::Remove(HWND owner) {
    KillTimer(owner, Retry);
    auto icon = TrayIcon(owner);
    Shell_NotifyIconW(NIM_DELETE, &icon);
    available_ = false;
}

void SettingsTray::HandleEvent(HWND owner, LPARAM event, const wchar_t* open, const wchar_t* exit) const {
    if (event == WM_LBUTTONUP || event == NIN_SELECT || event == NIN_KEYSELECT) {
        PostMessageW(owner, Open, 0, 0);
        return;
    }
    if (event != WM_RBUTTONUP && event != WM_CONTEXTMENU) return;
    HMENU menu = CreatePopupMenu();
    if (!menu) return;
    AppendMenuW(menu, MF_STRING, OpenCommand, open);
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, ExitCommand, exit);
    SetMenuDefaultItem(menu, OpenCommand, FALSE);
    POINT point{};
    GetCursorPos(&point);
    SetForegroundWindow(owner);
    const UINT command = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY,
        point.x, point.y, 0, owner, nullptr);
    DestroyMenu(menu);
    PostMessageW(owner, WM_NULL, 0, 0);
    if (command) PostMessageW(owner, WM_COMMAND, command, 0);
}
}
