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

// A ReDead dying in the stun handler tail-calls the drop helper. Its
// return address belongs to the actor update's indirect action call.
constexpr Site StunnedReDead{0x3650f0, 0xe12fff32, IkanaCastle, 0x03c};
constexpr std::array<std::array<U32, 2>, 5> StunnedReDeadGuards{{
    {0x3650e4, 0xe5942284}, // Load the current action.
    {0x401614, 0xe1a01004}, // Pass the enemy in r1.
    {0x401628, 0xe3a03090}, // Rupee drop table
    {0x40162c, 0xe8bd40f0}, // Restore the update's r4-r7 and lr.
    {0x401630, 0xeafa626d}, // Branch to Item_DropCollectibleRandom.
}};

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
constexpr U32 OriginalRandomDropReturn = 0x29a194, RestorationRandomDropReturn = 0x29a2f8;

// These enemies use the rupee table in every room. Match only their
// reward calls so a Like Like's separate shield return always passes.
struct RupeeCall {
    U32 caller, call;
};
constexpr std::array<RupeeCall, 4> RupeeCalls(U32 return_address) {
    if (return_address == OriginalRandomDropReturn)
        return {{{0x52f5a4, 0xebf5aa38}, {0x55508c, 0xebf5137e},
                 {0x279d68, 0xeb008047}, {0x566234, 0xebf4cf14}}};
    return {{{0x52f434, 0xebf5aaed},  // Like Like
             {0x554f1c, 0xebf51433},  // Wallmaster
             {0x279ecc, 0xeb008047},  // Floormaster
             {0x5660c4, 0xebf4cfc9}}}; // Floormaster, alternate death
}

template <class Memory>
bool IsRupeeTableReward(Memory& memory, U32 stack_pointer, U32 return_address) {
    const auto caller = memory.Read(stack_pointer + 92); // Saved lr
    for (auto site : RupeeCalls(return_address)) {
        if (caller == site.caller)
            return memory.Read(site.caller - 4) == site.call &&
                   memory.Read(site.caller - 20) == 0xe3a03090 && // MOV r3, #0x90
                   memory.Read(stack_pointer + 56) == 0x90;      // Saved r3
    }
    return false;
}
constexpr std::array<std::array<U32, 2>, 3> DirectDropGuards{{
    {0x238368, 0xe92d4ff0},
    {0x23836c, 0xe24dd01c},
    {0x238618, 0xebffa04b},
}};

constexpr std::array<std::array<U32, 2>, 9> RandomDropGuards(U32 return_address) {
    const bool restoration = return_address == RestorationRandomDropReturn;
    const U32 start = restoration ? 0x299fec : 0x299e88;
    return {{
        {start, 0xe92d4fff},          // push r0-r11, lr
        {start + 0xc, 0xe1a0a001},   // mov r10, r1
        {start + 0x10, 0xed2d8b06},  // vpush d8-d10
        {start + 0x14, 0xe24dd014},  // sub sp, sp, #20
        {start + 0x98, 0x15da0126},  // ldrbne r0, [r10, #0x126]
        {start + 0xa8, 0xe3100001},  // arrow override
        {start + 0xbc, 0xe3100002},  // heart override
        {start + 0xd4, 0xe3100020},  // Light Arrow override
        {start + 0x308, restoration ? 0xebfe1914u : 0xebfe18e9u},
    }};
}

// Item_DropCollectibleRandom saves the enemy pointer (r1) at sp + 48.
// Arrow and heart overrides take priority over the Light Arrow bonus,
// even when a full-health heart becomes a rupee.
template <class Memory>
bool IsLightArrowReward(Memory& memory, U32 stack_pointer) {
    const U32 enemy = memory.Read(stack_pointer + 48).value_or(0);
    if (!enemy)
        return false;
    const U32 drop_flags = memory.Read(enemy + 0x124).value_or(0) >> 16;
    return (drop_flags & 0x23) == 0x20;
}

template <class Memory>
Source Classify(Memory& memory, U32 stack_pointer, U32 return_address) {
    const bool direct_drop = return_address == 0x23861c;
    if (!direct_drop) {
        if (return_address != RestorationRandomDropReturn && return_address != OriginalRandomDropReturn)
            return Source::Normal;
        for (auto [at, word] : RandomDropGuards(return_address))
            if (memory.Read(at) != word)
                return Source::Normal;
        if (IsLightArrowReward(memory, stack_pointer) ||
            IsRupeeTableReward(memory, stack_pointer, return_address))
            return Source::Special;
        // The location-specific callers below are for Restoration.
        if (return_address == OriginalRandomDropReturn)
            return Source::Normal;
    }
    // r4 through r11 occupy eight words, followed by the saved return address.
    const U32 saved_r4_address = stack_pointer + (direct_drop ? 28 : 60);
    const U32 reward_return = memory.Read(saved_r4_address + 32).value_or(0);
    const bool returning_loot = direct_drop && reward_return == 0x5559b0;
    const bool stunned = !direct_drop && reward_return == StunnedReDead.caller;
    const bool redead = stunned || reward_return == Sites[ReDead].caller;
    const auto hook = direct_drop ? (reward_return == Sites[Takkuri].caller ? Takkuri : LargeDodongo)
                                  : (redead ? ReDead : SmallDodongo);
    const auto& site = stunned ? StunnedReDead : Sites[hook];
    if (!returning_loot && reward_return != site.caller)
        return Source::Normal;
    if (direct_drop) {
        for (auto [at, word] : DirectDropGuards)
            if (memory.Read(at) != word)
                return Source::Normal;
    }
    if (returning_loot)
        return memory.Read(0x5559ac) == 0xebf38a6d ? Source::ReturnedLoot : Source::Normal;
    if (memory.Read(reward_return - 4) != site.call)
        return Source::Normal;
    const U32 actor = memory.Read(saved_r4_address).value_or(0);
    if (stunned) {
        if (memory.Read(stack_pointer + 48) != actor)
            return Source::Normal;
        for (auto [at, word] : StunnedReDeadGuards)
            if (memory.Read(at) != word)
                return Source::Normal;
    }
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
