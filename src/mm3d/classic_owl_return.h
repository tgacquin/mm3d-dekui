// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/guest_addresses.h"
#include "mm3d/guest_layout.h"
#include "mm3d/single_screen_text.h"
#include <array>
#include <bit>
#include <cmath>
#include "mm3d/ui_layout.h"

namespace MM3D::ClassicSaving {

// Player's first normal standing update after the entrance animation, before
// that update can process walking. Use native conversation setup/cleanup; do
// not pause the world or borrow the statue's save/choice actor state machine.
struct OwlReturn {
    using U32 = std::uint32_t;
    U32 player = 0, play = 0, old_message = 0, target = 0;
    bool focus_sound_pending = false;

    template <class Memory>
    static U32 FindOwl(Memory& memory, U32 context, U32 link) {
        U32 best = 0;
        float distance = 400.f * 400.f;
        auto x = memory.Read(link + LinkField::Position), z = memory.Read(link + 0x2c);
        if (!x || !z)
            return 0;
        U32 actor = memory.Read(context + PlayField::Items).value_or(0); // Item actor list (type 7).
        for (unsigned n = 0; actor && n < 256; ++n) {
            if (!SingleScreenText::Pointer(actor, 0x290) || (actor & 3))
                break;
            const auto id = memory.Read(actor), params = memory.Read(actor + 0x1c);
            if (id && (*id & 0xffff) == 0x1b2 && params && memory.Read(actor + 0x268) == 0x58d8d4) {
                auto ax = memory.Read(actor + 0x24), az = memory.Read(actor + 0x2c);
                if (ax && az) {
                    const float dx = std::bit_cast<float>(*ax) - std::bit_cast<float>(*x);
                    const float dz = std::bit_cast<float>(*az) - std::bit_cast<float>(*z);
                    const float d = dx * dx + dz * dz;
                    if (std::isfinite(d) && d < distance) {
                        best = actor;
                        distance = d;
                    }
                }
            }
            actor = memory.Read(actor + ActorField::Next).value_or(0);
        }
        return best;
    }

    template <class Memory, class Registers>
    bool Enter(Memory& memory, Registers& regs) {
        regs[4] = regs[0]; // Displaced MOV after PUSH {r4-r11,lr}.
        if (!ResumeNoticeArmed())
            return false;
        const U32 link = regs[0], context = regs[1];
        if (!SingleScreenText::Pointer(link, 0x13000) ||
            !SingleScreenText::Pointer(context, 0x10000) || (link & 3) || (context & 3) || memory.Read(context + PlayField::Player) != link ||
            memory.Read(link + LinkField::Action) != LinkAction::Idle)
            return false;
        const auto state = memory.Read(context + PlayField::StateWord),
                   message = memory.Read(link + LinkField::MessageWord);
        const auto window = memory.Read(GuestAddress::MessageWindowPointer);
        if (!state || (*state & 0xffff) != GameplayState || !message || !window ||
            !SingleScreenText::Pointer(*window, 0xa34) ||
            memory.Read(*window + MessageField::Phase) != 0 ||
            !memory.Read(link + LinkField::InteractionActor))
            return false;
        const U32 owl = FindOwl(memory, context, link);
        if (!owl)
            return false;
        std::array<U32, 9> saved{};
        for (unsigned i = 0; i < saved.size(); ++i) {
            auto value = memory.Read(regs[13] + i * 4);
            if (!value)
                return false;
            saved[i] = *value;
        }

        // Preflight the exact supported-language payload before entering a conversation.
        // An unsupported resource must never fall back to a Yes/No save prompt.
        resume_text_active = true;
        if (!SingleScreenText::Apply(memory, 0x6b3738, 0xc01)) {
            resume_text_active = false;
            resume_notice = false;
            return false;
        }
        player = link;
        play = context;
        old_message = *message >> 16;
        target = owl;
        focus_sound_pending = true;
        memory.Write(link + LinkField::MessageWord, (*message & 0xffff) | (0xc01u << 16));
        memory.Write(link + LinkField::InteractionActor, owl);
        resume_notice = false;
        // Balance the idle prologue and tail-call the verified conversation
        // initializer. It opens the message, installs 0x22d06c and locks input.
        // Owl talking/activation flags are untouched, so no save is offered.
        for (unsigned i = 0; i < 8; ++i)
            regs[4 + i] = saved[i];
        regs[14] = saved[8];
        regs[13] += 36;
        regs[0] = context;
        regs[1] = link;
        regs[15] = 0x224f14;
        return true;
    }

    template <class Memory, class Registers>
    bool SuppressFocusSound(Memory& memory, const Registers& regs) {
        // Traced camera attention-urgency cue at 0x18b5e4. r6 is Camera,
        // whose +0xa0 points to Play. Suppress only this return's first cue.
        if (!focus_sound_pending || !player || regs[0] != 0x010007a3 ||
            !SingleScreenText::Pointer(regs[6], 0xa4) || memory.Read(regs[6] + 0xa0) != play ||
            memory.Read(player + LinkField::InteractionActor) != target ||
            memory.Read(player + LinkField::Action) != LinkAction::Conversation)
            return false;
        focus_sound_pending = false;
        return true;
    }

    template <class Memory>
    bool HideFocusBars(Memory& memory) const {
        // Draw-only override: leave the native camera and bar animation intact.
        // The entrance can draw bars BEFORE Enter intercepts the first idle
        // update. Cover the verified pending resume as well as its dialogue.
        // Once Enter owns the notice, its lifetime is authoritative. Native
        // camera/actor state changes during the first message update; using
        // those transient fields as extra guards lets one bar frame escape.
        // Finish and new-load reset end this scope explicitly.
        if (player && resume_text_active)
            return true;
        if (!ResumeNoticeArmed())
            return false;
        const auto context = memory.Read(GuestAddress::UiContextPointer);
        if (!context || !SingleScreenText::Pointer(*context, 0x170))
            return false;
        const auto current = memory.Read(*context + UiField::Game);
        if (!current || !SingleScreenText::Pointer(*current, 0x10000))
            return false;
        const auto state = memory.Read(*current + PlayField::StateWord),
                   link = memory.Read(*current + PlayField::Player);
        if (!state || (*state & 0xffff) != GameplayState || !link ||
            !SingleScreenText::Pointer(*link, 0x13000))
            return false;
        return true;
    }

    template <class Memory, class Registers>
    bool Finish(Memory& memory, const Registers& regs) {
        if (!player || regs[4] != player || regs[6] != play || regs[0] != 2)
            return false;
        // Native conversation handler now releases input/camera normally.
        const auto message = memory.Read(player + LinkField::MessageWord);
        if (message)
            memory.Write(player + LinkField::MessageWord, (*message & 0xffff) | (old_message << 16));
        player = play = old_message = target = 0;
        focus_sound_pending = false;
        resume_text_active = false;
        return true;
    }
};
}
