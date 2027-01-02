// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/guest_addresses.h"
#include "mm3d/guest_layout.h"
#include "mm3d/native_inventory.h"
#include "mm3d/ui_layout.h"

namespace MM3D::MenuPageSwitch {

using NativeInventory::U32;
using NativeInventory::Pointer;
using NativeInventory::LayoutNamed;
// Restoration + HD HUD v110 USA. Keep the screen manager's Prepare/Open/Close
// calls and resource-ready checks; only this requested handoff skips animation.
constexpr U32 FirstSVC = 0xffff90;
constexpr std::array<U32, 8> PCs{0x104dd0, 0x10fda4, 0x161aec, 0x5c27b8,
                                 0x5c2468, 0x5a5ff4, 0x5a5ef0, 0x59730c};
constexpr std::array<U32, 8> Words{0xe1a04000, 0xe12fff32, 0xe1a04000, 0xeaefe2d8,
                                   0x1bef58fd, 0xebefca1a, 0xeddf0a32, 0xebf1a4f4};
constexpr U32 ItemsVtable = 0x639ec4, MasksVtable = 0x639f74, GearVtable = 0x63a270,
              MapVtable = 0x639de4;
inline std::atomic<bool> right_stick_tabs{false};
constexpr std::array<std::pair<U32, U32>, 23> Guards{
    {{0x104dd8, 0xeb002bad},         {0x104e0c, 0xe5912030},        {0x104e24, 0xe591201c},
     {0x104e48, 0xe5912020},         {0x10fda0, 0xe1a01004},        {0x10fda8, 0xe5c40011},
     {0x161ae8, 0xe92d4030},         {0x161af8, 0xeeb09a40},        {ItemsVtable + 0x1c, 0x59e5c4},
     {ItemsVtable + 0x20, 0x59e864}, {GearVtable + 0x1c, 0x5a6158}, {GearVtable + 0x20, 0x5a6b40},
     {0x5c27b4, 0xe2800010},         {0x5a5ff8, 0xe5940100},        {0x5a5ffc, 0xe5c06186},
     {0x5c2464, 0x12800010},         {0x5a5fc0, 0x3f000000},        {MasksVtable + 0x1c, 0x59f7c4},
     {MasksVtable + 0x20, 0x59fa80}, {MapVtable + 0x1c, 0x5975ac},  {MapVtable + 0x20, 0x59937c},
     {0x597304, 0xe59f013c},         {0x597310, 0xe5970004}}};

inline U32 Instruction(U32 pc, U32 word) {
    for (unsigned i = 0; i < PCs.size(); ++i)
        if (pc == PCs[i] && word == Words[i])
            return (word & 0xf0000000) | 0x0f000000 | (FirstSVC + i);
    return word;
}

template <class Memory>
bool CodeMatches(Memory& memory) {
    for (unsigned i = 0; i < PCs.size(); ++i)
        if (memory.Read(PCs[i]) != Words[i])
            return false;
    for (auto [at, word] : Guards)
        if (memory.Read(at) != word)
            return false;
    return true;
}

template <class Memory>
std::optional<U32> Byte(Memory& memory, U32 at) {
    auto w = memory.Read(at & ~3u);
    if (!w)
        return {};
    return (*w >> ((at & 3) * 8)) & 255;
}

// Items/Masks capture conversion keeps one quarter of scene brightness.
// Gear instead draws a black overlay; use 75% alpha for the same dimming.
inline U32 GearBackdropAlpha() {
    return std::bit_cast<U32>(GearMenu::enabled.load() ? .75f : .5f);
}

struct Hook {
    U32 context = 0, source = 0, target = 0, target_vtable = 0;
    unsigned opening_ticks = 0, waiting_ticks = 0;
    bool preserve_capture = false;
    bool stick_armed = false;

    template <class Memory>
    U32 TabFlick(Memory& memory, U32 game, bool was_armed) {
        // Native pad poll copies the calibrated C-stick axes to game + 0x70/74.
        const auto raw_x = memory.Read(game + 0x70), raw_y = memory.Read(game + 0x74);
        if (!raw_x || !raw_y)
            return 0;
        const float x = std::bit_cast<float>(*raw_x), y = std::bit_cast<float>(*raw_y);
        if (!std::isfinite(x) || !std::isfinite(y))
            return 0;
        const float ax = std::abs(x), ay = std::abs(y);
        stick_armed = was_armed || std::max(ax, ay) <= .075f;
        if (!stick_armed || ax < .15f || ax <= ay)
            return 0;
        stick_armed = false;
        return x > 0 ? 0x100 : 0x200;
    }

    template <class Memory>
    bool PairPending(Memory& memory, U32 ctx) const {
        return context && ctx == context && memory.Read(ctx + 8) == source &&
               memory.Read(ctx + 12) == target;
    }

    template <class Memory, class Registers>
    void MapCloseSound(Memory& memory, Registers& regs) const {
        // Map's Close unconditionally plays the exit sound. A bumper handoff
        // is still inside the menu; keep the native sound for real exits.
        const bool page_switch = PairPending(memory, context) && target_vtable == ItemsVtable &&
                                 memory.Read(source) == MapVtable &&
                                 memory.Read(target) == ItemsVtable;
        regs[14] = PCs[7] + 4;
        regs[15] = page_switch ? regs[14] : 0x2006e4;
    }

    template <class Memory>
    bool KeepCapture(Memory& memory, U32 capture) const {
        if (!preserve_capture || !PairPending(memory, context))
            return false;
        auto ui = memory.Read(context + 4);
        if (!ui || !Pointer(*ui, 0x170))
            return false;
        auto game = memory.Read(*ui + UiField::Game);
        return game && Pointer(*game, 0x11030) && Byte(memory, *game + PlayField::StateHighByte) == 4 &&
               capture == *game + 0x11010;
    }

    // Replay the original branches when no page handoff owns this capture.
    // Gear also clears a byte on its graphics owner after Close. Preserve that
    // byte only if the owner is the shared capture state; otherwise replay it.
    template <class Memory, class Registers>
    void CaptureCall(Memory& memory, Registers& regs, unsigned site) const {
        const bool keep = KeepCapture(memory, regs[0]);
        if (site == 3) {
            regs[15] = keep ? regs[14] : 0x1bb320;
            return;
        } // tail B: preserve LR
        regs[14] = PCs[site] + 4;
        regs[15] = keep ? regs[14] : 0x198864;
        if (keep && site == 5) {
            auto owner = memory.Read((regs[0] - 0x11010) + 0x100),
                 state = memory.Read(GuestAddress::GraphicsManagerPointer);
            if (owner && state && Pointer(*owner, 0x188) && *owner == *state)
                regs[15] = 0x5a6000;
        }
    }

    template <class Memory>
    void Tick(Memory& memory, U32 ctx, bool retained_gear_scene = false) {
        const bool was_armed = std::exchange(stick_armed, false);
        if (context) {
            if (ctx != context || ++waiting_ticks > 120) {
                *this = {};
                return;
            }
            if (PairPending(memory, ctx))
                return;
            if (memory.Read(ctx + 8) == target && memory.Read(ctx + 12) == 0 && opening_ticks) {
                --opening_ticks;
                return;
            }
            *this = {};
        }
        const bool extended = NativeInventory::enabled.load() && GearMenu::enabled.load();
        const bool flicks = right_stick_tabs.load();
        if ((!extended && !flicks) || !Pointer(ctx, 20) || memory.Read(ctx + 12) != 0 ||
            Byte(memory, ctx + 16) != 1 || Byte(memory, ctx + 17) != 1)
            return;
        auto current = memory.Read(ctx + 8), ui = memory.Read(ctx + 4);
        if (!current || !ui || !Pointer(*ui, 0x170))
            return;
        auto game = memory.Read(*ui + UiField::Game);
        if (!game || !Pointer(*game, 0x140) || Byte(memory, *game + PlayField::StateHighByte) != 4)
            return;
        auto pressed = memory.Read(*game + PlayField::PressedButtons),
             items = memory.Read(GuestAddress::ItemsPagePointer),
             gear = memory.Read(GuestAddress::GearPagePointer),
             masks = memory.Read(GuestAddress::MasksPagePointer),
             map = memory.Read(GuestAddress::MapPagePointer);
        if (!pressed || !items || !gear || !masks || !map || !Pointer(*items, 0xc4) ||
            !Pointer(*masks, 0xc4) || !Pointer(*gear, 0x198) || !Pointer(*map, 0x794) ||
            memory.Read(*items) != ItemsVtable || memory.Read(*masks) != MasksVtable ||
            memory.Read(*gear) != GearVtable || memory.Read(*map) != MapVtable)
            return;
        if (flicks) {
            const bool inventory = *current == *items || *current == *masks;
            const auto state = inventory ? Byte(memory, *current + 0x9f) : std::nullopt;
            const bool browsing =
                (inventory && (state == 2 || state == 3)) ||
                (extended && *current == *gear && Byte(memory, *gear + 0x194) == 2) ||
                (extended && *current == *map && Byte(memory, *map + 0x78e) == 0);
            if (browsing) {
                const U32 edge = TabFlick(memory, *game, was_armed);
                const bool can_left = *current == *items || (extended && *current != *gear);
                const bool can_right = *current == *masks || (extended && *current != *map);
                if (!(*pressed & 0xf0f) &&
                    ((edge == 0x200 && can_left) || (edge == 0x100 && can_right))) {
                    *pressed |= edge;
                    memory.Write(*game + PlayField::PressedButtons, *pressed);
                }
            }
        }
        if (!extended)
            return;
        // Gear <- Masks <-> Items -> Map. The middle pair remains native.
        if (*pressed & 0xc0f)
            return;
        const U32 shoulder = *pressed & 0x300;
        if ((*current == *items && shoulder == 0x100) ||
            (*current == *masks && shoulder == 0x200)) {
            // Native inventory accepts shoulders in both browsing (2) and
            // selected-item (3) states. Otherwise selection falls through to
            // its original two-page toggle instead of our outer-page route.
            const auto state = Byte(memory, *current + 0x9f);
            if (state != 2 && state != 3)
                return;
            auto layout = memory.Read(*current + 0xc0);
            const bool from_items = *current == *items;
            if (!layout || !LayoutNamed(memory, *layout, from_items ? "MenuItem" : "MenuMask"))
                return;
            if (from_items) {
                auto mode = memory.Read(*map + 0x78c);
                if (!mode)
                    return;
                // Same reset as Restoration's map shortcut: never reopen Soaring.
                memory.Write(*map + 0x78c, *mode & ~0x00ff0000u);
                target = *map;
                target_vtable = MapVtable;
            } else {
                target = *gear;
                target_vtable = GearVtable;
            }
        } else if (*current == *gear && shoulder == 0x100) {
            const auto state = Byte(memory, *gear + 0x194);
            // A retained scene makes the photo's load/open wait irrelevant to
            // tab navigation. The native destructor cancels an unfinished photo.
            if (state != 2 && !(retained_gear_scene && (state == 0 || state == 1)))
                return;
            auto layout = memory.Read(*gear + 0x14);
            if (!layout || !LayoutNamed(memory, *layout, "MenuCollect"))
                return;
            target = *masks;
            target_vtable = MasksVtable;
        } else if (*current == *map && shoulder == 0x200) {
            if (Byte(memory, *map + 0x78e) != 0)
                return;
            auto layout = memory.Read(*map + 0x18);
            if (!layout || !LayoutNamed(memory, *layout, "MenuMapDungeon"))
                return;
            target = *items;
            target_vtable = ItemsVtable;
        } else
            return;
        // A map opened independently may not own an inventory capture. In that
        // case allow native Items PrepareOpen to create one normally.
        auto capture = memory.Read(*game + 0x11018);
        preserve_capture =
            (capture && Pointer(*capture, 0xb0)) || (*current == *gear && retained_gear_scene);
        context = ctx;
        source = *current;
        opening_ticks = 1;
        waiting_ticks = 0;
        memory.Write(ctx + 12, target);
        memory.Write(*game + PlayField::PressedButtons,
                     *pressed & ~shoulder); // consume only this pressed edge
    }

    template <class Memory>
    void FinishMapBackground(Memory& memory, U32 layout) const {
        if (Byte(memory, target + 0x78d) != 0 || Byte(memory, target + 0x78e) != 0 ||
            !LayoutNamed(memory, layout, "BackGround"))
            return;
        // BackGround is shared with gameplay. Direct menu entry must select
        // its native reveal track as well as seek it; a hidden/outgoing track
        // inherited from the previous screen cannot be fixed by a larger delta.
        auto player = memory.Read(layout + 0x170), intro = memory.Read(layout + 0x174);
        if (!player || !intro || !Pointer(*player, 0x18) || !Pointer(*intro, 0x18))
            return;
        auto name = memory.Read(*intro + 8), duration = memory.Read(*intro + 12),
             flags = memory.Read(*player + 8);
        if (!name || !duration || !*duration || *duration > 120 || !flags ||
            !MM3D::DialogueScale::Name(memory, *name, "in_background_anim"))
            return;
        memory.Write(*player + 12, *intro);
        memory.Write(*player + 0x10, std::bit_cast<U32>(float(*duration)));
        memory.Write(*player + 8, (*flags & 0xff000000u) | 0x10001); // Play, no loop, dirty
    }

    template <class Memory>
    void FinishMapHud(Memory& memory, U32 layout) const {
        // The title and X prompt share UpWorldMapHud's six-frame intro. Seek
        // that track before its native evaluation, including its delayed keys.
        // Keep zoom/detail and exit tracks under normal native control.
        if (!LayoutNamed(memory, layout, "UpWorldMapHud"))
            return;
        auto player = memory.Read(layout + 0x19c), intro = memory.Read(layout + 0x1a4);
        if (!player || !intro || !Pointer(*player, 0x18) || !Pointer(*intro, 0x18) ||
            memory.Read(*player + 12) != intro)
            return;
        auto flags = memory.Read(*player + 8), duration = memory.Read(*intro + 12),
             name = memory.Read(*intro + 8);
        if (!flags || (*flags & 0xffff) != 1 || !duration || !*duration || *duration > 120 ||
            !name || !MM3D::DialogueScale::Name(memory, *name, "in_wmap_hud_anim"))
            return;
        memory.Write(*player + 0x10, std::bit_cast<U32>(float(*duration)));
        memory.Write(*player + 8, *flags | 0x10000); // native SetFrame's dirty flag
    }

    template <class Memory>
    bool FinishLayout(Memory& memory, U32 layout) const {
        if (!context || memory.Read(context + 8) != target || memory.Read(context + 12) != 0 ||
            memory.Read(target) != target_vtable)
            return false;
        // Only layouts owned by the incoming page. The large native layout step
        // evaluates animation endpoints before drawing; gameplay time is untouched.
        if (target_vtable == GearVtable) {
            for (U32 offset : {0xcu, 0x10u, 0x14u, 0x18u, 0x130u})
                if (memory.Read(target + offset) == layout)
                    return layout != 0;
        } else if (target_vtable == MapVtable) {
            for (U32 offset : {0xcu, 0x10u, 0x14u, 0x18u, 0x1cu, 0x20u, 0x24u, 0x2cu})
                if (layout && memory.Read(target + offset) == layout) {
                    // Native map reveal counter is clamped to five by Calc.
                    memory.Write(target + 0x750, 5);
                    if (memory.Read(target + 0x14) == layout)
                        FinishMapBackground(memory, layout);
                    if (memory.Read(target + 0x1c) == layout)
                        FinishMapHud(memory, layout);
                    return true;
                }
        } else {
            for (U32 offset : {4u, 8u, 12u, 0x24u, 0x28u, 0x68u, 0xc0u})
                if (memory.Read(target + offset) == layout)
                    return layout != 0;
        }
        return false;
    }
};
}
