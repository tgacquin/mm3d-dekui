// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/guest_addresses.h"
#include "mm3d/guest_layout.h"
#include "mm3d/menu_memory.h"
#include "mm3d/ui_layout.h"

namespace MM3D::MenuBackdrop {

using namespace MenuPageSwitch;
// Native GetScreenContext (0x1b03b4) returns this inline object address.
// Its first word is a vtable, not a pointer to another ScreenContext.
constexpr U32 ScreenContext = GuestAddress::ScreenContext;
constexpr U32 FirstSVC = 0xfffe88;
constexpr std::array<U32, 8> PCs{0x5a6194, 0x59930c, 0x599350, 0x5a5fc8,
                                 0x5970b0, 0x5a6a1c, 0x5a5ff8, 0x17fc38};
constexpr std::array<U32, 8> Words{0xe18160b7, 0xe18100b5, 0xe18100b5, 0xe1a05000,
                                   0xe1a04000, 0xeb018d61, 0xe5940100, 0xe1c058b6};

inline U32 Instruction(U32 pc, U32 word) {
    for (unsigned i = 0; i < PCs.size(); ++i)
        if (pc == PCs[i] && word == Words[i])
            return 0xef000000 | FirstSVC + i;
    return word;
}

template <class Memory>
bool CodeMatches(Memory& memory) {
    if (!MenuMemory::CodeMatches(memory))
        return false;
    for (unsigned i = 0; i < PCs.size(); ++i)
        if (memory.Read(PCs[i]) != Words[i])
            return false;
    // Inventory Init borrows the persistent UpCommonBG; Close never frees it.
    for (auto [at, w] : std::array<std::pair<U32, U32>, 37>{
             {{0x5bfbd8, 0xe5960014},
              {0x5bfbdc, 0xe5840028},
              {0x5bfbf4, 0x6b7b8c},
              {0x5c2554, 0xe5940028},
              {0x5c2558, 0xe2812058},
              {0x5f8598, 0xe5805010},
              {0x5f85ac, 0xe5804010},
              {0x59936c, 0xaac},
              {0x5970b4, 0xe1a07001},
              {0x5970b8, 0xe59f0374},
              {0x198864, 0xe92d4070},
              {0x1988b8, 0xe5845008},
              {0x1b03b4, 0xe59f0000},
              {0x1b03b8, 0xe12fff1e},
              {0x1b03bc, ScreenContext},
              // Gear's optional image import destroys the same capture that our
              // shared backdrop owns. Verify both continuations and the destructor.
              {0x5a6a14, 0xe2870a11},
              {0x5a6a18, 0xe2800010},
              {0x5a6a20, 0xe5c45194},
              {0x5a6a24, 0xe320f000},
              {0x5a6a28, 0xea000001},
              {0x5a6a2c, 0xe3a00001},
              {0x5a6a30, 0xe5c40194},
              {0x609fa8, 0xe92d4070},
              {0x609fb8, 0xebee3a29},
              {0x609fd8, 0xe3a00006},
              {0x609fe4, 0xe1c108b6},
              {0x609fec, GuestAddress::GraphicsManagerPointer},
              {0x17fbf4, 0x17fc48},
              {0x17fbf8, 0x17fc6c},
              {0x17fc2c, 0xe5c45018},
              {0x17fc48, 0xe5d41018},
              {0x17fc4c, 0xe2411001},
              {0x17fc58, 0x03a01003},
              {0x17fc80, 0xeb00474b},
              {0x17fca0, 0xe5d6001e},
              {0x17fca8, 0x0affffe3},
              {0x180054, GuestAddress::GraphicsManagerPointer}}})
        if (memory.Read(at) != w)
            return false;
    return true;
}

template <class Memory>
bool ReadyPollCodeMatches(Memory& memory) {
    if (!CodeMatches(memory))
        return false;
    for (auto [pc, word] : std::array<std::pair<U32, U32>, 9>{{{0x17fbfc, 0x17fca0},
                                                               {0x17fb94, 0xe92d4ff0},
                                                               {0x15f2cc, 0xe2840a11},
                                                               {0x15f2d0, 0xe1a01004},
                                                               {0x15f2d8, 0xeb00822d},
                                                               {0x1613cc, 0x6b7b6c},
                                                               {0x1613d0, 0x63a210},
                                                               {0x112410, 0xe5c4601e},
                                                               {0x112418, 0xe5c4001d}}})
        if (memory.Read(pc) != word)
            return false;
    return true;
}

struct Picture {
    U32 layout = 0, textures = 0;
    std::array<U32, 2> geometry{};
};

struct Hook {
    U32 owner = 0, game = 0, page = 0; // Only the extra PauseDraw bit is owned.
    U32 prepare_context = 0, prepare_game = 0, prepare_source = 0, prepare_target = 0;
    U32 world_map_resume_game = 0;
    // Gear's saved pictograph and our scene backdrop normally share a native
    // capture object. Retain the scene's resources while that object loads the
    // photo, then restore or destroy them through the native Close lifecycle.
    U32 retained_game = 0, retained_page = 0, retained_manager = 0, retained_state = 0;
    std::array<U32, 7> retained_capture{};
    bool closing_photo = false, keep_scene_on_close = false;

    bool HasRetainedCapture() const {
        return retained_game != 0;
    }

    static bool Enabled() {
        return NativeInventory::enabled.load() && GearMenu::enabled.load();
    }

    template <class Memory>
    static U32 Game(Memory& memory, U32 ctx) {
        if (!Pointer(ctx, 20))
            return 0;
        auto ui = memory.Read(ctx + 4);
        auto g = ui && Pointer(*ui, 0x170) ? memory.Read(*ui + UiField::Game) : std::nullopt;
        return g && Pointer(*g, 0x11030) && Byte(memory, *g + PlayField::StateHighByte) == 4 ? *g : 0;
    }

    // Both direct openings and last-page recall set the real destination here
    // while gameplay still owns the screen. Tab changes reuse the existing image.
    template <class Memory>
    static U32 PendingCapturePage(Memory& memory) {
        const U32 target = memory.Read(ScreenContext + 12).value_or(0);
        if (!target || !NativeInventory::enabled.load())
            return 0;
        const auto play = memory.Read(ScreenContext + 8);
        if (!play || !*play || memory.Read(GuestAddress::GameplayPagePointer) != play ||
            !Game(memory, ScreenContext))
            return 0;
        const U32 type = MenuMemory::Hook{}.Page(memory, target);
        if (type == ItemsVtable || type == MasksVtable)
            return type;
        if (!GearMenu::enabled.load())
            return 0;
        if (type == GearVtable || (type == MapVtable && Byte(memory, target + 0x78e) == 0))
            return type;
        return 0;
    }

    template <class Memory>
    static bool HideCaptureHud(Memory& memory, U32 layout) {
        if (!PendingCapturePage(memory))
            return false;
        return LayoutNamed(memory, layout, "Hud") || LayoutNamed(memory, layout, "Hud2") ||
               LayoutNamed(memory, layout, "HudItemIconSet") ||
               LayoutNamed(memory, layout, "HudDpad");
    }

    template <class Memory>
    static void FinishHudExit(Memory& memory, U32 play) {
        const U32 hud = memory.Read(play + 0x38).value_or(0);
        const U32 player = memory.Read(play + 0x94).value_or(0);
        if (!LayoutNamed(memory, hud, "TouchPanel") || !Pointer(player, 0x18) ||
            (memory.Read(player + 8).value_or(0) & 0xffff) != 1)
            return;
        const U32 anim = memory.Read(player + 0xc).value_or(0);
        if (Pointer(anim, 0x18) && memory.Read(anim + 0xc) == 5 &&
            DialogueScale::Name(memory, memory.Read(anim + 8).value_or(0), "out_menu_top_anim"))
            memory.Write(player + 0x10, std::bit_cast<U32>(5.f));
    }

    // Gameplay PrepareClose has started both exit tracks before notebook PrepareOpen.
    // The notebook's own ready poll returns true. Gameplay polls these two players
    // after ticking them (0x59b3f8..0x59b4ac), so let that tick finish them normally.
    template <class Memory>
    static bool PrepareNotebook(Memory& memory, U32 ctx, U32 target, U32 prepare) {
        if (prepare != 0x5b4908 || ctx != ScreenContext || !Pointer(target, 0x7b0) ||
            memory.Read(ctx + 12) != target || memory.Read(0x656b08) != target ||
            memory.Read(target) != 0x63a3bcu || memory.Read(0x63a3cc) != prepare ||
            memory.Read(0x63a3d4) != 0x5b4728u || memory.Read(0x5b4928) != 0xebf06d61u ||
            memory.Read(0x1cfef8) != 0x6b7c50u || !Game(memory, ctx))
            return false;
        const U32 play = memory.Read(ctx + 8).value_or(0);
        if (!Pointer(play, 0x98) || memory.Read(GuestAddress::GameplayPagePointer) != play ||
            memory.Read(play) != 0x639e44u)
            return false;
        // Native 0x1bb380 tests the signed event index at +0x40. A queued
        // entry starts the automatic award presentation; leave its timing alone.
        const auto index = memory.Read(0x6b7c90);
        if (!index || !(*index & 0x8000))
            return false;
        FinishHudExit(memory, play);
        const U32 bg = memory.Read(play + 0x40).value_or(0);
        if (Pointer(bg, 0x17c)) {
            const U32 player = memory.Read(bg + 0x170).value_or(0),
                      anim = memory.Read(bg + 0x178).value_or(0);
            if (Pointer(player, 0x18) && Pointer(anim, 0x18) && memory.Read(player + 0xc) == anim &&
                (memory.Read(player + 8).value_or(0) & 0xffff) == 1 &&
                DialogueScale::Name(memory, memory.Read(anim + 8).value_or(0),
                                    "out_background_anim")) {
                const U32 frames = memory.Read(anim + 0xc).value_or(0);
                if (frames && frames <= 0xffff)
                    memory.Write(player + 0x10, std::bit_cast<U32>(float(frames)));
            }
        }
        return true;
    }

    template <class Memory>
    static void FinishCaptureSetup(Memory& memory, U32 state_base, U32 capture, U32 next) {
        if (next == 2 && state_base >= 0x100 &&
            memory.Read(GuestAddress::GraphicsManagerPointer) == state_base - 0x100 &&
            PendingCapturePage(memory) && capture == Game(memory, ScreenContext) + 0x11010 &&
            memory.Read(capture + 8) == 0 &&
            (memory.Read(capture + 0x18).value_or(~0u) & 0xffff) == 2) {
            // Give gameplay a draw after hiding its HUD. The following update
            // asks the renderer to transfer the scene through the native path.
            memory.Write8(capture + 0x18, 0);
            next = 3;
            // Gameplay's close poll also waits for this now-hidden touch-screen HUD
            // track. Let its next native update apply the final pose and stop.
            FinishHudExit(memory, memory.Read(ScreenContext + 8).value_or(0));
        }
        memory.Write16(state_base + 0x86, next);
    }

    // The screen manager polls before the next gameplay Update. If both eyes
    // have already finished transferring, let the normal capture dispatcher
    // upload them here, then resume at the original page-readiness poll.
    template <class Memory, class Registers>
    static bool FinishAtReadyPoll(Memory& memory, Registers& regs) {
        constexpr U32 transfer = 0x6b7b6c;
        if (regs[4] != ScreenContext || !regs[0] || !PendingCapturePage(memory))
            return false;
        const U32 graphics = memory.Read(GuestAddress::GraphicsManagerPointer).value_or(0);
        if (!Pointer(graphics, 0x188) || (memory.Read(graphics + 0x184).value_or(0) >> 16) != 4 ||
            memory.Read(transfer) != 0x63a210 ||
            (memory.Read(transfer + 0x1c).value_or(0) & 0xffffff) != 0x10000)
            return false;
        const U32 g = Game(memory, ScreenContext), capture = g + 0x11010;
        if (memory.Read(capture + 8) != 0 ||
            (memory.Read(capture + 0x18).value_or(~0u) & 0xffff) != 0 ||
            !Pointer(memory.Read(transfer + 4).value_or(0), 0x40000) ||
            !Pointer(memory.Read(transfer + 8).value_or(0), 0x40000))
            return false;
        // This also restores the native HUD after the capture. State 8 makes
        // the next dispatcher invocation a no-op and the real page poll succeeds.
        regs[0] = capture;
        regs[1] = g;
        regs[14] = MenuMemory::PCs[3];
        regs[15] = 0x17fb94;
        return true;
    }

    template <class Memory>
    static bool Page(Memory& memory, U32 p) {
        return Pointer(p, 0x794) &&
               ((memory.Read(GuestAddress::GearPagePointer) == p && memory.Read(p) == GearVtable) ||
                (memory.Read(GuestAddress::MapPagePointer) == p && memory.Read(p) == MapVtable &&
                 Byte(memory, p + 0x78e) == 0));
    }

    template <class Memory>
    static bool HideGameplayMap(Memory& memory, U32 g) {
        // Recalled Map/Gear capture while the gameplay screen is still current.
        // Its lower-screen map draw is normally harmless, but our top-screen
        // relocation would bake it into the shared pause screenshot. Suppress
        // that draw from the pending request through the final pause handoff.
        if (!Enabled() || !g || memory.Read(0x1b03bc) != ScreenContext ||
            Game(memory, ScreenContext) != g)
            return false;
        const auto current = memory.Read(ScreenContext + 8),
                   pending = memory.Read(ScreenContext + 12);
        if (!current || !pending)
            return false;
        const auto pause_page = [&](U32 p) {
            const auto type = MenuMemory::Hook{}.Page(memory, p);
            return type && (type != MapVtable || Byte(memory, p + 0x78e) == 0);
        };
        return pause_page(*current) || pause_page(*pending);
    }

    template <class Memory>
    bool HideResumingMap(Memory& memory, U32 g, U32 play) const {
        return g && g == world_map_resume_game && memory.Read(ScreenContext + 8) == play &&
               memory.Read(GuestAddress::GameplayPagePointer) == play;
    }

    template <class Memory>
    static bool Ready(Memory& memory, U32 g) {
        auto graphics = memory.Read(GuestAddress::GraphicsManagerPointer),
             t = memory.Read(g + 0x11018);
        // Native 0x1bdf28 checks the global capture manager. game+0x100 is a
        // different graphics object (live: 0x0ffffd88 vs 0x007892d0), whose byte
        // can remain 1 while this manager's completed screenshot is state8.
        return graphics && Pointer(*graphics, 0x188) && Byte(memory, *graphics + 0x186) == 8 && t &&
               Pointer(*t, 0xb0);
    }

    template <class Memory>
    static std::optional<Picture> Source(Memory& memory, U32 g, bool ready = true) {
        if (ready && !Ready(memory, g))
            return {};
        Picture p;
        auto l = memory.Read(0x6b7b8c + 0x14);
        if (!l || !LayoutNamed(memory, *l, "UpCommonBG"))
            return {};
        p.layout = *l;
        p.textures = memory.Read(g + 0x11018).value_or(0);
        // Exact native tree: all -> left/right eye -> captured-scene picture.
        auto list = memory.Read(*l + PaneField::RootOffset + PaneField::Children);
        if (!list || !Pointer(*list) ||
            memory.Read(*l + PaneField::RootOffset + PaneField::ChildCount) != 1)
            return {};
        auto all = memory.Read(*list);
        if (!all || !NativeInventory::Named(memory, *all, "all"))
            return {};
        auto groups = memory.Read(*all + PaneField::Children);
        if (!groups || !Pointer(*groups, 8) || memory.Read(*all + PaneField::ChildCount) != 2)
            return {};
        for (unsigned i = 0; i < 2; ++i) {
            auto group = memory.Read(*groups + i * 4);
            if (!group)
                return {};
            unsigned eye;
            if (NativeInventory::Named(memory, *group, "picture_left_g"))
                eye = 0;
            else if (NativeInventory::Named(memory, *group, "picture_right_g"))
                eye = 1;
            else
                return {};
            auto children = memory.Read(*group + PaneField::Children);
            if (!children || !Pointer(*children) || memory.Read(*group + PaneField::ChildCount) != 1)
                return {};
            auto pane = memory.Read(*children);
            if (!pane || !NativeInventory::Named(memory, *pane,
                                                 eye ? "picture_right_pane" : "picture_left_pane"))
                return {};
            auto geom = memory.Read(*pane + 0x28);
            if (!geom || !Pointer(*geom, 0x14) || p.geometry[eye])
                return {};
            auto type = memory.Read(*geom + 4);
            if (!type || (*type & 0xffff) < 4 || (*type & 0xffff) > 7 || !memory.Read(*geom + 0x10))
                return {};
            p.geometry[eye] = *geom;
        }
        if (!p.geometry[0] || !p.geometry[1] || p.geometry[0] == p.geometry[1])
            return {};
        return p;
    }

    template <class Memory>
    static void Bind(Memory& memory, const Picture& p) {
        // Same two descriptor writes as native 0x5f857c, no new resources.
        for (unsigned eye = 0; eye < 2; ++eye)
            memory.Write(p.geometry[eye] + 0x10, p.textures + eye * 0x58);
    }

    template <class Memory>
    std::optional<Picture> Background(Memory& memory, U32 g) const {
        if (g != retained_game)
            return Source(memory, g);
        if (memory.Read(ScreenContext + 8) != retained_page)
            return {};
        auto picture = Source(memory, g, false);
        if (picture)
            picture->textures = retained_capture[2];
        return picture;
    }

    template <class Memory>
    bool Active(Memory& memory) const {
        if (!Enabled())
            return false;
        auto current = memory.Read(ScreenContext + 8);
        const U32 g = Game(memory, ScreenContext);
        return g && current && Page(memory, *current) && Background(memory, g).has_value();
    }

    template <class Memory>
    void Release(Memory& memory) {
        if (owner && Game(memory, owner) == game && memory.Read(owner + 8) == page) {
            auto flags = memory.Read(game + PlayField::PauseWord);
            if (flags && (*flags & 0xffff) == 3)
                memory.Write(game + PlayField::PauseWord, *flags & ~2u);
        }
        owner = game = page = 0;
    }

    template <class Memory>
    void Pause(Memory& memory, U32 g, U32 p, U32 offset, U32 value) {
        auto flags = memory.Read(g + offset);
        if (!flags)
            return;
        if (offset == 0xaac && Enabled() && Game(memory, ScreenContext) == g &&
            memory.Read(ScreenContext + 8) == p && Page(memory, p)) {
            if (auto picture = Source(memory, g)) {
                Bind(memory, *picture);
                if (value == 1) {
                    owner = ScreenContext;
                    game = g;
                    page = p;
                    value = 3;
                }
            }
        }
        memory.Write(g + offset, (*flags & 0xffff0000u) | (value & 0xffff));
    }

    template <class Memory>
    void Tick(Memory& memory) {
        // Tick precedes the native screen switch. On the handoff tick the old
        // pause page is still current here; on the next tick gameplay owns it.
        if (world_map_resume_game) {
            const U32 current = memory.Read(ScreenContext + 8).value_or(0);
            if (Game(memory, ScreenContext) != world_map_resume_game ||
                !MenuMemory::Hook{}.Page(memory, current))
                world_map_resume_game = 0;
        }
        if (owner && !Active(memory))
            Release(memory);
        if (prepare_context && (Game(memory, prepare_context) != prepare_game ||
                                memory.Read(prepare_context + 12) != prepare_target))
            prepare_context = prepare_game = prepare_source = prepare_target = 0;
    }

    template <class Memory, class Registers>
    void GearImageImport(Memory& memory, Registers& regs) {
        const bool retain =
            !HasRetainedCapture() && owner == ScreenContext && game == regs[7] && page == regs[4] &&
            regs[0] == game + 0x11010 && memory.Read(ScreenContext + 8) == page &&
            memory.Read(page) == GearVtable && Game(memory, ScreenContext) == game &&
            (memory.Read(game + PlayField::PauseWord).value_or(0) & 0xffff) == 3 && Active(memory);
        if (retain) {
            std::array<U32, 7> snapshot{};
            bool valid = true;
            for (unsigned i = 0; i < snapshot.size(); ++i) {
                auto word = memory.Read(regs[0] + i * 4);
                if (!word) {
                    valid = false;
                    break;
                }
                snapshot[i] = *word;
            }
            const U32 manager = memory.Read(GuestAddress::GraphicsManagerPointer).value_or(0);
            const auto state =
                Pointer(manager, 0x188) ? memory.Read(manager + 0x184) : std::nullopt;
            if (valid && state) {
                retained_game = game;
                retained_page = page;
                retained_manager = manager;
                retained_state = *state;
                retained_capture = snapshot;
                // The import's destructor owns only these three allocations.
                // Detach them first; do not copy or alias the photo's buffers.
                for (unsigned i = 0; i < 3; ++i)
                    memory.Write(regs[0] + i * 4, 0);
            }
        }

        // Always load the actual pictograph and retain native photo controls.
        regs[14] = PCs[5] + 4;
        regs[15] = 0x609fa8;
    }

    template <class Memory, class Registers>
    bool CloseGearPhoto(Memory& memory, Registers& regs, bool keep_scene) {
        if (!HasRetainedCapture() || regs[0] != retained_game + 0x11010 ||
            Game(memory, ScreenContext) != retained_game ||
            memory.Read(ScreenContext + 8) != retained_page)
            return false;
        closing_photo = true;
        keep_scene_on_close = keep_scene;
        // Even a tab handoff must destroy the photo before restoring the scene.
        regs[14] = PCs[6];
        regs[15] = 0x198864;
        return true;
    }

    template <class Memory, class Registers>
    void FinishGearPhoto(Memory& memory, Registers& regs) {
        if (closing_photo && regs[4] == retained_game &&
            Game(memory, ScreenContext) == retained_game) {
            const U32 capture = retained_game + 0x11010;
            for (unsigned i = 0; i < retained_capture.size(); ++i)
                memory.Write(capture + i * 4, retained_capture[i]);
            const bool keep = keep_scene_on_close;
            const bool shared_graphics = memory.Read(retained_game + 0x100) == retained_manager;
            if (keep && memory.Read(GuestAddress::GraphicsManagerPointer) == retained_manager) {
                auto state = memory.Read(retained_manager + 0x184);
                if (state)
                    memory.Write(retained_manager + 0x184,
                                 (*state & 0xffffu) | (retained_state & 0xffff0000u));
            }
            retained_game = retained_page = retained_manager = retained_state = 0;
            retained_capture = {};
            closing_photo = keep_scene_on_close = false;
            if (!keep) {
                // Real menu exit: dispose of the restored scene too, then
                // return here to replay the original graphics-owner load.
                regs[0] = capture;
                regs[14] = PCs[6];
                regs[15] = 0x198864;
                return;
            }

            // Match MenuPageSwitch's ordinary handoff: if graphics aliases
            // the capture manager, do not zero its restored ready-state byte.
            if (shared_graphics) {
                regs[15] = 0x5a6000;
                return;
            }
        }
        regs[0] = memory.Read(regs[4] + 0x100).value_or(0); // original LDR r0,[r4,#0x100]
    }

    // Dedicated ordinary Map/Gear entry also takes a fresh native capture.
    // Recalled entries are handled first by MenuMemory, tab handoffs keep theirs.
    template <class Memory, class Registers>
    bool Prepare(Memory& memory, Registers& regs) {
        const U32 g = Game(memory, regs[1]);
        auto current = memory.Read(regs[1] + 8);
        if (!Enabled() || !g || !current ||
            memory.Read(GuestAddress::GameplayPagePointer) != current ||
            memory.Read(regs[1] + 12) != regs[0] || !Page(memory, regs[0]) ||
            !Source(memory, g, false) ||
            !((memory.Read(regs[0]) == GearVtable && regs[2] == 0x5a6d90) ||
              (memory.Read(regs[0]) == MapVtable && regs[2] == 0x5998e0)))
            return false;
        prepare_context = regs[1];
        prepare_game = g;
        prepare_source = *current;
        prepare_target = regs[0];
        regs[14] = MenuMemory::PCs[0] + 4;
        regs[0] = g + 0x11010;
        regs[1] = 0;
        regs[15] = 0x1bb320;
        return true;
    }

    template <class Memory>
    U32 PreparedReady(Memory& memory, U32 ctx, U32 value) const {
        if (ctx == prepare_context && Game(memory, ctx) == prepare_game &&
            memory.Read(ctx + 8) == prepare_source && memory.Read(ctx + 12) == prepare_target &&
            !Ready(memory, prepare_game))
            return 0;
        return value;
    }

    template <class Memory>
    bool KeepGearCapture(Memory& memory, U32 graphics, U32 p, U32 g) const {
        // Only suppress a store to the actual capture manager. The separate
        // game graphics byte must receive native state1: its nonzero value
        // enables the depth/stencil clear before menu models (110cf4..110d0c).
        return Enabled() && memory.Read(GuestAddress::GraphicsManagerPointer) == graphics &&
               Game(memory, ScreenContext) == g && memory.Read(ScreenContext + 8) == p &&
               memory.Read(p) == GearVtable && Page(memory, p) &&
               memory.Read(g + 0x100) == graphics && Source(memory, g).has_value();
    }

    template <class Memory, class Registers>
    void CloseMap(Memory& memory, Registers& regs, bool keep_capture) {
        Release(memory);
        regs[4] = regs[0]; // original MOV r4,r0, after native PUSH saved the caller's LR
        const U32 g = Game(memory, regs[1]);
        if (g && regs[1] == ScreenContext && Enabled() && memory.Read(ScreenContext + 8) == regs[0] &&
            memory.Read(GuestAddress::MapPagePointer) == regs[0] && memory.Read(regs[0]) == MapVtable &&
            (memory.Read(regs[0] + 0x78c).value_or(0) & 0xffff00) == 0x100) {
            // The first gameplay draw still has the overworld page's map
            // origin and old HUD alpha. This can also follow a tab handoff.
            const U32 next = memory.Read(ScreenContext + 12).value_or(0);
            if (next && (memory.Read(GuestAddress::GameplayPagePointer) == next ||
                         MenuMemory::Hook{}.Page(memory, next)))
                world_map_resume_game = g;
        }
        if (keep_capture || !g || memory.Read(regs[0]) != MapVtable || !Page(memory, regs[0]) ||
            !Source(memory, g))
            return;
        // Replay MOV r7,r1 before the native capture destructor clobbers r1.
        // Resume at the following LDR; saved LR and callee-saved registers are
        // already on Map Close's own stack, so its normal cleanup still runs.
        regs[7] = regs[1];
        regs[0] = g + 0x11010;
        regs[14] = 0x5970b8;
        regs[15] = 0x198864;
    }

    template <class Memory>
    void Pass(Memory& memory, U32 manager, U32 pass) {
        if (pass != 0 || !Active(memory) || !Pointer(manager, 0x24))
            return;
        auto picture = Background(memory, Game(memory, ScreenContext));
        auto queue = memory.Read(manager + 8);
        NativeInventory::Hook helper;
        NativeInventory::Hook::Buckets entries;
        if (!picture || !queue || !helper.ReadQueue(memory, *queue, entries))
            return;
        for (const auto& bucket : entries)
            if (std::find(bucket.begin(), bucket.end(), picture->layout) != bucket.end())
                return;
        if (entries[0].size() == 32)
            return;
        Bind(memory, *picture);
        // Draw before menu layouts, using the same screen/bucket as Items.
        for (unsigned i = entries[0].size(); i > 0; --i)
            memory.Write(*queue + 4 + i * 4, entries[0][i - 1]);
        memory.Write(*queue + 4, picture->layout);
        memory.Write(DrawQueue::Count(*queue, 0), U32(entries[0].size() + 1));
        memory.Write(*queue + DrawQueue::Total, *memory.Read(*queue + DrawQueue::Total) + 1);
    }
};
}
