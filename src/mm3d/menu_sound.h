// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/guest_addresses.h"
#include "mm3d/menu_page_switch.h"
#include "mm3d/native_menu_rate.h"
#include "mm3d/pause_quit.h"

namespace MM3D::MenuSound {

using namespace NativeInventory;
constexpr U32 PC = 0x13921c, Word = 0x95c40000, SVC = 0xffff98, Request = 0x6a0dcc;
// Native duplicate-effect callback: suppress requests while an identical voice
// is younger than the configured frame limit. Preserve its LS condition.
constexpr std::array<U32, 24> Code{
    0xe92d4038, 0xe1a04000, 0xe1a01000, 0xe1a0000d, 0xeb010d84, 0xe5940000, 0xe59f403c, 0xe3500000,
    0x159000ac, 0xe5941004, 0x03e00000, 0xe1500001, 0x1a000006, 0xe59d0000, 0xe3500000, 0x1b017ea9,
    0xe5941008, 0xe1500001, 0x93a00000, Word,       0xe1a0000d, 0xeb010d66, 0xe8bd8038, Request};
constexpr U32 AfterPageUpdate = 0x104e54, InventoryCloseCall = 0x5c2864;
constexpr U32 UpdateSVC = 0xfffe84, InventorySVC = 0xfffe85, CloseEffect = 0x0100076d,
              PlayEffect = 0x2006e4;
constexpr U32 RewindSaveCaller = 0x7d1b14, QuestClear = 0x010007dd;
constexpr U32 SequenceReady = 0x5d2a08, SequenceSVC = 0xffdf81;
constexpr U32 SaveChimeTick = 47;
constexpr U32 StartOptions = 0x19825c, HoldOptions = 0x198080, StartSVC = 0xfffe86;
constexpr U32 TextArgument = 0x1b8cdc, TextSVC = 0xfffe87;
constexpr U32 ActiveCloseVoice = 0x198044, CloseVoiceSVC = 0xffdf80;
constexpr U32 ReturnPanelOpen = 0x5bf670;

template <class Memory>
bool ReturnPanelCodeMatches(Memory& memory) {
    // ReturnToStart loads its entrance animation, starts it, then plays the
    // ordinary menu-open sound once after setting up the eight item slots.
    return memory.Read(0x5bec1c) == 0xe28f1f9d && memory.Read(0x5bf5d8) == 0xe1c403d0 &&
           memory.Read(0x5bf5dc) == 0xebef4a89 && memory.Read(ReturnPanelOpen - 4) == 0xe59f0010 &&
           memory.Read(ReturnPanelOpen) == 0xebf1041b && memory.Read(0x5bf684) == 0x0100076c;
}

inline U32 Instruction(U32 pc, U32 word) {
    if (pc == SequenceReady && word == 0xe320f000)
        return 0xef000000 | SequenceSVC;
    if (pc == ActiveCloseVoice && word == 0xe59000ac)
        return 0xef000000 | CloseVoiceSVC;
    if (pc == ReturnPanelOpen && word == 0xebf1041b)
        return 0xe320f000;
    if (pc == TextArgument && word == 0xe1a01005)
        return 0xef000000 | TextSVC;
    if ((pc == StartOptions || pc == HoldOptions) && word == 0xe3a03000)
        return 0xef000000 | StartSVC;
    if (pc == AfterPageUpdate && word == 0xe320f000)
        return 0xef000000 | UpdateSVC;
    if (pc == InventoryCloseCall && word == 0xebf0f79e)
        return 0xef000000 | InventorySVC;
    return pc == PC && word == Word ? 0x9f000000 | SVC : word;
}

template <class Memory>
bool CodeMatches(Memory& memory) {
    for (unsigned i = 0; i < Code.size(); ++i)
        if (memory.Read(0x1391d0 + 4 * i) != Code[i])
            return false;
    return MenuPageSwitch::CodeMatches(memory);
}

template <class Memory>
bool CloseCodeMatches(Memory& memory) {
    for (auto [pc, word] :
         std::array<std::pair<U32, U32>, 21>{{{0x104e50, 0xe12fff32},
                                              {AfterPageUpdate, 0xe320f000},
                                              {0x104e58, 0xeb00d095},
                                              {0x1390b4, 0xe59f0000},
                                              {InventoryCloseCall, 0xebf0f79e},
                                              {0x5c288c, CloseEffect},
                                              {0x597448, CloseEffect},
                                              {0x1b03bc, GuestAddress::ScreenContext},
                                              {PlayEffect, 0xe92d4010},
                                              {0x5c2884, 0x656b00},
                                              {0x5a5820, 0x0bf16baf},
                                              {0x5a59b0, CloseEffect},
                                              {0x200734, 0xeafe5e22},
                                              {0x197fc4, 0xe92d4ff0},
                                              {0x197fd4, 0xed2d8b04},
                                              {0x197fd8, 0xe24dd00c},
                                              {StartOptions, 0xe3a03000},
                                              {HoldOptions, 0xe3a03000},
                                              {0x198258, 0xe59d1004},
                                              {0x198268, 0xebff8f94},
                                              {0x19808c, 0xebffef6b}}})
        if (memory.Read(pc) != word)
            return false;
    return CodeMatches(memory);
}

template <class Memory>
bool NotebookExit(Memory& memory) {
    constexpr U32 screen = GuestAddress::ScreenContext;
    const U32 book = memory.Read(screen + 8).value_or(0),
              next = memory.Read(screen + 12).value_or(0);
    return Pointer(book, 0x18) && memory.Read(0x656b08) == book && memory.Read(book) == 0x63a3bcu &&
           next && memory.Read(GuestAddress::GameplayPagePointer) == next &&
           !(memory.Read(book + 0x14).value_or(~0u) & 0xff00);
}

template <class Memory>
bool CloseVoiceCodeMatches(Memory& memory) {
    return memory.Read(0x19802c) == 0xe59f03b4 && memory.Read(0x1983e8) == CloseEffect &&
           memory.Read(0x198038) == 0xe5950648 && memory.Read(ActiveCloseVoice) == 0xe59000ac &&
           memory.Read(0x19804c) == 0x0a000013 && memory.Read(0x19800c) == 0xe3a01000 &&
           memory.Read(0x198010) == 0xe1a00002 && memory.Read(0x198014) == 0xebffefd7 &&
           memory.Read(0x198018) == 0xea00000c;
}

template <class Memory>
bool AssignmentSoundOnExit(Memory& memory, U32 effect) {
    switch (effect) {
    case 0x01000774: // DECIDE after confirming a button assignment
    case 0x010007e0: // ICON_MOVE
    case 0x010007e1: // ICON_MOVE_SET
    case 0x010007d5: // TOUCH3 and TOUCH4 after updating the equipped slots
    case 0x010007d6:
        break;
    default:
        return false;
    }
    const auto page = memory.Read(GuestAddress::CurrentPagePointer).value_or(0);
    const auto vtable = memory.Read(page);
    return vtable == MenuPageSwitch::ItemsVtable || vtable == MenuPageSwitch::MasksVtable;
}

template <class Memory, class Registers>
void ResolveCloseVoice(Memory& memory, Registers& regs) {
    const U32 voice = regs[0], effect = memory.Read(voice + 0xac).value_or(0);
    const bool notebook_sound =
        effect == 0x010007d7 || effect == 0x01000775 || effect == 0x01000774;
    // A bumper handoff plays WIN_OPEN. The inventory and Gear close paths
    // enter PlayEffect from these two sites only after accepting the exit.
    const auto caller = memory.Read(regs[13] + 0x3c);
    const bool pause_switch =
        effect == 0x0100076c && (caller == AfterPageUpdate + 4 || caller == 0x5a5824);
    if (regs[6] == CloseEffect &&
        (pause_switch || (caller == AfterPageUpdate + 4 && AssignmentSoundOnExit(memory, effect)) ||
         (notebook_sound && NotebookExit(memory)))) {
        regs[2] = voice;
        regs[15] = 0x19800c; // native Stop(voice, 0), then continue starting the close cue
    } else {
        regs[0] = effect; // displaced LDR r0,[r0,#0xac]
    }
}

// Check the StartSound frame, ReadSeqSoundInfo and the downstream track
// allocation before replacing the NOP between the result check and its branch.
template <class Memory>
bool SequenceCodeMatches(Memory& memory) {
    constexpr std::pair<U32, U32> signature[] = {
        {0x5d1f70, 0xe59d70e0}, {0x5d21a4, 0xe5d71004}, {0x5d21a8, 0xe58d1084},
        {0x5d21ac, 0xe5971008}, {0x5d21b0, 0xe58d1080}, {0x5d29f4, 0xe5940004},
        {0x5d29f8, 0xe59d10ac}, {0x5d29fc, 0xe28d2018}, {0x5d2a00, 0xebeeb694},
        {0x5d2a04, 0xe3500000}, {SequenceReady, 0xe320f000}, {0x5d2a0c, 0x0a00002e},
        {0x1995e0, 0xe5840000}, {0x1995e4, 0xe5950008}, {0x1995e8, 0xe5840014},
        {0x5d357c, 0xe59a0014}, {0x5d3580, 0xe58d0084}, {0x5d391c, 0xe59d2084},
    };
    for (auto [pc, word] : signature)
        if (memory.Read(pc) != word)
            return false;
    return true;
}

template <class Memory, class Registers>
void FilterSaveChime(Memory& memory, const Registers& regs) {
    const U32 sp = regs[13];
    if (!regs[0] || !Pointer(sp, 0xe4) || memory.Read(sp + 0xac) != QuestClear ||
        memory.Read(sp + 0x80) != SaveChimeTick || memory.Read(sp + 0x84) != 1)
        return;
    const U32 options = memory.Read(sp + 0xe0).value_or(0);
    if (!Pointer(options, 0x40) || memory.Read(options + 0x3c) != RewindSaveCaller)
        return;

    // Seeking past the stamp leaves a second hit two ticks into the chime.
    // Keep setup (0) and voices (2–4) in this launch's local sequence info.
    constexpr U32 QuestClearLabel = 0x1519, AllTracks = 0x3f, ChimeTracks = 0x1d;
    const U32 info = sp + 0x18;
    if (memory.Read(info) == QuestClearLabel && memory.Read(info + 0x14) == AllTracks)
        memory.Write(info + 0x14, ChimeTracks);
}

// Both PlayEffect paths have already loaded the handle and finished using their
// three local stack words. StartSound consumes the flagged options synchronously.
template <class Memory, class Registers>
void StartOptionsForCue(Memory& memory, Registers& regs) {
    regs[3] = 0; // displaced MOV r3,#0 (default start options)
    if (regs[6] != CloseEffect && regs[6] != QuestClear)
        return;
    const U32 sp = regs[13];
    if (!Pointer(sp, 0x40))
        return;
    const auto caller = memory.Read(sp + 0x3c);
    U32 tick;
    if (regs[6] == QuestClear) {
        if (caller != RewindSaveCaller)
            return;
        // Skip the notebook stamp and all lead-in. The first chime voice
        // starts after rests of 40, 5 and 2 ticks in JokerSound.
        tick = SaveChimeTick;
    } else {
        // Some menu paths tail-call PlayEffect with their caller's LR.
        if (caller != AfterPageUpdate + 4 && caller != 0x5a5824 && !NotebookExit(memory))
            return;
        tick = 12; // both menu-close tracks rest for twelve ticks
    }

    // Native seek executes the sequence setup before the first audible tick.
    memory.Write(sp, 1);     // enable start offset only
    memory.Write(sp + 4, 1); // StartOffsetType::Tick
    memory.Write(sp + 8, tick);
    regs[3] = sp;
}

template <class Memory>
bool MenuPage(Memory& memory, U32 page) {
    auto v = memory.Read(page);
    if (!v)
        return false;
    return *v == MenuPageSwitch::ItemsVtable || *v == MenuPageSwitch::MasksVtable ||
           *v == MenuPageSwitch::GearVtable || *v == MenuPageSwitch::MapVtable;
}

struct CloseCue {
    U32 page = 0, gameplay = 0;

    template <class Memory>
    bool AlreadyPlayed(Memory& memory, U32 ctx) const {
        return page && ctx == GuestAddress::ScreenContext && memory.Read(ctx + 8) == page &&
               memory.Read(ctx + 12) == gameplay;
    }

    // At return from the page's Update the game has accepted the destination.
    // Nested Back actions and rejected input never create this transition.
    template <class Memory, class Registers>
    void AfterUpdate(Memory& memory, Registers& regs) {
        const U32 ctx = regs[4];
        if (AlreadyPlayed(memory, ctx))
            return;
        *this = {};
        if (ctx != GuestAddress::ScreenContext)
            return;
        const U32 next = memory.Read(ctx + 12).value_or(0);
        if (!next && MenuPage(memory, memory.Read(ctx + 8).value_or(0))) {
            const auto cue = PauseQuit::prompt.TakeCue();
            if (cue != PauseQuit::Cue::Silent) {
                regs[0] = static_cast<U32>(cue);
                regs[14] = AfterPageUpdate + 4;
                regs[15] = PlayEffect;
            }
            return;
        }
        if (!next || memory.Read(GuestAddress::GameplayPagePointer) != next ||
            (memory.Read(ctx + 16).value_or(0) & 0xffff) != 0x101)
            return;
        const U32 current = memory.Read(ctx + 8).value_or(0);
        if (!Pointer(current, 0x794))
            return;
        const U32 vt = memory.Read(current).value_or(0);
        using namespace MenuPageSwitch;
        if (!((vt == ItemsVtable && memory.Read(0x656b10) == current) ||
              (vt == MasksVtable && memory.Read(0x656b18) == current) ||
              (vt == MapVtable && memory.Read(0x656b14) == current &&
               Byte(memory, current + 0x78e) == 0)))
            return;
        // Gear already calls PlayEffect in its B handler, before requesting play.
        page = current;
        gameplay = next;
        regs[0] = CloseEffect;
        regs[14] = AfterPageUpdate + 4;
        regs[15] = PlayEffect;
    }

    template <class Memory, class Registers>
    void InventoryCall(Memory& memory, Registers& regs) const {
        regs[14] = InventoryCloseCall + 4;
        regs[15] =
            (regs[0] == CloseEffect && AlreadyPlayed(memory, regs[5])) ? regs[14] : PlayEffect;
    }
};

template <class Memory>
bool AllowRepeat(Memory& memory, U32 ctx, U32 request, U32 sp = 0) {
    if (request != Request ||
        memory.Read(request + 4) != static_cast<U32>(NameKeyboard::Cue::PageSwitch))
        return false;
    // WIN_OPEN also plays outside the keyboard. Match both saved return addresses:
    // the duplicate callback pushes 0x10 bytes above PlayEffect's 0x40-byte frame.
    if (Pointer(sp, 0x50) && memory.Read(sp + 0x0c) == 0x198234 &&
        memory.Read(sp + 0x10 + 0x3c) == NativeMenuRate::FileInputResume)
        return true;
    if (!Pointer(ctx, 0x14))
        return false;
    auto current = memory.Read(ctx + 8), next = memory.Read(ctx + 12);
    // Only handoffs within these menu pages, or their settled open state.
    return current && MenuPage(memory, *current) && next && (!*next || MenuPage(memory, *next));
}

template <class Memory>
void Store(Memory& memory, U32 ctx, U32 address, U32 value, U32 sp = 0) {
    if (AllowRepeat(memory, ctx, address, sp))
        return;
    // Replay STRB, retaining the adjacent request fields.
    auto word = memory.Read(address & ~3u);
    if (!word)
        return;
    const unsigned shift = (address & 3) * 8;
    memory.Write(address & ~3u, (*word & ~(255u << shift)) | ((value & 255) << shift));
}
}
