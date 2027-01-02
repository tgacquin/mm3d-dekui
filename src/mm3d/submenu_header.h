// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/native_inventory.h"
#include "mm3d/hud_adjustments.h"
#include "mm3d/fast_time.h"
#include <mutex>
#include "mm3d/ui_layout.h"

namespace MM3D::SubmenuHeader {

struct Options {
    float width = 480.f, y = 0.f;
    float title_scale = 1.f, title_x = 0.f, title_y = 0.f;
    float time_scale = 1.f, time_x = 0.f, time_y = 0.f;
    float height = 32.f;
    bool operator==(const Options&) const = default;
};

struct Field {
    const char* label;
    const char* key;
    float Options::* member;
    float lo, hi;
};

inline constexpr std::array<Field, 9> Fields{{
    {"Background width", "header_width", &Options::width, 400, 540},
    {"Background height", "header_height", &Options::height, 12, 64},
    {"Header Y", "header_y", &Options::y, -60, 40},
    {"Title scale", "header_title_scale", &Options::title_scale, .5f, 1.3f},
    {"Title X", "header_title_x", &Options::title_x, -80, 80},
    {"Title Y", "header_title_y", &Options::title_y, -40, 40},
    {"Day/time scale", "header_time_scale", &Options::time_scale, .6f, 1.3f},
    {"Day/time X", "header_time_x", &Options::time_x, -100, 50},
    {"Day/time Y", "header_time_y", &Options::time_y, -40, 40},
}};

inline Options Original() {
    Options o;
    o.width = 400;
    return o;
}

inline Options Widescreen() {
    return {240.f * 16.f / 9.f, -6.f, .8f, -13.333333f, 1.f, 1.f, 13.333333f, 0.f};
}

inline std::mutex settings_mutex;
inline Options installed, desired;
inline std::atomic<bool> active{false};

inline void Configure(const Options& base, const Options& target) {
    std::scoped_lock lock(settings_mutex);
    installed = base;
    desired = target;
    active.store(base != target);
}

inline Options InstalledPose() {
    std::scoped_lock lock(settings_mutex);
    return installed;
}

struct ClockMotionOptions {
    bool rotate_sun = false, rock_moon = false;
    float sun_rpm = 3.f, moon_degrees = 4.f, moon_seconds = 6.f;
};

inline std::atomic<bool> rotate_sun{false}, rock_moon{false};
inline std::atomic<float> sun_rpm{3}, moon_degrees{4}, moon_seconds{6};

inline void ConfigureClock(const ClockMotionOptions& o) {
    rotate_sun = o.rotate_sun;
    rock_moon = o.rock_moon;
    sun_rpm = std::clamp(o.sun_rpm, .5f, 60.f);
    moon_degrees = std::clamp(o.moon_degrees, 0.f, 30.f);
    moon_seconds = std::clamp(o.moon_seconds, 1.f, 30.f);
}

// A negative angle hands the HUD sun back to its normal animation.
inline std::atomic<float> editor_sun_angle{-1.f};
inline std::atomic<float> editor_clock_rate{1.f};

struct ClockMotion {
    struct Cycle {
        std::optional<std::int64_t> previous;
        double phase = 0;
        bool was_moon = false;
    };

    Cycle banner_cycle, hud_cycle;

    template <class Memory>
    void Draw(Memory& memory, NativeInventory::Hook& hook, NativeInventory::U32 layout,
              std::int64_t now) {
        using namespace NativeInventory;
        const bool animate_hud = HudAdjustments::animate_clock.load();
        const float preview_angle = editor_sun_angle.load(std::memory_order_relaxed);
        const bool draw_hud = animate_hud || preview_angle >= 0.f;
        if (!draw_hud)
            hud_cycle.previous.reset();
        if (!rotate_sun && !rock_moon) {
            banner_cycle.previous.reset();
            if (!draw_hud)
                return;
        }
        if (hook.frames.empty())
            return;
        const bool hud = draw_hud && LayoutNamed(memory, layout, "Hud");
        U32 pane;
        if (hud) {
            const U32 all = VisiblePath(memory, layout + 8, {"all"});
            const U32 timer = VisiblePath(memory, all, {"timer_g"});
            pane = VisiblePath(memory, timer ? timer : all,
                               {"game_timer_g", "disp_time_g", "switch_disp_g", "icon_sun_moon",
                                "icon_sun_moon_pane"});
        } else {
            if (!LayoutNamed(memory, layout, "SubMenuTitle"))
                return;
            pane = VisiblePath(memory, layout + 8,
                               {"all", "time_g", "icon_noon_night", "icon_noon_night_pane"});
        }
        auto& [previous, phase, was_moon] = hud ? hud_cycle : banner_cycle;
        if (!pane) {
            previous.reset();
            return;
        }
        const auto read = [&](U32 at) {
            return std::bit_cast<float>(memory.Read(at).value_or(0x7fc00000));
        };
        // The HUD switches atlas rows at night. The banner switches columns.
        const float shift = read(pane + (hud ? 0x124 : 0x118));
        const bool moon = std::abs(shift - (hud ? 16.f / 256 : 24.f / 512)) < .0001f;
        if ((hud && moon && !animate_hud) || (!moon && !(std::abs(shift) < .0001f)) ||
            (!hud && !(moon ? rock_moon.load() : rotate_sun.load()))) {
            previous.reset();
            return;
        }
        const float rate = memory.Read(FastTime::ExtraTimeSpeed) == 0xffffffffu ? .5f : 1.f;
        if (preview_angle >= 0.f)
            editor_clock_rate.store(rate, std::memory_order_relaxed);
        if (!previous || now < *previous || was_moon != moon)
            phase = 0;
        else {
            const double cycles = moon ? 1. / moon_seconds.load() : sun_rpm.load() / 60.;
            phase = std::fmod(phase + double(now - *previous) * cycles * rate / 1e6, 1.);
        }
        previous = now;
        was_moon = moon;
        constexpr double tau = 6.283185307179586;
        const float angle =
            hud && !moon && preview_angle >= 0.f
                ? preview_angle
                : float(moon ? std::sin(phase * tau) * moon_degrees.load() * tau / 360.
                             : phase * tau);
        if (angle == 0)
            return;
        const U32 geo = memory.Read(pane + PaneField::Geometry).value_or(0);
        if (!Pointer(geo, 0x38) || (memory.Read(geo + 4).value_or(0) & 65535) != 6)
            return;
        // In the 24x24 cells the sun's rays meet at (12,13). The visible
        // crescent is centered near (12.75,14). Both use the sun's base UVs
        // before title_noon_night_anim translates the sample to the moon.
        // HUD offsets are measured from the center of the 13x13 native atlas cell.
        const float pivot_x = hud && !moon ? HudAdjustments::sun_pivot_x.load() : 0.f;
        const float pivot_y = hud && !moon ? HudAdjustments::sun_pivot_y.load() : 0.f;
        using Sun = HudAdjustments::SunPivot;
        const float art_u = hud ? (Sun::Left + Sun::Radius + pivot_x) / 512.f
                                : (400.f + (moon ? 12.75f : 12.f)) / 512.f;
        const float art_v =
            hud ? (Sun::Top + Sun::Radius + pivot_y) / 256.f : (moon ? 14.f : 13.f) / 128.f;
        const float du = read(geo + 0x30), dv = read(geo + 0x34);
        if (!(du > 0.f && dv > 0.f))
            return;
        // Use the drawn UV span, including the half-texel inset for linear filtering.
        const float x =
            read(geo + RectField::X) + read(geo + RectField::Width) * (art_u - read(geo + 0x28)) / du;
        const float y =
            read(geo + RectField::Y) + read(geo + RectField::Height) * (art_v - read(geo + 0x2c)) / dv;
        const float cx = read(pane + PaneField::TranslateX) + read(pane + PaneField::XX) * x +
                         read(pane + PaneField::XY) * y;
        const float cy = read(pane + PaneField::TranslateY) + read(pane + PaneField::YX) * x +
                         read(pane + PaneField::YY) * y;
        const float c = std::cos(angle), s = std::sin(angle);
        std::vector<U32> seen;
        std::vector<NativeInventory::Hook::Write> writes;
        if (!hook.Transform(memory, pane, writes, seen,
                            {c, -s, s, c, cx - c * cx + s * cy, cy - s * cx - c * cy}))
            return;
        for (auto w : writes)
            memory.Write(w.address, w.after);
        hook.frames.back().insert(hook.frames.back().end(), writes.begin(), writes.end());
    }
};

// The notebook's cursor can cross the banner on a page jump. Use the live
// plate transform so the visible edge follows its slide and the editor pose.
template <class Memory>
std::optional<float> PlateBottom(Memory& memory, NativeInventory::U32 layout) {
    using namespace NativeInventory;
    const U32 all = VisiblePath(memory, layout + 8, {"all"});
    const U32 pane = VisiblePath(memory, all, {"menu_title_base"});
    if (!pane || !memory.Read(pane + PaneField::Alpha).value_or(0))
        return {};
    const U32 geo = memory.Read(pane + PaneField::Geometry).value_or(0);
    if (!Pointer(geo, 0x28))
        return {};
    const auto read = [&](U32 at) {
        return std::bit_cast<float>(memory.Read(at).value_or(0x7fc00000));
    };
    float y = read(pane + PaneField::TranslateY), height = read(geo + RectField::Height);
    if (active.load()) {
        std::scoped_lock lock(settings_mutex);
        y += read(all + PaneField::YY) * (desired.y - installed.y);
        if (desired.height != installed.height)
            height = desired.height;
    }
    const float bottom = y + read(pane + PaneField::YY) * (read(geo + RectField::Y) + height);
    return std::isfinite(bottom) ? std::optional<float>(bottom) : std::nullopt;
}

struct BarShadow {
    NativeInventory::PanelRect box;
    float u, span, alpha;
};

// Clip both the rectangle and the native 12-texel fade to the moving bar.
// Gear slides sideways with its panel. Items and Masks slide vertically.
template <class Memory>
std::optional<BarShadow> ReadBarShadow(Memory& memory, const NativeInventory::Hook& hook,
                                      NativeInventory::PanelFace face) {
    using namespace NativeInventory;
    if (!bar_header_shadow || !face.box.Visible() ||
        !LayoutNamed(memory, hook.transition_header, "SubMenuTitle"))
        return {};
    const auto bottom = PlateBottom(memory, hook.transition_header);
    const float depth = bar_shadow_depth.load(), opacity = bar_shadow_opacity.load();
    if (!bottom || !(depth > 0 && depth <= 24 && opacity > 0 && opacity <= 1))
        return {};
    const float edge = *bottom + (hook.slide_active ? hook.bar_slide_y - hook.header_native_y : 0);
    auto box = face.box;
    box.top = std::max(box.top, edge);
    box.bottom = std::min(box.bottom, edge + depth);
    if (!box.Visible())
        return {};
    const float rate = 12.f / (256.f * depth);
    return BarShadow{box, 2.5f / 256.f + (box.top - edge) * rate,
                     (box.bottom - box.top) * rate, opacity * face.opacity};
}

// The equipped bar normally hides its side shadow when rotated horizontally.
// Reuse that pane between the two green backplates and the button artwork.
template <class Memory>
void DrawBarShadow(Memory& memory, NativeInventory::Hook& hook) {
    using namespace NativeInventory;
    if (!bar_header_shadow || !hook.frame_bar || hook.gear || hook.pass != 3 ||
        hook.frames.empty() || hook.frames.back().empty() || !hook.CurrentPanel(memory))
        return;
    const U32 attach = VisiblePath(memory, hook.panel + 8, {"all", "right_item_set_l"});
    const U32 strip = attach ? memory.Read(attach + PaneField::ChildLayout).value_or(0) : 0;
    if (!LayoutNamed(memory, strip, "ItemIconSet2"))
        return;
    const U32 group = VisiblePath(memory, strip + 8, {"all"});
    if (!group)
        return;
    const U32 left = VisiblePath(memory, group, {"panel_base_r0"});
    const U32 right = VisiblePath(memory, group, {"panel_base_r1"});
    const auto a = ReadPanelFace(memory, left), b = ReadPanelFace(memory, right);
    if (!a.box.Visible() || !b.box.Visible())
        return;
    const PanelRect bar{std::min(a.box.left, b.box.left), std::max(a.box.top, b.box.top),
                        std::max(a.box.right, b.box.right), std::min(a.box.bottom, b.box.bottom)};
    const auto shadow = ReadBarShadow(memory, hook, {bar, a.scale, std::min(a.opacity, b.opacity)});
    if (!shadow)
        return;
    const auto& rect = shadow->box;

    // Native traversal draws the last child first. Preserve the relative order
    // of every button, icon and label, even if the strip has extra children.
    const U32 list = memory.Read(group + PaneField::Children).value_or(0);
    const U32 count = memory.Read(group + PaneField::ChildCount).value_or(0);
    if (count < 3 || count > 64 || !Pointer(list, count * 4))
        return;
    U32 pane = 0;
    std::vector<U32> order;
    for (U32 i = 0; i < count; ++i) {
        const U32 child = memory.Read(list + 4 * i).value_or(0);
        if (!Pointer(child, PaneField::Size))
            return;
        if (Named(memory, child, "shadow_pane01"))
            pane = child;
        else if (child != left && child != right)
            order.push_back(child);
    }
    if (!pane || order.size() + 3 != count)
        return;
    order.insert(order.end(), {pane, left, right});
    const U32 geo = memory.Read(pane + PaneField::Geometry).value_or(0);
    if (!Pointer(geo, RectField::Size) || (memory.Read(geo + 4).value_or(0) & 0xffff) != 6)
        return;

    std::vector<Hook::Write> writes;
    for (U32 i = 0; i < count; ++i)
        if (!hook.Stage(memory, writes, list + i * 4, order[i]))
            return;
    if (!hook.Stage(memory, writes, pane + PaneField::Flags,
                    memory.Read(pane + PaneField::Flags).value_or(0) | 1))
        return;
    const auto set = [&](U32 at, float v) {
        return hook.Stage(memory, writes, at, std::bit_cast<U32>(v));
    };
    // Rotate the native horizontal alpha ramp down the strip.
    const float height = rect.bottom - rect.top;
    if (!set(geo + RectField::X, 0) || !set(geo + RectField::Y, 0) || !set(geo + RectField::Width, 1) ||
        !set(geo + RectField::Height, 1) || !set(geo + 0x28, shadow->u) ||
        !set(geo + 0x30, shadow->span) || !set(pane + PaneField::XX, 0) ||
        !set(pane + PaneField::XY, rect.left - rect.right) ||
        !set(pane + PaneField::TranslateX, rect.right) || !set(pane + PaneField::YX, height) ||
        !set(pane + PaneField::YY, 0) || !set(pane + PaneField::TranslateY, rect.top) ||
        !set(pane + PaneField::Alpha, shadow->alpha))
        return;
    for (const auto& w : writes)
        memory.Write(w.address, w.after);
    auto& frame = hook.frames.back();
    frame.insert(frame.end(), writes.begin(), writes.end());
}

// Compose with the parent's current world pose, including its native entrance,
// exit and the Items/Masks strip slide. The inventory draw restores every write.
template <class Memory>
void Draw(Memory& memory, NativeInventory::Hook& hook, NativeInventory::U32 layout) {
    using namespace NativeInventory;
    if (layout == hook.panel)
        DrawBarShadow(memory, hook);
    if (!active.load() || !LayoutNamed(memory, layout, "SubMenuTitle") || hook.frames.empty())
        return;
    const U32 all = VisiblePath(memory, layout + 8, {"all"});
    if (!all)
        return;
    Options base, target;
    {
        std::scoped_lock lock(settings_mutex);
        base = installed;
        target = desired;
    }
    const auto scalar = [&](U32 at) {
        return std::bit_cast<float>(memory.Read(at).value_or(0x7fc00000u));
    };
    const float px = scalar(all + PaneField::TranslateX), py = scalar(all + PaneField::TranslateY);
    const float xx = scalar(all + PaneField::XX), xy = scalar(all + PaneField::XY),
                yx = scalar(all + PaneField::YX), yy = scalar(all + PaneField::YY);
    std::vector<Hook::Write> writes;
    std::vector<U32> seen;
    const auto group = [&](U32 node, float ratio, float dx, float dy) {
        if (ratio == 1.f && dx == 0.f && dy == 0.f)
            return true;
        return hook.Transform(memory, node, writes, seen,
                              {ratio, 0, 0, ratio, px * (1 - ratio) + xx * dx + xy * dy,
                               py * (1 - ratio) + yx * dx + yy * dy});
    };

    bool valid = true;
    VisibleChildren(memory, all, [&](U32 node) {
        if (!valid)
            return;
        const bool plate = Named(memory, node, "menu_title_base"),
                   shadow = Named(memory, node, "ber_shadow");
        if (plate || shadow) {
            const U32 geo = memory.Read(node + PaneField::Geometry).value_or(0);
            if (!Pointer(geo, 0x28)) {
                valid = false;
                return;
            }
            const auto set = [&](U32 offset, float value) {
                return hook.Stage(memory, writes, geo + offset, std::bit_cast<U32>(value));
            };
            if (target.width != base.width) {
                valid = set(0x14, (400.f - target.width) * .5f - (shadow ? 10.f : 0.f)) &&
                        set(0x20, target.width + (shadow ? 20.f : 0.f));
            }
            if (valid && target.height != base.height)
                valid = shadow ? set(0x18, target.height) : set(0x24, target.height);
            if (valid)
                valid = group(node, 1.f, 0.f, target.y - base.y);
            return;
        }
        const bool clock = Named(memory, node, "time_g"), title = Named(memory, node, "title_text");
        if (!clock && !title && !Named(memory, node, "title_text_hint_menu") &&
            !Named(memory, node, "icon_comp_g"))
            return;
        const float sx = clock ? 400.f : (title ? 6.f : 4.f), sy = clock ? 14.f : 4.f;
        const float ratio =
            clock ? target.time_scale / base.time_scale : target.title_scale / base.title_scale;
        // Scaling around the fixed title/clock anchor contributes anchor * (1-ratio).
        const float dx = (clock ? target.time_x : target.title_x) -
                         ratio * (clock ? base.time_x : base.title_x) + sx * (1 - ratio);
        const float dy = target.y + (clock ? target.time_y : target.title_y) -
                         ratio * (base.y + (clock ? base.time_y : base.title_y)) + sy * (1 - ratio);
        valid = group(node, ratio, dx, dy);
    });
    if (!valid)
        return;
    for (const auto& w : writes)
        memory.Write(w.address, w.after);
    auto& frame = hook.frames.back();
    frame.insert(frame.end(), writes.begin(), writes.end());
}
} // namespace MM3D::SubmenuHeader
