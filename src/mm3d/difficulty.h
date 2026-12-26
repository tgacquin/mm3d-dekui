// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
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
using U32=std::uint32_t;
inline std::atomic<int> damage_multiplier{1};
inline std::atomic<int> boss_damage_multiplier{0}; // 0 follows Damage taken.
inline std::atomic<bool> weaker_enhanced_defense{false};
inline std::atomic<int> heart_drop_rate{10}, rupee_drop_rate{10}, magic_drop_rate{10}, ammo_drop_rate{10};
inline std::atomic<bool> disable_fairy_drops{false};
inline std::atomic<bool> reduce_light_arrow_rewards{false};
constexpr U32 OriginalPC=0x21e34c,RestorationPC=0x21e55c,Word=0xe0822004,SVC=0xffffb5;
constexpr U32 DefenseWord=0xb1a040c1,DefenseSVC=0xfffe72;
// Health-change routine, USA Rev 1 and Restoration v110. Both bodies match,
// including defense reduction, healing sound, signed-health clamp and return.
constexpr std::array<U32,29> HealthCode{
    0xe92d4010,0xe2514000,0xda000002,0xe59f0054,0xebff886a,0xea000004,
    0xe59f004c,0xe5d00148,0xe3500000,0x13540000,0xb1a040c1,0xe59f003c,
    0xe1d023bc,0xe1d013fa,Word,0xe6bf2072,0xe1520001,0xe1c023bc,
    0xc1c013bc,0xe1d013fc,0xe3510000,0xd3a01000,0xd1c013bc,0xd1a00001,
    0xc3a00001,0xe8bd8010,0x01000777,0x007751d8,0x007752d8};
inline U32 Instruction(U32 pc,U32 word) {
    if((pc==OriginalPC-16||pc==RestorationPC-16)&&word==DefenseWord)return 0xef000000|DefenseSVC;
    return (pc==OriginalPC||pc==RestorationPC)&&word==Word?0xef000000|SVC:word;
}
template<class M> bool CodeMatches(M& m,U32 pc) {
    if(pc==OriginalPC-16||pc==RestorationPC-16)pc+=16;
    if(pc!=OriginalPC&&pc!=RestorationPC)return false;
    for(unsigned i=0;i<HealthCode.size();++i)
        if(m.Read(pc-0x38+4*i)!=std::optional<U32>(HealthCode[i]))return false;
    return true;
}
// Replay MOVLT r4,r1,ASR #1 at the native earned-defense check. LT is
// false without the upgrade, and healing skips this instruction entirely.
// Health uses sixteenth-heart units: round 3/4 of the original hit to nearest,
// never zero. Apply the existing difficulty multiplier afterward as before.
inline U32 DefenseDelta(U32 current,U32 original,U32 cpsr,bool weaker) {
    if(((cpsr>>31)&1)==((cpsr>>28)&1))return current;
    const auto delta=std::bit_cast<std::int32_t>(original);
    if(!weaker||delta>=0)return std::bit_cast<U32>(delta>>1);
    const std::int64_t damage=-std::int64_t(delta);
    const auto loss=std::max<std::int64_t>(1,(damage*3+2)/4);
    return U32(-loss);
}
// The collision handler loads the attacking actor into r10 from Link's
// AC collider. Only follow that frame for direct hits, never for fall damage,
// status ticks, or scripted damage which could still have a stale AC pointer.
constexpr std::array<std::array<U32, 2>, 7> BossHitCode{{
    {0x20c860, 0xe594a9c4}, {0x20cb44, 0xeb00b312}, {0x239794, 0xe92d5fff},
    {0x2397ac, 0xed2d0b02}, {0x2397b0, 0xed2d8b04}, {0x23981c, 0xe5d410bc},
    {0x239870, 0xebff932b},
}};
template<class M> int DamageMultiplier(M& m, U32 sp, U32 delta) {
    const int general = damage_multiplier.load(), boss = boss_damage_multiplier.load();
    if (boss <= 0 || boss == general || std::bit_cast<std::int32_t>(delta) >= 0)
        return general;
    // Health saved {r4, lr}. The reaction saved {r0-r12, lr} then 24 bytes
    // of VFP registers. Verify both return sites before reading saved r10.
    if (m.Read(sp + 4) != 0x239874 || m.Read(sp + 84) != 0x20cb48) return general;
    for (auto [pc, word] : BossHitCode)
        if (m.Read(pc) != word) return general;
    const U32 attacker = m.Read(sp + 72).value_or(0);
    if (!attacker || (attacker & 3)) return general;
    // Actor.category is the byte after the actor ID. Boss actors use category 9.
    const auto actor = m.Read(attacker);
    return actor && ((*actor >> 16) & 255) == 9 ? boss : general;
}
// Replay ADD r2,r2,r4 after the native defense reduction. Only damage changes;
// clamp amplified loss to current health before native SXTH to prevent wraparound.
inline U32 ApplyDamage(U32 health,U32 delta,int multiplier) {
    const auto signed_delta=std::bit_cast<std::int32_t>(delta);
    multiplier=std::clamp(multiplier,1,16);
    if(multiplier==1||signed_delta>=0||health>0x7fff)return health+delta;
    const auto loss=-std::int64_t(signed_delta)*multiplier;
    return loss>=health?0:health-U32(loss);
}
constexpr U32 SpawnPC=0x22053c,RestorationSpawnPC=0x22074c,SpawnWord=0xe92d4070,SpawnSVC=0xffffb4;
constexpr std::array<U32,14> SpawnCode{SpawnWord,0xe24dd020,0xe28d4030,0xe3a0c001,
    0xecd41a03,0xe28de00c,0xe06c550c,0xe3e04000,0xe3a06000,0xe88e1070,
    0xeccd1a03,0xebff5112,0xe28dd020,0xe8bd8070};
// Only the Light Arrow override in Item_DropCollectibleRandom selects this
// purple rupee. Leave fixed rewards alone and let Spawn roll the drop once.
constexpr U32 LightArrowPC = 0x299f60, RestorationLightArrowPC = 0x29a0c4;
constexpr U32 LightArrowSVC = 0xfff947;
constexpr U32 BlueRupee = 1, PurpleRupee = 0x14;
constexpr U32 LightArrowWord = 0x13a04000 | PurpleRupee; // movne r4, #20
inline U32 LightArrowDrop() {
    return reduce_light_arrow_rewards.load() ? BlueRupee : PurpleRupee;
}
inline U32 SpawnInstruction(U32 pc,U32 word) {
    if ((pc == LightArrowPC || pc == RestorationLightArrowPC) && word == LightArrowWord)
        return 0x1f000000 | LightArrowSVC; // SVCNE preserves the native condition.
    return (pc==SpawnPC||pc==RestorationSpawnPC)&&word==SpawnWord?0xef000000|SpawnSVC:word;
}
template<class M> bool SpawnCodeMatches(M& m,U32 pc) {
    if (pc == LightArrowPC || pc == RestorationLightArrowPC)
        return m.Read(pc - 4) == 0xe3100020 && // tst r0, #DROPFLAG_20
               m.Read(pc) == LightArrowWord && m.Read(pc + 4) == 0x1afffffa &&
               m.Read(pc - 12) == 0xe3a05001; // branch target sets count to one
    if(pc!=SpawnPC&&pc!=RestorationSpawnPC)return false;
    for(unsigned i=0;i<SpawnCode.size();++i)
        if(m.Read(pc+4*i)!=std::optional<U32>(SpawnCode[i]))return false;
    return true;
}
inline int RollDrop() {
    // Keep the extra roll independent of the game's own random sequence.
    static thread_local std::minstd_rand generator{
        static_cast<U32>(std::chrono::steady_clock::now().time_since_epoch().count())};
    return std::uniform_int_distribution<int>(0, 9)(generator);
}
template<class Roll> bool SuppressDrop(U32 actor, U32 params, Roll roll) {
    // En_Elf type 2 is the timed healing fairy. Companion and revival roles pass.
    if (actor == 0x10)
        return (params & 15) == 2 && disable_fairy_drops.load();
    if (actor != 0xe) return false;

    // Native En_Item00 pickup switch at 0x428c24. Ignore high spawn flags.
    const U32 type = params & 255;
    int rate;
    if (type == 3)
        rate = heart_drop_rate.load();
    else if (type <= 2 || type == 0x13 || type == 0x14)
        rate = rupee_drop_rate.load();
    else if (type == 0xe || type == 0xf)
        rate = magic_drop_rate.load();
    else if (type == 4 || type == 5 || (type >= 8 && type <= 0xd) || type == 0x17)
        rate = ammo_drop_rate.load(); // Bombs, arrows, nuts and sticks. Excludes placeholder 0x19.
    else
        return false;
    return rate <= 0 || (rate < 10 && roll() >= rate);
}
template<class M,class Registers> void Spawn(M& m,Registers& regs) {
    // Actor_Spawn wrapper: r2=actor ID, seventh argument at entry SP+8=params.
    const U32 sp=regs[13];auto params=m.Read(sp+8);
    if (params && !EnemyRewards::ReturningLoot(m, sp, regs[14]) && SuppressDrop(regs[2], *params, RollDrop)) {
        regs[0]=0;regs[15]=regs[14];return; // normal null-spawn result, no allocation
    }
    // Replay STMFD sp!,{r4-r6,lr}; leave flags and the caller's arguments intact.
    for(unsigned i=0;i<3;++i)m.Write(sp-16+4*i,regs[4+i]);
    m.Write(sp-4,regs[14]);regs[13]=sp-16;
}

}
