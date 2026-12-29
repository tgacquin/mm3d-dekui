// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/hud_adjustments.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <mutex>

namespace MM3D::HudAppearance {

struct Contour {
    bool enabled = false;
    float width = 1, height = 1, x = 0, y = 0, softness = 0, opacity = .65f;
    std::array<float, 3> color{};
    bool operator==(const Contour&) const = default;
};

enum Layer { Regular, Defense, Shadow };

inline constexpr std::array<const char*, 3> Keys{"heart_outline", "defense_heart_outline",
                                                 "heart_shadow"};
inline constexpr std::array<float, 3> NativeRed{1, 0, 0};

struct Hearts {
    std::array<Contour, 3> layers{Contour{.color = {1, 1, 1}}, Contour{.color = {1, 1, 1}},
                                  Contour{}};
    std::array<float, 3> pigment = NativeRed;
    float brightness = 1;
    bool operator==(const Hearts&) const = default;
};

inline std::atomic<bool> renderer_active{false}, outline_geometry{false};

// The integer part of a marked heart's U coordinate carries its enlargement.
// Native UV animations still select the correct heart column and health row.
inline constexpr float HeartTag = 8.f, RingTag = 2.f, TrackTag = 4.f, ShadowTag = 6.f;

inline float Expansion(float tagged_u) {
    return std::max(1.f, 1.f + std::floor(tagged_u) - HeartTag);
}

struct Uniforms {
    std::array<float, 4> meter{}; // outward thickness, roundness, resolution scale, shadow softness
    std::array<float, 4> softness{}; // three heart contours, then border softness
    std::array<std::array<float, 4>, 3> shape{}, colors{};
    std::array<float, 4> pigment{};
    std::array<std::array<float, 4>, 2> fill_uv{};
    // XY: ring, track and shadow quad sizes in HUD coordinates. ZW: full
    // track size recovered from the green or yellow fill's normalized span.
    std::array<std::array<float, 4>, 3> meter_extent{};
    // Per icon: atlas UV origin, square cell size and blur in native texels.
    std::array<std::array<float, 4>, 2> icon_shadow{};
};

static_assert(sizeof(Uniforms) == 256);
inline Hearts hearts;
inline std::mutex settings_mutex;

inline Hearts Snapshot() {
    std::scoped_lock lock(settings_mutex);
    return hearts;
}

inline Hearts DrawStyle() {
    auto style = Snapshot();
    const float zoom = HudAdjustments::LayoutZoom();
    for (auto& layer : style.layers) {
        layer.x *= zoom;
        layer.y *= zoom;
        layer.width *= zoom;
        layer.height *= zoom;
    }
    return style;
}

inline void Apply(const Hearts& options) {
    std::scoped_lock lock(settings_mutex);
    hearts = options;
    outline_geometry.store(options.pigment != NativeRed || options.brightness != 1 ||
                           std::any_of(options.layers.begin(), options.layers.end(),
                                       [](const auto& c) { return c.enabled; }));
}

inline std::array<float, 2> Padding(const Hearts& style) {
    std::array<float, 2> pad{};
    for (const auto& c : style.layers)
        if (c.enabled && c.opacity > 0) {
            pad[0] = std::max(pad[0], std::abs(c.x) + c.width);
            pad[1] = std::max(pad[1], std::abs(c.y) + c.height);
        }
    return pad;
}
}
