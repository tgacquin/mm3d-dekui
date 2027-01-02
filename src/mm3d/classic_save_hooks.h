// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/classic_saving.h"
#include "mm3d/rewind_save_popup.h"
#include "mm3d/guest_addresses.h"
#include "mm3d/guest_layout.h"
#include "mm3d/mask_inventory.h"
#include "mm3d/repeat_chests.h"
#include "mm3d/owl_sword.h"
#include "mm3d/classic_owl_presentation.h"
#include "mm3d/classic_owl_return.h"
#include <array>
#include <optional>
#include <vector>

namespace MM3D::ClassicSaving {

using U32 = std::uint32_t;
constexpr U32 FirstSVC = 0xfffa60;
constexpr std::array<std::array<U32, 2>, 20> Sites{{
    {RewindPopup::UpdateSite, 0xe5903180}, {0x7d1b2c, 0xe5943180}, {0x18da54, 0xe1a04000},
    {0x18ad74, 0xe5900008}, {0x18adc0, 0xe1d401b0}, {0x3a8ef0, 0xe3a0100a},
    {0x48e9f4, 0xe59f1014}, {0x346b48, 0xe59f41bc}, {0x346b28, 0xe1a00005},
    {0x4bfd74, 0xe2841f83}, {0x1d85bc, 0xe1a04000}, {0x607504, 0xe5c02058},
    {0x4bfc38, 0xebf43c79}, {0x4bfcd8, 0xebf43c51}, {0x1d8568, 0xe5d40053},
    {0x577ac8, 0xe59f10a4}, // Newly activated owl: immediate save prompt.
    {0x22d0b0, 0xe2847801}, // Player conversation: after native message-state query.
    {0x1fcb38, 0xe1a04000}, // First normal player idle update, before input.
    {0x18b5e4, 0xeb01d43e}, // Camera attention-urgency cue on resume.
    {0x173af4, 0xe1d040d1}, // Letterbox draw: signed top/bottom bar height.
}};
static_assert(FirstSVC + Sites.size() <= RepeatChests::OfferSVC);
constexpr std::array<std::array<U32, 3>, 22>
    Signatures{
        {
            {0x3a8ee0, 0x38, 0x0d1a3966}, // Day timer dispatch and native state pointer.
            {0x3a9170, 0x04, 0x2e2d0b5c},
            {0x7d0cd8, 0x0c, 0xcb99ff72}, // Restoration context and going_back_in_time byte.
            {0x7d3574, 0x10, 0xce414502},
            {0x7d1a74, 0x158, 0x4fa326fc},
            {0x18da50, 0xc0, 0x86013a03},
            {0x18ad44, 0x9c, 0x4c40bdbb},
            {0x346ab0, 0xa0, 0x6bdfc5d2},
            {0x4bfcbc, 0xbc, 0x04fde24f},
            {0x48e9d4, 0x3c, 0x85437f9b},
            {0x4bfd74, 0x4c, 0xe653bc8e},
            {0x1d85b8, 0x10, 0xb4acd546},
            {0x6074f8, 0x14, 0x2739aabe},
            {0x4bfc30, 0x14, 0x4ee9e833},
            {0x1d8558, 0x28, 0x1e79d148},
            {0x577a8c, 0xfc, 0xe7c88f80},
    {LinkAction::Conversation, 0xcc, 0xd51e15d0}, // Native conversation finished branch and cleanup.
    {LinkAction::Idle, 0x40, 0x795ab2ea},
    {0x224f14, 0x74, 0xb6704265},
            {0x18b31c, 0x14, 0xf0d9bea3},
            {0x18b598, 0x84, 0x1bf7af83},
            {0x173ad0, 0x160, 0xe70bc6c9},
        }};

inline U32 Instruction(U32 pc, U32 word) {
    for (unsigned i = 0; i < Sites.size(); ++i)
        if (pc == Sites[i][0] && word == Sites[i][1])
            return 0xef000000 | (FirstSVC + i);
    return word;
}

// The JIT patches sites lazily, so later signature checks must see the
// original guest instruction even after an earlier site has become an SVC.
// Without this normalization only the first hook in the first signature range
// could install; the native writer hooks would then be skipped.
inline U32 OriginalInstruction(U32 pc, U32 word) {
    for (unsigned i = 0; i < Sites.size(); ++i) {
        if (pc == Sites[i][0] && word == (0xef000000 | (FirstSVC + i)))
            return Sites[i][1];
    }
    return word;
}

template <class Memory>
bool CodeMatches(Memory& memory) {
    for (auto s : Signatures) {
        U32 hash = 2166136261;
        for (U32 n = 0; n < s[1]; n += 4) {
            auto w = memory.Read(s[0] + n);
            if (!w)
                return false;
            const U32 original = OriginalInstruction(s[0] + n, *w);
            for (unsigned b = 0; b < 4; ++b)
                hash = (hash ^ ((original >> (8 * b)) & 255)) * 16777619;
        }
        if (hash != s[2])
            return false;
    }
    return true;
}

struct Hook {
    RewindPopup popup;
    OwlPresentation presentation;
    RewardHistory rewards;
    U32 cycle = 0, writer = 0, quit = 0, pending_quit = 0;
    U32 pending_actor = 0;
    U32 quiet_owl = 0, quiet_play = 0, quiet_player = 0;
    unsigned pending_frames = 0;
    unsigned slot = 3;
    Kind kind = Kind::None;
    bool native_success = false, cycle_committed = false, load_success = false;
    OwlReturn returning;

    struct CycleDraw {
        U32 address = 0, flags = 0;
    };

    std::vector<CycleDraw> cycle_draws;

    template <class Memory>
    void BeginCycleDraw(Memory& memory, U32 layout) {
        cycle_draws.emplace_back();
        if (!cycle || (!enabled && popup.owner != cycle))
            return;
        // The verified SotSave callback captures this instance. Live traces show
        // its native lifecycle remains Initialising (0x0a01) during the write.
        // Accept Initialising/Running, but never Changing or another state type.
        const auto state = memory.Read(cycle + 0x13c);
        if (!state || ((*state & 0xffff) != 0x0a01 && (*state & 0xffff) != 0x0a02))
            return;
        const auto status = memory.Read(cycle + 0x180), window = memory.Read(cycle + 0x174);
        // StateEnding::message_window belongs to this Song-of-Time save.
        // Hide only its draw during snapshot/write/wait; never freeze updates.
        if (!status || *status < 7 || *status > 9 || !window || !*window ||
            (layout != *window && memory.Read(*window + 0x358) != layout))
            return;
        const U32 at = layout + 8 + 0xd4;
        if (auto flags = memory.Read(at)) {
            cycle_draws.back() = {at, *flags};
            memory.Write(at, *flags & ~1u);
        }
    }

    template <class Memory>
    void EndCycleDraw(Memory& memory) {
        if (cycle_draws.empty())
            return;
        const auto draw = cycle_draws.back();
        cycle_draws.pop_back();
        if (draw.address)
            memory.Write(draw.address, draw.flags);
    }

    template <class Memory>
    static unsigned Slot(Memory& memory) {
        auto n = memory.Read(0x7887f0);
        return n && (*n & 0xffff) < 3 ? (*n & 0xffff) : 3;
    }

    template <class Memory>
    static bool State(Memory& memory, U32 ptr, unsigned type) {
        if (!ptr || (ptr & 3) || ptr > 0xfffffe6c)
            return false;
        auto s = memory.Read(ptr + 0x13c);
        return s && (*s & 0xffff) == (type << 8 | 2);
    }

    template <class Memory>
    void Quit(Memory& memory, U32 ctx) {
        if (enabled)
            RequestTitle(memory, ctx);
        quit = 0;
    }

    template <class Memory, class Registers>
    void CycleUpdate(Memory& memory, Registers& regs, U32* delta) {
        // Guest popup calls clobber r0, but Calc keeps this in r4 throughout.
        const U32 ctx = popup.owner ? regs[4] : regs[0];
        const U32 status = memory.Read(ctx + 0x180).value_or(0);
        regs[3] = status;
        if (popup.owner && popup.owner != ctx)
            popup = {};
        if (status == 4 && !popup.owner) {
            // The cycle advances once, even when the player chooses No.
            rewards.NextCycle();
            cycle_committed = false;
            if (delta && ctx == regs[4] && RewindPopup::Supported(memory)) {
                popup.owner = ctx;
                popup.classic = enabled;
            }
        }
        if (popup.owner && delta) {
            using Action = RewindPopup::Action;
            switch (popup.Update(memory, regs, *delta, status, cycle_committed)) {
            case Action::GuestCall:
                return;
            case Action::Wait:
                regs[15] = 0x7d1a9c; // Calc epilogue, leave the writer alone.
                return;
            case Action::Write:
                if (status != 4)
                    return; // Continue polling the existing native save.
                break;
            case Action::Fallback:
                // No custom layout available. Restore the original arguments
                // and let Restoration handle the question or the verified result.
                regs[0] = ctx;
                popup = {};
                if (status != 9 || cycle_committed)
                    break;
                [[fallthrough]];
            case Action::Dawn:
                popup = {};
                cycle = 0;
                cycle_committed = false;
                regs[15] = 0x7d1b40; // Restoration's ChangeState(DayTelop) tail.
                return;
            }
        }
        if (status == 4 && (popup.owner || enabled)) {
            cycle = ctx;
            memory.Write(ctx + 0x180, 7); // StateEnding snapshot, then writer
            memory.Write(ctx + 0x188, 0);
            regs[3] = 7;
        }
    }

    template <class Memory, class Registers, class Service>
    void Handle(Memory& memory, Registers& regs, unsigned site, Service& service,
                U32* delta = nullptr) {
        switch (site) {
        case 0:
            CycleUpdate(memory, regs, delta);
            break;
        case 1: {
            auto state = memory.Read(regs[4] + 0x180);
            regs[3] = state.value_or(0);
            // Original MessageWindow fallback when popup setup failed.
            if (cycle == regs[4] && regs[3] >= 10) {
                cycle = 0;
                cycle_committed = false;
            }
            break;
        }
        case 2:
            presentation.Reset(memory);
            regs[4] = regs[0];
            writer = regs[0];
            native_success = false;
            kind = Kind::None;
            quit = 0;
            slot = Slot(memory);
            if ((popup.owner && writer == popup.owner + 0x148 ? popup.classic : enabled.load()) &&
                slot < 3) {
                // The link register is not stable across JIT block exits (and
                // differs between ARM/Thumb callers), so classify by the
                // native save-buffer identity and owning game state instead.
                if (cycle && writer == cycle + 0x148)
                    kind = Kind::Cycle;
                else if (writer >= 0x3bec)
                    kind = Kind::Owl;
                if (kind != Kind::None && !service.Begin(slot, kind))
                    kind = Kind::None;
                if (kind == Kind::Owl)
                    presentation.Confirm(memory, writer - 0x3bec);
            }
            break;
        case 3: {
            // Capture the result BEFORE the native error handler can touch it.
            const auto result = memory.Read(regs[0] + 8);
            regs[0] = result.value_or(0);
            const bool success = result && (*result & 0x80000000u) == 0;
            if (regs[4] == writer)
                native_success = success;
            // The copy dialog polls this writer at 0x5b7fc4. The poller's
            // PUSH {r4,r5,r6,lr} preserves the file-select owner and caller.
            if (success && memory.Read(regs[13] + 12) == 0x5b7fc8u &&
                memory.Read(0x5b7fc4) == 0xebef4b5eu) {
                const auto owner = memory.Read(regs[13]);
                if (owner && *owner && memory.Read(*owner) == 0x63a550u) {
                    const auto source = memory.Read(*owner + 0x5c0),
                               destination = memory.Read(*owner + 0x5c8);
                    if (source && destination && *source < 3 && *destination < 3 &&
                        *source != *destination)
                        service.Copy(*source, *destination);
                }
            }
            break;
        }
        case 4:
            regs[0] = memory.Read(regs[4] + 0x10).value_or(0) & 0xffff;
            if (regs[0] == 0 && regs[4] == writer && writer != 0) {
                // Normal saves also carry reward history. A metadata failure
                // must never cancel a native save or change classic behavior.
                if (native_success && slot < 3 && slot == rewards.slot)
                    service.SaveRewards(rewards);
                if (popup.owner && writer == popup.owner + 0x148 && !popup.classic)
                    cycle_committed = native_success;
                if (kind == Kind::None) {
                    writer = 0;
                    native_success = false;
                    break;
                }
                if ((enabled || (kind == Kind::Cycle && popup.classic)) && native_success &&
                    service.Finish(slot, kind)) {
                    if (kind == Kind::Cycle)
                        cycle_committed = true;
                    else {
                        quit = writer - 0x3bec;
                        // Arm only after native write and sidecar verification.
                        // The retained confirmation page fades before exit.
                        pending_quit = quit;
                        pending_actor = 0;
                        pending_frames = presentation.window ? 0 : 20;
                    }
                }
                if (!pending_quit)
                    presentation.Reset(memory);
                kind = Kind::None;
                writer = 0;
                native_success = false;
            }
            break;
        case 5: {
            // DayTimer also runs on ordinary day transitions. Only promote
            // reward history on an actual rewind, just like the save state.
            if (!enabled && !restoration_save_prompt && regs[3] == regs[4] + 0x10c &&
                regs[1] == 0x15d82c && memory.Read(regs[3]) && memory.Read(regs[3] + 4)) {
                constexpr U32 context_flags = 0x7f65ac;
                const auto flags = memory.Read(context_flags);
                if (flags && (*flags & 0x100)) {
                    rewards.NextCycle();
                    memory.Write(context_flags, *flags & ~0x100u);
                }

                // Replay MM3D's native DayTelop dispatch. Skip Restoration's
                // following STR so no save state or writer is ever started.
                regs[2] = 0x390;
                memory.Write(regs[3], regs[1]);
                memory.Write(regs[3] + 4, regs[2]);
                regs[15] = Sites[5][0] + 8;
            } else {
                regs[1] = 10; // Displaced MOV for the prompt or Classic autosave.
            }
            break;
        }
        case 6: // Alternate statue completion retains its native behavior.
            regs[1] = memory.Read(0x48ea10).value_or(0);
            break;
        case 7: {
            // Actual file load, after native read and CommonData copy; not preview.
            regs[4] = memory.Read(0x346d0c).value_or(0);
            if (load_success) {
                load_success = false;
                if (regs[4] != GuestAddress::ActiveSave)
                    break;
                // Read before a classic owl resume restores the permanent file.
                rewards = service.LoadRewards(Slot(memory));
                service.PrefetchPictograph(regs[4]);
                if (enabled) {
                    std::vector<std::uint8_t> bytes;
                    bytes.reserve(0x13618);
                    for (U32 n = 0; n < 0x13618; n += 4) {
                        auto w = memory.Read(regs[4] + n);
                        if (!w) {
                            bytes.clear();
                            break;
                        }
                        for (unsigned b = 0; b < 4; ++b)
                            bytes.push_back((*w >> (b * 8)) & 255);
                    }
                    if (bytes.size() == 0x13618)
                        service.Load(Slot(memory), bytes);
                }

                // Classic resume must compare the original bytes before any repair.
                MaskInventory::RepairLegacyOrder(memory);
            }
            break;
        }
        case 8: {
            resume_notice = false;
            resume_text_active = false;
            returning = {};
            regs[0] = regs[5];
            const auto result = memory.Read(regs[5] + 8);
            load_success = result && ((*result & 0x80000000) == 0);
            break;
        }
        case 9: // Replay ADD r1,r4,#0x20c; keep the confirmed page through black.
            regs[1] = regs[4] + 0x20c;
            if (!enabled) {
                presentation.Reset(memory);
                pending_quit = pending_frames = 0;
                exit_fade = ExitFade::Idle;
                break;
            }
            if (enabled && presentation.context == regs[5]) {
                presentation.Tick(memory);
                // Fifteen 30 Hz updates from Yes, including time spent saving.
                // Fade may run during the write; title exit still requires its
                // verified success. Failure resets the presentation and fade.
                if (presentation.frames >= 15 && exit_fade == ExitFade::Idle)
                    exit_fade = ExitFade::Out;
            }
            if (enabled && pending_quit && pending_quit == regs[5]) {
                if (pending_frames)
                    --pending_frames;
                if (!pending_frames && presentation.window) {
                    if (exit_fade == ExitFade::Black) {
                        const U32 ctx = pending_quit;
                        pending_quit = 0;
                        presentation.Reset(memory, false);
                        Quit(memory, ctx);
                        exit_title_ready = false;
                        exit_fade = ExitFade::In;
                    }
                } else if (!pending_frames) {
                    const U32 ctx = pending_quit;
                    pending_quit = 0;
                    Quit(memory, ctx);
                }
            }
            break;
        case 10:
            // Hook is immediately after PUSH {r4,lr}, before VPUSH. Once
            // confirmed, return without advancing/closing the native text
            // engine. Its draw routine can still render the completed page.
            if (enabled && presentation.window && regs[0] == presentation.window + 0x368) {
                auto saved_r4 = memory.Read(regs[13]), saved_lr = memory.Read(regs[13] + 4);
                if (saved_r4 && saved_lr) {
                    regs[4] = *saved_r4;
                    regs[15] = *saved_lr;
                    regs[13] += 8;
                    break;
                }
            }
            regs[4] = regs[0];
            presentation.Reveal(memory, regs[0]);
            break;
        case 11:
            if (!presentation.Choice(memory, regs[0]))
                OwlPresentation::Byte(memory, regs[0] + 0x58, regs[2]);
            break;
        case 15:
            quiet_owl = quiet_play = quiet_player = 0;
            if (OwlSword::QuietCompletion(memory, regs[4])) {
                // Link is in Player's conversation handler, not its cutscene
                // dispatcher. Remember the exact conversation whose textbox
                // we omit, then let its normal finished path clean up next tick.
                const auto player = memory.Read(regs[6] + PlayField::Player);
                if (player && *player >= 0x100000 && *player <= 0x3ffe0000 && !(*player & 3) &&
                    memory.Read(*player + LinkField::Action) == LinkAction::Conversation &&
                    memory.Read(*player + LinkField::InteractionActor) == regs[4]) {
                    quiet_owl = regs[4];
                    quiet_play = regs[6];
                    quiet_player = *player;
                }
                regs[0] = OwlSword::Idle;
                regs[5] = 0;
                regs[15] = 0x577adc;
                break;
            }
            regs[1] = enabled ? 0xc01 : memory.Read(0x577b74).value_or(0);
            break;
        case 16:
            returning.Finish(memory, regs);
            regs[7] = regs[4] + 0x10000; // Original ADD after Message_GetState.
            if (quiet_player && regs[4] == quiet_player) {
                if (regs[6] == quiet_play && regs[0] == 0 &&
                    memory.Read(quiet_player + LinkField::InteractionActor) == quiet_owl &&
                    memory.Read(quiet_owl + 0x268) == OwlSword::Idle)
                    regs[0] = 2;
                // One local result override, not a global message-state write.
                // Other actors, active textboxes and later A conversations are native.
                quiet_owl = quiet_play = quiet_player = 0;
            }
            break;
        case 19: {
            const U32 height = (memory.Read(regs[0]).value_or(0) >> 8) & 255;
            regs[4] = returning.HideFocusBars(memory)
                          ? 0
                          : (height & 128 ? height | 0xffffff00u : height);
            break;
        }
        case 18:
            regs[14] = Sites[18][0] + 4;
            if (!returning.SuppressFocusSound(memory, regs))
                regs[15] = 0x2006e4; // displaced BL
            break;
        case 17:
            returning.Enter(memory, regs);
            break;
        case 14:
            presentation.FinishReveal(memory, regs[4]);
            regs[0] = OwlPresentation::Byte(memory, regs[4] + 0x53);
            break;
        case 12:
        case 13:
            // Only suppress Saving/Progress saved while the verified classic
            // owl confirmation is retained. Failures use the ordinary UI.
            regs[14] = Sites[site][0] + 4;
            if (enabled && presentation.window && presentation.context == regs[0] &&
                (site == 12 ? kind == Kind::Owl : pending_quit == regs[0])) {
                presentation.Tick(memory);
            } else {
                regs[15] = 0x1cee24; // displaced BL
            }
            break;
        }
    }
};
} // namespace MM3D::ClassicSaving
