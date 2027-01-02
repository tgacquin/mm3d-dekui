// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <mutex>
#include "mm3d/native_inventory.h"
#include "mm3d/ui_layout.h"

namespace MM3D::FileSelectShading {

constexpr float ShadowTag = 98.f, VignetteTag = 100.f, KeyboardShadowTag = 102.f;
constexpr float ShadowFeather = .16f;
// SariaUI's saved bottom-right boost gives 1 - (1 - .35)^2.63 at the corner.
constexpr float BottomRightDefault = .6779212f;

struct Settings {
    float shadow_opacity = .58f;
    bool vignette = true;
    float strength = .35f, bottom_right = BottomRightDefault;
    float width = .85f, height = .85f, softness = .85f;
};

inline Settings settings;
inline std::mutex mutex;

inline Settings Get() {
    std::scoped_lock lock(mutex);
    return settings;
}

inline void Apply(const Settings& value) {
    std::scoped_lock lock(mutex);
    settings = value;
}

struct Pane {
    float x, y, width, height, alpha, tag;
};

using NativeInventory::U32;

// The native stone rim can consist of several adjoining panes. Union their
// transformed corners before adding a single feather around the perimeter.
template <class Memory>
void AddShadow(Memory& memory, U32 group, const NativeInventory::Hook::Affine& pose,
               const char* prefix, float opacity, std::vector<Pane>& out) {
    float left = 1e6f, top = 1e6f, right = -1e6f, bottom = -1e6f, alpha = 0;
    NativeInventory::VisibleChildren(memory, group, [&](U32 node) {
        const U32 name = memory.Read(node + 0x10).value_or(0),
                  rect = memory.Read(node + PaneField::Geometry).value_or(0);
        if (!NativeInventory::Pointer(rect, 0x28) || name < 0x100000 || name > 0x3fffffc0)
            return;
        for (unsigned i = 0; prefix[i]; ++i) {
            const U32 at = name + i;
            if (char(memory.Read(at & ~3u).value_or(0) >> (8 * (at & 3))) != prefix[i])
                return;
        }
        const auto f = [&](U32 a) { return std::bit_cast<float>(memory.Read(a).value_or(0)); };
        const float x = f(rect + RectField::X), y = f(rect + RectField::Y),
                    w = f(rect + RectField::Width), h = f(rect + RectField::Height);
        if (!(w > 0 && h > 0))
            return;
        const NativeInventory::Hook::Affine matrix{
            f(node + PaneField::XX), f(node + PaneField::XY),         f(node + PaneField::YX),
            f(node + PaneField::YY), f(node + PaneField::TranslateX), f(node + PaneField::TranslateY)};
        for (float u : {x, x + w})
            for (float v : {y, y + h}) {
                const float nx = matrix.xx * u + matrix.xy * v + matrix.tx;
                const float ny = matrix.yx * u + matrix.yy * v + matrix.ty;
                const float px = pose.xx * nx + pose.xy * ny + pose.tx,
                            py = pose.yx * nx + pose.yy * ny + pose.ty;
                left = std::min(left, px);
                right = std::max(right, px);
                top = std::min(top, py);
                bottom = std::max(bottom, py);
            }
        alpha = std::max(alpha, f(node + PaneField::Alpha));
    });
    const float feather = ShadowFeather * std::min(right - left, bottom - top);
    // Include the entire widened display during queue planning.
    if (feather > 0 && alpha > 0 && right + feather > -14 && left - feather < 414 &&
        bottom + feather > 0 && top - feather < 240)
        out.push_back({left - feather, top - feather, right - left + 2 * feather,
                       bottom - top + 2 * feather, std::clamp(alpha * opacity, 0.f, 1.f),
                       ShadowTag});
}
}
