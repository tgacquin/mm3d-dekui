// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/guest_addresses.h"
#include "mm3d/native_inventory.h"
#include "mm3d/native_startup.h"
#include "mm3d/file_particles.h"
#include "mm3d/file_name_outline.h"
#include "mm3d/file_select_shading.h"
#include "mm3d/hud_appearance.h"
#include "mm3d/ui_layout.h"

namespace MM3D::NativeFileSelect {

using namespace NativeInventory;

enum Part : unsigned { Summary, Files, Prompt, Actions, Popup, Count };

struct HeaderBackground {
    float x = 0, y = 0, scale_x = 1, scale_y = 1;
};

struct HeaderTitle {
    float x = 0, y = 0, scale = 1;
};

struct Options {
    bool enabled = true;
    float stone_spacing = 0.f;
    float entrance_ease = 2.f, detail_ease = 3.f;
    float focus_growth = .05f, focus_seconds = .1f;
    bool brown_panels = true;
    FileParticles::Settings particles, secondary_particles = FileParticles::SecondaryDefaults;
    FileSelectShading::Settings shading;
    std::array<float, 2> panel_darkness{.6f, .6f};
    HeaderBackground header;
    HeaderTitle title;
    NameKeyboard::Pose keyboard;
    std::array<float, 3> keyboard_shadow_color{};
    std::array<float, 3> keyboard_caret_color{244.f / 255, 241.f / 255, 214.f / 255};
    std::array<float, 3> keyboard_line_color{219.f / 255, 220.f / 255, 211.f / 255};
    std::array<GearMenu::Pose, Count> poses{
        {{170, 32, .65f}, {0, 35, .55f}, {0, 32, .55f}, {0, 35, .55f}, {40, 0, 1.f}}};
};

inline std::mutex keyboard_style_mutex;
inline NameKeyboard::Pose keyboard_pose;
inline std::array<float, 3> keyboard_shadow_color{};
inline std::atomic<bool> enabled{true};
inline std::atomic<float> stone_spacing{0.f};
inline std::atomic<float> entrance_ease{2.f}, detail_ease{3.f}, focus_growth{.05f},
    focus_seconds{.1f};
inline std::array<std::atomic<float>, 2> panel_darkness{.6f, .6f};
inline std::atomic<bool> brown_panels{true};
inline std::atomic<float> header_x{0}, header_y{0}, header_scale_x{1}, header_scale_y{1};
inline std::atomic<float> title_x{0}, title_y{0}, title_scale{1};
inline std::array<GearMenu::AtomicPose, Count> poses;

inline void Apply(const Options& o) {
    {
        std::scoped_lock lock(keyboard_style_mutex);
        keyboard_pose = o.keyboard;
        keyboard_shadow_color = o.keyboard_shadow_color;
    }
    FileParticles::Apply({o.particles, o.secondary_particles});
    FileSelectShading::Apply(o.shading);
    enabled = o.enabled;
    stone_spacing = o.stone_spacing;
    entrance_ease = o.entrance_ease;
    detail_ease = o.detail_ease;
    focus_growth = o.focus_growth;
    focus_seconds = o.focus_seconds;
    brown_panels = o.brown_panels;
    for (unsigned i = 0; i < 2; ++i)
        panel_darkness[i] = o.panel_darkness[i];
    header_x = o.header.x;
    header_y = o.header.y;
    header_scale_x = o.header.scale_x;
    header_scale_y = o.header.scale_y;
    title_x = o.title.x;
    title_y = o.title.y;
    title_scale = o.title.scale;
    for (unsigned i = 0; i < Count; ++i) {
        poses[i].x = o.poses[i].x;
        poses[i].y = o.poses[i].y;
        poses[i].scale = o.poses[i].scale;
    }
}

struct Hook {
    NativeInventory::Hook helper;
    U32 panel = 0, summary = 0, popup = 0, pass = ~0u;
    U32 returning_panel = 0, last_exit_sky = 0, exit_sky = 0, exit_group = 0, exit_pane = 0,
        sky_art = 0;
    float exit_cover = 0.f;
    unsigned selected_slot = 3;
    bool active = false, wide = false;
    bool header_active = false;
    const char* route_status = "not observed";
    const char* last_route_status = nullptr;
    float visibility = 1.f, frame_spacing = 0;
    float prompt_opacity = 1.f, stone_opacity = 1.f, backdrop_opacity = 1.f;
    std::array<float, 3> stone_y{}, stone_native_x{};
    bool presentation = false, stone_anchors = false;
    float cursor_steps_remaining = 0;

    float CursorOffset() const {
        return stone_anchors ? cursor_steps_remaining * (stone_y[1] - stone_y[0]) : 0.f;
    }

    bool entrance_active = false, entrance_pending = false;
    U32 entrance_panel = 0;
    float entrance_first_time = 0, entrance_last_time = -1;
    std::array<float, 3> stone_slide{};
    float detail_progress = 0, files_slide = 0, summary_slide = 0, actions_slide = 0,
          start_native_x = 0;
    std::array<GearMenu::Pose, Count> frame{};
    using Write = NativeInventory::Hook::Write;
    std::vector<std::vector<Write>> frames;

    enum Target : unsigned { Start = 3, Copy, Erase, NoTarget };

    static constexpr std::array<const char*, 3> Buttons{"btn_start_g", "btn_copy_g",
                                                        "btn_delete_g"};
    // Centers of the native button frames inside start_g (FileSelect.mfl).
    static constexpr std::array<std::array<float, 2>, 3> Centers{
        {{160, 88}, {108, 137}, {212, 137}}};
    static constexpr std::array<const char*, 4> CursorNames{"cursor_option_g", "cursor_copy_del_g",
                                                            "cursor_start_g", "cursor_plate_g"};
    std::array<float, NoTarget> focus_amount{};
    std::array<float, 3> name_exit{};
    float growth = 0;
    U32 focus_owner = 0, background = 0;
    int64_t focus_time = 0;
    unsigned background_draw = 0, panel_copies = 0;
    FileSelectShading::Settings shading;
    std::vector<FileSelectShading::Pane> shadows, backdrop;

    template <class Memory>
    float Coordinate(Memory& memory, U32 at) const {
        return std::bit_cast<float>(memory.Read(at).value_or(0));
    }

    void AdvanceFocus(unsigned target, int64_t now) {
        if (panel != focus_owner || now < focus_time) {
            focus_amount = {};
            focus_time = now;
        }
        focus_owner = panel;
        const float seconds = focus_seconds.load();
        const float step =
            seconds > 0 ? std::clamp(float(now - focus_time) / (1e6f * seconds), 0.f, 1.f) : 1.f;
        focus_time = now;
        for (unsigned i = 0; i < focus_amount.size(); ++i)
            focus_amount[i] =
                growth > 0 ? std::clamp(focus_amount[i] + (target == i ? step : -step), 0.f, 1.f)
                           : 0.f;
    }

    void Grow(NativeInventory::Hook::Affine& pose, unsigned target, float cx, float cy) const {
        if (target >= NoTarget)
            return;
        const float t = focus_amount[target], extra = growth * t * t * (3 - 2 * t);
        pose.tx -= pose.xx * extra * cx;
        pose.ty -= pose.yy * extra * cy;
        pose.xx *= 1 + extra;
        pose.yy *= 1 + extra;
    }

    template <class Memory>
    unsigned StoneAtCursor(Memory& memory, U32 cursor) {
        if (!stone_anchors)
            return NoTarget;
        const float y =
            CursorTop(memory, cursor).value_or(Coordinate(memory, cursor + PaneField::TranslateY)) +
            CursorOffset();
        if (!std::isfinite(y))
            return NoTarget;
        unsigned nearest = 0;
        for (unsigned i = 1; i < 3; ++i)
            if (std::abs(y - stone_y[i]) < std::abs(y - stone_y[nearest]))
                nearest = i;
        return nearest;
    }

    template <class Memory>
    unsigned Highlight(Memory& memory, U32 group) {
        if (!group || !(memory.Read(group + PaneField::Flags).value_or(0) & PaneField::Visible) ||
            entrance_pending)
            return NoTarget;
        auto list = memory.Read(group + PaneField::Children);
        if (!list || memory.Read(group + PaneField::ChildCount) != 4 || !Pointer(*list, 16))
            return NoTarget;
        unsigned selected = NoTarget;
        for (unsigned i = 0; i < 4; ++i) {
            const U32 cursor = memory.Read(*list + 4 * i).value_or(0);
            if (!cursor || !(memory.Read(cursor + PaneField::Flags).value_or(0) & PaneField::Visible))
                continue;
            if (selected != NoTarget)
                return NoTarget;
            if (Named(memory, cursor, CursorNames[0]))
                return NoTarget;
            else if (Named(memory, cursor, CursorNames[1])) {
                // switch_cursor_defomation moves this branch by 104 for Erase.
                selected = Coordinate(memory, cursor + PaneField::TranslateX) -
                                       Coordinate(memory, group + PaneField::TranslateX) >
                                   52
                               ? Erase
                               : Copy;
            } else if (Named(memory, cursor, CursorNames[2]))
                selected = Start;
            else if (Named(memory, cursor, CursorNames[3]))
                selected = StoneAtCursor(memory, cursor);
        }
        return selected;
    }

    template <class Memory>
    void ReadPresentation(Memory& memory) {
        presentation = false;
        detail_progress = files_slide = summary_slide = actions_slide = start_native_x = 0;
        entrance_active = entrance_pending = false;
        stone_slide = {};
        cursor_steps_remaining = 0;
        auto widgets = memory.Read(panel + 0x154), count = memory.Read(panel + 0x158);
        if (!widgets || !count || *count > 512 || !Pointer(*widgets, *count * 4))
            return;
        bool cards_hidden = false;
        for (unsigned i = 0; i < *count; ++i) {
            auto node = memory.Read(*widgets + 4 * i);
            if (!node || !Named(memory, *node, "null_plate_g"))
                continue;
            auto flags = memory.Read(*node + PaneField::Flags);
            if (!flags)
                return;
            cards_hidden = !(*flags & 1);
        }
        unsigned found = 0;
        for (unsigned i = 0; i < *count; ++i) {
            auto node = memory.Read(*widgets + 4 * i);
            if (!node)
                continue;
            for (unsigned slot = 0; slot < 3; ++slot) {
                const char* names[] = {"plate_x_n", "plate_y_n", "plate_z_n"};
                if (!Named(memory, *node, names[slot]))
                    continue;
                if (cards_hidden) {
                    stone_native_x[slot] = -320;
                    found |= 1u << slot;
                    continue;
                }
                auto wx = memory.Read(*node + PaneField::TranslateX);
                if (!wx)
                    return;
                float x = std::bit_cast<float>(*wx);
                if (!std::isfinite(x) || x < -306.1f || x > 334.1f)
                    return;
                stone_native_x[slot] = x - 14;
                found |= 1u << slot;
            }
            if (Named(memory, *node, "start_g")) {
                auto wx = memory.Read(*node + PaneField::TranslateX);
                if (!wx)
                    return;
                start_native_x = std::bit_cast<float>(*wx);
                if (!std::isfinite(start_native_x))
                    return;
            }
        }
        if (found != 7)
            return;
        // Options returns to the selected-file view with the card group hidden.
        // Its dormant matrices cannot identify the active presentation endpoint.
        // Endpoint fallback also handles an inactive/unbound choose-file player.
        detail_progress = std::clamp(-stone_native_x[0] / 320.f, 0.f, 1.f);
        bool entrance = false, selection = false;
        float entrance_time = 0;
        auto players = memory.Read(panel + 0x14c), n = memory.Read(panel + 0x150);
        if (players && n && *n <= 64 && Pointer(*players, *n * 4))
            for (unsigned i = 0; i < *n; ++i) {
                auto player = memory.Read(*players + 4 * i);
                if (!player || !Pointer(*player, 0x18))
                    continue;
                auto anim = memory.Read(*player + 0xc), time = memory.Read(*player + 0x10);
                if (!anim || !time || !Pointer(*anim, 0x18))
                    continue;
                auto name = memory.Read(*anim + 8);
                if (!name)
                    continue;
                // These two tracks move cursor_g one row in one authored frame.
                // Draw the selected endpoint on every subframe of that move.
                const bool down = DialogueScale::Name(memory, *name, "frame_fall_ani");
                if (down || DialogueScale::Name(memory, *name, "frame_rise_ani")) {
                    const float t = std::bit_cast<float>(*time);
                    if (t >= 0.f && t < 1.f)
                        cursor_steps_remaining = (down ? 1.f : -1.f) * (1.f - t);
                }
                if (DialogueScale::Name(memory, *name, "in_menu_fileselect_ani")) {
                    const float f = std::bit_cast<float>(*time);
                    if (std::isfinite(f) && f >= 0 && f <= 10) {
                        entrance = true;
                        entrance_time = f;
                    }
                }
                for (unsigned slot = 0; slot < 3; ++slot) {
                    const char* ins[] = {"in_f1_to_start", "in_f2_to_start", "in_f3_to_start"};
                    const char* outs[] = {"out_f1_to_start", "out_f2_to_start", "out_f3_to_start"};
                    const bool enter = DialogueScale::Name(memory, *name, ins[slot]);
                    if (!enter && !DialogueScale::Name(memory, *name, outs[slot]))
                        continue;
                    const float f = std::bit_cast<float>(*time),
                                duration = enter && slot == 0 ? 7.f : 6.f;
                    if (!std::isfinite(f) || f < 0 || f > duration)
                        continue;
                    const float t = std::clamp(f / duration, 0.f, 1.f);
                    const float ease = 1 - std::pow(1 - t, detail_ease.load());
                    selected_slot = slot;
                    selection = true;
                    detail_progress = enter ? ease : 1 - ease;
                }
            }
        if (entrance && !selection) {
            entrance_active = true;
            detail_progress = 0;
            // The original three tracks run at frames 0..6, 2..8 and 4..10.
            // Seed the first submitted pose offscreen even when the guest has
            // already advanced its animation before the first draw.
            if (entrance_panel != panel || entrance_last_time < 0 ||
                entrance_time < entrance_last_time)
                entrance_first_time = std::min(entrance_time, 5.f);
            entrance_panel = panel;
            entrance_last_time = entrance_time;
            float ease = entrance_ease.load();
            ease = std::isfinite(ease) ? std::clamp(ease, 1.f, 3.f) : 2.f;
            const auto& p = frame[Files];
            // Includes the widened right edge and margin for the plate rim.
            // Travel is independent of the user-scaled native 320px movement.
            const float distance = std::max(0.f, 448.f - p.x + 32.f * p.scale);
            for (unsigned i = 0; i < 3; ++i) {
                const float begin = entrance_first_time + 2 * i, end = 6.f + 2 * i;
                const float t = std::clamp((entrance_time - begin) / (end - begin), 0.f, 1.f);
                stone_slide[i] = distance * std::pow(1 - t, ease);
            }
            entrance_pending = entrance_time < 10;
        } else {
            entrance_panel = 0;
            entrance_last_time = -1;
        }
        files_slide =
            -(32 + std::max(0.f, frame[Files].x + 320 * frame[Files].scale)) * detail_progress;
        summary_slide = -(32 + std::max(0.f, frame[Summary].x + 400 * frame[Summary].scale)) *
                        (1 - detail_progress);
        actions_slide = (459 - std::min(0.f, frame[Actions].x)) * (1 - detail_progress);
        presentation = true;
    }

    NativeInventory::Hook::Affine Mapping(unsigned role) const {
        const auto& p = frame[role];
        // Before the native entrance settles (including out-of-range stone X),
        // the summary must already be offscreen, never at its configured destination.
        const float dx =
            role == Summary
                ? (presentation ? summary_slide : -(32 + std::max(0.f, p.x + 400 * p.scale)))
                : (presentation && role == Files ? files_slide : 0);
        return {p.scale, 0, 0, p.scale, p.x + dx, p.y};
    }

    template <class Memory>
    bool StoneAnchors(Memory& memory, U32 group) {
        route_status = "file plate anchors";
        stone_anchors = false;
        auto flags = memory.Read(group + PaneField::Flags);
        if (!flags)
            return false;
        // out_for_option/in_for_option hide null_plate_g. Native calculation
        // can leave its dormant cards with stale/unordered transforms; they
        // must not veto the visible summary, prompt and action-button layout.
        if (!(*flags & 1))
            return true;
        auto count = memory.Read(group + PaneField::ChildCount),
             list = memory.Read(group + PaneField::Children);
        if (!count || *count != 3 || !list || !Pointer(*list, 12))
            return false;
        for (unsigned i = 0; i < 3; ++i) {
            auto child = memory.Read(*list + i * 4);
            if (!child)
                return false;
            auto layout = memory.Read(*child + PaneField::ChildLayout),
                 y = memory.Read(*child + PaneField::TranslateY);
            if (!layout || !LayoutNamed(memory, *layout, "FilePlate") || !y)
                return false;
            stone_y[i] = std::bit_cast<float>(*y);
            if (!std::isfinite(stone_y[i]) || (i && stone_y[i] <= stone_y[i - 1]))
                return false;
        }
        stone_anchors = true;
        return true;
    }

    template <class Memory>
    bool Stones(Memory& memory, U32 group, std::vector<Write>& writes, std::vector<U32>& seen,
                bool gather = false) {
        auto flags = memory.Read(group + PaneField::Flags);
        if (!flags)
            return false;
        if (!(*flags & 1))
            return true;
        if (!gather && name_exit == std::array<float, 3>{} && frame_spacing == 0 && !presentation &&
            std::none_of(focus_amount.begin(), focus_amount.begin() + 3,
                         [](float t) { return t > 0; }))
            return helper.Transform(memory, group, writes, seen, Mapping(Files));
        seen.push_back(group); // The shared native exit cover also fades the group itself.
        auto list = memory.Read(group + PaneField::Children);
        if (!list)
            return false;
        for (unsigned i = 0; i < 3; ++i) {
            auto child = memory.Read(*list + i * 4);
            if (!child)
                return false;
            auto pose = Mapping(Files);
            pose.ty += i * frame_spacing * pose.yy;
            if (presentation)
                pose.tx -= pose.xx * stone_native_x[i];
            if (entrance_active)
                pose.tx += stone_slide[i];
            pose.tx -= name_exit[i];
            // FilePlate starts at (14,46) inside the 300x56 cursor frame.
            Grow(pose, i, Coordinate(memory, *child + PaneField::TranslateX) + 146,
                 Coordinate(memory, *child + PaneField::TranslateY) + 24);
            if (gather && (memory.Read(*child + PaneField::Flags).value_or(0) & PaneField::Visible)) {
                const U32 card = memory.Read(*child + PaneField::ChildLayout).value_or(0);
                const U32 root = NativeInventory::VisiblePath(memory, card + 8, {"all"});
                FileSelectShading::AddShadow(memory, root, pose, "bb_file_plate",
                                             shading.shadow_opacity, shadows);
            }
            if (!helper.Transform(memory, *child, writes, seen, pose))
                return false;
        }
        return true;
    }

    template <class Memory>
    std::optional<float> CursorTop(Memory& memory, U32 group) {
        auto list = memory.Read(group + PaneField::Children),
             count = memory.Read(group + PaneField::ChildCount);
        if (!list || !count || *count > 32 || !Pointer(*list, *count * 4))
            return {};
        for (unsigned i = 0; i < *count; ++i) {
            auto base = memory.Read(*list + i * 4);
            if (!base || !Named(memory, *base, "cursor_base"))
                continue;
            auto panes = memory.Read(*base + 0x14), n = memory.Read(*base + 0x18);
            if (!panes || !n || !*n || *n > 32 || !Pointer(*panes, *n * 4))
                return {};
            std::optional<float> top;
            for (unsigned j = 0; j < *n; ++j) {
                auto pane = memory.Read(*panes + j * 4);
                if (!pane)
                    return {};
                auto rect = memory.Read(*pane + PaneField::Geometry);
                if (!rect || !Pointer(*rect, 0x28))
                    return {};
                std::array<float, 7> v{};
                const std::array<U32, 7> at{*rect + RectField::X,         *rect + RectField::Y,
                                            *rect + RectField::Width,     *rect + RectField::Height,
                                            *pane + PaneField::YX,        *pane + PaneField::YY,
                                            *pane + PaneField::TranslateY};
                for (unsigned k = 0; k < at.size(); ++k) {
                    auto word = memory.Read(at[k]);
                    if (!word)
                        return {};
                    v[k] = std::bit_cast<float>(*word);
                    if (!std::isfinite(v[k]))
                        return {};
                }
                for (float x : {v[0], v[0] + v[2]})
                    for (float y : {v[1], v[1] + v[3]}) {
                        const float cy = v[4] * x + v[5] * y + v[6];
                        top = top ? std::min(*top, cy) : cy;
                    }
            }
            return top;
        }
        return {};
    }

    template <class Memory>
    bool Cursors(Memory& memory, U32 group, std::vector<Write>& writes, std::vector<U32>& seen,
                 bool hide_stone_cursor = false) {
        route_status = "cursor branches";
        auto count = memory.Read(group + PaneField::ChildCount),
             list = memory.Read(group + PaneField::Children);
        if (!count || *count != 4 || !list || !Pointer(*list, 16))
            return false;
        unsigned found = 0;
        for (unsigned i = 0; i < 4; ++i) {
            auto child = memory.Read(*list + i * 4);
            if (!child)
                return false;
            int role = -1;
            for (unsigned j = 0; j < 4; ++j)
                if (Named(memory, *child, CursorNames[j]))
                    role = j;
            if (role < 0 || (found & (1u << role)))
                return false;
            found |= 1u << role;
            if (role == 0 || (role == 3 && (entrance_pending || hide_stone_cursor))) {
                auto flags = memory.Read(*child + PaneField::Flags);
                if (!flags || !helper.Stage(memory, writes, *child + PaneField::Flags,
                                            *flags & ~PaneField::Visible))
                    return false;
                continue;
            }
            auto pose = Mapping(role == 3 ? Files : Actions);
            if (role == 3 && stone_anchors) {
                const unsigned slot = StoneAtCursor(memory, *child);
                if (slot < 3) {
                    pose.tx -= name_exit[slot];
                    pose.ty += (slot * frame_spacing + CursorOffset()) * pose.yy;
                    Grow(pose, slot, Coordinate(memory, *child + PaneField::TranslateX) + 160,
                         stone_y[slot] + 24 - CursorOffset());
                }
            } else if (role < 3) {
                if (presentation && role == 2)
                    pose.tx += actions_slide - pose.xx * start_native_x;
                const unsigned target =
                    role == 2
                        ? Start
                              : (Coordinate(memory, *child + PaneField::TranslateX) -
                                             Coordinate(memory, group + PaneField::TranslateX) >
                                         52
                                     ? Erase
                                     : Copy);
                const auto center = Centers[target - Start];
                const float cx = (role == 1 ? Centers[Copy - Start][0] : center[0]) +
                                 Coordinate(memory, *child + PaneField::TranslateX);
                Grow(pose, target, cx, center[1] + Coordinate(memory, *child + PaneField::TranslateY));
            }
            if (!helper.Transform(memory, *child, writes, seen, pose))
                return false;
        }
        return found == 15;
    }

    template <class Memory>
    bool ActionsWithFocus(Memory& memory, U32 group, const NativeInventory::Hook::Affine& pose,
                          std::vector<Write>& writes, std::vector<U32>& seen, bool gather) {
        const auto count = memory.Read(group + PaneField::ChildCount),
                   list = memory.Read(group + PaneField::Children);
        if (!count || !list || !*count || *count > 32 || !Pointer(*list, *count * 4))
            return helper.Transform(memory, group, writes, seen, pose);
        seen.push_back(group);
        for (unsigned i = 0; i < *count; ++i) {
            const auto child = memory.Read(*list + i * 4);
            if (!child)
                return false;
            if (Named(memory, *child, "btn_option_g")) {
                const auto flags = memory.Read(*child + PaneField::Flags);
                if (!flags || !helper.Stage(memory, writes, *child + PaneField::Flags,
                                            *flags & ~PaneField::Visible))
                    return false;
                continue;
            }
            auto mapping = pose;
            for (unsigned j = 0; j < Buttons.size(); ++j)
                if (Named(memory, *child, Buttons[j])) {
                    Grow(mapping, Start + j,
                         Coordinate(memory, *child + PaneField::TranslateX) + Centers[j][0],
                         Coordinate(memory, *child + PaneField::TranslateY) + Centers[j][1]);
                    if (gather &&
                        (memory.Read(group + PaneField::Flags).value_or(0) & PaneField::Visible))
                        FileSelectShading::AddShadow(memory, *child, mapping, "bb_btn_",
                                                     shading.shadow_opacity, shadows);
                    break;
                }
            if (!helper.Transform(memory, *child, writes, seen, mapping))
                return false;
        }
        return true;
    }

    // The nine-slice corners give the actual center while the native saving
    // window scales in. Its animated widget origin is a different pivot.
    struct PopupBounds {
        float left, top, right, bottom;

        NativeInventory::Hook::Affine Center(NativeInventory::Hook::Affine pose) const {
            pose.tx += pose.xx * (160.f - (left + right) * .5f);
            pose.ty += pose.yy * (120.f - (top + bottom) * .5f);
            return pose;
        }
    };

    template <class Memory>
    std::optional<PopupBounds> WindowBounds(Memory& memory, U32 group) {
        const U32 first = VisiblePath(memory, group, {"window_pane00"});
        const U32 last = VisiblePath(memory, group, {"window_pane08_g", "window_pane08"});
        const auto corner = [&](U32 node, bool far, float& x, float& y) {
            const U32 rect = node ? memory.Read(node + PaneField::Geometry).value_or(0) : 0;
            if (!Pointer(rect, 0x28))
                return false;
            const float u = Coordinate(memory, rect + RectField::X) +
                            (far ? Coordinate(memory, rect + RectField::Width) : 0);
            const float v = Coordinate(memory, rect + RectField::Y) +
                            (far ? Coordinate(memory, rect + RectField::Height) : 0);
            x = Coordinate(memory, node + PaneField::TranslateX) +
                Coordinate(memory, node + PaneField::XX) * u +
                Coordinate(memory, node + PaneField::XY) * v;
            y = Coordinate(memory, node + PaneField::TranslateY) +
                Coordinate(memory, node + PaneField::YX) * u +
                Coordinate(memory, node + PaneField::YY) * v;
            return std::isfinite(x) && std::isfinite(y);
        };
        float x0, y0, x1, y1;
        if (!corner(first, false, x0, y0) || !corner(last, true, x1, y1) || x1 <= x0 || y1 <= y0)
            return {};
        return PopupBounds{x0, y0, x1, y1};
    }

    template <class Memory>
    bool PlacePopup(Memory& memory, U32 all, NativeInventory::Hook::Affine placement,
                    bool name_save, float popup_alpha, std::vector<Write>& writes,
                    std::vector<U32>& seen, bool show_dimmer = false) {
        const auto list = memory.Read(all + PaneField::Children),
                   count = memory.Read(all + PaneField::ChildCount);
        if (!list || count != 13 || !Pointer(*list, 52))
            return false;
        const auto bounds =
            name_save ? WindowBounds(memory, VisiblePath(memory, all, {"window_g"})) : std::nullopt;
        for (unsigned i = 0; i < *count; ++i) {
            auto child = memory.Read(*list + i * 4);
            if (!child)
                return false;
            if (Named(memory, *child, "black_screen_g")) {
                if (name_save) {
                    const auto flags = memory.Read(*child + PaneField::Flags);
                    if (!flags || !helper.Stage(memory, writes, *child + PaneField::Flags,
                                                *flags & ~PaneField::Visible))
                        return false;
                    continue;
                }

                // The name-confirmation track hides the dimmer after opening.
                // Pause owns the full background, so retain its entrance opacity
                // and reveal the native pane for the lifetime of this draw.
                if (show_dimmer) {
                    const auto flags = memory.Read(*child + PaneField::Flags);
                    if (!flags || !helper.Stage(memory, writes, *child + PaneField::Flags,
                                                *flags | PaneField::Visible))
                        return false;
                }

                // Native bottom dimmer is 320x240. Top spans 0..400,
                // or -13.333..413.333 with the widescreen projection.
                const float width = wide ? 240.f * 16.f / 9.f : 400.f;
                if (!helper.Transform(memory, *child, writes, seen,
                                      {width / 320.f, 0, 0, 1, (400.f - width) * .5f, 0}))
                    return false;
                continue;
            }
            auto pose = placement;
            if (name_save && (Named(memory, *child, "window_g") ||
                              Named(memory, *child, "activity_indicator"))) {
                if (!bounds) {
                    const auto flags = memory.Read(*child + PaneField::Flags);
                    if (!flags || !helper.Stage(memory, writes, *child + PaneField::Flags,
                                                *flags & ~PaneField::Visible))
                        return false;
                    continue;
                }
                pose = bounds->Center(placement);
                if (Named(memory, *child, "activity_indicator")) {
                    // PopupWindow.mfl's settled Erasing frame ends at (308,196)
                    // and its indicator is centered at (280,172). Track the
                    // animated Saving corner with that same native inset.
                    pose.tx += pose.xx * (bounds->right - 28.f -
                                          Coordinate(memory, *child + PaneField::TranslateX));
                    pose.ty += pose.yy * (bounds->bottom - 24.f -
                                          Coordinate(memory, *child + PaneField::TranslateY));
                }
            }
            if (!helper.Transform(memory, *child, writes, seen, pose))
                return false;
        }
        if (name_save && popup_alpha < 1.f)
            for (U32 node : seen) {
                const float alpha = Coordinate(memory, node + PaneField::Alpha) * popup_alpha;
                if (!helper.Stage(memory, writes, node + PaneField::Alpha, std::bit_cast<U32>(alpha)))
                    return false;
            }
        return true;
    }

    template <class Memory>
    bool Prepare(Memory& m, U32 layout, U32 screen, std::vector<Write>& writes,
                 std::optional<int64_t> focus_now = {}, bool gather = false) {
        route_status = layout == summary ? "summary geometry"
                       : layout == popup ? "popup geometry"
                                         : "file panel structure";
        std::vector<U32> seen;
        const auto keyboard = NameKeyboard::Snapshot();
        const auto& files = frame[Files];
        const float travel = std::max(480.f, files.x + 360.f * files.scale + 32.f);
        for (unsigned i = 0; i < 3; ++i)
            name_exit[i] = travel * keyboard.StoneExit(i, entrance_ease.load());
        if (layout == summary && summary) {
            if (keyboard.saving && !keyboard.entering_detail) {
                const auto flags = m.Read(layout + PaneField::RootOffset + PaneField::Flags);
                return flags &&
                       helper.Stage(m, writes, layout + PaneField::RootOffset + PaneField::Flags,
                                    *flags & ~PaneField::Visible);
            }
            const auto pose = Mapping(Summary);
            if (gather) {
                const U32 base = NativeInventory::VisiblePath(
                    m, layout + 8, {"all", "plate_detail_g", "plate_base_g"});
                FileSelectShading::AddShadow(m, base, pose, "plate_base_pane",
                                             shading.shadow_opacity, shadows);
            }
            if (screen >= 4 || !helper.Transform(m, layout + 8, writes, seen, pose))
                return false;
            // UpPlateDetail sets pixel snapping on "all". Every HeartLife instance
            // inherits it, so opposite edges round independently at fractional scales.
            const U32 all = VisiblePath(m, layout + 8, {"all"});
            if (all) {
                const auto flags = m.Read(all + 0xdc);
                if (flags && (*flags & 0xff00u))
                    return helper.Stage(m, writes, all + 0xdc, *flags & ~0xff00u);
            }
            return true;
        }
        if (layout == popup && popup) {
            if (screen == 5) {
                auto flags = m.Read(layout + PaneField::RootOffset + PaneField::Flags);
                return flags &&
                       helper.Stage(m, writes, layout + PaneField::RootOffset + PaneField::Flags,
                                    *flags & ~PaneField::Visible);
            }
            if (screen != 3)
                return false;
            auto list = m.Read(layout + PaneField::RootOffset + PaneField::Children),
                 count = m.Read(layout + PaneField::RootOffset + PaneField::ChildCount);
            if (!list || !Pointer(*list) || !count || *count != 1)
                return false;
            auto all = m.Read(*list);
            if (!all || !Named(m, *all, "all"))
                return false;
            const U32 state = m.Read(layout + 0x174).value_or(0);
            const bool saving = keyboard.saving;
            const bool name_save = saving && (state & 255) == 11;
            if (saving) {
                // The layout is queued before the save worker opens it. Allow
                // other active dialogs (e.g. a save error) owned by state 4.
                const U32 owner = m.Read(GuestAddress::CurrentPagePointer).value_or(0);
                const bool worker_dialog = Pointer(owner, 0x5dc) &&
                                           m.Read(owner + 0x30) == layout &&
                                           (m.Read(owner + 0x5bc).value_or(0) & 255) == 4;
                if (!(state & 0xff00) || (state & 255) == 12 ||
                    (name_save && keyboard.popup_alpha == 0) || (!name_save && !worker_dialog)) {
                    const auto flags = m.Read(layout + PaneField::RootOffset + PaneField::Flags);
                    return flags &&
                           helper.Stage(m, writes, layout + PaneField::RootOffset + PaneField::Flags,
                                        *flags & ~PaneField::Visible);
                }
            }
            return PlacePopup(m, *all, Mapping(Popup), name_save, keyboard.popup_alpha, writes,
                              seen);
        }
        if (layout != panel || (screen != 3 && screen != 5))
            return false;
        auto children = m.Read(layout + PaneField::RootOffset + PaneField::Children),
             count = m.Read(layout + PaneField::RootOffset + PaneField::ChildCount);
        if (!children || !Pointer(*children) || !count || *count != 1)
            return false;
        auto all = m.Read(*children);
        if (!all || !Named(m, *all, "all"))
            return false;
        children = m.Read(*all + PaneField::Children);
        count = m.Read(*all + PaneField::ChildCount);
        if (!children || !Pointer(*children, 40) || !count || *count != 10)
            return false;
        if (keyboard.saving && !keyboard.entering_detail) {
            // The outgoing name strip belongs to the old file list. Suppress its
            // entire content branch, including embedded layouts on either screen.
            // The separate Saving window and the synthetic A/B prompts keep drawing.
            backdrop_opacity = 1;
            stone_opacity = 0;
            prompt_opacity = keyboard.button_alpha;
            const auto flags = m.Read(*all + PaneField::Flags);
            return flags &&
                   helper.Stage(m, writes, *all + PaneField::Flags, *flags & ~PaneField::Visible);
        }

        constexpr std::array<const char*, 10> names{
            "cursor_g", "black_screen", "popup_window_g", "message_g",    "delete_g",
            "copy_g",   "start_g",      "plate_detail_g", "null_plate_g", "btn_return_l"};
        if (frame_spacing != 0 || presentation || focus_now) {
            U32 files = 0, cursor = 0;
            for (unsigned i = 0; i < 10; ++i) {
                const U32 node = m.Read(*children + 4 * i).value_or(0);
                if (Named(m, node, "null_plate_g"))
                    files = node;
                if (Named(m, node, "cursor_g"))
                    cursor = node;
            }
            const bool anchors = files && StoneAnchors(m, files);
            if (!anchors && (frame_spacing != 0 || presentation))
                return false;
            if (focus_now)
                AdvanceFocus(Highlight(m, cursor), *focus_now);
        }
        unsigned found = 0;
        float local_visibility = 1.f;
        const bool keyboard_transition = keyboard.from_file_list && !keyboard.saving;
        const float file_prompt_alpha = keyboard.FilePromptOpacity();
        std::size_t prompt_begin = 0, prompt_end = 0;
        for (unsigned i = 0; i < 10; ++i) {
            auto child = m.Read(*children + i * 4);
            if (!child)
                return false;
            int role = -1;
            for (unsigned j = 0; j < 10; ++j)
                if (Named(m, *child, names[j]))
                    role = j;
            if (role < 0 || (found & (1u << role)))
                return false;
            found |= 1u << role;
            route_status = names[role];
            if (role == 1 && screen == 3) {
                // out_menu_fileselect_ani / out_name_check_ani animate this
                // local cover, not the drawable manager's full-screen quad.
                auto flags = m.Read(*child + PaneField::Flags);
                if (!flags)
                    return false;
                if (*flags & 1u) {
                    float cover = 0.f;
                    for (U32 offset :
                         {PaneField::Red, PaneField::Green, PaneField::Blue, PaneField::Alpha}) {
                        auto bits = m.Read(*child + offset);
                        if (!bits)
                            return false;
                        const float alpha = std::bit_cast<float>(*bits);
                        if (!std::isfinite(alpha) || alpha < 0 || alpha > 1)
                            return false;
                        cover = std::max(cover, alpha);
                    }
                    local_visibility = 1.f - cover;
                }
            }

            // The panel embeds its own prompt. The separately queued PopupWindow
            // owns Saving, even while the old name prompt is animating out.
            if ((keyboard.saving && role == 2) ||
                (keyboard_transition && role == 3 && file_prompt_alpha == 0.f)) {
                const auto flags = m.Read(*child + PaneField::Flags);
                if (!flags ||
                    !helper.Stage(m, writes, *child + PaneField::Flags, *flags & ~PaneField::Visible))
                    return false;
                continue;
            }
            if (screen == 3 && keyboard.entering_detail && role == 8) {
                // Keep the browsing list offscreen while the summary and Start buttons arrive.
                const auto flags = m.Read(*child + PaneField::Flags);
                if (!flags ||
                    !helper.Stage(m, writes, *child + PaneField::Flags, *flags & ~PaneField::Visible))
                    return false;
                continue;
            }
            const bool moved =
                role == 0 || role == 3 || role == 4 || role == 5 || role == 6 || role == 8;
            if (moved != (screen == 3)) {
                auto flags = m.Read(*child + PaneField::Flags);
                if (!flags ||
                    !helper.Stage(m, writes, *child + PaneField::Flags, *flags & ~PaneField::Visible))
                    return false;
            } else if (screen == 3) {
                if (role == 0) {
                    if (!Cursors(m, *child, writes, seen, keyboard.entering_detail))
                        return false;
                } else if (role == 8) {
                    if (!Stones(m, *child, writes, seen, gather))
                        return false;
                } else {
                    auto pose = Mapping(role == 3 ? Prompt : Actions);
                    if (presentation && role == 6)
                        pose.tx += actions_slide - pose.xx * start_native_x;
                    if (role == 6) {
                        if (!ActionsWithFocus(m, *child, pose, writes, seen, gather))
                            return false;
                    } else {
                        if (gather && (role == 4 || role == 5))
                            NativeInventory::VisibleChildren(m, *child, [&](U32 button) {
                                FileSelectShading::AddShadow(m, button, pose, "bb_",
                                                             shading.shadow_opacity, shadows);
                            });
                        if (role == 3)
                            prompt_begin = seen.size();
                        if (!helper.Transform(m, *child, writes, seen, pose))
                            return false;
                        if (role == 3)
                            prompt_end = seen.size();
                    }
                }
            }
        }

        // These branches moved above the native bottom-screen fade quad.
        // Follow that same cover, including embedded FilePlate layouts.
        float opacity = 1.f;
        if (screen == 3) {
            // During name saving the panels stay at browsing brightness. The lower-screen
            // covers should never erase the panels or motes underneath it.
            backdrop_opacity = (keyboard.saving || exit_sky) ? 1.f : visibility * local_visibility;
            opacity = backdrop_opacity * (1.f - keyboard.Opacity());
            stone_opacity = opacity;
            prompt_opacity = backdrop_opacity * keyboard.button_alpha;
        }
        if (screen == 3 && (opacity != 1.f || (keyboard_transition && file_prompt_alpha != 1.f)))
            for (std::size_t i = 0; i < seen.size(); ++i) {
                // The file-list message can be returning while the keyboard still covers the stones.
                const bool file_prompt = keyboard_transition && i >= prompt_begin && i < prompt_end;
                const float cover = file_prompt ? backdrop_opacity : opacity;
                if (cover == 1.f && !file_prompt)
                    continue;
                const U32 node = seen[i];
                for (U32 offset :
                     {PaneField::Red, PaneField::Green, PaneField::Blue, PaneField::Alpha}) {
                    const float multiplier =
                        file_prompt && offset == PaneField::Alpha ? cover * file_prompt_alpha : cover;
                    if (multiplier == 1.f)
                        continue;
                    auto bits = m.Read(node + offset);
                    if (!bits)
                        return false;
                    const float alpha = std::bit_cast<float>(*bits);
                    if (!std::isfinite(alpha) || alpha < 0 || alpha > 1)
                        return false;
                    if (!helper.Stage(m, writes, node + offset,
                                      std::bit_cast<U32>(alpha * multiplier)))
                        return false;
                }
            }
        return found == 1023;
    }

    template <class Memory>
    void Pass(Memory& memory, U32 manager, U32 screen, int64_t now = 0) {
        // The title strip is shared by gameplay menus. Resolve ownership from
        // this frame's queues on every pass, including the first frame on exit.
        header_active = false;
        if (screen < 4 && Pointer(manager, 0x20)) {
            auto bottom = memory.Read(manager + 28);
            NativeInventory::Hook::Buckets entries;
            if (bottom && helper.ReadQueue(memory, *bottom, entries)) {
                bool file = false, options = false;
                for (const auto& bucket : entries)
                    for (U32 entry : bucket) {
                        file |= LayoutNamed(memory, entry, "FileSelect");
                        options |= LayoutNamed(memory, entry, "MenuOption");
                    }
                header_active = file && !options;
            }
        }
        pass = screen;
        if (screen == 0)
            background_draw = 0;
        if (screen != 5)
            return;
        if (!active)
            focus_owner = 0;
        background = exit_sky = 0;
        growth = focus_growth.load();
        route_status = "disabled / invalid manager";
        active = false;
        panel = summary = popup = 0;
        if (!enabled.load() || !Pointer(manager, 0x20))
            return;
        route_status = "editor settings";
        frame_spacing = stone_spacing.load();
        if (!std::isfinite(frame_spacing))
            return;
        for (unsigned i = 0; i < Count; ++i) {
            auto& p = frame[i];
            p = {poses[i].x.load(), poses[i].y.load(), poses[i].scale.load()};
            if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.scale))
                return;
            p.scale = std::max(p.scale, .0001f);
        }
        route_status = "draw queues";
        auto bottom = memory.Read(manager + 28), top = memory.Read(manager + 20),
             detail = memory.Read(manager + 16);
        NativeInventory::Hook::Buckets from, to, up;
        if (!bottom || !top || !detail || *bottom == *top || *detail == *top ||
            *detail == *bottom || !helper.ReadQueue(memory, *bottom, from) ||
            !helper.ReadQueue(memory, *top, to) || !helper.ReadQueue(memory, *detail, up))
            return;
        route_status = "file panel missing or duplicate";
        unsigned priority = 0;
        for (unsigned i = 0; i < 16; ++i)
            for (auto entry : from[i])
                if (LayoutNamed(memory, entry, "FileSelect")) {
                    if (panel)
                        return;
                    panel = entry;
                    priority = i;
                }
        if (panel != returning_panel) {
            returning_panel = last_exit_sky = 0;
            exit_cover = 0;
        }
        if (!panel)
            return;
        route_status = "panel already on top";
        for (const auto& bucket : to)
            if (std::find(bucket.begin(), bucket.end(), panel) != bucket.end())
                return;
        route_status = "duplicate summary";
        for (const auto& bucket : up)
            for (auto entry : bucket)
                if (LayoutNamed(memory, entry, "UpPlateDetail")) {
                    if (summary)
                        return;
                    summary = entry;
                }
        if (summary)
            for (const auto& bucket : to)
                if (std::find(bucket.begin(), bucket.end(), summary) != bucket.end())
                    return;
        const unsigned added = summary ? 2 : 1;
        route_status = "top queue capacity";
        if (to[priority].size() + added > 32)
            return;
        route_status = "duplicate popup";
        for (const auto& bucket : from)
            for (auto entry : bucket)
                if (LayoutNamed(memory, entry, "PopupWindow")) {
                    if (popup)
                        return;
                    popup = entry;
                }
        route_status = "popup queue";
        if (popup) {
            if (to[DrawQueue::LastPriority].size() + (priority == 15 ? added : 0) >= 32)
                return;
            for (const auto& bucket : to)
                if (std::find(bucket.begin(), bucket.end(), popup) != bucket.end())
                    return;
        }

        // Start Game and Back both run UpFileSelectBg.out. Draw its black
        // pane over the complete composition, leaving the brown panels, motes
        // and stones at browsing opacity underneath until the scene changes.
        const U32 owner = memory.Read(GuestAddress::CurrentPagePointer).value_or(0);
        const bool file_owner = Pointer(owner, 0x5dc) && memory.Read(owner) == 0x63a550u;
        bool waiting_to_start = false;
        if (file_owner) {
            const U32 exit = memory.Read(owner + 0x5d0).value_or(0) & 255;
            // State 5 briefly clears the exit byte after the sky reaches black
            // while the game checks the saved controller configuration.
            const U32 states = memory.Read(owner + 0x5bc).value_or(0);
            waiting_to_start =
                returning_panel == panel && ((states & 255) == 5 || ((states >> 8) & 255) == 5);
            if (waiting_to_start)
                exit_cover = 1;
            else if (exit == 1 || exit == 2)
                returning_panel = panel;
            else {
                returning_panel = last_exit_sky = 0;
                exit_cover = 0;
            }
        }
        if (returning_panel &&
            to[DrawQueue::LastPriority].size() + (popup ? 1 : 0) + (priority == 15 ? added : 0) < 32) {
            const U32 sky = file_owner ? memory.Read(owner + 0x28).value_or(0) : last_exit_sky;
            if (LayoutNamed(memory, sky, "UpFileSelectBg")) {
                const U32 all = VisiblePath(memory, sky + 8, {"all"});
                const U32 list = all ? memory.Read(all + PaneField::Children).value_or(0) : 0;
                if (list && memory.Read(all + PaneField::ChildCount) == 2u) {
                    U32 group = memory.Read(list).value_or(0),
                        art = memory.Read(list + 4).value_or(0);
                    if (Named(memory, art, "black_screen"))
                        std::swap(group, art);
                    const U32 children = memory.Read(group + PaneField::Children).value_or(0);
                    const U32 pane = children ? memory.Read(children).value_or(0) : 0;
                    if (Named(memory, group, "black_screen") &&
                        Named(memory, pane, "black_screen_pane") &&
                        Named(memory, art, "up_title_bg_pane00")) {
                        exit_group = group;
                        exit_pane = pane;
                        sky_art = art;
                        exit_sky = last_exit_sky = sky;
                        if (memory.Read(group + PaneField::Flags).value_or(0) & 1u)
                            exit_cover = std::max(
                                exit_cover,
                                std::clamp(Coordinate(memory, pane + PaneField::Alpha), 0.f, 1.f));
                    }
                }
            }
        }
        ReadPresentation(memory);
        visibility = NativeStartup::BottomVisibility(memory);
        std::vector<Write> preview;
        shading = FileSelectShading::Get();
        shadows.clear();
        backdrop.clear();
        const bool effects = HudAppearance::renderer_active.load();
        const bool gather = effects && shading.shadow_opacity > 0;
        if (!Prepare(memory, panel, 3, preview, now, gather))
            return;
        if (summary && !Prepare(memory, summary, 3, preview, {}, gather))
            return;
        if (popup && !Prepare(memory, popup, 3, preview))
            return;
        route_status = "queue destination";
        // Draw the summary after the stones so it covers them throughout the
        // selection transition. Keep bottom instances for Back/native input.
        to[priority].push_back(panel);
        if (summary) {
            to[priority].push_back(summary);
            for (auto& bucket : up)
                std::erase(bucket, summary);
        }
        if (exit_sky && waiting_to_start)
            to[DrawQueue::LastPriority].push_back(exit_sky);
        if (popup)
            to[DrawQueue::LastPriority].push_back(popup);
        if (exit_sky && !waiting_to_start)
            to[DrawQueue::LastPriority].push_back(exit_sky);
        std::vector<Write> queue_writes;
        const auto stage_queue = [&](U32 queue, const NativeInventory::Hook::Buckets& buckets) {
            U32 total = 0;
            for (unsigned p = 0; p < 16; ++p) {
                const auto& bucket = buckets[p];
                total += U32(bucket.size());
                for (unsigned i = 0; i < bucket.size(); ++i)
                    if (!helper.Stage(memory, queue_writes, DrawQueue::Entry(queue, p, i), bucket[i]))
                        return false;
                if (!helper.Stage(memory, queue_writes, DrawQueue::Count(queue, p), U32(bucket.size())))
                    return false;
            }
            return helper.Stage(memory, queue_writes, queue + DrawQueue::Total, total);
        };
        if (!stage_queue(*top, to) || (summary && !stage_queue(*detail, up)))
            return;
        // The file screen submits its sky in pass 0 and CommonBottomBg in
        // pass 4. Queue the panels and effects immediately after the sky so
        // every shadow draws below the header, all stones, buttons and prompts.
        panel_copies = brown_panels.load() ? 2 : 0;
        const auto particles = FileParticles::Get();
        if (effects && shading.vignette && (shading.strength > 0 || shading.bottom_right > 0))
            backdrop.push_back({0, 0, 0, 240, 1, FileSelectShading::VignetteTag});
        if (effects && (particles[0].Visible() || particles[1].Visible()))
            backdrop.push_back({0, 0, 0, 240, 1, FileParticles::UVTag});
        backdrop.insert(backdrop.end(), shadows.begin(), shadows.end());
        const auto keyboard = NameKeyboard::Snapshot();
        if (effects && keyboard.fade > 0) {
            using namespace NameKeyboard;
            std::scoped_lock lock(keyboard_style_mutex);
            const auto& p = keyboard_pose;
            const float x = 200 + p.x + (Left - 160) * p.scale +
                            keyboard.OffsetX(p, wide ? 240.f * 16 / 9 : 400.f);
            const float y = 117 + p.y + (Top - 117) * p.scale;
            backdrop.push_back({x, y, (Right - Left) * p.scale, (Bottom - Top) * p.scale,
                                .70f * keyboard.Opacity(), FileSelectShading::KeyboardShadowTag});
        }
        const unsigned copies = panel_copies + unsigned(backdrop.size());
        if (copies) {
            const auto lower = memory.Read(manager + 24), upper = memory.Read(manager + 8);
            NativeInventory::Hook::Buckets lower_bg, upper_bg;
            if (lower && upper && *lower != *upper && helper.ReadQueue(memory, *lower, lower_bg) &&
                helper.ReadQueue(memory, *upper, upper_bg)) {
                U32 source = 0;
                for (U32 layout : lower_bg[0])
                    if (LayoutNamed(memory, layout, "CommonBottomBg"))
                        source = layout;
                auto& sky = upper_bg[1];
                const auto file_sky = std::find_if(sky.begin(), sky.end(), [&](U32 layout) {
                    return LayoutNamed(memory, layout, "UpFileSelectBg");
                });
                const bool options = std::any_of(to.begin(), to.end(), [&](const auto& bucket) {
                    return std::any_of(bucket.begin(), bucket.end(), [&](U32 layout) {
                        return LayoutNamed(memory, layout, "MenuOption");
                    });
                });
                if (source && file_sky != sky.end() && !options && sky.size() + copies <= 32 &&
                    std::none_of(upper_bg.begin(), upper_bg.end(), [&](const auto& bucket) {
                        return std::find(bucket.begin(), bucket.end(), source) != bucket.end();
                    })) {
                    sky.insert(file_sky + 1, copies, source);
                    const auto mark = queue_writes.size();
                    if (stage_queue(*upper, upper_bg))
                        background = source;
                    else
                        queue_writes.resize(mark);
                }
            }
        }
        for (const auto& w : queue_writes)
            memory.Write(w.address, w.after);
        active = true;
        route_status = "active";
    }

    template <class Memory>
    bool HideNamePrompt(Memory& memory, U32 layout) const {
        if (!active)
            return false;
        const U32 owner = memory.Read(GuestAddress::CurrentPagePointer).value_or(0);
        if (!Pointer(owner, 0x5dc) || memory.Read(owner) != 0x63a550u)
            return false;
        // The file handler submits its title strip and the shared MessageWindow
        // independently. Saving and native save errors use the owner's separate PopupWindow.
        const bool header = memory.Read(owner + 0x2c) == layout;
        if (!header && (memory.Read(GuestAddress::MessageWindowPointer) != layout ||
                        !LayoutNamed(memory, layout, "MessageWindow")))
            return false;
        const auto keyboard = NameKeyboard::Snapshot();
        return keyboard.saving && !keyboard.entering_detail;
    }

    template <class Memory>
    void Begin(Memory& memory, U32 layout, bool widescreen = false, U32 standalone_popup = 0) {
        wide = widescreen;
        frames.emplace_back();
        if (standalone_popup && layout == standalone_popup && pass == 3) {
            auto all = VisiblePath(memory, layout + 8, {"all"});
            if (!all)
                return;
            std::vector<U32> seen;
            std::vector<Write> writes;
            const auto& p = poses[Popup];
            const float scale = std::max(p.scale.load(), .0001f);
            NativeInventory::Hook::Affine pose{scale, 0, 0, scale, p.x.load(), p.y.load()};
            // Use one correction for the nine-slice, text, buttons and cursor.
            // The native Yes/No animation moves the window's pivot as it opens.
            const U32 window = VisiblePath(memory, all, {"window_g"});
            const auto bounds = WindowBounds(memory, window);
            if (!bounds) {
                const U32 root = layout + PaneField::RootOffset;
                const auto flags = memory.Read(root + PaneField::Flags);
                if (!flags || !helper.Stage(memory, writes, root + PaneField::Flags,
                                            *flags & ~PaneField::Visible))
                    return;
            } else {
                const bool saving = (memory.Read(layout + 0x174).value_or(0) & 255) == 11;
                // Saving uses the same animated lower-right spinner inset as file creation.
                if (!PlacePopup(memory, all, saving ? pose : bounds->Center(pose), saving, 1,
                                writes, seen, true))
                    return;
            }
            for (const auto& w : writes)
                memory.Write(w.address, w.after);
            frames.back() = std::move(writes);
            return;
        }
        if (active && exit_sky && layout == exit_sky && (pass == 0 || pass == 3)) {
            auto& writes = frames.back();
            const auto flags = memory.Read(exit_group + PaneField::Flags).value_or(0);
            if (pass == 0) {
                helper.Stage(memory, writes, exit_group + PaneField::Flags, flags & ~1u);
            } else {
                helper.Stage(memory, writes, sky_art + PaneField::Flags,
                             memory.Read(sky_art + PaneField::Flags).value_or(0) & ~1u);
                helper.Stage(memory, writes, exit_group + PaneField::Flags, flags | 1u);
                helper.Stage(memory, writes, exit_pane + PaneField::Alpha,
                             std::bit_cast<U32>(exit_cover));
            }
            for (const auto& w : writes)
                memory.Write(w.address, w.after);
            return;
        }
        if (background && layout == background && pass == 0 && active &&
            background_draw >= panel_copies && background_draw - panel_copies < backdrop.size()) {
            auto pane = backdrop[background_draw++ - panel_copies];
            if (pane.width == 0) {
                pane.width = wide ? 240.f * 16.f / 9.f : 400.f;
                pane.x = (400 - pane.width) / 2;
            }

            // Each effect owns one native pane in the background queue. Its
            // position and opacity travel with the draw through GPU submission.
            auto& writes = frames.back();
            const auto widgets = memory.Read(layout + 0x154), count = memory.Read(layout + 0x158);
            U32 left = 0, right = 0;
            if (widgets && count && *count <= 32)
                for (unsigned i = 0; i < *count; ++i) {
                    const U32 node = memory.Read(*widgets + 4 * i).value_or(0);
                    if (Named(memory, node, "common_bottom_bg_pane0"))
                        left = node;
                    if (Named(memory, node, "common_bottom_bg_pane1"))
                        right = node;
                }
            const U32 rect = left ? memory.Read(left + 0x28).value_or(0) : 0;
            const auto set = [&](U32 addr, float v) {
                return helper.Stage(memory, writes, addr, std::bit_cast<U32>(v));
            };
            bool ok = rect && right &&
                      helper.Stage(memory, writes, right + PaneField::Flags,
                                   memory.Read(right + PaneField::Flags).value_or(0) & ~1u);
            if (ok) {
                // RGB is free on a black shadow. Send its horizontal and vertical
                // feather as fractions of this pane, including in native batches.
                const float feather = pane.tag == FileSelectShading::ShadowTag
                                          ? 8 * FileSelectShading::ShadowFeather /
                                                (1 + 2 * FileSelectShading::ShadowFeather) *
                                                std::min(pane.width, pane.height)
                                          : 0;
                std::array<float, 3> rgb{feather > 0 ? feather / pane.width : 1,
                                         feather > 0 ? feather / pane.height : 1, 1};
                if (pane.tag == FileSelectShading::KeyboardShadowTag) {
                    std::scoped_lock lock(keyboard_style_mutex);
                    rgb = keyboard_shadow_color;
                }
                for (auto [off, v] :
                     std::array<std::pair<U32, float>, 9>{{{PaneField::XX, 1},
                                                           {PaneField::XY, 0},
                                                           {PaneField::TranslateX, pane.x},
                                                           {PaneField::YX, 0},
                                                           {PaneField::YY, 1},
                                                           {PaneField::TranslateY, pane.y},
                                                           {PaneField::Red, rgb[0]},
                                                           {PaneField::Green, rgb[1]},
                                                           {PaneField::Blue, rgb[2]}}})
                    ok &= set(left + off, v);
                ok &= set(left + PaneField::Alpha,
                          pane.alpha * (pane.tag == FileSelectShading::ShadowTag ? stone_opacity
                                                                                 : backdrop_opacity));
                for (auto [off, v] : std::array<std::pair<U32, float>, 8>{{{0x14, 0},
                                                                           {0x18, 0},
                                                                           {0x20, pane.width},
                                                                           {0x24, pane.height},
                                                                           {0x28, pane.tag},
                                                                           {0x2c, 0},
                                                                           {0x30, 1},
                                                                           {0x34, 1}}})
                    ok &= set(rect + off, v);
            }
            if (!ok) {
                writes.clear();
                helper.Stage(
                    memory, writes, layout + PaneField::RootOffset + PaneField::Flags,
                    memory.Read(layout + PaneField::RootOffset + PaneField::Flags).value_or(0) & ~1u);
            }
            for (const auto& w : writes)
                memory.Write(w.address, w.after);
            return;
        }
        if (background && layout == background && pass == 0 && active &&
            background_draw < panel_copies) {
            // These are complete native 320x240 panels, meeting at the
            // center of the 400x240 top screen (also covers widescreen).
            const unsigned side = background_draw++;
            const float x = side == 0 ? -120.f : 200.f;
            std::vector<Write> writes;
            std::vector<U32> nodes;
            if (!helper.Transform(memory, layout + 8, writes, nodes, {1, 0, 0, 1, x, 0}))
                return;
            const float brightness = 1.f - panel_darkness[side].load();
            for (U32 node : nodes) {
                if (!memory.Read(node + PaneField::Geometry).value_or(0))
                    continue;
                for (unsigned c = 0; c < 4; ++c) {
                    const U32 addr = node + PaneField::Red + c * 4;
                    const float color =
                        Coordinate(memory, addr) * (c == 3 ? backdrop_opacity : brightness);
                    if (!std::isfinite(color) ||
                        !helper.Stage(memory, writes, addr, std::bit_cast<U32>(color)))
                        return;
                }
            }
            for (const auto& w : writes)
                memory.Write(w.address, w.after);
            frames.back() = std::move(writes);
            return;
        }
        if (header_active && LayoutNamed(memory, layout, "SubMenuTitle")) {
            const HeaderBackground p{header_x.load(), header_y.load(), header_scale_x.load(),
                                     header_scale_y.load()};
            const HeaderTitle t{title_x.load(), title_y.load(), title_scale.load()};
            for (float v : {p.x, p.y, p.scale_x, p.scale_y, t.x, t.y, t.scale})
                if (!std::isfinite(v))
                    return;
            if (p.scale_x <= 0 || p.scale_y <= 0 || t.scale <= 0)
                return;
            if (p.x == 0 && p.y == 0 && p.scale_x == 1 && p.scale_y == 1 && t.x == 0 && t.y == 0 &&
                t.scale == 1)
                return;
            auto list = memory.Read(layout + 0x154), count = memory.Read(layout + 0x158);
            if (!list || !count || *count > 256 || !Pointer(*list, *count * 4))
                return;
            std::vector<Write> writes;
            std::vector<U32> seen;
            unsigned found = 0;
            for (unsigned i = 0; i < *count; ++i) {
                auto node = memory.Read(*list + 4 * i);
                if (!node)
                    return;
                const bool plate = Named(memory, *node, "menu_title_base"),
                           shadow = Named(memory, *node, "ber_shadow");
                const bool title = Named(memory, *node, "title_text") ||
                                   Named(memory, *node, "title_text_shadow") ||
                                   Named(memory, *node, "title_text_hint_menu");
                if (!plate && !shadow && !title)
                    continue;
                if (plate) {
                    if (found & 1)
                        return;
                    found |= 1;
                }
                if (shadow) {
                    if (found & 2)
                        return;
                    found |= 2;
                }
                // Scale around the screen's horizontal center and top edge.
                // The shadow follows the plate; title and prompt are siblings.
                const bool is_title = Named(memory, *node, "title_text") ||
                                      Named(memory, *node, "title_text_shadow") ||
                                      Named(memory, *node, "title_text_hint_menu");
                const float sx = is_title ? p.scale_x * t.scale : p.scale_x;
                const float sy = is_title ? p.scale_y * t.scale : p.scale_y;
                const float tx =
                    is_title ? 200 * (1 - sx) + p.x + t.x : 200 * (1 - p.scale_x) + p.x;
                const float ty = is_title ? p.y + t.y : p.y;
                if (!helper.Transform(memory, *node, writes, seen, {sx, 0, 0, sy, tx, ty}))
                    return;
            }
            if ((found & 3) != 3)
                return;
            for (const auto& w : writes)
                memory.Write(w.address, w.after);
            frames.back() = std::move(writes);
            return;
        }
        if (!active ||
            !(((layout == panel || (popup && layout == popup)) && (pass == 3 || pass == 5)) ||
              (summary && layout == summary && pass < 4)))
            return;
        std::vector<Write> writes;
        if (!Prepare(memory, layout, pass, writes))
            return;
        for (const auto& w : writes)
            memory.Write(w.address, w.after);
        frames.back() = std::move(writes);
        const bool outline = HDFont::enabled.load() && HDFont::smooth_file_names.load();
        if (layout == summary && outline) {
            const U32 detail = VisiblePath(memory, layout + 8, {"all", "plate_detail_g"});
            FileNameOutline::Apply(memory, VisiblePath(memory, detail, {"e_name_g"}), "name",
                                   helper, frames.back());
            FileNameOutline::Apply(memory,
                                   VisiblePath(memory, detail, {"contents_g", "e_location_g"}),
                                   "location", helper, frames.back());
        } else if (layout == panel && pass == 3) {
            const U32 stones = VisiblePath(memory, panel + 8, {"all", "null_plate_g"});
            constexpr std::array stone_names{"plate_x_n", "plate_y_n", "plate_z_n"};
            for (unsigned i = 0; i < stone_names.size(); ++i) {
                const U32 stone = VisiblePath(memory, stones, {stone_names[i]});
                const U32 card = stone ? memory.Read(stone + 0x20).value_or(0) : 0;
                if (!LayoutNamed(memory, card, "FilePlate"))
                    continue;
                InsetTwinmold(memory, card);
                if (outline)
                    FileNameOutline::Apply(memory,
                                           VisiblePath(memory, card + 8, {"all", "e_name_g"}),
                                           "name", helper, frames.back());
            }
        }
    }

    template <class Memory>
    void InsetTwinmold(Memory& memory, U32 card) {
        // FilePlate.mfl offsets this 14x14 sprite a quarter texel into the
        // adjacent cell. At large scales even nearest sampling crosses it.
        const U32 pane =
            VisiblePath(memory, card + 8, {"all", "icon_g", "icon_twin_g", "icon_twin_pane00"});
        const U32 geo = pane ? memory.Read(pane + PaneField::Geometry).value_or(0) : 0;
        if (!Pointer(geo, 0x38) || (memory.Read(geo + 4).value_or(0) & 65535) != 6)
            return;
        constexpr std::array authored{154.25f / 512, 196.25f / 256, 14.f / 512, 14.f / 256};
        constexpr std::array inset{154.5f / 512, 196.5f / 256, 13.f / 512, 13.f / 256};
        std::array<Write, 4> changes;
        for (unsigned i = 0; i < changes.size(); ++i) {
            const U32 at = geo + 0x28 + 4 * i;
            const auto before = memory.Read(at);
            if (!before || !(std::abs(std::bit_cast<float>(*before) - authored[i]) < 1e-6f))
                return;
            changes[i] = {at, *before, std::bit_cast<U32>(inset[i])};
        }
        for (const auto& w : changes) {
            frames.back().push_back(w);
            memory.Write(w.address, w.after);
        }
    }

    template <class Memory>
    void End(Memory& memory) {
        if (frames.empty())
            return;
        for (auto it = frames.back().rbegin(); it != frames.back().rend(); ++it)
            memory.Write(it->address, it->before);
        frames.pop_back();
    }
};
}
