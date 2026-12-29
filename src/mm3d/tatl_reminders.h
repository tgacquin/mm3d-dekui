// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <utility>

namespace MM3D::TatlReminders {

using U32 = std::uint32_t;
inline std::atomic<bool> disabled{false};
// Native Tatl prompt requester. 0x34 plays NA_SE_SY_CHAT_ALARM_INFO;
// 0x2a/0x2b are ordinary reminders/hints; 0x2c dismisses a prompt.
constexpr U32 PC = 0x21f75c, Word = 0xe1a04001, SVC = 0xfffe20;

constexpr bool Regular(U32 type) {
    return type == 0x2a || type == 0x2b;
}

inline U32 Instruction(U32 pc, U32 word) {
    return pc == PC && word == Word ? 0xef000000 | SVC : word;
}

inline constexpr std::array<std::pair<U32, U32>, 9> Guards{{{0x21f758, 0xe92d4070},
                                                            {PC, Word},
                                                            {0x21f760, 0xe354002a},
                                                            {0x21f764, 0xe2805b21},
                                                            {0x21f768, 0x1354002b},
                                                            {0x21f76c, 0xe2855f8a},
                                                            {0x21f770, 0x13540034},
                                                            {0x21f7ac, 0xe354002b},
                                                            {0x21f838, 0x010007df}}};

template <class Memory>
bool CodeMatches(Memory& memory) {
    for (auto [at, w] : Guards)
        if (memory.Read(at) != w)
            return false;
    return true;
}

template <class Memory>
U32 Request(Memory& memory, U32 context, U32 type) {
    if (!disabled || !Regular(type))
        return type;
    // Retire an already-visible regular prompt, but never clear a queued alarm.
    if (context >= 0x100000 && context <= 0x3fff79a4 && !(context & 3)) {
        auto current = memory.Read(context + 0x8658);
        if (current && Regular(*current & 65535))
            memory.Write(context + 0x8658, *current & 0xffff0000u);
    }
    return 0; // Native requester ignores unknown/zero requests.
}
}
