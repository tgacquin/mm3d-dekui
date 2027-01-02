// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include "mm3d/ui_layout.h"

namespace MM3D::OcarinaVignette {

// SariaUI's shipped ocarina corner in native top-screen coordinates.
constexpr float Width = 156, Height = 109, Strength = .53f, Softness = .76f;
// The right side of Main resource 6 (menu_common_parts02) is transparent.
// These coordinates distinguish our quad from the original artwork.
constexpr std::array<float, 4> UV{20.f / 32, 1.f / 32, 11.f / 32, 30.f / 32};

constexpr std::array<float, 4> LeftUV{UV[0] + UV[2], UV[1], -UV[2], UV[3]};

template <class Put, class Number>
void SetGeometry(std::uint32_t geo, std::uint32_t texture, const std::array<float, 4>& uv,
                 const Put& put, const Number& number) {
    put(geo + 0xc, 0x10101);
    put(geo + 0x10, texture);
    put(geo + 0x38, 0);
    for (unsigned offset : {0x14u, 0x18u, 0x1cu})
        number(geo + offset, 0);
    number(geo + RectField::Width, Width);
    number(geo + RectField::Height, Height);
    for (unsigned i = 0; i < 4; ++i)
        number(geo + 0x28 + i * 4, uv[i]);
    for (unsigned i = 0; i < 16; ++i)
        number(geo + 0x3c + i * 4, 1);
}

inline float Alpha(float u, float v) {
    const float dx = 1 - (u - UV[0]) / UV[2];
    const float dy = 1 - (v - UV[1]) / UV[3];
    const float t = std::clamp((std::hypot(dx, dy) - (1 - Softness)) / Softness, 0.f, 1.f);
    return Strength * (1 - t * t * (3 - 2 * t));
}
}
