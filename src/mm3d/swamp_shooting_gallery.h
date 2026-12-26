// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <atomic>
#include <cstdint>

namespace MM3D::SwampShootingGallery {
using U32 = std::uint32_t;
inline std::atomic_bool enabled{false};

// Only replace MOV r1, #100 at the swamp host's StartTimer(1, 100) call.
// The Town gallery uses the same timer slot at a different call site.
constexpr U32 PC = 0x46d5f8, Word = 0xe3a01064, SVC = 0xfff942;

constexpr U32 Instruction(U32 pc, U32 word) {
    return pc == PC && word == Word ? 0xef000000 | SVC : word;
}

template<class M> bool CodeMatches(M& m) {
    return m.Read(PC) == Word && m.Read(PC + 4) == 0xe3a00001 &&
           m.Read(PC + 8) == 0xe1c45bb6 && m.Read(PC + 12) == 0xebfd2a29;
}

template<class R> void Handle(R& regs) {
    regs[1] = enabled.load() ? 72 : 100;
}
} // namespace MM3D::SwampShootingGallery
