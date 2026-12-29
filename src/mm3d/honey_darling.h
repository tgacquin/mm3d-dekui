// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <array>
#include <atomic>
#include <cstdint>

namespace MM3D::HoneyDarling {

using U32 = std::uint32_t;
inline std::atomic_bool enabled{false};

// En_Fu selects modes 2, 1, 0 on successive days (0x2dd994). Replace only
// the seconds argument to StartTimer(4, 60) in each round's warm-up.
constexpr U32 FirstSVC = 0xfff93c;
constexpr U32 Word = 0xe3a0103c; // mov r1, #60

struct Site {
    U32 pc, call, seconds;
};

constexpr std::array Sites{
    Site{0x49cb14, 0xebfc6ce3, 30}, // Bombchu Gallery
    Site{0x425d18, 0xebfe4862, 25}, // Basket Bomb
    Site{0x425e7c, 0xebfe4809, 17}, // Target Shooting
};

constexpr U32 Instruction(U32 pc, U32 word) {
    if (word == Word) {
        for (U32 i = 0; i < Sites.size(); ++i)
            if (pc == Sites[i].pc)
                return 0xef000000 | (FirstSVC + i);
    }
    return word;
}

template <class Memory>
bool CodeMatches(Memory& memory) {
    for (auto site : Sites)
        if (memory.Read(site.pc) != Word || memory.Read(site.pc + 4) != 0xe3a00004 ||
            memory.Read(site.pc + 8) != site.call)
            return false;
    return true;
}

template <class Registers>
void Handle(Registers& regs, U32 index) {
    regs[1] = enabled.load() ? Sites[index].seconds : 60;
}
} // namespace MM3D::HoneyDarling
