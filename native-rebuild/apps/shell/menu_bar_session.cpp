#include "apps/shell/menu_bar_session.h"
#include <stdexcept>
#include <utility>

namespace lume::shell {
MenuBarSession::MenuBarSession(settings::IFileStore& files, std::string preferencesPath)
    : store_(files), path_(std::move(preferencesPath)) {}

void MenuBarSession::Start(Options options, std::string_view language) {
    if (started_) throw std::logic_error("顶栏会话已经启动");
    auto loaded = store_.Load(path_);
    if (loaded.state == menu_bar::LoadState::Failed)
        throw std::runtime_error("读取顶栏设置失败：" + path_);
    if (loaded.state == menu_bar::LoadState::Fresh) {
        loaded.preferences.enabled = false;
        loaded.preferences.reserveWorkArea = false;
    }
    if (!runtime_.Initialize(std::move(options), loaded.preferences, language))
        throw std::runtime_error("启动顶栏失败：" + runtime_.Error());
    preferences_ = loaded.preferences;
    started_ = true;
}

void MenuBarSession::Stop() {
    if (!started_) return;
    runtime_.Shutdown();
    started_ = false;
}

void MenuBarSession::SetLanguage(std::string_view language) {
    if (started_) runtime_.SetLanguage(language);
}

bool MenuBarSession::Enabled() const noexcept { return started_ && preferences_.enabled; }

void MenuBarSession::SetEnabled(bool enabled) {
    if (!started_) throw std::logic_error("顶栏会话尚未启动");
    if (enabled == preferences_.enabled) {
        if (enabled && !runtime_.Running()) Apply(preferences_);
        return;
    }
    auto next = preferences_;
    next.enabled = enabled;
    if (enabled) Apply(next);
    if (!store_.Save(path_, next)) {
        // 开启后写入失败，撤销刚打开的顶栏；关闭前写入失败，保留原显示状态。
        if (enabled) runtime_.Shutdown();
        throw std::runtime_error("保存顶栏设置失败：" + path_);
    }
    if (!enabled) runtime_.Shutdown();
    preferences_ = next;
}

void MenuBarSession::Toggle() { SetEnabled(!Enabled()); }

void MenuBarSession::Apply(const menu_bar::Preferences& next) {
    if (!runtime_.Apply(next)) throw std::runtime_error("更新顶栏失败：" + runtime_.Error());
}
}
