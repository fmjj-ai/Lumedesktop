#pragma once
#include "core/menu_bar/menu_bar.h"
#include "platform/windows/material/glass_scope.h"
#include "platform/windows/material/material_api.h"

namespace lume::remake::popup_material {
// 只描述请求；是否可用、是否需要回退仍由材质管线决定。
inline LumeMaterialParameters Menu(HWND owner, menu_bar::PopupMaterial material) {
    LumeMaterialParameters p{};
    p.size = sizeof(p);
    p.owner = owner;
    p.frosted = material == menu_bar::PopupMaterial::Frosted;
    p.opticalProfile = p.frosted ? 1u : 3u;
    p.studioScope = platform::windows::glass_scope::Dock;
    p.lightForeground = 1;
    return p;
}

struct Panel {
    static constexpr float BodyTop = 10.f, Radius = 19.f;
    menu_bar::PopupMaterial material;
    float width, height, anchorX;

    LumeMaterialParameters Parameters(HWND owner, float scale, float opacity, bool animate,
        std::uint32_t frostedScope) const {
        auto p = Menu(owner, material);
        // profile 7 只允许磨砂。液态镜片与前景共用同一个缩放原点，跳过顶尖区域。
        if (p.frosted) {
            p.opticalProfile = 7;
            p.popoverTip = anchorX / width;
            p.studioScope = frostedScope;
        } else {
            p.lensY = BodyTop * scale;
        }
        p.cornerRadius = Radius * scale;
        p.opacityEnabled = p.lensOverride = 1;
        p.opacity = opacity;
        p.lensX = anchorX * (1.f - scale);
        p.lensWidth = width * scale;
        p.lensHeight = height * scale - p.lensY;
        p.contactX = -.62f;
        p.contactY = -.85f;
        p.reducedMotion = !animate;
        return p;
    }
};

// 子镜片的位置相对于主体，缩放时与前景共用横向锚点。
inline LumeMaterialPanel Preview(const LumeMaterialParameters& panel, float scale, LumeMaterialPanel bounds) {
    return {bounds.x * scale, bounds.y * scale - panel.lensY,
        bounds.width * scale, bounds.height * scale, bounds.radius * scale};
}
}
