// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/guest_addresses.h"
#include "mm3d/guest_layout.h"
#include "mm3d/menu_page_switch.h"
#include "mm3d/ui_layout.h"

namespace MM3D::MenuMemory {

using namespace MenuPageSwitch;
constexpr U32 FirstSVC = 0xfffe80;
constexpr std::array<U32, 4> PCs{0x10fd58, 0x10fd7c, 0x5a61a0, 0x10fd60};
constexpr std::array<U32, 4> Words{0xe12fff32, 0xe5c40010, 0xe5c06186, 0xe594000c};

inline U32 Instruction(U32 pc, U32 word) {
    for (unsigned i = 0; i < PCs.size(); ++i)
        if (pc == PCs[i] && word == Words[i])
            return 0xef000000 | FirstSVC + i;
    return word;
}

template <class Memory>
bool CodeMatches(Memory& memory) {
    if (!MenuPageSwitch::CodeMatches(memory))
        return false;
    for (unsigned i = 0; i < PCs.size(); ++i)
        if (memory.Read(PCs[i]) != Words[i])
            return false;
    // Verified no-op PrepareOpen on Gear/Map, and native capture-ready test.
    for (auto [at, word] :
         std::array<std::pair<U32, U32>, 13>{{{MapVtable + 0x10, 0x5998e0},
                                              {GearVtable + 0x10, 0x5a6d90},
                                              {0x5a6d90, 0xe12fff1e},
                                              {0x5a619c, 0xe5970100},
                                              {0x5998e0, 0xe12fff1e},
                                              {0x10fd54, 0xe1a01004},
                                              {0x10fd78, 0xe12fff32},
                                              {0x1bdf34, 0xe1d008b6},
                                              {0x1bdf38, 0xe3500008},
                                              {0x1bdf48, GuestAddress::GraphicsManagerPointer},
                                              {0x1bb34c, GuestAddress::GraphicsManagerPointer},
                                              {0x5a59b8, 0x656b00},
                                              {0x5c27d0, 0x656b00}}})
        if (memory.Read(at) != word)
            return false;
    return true;
}

// Session-only page identity, never a saved guest pointer or an old screenshot.
// Recalled Gear/Map prepare the shared inventory capture before opening.
struct Hook {
    U32 owner = 0, game = 0, last = 0, source = 0, target = 0;
    bool capture_started = false;

    template <class Memory>
    U32 Page(Memory& memory, U32 p) const {
        for (auto [slot, vt] :
             std::array<std::pair<U32, U32>, 4>{{{GuestAddress::ItemsPagePointer, ItemsVtable},
                                                 {GuestAddress::MasksPagePointer, MasksVtable},
                                                 {GuestAddress::GearPagePointer, GearVtable},
                                                 {GuestAddress::MapPagePointer, MapVtable}}})
            if (Pointer(p, 0x794) && memory.Read(slot) == p && memory.Read(p) == vt)
                return vt;
        return 0;
    }

    template <class Memory>
    bool Pending(Memory& memory, U32 ctx) const {
        auto ui = memory.Read(ctx + 4);
        return target && ctx == owner && ui && Pointer(*ui, 0x170) &&
               memory.Read(*ui + UiField::Game) == game &&
               Byte(memory, game + PlayField::StateHighByte) == 4 && memory.Read(ctx + 8) == source &&
               memory.Read(ctx + 12) == target &&
               memory.Read(GuestAddress::GameplayPagePointer) == source && Page(memory, target) == last;
    }

    template <class Memory>
    void Tick(Memory& memory, U32 ctx) {
        if (!NativeInventory::enabled.load() || !GearMenu::enabled.load() || !Pointer(ctx, 20)) {
            *this = {};
            return;
        }
        auto ui = memory.Read(ctx + 4);
        auto g = ui && Pointer(*ui, 0x170) ? memory.Read(*ui + UiField::Game) : std::nullopt;
        if (!g || !Pointer(*g, 0x11030) || Byte(memory, *g + PlayField::StateHighByte) != 4) {
            *this = {};
            return;
        }
        if (owner != ctx || game != *g) {
            *this = {};
            owner = ctx;
            game = *g;
        }
        if (target) {
            if (Pending(memory, ctx))
                return;
            source = target = 0;
            capture_started = false;
        }
        if (Byte(memory, ctx + 16) != 1 || Byte(memory, ctx + 17) != 1)
            return;
        auto current = memory.Read(ctx + 8), next = memory.Read(ctx + 12);
        if (!current || !next)
            return;
        const U32 page = Page(memory, *current);
        if (!*next && page) {
            // Do not remember Soaring or an inventory assignment/drag state.
            if (page == MapVtable && Byte(memory, *current + 0x78e) != 0)
                return;
            if ((page == ItemsVtable || page == MasksVtable) && Byte(memory, *current + 0x9f) != 2)
                return;
            if (page == GearVtable && Byte(memory, *current + 0x194) != 2)
                return;
            last = page;
            return;
        }

        // Only the ordinary inventory opener from gameplay. Dedicated map,
        // notebook, item-giving and Soaring requests keep their own destination.
        const U32 requested = Page(memory, *next);
        if (!last || memory.Read(GuestAddress::GameplayPagePointer) != current ||
            (requested != ItemsVtable && requested != MasksVtable))
            return;
        U32 slot = last == ItemsVtable   ? GuestAddress::ItemsPagePointer
                   : last == MasksVtable ? GuestAddress::MasksPagePointer
                   : last == GearVtable  ? GuestAddress::GearPagePointer
                                         : GuestAddress::MapPagePointer;
        auto dest = memory.Read(slot);
        if (!dest || Page(memory, *dest) != last)
            return;
        if (last == MapVtable) {
            auto mode = memory.Read(*dest + 0x78c);
            if (!mode)
                return;
            memory.Write(*dest + 0x78c, *mode & ~0x00ff0000u);
        }
        source = *current;
        target = *dest;
        capture_started = false;
        memory.Write(ctx + 12, target);
    }

    // Replace only the verified empty Gear/Map PrepareOpen during recall with
    // the same native capture restart used by Items. Keep the original LR.
    template <class Memory, class Registers>
    bool Prepare(Memory& memory, Registers& regs) {
        regs[14] = PCs[0] + 4;
        if (!Pending(memory, regs[1]) || regs[0] != target || capture_started ||
            !((last == MapVtable && regs[2] == 0x5998e0) ||
              (last == GearVtable && regs[2] == 0x5a6d90)))
            return false;
        capture_started = true;
        regs[0] = game + 0x11010;
        regs[1] = 0;
        regs[15] = 0x1bb320;
        return true;
    }

    template <class Memory>
    bool CaptureReady(Memory& memory) const {
        auto graphics = memory.Read(GuestAddress::GraphicsManagerPointer),
             textures = memory.Read(game + 0x11018);
        const auto state =
            graphics && Pointer(*graphics, 0x188) ? memory.Read(*graphics + 0x184) : std::nullopt;
        return capture_started && state && (*state >> 16) == 8 && textures &&
               Pointer(*textures, 0xb0);
    }

    template <class Memory>
    void GearOpenCapture(Memory& memory, U32 graphics, U32 value, U32 page, U32 g) const {
        // Open runs after the manager installs target as current, but before
        // it clears the pending pointer. Preserve only our completed capture.
        const bool own =
            last == GearVtable && target && g == game && page == target &&
            memory.Read(owner + 8) == target && memory.Read(owner + 12) == target &&
            Page(memory, target) == GearVtable && memory.Read(game + 0x100) == graphics &&
            memory.Read(GuestAddress::GraphicsManagerPointer) == graphics && CaptureReady(memory);
        if (own)
            return;
        // Original STRB r6,[r0,#0x186], including ordinary Gear entry.
        auto word = memory.Read(graphics + 0x184);
        if (word)
            memory.Write(graphics + 0x184, (*word & ~0x00ff0000u) | ((value & 255u) << 16));
    }

    template <class Memory>
    void Ready(Memory& memory, U32 ctx, U32 ready) const {
        if (Pending(memory, ctx) && (last == MapVtable || last == GearVtable)) {
            if (!CaptureReady(memory))
                ready = 0;
        }

        // Replay STRB r0,[r4,#0x10] without changing adjacent state bytes.
        auto word = memory.Read(ctx + 16);
        if (word)
            memory.Write(ctx + 16, (*word & ~255u) | (ready & 255u));
    }
};
}
