// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <atomic>
#include <cstdint>

namespace MM3D::SwordsmanSchool {

using U32 = std::uint32_t;
inline std::atomic_bool enabled{false};

// En_Kendo_Js resets its counter after spawning both expert-course logs.
// Retraction at tick 180 and the next pair at tick 210 stay one second apart.
constexpr U32 PC = 0x49e6bc, Word = 0xe1c497b4, SVC = 0xfff943;
constexpr std::uint16_t SkipTicks = 2 * 30;

template <class Memory>
bool CodeMatches(Memory& memory) {
    return memory.Read(PC) == Word && memory.Read(PC - 8) == 0xeb000065 && // Spawn second log
           memory.Read(PC + 4) == 0xe2800001 &&                            // Advance round
           memory.Read(0x49e74c) == 0xe35000b4 && memory.Read(0x49e640) == 0xe35000d2;
}

template <class Memory, class Registers>
void Handle(Memory& memory, const Registers& regs) {
    // STRH r9, [r4, #116]. Only advance this pair's timer, leaving r9 zero
    // for the host's other flags and the initial course countdown untouched.
    memory.Write16(regs[4] + 116, enabled.load() ? SkipTicks : static_cast<std::uint16_t>(regs[9]));
}
} // namespace MM3D::SwordsmanSchool
