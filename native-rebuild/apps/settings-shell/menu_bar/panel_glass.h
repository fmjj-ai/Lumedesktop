#pragma once
#include "apps/settings-shell/menu_bar/popup_material.h"
#include "apps/settings-shell/widgets/widget_popover_glass.h"
#include "platform/windows/material/widget_material_runtime.h"

namespace lume::remake {
// 壁纸和组件库共用轮廓、首帧等待及材质租约，前景和输入仍归各自的分层窗口。
class PanelGlass final {
public:
    static constexpr UINT_PTR StartTimer = 2;
    popup_material::Panel shape{};
    Microsoft::WRL::ComPtr<ID2D1Geometry> outline;
    bool enabled = false, ready = false;

    bool Prepare(SettingsCanvas& canvas, popup_material::Panel panel) {
        shape = panel;
        const auto body = D2D1::RectF(0, panel.BodyTop, panel.width, panel.height);
        if (panel.material == menu_bar::PopupMaterial::Frosted) {
            D2D1_POINT_2F pointer{};
            outline = PopoverGlass::Outline(canvas, body, true, panel.anchorX, true, pointer);
            return outline.Get() != nullptr;
        }
        Microsoft::WRL::ComPtr<ID2D1Factory> factory;
        canvas.target->GetFactory(&factory);
        Microsoft::WRL::ComPtr<ID2D1RoundedRectangleGeometry> rounded;
        if (FAILED(factory->CreateRoundedRectangleGeometry(D2D1::RoundedRect(body, panel.Radius, panel.Radius), &rounded)))
            return false;
        outline = rounded;
        return true;
    }
    void Update(const LumeMaterialParameters& p) {
        if (runtime_.State() == platform::windows::WidgetMaterialState::Detached) {
            if (!runtime_.Attach(p) || !SetTimer(p.owner, StartTimer, 1200, nullptr)) Disable(p.owner);
        } else if (!runtime_.Update(p)) Disable(p.owner);
    }
    void Check(HWND owner, bool expired) {
        if (!enabled) return;
        const auto status = runtime_.Status();
        const bool presented = status.frameReady && status.frames;
        if (status.failed || (expired && !presented)) {
            Disable(owner);
        } else if (presented && !ready) {
            KillTimer(owner, StartTimer);
            ready = true;
        } else return;
        InvalidateRect(owner, nullptr, FALSE);
    }
private:
    void Disable(HWND owner) {
        enabled = ready = false;
        KillTimer(owner, StartTimer);
        runtime_.Detach();
    }
    platform::windows::WidgetMaterialRuntime runtime_;
};
}
