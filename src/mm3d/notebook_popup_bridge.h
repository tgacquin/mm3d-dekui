// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/classic_bombers.h"
#include "mm3d/notebook_popups.h"

namespace MM3D::NotebookPopups {

namespace Bomber = MM3D::ClassicBombers;

// These three instructions have exactly one displaced read each. Let the
// restoration do that read first, including its receipt and visibility checks.
// Resolve them at compile time so reordering the original table is harmless.
consteval U SharedSite(U site) {
    for (U i = 0; i < std::size(Bomber::Sites); ++i) {
        const auto& s = Bomber::Sites[i];
        if (s.pc == sites[site].pc && s.word == sites[site].word &&
            s.action == (site == Record ? Bomber::Action::QuestRead : Bomber::Action::ClosePickup))
            return i;
    }
    return ~U{0};
}

constexpr U shared[]{SharedSite(0), SharedSite(1), SharedSite(2)};
static_assert(shared[0] != ~U{0} && shared[1] != ~U{0} && shared[2] != ~U{0});

template <class Memory, class Registers, class FloatRegisters>
void Dispatch(Memory& memory, Registers& regs, FloatRegisters& fp, U site, T now) {
    if (!enabled)
        return;

    struct Guest {
        Memory& m;

        auto Read(U at) {
            return m.Read32OrNullopt(at);
        }

        auto Read8(U at) {
            return m.Read8(at);
        }

        auto Read16(U at) {
            return m.Read16(at);
        }

        void Write8(U at, std::uint8_t v) {
            m.Write8(at, v);
        }

        void Write16(U at, std::uint16_t v) {
            m.Write16(at, v);
        }

        void Write(U at, U v) {
            m.Write32(at, v);
        }
    } guest{memory};

    if (site < std::size(shared))
        Bomber::Handle(guest, regs, fp, shared[site]);
    if (site == ActorClose && Bomber::AwaitingNotebook(guest)) {
        NpcClose::last = {};
        regs[0] = memory.Read32(regs[4] + 0x314);
        return;
    }
    if (site == Rumor && Bomber::AwaitingNotebook(guest)) {
        regs[0] = regs[9]; // displaced MOV, leaving the rumor to the actor
        return;
    }
    Handle(memory, regs, site, now);
}
} // namespace MM3D::NotebookPopups
