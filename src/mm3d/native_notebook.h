// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/native_inventory.h"
#include "mm3d/notebook_rows.h"
#include "mm3d/schedule_rows.h"
#include "mm3d/schedule_detail.h"
#include "mm3d/submenu_header.h"
#include "mm3d/notebook_prompt.h"
#include "mm3d/pause_icon_focus.h"
#include "mm3d/ui_layout.h"

namespace MM3D::NativeNotebook {

using namespace NativeInventory;
constexpr unsigned EventMap = 11, AlarmCard = 12, ScheduleCard = 13,
                   Count =
                       ScheduleCard + 1; // Slot 6 is retained for legacy saved down-arrow settings.

struct Options {
    bool hide_event_colors = false;
    bool extend_last_event_color = false;
    bool fade_last_event_color = false;
    float event_fade_rows = .5f;
    bool enabled = true;
    bool expanded_rows = true;
    bool show_tenth_event_row = false;
    bool immediate_event_exit = false;
    float event_focus_seconds = .1f;
    bool smooth_scroll = true;
    float scroll_seconds = .1f;
    bool enlarge_schedule_row = false;
    bool smooth_schedule_scroll = true;
    float schedule_scroll_seconds = .1f;
    float background_darkness = 0.f;
    bool event_prompt = true, map_prompt = true, schedule_prompt = true;
    float map_prompt_y = -20, schedule_prompt_y = -40;
    float prompt_x = 0, prompt_y = 0, prompt_scale = 1, prompt_icon_scale = 1;
    float popup_width = 1.f, popup_height = 1.f;
    float alarm_speed = 1.f, alarm_ease_in = .08f, alarm_ease_out = .12f;
    std::array<GearMenu::Pose, Count> poses{{{173.6f, 60.8f, .7f},
                                             {0, 20, .5f},
                                             {0, 20, .5f},
                                             {0, 30, .6f},
                                             {240, 30, .5f},
                                             {0, 0, 1},
                                             {0, 0, 1},
                                             {0, 0, 1},
                                             {0, 0, 1},
                                             {0, 0, 1},
                                             {240, 50, .5f},
                                             {0, 0, 1},
                                             {0, 0, 1.45f},
                                             {0, 20, .5f}}};
};

inline std::atomic<bool> enabled{true};
inline std::atomic<unsigned> schedule_status{0};
inline std::atomic<float> event_focus_seconds{.1f};
inline std::atomic<float> background_darkness{0.f};
inline std::atomic<float> popup_width{1.f}, popup_height{1.f};
inline std::array<GearMenu::AtomicPose, Count> poses;
inline std::atomic<float> alarm_speed{1.f}, alarm_ease_in{.08f}, alarm_ease_out{.12f};

inline void Apply(const Options& options) {
    enabled = options.enabled;
    NotebookRows::enabled = options.expanded_rows;
    NotebookRows::show_tenth_row = options.show_tenth_event_row;
    ScheduleRows::enlarge_selected = options.enabled && options.enlarge_schedule_row;
    ScheduleRows::smooth_scroll = options.smooth_schedule_scroll;
    ScheduleRows::scroll_seconds = std::clamp(options.schedule_scroll_seconds, 0.f, .3f);
    NotebookRows::smooth_scroll = options.smooth_scroll;
    NotebookRows::scroll_seconds = std::clamp(options.scroll_seconds, 0.f, .3f);
    NotebookRows::immediate_event_exit = options.immediate_event_exit;
    event_focus_seconds = std::clamp(options.event_focus_seconds, 0.f, .3f);
    NotebookRows::hide_event_colors = options.hide_event_colors;
    NotebookRows::extend_last_event_color = options.extend_last_event_color;
    NotebookRows::fade_last_event_color = options.fade_last_event_color;
    NotebookRows::event_fade_rows = std::clamp(options.event_fade_rows, 0.f, 4.f);
    background_darkness = std::clamp(options.background_darkness, 0.f, 1.f);
    popup_width = options.popup_width;
    popup_height = options.popup_height;
    alarm_speed = options.alarm_speed;
    alarm_ease_in = options.alarm_ease_in;
    alarm_ease_out = options.alarm_ease_out;
    NotebookPrompt::enabled = options.event_prompt;
    NotebookPrompt::icon_scale = options.prompt_icon_scale;
    NotebookPrompt::map_enabled = options.map_prompt;
    NotebookPrompt::schedule_enabled = options.schedule_prompt;
    NotebookPrompt::schedule_y = options.schedule_prompt_y;
    NotebookPrompt::map_pose.x = options.prompt_x;
    NotebookPrompt::map_pose.y = options.map_prompt_y;
    NotebookPrompt::map_pose.scale = options.prompt_scale;
    NotebookPrompt::pose.x = options.prompt_x;
    NotebookPrompt::pose.y = options.prompt_y;
    NotebookPrompt::pose.scale = options.prompt_scale;
    for (unsigned i = 0; i < Count; ++i) {
        poses[i].x = options.poses[i].x;
        poses[i].y = options.poses[i].y;
        poses[i].scale = options.poses[i].scale;
    }
}

constexpr U32 PC = 0x5b3ffc, Word = 0xe1a04000, SVC = 0xffffd8;

inline U32 Instruction(U32 pc, U32 word) {
    return pc == PC && word == Word ? 0xef000000 | SVC : word;
}

template <class Memory>
bool CodeMatches(Memory& memory) {
    return memory.Read(PC) == std::optional<U32>(Word) &&
           memory.Read(PC + 4) == std::optional<U32>(0xe5910004) &&
           memory.Read(PC + 8) == std::optional<U32>(0xe1a05001) &&
           memory.Read(PC + 12) == std::optional<U32>(0xe590016c);
}

// Restoration UiScheduleScreenUpdate: TST r3,#Select immediately before
// checking the map button's display animation and invoking its touch callback.
constexpr U32 MapInputPC = 0x7d04c4, MapInputWord = 0xe3130004, MapInputSVC = 0xffffd2;

inline U32 MapInstruction(U32 pc, U32 word) {
    if (pc == 0x7d04b0 && word == 0xe3130b02)
        return 0xefffffd3;
    return pc == MapInputPC && word == MapInputWord ? 0xef000000 | MapInputSVC : word;
}

template <class Memory>
bool MapCodeMatches(Memory& memory) {
    return memory.Read(0x7d04b0) == std::optional<U32>(0xe3130b02) &&
           memory.Read(0x7d04b8) == std::optional<U32>(0x13833b02) &&
           memory.Read(MapInputPC) == std::optional<U32>(MapInputWord) &&
           memory.Read(0x7d04c8) == std::optional<U32>(0x0affffd4) &&
           memory.Read(0x7d04cc) == std::optional<U32>(0xe5942764) &&
           memory.Read(0x7d04d0) == std::optional<U32>(0xe5943768) &&
           memory.Read(0x7d04dc) == 0x1affffcf && memory.Read(0x7d04e0) == 0xeb0005e3 &&
           memory.Read(0x5ac8a4) == 0xe35000ff && memory.Read(0x5ac8dc) == 0xe5c47361 &&
           memory.Read(0x5ac93c) == 0xe5c40361 &&
           memory.Read(0x7d04ec) == std::optional<U32>(0xe594126c) &&
           memory.Read(0x7d04f0) == std::optional<U32>(0xe59436f0);
}

template <class Memory>
U32 MapInputFlags(Memory& memory, U32 owner, U32 buttons, U32 cpsr, U32& pc) {
    auto state = memory.Read(owner + 0xc), layout = memory.Read(owner + 0x40);
    const bool event_notes =
        state && (*state & 255) == 0 && layout && LayoutNamed(memory, *layout, "MenuQuestlist");
    U32 result = buttons & (event_notes ? 0x400u : 4u);
    if (event_notes && result) {
        // Restoration gates both pages on the Schedule map animation at
        // +764. Event Notes owns a different map button and availability flag.
        const auto presentation = memory.Read(owner + 0x14);
        if (presentation && !(*presentation & 0xff00) &&
            NotebookPrompt::EventMapButtonShown(memory, owner))
            pc = 0x7d04e0; // Run the existing native touch callbacks.
        else
            result = 0;
    }

    // Emulate the replaced TST's N/Z. Its unrotated immediate preserves C;
    // V and all control/status bits also remain intact. No input memory writes.
    return (cpsr & ~0xc0000000u) | (result ? 0u : 0x40000000u);
}

// Restoration forwards Y into the native View Schedule touch-button flag.
// Preserve its Y-only input; R must not synthesize the View Schedule flag.
template <class Memory>
U32 ScheduleInputFlags(Memory&, U32, U32 buttons, U32 cpsr) {
    const U32 result = buttons & 0x800u;
    // Original TST #0x800 uses a rotated immediate: N=0,C=0; preserve V.
    return (cpsr & ~0xe0000000u) | (result ? 0u : 0x40000000u);
}

// Integrate a linear acceleration, cruise and deceleration profile. Short
// transitions proportionally shorten the two ramps so their times still fit.
inline float AlarmEase(float progress, float ramp_up, float ramp_down) {
    const float total = std::max(1.f, ramp_up + ramp_down);
    ramp_up /= total;
    ramp_down /= total;
    const float distance = 1.f - (ramp_up + ramp_down) * .5f;
    if (progress < ramp_up)
        return progress * progress / (2.f * ramp_up * distance);
    if (progress > 1.f - ramp_down)
        return 1.f - (1.f - progress) * (1.f - progress) / (2.f * ramp_down * distance);
    return (progress - .5f * ramp_up) / distance;
}

struct AlarmMotion {
    U32 owner = 0;
    bool target = false;
    std::int64_t last = 0, start = 0;
    float from = 0, position = 0, dim = 0;

    void Update(U32 current, bool editing, std::int64_t now) {
        if (!current || owner != current || now < last) {
            *this = {};
            owner = current;
            last = start = now;
            if (!current)
                return;
        }
        const float elapsed_seconds = editing == target ? float(now - last) * .000001f : 0.f;
        last = now;
        if (editing != target) {
            target = editing;
            from = position;
            start = now;
        }
        const float target_position = target ? 1.f : 0.f;
        const float full_duration = .30f / std::clamp(alarm_speed.load(), .25f, 4.f);
        const float move_duration = full_duration * std::abs(target_position - from);
        if (move_duration > 0) {
            const float progress =
                std::clamp(float(now - start) * .000001f / move_duration, 0.f, 1.f);
            position = std::lerp(from, target_position,
                                 AlarmEase(progress, alarm_ease_in.load() / full_duration,
                                           alarm_ease_out.load() / full_duration));
        } else
            position = target_position;
        dim += std::clamp(target_position - dim, -elapsed_seconds / .15f, elapsed_seconds / .15f);
    }
};

// QuestPlate swaps two sprites of different widths when focus changes. Track
// the bound event as well as the layout because the list recycles its nine rows.
struct EventCardFocus {
    U32 layout = 0, id = 0;
    std::uint64_t pass_number = 0;
    PauseIconFocus::Transition motion;
    float amount = 0;

    void Update(U32 row, U32 event, bool selected, std::uint64_t pass, std::int64_t now,
                float duration) {
        if (row != layout || event != id || pass_number + 1 != pass || now < motion.start)
            motion = {float(selected), selected, now};
        else if (motion.focused != selected)
            motion = {motion.Amount(now, duration), selected, now};
        layout = row;
        id = event;
        pass_number = pass;
        amount = motion.Amount(now, duration);
    }
};

struct Hook {
    AlarmMotion alarm;
    std::array<EventCardFocus, 9> event_cards{};
    std::array<std::size_t, 9> event_draw_depth{};
    std::uint64_t event_pass = 0;
    std::size_t scroll_draw_depth = 0;

    NativeInventory::Hook helper;
    NotebookPrompt::Hook prompt_hook;
    NotebookRows::Hook row_window;
    ScheduleRows::Hook schedule_rows;
    U32 panel = 0, pass = ~0u, notebook_owner = 0, event_map = 0;
    float detail_opacity = 1.f;
    bool active = false, schedule = false;
    U32 schedule_panel = 0;
    std::vector<U32> schedule_list, schedule_bar;
    std::vector<U32> list, bar, routed;
    std::vector<U32> detail_text_panes;
    std::array<GearMenu::Pose, Count> frame{};
    std::vector<std::vector<NativeInventory::Hook::Write>> frames;

    template <class Memory>
    bool EventCardGlyph(Memory& memory, U32 pane) const {
        // Footer prompts copy the card's text pane. Match the original pane address
        // so those copies can keep their own rendering behavior.
        if (active && std::find(detail_text_panes.begin(), detail_text_panes.end(), pane) !=
                          detail_text_panes.end())
            return true;

        // Capture stores the nine QuestPlate layouts after UpQuestlist. Scrolling
        // copies a pane's geometry and transform but preserves its owning layout.
        if (schedule || list.size() < 1 + event_cards.size() || !Pointer(pane, 8))
            return false;
        const U32 owner = memory.Read(pane + 4).value_or(0);
        const auto first = list.begin() + 1;
        const auto last = first + event_cards.size();
        return owner && std::find(first, last, owner) != last;
    }

    template <class Memory>
    void Capture(Memory& memory, U32 owner) {
        notebook_owner = owner;
        detail_text_panes.clear();
        panel = 0;
        list.clear();
        bar.clear();
        active = false;
        routed.clear();
        schedule = false;
        schedule_panel = 0;
        schedule_list.clear();
        schedule_bar.clear();
        if (Pointer(owner, 0x6b4)) {
            auto sp = memory.Read(owner + 0x44), up = memory.Read(owner + 0x38);
            auto cursor = memory.Read(owner + 0x508), pointer = memory.Read(owner + 0x514),
                 touch = memory.Read(owner + 0x6b0);
            if (sp && up && cursor && pointer && touch &&
                LayoutNamed(memory, *sp, "MenuSchedule") &&
                LayoutNamed(memory, *up, "UpSchedule") &&
                LayoutNamed(memory, *cursor, "CursorScheFrame") &&
                LayoutNamed(memory, *pointer, "CursorPointer") &&
                LayoutNamed(memory, *touch, "CursorTouch")) {
                schedule_panel = *sp;
                schedule_list = {*up, *cursor, *pointer};
                schedule_bar = {*touch};
            }
        }
        if (!Pointer(owner, 0x354))
            return;
        auto p = memory.Read(owner + 0x40);
        if (!p || !LayoutNamed(memory, *p, "MenuQuestlist"))
            return;
        const auto add = [&](U32 offset, const char* name, std::vector<U32>& out) {
            auto value = memory.Read(owner + offset);
            if (!value || !LayoutNamed(memory, *value, name))
                return false;
            out.push_back(*value);
            return true;
        };
        if (!add(0x34, "UpQuestlist", list))
            return;
        for (unsigned i = 0; i < 9; ++i)
            if (!add(0x7c + i * 4, "QuestPlate", list))
                return;
        for (unsigned i = 0; i < 3; ++i)
            if (!add(0x1c8 + i * 4, "QuestCategoryPlate", list))
                return;
        if (!add(0x1d4, "CursorQuestPlate", list))
            return;
        for (unsigned i = 0; i < 6; ++i)
            if (!add(0x278 + i * 4, "ChrIconButton", bar))
                return;
        if (!add(0x350, "CursorEventCharSeal", bar))
            return;
        // Button prompts are standalone layouts bound to character anchors.
        // Validate the binding rather than depending on the shared prompt name.
        for (unsigned i = 0; i < 6; ++i) {
            auto prompt = memory.Read(owner + 0x2a8 + 4 * i),
                 anchor = memory.Read(owner + 0x290 + 4 * i);
            if (!prompt || !anchor || !Pointer(*prompt, 0x184) ||
                !Named(memory, *anchor, "disp_a_icon_n"))
                continue;
            if (memory.Read(*prompt + 0x180) == anchor)
                bar.push_back(*prompt);
        }
        panel = *p;
    }

    NativeInventory::Hook::Affine Mapping(unsigned role) const {
        const auto& p = frame[role];
        if (role == 3 && schedule_rows.layout) {
            // Fit the extra 40-unit character row between the same header and
            // footer. Keep portrait proportions and the grid's left edge.
            const float scale = p.scale * (320.f / 360.f);
            return {scale, 0, 0, scale, p.x, p.y + 36.f * (p.scale - scale)};
        }
        return {p.scale, 0, 0, p.scale, p.x, p.y};
    }

    NativeInventory::Hook::Affine CardMapping() const {
        const auto& home = frame[ScheduleCard];
        const auto& focus = frame[AlarmCard];
        const auto& box = frame[10];
        // MenuSchedule normalizes the selected day to x=15..305. Its card
        // ends at y=70. The alarm prompt settles at (160,136), half-height 60.
        const float size = frame[4].scale * focus.scale;
        const float x = box.x + 160.f * box.scale + focus.x - 160.f * size;
        const float y =
            box.y + (136.f - 60.f * popup_height.load()) * box.scale - 5.f + focus.y - 70.f * size;
        const float t = alarm.position, scale = std::lerp(home.scale, size, t);
        return {scale, 0, 0, scale, std::lerp(home.x, x, t), std::lerp(home.y, y, t)};
    }

    template <class Memory>
    void MapFade(Memory& memory) {
        event_map = 0;
        detail_opacity = 1.f;
        // The notebook has no owner until it is opened. Do not probe fields
        // through a null/stale address on every gameplay frame.
        if (!Pointer(notebook_owner, 0x5c))
            return;
        auto map = memory.Read(notebook_owner + 0x54), state = memory.Read(notebook_owner + 0x4c),
             player = memory.Read(notebook_owner + 0x58);
        if (!map || !LayoutNamed(memory, *map, "UpEventMap"))
            return;
        event_map = *map;
        if (!state || !player)
            return;
        if (!Pointer(*player, 0xc))
            return;
        auto playing = memory.Read(*player + 8);
        if (!playing)
            return;
        if (*state == 255 && !(*playing & 255))
            return;
        auto list = memory.Read(*map + 8 + 0x14), count = memory.Read(*map + 8 + 0x18);
        if (!list || !count || *count != 1)
            return;
        auto all = memory.Read(*list);
        if (!all || !Named(memory, *all, "all"))
            return;
        list = memory.Read(*all + PaneField::Children);
        count = memory.Read(*all + PaneField::ChildCount);
        if (!list || !count || *count > 32)
            return;
        float opacity = 0;
        for (unsigned i = 0; i < *count; ++i) {
            auto node = memory.Read(*list + i * 4);
            if (!node)
                return;
            if (!Named(memory, *node, "blackboard_g") && !Named(memory, *node, "event_map_g"))
                continue;
            auto alpha = memory.Read(*node + PaneField::Alpha);
            if (!alpha)
                return;
            float a = std::bit_cast<float>(*alpha);
            if (!std::isfinite(a))
                return;
            opacity = std::max(opacity, std::clamp(a, 0.f, 1.f));
        }
        detail_opacity = 1.f - opacity;
    }

    template <class Memory>
    bool DetailTransform(Memory& memory, U32 node,
                         std::vector<NativeInventory::Hook::Write>& writes, std::vector<U32>& seen,
                         const NativeInventory::Hook::Affine& mapping, bool detail_card = false) {
        const auto start = seen.size();
        if (!helper.Transform(memory, node, writes, seen, mapping))
            return false;
        if (detail_card) {
            detail_text_panes.clear();
            for (auto i = start; i < seen.size(); ++i) {
                const U32 geometry = memory.Read(seen[i] + 0x28).value_or(0);
                if (Pointer(geometry, 8) && (memory.Read(geometry + 4).value_or(0) & 0xffff) == 3)
                    detail_text_panes.push_back(seen[i]);
            }
        }
        if (detail_opacity == 1.f)
            return true;
        for (auto i = start; i < seen.size(); ++i) {
            // Four computed corner opacities consumed by native pane emission.
            for (U32 offset : {PaneField::Red, PaneField::Green, PaneField::Blue, PaneField::Alpha}) {
                auto bits = memory.Read(seen[i] + offset);
                if (!bits)
                    return false;
                const float alpha = std::bit_cast<float>(*bits);
                if (!std::isfinite(alpha) || alpha < 0 || alpha > 1)
                    return false;
                if (!helper.Stage(memory, writes, seen[i] + offset,
                                  std::bit_cast<U32>(alpha * detail_opacity)))
                    return false;
            }
        }
        return true;
    }

    template <class Memory>
    void PlaceAlarmSetButton(Memory& memory, U32 popup, float width, float height,
                             std::vector<NativeInventory::Hook::Write>& writes) {
        // The alarm handler selects the clip at +0x70c for message 0x5201,
        // the clip at +0x710 for removal, and clears the player on dismissal.
        if (!Pointer(notebook_owner, 0x71c))
            return;
        const U32 player = memory.Read(notebook_owner + 0x718).value_or(0);
        const U32 set_clip = memory.Read(notebook_owner + 0x70c).value_or(0);
        if (!Pointer(player, 0x10) || !Pointer(set_clip) || memory.Read(player + 0xc) != set_clip)
            return;

        using NativeInventory::VisiblePath;
        const U32 box = VisiblePath(memory, popup, {"popup_window00"});
        const U32 edge = VisiblePath(memory, box, {"popup_win00_pane02"});
        const U32 button = VisiblePath(memory, popup, {"icon_a_btn", "icon_a_pane"});
        const auto corner = NativeInventory::ReadPanelFace(memory, edge);
        const auto glyph = NativeInventory::ReadPanelFace(memory, button);
        if (!corner.box.Visible() || !glyph.box.Visible())
            return;

        // The box resizes about its origin independently of the glyph.
        const float cx = std::bit_cast<float>(*memory.Read(box + PaneField::TranslateX));
        const float cy = std::bit_cast<float>(*memory.Read(box + PaneField::TranslateY));
        const float padding = 8.f * glyph.scale;
        const float dx = cx + (corner.box.right - cx) * width - padding - glyph.box.right;
        const float dy = cy + (corner.box.bottom - cy) * height - padding - glyph.box.bottom;
        const auto pose = Mapping(10);
        const float x =
            pose.tx +
            pose.xx * (std::bit_cast<float>(*memory.Read(button + PaneField::TranslateX)) + dx);
        const float y =
            pose.ty +
            pose.yy * (std::bit_cast<float>(*memory.Read(button + PaneField::TranslateY)) + dy);
        if (std::isfinite(x) && std::isfinite(y)) {
            helper.Stage(memory, writes, button + PaneField::TranslateX, std::bit_cast<U32>(x));
            helper.Stage(memory, writes, button + PaneField::TranslateY, std::bit_cast<U32>(y));
        }
    }

    template <class Memory>
    bool Popup(Memory& memory, U32 node, std::vector<NativeInventory::Hook::Write>& writes,
               std::vector<U32>& seen) {
        const auto mapping = Mapping(10);
        const auto start = writes.size();
        if (!helper.Transform(memory, node, writes, seen, mapping))
            return false;
        const float width = std::max(popup_width.load(), .0001f),
                    height = std::max(popup_height.load(), .0001f);
        if (!std::isfinite(width) || !std::isfinite(height))
            return false;
        PlaceAlarmSetButton(memory, node, width, height, writes);
        if (width == 1.f && height == 1.f)
            return true;
        // Resize the backing box about its center, leaving text and A glyph
        // at the ordinary popup scale. Compose with the staged screen pose.
        auto children = memory.Read(node + PaneField::Children),
             count = memory.Read(node + PaneField::ChildCount);
        if (!children || !count || *count > 16)
            return false;
        U32 box = 0;
        for (unsigned i = 0; i < *count; ++i) {
            auto child = memory.Read(*children + 4 * i);
            if (!child)
                return false;
            if (Named(memory, *child, "popup_window00"))
                box = *child;
        }
        if (!box)
            return false;
        for (auto i = start; i < writes.size(); ++i)
            memory.Write(writes[i].address, writes[i].after);
        auto x = memory.Read(box + PaneField::TranslateX), y = memory.Read(box + PaneField::TranslateY);
        std::vector<NativeInventory::Hook::Write> size;
        std::vector<U32> visited;
        const bool ok =
            x && y &&
            helper.Transform(memory, box, size, visited,
                             {width, 0, 0, height, std::bit_cast<float>(*x) * (1 - width),
                              std::bit_cast<float>(*y) * (1 - height)});
        for (auto i = writes.size(); i > start; --i)
            memory.Write(writes[i - 1].address, writes[i - 1].before);
        if (!ok)
            return false;
        writes.insert(writes.end(), size.begin(), size.end());
        return true;
    }

    template <class Memory>
    bool AlarmDimmer(Memory& memory, U32 group, std::vector<NativeInventory::Hook::Write>& writes) {
        const U32 pane = prompt_hook.Child(memory, group, "black_screen_pane");
        if (!pane)
            return false;
        const U32 geo = memory.Read(pane + PaneField::Geometry).value_or(0);
        if (!Pointer(geo, 0x28) || (memory.Read(geo + 4).value_or(0) & 65535) != 4)
            return false;
        // This native black rectangle covers (0,69)..(320,202) on the lower
        // screen. Fill both top-screen aspect ratios during the extra draw.
        for (U32 node : {group, pane}) {
            const auto flags = memory.Read(node + PaneField::Flags);
            if (!flags ||
                !helper.Stage(memory, writes, node + PaneField::Flags, *flags | PaneField::Visible))
                return false;
        }

        // Traversal rejects a transparent parent before visiting the pane.
        if (!helper.Stage(memory, writes, group + PaneField::Alpha, std::bit_cast<U32>(1.f)))
            return false;
        const float sy = 240.f / 133.f;
        const std::array<float, 8> matrix{432.f / 320.f, 0, 0, -16.f, 0, sy, 0, -69.f * sy};
        for (unsigned i = 0; i < matrix.size(); ++i)
            if (!helper.Stage(memory, writes, pane + PaneField::XX + 4 * i,
                              std::bit_cast<U32>(matrix[i])))
                return false;
        return helper.Stage(memory, writes, pane + PaneField::Alpha,
                            std::bit_cast<U32>(alarm.dim * .55f));
    }

    template <class Memory>
    bool Prepare(Memory& memory, U32 layout, U32 screen,
                 std::vector<NativeInventory::Hook::Write>& writes) {
        std::vector<U32> seen;
        const bool empty_card =
            schedule && screen == 3 && !alarm.target && alarm.position == 0 && alarm.dim == 0 &&
            (memory.Read(notebook_owner + 0x10).value_or(0) & 255) != 0 &&
            NotebookPrompt::ScheduleDetailsAvailable(memory, notebook_owner, panel) == false;
        if (layout != panel) {
            const bool event = std::find(list.begin(), list.end(), layout) != list.end();
            auto mapping = Mapping(schedule ? (event ? 3 : 4) : (event ? 0 : 2));
            if (schedule && !event && screen == 3) {
                if (empty_card) {
                    auto flags = memory.Read(layout + PaneField::RootOffset + PaneField::Flags);
                    return flags && helper.Stage(memory, writes,
                                                 layout + PaneField::RootOffset + PaneField::Flags,
                                                 *flags & ~PaneField::Visible);
                }
                mapping = CardMapping();
                // The separately submitted detail pointer needs the same
                // horizontal normalization as its attached character timeline.
                std::vector<NativeInventory::Hook::Write> detail;
                if (ScheduleDetail::Prepare(memory, panel, schedule_rows.owner, helper, detail) &&
                    detail.size() >= 4) {
                    const auto& x = detail[3]; // first transformed node's world X
                    mapping.tx += mapping.xx *
                                  (std::bit_cast<float>(x.after) - std::bit_cast<float>(x.before));
                }
            }
            if (screen >= 4)
                return false;
            if (!event)
                return DetailTransform(memory, layout + 8, writes, seen, mapping);
            if (!helper.Transform(memory, layout + 8, writes, seen, mapping))
                return false;
            if (!schedule && HudSampling::active != HudSampling::Mode::Nearest)
                for (const U32 pane : seen) {
                    const U32 geo = memory.Read(pane + PaneField::Geometry).value_or(0);
                    if (!geo || (memory.Read(geo + 4).value_or(0) & 0xffff) != 6)
                        continue;
                    auto u = memory.Read(geo + 0x28), du = memory.Read(geo + 0x30);
                    if (u && du &&
                        NotebookRows::InsetEventLeftEdge(
                            memory, memory.Read(pane + 0x10).value_or(0), *u, *du)) {
                        helper.Stage(memory, writes, geo + 0x28, *u);
                        helper.Stage(memory, writes, geo + 0x30, *du);
                    }
                }
            return true;
        }
        auto children = memory.Read(layout + PaneField::RootOffset + PaneField::Children),
             count = memory.Read(layout + PaneField::RootOffset + PaneField::ChildCount);
        if (!children || !Pointer(*children) || !count || *count != 1)
            return false;
        auto all = memory.Read(*children);
        if (!all || !Named(memory, *all, "all"))
            return false;
        children = memory.Read(*all + PaneField::Children);
        count = memory.Read(*all + PaneField::ChildCount);
        if (schedule) {
            constexpr std::array<const char*, 15> names{
                "current_time01",     "elf_seal_free",         "elf_seal_fix",
                "char_seal_effect",   "char_seal_g",           "alarm_set_anim_g",
                "event_time_g",       "popup_window00_g",      "black_screen_g",
                "sche_base_anim",     "sche_quest_detail",     "under_tub_g",
                "touch_rect_alarm_l", "touch_rect_window00_l", "touch_rect_center_l"};
            if (!children || !Pointer(*children, 60) || !count || *count != 15)
                return false;
            unsigned found = 0;
            std::array<U32, 15> nodes{}, original_order{};
            const bool dim = screen == 3 && alarm.dim > 0;
            for (unsigned i = 0; i < 15; ++i) {
                auto child = memory.Read(*children + i * 4);
                if (!child)
                    return false;
                int role = -1;
                for (unsigned j = 0; j < 15; ++j)
                    if (Named(memory, *child, names[j]))
                        role = j;
                if (role < 0 || (found & (1u << role)))
                    return false;
                found |= 1u << role;
                // Caption, portrait, and their associated native effects/time labels.
                nodes[role] = original_order[i] = *child;
                const bool moved =
                    (dim && role == 8) || role <= 7 || role == 9 || role == 10 || role == 13;
                const bool card = role <= 2 || role == 5 || role == 6 || role == 9;
                if (moved != (screen == 3) || (empty_card && card)) {
                    auto flags = memory.Read(*child + PaneField::Flags);
                    if (!flags || !helper.Stage(memory, writes, *child + PaneField::Flags,
                                                *flags & ~PaneField::Visible))
                        return false;
                } else if (screen == 3) {
                    if (role == 7) {
                        if (!Popup(memory, *child, writes, seen))
                            return false;
                    } else if (role == 8) {
                        if (!AlarmDimmer(memory, *child, writes))
                            return false;
                    } else if (!DetailTransform(memory, *child, writes, seen,
                                                card ? CardMapping() : Mapping(1), role == 10))
                        return false;
                }
            }
            if (dim && found == 32767) {
                // Native drawing walks children in reverse. Keep the dimmer
                // behind the timeline, fairy, time and prompt, above the rest.
                constexpr std::array<unsigned, 15> order{0, 1, 2,  5,  6,  7,  9, 8,
                                                         3, 4, 10, 11, 12, 13, 14};
                for (unsigned i = 0; i < order.size(); ++i)
                    if (original_order[i] != nodes[order[i]] &&
                        !helper.Stage(memory, writes, *children + 4 * i, nodes[order[i]]))
                        return false;
            }
            return found == 32767;
        }
        if (!children || !Pointer(*children, 32) || !count || *count != 8)
            return false;
        constexpr std::array<const char*, 8> names{"attention_effect_g", "touch_rect_window00_l",
                                                   "event_item_g",       "quest_list_detail",
                                                   "btn_return_l",       "btn_map_g",
                                                   "line_base_g",        "bb_btn_schedule_g"};
        unsigned found = 0;
        for (unsigned i = 0; i < 8; ++i) {
            auto child = memory.Read(*children + i * 4);
            if (!child)
                return false;
            int role = -1;
            for (unsigned j = 0; j < 8; ++j)
                if (Named(memory, *child, names[j]))
                    role = j;
            if (role < 0 || (found & (1u << role)))
                return false;
            found |= 1u << role;
            const bool moved = role < 4 || role == 6;
            if (moved != (screen == 3)) {
                auto flags = memory.Read(*child + PaneField::Flags);
                if (!flags || !helper.Stage(memory, writes, *child + PaneField::Flags,
                                            *flags & ~PaneField::Visible))
                    return false;
            } else if (screen == 3) {
                const auto start = seen.size();
                if (!DetailTransform(memory, *child, writes, seen, Mapping(1), role == 3))
                    return false;
                if (role == 2 && HudSampling::active != HudSampling::Mode::Nearest) {
                    // Both reward slots live under event_item_g. Follow the resolved panes
                    // so the inset uses the atlas row selected for this particular reward.
                    for (auto j = start; j < seen.size(); ++j)
                        if (Named(memory, seen[j], "item_icon_pane") ||
                            Named(memory, seen[j], "effect_icon_pane"))
                            helper.StageItemIconVerticalInset(memory, seen[j], writes);
                }
            }
        }
        return found == 255;
    }

    template <class Memory>
    void TrackEventScroll(Memory& memory, std::int64_t now) {
        auto& scroll = row_window.scroll;
        const float seconds = NotebookRows::scroll_seconds.load();
        if (schedule || list.empty() || !NotebookRows::smooth_scroll || seconds <= 0) {
            scroll = {};
            return;
        }
        NotebookRows::ScrollWindow window;
        window.owner = notebook_owner;
        window.layout = list.front();
        const auto state = memory.Read(window.owner + 0x254);
        window.entries = memory.Read(window.owner + 0x68).value_or(0);
        window.total = int(memory.Read(window.owner + 0x70).value_or(0) >> 24);
        if (!state || !window.entries || window.total <= 0 || window.total > 67) {
            scroll = {};
            return;
        }
        window.selection = (*state >> 8) & 255;
        const int start = static_cast<std::int8_t>(*state & 255);
        if (window.selection >= window.total || start < -2 || start >= window.total) {
            scroll = {};
            return;
        }
        window.expanded = NotebookRows::enabled && row_window.layout == window.layout;
        if (window.expanded) {
            const bool tenth = NotebookRows::show_tenth_row && !row_window.extra_art.words.empty();
            const int first = std::clamp(start, 0, std::max(0, window.total - 9));
            window.first = first - int(tenth && row_window.extra_first);
            window.count = std::min(window.total, 9 + int(tenth));
            for (unsigned i = 0; i < row_window.anchors.size(); ++i) {
                const int rank = start + row_window.positions[i] - window.first;
                if (rank >= 0 && rank < window.count)
                    window.rows[rank] =
                        memory.Read(row_window.anchors[i] + PaneField::ChildLayout).value_or(0);
            }

            // If the supplemental binding failed, Expand uses its eight-row fallback.
            if (!tenth && !row_window.full_nine && window.count == 9) {
                if (window.selection == first + 8 ||
                    (row_window.tail_window && window.selection != first &&
                     LayoutNamed(memory, window.rows[0], "QuestPlate"))) {
                    ++window.first;
                    std::rotate(window.rows.begin(), window.rows.begin() + 1, window.rows.end());
                }
                --window.count;
            }
        } else {
            constexpr std::array<unsigned, 9> order{7, 5, 3, 1, 0, 2, 4, 6, 8};
            window.first = start;
            window.count = int(order.size());
            for (unsigned i = 0; i < order.size(); ++i) {
                const U32 anchor = memory.Read(window.owner + 0x138 + 4 * order[i]).value_or(0);
                if (anchor)
                    window.rows[i] = memory.Read(anchor + PaneField::ChildLayout).value_or(0);
            }
        }
        scroll.Track(window, event_pass, now, seconds);
    }

    template <class Memory>
    void SlideEventRows(Memory& memory, U32 layout,
                        std::vector<NativeInventory::Hook::Write>& writes) {
        const auto& scroll = row_window.scroll;
        if (scroll.pass != event_pass || !scroll.offset || scroll_draw_depth ||
            !NotebookRows::smooth_scroll)
            return;
        const auto& window = scroll.window;
        const auto scale = memory.Read(window.layout + PaneField::RootOffset + PaneField::YY);
        if (!scale)
            return;
        const float pitch = 38.f * std::bit_cast<float>(*scale);
        if (!(pitch > 0 && std::isfinite(pitch)))
            return;
        const NativeInventory::Hook::Affine translate{1, 0, 0, 1, 0, pitch * scroll.offset};
        std::vector<U32> seen;
        std::vector<NativeInventory::Hook::Write> shifts;
        const auto slide = [&](U32 root, U32 row) {
            const auto begin = seen.size();
            if (!helper.Transform(memory, root, shifts, seen, translate))
                return false;
            const auto end = window.rows.begin() + window.count;
            const auto slot = std::find(window.rows.begin(), end, row);
            if (slot == end)
                return true;
            const float opacity = scroll.Visibility(int(slot - window.rows.begin()));
            if (opacity < 1.f)
                for (auto i = begin; i < seen.size(); ++i) {
                    if (!memory.Read(seen[i] + 0x28).value_or(0) ||
                        Named(memory, seen[i], NotebookRows::EventColorPane))
                        continue;
                    const auto alpha = memory.Read(seen[i] + PaneField::Alpha);
                    if (!alpha ||
                        !helper.Stage(memory, shifts, seen[i] + PaneField::Alpha,
                                      std::bit_cast<U32>(opacity * std::bit_cast<float>(*alpha))))
                        return false;
                }
            return true;
        };
        if (layout == window.layout) {
            // The scrollbar and navigation arrows are siblings of these anchors.
            for (unsigned i = 0; i < 9; ++i) {
                const U32 anchor = memory.Read(window.owner + 0x138 + 4 * i).value_or(0);
                const U32 row = anchor ? memory.Read(anchor + PaneField::ChildLayout).value_or(0) : 0;
                if (row && !slide(anchor, row))
                    return;
            }
        } else if (!slide(layout + 8, layout))
            return;
        for (const auto& w : shifts)
            memory.Write(w.address, w.after);
        writes.insert(writes.end(), shifts.begin(), shifts.end());
        scroll_draw_depth = frames.size();
    }

    template <class Memory>
    void TrackEventCards(Memory& memory, std::int64_t now) {
        const float duration = event_focus_seconds.load();
        if (schedule || duration <= 0 || list.size() < 1 + event_cards.size())
            return;
        for (unsigned i = 0; i < event_cards.size(); ++i) {
            const U32 row = list[i + 1];
            const auto binding = memory.Read(row + 0x178);
            if (!binding || (*binding & 255) == 255)
                continue;
            const U32 all = prompt_hook.Child(memory, row + 8, "all");
            const U32 selected = all ? prompt_hook.Child(memory, all, "quest_plate_selected") : 0;
            const auto flags =
                selected ? memory.Read(selected + PaneField::Flags) : std::optional<U32>{};
            if (flags)
                event_cards[i].Update(row, *binding & 255, (*flags & 1) != 0, event_pass, now,
                                      duration);
        }
    }

    template <class Memory>
    void DrawEventFocus(Memory& memory, const EventCardFocus& card, U32 cursor) {
        const U32 all = prompt_hook.Child(memory, card.layout + 8, "all");
        const auto face = [&](const char* group, const char* name) {
            const U32 node = prompt_hook.Child(memory, all, group);
            return node ? prompt_hook.Child(memory, node, name) : 0;
        };
        const U32 small = face("quest_plate_default", "quest_plate_def_pane");
        const U32 large = face("quest_plate_selected", "quest_plate_sel_pane");
        if (!small || !large)
            return;
        const U32 a = memory.Read(small + 0x28).value_or(0),
                  b = memory.Read(large + 0x28).value_or(0);
        if (!Pointer(a, 0x28) || !Pointer(b, 0x28))
            return;
        const auto read = [&](U32 at) {
            return std::bit_cast<float>(memory.Read(at).value_or(0x7fc00000));
        };
        const float left = read(a + 0x14), selected_left = read(b + 0x14);
        const float width = read(a + 0x20), wide = read(b + 0x20);
        if (!(width > 0 && wide > 0))
            return;
        const bool selected = card.motion.focused;
        const float target_left = std::lerp(left, selected_left, card.amount);
        const float target_width = std::lerp(width, wide, card.amount);
        std::vector<NativeInventory::Hook::Write> writes;
        const auto resize = [&](U32 pane, float ratio, float offset) {
            if (!pane || !std::isfinite(ratio) || ratio <= 0 || !std::isfinite(offset))
                return false;
            for (U32 axis : {pane + PaneField::XX, pane + PaneField::YX}) {
                const float basis = read(axis), origin = read(axis + 12);
                const float scaled = basis * ratio, shifted = origin + basis * offset;
                if (!std::isfinite(scaled) || !std::isfinite(shifted))
                    return false;
                helper.Stage(memory, writes, axis, std::bit_cast<U32>(scaled));
                helper.Stage(memory, writes, axis + 12, std::bit_cast<U32>(shifted));
            }
            return true;
        };
        if (cursor) {
            // CursorQuestPlate has solid and pulsing three-piece frames. Slide
            // each end with its card edge and stretch just the strip between them.
            const float dx_left = target_left - selected_left;
            const float dx_right = dx_left + (target_width - wide);
            const U32 root = prompt_hook.Child(memory, cursor + 8, "all");
            for (bool pulse : {false, true}) {
                const U32 group = prompt_hook.Child(
                    memory, root, pulse ? "cursor_quest_anim_g" : "cursor_quest_base_g");
                const U32 cap_left = prompt_hook.Child(
                    memory, group, pulse ? "cursor_quest_anim00_pane00" : "cursor_quest_pane00");
                const U32 middle = prompt_hook.Child(
                    memory, group, pulse ? "cursor_quest_anim00_pane01" : "cursor_quest_pane01");
                const U32 cap_right = prompt_hook.Child(
                    memory, group, pulse ? "cursor_quest_anim00_pane02" : "cursor_quest_pane02");
                const U32 geo = memory.Read(middle + 0x28).value_or(0);
                if (!Pointer(geo, 0x28))
                    return;
                const float strip_width = read(geo + RectField::Width);
                if (!std::isfinite(strip_width) || strip_width <= 0)
                    return;
                const float ratio = 1.f + (dx_right - dx_left) / strip_width;
                if (!resize(cap_left, 1.f, dx_left) || !resize(cap_right, 1.f, dx_right) ||
                    !resize(middle, ratio, dx_left + (1.f - ratio) * read(geo + RectField::X)))
                    return;
            }
        } else {
            const float ratio = target_width / (selected ? wide : width);
            const float offset = target_left - ratio * (selected ? selected_left : left);
            if (!resize(selected ? large : small, ratio, offset))
                return;
            // The same selection pose moves these groups horizontally. Preserve
            // their native sizes and their independently animated children.
            const float delta = card.amount - float(selected);
            std::vector<U32> seen;
            for (auto [name, shift] : {std::pair{"e_quest_title_g", -16.f},
                                       {"char_seal", -3.f},
                                       {"text_new", -23.f},
                                       {"text_new_effect", -24.f}}) {
                const U32 node = prompt_hook.Child(memory, all, name);
                if (node && !helper.Transform(memory, node, writes, seen,
                                              {1, 0, 0, 1, read(all + PaneField::XX) * shift * delta,
                                               read(all + PaneField::YX) * shift * delta}))
                    return;
            }
        }
        for (const auto& w : writes)
            memory.Write(w.address, w.after);
        frames.back().insert(frames.back().end(), writes.begin(), writes.end());
    }

    U32 event_header = 0;

    template <class Memory>
    void ClipEventCursor(Memory& memory, U32 cursor) {
        const auto bottom = SubmenuHeader::PlateBottom(memory, event_header);
        if (!bottom || *bottom <= 0.f)
            return;
        const U32 table = memory.Read(cursor + 0x154).value_or(0),
                  count = memory.Read(cursor + 0x158).value_or(0);
        if (!count || count > 128 || !Pointer(table, count * 4))
            return;
        std::vector<NativeInventory::Hook::Write> clip;
        for (unsigned i = 0; i < count; ++i) {
            const U32 pane = memory.Read(table + 4 * i).value_or(0);
            if (!Pointer(pane, PaneField::Size))
                continue;
            const U32 geo = memory.Read(pane + PaneField::Geometry).value_or(0);
            if (geo && (memory.Read(geo + 4).value_or(0) & 0xffff) == 6)
                ScheduleRows::ClipScrollPane(memory, pane, *bottom,
                                             std::numeric_limits<float>::infinity(), clip);
        }
        for (const auto& w : clip)
            memory.Write(w.address, w.after);
        frames.back().insert(frames.back().end(), clip.begin(), clip.end());
    }

    template <class Memory>
    void Pass(Memory& memory, U32 manager, U32 screen, std::int64_t now = 0) {
        pass = screen;
        if (screen != 5)
            return;
        ++event_pass;
        event_header = 0;
        detail_text_panes.clear();
        active = false;
        event_map = 0;
        routed.clear();
        schedule_status = 0;
        NotebookPrompt::status = 0;
        if (!enabled.load()) {
            alarm = {};
            return;
        }
        for (unsigned i = 0; i < Count; ++i) {
            auto& p = frame[i];
            p = {poses[i].x.load(), poses[i].y.load(), poses[i].scale.load()};
            if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.scale))
                return;
            p.scale = std::max(p.scale, .0001f);
        }

        // Preserve the original Set Alarm target scale independently of the resting card.
        frame[4] = frame[1];
        MapFade(memory);
        auto bottom = memory.Read(manager + 28), top = memory.Read(manager + 20);
        NativeInventory::Hook::Buckets from, to;
        if (!bottom || !top || *bottom == *top || !helper.ReadQueue(memory, *bottom, from) ||
            !helper.ReadQueue(memory, *top, to))
            return;
        // Discover the active page from actual submissions. Optional cursors and
        // dormant Events layouts must not gate the Schedule page.
        U32 submitted_schedule = 0;
        for (const auto& bucket : from)
            for (auto entry : bucket)
                if (LayoutNamed(memory, entry, "MenuSchedule")) {
                    if (submitted_schedule)
                        return;
                    submitted_schedule = entry;
                }
        if (submitted_schedule) {
            schedule_status = 1;
            schedule = true;
            panel = submitted_schedule;
            list.clear();
            bar.clear();
            auto upper = memory.Read(manager + 16);
            NativeInventory::Hook::Buckets up;
            if (!upper || !helper.ReadQueue(memory, *upper, up))
                return;
            bool grid = false;
            for (const auto& bucket : up)
                for (auto entry : bucket) {
                    const bool is_grid = LayoutNamed(memory, entry, "UpSchedule");
                    if (is_grid || LayoutNamed(memory, entry, "CursorScheFrame") ||
                        LayoutNamed(memory, entry, "CursorPointer")) {
                        list.push_back(entry);
                        grid |= is_grid;
                    }
                }
            if (!grid)
                return;
            auto touch = schedule_rows.owner ? memory.Read(schedule_rows.owner + 0x6b0)
                                             : std::optional<U32>{};
            auto owner_panel = schedule_rows.owner ? memory.Read(schedule_rows.owner + 0x44)
                                                   : std::optional<U32>{};
            for (const auto& bucket : from)
                for (auto entry : bucket)
                    if (LayoutNamed(memory, entry, "CursorTouch") ||
                        (touch && owner_panel && *owner_panel == panel && entry == *touch &&
                         Pointer(entry, 0x16c)))
                        bar.push_back(entry);
            // The native X handler sets owner+0x0c and +0x0d to mode 2
            // when it installs the alarm update and draw callbacks.
            const U32 owner = notebook_owner;
            const bool bound = Pointer(owner, 0x4c) && (memory.Read(owner + 0x44) == panel ||
                                                        memory.Read(owner + 0x48) == panel);
            const bool editing = bound && ((memory.Read(owner + 0xc).value_or(0) >> 8) & 255) == 2;
            alarm.Update(bound ? owner : 0, editing, now);
            schedule_status = 2;
        } else if (schedule) {
            schedule = false;
            panel = 0;
            list.clear();
            bar.clear();
        }
        if (!submitted_schedule)
            alarm = {};
        const bool expanded = NotebookRows::enabled.load();
        if (!schedule && row_window.layout && expanded) {
            // Keep the top left of the list and the right edge of the detail
            // panel anchored as the columns change size.
            frame[0].x *= .78f;
            frame[0].y += .22f * 32.f * frame[0].scale;
            frame[0].scale *= .78f;
        }
        if (expanded) {
            frame[1].x -= .23f * 310.f * frame[1].scale;
            frame[1].y -= .23f * 32.f * frame[1].scale;
            frame[1].scale *= 1.23f;
        }
        if (!panel)
            return;
        // Clear the notification textbox in the same screen pixels as the editor's Y offset.
        if (NotebookPrompt::PresentationPhase(memory, notebook_owner).value_or(0) != 0)
            frame[1].y -= 15.f;
        frame[2] = frame[1]; // Event Notes character strip follows the description.
        unsigned panels = 0;
        std::vector<U32> selected;
        for (unsigned i = 0; i < 16; ++i) {
            std::vector<U32> keep;
            for (auto entry : from[i]) {
                if (entry == panel || std::find(bar.begin(), bar.end(), entry) != bar.end()) {
                    if (std::find(selected.begin(), selected.end(), entry) != selected.end())
                        return;
                    for (const auto& bucket : to)
                        if (std::find(bucket.begin(), bucket.end(), entry) != bucket.end())
                            return;
                    selected.push_back(entry);
                    to[i].push_back(entry);
                    if (entry == panel) {
                        ++panels;
                        keep.push_back(entry);
                    }
                } else
                    keep.push_back(entry);
            }
            from[i] = std::move(keep);
            if (to[i].size() > 32)
                return;
        }
        if (panels != 1)
            return;
        for (auto layout : selected) {
            std::vector<NativeInventory::Hook::Write> w;
            if (!Prepare(memory, layout, 3, w)) {
                if (schedule)
                    schedule_status = 3;
                return;
            }
        }
        for (auto layout : list) {
            std::vector<NativeInventory::Hook::Write> w;
            if (!Prepare(memory, layout, 2, w)) {
                if (schedule)
                    schedule_status = 4;
                return;
            }
        }
        for (auto [address, q] : {std::pair{*bottom, &from}, std::pair{*top, &to}})
            for (unsigned p = 0; p < 16; ++p)
                for (unsigned i = 0; i < (*q)[p].size(); ++i)
                    if (!memory.Read(DrawQueue::Entry(address, p, i)))
                        return;
        for (auto [address, q] : {std::pair{*bottom, &from}, std::pair{*top, &to}}) {
            U32 total = 0;
            for (unsigned p = 0; p < 16; ++p) {
                for (unsigned i = 0; i < (*q)[p].size(); ++i)
                    memory.Write(DrawQueue::Entry(address, p, i), (*q)[p][i]);
                memory.Write(DrawQueue::Count(address, p), U32((*q)[p].size()));
                total += (*q)[p].size();
            }
            memory.Write(address + DrawQueue::Total, total);
        }
        routed = std::move(selected);
        active = true;
        if (schedule)
            schedule_status = 5;
        if (!schedule) {
            NativeInventory::Hook::Buckets upper;
            if (helper.ReadQueue(memory, memory.Read(manager + 16).value_or(0), upper))
                for (const auto& bucket : upper)
                    for (U32 entry : bucket)
                        if (LayoutNamed(memory, entry, "SubMenuTitle"))
                            event_header = entry;
        }
        const bool bound_schedule = schedule && schedule_rows.owner &&
                                    memory.Read(schedule_rows.owner + 0x44) == panel &&
                                    memory.Read(schedule_rows.owner + 0x38) == schedule_rows.layout;
        if (bound_schedule) {
            const int selection =
                int((memory.Read(schedule_rows.owner + 0x10).value_or(~0u) >> 8) & 255);
            schedule_rows.focus.Track(schedule_rows.layout, schedule_rows.total, selection,
                                      event_pass, now, event_focus_seconds);
        } else
            schedule_rows.focus = {};
        schedule_rows.TrackScroll(memory, schedule ? panel : 0, event_pass, now);
        TrackEventScroll(memory, now);
        TrackEventCards(memory, now);
    }

    template <class Memory>
    bool Arrows(Memory& memory, U32 layout, std::vector<NativeInventory::Hook::Write>& writes) {
        const bool events = LayoutNamed(memory, layout, "UpQuestlist");
        if (!events && !LayoutNamed(memory, layout, "UpSchedule"))
            return true;
        auto children = memory.Read(layout + PaneField::RootOffset + PaneField::Children),
             count = memory.Read(layout + PaneField::RootOffset + PaneField::ChildCount);
        if (!children || !count || *count != 1)
            return false;
        auto all = memory.Read(*children);
        if (!all || !Named(memory, *all, "all"))
            return false;
        children = memory.Read(*all + PaneField::Children);
        count = memory.Read(*all + PaneField::ChildCount);
        if (!children || !count || *count > 32)
            return false;
        std::vector<U32> seen;
        for (unsigned i = 0; i < *count; ++i) {
            auto node = memory.Read(*children + i * 4);
            if (!node)
                return false;
            if (!Named(memory, *node, "direct_up") && !Named(memory, *node, "direct_down"))
                continue;
            const auto& p = frame[events ? 5 : 9];
            const float scale = Mapping(events ? 0 : 3).xx;
            // Offsets in final top-screen coordinates, independent of list scale.
            if (!helper.Transform(memory, *node, writes, seen,
                                  {1, 0, 0, 1, p.x / scale, p.y / scale}))
                return false;
        }
        return true;
    }

    template <class Memory>
    bool ScrollbarPosition(Memory& memory, U32 layout,
                           std::vector<NativeInventory::Hook::Write>& writes) {
        const bool events = LayoutNamed(memory, layout, "UpQuestlist");
        if (!events && !LayoutNamed(memory, layout, "UpSchedule"))
            return true;
        auto children = memory.Read(layout + PaneField::RootOffset + PaneField::Children),
             count = memory.Read(layout + PaneField::RootOffset + PaneField::ChildCount);
        if (!children || !count || *count != 1)
            return false;
        auto all = memory.Read(*children);
        if (!all || !Named(memory, *all, "all"))
            return false;
        children = memory.Read(*all + PaneField::Children);
        count = memory.Read(*all + PaneField::ChildCount);
        if (!children || !count || *count > 64)
            return false;
        for (unsigned i = 0; i < *count; ++i) {
            auto node = memory.Read(*children + 4 * i);
            if (!node)
                return false;
            if (!Named(memory, *node, "scroll_bar_l"))
                continue;
            // Normalize the complete rendered track to the Schedule pose.
            // Measure after row expansion; the two pages use different heights
            // and list scales. Their thumb fractions remain independent.
            std::vector<U32> seen;
            std::vector<NativeInventory::Hook::Write> probe;
            if (!helper.Transform(memory, *node, probe, seen, {1, 0, 0, 1, 0, 0}))
                return false;
            float left = 1e9f, top = 1e9f, right = -1e9f, bottom = -1e9f;
            float native_left = 1e9f, native_top = 1e9f, native_right = -1e9f,
                  native_bottom = -1e9f;
            unsigned found = 0;
            const auto f = [&](U32 at) -> std::optional<float> {
                auto bits = memory.Read(at);
                if (!bits)
                    return {};
                float v = std::bit_cast<float>(*bits);
                return std::isfinite(v) ? std::optional<float>(v) : std::nullopt;
            };
            for (auto pane : seen) {
                const bool lower = Named(memory, pane, "bb_pane02");
                if (!lower && !Named(memory, pane, "bb_pane00"))
                    continue;
                auto geometry = memory.Read(pane + PaneField::Geometry);
                if (!geometry || !Pointer(*geometry, 0x28))
                    return false;
                auto x = f(*geometry + RectField::X), y = f(*geometry + RectField::Y),
                     w = f(*geometry + RectField::Width), h = f(*geometry + RectField::Height);
                auto sx = f(pane + PaneField::XX), sy = f(pane + PaneField::YY),
                     tx = f(pane + PaneField::TranslateX), ty = f(pane + PaneField::TranslateY);
                if (!x || !y || !w || !h || !sx || !sy || !tx || !ty || *w <= 0 || *h <= 0 ||
                    *sx <= 0 || *sy <= 0)
                    return false;
                // The upper cap starts at atlas row 64. Keep linear filtering
                // inside that row at the outside edge and preserve the strip join.
                if (!lower && HudSampling::active != HudSampling::Mode::Nearest &&
                    f(*geometry + 0x28) == 432.f / 512 && f(*geometry + 0x2c) == 64.f / 128 &&
                    f(*geometry + 0x30) == 16.f / 512 && f(*geometry + 0x34) == 8.f / 128) {
                    helper.Stage(memory, writes, *geometry + 0x2c, std::bit_cast<U32>(64.5f / 128));
                    helper.Stage(memory, writes, *geometry + 0x34, std::bit_cast<U32>(7.5f / 128));
                }
                left = std::min(left, *tx + *sx * *x);
                right = std::max(right, *tx + *sx * (*x + *w));
                top = std::min(top, *ty + *sy * *y);
                bottom = std::max(bottom, *ty + *sy * (*y + *h));
                native_left = std::min(native_left, *x);
                native_right = std::max(native_right, *x + *w);
                const float extended_y = *y + (lower ? 120.f : 0.f);
                native_top = std::min(native_top, extended_y);
                native_bottom = std::max(native_bottom, extended_y + *h);
                ++found;
            }
            if (found != 2 || right <= left || bottom <= top)
                return false;
            const auto& target = frame[3];
            const auto& offset = frame[8];
            const auto list_pose = Mapping(events ? 0 : 3);
            const float list_scale = list_pose.xx;
            if (list_scale <= 0 || target.scale <= 0)
                return false;
            const float ax =
                (native_right - native_left) * target.scale / (list_scale * (right - left));
            const float ay =
                (native_bottom - native_top) * target.scale / (list_scale * (bottom - top));
            const float target_x = target.x + offset.x + native_left * target.scale;
            const float target_y = target.y + offset.y + native_top * target.scale;
            seen.clear();
            if (!helper.Transform(memory, *node, writes, seen,
                                  {ax, 0, 0, ay, (target_x - list_pose.tx) / list_scale - ax * left,
                                   (target_y - list_pose.ty) / list_scale - ay * top}))
                return false;

            // ScrollBar.mfl uses the middle eight texels of a sixteen-texel
            // track for the channel. Native pane vertices snap to whole HUD
            // pixels. Quantize the rail once, then inset both thumb edges by
            // the same number of pixels, including at fractional editor poses.
            const float rail_x = std::floor(target_x);
            const float width =
                std::floor(target_x + (native_right - native_left) * target.scale) - rail_x;
            if (width >= 3) {
                const float inset =
                    std::min(std::ceil(width * .25f), std::floor((width - 1) * .5f));
                for (U32 pane : seen) {
                    if (!Named(memory, pane, "bar00_pane") && !Named(memory, pane, "bar01_pane") &&
                        !Named(memory, pane, "bar02_pane"))
                        continue;
                    auto geo = memory.Read(pane + PaneField::Geometry);
                    if (!geo || !Pointer(*geo, 0x28))
                        return false;
                    const auto gx = f(*geo + RectField::X), gw = f(*geo + RectField::Width);
                    if (!gx || !gw || *gw <= 0)
                        return false;
                    const float scale_x = (width - 2 * inset) / (*gw * list_scale);
                    // A small fraction keeps exact snapped edges on their
                    // intended pixel after native float24 matrix conversion.
                    const float x =
                        (rail_x + inset + .125f - list_pose.tx) / list_scale - scale_x * *gx;
                    writes.push_back({pane + PaneField::XX, *memory.Read(pane + PaneField::XX),
                                      std::bit_cast<U32>(scale_x)});
                    writes.push_back({pane + PaneField::TranslateX,
                                      *memory.Read(pane + PaneField::TranslateX),
                                      std::bit_cast<U32>(x)});
                }
            }
            return true;
        }
        return false;
    }

    // QuestPlate can be submitted directly or bound to a null_pointer in UpQuestlist.
    // Its category color is a separate sprite underneath the selectable plate.
    template <class Memory>
    void HideEventColors(Memory& memory, U32 layout) {
        if (LayoutNamed(memory, layout, "UpQuestlist")) {
            const U32 table = memory.Read(layout + 0x154).value_or(0),
                      count = memory.Read(layout + 0x158).value_or(0);
            if (!count || count > 128 || !Pointer(table, 4 * count))
                return;
            for (U32 i = 0; i < count; ++i) {
                const U32 slot = memory.Read(table + 4 * i).value_or(0);
                if (!Pointer(slot, PaneField::Size))
                    continue;
                const U32 row = memory.Read(slot + PaneField::ChildLayout).value_or(0);
                if (LayoutNamed(memory, row, "QuestPlate"))
                    HideEventColors(memory, row);
            }
        } else if (LayoutNamed(memory, layout, "QuestPlate")) {
            const U32 pane = EventColorSheet(memory, layout);
            if (!pane)
                return;
            const auto flags = memory.Read(pane + PaneField::Flags);
            if (flags && (*flags & 1)) {
                frames.back().push_back(
                    {pane + PaneField::Flags, *flags, *flags & ~PaneField::Visible});
                memory.Write(pane + PaneField::Flags, *flags & ~PaneField::Visible);
            }
        }
    }

    template <class Memory>
    static U32 EventColorSheet(Memory& memory, U32 row) {
        const U32 table = memory.Read(row + 0x154).value_or(0),
                  count = memory.Read(row + 0x158).value_or(0);
        if (!count || count > 128 || !Pointer(table, 4 * count))
            return 0;
        for (U32 i = 0; i < count; ++i) {
            const U32 pane = memory.Read(table + 4 * i).value_or(0);
            if (Pointer(pane, PaneField::Size) && Named(memory, pane, NotebookRows::EventColorPane))
                return pane;
        }
        return 0;
    }

    // Read centers from the bound slots after the list and scroll transforms.
    // Some recycled color panes retain an offset from their slot.
    template <class Memory>
    void FitEventSheets(Memory& memory, U32 layout) {
        if (list.empty() || NotebookRows::hide_event_colors)
            return;
        const U32 up = list.front();
        const bool parent = layout == up;
        if (!parent && !LayoutNamed(memory, layout, "QuestPlate"))
            return;
        const auto read = [&](U32 at) {
            return std::bit_cast<float>(memory.Read(at).value_or(0x7fc00000));
        };
        const float height =
            38.f * read(up + PaneField::RootOffset + PaneField::YY) * (parent ? 1.f : frame[0].scale);
        if (!(height > 0 && std::isfinite(height)))
            return;
        const auto fit = [&](U32 row, U32 anchor) {
            const U32 pane = EventColorSheet(memory, row);
            if (!pane)
                return;
            const U32 geo = memory.Read(pane + PaneField::Geometry).value_or(0);
            if (memory.Read(geo + RectField::Y) != std::bit_cast<U32>(-19.f) ||
                memory.Read(geo + RectField::Height) != std::bit_cast<U32>(38.f))
                return;
            const float center = read(anchor + PaneField::TranslateY);
            if (!std::isfinite(center))
                return;
            const auto pose = NotebookRows::EventCell{center, height}.SheetPose();
            for (auto [off, value] :
                 {std::pair{PaneField::YY, pose[0]}, std::pair{PaneField::TranslateY, pose[1]}}) {
                const auto old = memory.Read(pane + off);
                if (old && *old != value) {
                    frames.back().push_back({pane + off, *old, value});
                    memory.Write(pane + off, value);
                }
            }
        };
        if (!parent) {
            fit(layout, layout + 8);
            return;
        }
        for (unsigned i = 0; i < row_window.anchors.size(); ++i) {
            const U32 slot = memory.Read(notebook_owner + 0x138 + 4 * i).value_or(0);
            const U32 row = slot ? memory.Read(slot + PaneField::ChildLayout).value_or(0) : 0;
            if (row && LayoutNamed(memory, row, "QuestPlate"))
                fit(row, slot);
        }
    }

    template <class Memory>
    U32 LastColorSheet(Memory& memory, U32 layout, bool visible_window = false) {
        if (pass >= 4 || NotebookRows::hide_event_colors || !Pointer(notebook_owner, 0x258))
            return 0;
        const U32 up = memory.Read(notebook_owner + 0x34).value_or(0);
        if (layout != up && !LayoutNamed(memory, layout, "QuestPlate"))
            return 0;
        if (!LayoutNamed(memory, up, "UpQuestlist"))
            return 0;
        const U32 row = row_window.LastEventLayout(memory, notebook_owner, up, visible_window);
        return row && (layout == up || layout == row) ? EventColorSheet(memory, row) : 0;
    }

    template <class Memory>
    void Begin(Memory& memory, U32 layout, bool widescreen = false) {
        BeginLayout(memory, layout, widescreen);
        if (active && !schedule && pass < 4 && !list.empty()) {
            for (unsigned i = 0; i < event_cards.size(); ++i) {
                const auto& card = event_cards[i];
                if (card.pass_number != event_pass || card.amount == float(card.motion.focused))
                    continue;
                if (card.motion.focused && layout == list.back() &&
                    LayoutNamed(memory, layout, "CursorQuestPlate")) {
                    DrawEventFocus(memory, card, layout);
                    break;
                }
                if (!event_draw_depth[i] && (layout == list.front() || layout == card.layout)) {
                    DrawEventFocus(memory, card, 0);
                    event_draw_depth[i] = frames.size();
                }
            }
        }

        // A full scrolling window can end a few pixels above the viewport,
        // even with more journal entries below it. Close that narrow gap with
        // the bottom row's actual color. Longer extensions remain optional.
        if (!active || schedule || pass >= 4)
            return;
        const auto& scroll = row_window.scroll;
        if (scroll.pass == event_pass &&
            scroll.HasLeavingBelow(scroll.window.first + scroll.window.count - 1))
            return;
        const U32 pane = LastColorSheet(memory, layout, true);
        if (!pane)
            return;
        const U32 geo = memory.Read(pane + PaneField::Geometry).value_or(0);
        if (!Pointer(geo, 0x28) || (memory.Read(geo + 4).value_or(0) & 0xffff) != 4)
            return;
        const auto y = memory.Read(geo + RectField::Y), h = memory.Read(geo + RectField::Height),
                   sy = memory.Read(pane + PaneField::YY),
                   ty = memory.Read(pane + PaneField::TranslateY);
        if (!y || !h || !sy || !ty)
            return;
        U32 scale = *sy, offset = *ty;
        const bool full = NotebookRows::extend_last_event_color &&
                          !NotebookRows::fade_last_event_color &&
                          LastColorSheet(memory, layout) == pane;
        NotebookRows::ExtendSheet(*y, *h, scale, offset,
                                  full ? std::numeric_limits<float>::infinity()
                                       : NotebookRows::BottomGapPixels);
        if (scale != *sy) {
            frames.back().push_back({pane + PaneField::YY, *sy, scale});
            frames.back().push_back({pane + PaneField::TranslateY, *ty, offset});
            memory.Write(pane + PaneField::YY, scale);
            memory.Write(pane + PaneField::TranslateY, offset);
        }
    }

    template <class Memory>
    void BeginLayout(Memory& memory, U32 layout, bool widescreen) {
        frames.emplace_back();
        if (pass < 4 && event_map && layout == event_map) {
            const auto& p = frame[EventMap];
            if (p.x == 0 && p.y == 0 && p.scale == 1)
                return;
            const U32 all = prompt_hook.Child(memory, layout + 8, "all");
            const U32 map = all ? prompt_hook.Child(memory, all, "event_map_g") : 0;
            if (!map)
                return;
            // The 256 x 240 map image (including inset and caption) is centered
            // at 200,120. The fullscreen dimmer is a sibling of this group.
            std::vector<U32> seen;
            auto& writes = frames.back();
            if (!helper.Transform(memory, map, writes, seen,
                                  {p.scale, 0, 0, p.scale, p.x + 200.f * (1.f - p.scale),
                                   p.y + 120.f * (1.f - p.scale)})) {
                writes.clear();
                return;
            }
            for (const auto& w : writes)
                memory.Write(w.address, w.after);
            return;
        }
        const float darkness = background_darkness.load();
        if (pass == 2 && (widescreen || darkness > 0) &&
            LayoutNamed(memory, layout, "CommonUpBg")) {
            auto& writes = frames.back();
            if (widescreen) {
                std::vector<U32> seen;
                constexpr float factor = 16.f / 15.f;
                if (!helper.Transform(memory, layout + 8, writes, seen,
                                      {factor, 0, 0, 1, 200.f * (1.f - factor), 0})) {
                    writes.clear();
                    return;
                }
            }
            if (darkness > 0 && NativeMenuRate::scene.load() == NativeMenuRate::Scene::Notebook) {
                const U32 all = prompt_hook.Child(memory, layout + 8, "all");
                const U32 pane = all ? prompt_hook.Child(memory, all, "common_bg_up_pane0") : 0;
                if (pane)
                    for (U32 off : {PaneField::Red, PaneField::Green, PaneField::Blue}) {
                        const auto value = memory.Read(pane + off);
                        if (value)
                            writes.push_back({pane + off, *value,
                                              std::bit_cast<U32>(std::bit_cast<float>(*value) *
                                                                 (1.f - darkness))});
                    }
            }
            for (const auto& w : writes)
                memory.Write(w.address, w.after);
            return;
        }

        // Schedule row geometry also applies when panel relocation is disabled.
        std::vector<NativeInventory::Hook::Write> schedule_writes;
        if (pass == 2 && schedule_rows.Expand(memory, layout, helper, schedule_writes)) {
            for (auto w : schedule_writes)
                memory.Write(w.address, w.after);
            frames.back() = std::move(schedule_writes);
        }
        if (pass == 2)
            schedule_rows.DrawAlarm(memory, layout,
                                    active && schedule && schedule_rows.scroll.pass == event_pass,
                                    frames.back());
        if (pass < 4 && NotebookRows::hide_event_colors)
            HideEventColors(memory, layout);
        if (!active)
            return;
        const bool upper = pass < 4 && std::find(list.begin(), list.end(), layout) != list.end();
        const bool moved = (pass == 3 || pass == 5) &&
                           std::find(routed.begin(), routed.end(), layout) != routed.end();
        if (!upper && !moved)
            return;
        std::vector<NativeInventory::Hook::Write> extra;
        if (!schedule && pass < 4) {
            const auto& scroll = row_window.scroll;
            const float offset = scroll.pass == event_pass && scroll.window.layout == layout &&
                                         NotebookRows::smooth_scroll
                                     ? scroll.offset
                                     : 0.f;
            if (!row_window.Expand(memory, layout, helper, extra, offset))
                extra.clear();
        }
        if (schedule && pass == 3 && layout == panel) {
            std::vector<NativeInventory::Hook::Write> detail;
            if (ScheduleDetail::Prepare(memory, panel, schedule_rows.owner, helper, detail))
                extra.insert(extra.end(), detail.begin(), detail.end());
        }
        if (pass == 2) {
            std::vector<NativeInventory::Hook::Write> arrows;
            if (Arrows(memory, layout, arrows))
                extra.insert(extra.end(), arrows.begin(), arrows.end());
        }
        for (const auto& w : extra)
            memory.Write(w.address, w.after);
        if (upper && schedule && pass == 2 &&
            (ScheduleRows::enlarge_selected || schedule_rows.scroll.pass == event_pass))
            schedule_rows.Slide(memory, layout, extra);
        if (upper && !schedule)
            SlideEventRows(memory, layout, extra);
        // Compose after the row hooks have resized/repositioned the track and
        // thumb, so translation cannot replace their extended geometry.
        if (pass == 2) {
            std::vector<NativeInventory::Hook::Write> scrollbar;
            if (ScrollbarPosition(memory, layout, scrollbar)) {
                for (auto w : scrollbar)
                    memory.Write(w.address, w.after);
                extra.insert(extra.end(), scrollbar.begin(), scrollbar.end());
            }
        }
        std::vector<NativeInventory::Hook::Write> writes;
        if (!Prepare(memory, layout, pass, writes)) {
            for (auto i = extra.rbegin(); i != extra.rend(); ++i)
                memory.Write(i->address, i->before);
            return;
        }
        frames.back().insert(frames.back().end(), extra.begin(), extra.end());
        for (const auto& w : writes)
            memory.Write(w.address, w.after);
        frames.back().insert(frames.back().end(), writes.begin(), writes.end());
        if (upper && !schedule) {
            FitEventSheets(memory, layout);
            if (event_header && pass == 2 && layout == list.back() &&
                LayoutNamed(memory, layout, "CursorQuestPlate"))
                ClipEventCursor(memory, layout);
        }
    }

    template <class Memory>
    U32 PromptRoot(Memory& memory, U32 layout, U32 sp) {
        if (active && pass == 3 && layout == panel &&
            LayoutNamed(memory, layout, schedule ? "MenuSchedule" : "MenuQuestlist")) {
            // Keep the explicit map overlay fade, but follow the page scrollbar
            // rather than a description that disappears on empty selections.
            const float opacity =
                prompt_hook.ScrollbarOpacity(memory, notebook_owner, schedule).value_or(1.f) *
                detail_opacity;
            return prompt_hook.Build(memory, layout, notebook_owner, sp, opacity,
                                     1.f - .55f * alarm.dim);
        }
        prompt_hook.frames.emplace_back();
        auto& scratch = prompt_hook.frames.back();
        U32 root = layout + PaneField::RootOffset;
        if (active && schedule && pass == 2 && layout == schedule_rows.layout &&
            schedule_rows.scroll.pass == event_pass)
            root = schedule_rows.scroll.DrawEdge(memory, scratch, root, sp, schedule_rows.focus);
        if (active && !schedule && pass == 2 && layout == row_window.layout)
            root = row_window.DrawExtra(memory, scratch, root, sp, frame[0].scale);
        if (active && !schedule && pass == 2 && NotebookRows::smooth_scroll &&
            layout == row_window.scroll.window.layout && row_window.scroll.pass == event_pass)
            root = row_window.scroll.DrawLeaving(memory, scratch, root, sp);
        return NotebookRows::fade_last_event_color
                   ? NotebookRows::DrawFade(memory, scratch, root, sp,
                                            LastColorSheet(memory, layout))
                   : root;
    }

    template <class Memory>
    void End(Memory& memory) {
        if (frames.empty())
            return;
        if (scroll_draw_depth == frames.size())
            scroll_draw_depth = 0;
        for (auto& depth : event_draw_depth)
            if (depth == frames.size())
                depth = 0;
        for (auto i = frames.back().rbegin(); i != frames.back().rend(); ++i)
            memory.Write(i->address, i->before);
        frames.pop_back();
    }
};
}
