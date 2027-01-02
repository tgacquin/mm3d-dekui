// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/native_inventory.h"
#include "mm3d/item_slide_interpolation.h"
#include "mm3d/ui_layout.h"

namespace MM3D::NativeItemPresent {

using namespace NativeInventory;

enum Part : unsigned { Background, Panel, Right, Prompt, Return, Confirm, Description, Count };

struct Options {
    ButtonPose help_pose{280, 180, .8f};
    float help_spacing = 6;
    bool enabled = true, horizontal = false;
    std::array<GearMenu::Pose, Count> poses{};
};

inline AtomicButtonPose help_pose{280, 180, .8f};
inline std::atomic<float> help_spacing{6};
inline std::atomic<bool> enabled{true}, horizontal{false};
inline std::array<GearMenu::AtomicPose, Count> poses;
inline AtomicButtonPose mask_help_pose{280, 180, .8f};
inline std::atomic<float> mask_help_spacing{6};
inline std::atomic<bool> mask_enabled{true};
inline std::array<GearMenu::AtomicPose, Count> mask_poses;

template <class Memory>
bool PresentLayout(Memory& memory, U32 layout) {
    return LayoutNamed(memory, layout, "MenuItemPresen") ||
           LayoutNamed(memory, layout, "MenuMaskPresen");
}

inline void Apply(const Options& o) {
    help_pose.x = o.help_pose.x;
    help_pose.y = o.help_pose.y;
    help_pose.scale = o.help_pose.scale;
    help_spacing = o.help_spacing;
    enabled = o.enabled;
    horizontal = o.horizontal;
    for (unsigned i = 0; i < Count; ++i) {
        poses[i].x = o.poses[i].x;
        poses[i].y = o.poses[i].y;
        poses[i].scale = o.poses[i].scale;
    }
}

inline void ApplyMask(const Options& o) {
    mask_enabled = o.enabled;
    mask_help_pose.x = o.help_pose.x;
    mask_help_pose.y = o.help_pose.y;
    mask_help_pose.scale = o.help_pose.scale;
    mask_help_spacing = o.help_spacing;
    for (unsigned i = 0; i < Count; ++i) {
        mask_poses[i].x = o.poses[i].x;
        mask_poses[i].y = o.poses[i].y;
        mask_poses[i].scale = o.poses[i].scale;
    }
}

// Exact Restoration v110 Give Item instruction-dismissal call, not global dialogue input.
constexpr U32 IntroPC = 0x5bc790, IntroWord = 0xebefc4fe, IntroSVC = 0xffffb7;

inline U32 IntroInstruction(U32 pc, U32 word) {
    return pc == IntroPC && word == IntroWord ? 0xef000000 | IntroSVC : word;
}

template <class Memory>
bool IntroCodeMatches(Memory& memory) {
    for (auto [pc, word] : std::array<std::pair<U32, U32>, 5>{{{IntroPC, IntroWord},
                                                               {0x5bc78c, 0xe1a00004},
                                                               {0x5bc794, 0xe3500000},
                                                               {0x5bc7a8, 0xe3a01001},
                                                               {0x5bc7b0, 0xe5c5721c}}})
        if (memory.Read(pc) != std::optional<U32>(word))
            return false;
    return true;
}

template <class Memory>
bool SkipIntro(Memory& memory, U32 owner) {
    if (!enabled.load() || !Pointer(owner, 0x220))
        return false;
    auto layout = memory.Read(owner + 0x28), state = memory.Read(owner + 0x21c);
    return layout && state && (*state & 255) == 0 && LayoutNamed(memory, *layout, "MenuItemPresen");
}

// Shiro opens message 0xff himself before requesting the item picker. Skip
// only that duplicate call, in both the fortress and the restored road scene.
constexpr U32 ShiroIntroPC = 0x569d30, ShiroIntroWord = 0xebf1943b;

template <class Memory>
U32 ShiroIntroInstruction(Memory& memory, U32 pc, U32 word) {
    if (pc != ShiroIntroPC || word != ShiroIntroWord ||
        memory.Read(0x569d28) != 0xe3a010ffu || memory.Read(0x569d2c) != 0xe1a00006u ||
        memory.Read(0x569d90) != 0x1d808a03u || // queue the item picker
        memory.Read(0x569f48) != 0x37d55cu ||   // Shiro's item response
        memory.Read(0x5bc710) != 0xe3a010ffu || memory.Read(0x5bc718) != 0xebf049c1u)
        return word;
    return 0xe320f000; // NOP. The picker still opens its own prompt.
}

// The Moon mask picker already has a direct-entry path: it closes the
// preceding conversation and starts browsing once the panel has slid in.
// Let both entry modes take it before the alternative opens message 0xff.
constexpr U32 MaskIntroBranch = 0x5bd730, MaskIntroWord = 0x0a000041;

template <class Memory>
U32 MaskIntroInstruction(Memory& memory, U32 pc, U32 word) {
    if (pc != MaskIntroBranch || word != MaskIntroWord || memory.Read(0x63a64c) != 0x5bd3c0u ||
        memory.Read(0x5bd728) != 0xe5d40263u || memory.Read(0x5bd72c) != 0xe3500000u ||
        memory.Read(0x5bd740) != 0xebf050b4u || memory.Read(0x5bd744) != 0xe5c49260u ||
        memory.Read(0x5bd83c) != 0xe3a010ffu || memory.Read(0x5bd844) != 0xebf04576u)
        return word;
    return 0xe320f000; // NOP: fall through to the game's direct-entry branch.
}

struct Hook {
    NativeInventory::Hook helper;
    using Write = NativeInventory::Hook::Write;
    U32 panel = 0, owner = 0, background = 0, cursor = 0, touch = 0, pass = ~0u;
    unsigned background_draw = 0;
    bool transitioning = false;
    float transition_x = 0, transition_time = 0, transition_travel = 0;
    bool transition_opening = false;
    bool upper_background = false;
    bool mask_menu = false;

    bool Enabled() const {
        return mask_menu ? mask_enabled.load() : enabled.load();
    }

    unsigned icon_count = 0;
    std::array<U32, 24> icons{};
    unsigned cursor_part = Panel, cursor_slot = 0;
    bool frame_horizontal = false;
    std::array<GearMenu::Pose, Count> frame{};
    std::vector<U32> routed;
    std::vector<std::vector<Write>> frames;
    std::vector<std::vector<Write>> prompt_pose_frames;

    template <class Memory>
    bool ShowMaskTitle(Memory& memory, U32 prompt, std::vector<Write>& writes) {
        const auto children = memory.Read(prompt + 0x14), n = memory.Read(prompt + 0x18);
        if (!children || n != std::optional<U32>(2) || !Pointer(*children, 8))
            return false;
        bool found = false;
        for (unsigned i = 0; i < 2; ++i) {
            const auto child = memory.Read(*children + 4 * i);
            if (!child)
                return false;
            if (!Named(memory, *child, "e_mask_presen_g"))
                continue;
            if (found)
                return false;
            found = true;
            const auto visible = memory.Read(*child + PaneField::Flags);
            if (!visible)
                return false;
            writes.push_back({*child + PaneField::Flags, *visible, *visible | 1u});
        }
        return found;
    }

    // LayoutBase has evaluated animation tracks, but has not yet calculated
    // inherited matrices/colors. Hold the Select Item/Mask group at full size
    // and opacity here so its children (including text shadows) inherit it.
    template <class Memory>
    void BeginPromptPose(Memory& memory, U32 layout) {
        prompt_pose_frames.emplace_back();
        if (!PresentLayout(memory, layout))
            return;
        const bool masks = LayoutNamed(memory, layout, "MenuMaskPresen");
        if (!(masks ? mask_enabled.load() : enabled.load()))
            return;
        auto list = memory.Read(layout + PaneField::RootOffset + PaneField::Children),
             count = memory.Read(layout + PaneField::RootOffset + PaneField::ChildCount);
        if (!list || count != std::optional<U32>(1) || !Pointer(*list, 4))
            return;
        auto all = memory.Read(*list);
        if (!all || !Named(memory, *all, "all"))
            return;
        list = memory.Read(*all + PaneField::Children);
        count = memory.Read(*all + PaneField::ChildCount);
        if (!list || count != std::optional<U32>(4) || !Pointer(*list, 16))
            return;
        U32 prompt = 0;
        for (unsigned i = 0; i < 4; ++i) {
            auto child = memory.Read(*list + 4 * i);
            if (!child)
                return;
            if (Named(memory, *child, masks ? "disp_mask_name" : "disp_item_name")) {
                if (prompt)
                    return;
                prompt = *child;
            }
        }
        if (!prompt || !Pointer(prompt, PaneField::Size))
            return;
        std::vector<Write> writes;
        for (U32 offset : {0x98u, 0x9cu, 0xd0u}) {
            auto bits = memory.Read(prompt + offset);
            if (!bits)
                return;
            const float value = std::bit_cast<float>(*bits);
            if (!std::isfinite(value) || value < 0 || value > 1.001f)
                return;
            writes.push_back({prompt + offset, *bits, std::bit_cast<U32>(1.f)});
        }
        const auto flags = memory.Read(prompt + PaneField::Flags),
                   defaults = memory.Read(prompt + 0xd8);
        if (!flags || !defaults)
            return;
        // Scale X/Y and alpha dirty/default bits, as consumed by Widget::calc.
        constexpr U32 mask = 0x04001800;
        writes.push_back({prompt + PaneField::Flags, *flags, *flags | mask});
        writes.push_back({prompt + 0xd8, *defaults, *defaults | mask});
        // The native mask title waits until frame six. Enable it for both
        // calculation and drawing so it travels with the shared slide.
        if (masks && !ShowMaskTitle(memory, prompt, writes))
            return;
        for (const auto& w : writes)
            memory.Write(w.address, w.after);
        prompt_pose_frames.back() = std::move(writes);
    }

    template <class Memory>
    void EndPromptPose(Memory& memory) {
        if (prompt_pose_frames.empty())
            return;
        for (auto i = prompt_pose_frames.back().rbegin(); i != prompt_pose_frames.back().rend();
             ++i)
            memory.Write(i->address, i->before);
        prompt_pose_frames.pop_back();
    }

    template <class Memory>
    void ReadTransition(Memory& memory) {
        transitioning = false;
        transition_x = 0;
        auto player = memory.Read(owner + (mask_menu ? 0x30 : 0x34));
        if (!player || !Pointer(*player, 0x18))
            return;
        auto anim = memory.Read(*player + 0xc), time = memory.Read(*player + 0x10);
        if (!anim || !time || !Pointer(*anim, 0x18))
            return;
        auto name = memory.Read(*anim + 8);
        if (!name)
            return;
        const bool opening = DialogueScale::Name(
            memory, *name, mask_menu ? "in_mask_presen_anim" : "in_item_presen_anim");
        if (!opening &&
            !DialogueScale::Name(memory, *name,
                                 mask_menu ? "out_mask_presen_anim" : "out_item_presen_anim"))
            return;
        const float f = std::bit_cast<float>(*time);
        if (!std::isfinite(f) || f < 0 || f > 6)
            return;
        float right = 0;
        for (unsigned i = 0; i < Count; ++i) {
            if (i == Description)
                continue;
            if (mask_menu && (i == Background || i == Right))
                continue;
            const auto& p = frame[i];
            // Screen-space rest bounds. Off-screen buttons must not accelerate
            // the visible panel merely because the user parked them far away.
            float x0 = 0, x1 = 320, y0 = 0, y1 = 240;
            if (i == Background) {
                y0 = -240;
                x1 += 16 * NativeInventory::shadow_width.load();
            } else if (i == Panel) {
                x1 = mask_menu ? 320 : 256;
                y1 = 200;
            } else if (i == Right) {
                if (frame_horizontal) {
                    x1 = 200;
                    y1 = 56;
                } else {
                    x0 = 262;
                    x1 = 318;
                    y1 = 200;
                }
            } else if (i == Prompt) {
                y0 = 200;
            } else if (i == Return || i == Confirm) {
                y0 = 200;
            }
            const float l = p.x + x0 * p.scale, r = p.x + x1 * p.scale;
            const float top = p.y + y0 * p.scale, bottom = p.y + y1 * p.scale;
            if (top >= 240 || bottom <= 0 || l >= 427 || r <= 0)
                continue;
            right = std::max(right, r);
        }

        // Keep the original six-frame linear motion in both directions.
        transition_time = f;
        transition_travel = 32 + right;
        transition_opening = opening;
        transition_x = ItemSlideInterpolation::Offset(opening, f, transition_travel);
        transitioning = true;
    }

    template <class Memory>
    bool Move(Memory& memory, U32 node, unsigned part, std::vector<Write>& writes,
              std::vector<U32>& seen, int slot = -1) {
        const auto& p = frame[part];
        NativeInventory::Hook::Affine pose{
            p.scale, 0,   0,
            p.scale, p.x, p.y - (part == Background && upper_background ? 240 * p.scale : 0)};
        if (part == Right && frame_horizontal) {
            if (slot < 0)
                pose = {0, p.scale, -p.scale, 0, p.x, p.y + 318.f * p.scale};
            else {
                const float cy = 29.f + 47.f * slot;
                pose = {p.scale,
                        0,
                        0,
                        p.scale,
                        p.x + p.scale * (cy - 290.f),
                        p.y + p.scale * (28.f - cy)};
            }
        }
        if (transitioning && part != Description) {
            pose.tx += transition_x;
            if (part != Background) {
                auto wx = memory.Read(node + PaneField::TranslateX),
                     wy = memory.Read(node + PaneField::TranslateY), lx = memory.Read(node + 0x3c),
                     ly = memory.Read(node + 0x40);
                if (!wx || !wy || !lx || !ly)
                    return false;
                const float dx = std::bit_cast<float>(*wx) - std::bit_cast<float>(*lx);
                const float dy = std::bit_cast<float>(*wy) - std::bit_cast<float>(*ly);
                if (!std::isfinite(dx) || !std::isfinite(dy) || std::abs(dx) > 512 ||
                    std::abs(dy) > 512)
                    return false;
                pose.tx -= pose.xx * dx + pose.xy * dy;
                pose.ty -= pose.yx * dx + pose.yy * dy;
            }
        }
        return helper.Transform(memory, node, writes, seen, pose);
    }

    template <class Memory>
    bool Prepare(Memory& memory, U32 layout, std::vector<Write>& writes) {
        std::vector<U32> seen;
        if (layout != panel)
            return Move(memory, layout + 8,
                        layout == background                    ? Background
                        : (layout == cursor || layout == touch) ? cursor_part
                                                                : Panel,
                        writes, seen, int(cursor_slot));
        auto list = memory.Read(layout + PaneField::RootOffset + PaneField::Children),
             count = memory.Read(layout + PaneField::RootOffset + PaneField::ChildCount);
        if (!list || count != std::optional<U32>(1) || !Pointer(*list))
            return false;
        auto all = memory.Read(*list);
        if (!all || !Named(memory, *all, "all"))
            return false;
        list = memory.Read(*all + PaneField::Children);
        count = memory.Read(*all + PaneField::ChildCount);
        if (!list || count != std::optional<U32>(4) || !Pointer(*list, 16))
            return false;
        unsigned found = 0;
        const std::array<const char*, 4> names{mask_menu ? "presen_mask" : "presen_item_collect",
                                               mask_menu ? "disp_mask_name" : "disp_item_name",
                                               "btn_return_l", "btn_decide_g"};
        for (unsigned i = 0; i < 4; ++i) {
            auto child = memory.Read(*list + 4 * i);
            if (!child)
                return false;
            int role = -1;
            for (unsigned j = 0; j < 4; ++j)
                if (Named(memory, *child, names[j]))
                    role = j;
            if (role < 0 || (found & (1u << role)))
                return false;
            found |= 1u << role;
            if (role) {
                if (role == 1 && mask_menu && !ShowMaskTitle(memory, *child, writes))
                    return false;
                if (!Move(memory, *child,
                          role == 1   ? Prompt
                          : role == 2 ? Return
                                      : Confirm,
                          writes, seen))
                    return false;
                continue;
            }
            auto sub = memory.Read(*child + PaneField::Children),
                 n = memory.Read(*child + PaneField::ChildCount);
            const unsigned part_count = mask_menu ? 2 : 3;
            if (!sub || n != std::optional<U32>(part_count) || !Pointer(*sub, 4 * part_count))
                return false;
            unsigned parts = 0;
            for (unsigned k = 0; k < part_count; ++k) {
                auto node = memory.Read(*sub + 4 * k);
                if (!node)
                    return false;
                const int part =
                    Named(memory, *node, mask_menu ? "mask_set_pos_g" : "item_set_pos_g") ? 0
                    : Named(memory, *node, mask_menu ? "mask_panel_g" : "item_panel_g")   ? 1
                    : !mask_menu && Named(memory, *node, "right_base_g")                  ? 2
                                                                                          : -1;
                if (part < 0 || (parts & (1u << part)))
                    return false;
                parts |= 1u << part;
                if (part == 2 && frame_horizontal) {
                    auto list = memory.Read(*node + PaneField::Children),
                         count = memory.Read(*node + PaneField::ChildCount);
                    if (!list || count != std::optional<U32>(5) || !Pointer(*list, 20))
                        return false;
                    constexpr std::array<const char*, 5> strip{"icon_event00_l", "icon_event01_l",
                                                               "icon_event02_l", "icon_event03_l",
                                                               "right_base_pane"};
                    unsigned found = 0;
                    for (unsigned j = 0; j < 5; ++j) {
                        auto child = memory.Read(*list + j * 4);
                        if (!child)
                            return false;
                        int slot = -1;
                        for (unsigned k = 0; k < 5; ++k)
                            if (Named(memory, *child, strip[k]))
                                slot = k;
                        if (slot < 0 || (found & (1u << slot)))
                            return false;
                        found |= 1u << slot;
                        if (!Move(memory, *child, Right, writes, seen, slot < 4 ? slot : -1))
                            return false;
                    }
                } else if (!Move(memory, *node, part == 2 ? Right : Panel, writes, seen))
                    return false;
            }
        }
        return found == 15;
    }

    template <class Memory>
    void Discover(Memory& memory, U32 manager) {
        panel = owner = background = cursor = touch = 0;
        background_draw = 0;
        transitioning = false;
        transition_x = 0;
        helper.brown_shadow_steps = 0;
        icons.fill(0);
        routed.clear();
        mask_menu = false;
        icon_count = 0;
        if (!Pointer(manager, 32))
            return;
        auto q = memory.Read(manager + 28);
        NativeInventory::Hook::Buckets entries;
        if (!q || !helper.ReadQueue(memory, *q, entries))
            return;
        for (auto& bucket : entries)
            for (auto entry : bucket)
                if (PresentLayout(memory, entry)) {
                    if (panel) {
                        panel = 0;
                        return;
                    }
                    panel = entry;
                }
        if (!panel)
            return;
        mask_menu = LayoutNamed(memory, panel, "MenuMaskPresen");
        icon_count = mask_menu ? 24 : 20;
        if (!Enabled()) {
            panel = 0;
            return;
        }
        for (auto& bucket : entries)
            for (auto entry : bucket)
                if (LayoutNamed(memory, entry, "ItemIconButton")) {
                    auto binding = memory.Read(entry + 0x184);
                    if (binding && *binding >= 0x100024 &&
                        memory.Read(*binding + 4) == std::optional<U32>(panel)) {
                        owner = *binding - 0x24;
                        break;
                    }
                }
        if (!owner) {
            panel = 0;
            return;
        }
        for (unsigned i = 0; i < icon_count; ++i) {
            auto icon = memory.Read(owner + (mask_menu ? 0x50 : 0x5c) + 4 * i);
            if (!icon || !LayoutNamed(memory, *icon, "ItemIconButton")) {
                panel = 0;
                return;
            }
            icons[i] = *icon;
        }
        auto c = memory.Read(owner + 8);
        if (c && LayoutNamed(memory, *c, "CursorItemCollect"))
            cursor = *c;
        auto t = memory.Read(owner + 0xc);
        if (t && LayoutNamed(memory, *t, "CursorItemCollect"))
            touch = *t;
        auto state = memory.Read(owner + 0x18);
        if (!state) {
            panel = 0;
            return;
        }
        cursor_part = mask_menu || (*state & 255) < 5 ? Panel : Right;
        cursor_slot = (*state >> 8) & 255;
        frame_horizontal = !mask_menu && horizontal.load();
        if (cursor_part == Right && cursor_slot >= 4) {
            panel = 0;
            return;
        }
        for (unsigned i = 0; i < Count; ++i) {
            const auto& source = (mask_menu ? mask_poses : poses)[i];
            auto& p = frame[i];
            p = {source.x.load(), source.y.load(), source.scale.load()};
            if (i == Background) {
                p.y = background_pose.y.load();
                p.scale = background_pose.scale.load();
            }
            if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.scale) ||
                p.scale <= 0) {
                panel = 0;
                return;
            }
        }
        ReadTransition(memory);
        std::vector<Write> preview;
        if (!Prepare(memory, panel, preview)) {
            panel = 0;
            return;
        }
        for (unsigned i = 0; i < icon_count; ++i) {
            preview.clear();
            if (!Prepare(memory, icons[i], preview)) {
                panel = 0;
                return;
            }
        }
    }

    template <class Memory>
    void Pass(Memory& memory, U32 manager, U32 screen) {
        pass = screen;
        if (screen == 4)
            Discover(memory, manager);
        if (!panel || (screen != 4 && screen != 5))
            return;
        auto src = memory.Read(manager + 8 + 4 * screen),
             dst = memory.Read(manager + 8 + 4 * (screen == 4 ? 1 : 3));
        NativeInventory::Hook::Buckets from, to;
        if (!src || !dst || *src == *dst || !helper.ReadQueue(memory, *src, from) ||
            !helper.ReadQueue(memory, *dst, to))
            return;
        std::vector<U32> selected;
        for (unsigned p = 0; p < 16; ++p) {
            std::vector<U32> keep;
            for (auto entry : from[p]) {
                const bool move =
                    screen == 4 ? (memory.Read(owner + 4) == std::optional<U32>(entry) &&
                                   LayoutNamed(memory, entry, "CommonBottomBg"))
                                : entry == panel || entry == cursor || entry == touch ||
                                      std::find(icons.begin(), icons.end(), entry) != icons.end();
                if (!move) {
                    keep.push_back(entry);
                    continue;
                }
                // Only the mask panel/title/controls belong on top. Remove its
                // bottom-screen backdrop from this draw queue without copying it.
                if (mask_menu && screen == 4)
                    continue;
                for (auto& bucket : to)
                    if (std::find(bucket.begin(), bucket.end(), entry) != bucket.end())
                        return;
                if (screen == 4) {
                    if (background)
                        return;
                    background = entry;
                }
                std::vector<Write> preview;
                if (!Prepare(memory, entry, preview))
                    return;
                if (screen == 4) {
                    if (to[p].size() + 2 > 32)
                        return;
                    const auto& b = frame[Background];
                    helper.frame_background = {b.x + transition_x, b.y, b.scale};
                    helper.ConfigureBrownShadow(memory, entry, 32 - to[p].size() - 2,
                                                shadow_width.load(), shadow_opacity.load());
                    for (unsigned i = 0; i < 1 + helper.brown_shadow_steps; ++i)
                        to[p].push_back(entry);
                }
                to[p].push_back(entry);
                selected.push_back(entry);
            }
            from[p] = std::move(keep);
            if (to[p].size() > 32)
                return;
        }
        for (auto [q, buckets] : {std::pair{*src, &from}, std::pair{*dst, &to}})
            for (unsigned p = 0; p < 16; ++p)
                for (unsigned i = 0; i < (*buckets)[p].size(); ++i)
                    if (!memory.Read(DrawQueue::Entry(q, p, i)))
                        return;
        for (auto [q, buckets] : {std::pair{*src, &from}, std::pair{*dst, &to}}) {
            U32 total = 0;
            for (unsigned p = 0; p < 16; ++p) {
                auto& b = (*buckets)[p];
                for (unsigned i = 0; i < b.size(); ++i)
                    memory.Write(DrawQueue::Entry(q, p, i), b[i]);
                memory.Write(DrawQueue::Count(q, p), b.size());
                total += b.size();
            }
            memory.Write(q + DrawQueue::Total, total);
        }
        routed.insert(routed.end(), selected.begin(), selected.end());
    }

    template <class Memory>
    bool IsDescription(Memory& memory, U32 layout) const {
        if (!Enabled() || !panel || !owner ||
            std::find(routed.begin(), routed.end(), panel) == routed.end() ||
            memory.Read(owner + 0x28) != std::optional<U32>(panel) ||
            !PresentLayout(memory, panel) || !LayoutNamed(memory, layout, "MessageWindow"))
            return false;
        auto id = memory.Read(layout + MessageField::Id);
        // Item descriptions only; the NPC's instruction and conversation stay put.
        return id && *id >= 0x1700 && *id < 0x1800;
    }

    template <class Memory>
    void Begin(Memory& memory, U32 layout) {
        frames.emplace_back();
        if (std::find(routed.begin(), routed.end(), layout) == routed.end() ||
            pass != (layout == background ? 1u : 3u))
            return;
        std::vector<Write> writes;
        if (layout == background && background_draw < helper.brown_shadow_steps) {
            if (!helper.PrepareBrownShadow(memory, layout, background_draw++, writes))
                return;
        } else {
            upper_background = layout == background && (background_draw++ % 2 == 1);
            const bool ok = Prepare(memory, layout, writes);
            upper_background = false;
            if (!ok)
                return;
        }
        for (auto w : writes)
            memory.Write(w.address, w.after);
        frames.back() = std::move(writes);
    }

    template <class Memory>
    void End(Memory& memory) {
        if (frames.empty())
            return;
        for (auto i = frames.back().rbegin(); i != frames.back().rend(); ++i)
            memory.Write(i->address, i->before);
        frames.pop_back();
    }
};
}
