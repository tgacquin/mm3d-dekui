// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/guest_addresses.h"
#include "mm3d/items_map_prompt.h"
#include "mm3d/ui_layout.h"

namespace MM3D::WorldMapPrompt {

using namespace NativeInventory;

// Use emulated time, preserving the current opacity when zoom reverses.
struct ZoomFade {
    U32 owner = 0;
    std::int64_t last = 0;
    float value = 0;
    bool target = false;

    void Reset() {
        *this = {};
    }

    float Update(U32 current, bool zoomed, std::int64_t now) {
        if (owner != current || now < last || now - last > 500000) {
            Reset();
            owner = current;
        } else {
            const float step = float(now - last) / 150000.f;
            value = std::clamp(value + (target ? step : -step), 0.f, 1.f);
        }
        last = now;
        target = zoomed;
        return value;
    }
};

inline AtomicButtonPose pose{0, 0, .8f}, native_pose, banner_pose;

inline void ApplyBanner(const ButtonPose& p) {
    banner_pose.x = p.x;
    banner_pose.y = p.y;
    banner_pose.scale = p.scale;
}

inline void ApplyNative(const ButtonPose& p) {
    native_pose.x = p.x;
    native_pose.y = p.y;
    native_pose.scale = p.scale;
}

inline void Apply(const ButtonPose& p) {
    pose.x = p.x;
    pose.y = p.y;
    pose.scale = p.scale;
}

inline constexpr ButtonPose DefaultNativeSelect{0, 400, 1}, DefaultSelect{0, 0, .8f};
inline AtomicButtonPose native_select{0, 400, 1}, select_pose{0, 0, .8f};

inline void ApplySelect(const ButtonPose& native, const ButtonPose& select) {
    native_select.x = native.x;
    native_select.y = native.y;
    native_select.scale = native.scale;
    select_pose.x = select.x;
    select_pose.y = select.y;
    select_pose.scale = select.scale;
}

struct Hook {
    ItemsMapPrompt::Hook source;
    OcarinaPrompt::Hook move_prompt;
    ZoomFade move_fade;
    std::vector<std::vector<NativeInventory::Hook::Write>> native_frames;

    template <class Memory>
    void MoveNative(Memory& memory, DungeonMap::Hook& map, U32 layout) {
        const ButtonPose p{native_pose.x.load(), native_pose.y.load(), native_pose.scale.load()};
        if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.scale) || p.scale <= 0 ||
            (p.x == 0 && p.y == 0 && p.scale == 1))
            return;
        std::vector<NativeInventory::Hook::Write> probe, writes;
        std::vector<U32> nodes, seen;
        if (!map.helper.Transform(memory, layout + 8, probe, nodes, {1, 0, 0, 1, 0, 0}))
            return;
        unsigned found = 0;
        for (auto n : nodes)
            if (Named(memory, n, "disp_text_detail") || Named(memory, n, "disp_text_whole")) {
                auto xb = memory.Read(n + PaneField::TranslateX),
                     yb = memory.Read(n + PaneField::TranslateY);
                if (!xb || !yb)
                    return;
                const float x = std::bit_cast<float>(*xb), y = std::bit_cast<float>(*yb);
                if (!std::isfinite(x) || !std::isfinite(y) ||
                    !map.helper.Transform(
                        memory, n, writes, seen,
                        {p.scale, 0, 0, p.scale, x * (1 - p.scale) + p.x, y * (1 - p.scale) + p.y}))
                    return;
                ++found;
            }
        if (found != 2)
            return;
        for (auto w : writes)
            memory.Write(w.address, w.after);
        native_frames.back() = std::move(writes);
    }

    template <class Memory>
    void MoveSelect(Memory& memory, DungeonMap::Hook& map, U32 pane) {
        const float dx = native_select.x.load(), dy = native_select.y.load(),
                    s = native_select.scale.load();
        if (dx == 0 && dy == 0 && s == 1)
            return;
        const U32 geo = memory.Read(pane + PaneField::Geometry).value_or(0);
        if (!Pointer(geo, RectField::Size) || !std::isfinite(dx) || !std::isfinite(dy) ||
            !(std::isfinite(s) && s > 0))
            return;
        // This artwork's origin (5,219) is in its geometry, not its parent matrix.
        const auto number = [&](U32 at) {
            return std::bit_cast<float>(memory.Read(at).value_or(0));
        };
        const float gx = number(geo + RectField::X), gy = number(geo + RectField::Y);
        const auto anchor = [&](U32 row) {
            return number(pane + row + 12) + gx * number(pane + row) + gy * number(pane + row + 4);
        };
        std::vector<NativeInventory::Hook::Write> writes;
        std::vector<U32> seen;
        if (!map.helper.Transform(
                memory, pane, writes, seen,
                                  {s, 0, 0, s, dx + (1 - s) * anchor(PaneField::XX),
                                   dy + (1 - s) * anchor(PaneField::YX)}))
            return;
        for (auto w : writes)
            memory.Write(w.address, w.after);
        native_frames.back() = std::move(writes);
    }

    template <class Memory>
    void MoveBanner(Memory& memory, DungeonMap::Hook& map, U32 layout) {
        const ButtonPose p{banner_pose.x.load(), banner_pose.y.load(), banner_pose.scale.load()};
        if (p.x == 0 && p.y == 0 && p.scale == 1)
            return;
        const U32 all = VisiblePath(memory, layout + 8, {"all"});
        if (!all)
            return;
        const auto child = NotebookPrompt::Hook::Child<Memory>;
        const U32 base = child(memory, all, "place_name_base");
        const U32 label = child(memory, all, "place_name_g");
        if (!base || !label)
            return;
        const U32 pane = child(memory, base, "place_name_base_pane");
        if (!pane || !std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.scale) ||
            p.scale <= 0)
            return;

        // The native parchment is 160x32. Scale both sibling groups around
        // its animated center so the label stays registered during the slide.
        const auto center = [&](U32 row) {
            const auto value = [&](U32 offset) {
                return std::bit_cast<float>(memory.Read(pane + row + offset).value_or(0));
            };
            return value(12) + 80.f * value(0) + 16.f * value(4);
        };
        const NativeInventory::Hook::Affine transform{p.scale,
                                                      0,
                                                      0,
                                                      p.scale,
                                                      p.x + (1.f - p.scale) * center(PaneField::XX),
                                                      p.y + (1.f - p.scale) * center(PaneField::YX)};
        std::vector<NativeInventory::Hook::Write> writes;
        std::vector<U32> seen;
        if (!map.helper.Transform(memory, base, writes, seen, transform) ||
            !map.helper.Transform(memory, label, writes, seen, transform))
            return;
        for (const auto& w : writes)
            memory.Write(w.address, w.after);
        auto& frame = native_frames.back();
        frame.insert(frame.end(), writes.begin(), writes.end());
    }

    template <class Memory>
    U32 End(Memory& memory) {
        const U32 move_sp = move_prompt.End(memory);
        const U32 sp = source.prompt.End(memory);
        if (!native_frames.empty()) {
            for (auto it = native_frames.back().rbegin(); it != native_frames.back().rend(); ++it)
                memory.Write(it->address, it->before);
            native_frames.pop_back();
        }
        return sp ? sp : move_sp;
    }

    template <class Memory>
    U32 Root(Memory& memory, DungeonMap::Hook& map, U32 layout, U32 sp, U32 content, bool wide,
             std::int64_t now = 0) {
        native_frames.emplace_back();
        auto& prompt = source.prompt;
        prompt.pass = ~0u;
        move_prompt.pass = ~0u;
        auto mode = DungeonMap::Dungeon(memory, map.owner);
        const bool current = map.valid && mode && memory.Read(map.controller + 8) == map.owner;
        const bool dungeon =
            current && *mode && map.pass == 3 && layout == map.panel &&
            std::find(map.routed.begin(), map.routed.end(), layout) != map.routed.end();
        const bool world = current && !*mode && map.pass == 2 &&
                           memory.Read(map.owner + 0x1c) == layout &&
                           LayoutNamed(memory, layout, "UpWorldMapHud");
        // Soaring submits the same world-map HUD, but its controller intentionally
        // bypasses ordinary map routing and zoom. Follow its visible Select pane.
        U32 select_pane = 0;
        if (!mode && map.pass == 2 && Pointer(map.owner, 0x794) &&
            memory.Read(map.owner + 0x1c) == layout &&
            LayoutNamed(memory, layout, "UpWorldMapHud") &&
            ((memory.Read(map.owner + 0x78c).value_or(0) >> 16) & 255) == 1)
            select_pane = VisiblePath(memory, layout + 8,
                                      {"all", "disp_warp_select", "disp_warp_select_pane"});
        prompt.group = move_prompt.group =
            dungeon ? DungeonMap::PromptGroup() : OcarinaPrompt::Group{};
        if (!current || world)
            move_fade.Reset();
        std::string_view label = "Zoom in";
        if (world || dungeon) {
            std::optional<bool> detail;
            if (world) {
                MoveNative(memory, map, layout);
                MoveBanner(memory, map, layout);
                // Native UpWorldMapHud::SetDetail toggles this byte on X.
                auto state = memory.Read(layout + 0x170);
                if (state && (*state & 255) <= 1)
                    detail = (*state & 255) != 0;
            } else if (memory.Read(0x1b2764) == std::optional<U32>(GuestAddress::SettingsBase)) {
                // Same mode byte read by native IsMapZoomed (1B274C).
                // A switches modes1/3; read the accepted state, not the press.
                auto state = memory.Read(GuestAddress::MotionAndMapMode);
                if (state && (*state >> 24) >= 1 && (*state >> 24) <= 3)
                    detail = (*state >> 24) != 3;
            }
            if (detail) {
                label = *detail ? "Zoom out" : "Zoom in";
                prompt.icon = prompt.text = 0;
                prompt.texture = prompt.Parts(memory);
                source.Templates(memory, map.helper, layout, label);
                if (world && (!prompt.icon || !prompt.text))
                    source.Templates(memory, map.helper, map.panel, label);
                // Each row validates its own glyphs in Root. A missing zoom
                // label must not suppress the independently usable pan hint.
                if (dungeon && !prompt.text)
                    source.Templates(memory, map.helper, layout, "Move map");
                auto all =
                    prompt.scratch.Child(memory, dungeon ? map.backgrounds[1] + 8 : layout + 8,
                                         dungeon ? "backGround" : "all");
                auto fade = dungeon ? prompt.scratch.Child(memory, all, "map_base") : all;
                auto alpha = fade ? memory.Read(fade + PaneField::Alpha) : std::optional<U32>{};
                if (alpha && prompt.icon && prompt.text && prompt.texture) {
                    const float a = std::bit_cast<float>(*alpha);
                    if (std::isfinite(a) && a >= 0 && a <= 1) {
                        // Dungeon hints match the fully opaque native cursor/return
                        // pair, while still following the menu's own scene fade.
                        const float scene_alpha = a * (dungeon ? 1.f : ItemsMapPrompt::Opacity());
                        // The world-map controller resolves region ownership at 5989C4.
                        // A busy zoom track or a different cursor panel is temporary.
                        const bool unavailable =
                            world && !*detail &&
                            !(memory.Read(map.owner + 0x78c).value_or(0) & 0xff);
                        prompt.native_alpha = scene_alpha * (unavailable ? .5f : 1.f);
                        prompt.panel = layout;
                        prompt.pass = 3;
                        if (dungeon) {
                            if (scene_alpha <= 0)
                                move_fade.Reset();
                            else {
                                move_prompt.native_alpha =
                                    scene_alpha * move_fade.Update(map.owner, *detail, now);
                                move_prompt.icon = prompt.icon;
                                move_prompt.text = prompt.text;
                                move_prompt.texture = prompt.texture;
                                move_prompt.panel = layout;
                                move_prompt.pass = 3;
                            }
                        }
                    }
                }
            }
        }
        if (select_pane) {
            label = "Select";
            prompt.icon = select_pane;
            prompt.text = 0;
            prompt.texture = prompt.Parts(memory);
            const auto panel = memory.Read(map.owner + 0x18).value_or(0);
            if (LayoutNamed(memory, panel, "MenuMapDungeon"))
                source.Templates(memory, map.helper, panel, label);
            if (!prompt.text) {
                const U32 message = memory.Read(GuestAddress::MessageWindowPointer).value_or(0);
                if (LayoutNamed(memory, message, "MessageWindow"))
                    source.Templates(memory, map.helper, message, label);
            }
            const float alpha =
                std::bit_cast<float>(memory.Read(select_pane + PaneField::Alpha).value_or(0));
            if (prompt.text && prompt.texture && alpha > 0 && alpha <= 1) {
                prompt.panel = layout;
                prompt.pass = 3;
                prompt.native_alpha = alpha * ItemsMapPrompt::Opacity();
            }
        }
        if (dungeon && prompt.pass != 3)
            move_fade.Reset();
        const auto shared = DungeonMap::PromptOptions();
        const ButtonPose selected =
            dungeon ? ButtonPose{shared.x, shared.y - shared.spacing * shared.scale, shared.scale}
            : select_pane
                ? ButtonPose{select_pose.x.load(), select_pose.y.load(), select_pose.scale.load()}
                : ButtonPose{pose.x.load(), pose.y.load(), pose.scale.load()};
        OcarinaPrompt::SinglePrompt single{selected, content};
        if (dungeon)
            single.icon_scale = shared.icon_scale;
        single.label = label;
        single.button_u = dungeon ? 112 : 144;
        if (select_pane) {
            single.button_u = 208;
            single.button_v = 16;
        }
        auto root = prompt.Root(memory, layout, sp, wide, &single);
        // Leave the stock hint available if its replacement cannot be built.
        if (select_pane && ((root != content && root != layout + 8) ||
                            (prompt.pass == 3 && prompt.native_alpha == 0)))
            MoveSelect(memory, map, select_pane);
        if (root == layout + 8)
            root = content;
        OcarinaPrompt::SinglePrompt move{
            {shared.x, shared.y - 3 * shared.spacing * shared.scale, shared.scale}, root};
        move.icon_scale = shared.icon_scale;
        // Neutral Circle Pad in the live localized parts atlas (not the D-pad).
        move.label = "Move map";
        move.button_u = 208;
        move.button_v = 16;
        const auto result =
            move_prompt.Root(memory, layout, root != content ? root : sp, wide, &move);
        return result == layout + 8 ? root : result;
    }
};
}
