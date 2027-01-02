// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <atomic>
#include "mm3d/classic_fairy_text.h"
#include "mm3d/guest_addresses.h"
#include "mm3d/guest_layout.h"
#include "mm3d/ui_layout.h"

namespace MM3D::ClassicFairies {

// The UI requests a mode. The game thread applies it at a safe magic update.
inline std::atomic_bool enabled{false};
enum class Status { Waiting, Available, Pending, Unsupported };
inline std::atomic<Status> status{Status::Waiting};
inline std::atomic_bool active{false};
// These bytes keep their 3DS meanings in memory and on disk. Only reads
// that control gameplay and presentation see the alternate rewards.
inline constexpr U32 Common = GuestAddress::ActiveSave, Magic = GuestAddress::WoodfallFairyReward,
                     Spin = Common + 0x1267;
inline constexpr U32 FirstSVC = 0xfffab0;
enum class Action { Update, MagicRead, SpinRead, FountainTarget };

struct Site {
    U32 pc, word, next;
    Action action;
};

// Keep both original grant instructions and the completion tests used by
// fountains, maps and quest events. Only gameplay reads trade their meaning.
inline constexpr Site Sites[]{
    {0x1710a8, 0xe5db0146, 0xe3500000, Action::Update},    // magic state machine
    {0x171120, 0xe5db0147, 0xe3a01008, Action::MagicRead}, // initialise capacity
    {0x170e5c, 0xe5d03147, 0xe3a00030, Action::MagicRead},
    {0x1cfca4, 0xe5d23147, 0xe1d028fe, Action::MagicRead}, // cost preview
    {0x1e6e9c, 0xe5db2147, 0xe1d608bc, Action::MagicRead},
    {0x26dfd4, 0xe5d40147, 0xe1d618bc, Action::MagicRead}, // fountain healing
    {0x2cefc8, 0xe5d60147, 0xe2861c36, Action::MagicRead},
    {0x3be2f0, 0xe5d00147, 0xe1d818bc, Action::MagicRead},
    {0x425ed4, 0xe5d00147, 0xe59f2070, Action::MagicRead},
    {0x59afb0, 0xe5d52147, 0xe5d431ea, Action::MagicRead}, // vanilla meter
    {0x59afdc, 0xe5d50147, 0xe3500000, Action::MagicRead},
    {0x7d2530, 0xe5d53147, 0xe2855dda, Action::MagicRead}, // Restoration HUD
    {0x1f49e8, 0xe5d00267, 0xe3100002, Action::SpinRead},
    {0x2273d4, 0xe5d00267, 0xe3100002, Action::SpinRead},
    {0x22bd10, 0xe5d00267, 0xe3100002, Action::SpinRead},
    {0x2316b8, 0xe5d00267, 0xe3100002, Action::SpinRead},
    {0x45b2d0, 0xe5d32267, 0xe3a00003, Action::SpinRead},
    {0x26df58, 0xe3a01060, 0xe5c48147, Action::FountainTarget},
};

inline U32 Instruction(U32 pc, U32 word) {
    for (U32 i = 0; i < std::size(Sites); ++i)
        if (pc == Sites[i].pc && word == Sites[i].word)
            return 0xef000000 | (FirstSVC + i);
    return word;
}

template <class Memory>
bool CodeMatches(Memory& memory) {
    // A lazy JIT may already have replaced another site with its own SVC.
    for (const auto& s : Sites) {
        const auto word = memory.Read(s.pc);
        if ((word != s.word && word != Instruction(s.pc, s.word)) ||
            memory.Read(s.pc + 4) != s.next)
            return false;
    }
    const auto writer = memory.Read(0x18da54); // ClassicSaving writer entry, site 2
    return memory.Read(0x3cd7bc) == 0xe5d80267 && memory.Read(0x3cd7ec) == 0xe5d70147 &&
           memory.Read(0x3becd8) == 0xe5c01267 && (writer == 0xe1a04000 || writer == 0xeffffa62);
}

template <class Memory>
std::optional<U32> Byte(Memory& memory, U32 a) {
    if (auto v = memory.Read(a & ~3u))
        return (*v >> ((a & 3) * 8)) & 255;
    return {};
}

template <class Memory>
U32 MagicLevel(Memory& memory, U32 native) {
    if (active.load(std::memory_order_relaxed)) {
        if (auto flags = Byte(memory, Spin))
            return (*flags >> 1) & 1;
    }
    return native;
}

constexpr unsigned Capacity(unsigned level) {
    return level ? 96 : 48;
}

struct Hook {
    Text text;
    U32 archive = 0;
    bool available = false;
    bool refresh_meter = false;

    void DisableUnsupported() {
        available = false;
        if (active.exchange(false))
            refresh_meter = true;
        status = Status::Unsupported;
    }

    template <class Memory>
    void Message(Memory& memory, U32 owner) {
        if (!Pointer(owner, 20))
            return;
        const auto start = memory.Read(owner + 4).value_or(0);
        if (!Pointer(start, 16) || memory.Read(start) != 0x47534d47 ||
            memory.Read(start + 8).value_or(0) < 1000 || memory.Read(owner + 16) != 20)
            return;
        if (archive == start && (available || text.self == owner)) {
            text.self = owner;
            return;
        }
        archive = start;
        text = {};
        text.self = owner;
        available = CodeMatches(memory) && text.Bind(memory, owner);
        if (available && active)
            available = text.Select(memory, true);
        if (!available) {
            DisableUnsupported();
            return;
        }
        status = Status::Available;
    }

    // Avoid switching during a grant, a spell, a sword charge or a scene transition.
    template <class Memory>
    bool SafeToSwitch(Memory& memory) const {
        constexpr U32 FountainScene = 0x26;
        constexpr U32 SwordButton = 0x02;
        const auto context = memory.Read(GuestAddress::UiContextPointer).value_or(0);
        if (!Pointer(context, 0x170))
            return false;
        const auto play = memory.Read(context + UiField::Game).value_or(0);
        if (!Pointer(play, PlayField::Player + 4) ||
            (memory.Read(play + PlayField::StateWord).value_or(0) & 65535) != GameplayState ||
            (memory.Read(play + PlayField::SceneWord).value_or(FountainScene) & 65535) ==
                FountainScene ||
            (memory.Read(play + PlayField::PauseWord).value_or(~0u) & 3))
            return false;
        const auto player = memory.Read(play + PlayField::Player).value_or(0);
        return Pointer(player, LinkField::Flags2 + 4) &&
               !(memory.Read(player + LinkField::Flags1).value_or(~0u) & 0x30820081) &&
               !(memory.Read(Common + 0x3684).value_or(~0u)) &&
               !(memory.Read(GuestAddress::HeldButtons).value_or(~0u) & SwordButton);
    }

    template <class Memory>
    void Update(Memory& memory, bool unlocked) {
        const bool desired = enabled.load(std::memory_order_relaxed);

        if (available && desired != active) {
            if (!SafeToSwitch(memory)) {
                status = Status::Pending;
            } else if (text.Select(memory, desired)) {
                active = desired;
                status = Status::Available;
                refresh_meter = true;
            } else {
                DisableUnsupported();
            }
        } else if (available && status == Status::Pending) {
            status = Status::Available;
        }
        if (unlocked && (refresh_meter || active))
            RefreshMeter(memory);
    }

    template <class Memory>
    void RefreshMeter(Memory& memory) {
        const auto data = memory.Read(Common + 0x13c), upgrade = Byte(memory, Magic),
                   flags = Byte(memory, Spin);
        if (!data || !upgrade || *upgrade > 1 || !flags)
            return;
        const U32 level = active ? ((*flags >> 1) & 1) : *upgrade;
        const U32 size = (*data >> 16) & 255, amount = *data >> 24;
        // A new Snowhead reward sets the spin bit early in its cutscene.
        // Reuse the native size animation, which runs when size is zero.
        // Its next instructions take the fill target from the current amount.
        if (size && size != 1 + level && memory.Read(Common + 0x3684) != 0u)
            return;
        refresh_meter = false;
        if ((size == 1 + level || !size) && amount <= Capacity(level))
            return;
        memory.Write(Common + 0x13c, (*data & 0xffff) | (std::min(amount, Capacity(level)) << 24));
    }

    template <class Memory, class Registers>
    void Handle(Memory& memory, Registers& regs, unsigned index) {
        const auto& site = Sites[index];
        if (site.action == Action::FountainTarget) {
            regs[1] = Capacity(MagicLevel(memory, 1));
            return;
        }

        // Replay the displaced LDRB, including all unrelated event bits.
        const U32 address = regs[(site.word >> 16) & 15] + (site.word & 4095);
        auto& result = regs[(site.word >> 12) & 15];
        result = Byte(memory, address).value_or(0);
        if (site.action == Action::Update && address == Magic - 1) {
            Update(memory, result != 0);
        } else if (site.action == Action::MagicRead && address == Magic) {
            result = MagicLevel(memory, result);
        } else if (site.action == Action::SpinRead && address == Spin && active) {
            if (auto v = Byte(memory, Magic))
                result = (result & ~2u) | ((*v & 1) << 1);
        }
    }
};
} // namespace MM3D::ClassicFairies
