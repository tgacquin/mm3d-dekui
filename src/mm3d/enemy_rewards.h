// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <array>
#include <bit>
#include <cstdint>

namespace MM3D::EnemyRewards {

using U32 = std::uint32_t;
constexpr U32 TerminaField = 0x2d, IkanaCastle = 0x1d;

enum Hook : U32 { Takkuri, LargeDodongo, SmallDodongo, ReDead };
struct Site {
    U32 caller, call, scene, actor;
};

constexpr std::array Sites{
    Site{0x55597c, 0xebf38a7a, TerminaField, 0x220},
    Site{0x554e30, 0xebf38d4d, TerminaField, 0x00b},
    Site{0x554e54, 0xebf51465, TerminaField, 0x00b},
    Site{0x365204, 0xebfcd379, IkanaCastle, 0x03c},
};

// Match original room coordinates regardless of where the enemy died.
struct Spawn {
    Hook hook;
    int x, z;
};

constexpr std::array Spawns{
    Spawn{Takkuri, -2889, 4119},
    Spawn{LargeDodongo, -1135, -4072},
    Spawn{LargeDodongo, 926, -3562},
    Spawn{SmallDodongo, -2818, -3543},
    // Castle rooms 1, 3 and 7
    Spawn{ReDead, -606, -1624},
    Spawn{ReDead, -609, -1741},
    Spawn{ReDead, -490, -1742},
    Spawn{ReDead, -491, -1626},
    Spawn{ReDead, 293, -1080},
    Spawn{ReDead, 293, -1000},
    Spawn{ReDead, 293, -920},
    Spawn{ReDead, 293, -840},
    Spawn{ReDead, 1513, -871},
    Spawn{ReDead, 1676, -1038},
    Spawn{ReDead, 1516, -1046},
    Spawn{ReDead, 1676, -878},
};

// Resolve the original actor from the drop helper's saved r4 at Actor_Spawn.
// Direct drops save nine registers and allocate 28 bytes. The random drop
// helper also saves r0-r3 and d8-d10, and allocates 20 bytes.
enum class Source { Normal, Special, ReturnedLoot };
constexpr std::array<std::array<U32, 2>, 7> Guards{{
    {0x238368, 0xe92d4ff0},
    {0x23836c, 0xe24dd01c},
    {0x238618, 0xebffa04b},
    {0x299fec, 0xe92d4fff},
    {0x299ffc, 0xed2d8b06},
    {0x29a000, 0xe24dd014},
    {0x29a2f4, 0xebfe1914},
}};

template <class Memory>
Source Classify(Memory& memory, U32 stack_pointer, U32 return_address) {
    const bool direct_drop = return_address == 0x23861c;
    if (!direct_drop && return_address != 0x29a2f8)
        return Source::Normal;
    // r4 through r11 occupy eight words, followed by the saved return address.
    const U32 saved_r4_address = stack_pointer + (direct_drop ? 28 : 60);
    const U32 reward_return = memory.Read(saved_r4_address + 32).value_or(0);
    const bool returning_loot = direct_drop && reward_return == 0x5559b0;
    const auto hook = direct_drop
                          ? (reward_return == Sites[Takkuri].caller ? Takkuri : LargeDodongo)
                          : (reward_return == Sites[ReDead].caller ? ReDead : SmallDodongo);
    const auto& site = Sites[hook];
    if (!returning_loot && reward_return != site.caller)
        return Source::Normal;
    for (auto [at, word] : Guards)
        if (memory.Read(at) != word)
            return Source::Normal;
    if (returning_loot)
        return memory.Read(0x5559ac) == 0xebf38a6d ? Source::ReturnedLoot : Source::Normal;
    if (memory.Read(reward_return - 4) != site.call)
        return Source::Normal;
    const U32 actor = memory.Read(saved_r4_address).value_or(0);
    // Takkuri keeps the play context in r10. The other actors use r6.
    const U32 play_context = memory.Read(saved_r4_address + (hook == Takkuri ? 24 : 8)).value_or(0);
    if (!actor || !play_context ||
        (memory.Read(play_context + 0x148).value_or(~0u) & 0xffff) != site.scene ||
        (memory.Read(actor).value_or(~0u) & 0xffff) != site.actor)
        return Source::Normal;
    const auto spawn_x = memory.Read(actor + 8), spawn_z = memory.Read(actor + 16);
    for (auto spawn : Spawns)
        if (spawn.hook == hook && spawn_x == std::bit_cast<U32>(float(spawn.x)) &&
            spawn_z == std::bit_cast<U32>(float(spawn.z)))
            return Source::Special;
    return Source::Normal;
}
} // namespace MM3D::EnemyRewards
