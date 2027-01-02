// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include "mm3d/hud_sampling.h"

namespace MM3D::HudAdjustments {

inline constexpr float FinalHoursCarrotY = -6.f;

enum Part : unsigned {
    Dpad,
    Magic,
    Hearts,
    Buttons,
    Minimap,
    Clock,
    Rupees,
    Minigame,
    Carrots,
    Timer,
    Count
};

inline constexpr std::array<const char*, Count> Keys{"dpad",    "magic", "hearts", "buttons",
                                                     "minimap", "clock", "rupees", "minigame",
                                                     "carrots", "timer"};
inline constexpr std::array<const char*, Count> Labels{
    "D-pad", "Magic meter",     "Hearts",           "Buttons",       "Minimap",
    "Clock", "Rupees and keys", "Minigame counter", "Epona carrots", "Timer"};
inline constexpr std::array<const char*, 6> ButtonKeys{"x", "y", "i", "ii", "a", "b"};
inline constexpr std::array<const char*, 6> ButtonLabels{"X", "Y", "I", "II", "A", "B"};

struct Pose {
    float x = 0, y = 0, scale = 1;
    bool operator==(const Pose&) const = default;
};

struct Layout {
    std::array<Pose, Count> parts{};
    std::array<float, 6> button_x{}, button_y{};
    float overall = 1, padding_all = 0, top = 0, bottom = 0, left = 0, right = 0, banner_y = 0;
    float heart_spacing = 1, rupee_key_spacing = 0, magic_width = 1, magic_height = 1;
    float magic_one_row_y = 0, magic_two_row_y = 0;
    float textbox_y = 0, textbox_scale = 1;
    Pose n64_clock;
    float n64_carrots_y = 0;
    Pose counter, ammo;
    float digit_spacing = 0, ammo_spacing = 0;
    bool operator==(const Layout&) const = default;
};

// Snapshot of the tuned gameplay HUD. Positions are HUD pixels and sizes are
// multipliers. Both editors start at identity relative to their own reference.
inline constexpr Layout Baseline() {
    Layout l;
    l.n64_carrots_y = -32.f; // Clear the taller dial and moving hour marker.
    l.overall = 1.05f * .9f;
    l.parts[Dpad] = {-2, -6, .80f};
    l.parts[Magic] = {0, 8, 1.05f};
    l.parts[Hearts] = {-4, 1, 1.45f};
    l.parts[Buttons] = {5, 1, 1.20f};
    l.parts[Minimap].scale = 1.10f;
    l.parts[Rupees] = {-6, 0, 1.35f};
    l.parts[Minigame] = {3, 13, 1};
    l.button_x = {0, 0, 0, 0, 23, 27};
    l.button_y = {0, 0, 0, 0, -4, -5};
    l.heart_spacing = .865f;
    l.rupee_key_spacing = -2;
    l.magic_height = .95f;
    l.magic_width = 1.14f;
    l.top = -2;
    l.right = 1;
    l.counter = {.2f, .4f, .9f};
    l.digit_spacing = -.7f;
    l.ammo = {.7f, .8f, 1.2f};
    l.ammo_spacing = -4.7f;
    return l;
}

inline Pose Compose(Pose base, Pose offset) {
    return {base.x + offset.x, base.y + offset.y, base.scale * offset.scale};
}

inline Layout Compose(Layout base, const Layout& offset) {
    for (unsigned i = 0; i < Count; ++i)
        base.parts[i] = Compose(base.parts[i], offset.parts[i]);
    for (unsigned i = 0; i < ButtonKeys.size(); ++i) {
        base.button_x[i] += offset.button_x[i];
        base.button_y[i] += offset.button_y[i];
    }
    base.overall *= offset.overall;
    base.n64_clock = Compose(base.n64_clock, offset.n64_clock);
    base.n64_carrots_y += offset.n64_carrots_y;
    base.padding_all += offset.padding_all;
    base.top += offset.top;
    base.bottom += offset.bottom;
    base.left += offset.left;
    base.right += offset.right;
    base.banner_y += offset.banner_y;
    base.textbox_y += offset.textbox_y;
    base.textbox_scale *= offset.textbox_scale;
    base.heart_spacing *= offset.heart_spacing;
    base.rupee_key_spacing += offset.rupee_key_spacing;
    base.magic_one_row_y += offset.magic_one_row_y;
    base.magic_two_row_y += offset.magic_two_row_y;
    base.magic_width *= offset.magic_width;
    base.magic_height *= offset.magic_height;
    base.ammo = Compose(base.ammo, offset.ammo);
    base.counter = Compose(base.counter, offset.counter);
    base.ammo_spacing += offset.ammo_spacing;
    base.digit_spacing += offset.digit_spacing;
    return base;
}

struct SunPivot {
    static constexpr unsigned Left = 72, Top = 40, Size = 13; // Native atlas texels.
    static constexpr float Radius = Size * .5f;
    float x = 0.f, y = 0.f;
};

struct RupeeBounceMotion {
    static constexpr int MinMs = 50, MaxMs = 500;
    static constexpr float MaxHeight = 12.f;
    int duration_ms = 78;
    float height_px = 1.f;
};

// A player can keep the authored color or override it all the way to native RGB (0%).
inline constexpr float UseBannerDefault = -1.f;
inline constexpr float DefaultTimeBannerHeight = .88f;
inline constexpr float DefaultTimeBannerTextScale = .95f;

struct Options {
    Layout authored, player;
    float opacity = 1;
    float banner_darkness = UseBannerDefault;
    float time_banner_height = DefaultTimeBannerHeight;
    float time_banner_text_scale = DefaultTimeBannerTextScale;
    float magic_border_scale = 1;
    bool hide_minimap = false, hide_menu_prompts = false, mirror_item_buttons = true;
    bool use_n64_clock = false, animate_clock = false, bounce_rupees = false;
    RupeeBounceMotion rupee_motion;
    SunPivot sun_pivot;
    HudSampling::Mode filtering = HudSampling::DefaultMode;

    Layout Resolved() const {
        return Compose(Compose(Baseline(), authored), player);
    }
};

inline constexpr int LayoutVersion = 3;
inline constexpr float MinScale = .0001f;

inline void Reset(Options& o, bool player) {
    const Layout retained = player ? o.authored : o.player;
    const float border_scale = o.magic_border_scale;
    const bool prompts = o.hide_menu_prompts;
    const auto motion = o.rupee_motion;
    const auto pivot = o.sun_pivot;
    o = {};
    (player ? o.authored : o.player) = retained;
    o.hide_menu_prompts = prompts;
    if (player) {
        o.rupee_motion = motion;
        o.sun_pivot = pivot;
    } else
        o.magic_border_scale = border_scale;
}

inline std::atomic<float> opacity{1.f}, banner_y{0.f};
inline std::atomic<float> banner_darkness{UseBannerDefault};
inline std::atomic<float> time_banner_height{DefaultTimeBannerHeight};
inline std::atomic<float> time_banner_text_scale{DefaultTimeBannerTextScale};
inline std::atomic<float> textbox_y{0.f}, textbox_scale{1.f};

inline float BannerY() {
    return banner_y.load();
}

inline float Unit(float v, float fallback) {
    return std::isfinite(v) ? std::clamp(v, 0.f, 1.f) : fallback;
}

inline float Opacity() {
    return Unit(opacity.load(), 1.f);
}

inline float BannerBrightness(float darkness, float authored) {
    return darkness >= 0.f ? 1.f - Unit(darkness, 0.f) : authored;
}

inline std::atomic<bool> hide_menu_prompts{false}, hide_minimap{false}, mirror_item_buttons{false};
inline std::atomic<bool> animate_clock{false}, bounce_rupees{false};
inline std::atomic<float> sun_pivot_x{0.f}, sun_pivot_y{0.f};
inline std::atomic<int> rupee_bounce_ms{RupeeBounceMotion{}.duration_ms};
inline std::atomic<float> rupee_bounce_height{RupeeBounceMotion{}.height_px};
// CPU shortcut updates visibility immediately; the render/UI thread consumes
// the request to synchronize its checkbox and persist the ordinary HUD setting.
inline std::atomic<int> minimap_visibility_request{-1};

inline void ToggleMinimap() {
    bool before = hide_minimap.load();
    while (!hide_minimap.compare_exchange_weak(before, !before)) {
    }
    minimap_visibility_request.store(!before ? 1 : 0);
}

inline std::array<std::atomic<float>, 6> button_x{}, button_y{};
inline std::atomic<float> overall{1}, top{0}, bottom{0}, left{0}, right{0}, heart_spacing{1};
inline std::atomic<float> reference_overall{1};
inline std::atomic<float> n64_carrots_y{Baseline().n64_carrots_y};
inline std::atomic<float> n64_clock_x{0}, n64_clock_y{0}, n64_clock_scale{1};
inline std::atomic<float> magic_height_factor{1}, magic_width{1}, rupee_key_spacing{0};
inline std::atomic<float> magic_border_scale{1};
inline std::array<std::atomic<float>, Count> elements{1, 1, 1, 1, 1, 1, 1, 1, 1, 1}, x{}, y{};
inline std::atomic<float> magic_one_row_y{0}, magic_two_row_y{0};

inline float OverallScale() {
    return overall.load();
}

inline float N64ClockScale() {
    return OverallScale() * n64_clock_scale.load();
}

inline float LayoutZoom() {
    return OverallScale() / reference_overall.load();
}

inline float LocalScale(Part part) {
    return elements[part].load();
}

inline float Scale(Part part) {
    return OverallScale() * LocalScale(part);
}

inline float X(Part part) {
    return x[part].load();
}

inline float Y(Part part) {
    return y[part].load();
}

inline float Top() {
    return top.load();
}

inline float Bottom() {
    return bottom.load();
}

inline float HorizontalPadding(Part part) {
    switch (part) {
    case Dpad:
    case Magic:
    case Hearts:
    case Rupees:
        return left.load();
    case Buttons:
    case Minimap:
    case Minigame:
        return -right.load();
    default:
        return 0;
    }
}

inline void ApplyResolved(const Options& o, const Layout& l, float reference_scale = 1.f) {
    hide_minimap = o.hide_minimap;
    mirror_item_buttons = o.mirror_item_buttons;
    animate_clock = o.animate_clock;
    sun_pivot_x = o.sun_pivot.x;
    sun_pivot_y = o.sun_pivot.y;
    bounce_rupees = o.bounce_rupees;
    rupee_bounce_ms =
        std::clamp(o.rupee_motion.duration_ms, RupeeBounceMotion::MinMs, RupeeBounceMotion::MaxMs);
    rupee_bounce_height = std::clamp(o.rupee_motion.height_px, 0.f, RupeeBounceMotion::MaxHeight);
    HudSampling::active.store(o.filtering, std::memory_order_relaxed);
    opacity = Unit(o.opacity, 1.f);
    banner_darkness = o.banner_darkness;
    time_banner_height = std::clamp(o.time_banner_height, .5f, 1.f);
    time_banner_text_scale = std::clamp(o.time_banner_text_scale, .5f, 1.5f);
    hide_menu_prompts = o.hide_menu_prompts;
    banner_y = l.banner_y;
    textbox_y = l.textbox_y;
    textbox_scale = l.textbox_scale;
    for (unsigned i = 0; i < ButtonKeys.size(); ++i) {
        button_x[i] = l.button_x[i];
        button_y[i] = l.button_y[i];
    }
    reference_overall = reference_scale;
    n64_clock_x = l.n64_clock.x;
    n64_clock_y = l.n64_clock.y;
    n64_clock_scale = l.n64_clock.scale;
    n64_carrots_y = l.n64_carrots_y;
    overall = l.overall;
    top = l.top + l.padding_all;
    bottom = l.bottom + l.padding_all;
    left = l.left + l.padding_all;
    right = l.right + l.padding_all;
    magic_one_row_y = l.magic_one_row_y;
    magic_two_row_y = l.magic_two_row_y;
    magic_height_factor = l.magic_height;
    magic_width = l.magic_width;
    magic_border_scale = o.magic_border_scale;
    rupee_key_spacing = l.rupee_key_spacing;
    heart_spacing = l.heart_spacing;
    for (unsigned i = 0; i < Count; ++i) {
        elements[i] = l.parts[i].scale;
        x[i] = l.parts[i].x;
        y[i] = l.parts[i].y;
    }
}

inline void Apply(const Options& o) {
    ApplyResolved(o, o.Resolved(), Baseline().overall);
}
}
