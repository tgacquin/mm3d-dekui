// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <atomic>
#include <cstdint>

namespace MM3D::TreasureChestShop {

using U32 = std::uint32_t;
inline std::atomic_bool enabled{false};

constexpr U32 NormalSeconds = 45, HardSeconds = NormalSeconds - 10;
// The shop loads the duration just before StartTimer(4, seconds).
// Other games reuse slot 4 and the timer routine.
constexpr U32 DurationPC = 0x336a8c, DurationWord = 0xe3a0102d; // MOV r1, #45
constexpr U32 SVC = 0xfff927;

constexpr U32 Instruction(U32 pc, U32 word) {
    return pc == DurationPC && word == DurationWord ? 0xef000000 | SVC : word;
}

template <class Memory>
bool CodeMatches(Memory& memory) {
    return memory.Read(DurationPC - 4) == 0xaafffff9 && memory.Read(DurationPC) == DurationWord &&
           memory.Read(DurationPC + 4) == 0xe3a00004 && memory.Read(DurationPC + 8) == 0xeb020505;
}

template <class Registers>
void Handle(Registers& regs) {
    regs[1] = enabled.load() ? HardSeconds : NormalSeconds;
}
} // namespace MM3D::TreasureChestShop
