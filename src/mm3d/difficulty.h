// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/curiosity_shop.h"
#include "mm3d/enemy_rewards.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <chrono>
#include <cstdint>
#include <optional>
#include <random>

namespace MM3D::Difficulty {

using U32 = std::uint32_t;
inline std::atomic<int> damage_multiplier{1};
inline std::atomic<int> boss_damage_multiplier{0}; // 0 follows Damage taken.
inline std::atomic<bool> weaker_enhanced_defense{false};
// Drop rates count successful outcomes out of ten.
inline std::atomic<int> heart_drop_rate{10};
inline std::atomic<int> rupee_drop_rate{10};
inline std::atomic<int> magic_drop_rate{10};
inline std::atomic<int> ammo_drop_rate{10};
inline std::atomic<bool> disable_fairy_drops{false};
inline std::atomic<int> special_rupee_drop_rate{10};
inline std::atomic<bool> reduce_light_arrow_rewards{false};

// These addresses identify the instruction that adds the signed health delta.
// The defense check is four ARM instructions earlier in both builds.
constexpr U32 DefenseCheckDistance = 16;
constexpr U32 OriginalPC = 0x21e34c, RestorationPC = 0x21e55c, Word = 0xe0822004, SVC = 0xffffb5;
constexpr U32 DefenseWord = 0xb1a040c1, DefenseSVC = 0xfffe72;
// Health-change routine, USA Rev 1 and Restoration v110. Both bodies match,
// including defense reduction, healing sound, signed-health clamp and return.
constexpr std::array<U32, 29> HealthCode{
    0xe92d4010, 0xe2514000, 0xda000002, 0xe59f0054, 0xebff886a, 0xea000004, 0xe59f004c, 0xe5d00148,
    0xe3500000, 0x13540000, 0xb1a040c1, 0xe59f003c, 0xe1d023bc, 0xe1d013fa, Word,       0xe6bf2072,
    0xe1520001, 0xe1c023bc, 0xc1c013bc, 0xe1d013fc, 0xe3510000, 0xd3a01000, 0xd1c013bc, 0xd1a00001,
    0xc3a00001, 0xe8bd8010, 0x01000777, 0x007751d8, 0x007752d8};
// Scripted knockback queues damage for the next player update. The helper
// discards its source actor, so observe the call before r1 is overwritten.
constexpr U32 KnockbackPC = 0x503968, KnockbackWord = 0xe2800a02, KnockbackSVC = 0xfffe71;
constexpr U32 FallingBlocksCall = 0x319ad4;
constexpr U32 WhipStrikeCall = 0x3145ec, WhipThrowCall = 0x2a7348;
constexpr std::array<std::array<U32, 2>, 18> KnockbackCode{{
    {KnockbackPC, KnockbackWord},
    {0x503970, 0xe59000dc},
    {0x503974, 0xe3a0c003},
    {0x503984, 0xe5c13ee0},
    {0x50398c, 0xe5c1cee1},
    {0x503994, 0xe1c42eb2},
    {0x3197c8, 0xeb07a866},
    {FallingBlocksCall, 0xeb07a7a3},
    {0x497694, 0xeb01b0b3},
    {0x3145d8, 0xe1da2cf2},
    {0x3145e8, 0xe3a01000},
    {WhipStrikeCall, 0xeb07bcdd},
    {0x2a7330, 0xe1d409b6},
    {0x2a7338, 0xe3a01000},
    {WhipThrowCall, 0xeb097186},
    {0x20c5cc, 0xe5d62ee0},
    {0x20c5f0, 0xe1da3ef2},
    {0x20c5fc, 0xeb00b464},
}};

inline U32 Instruction(U32 pc, U32 word) {
    if (const auto next = CuriosityShop::Instruction(pc, word); next != word)
        return next;
    if (pc == KnockbackPC && word == KnockbackWord)
        return 0xef000000 | KnockbackSVC;
    if ((pc == OriginalPC - DefenseCheckDistance || pc == RestorationPC - DefenseCheckDistance) &&
        word == DefenseWord)
        return 0xef000000 | DefenseSVC;
    return (pc == OriginalPC || pc == RestorationPC) && word == Word ? 0xef000000 | SVC : word;
}

template <class Memory>
bool CodeMatches(Memory& memory, U32 pc) {
    if (pc == CuriosityShop::Offer || pc == CuriosityShop::Dialogue || pc == CuriosityShop::Accept)
        return CuriosityShop::CodeMatches(memory);
    if (pc == KnockbackPC) {
        for (auto [at, word] : KnockbackCode)
            if (memory.Read(at) != word)
                return false;
        return true;
    }
    if (pc == OriginalPC - DefenseCheckDistance || pc == RestorationPC - DefenseCheckDistance)
        pc += DefenseCheckDistance;
    if (pc != OriginalPC && pc != RestorationPC)
        return false;
    for (unsigned i = 0; i < HealthCode.size(); ++i)
        if (memory.Read(pc - 0x38 + 4 * i) != std::optional<U32>(HealthCode[i]))
            return false;
    return true;
}

// Replay MOVLT r4,r1,ASR #1 before the general or boss multiplier.
// r4 holds the current delta and r1 holds the original signed delta.
inline U32 DefenseDelta(U32 current_delta, U32 original_delta, U32 cpsr, bool weaker_defense) {
    // ARM executes MOVLT only when the negative and overflow flags differ.
    const auto negative = (cpsr >> 31) & 1;
    const auto overflow = (cpsr >> 28) & 1;
    if (negative == overflow)
        return current_delta;

    const auto health_delta = std::bit_cast<std::int32_t>(original_delta);
    if (!weaker_defense || health_delta >= 0)
        return std::bit_cast<U32>(health_delta >> 1);

    // Weaker defense keeps three quarters of the hit. Adding two before
    // division rounds to the nearest sixteenth of a heart.
    const std::int64_t damage = -std::int64_t(health_delta);
    const auto reduced_damage = std::max<std::int64_t>(1, (damage * 3 + 2) / 4);
    return U32(-reduced_damage);
}

// The collision handler loads the attacking actor into r10 from Link's
// AC collider. Only follow that frame for direct hits, never for fall damage,
// status ticks, or scripted damage which could still have a stale AC pointer.
constexpr std::array<std::array<U32, 2>, 7> BossHitCode{{
    {0x20c860, 0xe594a9c4},
    {0x20cb44, 0xeb00b312},
    {0x239794, 0xe92d5fff},
    {0x2397ac, 0xed2d0b02},
    {0x2397b0, 0xed2d8b04},
    {0x23981c, 0xe5d410bc},
    {0x239870, 0xebff932b},
}};

template <class Memory>
bool BossAttack(Memory& memory, U32 attacker) {
    if (!attacker || (attacker & 3))
        return false;
    // The low 16 bits identify the actor. The next byte is its category.
    constexpr U32 boss_category = 9;
    constexpr U32 majora_projectile = 0x0500d1;
    constexpr U32 falling_rock = 0x07017a;
    constexpr U32 goht = 0x09016e;
    const auto actor_info = memory.Read(attacker).value_or(0) & 0xffffff;
    if ((actor_info >> 16) == boss_category)
        return true; // Includes Odolwa's bugs and Goht's electricity.
    // Boss_07 changes its projectiles to the enemy category at 34d894.
    if (actor_info == majora_projectile) {
        const auto type = memory.Read(attacker + 0x1c).value_or(0) & 0xffff;
        return type == 100 || type == 101; // Four Remains and Incarnation
    }

    // Goht spawns his rocks and stalactites as En_Hakurock children at
    // 44f42c/44f474. Other child actors, including ordinary enemies, stay native.
    if (actor_info != falling_rock)
        return false;
    const auto parent = memory.Read(attacker + 0x128).value_or(0);
    return parent && !(parent & 3) && (memory.Read(parent).value_or(0) & 0xffffff) == goht;
}

// Knockback and health changes can land on consecutive frames. Consume
// each observation once, even if the player or pending request has changed.
struct ScriptedHit {
    U32 game{}, player{}, request{};
    std::uint64_t frame{};

    template <class Memory, class Registers>
    void Observe(Memory& memory, Registers& regs, std::uint64_t now) {
        const U32 play = regs[0];
        regs[0] += 0x2000; // displaced ADD r0,r0,#8192
        *this = {};
        if (!play || !(regs[3] & 255))
            return;
        // Wrath passes a null source, but uses its own facing or yaw to
        // aim both whips and the grab-and-throw. Recover that same actor.
        U32 source = regs[1];
        if (regs[14] == WhipStrikeCall + 4)
            source = regs[10];
        if (regs[14] == WhipThrowCall + 4)
            source = regs[4];
        // Odolwa's falling blocks have no source actor at all.
        if (!BossAttack(memory, source) && regs[14] != FallingBlocksCall + 4)
            return;
        game = play;
        player = memory.Read(play + 0x20dc).value_or(0);
        request = (regs[2] << 16) | 0x300 | (regs[3] & 255); // yaw, reaction type, damage
        frame = now;
    }

    template <class Memory>
    bool Consume(Memory& memory, U32 sp, std::uint64_t now) {
        const bool matches = player && now - frame <= 1 && memory.Read(sp + 32) == game &&
                             memory.Read(sp + 36) == player &&
                             memory.Read(player + 0x11ee0) == request;
        *this = {};
        return matches;
    }
};

template <class Memory>
int DamageMultiplier(Memory& memory, U32 stack_pointer, U32 health_delta,
                     ScriptedHit* pending = nullptr, std::uint64_t now = 0) {
    const int general_multiplier = damage_multiplier.load(),
              boss_multiplier = boss_damage_multiplier.load();
    if (boss_multiplier <= 0 || boss_multiplier == general_multiplier ||
        std::bit_cast<std::int32_t>(health_delta) >= 0)
        return general_multiplier;
    // Health saved {r4, lr}. The reaction saved {r0-r12, lr} then 24 bytes
    // of VFP registers. Verify both return sites before reading saved r10.
    constexpr U32 health_return = 0x239874;
    constexpr U32 collision_return = 0x20cb48;
    constexpr U32 knockback_return = 0x20c600;
    constexpr U32 saved_attacker = 72;
    if (memory.Read(stack_pointer + 4) != health_return)
        return general_multiplier;
    const auto return_address = memory.Read(stack_pointer + 84);
    if (return_address != collision_return && return_address != knockback_return)
        return general_multiplier;
    for (auto [pc, word] : BossHitCode)
        if (memory.Read(pc) != word)
            return general_multiplier;
    if (return_address == knockback_return)
        return pending && pending->Consume(memory, stack_pointer, now) ? boss_multiplier
                                                                       : general_multiplier;
    return BossAttack(memory, memory.Read(stack_pointer + saved_attacker).value_or(0))
               ? boss_multiplier
               : general_multiplier;
}

// Replay ADD r2,r2,r4 after the native defense reduction. Only damage changes;
// clamp amplified loss to current health before native SXTH to prevent wraparound.
inline U32 ApplyDamage(U32 health, U32 delta, int multiplier) {
    const auto signed_delta = std::bit_cast<std::int32_t>(delta);
    multiplier = std::clamp(multiplier, 1, 16);
    if (multiplier == 1 || signed_delta >= 0 || health > 0x7fff)
        return health + delta;
    const auto scaled_damage = -std::int64_t(signed_delta) * multiplier;
    return scaled_damage >= health ? 0 : health - U32(scaled_damage);
}

// Loose pickups and Light Arrow rewards
constexpr U32 SpawnPC = 0x22053c, RestorationSpawnPC = 0x22074c, SpawnWord = 0xe92d4070,
              SpawnSVC = 0xffffb4;
constexpr std::array<U32, 14> SpawnCode{SpawnWord,  0xe24dd020, 0xe28d4030, 0xe3a0c001, 0xecd41a03,
                                        0xe28de00c, 0xe06c550c, 0xe3e04000, 0xe3a06000, 0xe88e1070,
                                        0xeccd1a03, 0xebff5112, 0xe28dd020, 0xe8bd8070};
// Only the Light Arrow override in Item_DropCollectibleRandom selects this
// purple rupee. Leave fixed rewards alone and let Spawn roll the drop once.
constexpr U32 LightArrowPC = 0x299f60, RestorationLightArrowPC = 0x29a0c4;
constexpr U32 LightArrowSVC = 0xfff947;
constexpr U32 BlueRupee = 1, PurpleRupee = 0x14;
constexpr U32 LightArrowWord = 0x13a04000 | PurpleRupee; // movne r4, #20
inline U32 LightArrowDrop() {
    return reduce_light_arrow_rewards.load() ? BlueRupee : PurpleRupee;
}

inline U32 SpawnInstruction(U32 pc, U32 word) {
    if ((pc == LightArrowPC || pc == RestorationLightArrowPC) && word == LightArrowWord)
        return 0x1f000000 | LightArrowSVC; // SVCNE preserves the native condition.
    return (pc == SpawnPC || pc == RestorationSpawnPC) && word == SpawnWord ? 0xef000000 | SpawnSVC
                                                                            : word;
}

template <class Memory>
bool SpawnCodeMatches(Memory& memory, U32 pc) {
    if (pc == LightArrowPC || pc == RestorationLightArrowPC)
        return memory.Read(pc - 4) == 0xe3100020 && // tst r0, #DROPFLAG_20
               memory.Read(pc) == LightArrowWord && memory.Read(pc + 4) == 0x1afffffa &&
               memory.Read(pc - 12) == 0xe3a05001; // branch target sets count to one
    if (pc != SpawnPC && pc != RestorationSpawnPC)
        return false;
    for (unsigned i = 0; i < SpawnCode.size(); ++i)
        if (memory.Read(pc + 4 * i) != std::optional<U32>(SpawnCode[i]))
            return false;
    return true;
}

inline int RollDrop() {
    // Keep the extra roll independent of the game's own random sequence.
    static thread_local std::minstd_rand generator{
        static_cast<U32>(std::chrono::steady_clock::now().time_since_epoch().count())};
    return std::uniform_int_distribution<int>(0, 9)(generator);
}

template <class Roll>
bool SuppressDrop(U32 actor_id, U32 params, Roll roll,
                  EnemyRewards::Source source = EnemyRewards::Source::Normal) {
    if (source == EnemyRewards::Source::ReturnedLoot)
        return false;
    // En_Elf type 2 is the timed healing fairy. Companion and revival roles pass.
    if (actor_id == 0x10)
        return (params & 15) == 2 && disable_fairy_drops.load();
    if (actor_id != 0xe)
        return false;

    // Native En_Item00 pickup switch at 0x428c24. Ignore high spawn flags.
    const U32 pickup_type = params & 255;
    int drop_rate;
    if (pickup_type == 3)
        drop_rate = heart_drop_rate.load();
    else if (pickup_type <= 2 || pickup_type == 0x13 || pickup_type == 0x14)
        drop_rate = source == EnemyRewards::Source::Special ? special_rupee_drop_rate.load()
                                                            : rupee_drop_rate.load();
    else if (pickup_type == 0xe || pickup_type == 0xf)
        drop_rate = magic_drop_rate.load();
    else if (pickup_type == 4 || pickup_type == 5 || (pickup_type >= 8 && pickup_type <= 0xd) ||
             pickup_type == 0x17)
        drop_rate =
            ammo_drop_rate.load(); // Bombs, arrows, nuts and sticks. Excludes placeholder 0x19.
    else
        return false;
    return drop_rate <= 0 || (drop_rate < 10 && roll() >= drop_rate);
}

template <class Memory, class Registers>
void Spawn(Memory& memory, Registers& regs) {
    // Actor_Spawn wrapper: r2=actor ID, seventh argument at entry SP+8=params.
    const U32 stack_pointer = regs[13];
    auto spawn_params = memory.Read(stack_pointer + 8);
    if (spawn_params && SuppressDrop(regs[2], *spawn_params, RollDrop,
                                     EnemyRewards::Classify(memory, stack_pointer, regs[14]))) {
        regs[0] = 0;
        regs[15] = regs[14];
        return; // normal null-spawn result, no allocation
    }

    // Replay STMFD sp!,{r4-r6,lr}; leave flags and the caller's arguments intact.
    for (unsigned i = 0; i < 3; ++i)
        memory.Write(stack_pointer - 16 + 4 * i, regs[4 + i]);
    memory.Write(stack_pointer - 4, regs[14]);
    regs[13] = stack_pointer - 16;
}

} // namespace MM3D::Difficulty
