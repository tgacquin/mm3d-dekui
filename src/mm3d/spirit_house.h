// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <atomic>
#include <cstdint>

namespace MM3D::SpiritHouse {

using U32 = std::uint32_t;
inline std::atomic_bool enabled{false};

// Only the first Poe starts the timer. Leave the shared timer routine alone.
constexpr U32 PC = 0x2ea3e0, Word = 0xe3a010b4, SVC = 0xfff926; // MOV r1, #180

constexpr U32 Instruction(U32 pc, U32 word) {
    return pc == PC && word == Word ? 0xef000000 | SVC : word;
}

template <class Memory>
bool CodeMatches(Memory& memory) {
    return memory.Read(PC - 4) == 0x1a000002 && memory.Read(PC) == Word &&
           memory.Read(PC + 4) == 0xe3a00001 && memory.Read(PC + 8) == 0xeb0336b0;
}

template <class Registers>
void Handle(Registers& regs) {
    regs[1] = enabled.load() ? 120 : 180;
}
} // namespace MM3D::SpiritHouse
