// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/reward_history.h"
#include <array>
#include <atomic>
#include <bit>
#include <cstdint>

namespace MM3D::EnemyRewards {
using U32 = std::uint32_t;
inline std::atomic_bool enabled{false};
constexpr U32 FirstSVC = 0xfff938;
constexpr U32 TerminaField = 0x2d, IkanaCastle = 0x1d;

// Intercept the MOV r0,play immediately before each death reward call.
// Skipping just the BL leaves death processing and Takkuri's loot return intact.
enum Hook : U32 { Takkuri, LargeDodongo, SmallDodongo, ReDead };
struct Site {
    U32 pc, mov, call, next, scene, actor;
};
constexpr std::array Sites{
    Site{0x555974, 0xe1a0000a, 0xebf38a7a, 0xe59fb080, TerminaField, 0x220},
    Site{0x554e28, 0xe1a00006, 0xebf38d4d, 0xe28dd010, TerminaField, 0x00b},
    Site{0x554e4c, 0xe1a00006, 0xebf51465, 0xe320f000, TerminaField, 0x00b},
    Site{0x3651fc, 0xe1a00006, 0xebfcd379, 0xe320f000, IkanaCastle, 0x03c},
};

// Indices are saved bits. Use the original X/Z from the room actor list,
// independent of movement, room reloads and the two Termina Field layouts.
struct Spawn {
    Hook hook;
    int x, z;
};
constexpr std::array Spawns{
    Spawn{Takkuri, -2889, 4119},
    Spawn{LargeDodongo, -1135, -4072}, Spawn{LargeDodongo, 926, -3562},
    Spawn{SmallDodongo, -2818, -3543},
    // Castle rooms 1, 3 and 7
    Spawn{ReDead, -606, -1624}, Spawn{ReDead, -609, -1741},
    Spawn{ReDead, -490, -1742}, Spawn{ReDead, -491, -1626},
    Spawn{ReDead, 293, -1080}, Spawn{ReDead, 293, -1000},
    Spawn{ReDead, 293, -920}, Spawn{ReDead, 293, -840},
    Spawn{ReDead, 1513, -871}, Spawn{ReDead, 1676, -1038},
    Spawn{ReDead, 1516, -1046}, Spawn{ReDead, 1676, -878},
};
static_assert(Spawns.size() <= 32);

constexpr U32 Instruction(U32 pc, U32 word) {
    for (U32 i = 0; i < Sites.size(); ++i)
        if (pc == Sites[i].pc && word == Sites[i].mov)
            return 0xef000000 | (FirstSVC + i);
    return word;
}

template<class M> bool CodeMatches(M& m) {
    for (const auto& site : Sites) {
        const auto word = m.Read(site.pc);
        if ((word != site.mov && word != Instruction(site.pc, site.mov)) ||
            m.Read(site.pc + 4) != site.call || m.Read(site.pc + 8) != site.next)
            return false;
    }
    return m.Read(0x55596c) == 0xe3a02013 && m.Read(0x554e20) == 0xe3a02014 &&
           m.Read(0x554e40) == 0xe3a03090 && m.Read(0x3651ec) == 0xe3a03090;
}

template<class M, class Registers>
void Handle(M& m, Registers& r, U32 hook, RewardHistory& history) {
    const auto& site = Sites[hook];
    r[0] = r[hook == Takkuri ? 10 : 6];
    if (!enabled) return;
    const U32 actor = r[4];
    if ((m.Read(r[0] + 0x148).value_or(~0u) & 0xffff) != site.scene ||
        (m.Read(actor).value_or(~0u) & 0xffff) != site.actor) return;
    const U32 slot = m.Read(0x7887f0).value_or(~0u) & 0xffff;
    if (slot >= 3) return;
    const auto x = m.Read(actor + 8), z = m.Read(actor + 16);
    for (U32 i = 0; i < Spawns.size(); ++i) {
        const auto& spawn = Spawns[i];
        if (spawn.hook != hook || x != std::bit_cast<U32>(float(spawn.x)) ||
            z != std::bit_cast<U32>(float(spawn.z))) continue;
        history.SelectSlot(slot);
        const U32 bit = 1u << i;
        // Count the defeat before any slider rolls, including a multi-rupee drop.
        if (history.enemy_defeats & bit) r[15] = site.pc + 8;
        history.enemy_defeats |= bit;
        return;
    }
}

// Item_DropCollectible saves its caller's LR at sp+60. The Takkuri's
// separate loop returns pickups it swallowed, independent of the 200 reward.
template<class M> bool ReturningLoot(M& m, U32 sp, U32 lr) {
    return enabled && lr == 0x23861c && m.Read(sp + 60) == 0x5559b0 &&
           m.Read(0x5559ac) == 0xebf38a6d && m.Read(0x238368) == 0xe92d4ff0 &&
           m.Read(0x23836c) == 0xe24dd01c && m.Read(0x238618) == 0xebffa04b;
}
} // namespace MM3D::EnemyRewards
