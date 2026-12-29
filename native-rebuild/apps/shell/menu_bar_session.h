#pragma once

#include "core/menu_bar/menu_bar.h"
#include "platform/windows/menu_bar/menu_bar_runtime.h"
#include <string>
#include <string_view>

namespace lume::shell {
// 由宿主 UI 线程持有，在 COM 初始化后启动、退出前停止。
class MenuBarSession final {
public:
    using Options = platform::windows::MenuBarRuntime::Options;
    MenuBarSession(settings::IFileStore& files, std::string preferencesPath);
    void Start(Options options, std::string_view language);
    void Stop();
    void SetLanguage(std::string_view language);
    bool Enabled() const noexcept;
    void SetEnabled(bool enabled);
    void Toggle();

private:
    void Apply(const menu_bar::Preferences& next);
    menu_bar::PreferencesStore store_;
    std::string path_;
    menu_bar::Preferences preferences_;
    platform::windows::MenuBarRuntime runtime_;
    bool started_ = false;
};
}
