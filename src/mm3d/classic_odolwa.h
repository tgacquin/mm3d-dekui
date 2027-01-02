// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <array>
#include <atomic>
#include <bit>
#include <cmath>
#include "mm3d/resource_bytes.h"

namespace MM3D::ClassicOdolwa {
using ResourceBytes::U32;
inline std::atomic_bool requested{false}, enabled{false};
constexpr U32 SVC = 0xfff94e;

// Boss01 timers count gameplay updates (20 Hz on N64, 30 Hz on 3DS).
constexpr U32 Ticks(U32 frames) {
    return (frames * 3 + 1) / 2;
}

enum class Move { Wait, Dance, Kick, Bash, Horizontal, Vertical, Spin, JumpSlash, Run };

// One uniform guest draw. Split the remaining interval after the dance roll
// so the conditional probabilities are unchanged, including on a forced attack.
constexpr Move Select(float distance, float height, unsigned hp, bool forced, float roll) {
    if (!forced && distance > 450)
        return roll < .5f ? Move::JumpSlash : Move::Run;
    if (height > 200)
        return Move::Wait;
    if (!forced && roll < .2f)
        return Move::Dance;
    if (distance <= 150)
        return roll < (forced ? .5f : .6f) ? Move::Kick : Move::Bash;
    if (distance <= 250)
        return Move::Horizontal;
    return hp < 8 && roll < (forced ? .75f : .8f) ? Move::Spin : Move::Vertical;
}

enum class Reaction { Ignore, Stun, Daze, Timed, Damage, Elemental };
// The bit positions are MM3D's attack types. Keep the 3DS damage amounts
// for weapon upgrades, except for the fixed explosive and launch reactions.
constexpr Reaction Hit(unsigned type) {
    switch (type) {
    case 0: case 16: case 18: return Reaction::Stun; // Nuts and bubbles
    case 1: case 4: case 5: case 10: case 14: case 15: case 22: return Reaction::Daze;
    case 3: case 8: case 9: case 17: case 23: case 31: return Reaction::Timed;
    case 11: case 12: case 13: case 19: case 25: return Reaction::Elemental;
    case 24: return Reaction::Damage;
    default: return Reaction::Ignore;
    }
}

// Verify entire affected blocks once, after the bundled patch and regional
// relocation. JIT-only substitutions leave the code image and save untouched.
struct Block {
    U32 start, end;
    std::uint64_t hash;
};
constexpr Block Blocks[]{
    {0x20a8f8, 0x20a93c, 0x9ae3d8494b78d927ULL},
    {0x240dd4, 0x240e0c, 0xb941aeb147cd7fc2ULL},
    {0x27e194, 0x27e210, 0x3e8c6d312490bde0ULL},
    {0x290424, 0x2904bc, 0x8cdb1c6d17eca385ULL},
    {0x2904bc, 0x290e90, 0xc78be9e6bc399651ULL},
    {0x29e01c, 0x29e04c, 0x636b1ae2c1eb79d6ULL},
    {0x29e5e0, 0x29e5ec, 0x4bb9d27e3b00cd8bULL},
    {0x2a4748, 0x2a48e8, 0x944008f90dbe75caULL},
    {0x2a6ff8, 0x2a70d4, 0x1c74e1d3ca77c75aULL},
    {0x2c4818, 0x2c49d0, 0x9523c61333fcc2f9ULL},
    {0x2f7b18, 0x2f7c70, 0x7ad39b7b55f4d2d9ULL},
    {0x2fe074, 0x2fe0fc, 0x231402e8aeee7e61ULL},
    {0x308a84, 0x308aac, 0x94b01584e025aa74ULL},
    {0x30c5a4, 0x30c708, 0xac9b47ae1362f19cULL},
    {0x349368, 0x34937c, 0xfe49c91e121efd50ULL},
    {0x48e6f8, 0x48e894, 0xa5673836bfc14396ULL},
    {0x5153c8, 0x515420, 0x77eeddb7255e1f87ULL},
    {0x51689c, 0x5168c0, 0xf6dd1bc50be2e90eULL},
    {0x521e44, 0x521f24, 0x644a34013eb4b5c7ULL},
    {0x53eff8, 0x53f4c8, 0x54098ae9547c3f24ULL},
    {0x540ca0, 0x540de8, 0x4e4a82bb453aba92ULL},
    {0x55b4a8, 0x55b564, 0xbdb010cee0b84543ULL},
    {0x56438c, 0x5644e4, 0xb7418228dda1a611ULL},
    {0x5725e4, 0x572e78, 0x17f755d023f18279ULL}, // Includes the 75% spin chance.
    {0x7cf2f8, 0x7cfa4c, 0xcc3fdca06753978cULL}, // Includes the two-second Deku Nut stun.
    {0x7d0d58, 0x7d0d64, 0x5946c19c9b2bb652ULL},
    {0x7d2aa0, 0x7d2c00, 0x28197bfe10157533ULL},
};

constexpr U32 Service = 0xef000000 | SVC;
constexpr U32 Instruction(U32 pc, U32 word) {
    switch (pc) {
    // Keep the Restoration intro and arrow fix, drop its automatic retreat.
    case 0x7d2aec: return word == 0xe59533d4 ? 0xe8bd8070 : word;
    // Both yaw tests must pass. The original fallback accepted either flank
    // when the ready animation had set the guard flag to 2.
    case 0x2908c8: return word == 0xe5d4035b ? 0xea00003d : word; // b 2909c4
    case 0x2a47d0: return word == 0xe59503d4 ? 0xea000038 : word; // fresh wait after guard
    case 0x2a479c: return word == 0xe59f112c ? 0xea000007 : word; // every expired guard -> wait
    case 0x7cf8a4: return word == 0xe3a01013 ? 0xe3a0100a : word; // jmp_dam02
    case 0x27e1b0: return word == 0xebfea016 ? Service : word;
    case 0x521ef4: return word == 0xe3500064 ? 0xe35000c4 : word; // moth recovery at tick 197
    case 0x521ec8: return word == 0xe3a00064 ? 0xe3a00096 : word; // swarm lifetime
    case 0x521f0c: return word == 0xe3a00001 ? 0xe3a00000 : word; // no guarding while summoning
    case 0x7cf894: return word == 0xe3a0203c ? 0xe3a0201e : word; // damage window
    case 0x7cf4d8: return word == 0xe5d431fb ? 0xea000001 : word; // preserve lethal flags
    case 0x27e1d4: return word == 0xe3a02064 ? Service : word;
    case 0x2a708c: return word == 0xe5d40200 ? Service : word;
    case 0x2c4990: return word == 0xe18100b4 ? Service : word;
    case 0x2f7b44: return word == 0xe1500001 ? Service : word;
    case 0x2f7bb0: return word == 0xe59f10a0 ? Service : word;
    case 0x2fe0ec: return word == 0xe18260b4 ? Service : word;
    case 0x30c5cc: return word == 0xe1a00004 ? Service : word;
    case 0x30c5dc: return word == 0xe5d400bb ? Service : word;
    // Keep PlayLoop's normal playback rate instead of speeding up the ready pose.
    case 0x30c628: return word == 0xed878a04 ? 0xe1a00000 : word;
    case 0x30c654: return word == 0xe1a00004 ? Service : word;
    case 0x30c658: return word == 0xeb1310c0 ? Service : word;
    case 0x53f26c: return word == 0xe1d700b2 ? Service : word;
    case 0x55b4d4: return word == 0xed9f0a1f ? Service : word;
    case 0x55b530: return word == 0xe5940264 ? Service : word;
    case 0x564414: return word == 0xebf29937 ? Service : word;
    case 0x57268c: return word == 0xe1d409f6 ? Service : word;
    case 0x57287c: return word == 0xe3a01012 ? Service : word;
    case 0x5729f8: return word == 0xe3a01007 ? Service : word;
    case 0x572a70: return word == 0xe59f12fc ? Service : word;
    case 0x7cf300: return word == 0xe3530000 ? Service : word;
    case 0x7cf414: return word == 0xe5d430bd ? Service : word;
    case 0x7cf4c4: return word == 0xe5d430bb ? Service : word;
    case 0x7cf528: return word == 0xe2843f7e ? Service : word;
    default: return word;
    }
}

inline bool Matches(const ResourceBytes::Bytes& code) {
    constexpr U32 base = 0x100000;
    for (auto [start, end, hash] : Blocks)
        if (end - base > code.size() || ResourceBytes::Hash(code, start - base, end - base) != hash)
            return false;
    return true;
}

constexpr U32 SetupWait = 0x30c5a4, SetupJump = 0x2fe074, Random = 0x20a8f8;
constexpr U32 Timer = 0x202, Animation = 0x258, Frame = 0x264, Action = 0x13d4;
constexpr U32 Weakened = 0x27e194, Summoning = 0x53eff8;
constexpr U32 DanceRequest = 0x100, RandomWait = 100;
constexpr U32 ForceAttack = 12, Moths = 13, Dazed = 14, JumpNear = 0x100;
constexpr U32 KindMask = 0xff;

// Indexed by OdolwaWaitType in ovl_Boss_01. The original names in
// object_boss01.xml identify the clips even where Grezzo renamed them.
// MM3D lacks stop11 and stop13, so use dance_rock and dance_jump there.
enum Hazard : U32 { Bugs, Rocks, Fire, None };
struct Dance {
    U32 animation;
    Hazard hazard;
};
constexpr std::array<Dance, 14> Dances{{
    {23, None}, {34, Bugs}, {36, Bugs}, {33, Fire}, {35, Fire},
    {0, Bugs}, {1, Bugs}, {2, Fire}, {3, Fire}, {38, Rocks},
    {4, Rocks}, {36, Rocks}, {36, None}, {37, None},
}};

constexpr U32 WaitKind(bool late, U32 request, float roll) {
    if (request == DanceRequest)
        return ForceAttack;
    if (!late)
        return 0;
    if (request != RandomWait)
        return request < ForceAttack ? request : 0;
    if (!(roll >= 0.f && roll < 1.f))
        return 0;
    if (roll < .3f)
        return Moths;
    return static_cast<U32>((roll - .3f) * (11.999f / .7f));
}

// The superseded look-behind counter is local to this actor. The wait and
// weakened actions initialize it on entry. No process or room state to clear.
constexpr U32 State = 0x2318;
constexpr U32 NoCollision = 0x360, Sword = 0x358, CanGuard = 0x35b;
constexpr U32 Waiting = 0x5725e4, Counter = 0x1b20;
constexpr U32 WaitEnd = 0x572e38;

template <class Memory, class Registers, class FloatRegisters>
bool Handle(Memory& m, Registers& r, FloatRegisters& fp) {
    const U32 boss = r[4];
    const auto value = [&](U32 offset) { return std::bit_cast<float>(m.Read32(boss + offset)); };
    const auto call = [&](U32 function, U32 resume) {
        r[14] = resume;
        r[15] = function;
    };
    const auto attack = [&] {
        const auto flags = m.Read32(m.Read32(r[6] + 0x24));
        return static_cast<unsigned>(std::countr_zero(flags));
    };
    // Dynarmic advances PC past the intercepted A32 word before dispatch.
    switch (r[15] - 4) {
    case 0x30c5cc: // SetupWait. r2 still holds the caller's wait type.
        if (r[2] != DanceRequest && m.Read32(boss + 0x1fc) > Ticks(1000) && !m.Read8(boss + 0x363)) {
            r[15] = 0x30c670; // native one-shot cutscene sets the summon flag
            break;
        }
        r[8] = r[2];
        call(Random, 0x30c5dc);
        break;
    case 0x30c5dc: {
        const float roll = std::bit_cast<float>(fp[0]);
        const bool late = m.Read8(boss + 0x363) != 0;
        const auto kind = WaitKind(late, r[8], roll);
        m.Write32(boss + State, kind);
        r[8] = Dances[kind].animation;
        fp[0] = std::bit_cast<U32>(kind == Moths ? -5.f : value(0x20c) * 2.f);
        r[15] = 0x30c5fc; // play and query the same animation
        break;
    }
    case 0x30c654:
        call(Random, 0x30c658);
        break;
    case 0x30c658: {
        const U32 state = m.Read32(boss + State);
        const U32 kind = state < Dances.size() ? state : 0;
        m.Write32(boss + State, kind);
        if (kind == Moths) {
            m.Write32(boss + Action, 0x521e44);
        } else if (Dances[kind].hazard != None) {
            m.Write32(boss + Action, Summoning);
            m.Write8(boss + 0x216, Dances[kind].hazard);
        }
        m.Write32(boss + Counter, 0);
        m.Write16(boss + Timer, kind == ForceAttack ? Ticks(40) : Ticks(80));
        if (kind < ForceAttack && std::bit_cast<float>(fp[0]) * 1.999f >= 1.f)
            m.Write32(boss + State, kind | JumpNear);
        r[15] = 0x30c668;
        break;
    }
    case 0x2a708c: // Landing selects an attack within 450, otherwise a new wait.
    case 0x53f26c: { // Hazard dance, after updating the animation
        const bool landing = r[15] - 4 == 0x2a708c;
        if (!landing) {
            const U32 state = m.Read32(boss + State);
            m.Write8(boss + Sword, 1);
            const U32 kind = state & KindMask;
            if (kind <= 3) {
                m.Write8(boss + CanGuard, 1);
                m.Write8(boss + 0x35a, 1);
            }
            r[0] = m.Read16(boss + Timer);
            if ((state & JumpNear) && value(0x9c) <= 150.f) {
                r[0] = boss;
                r[1] = r[8];
                r[2] = 2;
                m.Write8(boss + CanGuard, 0);
                call(SetupJump, 0x53f3ec);
                break;
            }
            // The thrust and double slash end after one animation cycle.
            const bool single = kind == 6 || kind == 7;
            const float end = value(0x348);
            if (r[0] && (!single || (value(Frame) + 2.f / 3.f < end &&
                                      m.Read32(boss + Counter) < end * 1.5f)))
                break;
        }
        if (landing && value(0x9c) > 450.f) {
            r[2] = 100;
            r[15] = 0x2a709c;
        } else {
            // Enter the attack dispatcher with an expired timer. Its native
            // prologue owns the saved registers and stack needed by each move.
            m.Write32(boss + Action + 4, m.Read32(boss + Action));
            m.Write32(boss + Action, Waiting);
            m.Write16(boss + Timer, 0);
            m.Write32(boss + State, 0);
            r[15] = landing ? 0x2a70c0 : 0x53f3ec;
        }
        break;
    }
    case 0x564414: // No random self-stun at the end of a spin.
        r[0] = boss;
        r[1] = r[9];
        r[2] = 100;
        call(SetupWait, 0x56448c);
        break;
    case 0x2fe0ec: // Preserve any remaining follow-up lockout during jump squat.
    case 0x2c4990:
        if (m.Read16(boss + NoCollision) < Ticks(5))
            m.Write16(boss + NoCollision, Ticks(5));
        break;
    case 0x57268c: { // Wait, after tracking Link and slowing down
        const bool dance = m.Read32(boss + State) == ForceAttack;
        if (dance)
            m.Write8(boss + CanGuard, 0);
        else
            m.Write8(boss + Sword, 1);
        if ((m.Read32(boss + State) & JumpNear) && value(0x9c) <= 150.f)
            r[15] = 0x57290c; // normal jump
        else if (!m.Read16(boss + Timer))
            r[15] = 0x572a6c; // game RNG, then SelectAttack
        else
            r[15] = WaitEnd;
        break;
    }
    case 0x572a70: {
        const bool forced = m.Read32(boss + State) == ForceAttack;
        const U32 player = m.Read32(r[10] + 0xdc);
        const Move move = Select(value(0x9c), std::bit_cast<float>(m.Read32(player + 0x28)),
                                 m.Read8(boss + 0xbb), forced, std::bit_cast<float>(fp[0]));
        // Rejoin complete native setup blocks with their original locals.
        r[6] = 0;
        r[7] = boss + 0x200;
        r[8] = boss + 0x2000;
        switch (move) {
        case Move::Wait: case Move::Dance: case Move::JumpSlash:
            r[0] = boss;
            r[1] = m.Read32(r[13] + 0x1c);
            r[2] = move == Move::Wait ? 100 : move == Move::Dance ? DanceRequest : 4;
            call(move == Move::JumpSlash ? SetupJump : SetupWait, WaitEnd);
            break;
        case Move::Kick: case Move::Bash:
            r[11] = r[1] = move == Move::Kick ? 18 : 20; // jmp_kick, jmp_punch
            fp[0] = m.Read32(boss + 0x20c);
            r[15] = 0x572874;
            break;
        case Move::Horizontal: case Move::Vertical:
            r[11] = r[1] = move == Move::Horizontal ? 7 : 6; // jmp_at02, jmp_at01
            fp[0] = m.Read32(boss + 0x20c);
            if (move == Move::Vertical)
                m.Write16(boss + Timer, Ticks(20));
            r[15] = 0x5729f0;
            break;
        case Move::Spin:
            // Start jmp_spin directly, without a single frame of the 3DS
            // charge pose. PlayLoop initializes the rig and playback rate.
            m.Write32(boss + Action + 4, m.Read32(boss + Action));
            m.Write32(boss + Action, 0x56438c);
            m.Write16(boss + Timer, Ticks(120));
            m.Write8(boss + CanGuard, 0);
            m.Write16(boss + 0x210, 2);
            r[0] = boss + 0x21c;
            r[1] = 22;
            fp[0] = m.Read32(boss + 0x20c);
            call(0x51689c, WaitEnd);
            break;
        case Move::Run:
            fp[16] = std::bit_cast<U32>(.5f);
            fp[17] = std::bit_cast<U32>(-3.f);
            fp[20] = std::bit_cast<U32>(3.f);
            r[15] = 0x572dc4;
            break;
        }
        break;
    }
    case 0x57287c: case 0x5729f8:
        r[1] = r[11]; // duration query following PlayAnim
        break;
    case 0x55b4d4:
        fp[0] = std::bit_cast<U32>(m.Read32(boss + Animation) == 20 ? 10.f : 3.f);
        break;
    case 0x55b530:
        r[0] = m.Read32(boss + Frame);
        if (m.Read32(boss + Animation) == 20) {
            // Reuse the close-attack sphere with its normal damage and
            // radius. Only its center follows the shield during the bash.
            if (value(Frame) >= 11.f && value(Frame) <= 16.f) {
                for (U32 axis : {0u, 4u, 8u})
                    m.Write32(boss + 0x190c + 0x38 + axis, m.Read32(boss + 0x150c + 0x38 + axis));
                m.Write8(boss + 0x359, 1);
            }
            r[15] = 0x55b548;
        }
        break;
    case 0x2f7b44: { // After native animation advance and r5/r6 initialization
        const bool vertical = m.Read32(boss + Animation) == 6;
        const float frame = value(Frame);
        // MM3D's jmp_at02 sweeps earlier than the N64 horizontal slash.
        if (vertical || (frame >= 5.f && frame <= 10.f))
            m.Write8(boss + Sword, vertical ? 1 : 2);
        // Vertical dash uses remaining action time, not animation time.
        const auto remaining = m.Read16(boss + Timer);
        if (vertical && remaining >= Ticks(7) && remaining < Ticks(13)) {
            const float yaw = m.Read16(boss + 0x32) * (3.14159265f / 32768.f);
            m.Write32(boss + 0x364, std::bit_cast<U32>(20.f * std::sin(yaw)));
            m.Write32(boss + 0x368, std::bit_cast<U32>(20.f * std::cos(yaw)));
            r[0] = boss;
            r[1] = r[8];
            r[2] = 0;
            call(0x537f1c, 0x2f7bb0); // native dust
        } else {
            r[15] = 0x2f7bb0;
        }
        break;
    }
    case 0x2f7bb0: {
        const bool vertical = m.Read32(boss + Animation) == 6;
        const float frame = value(Frame);
        if (vertical ? (frame >= 12.f && frame <= 15.f) : (frame >= 4.f && frame <= 8.f))
            m.Write32(boss + 0x2334, 1);
        r[7] = 1;
        fp[16] = std::bit_cast<U32>(2.f / 3.f);
        fp[1] = fp[16];
        fp[0] = std::bit_cast<U32>(vertical ? 10.f : 3.f);
        r[15] = 0x2f7bd8; // sword sound frame check and native animation completion
        break;
    }
    case 0x7cf300:
        // The short contact debounce used while kicking is not damage
        // immunity. Honor the full hit cooldown while downed or stunned.
        if (r[3] && (m.Read32(r[0] + Action) == Weakened || m.Read32(r[0] + Action) == 0x56655c)) {
            r[0] = 1;
            r[15] = r[14];
        } else {
            r[15] = r[3] ? 0x7cf310 : 0x7cf308;
        }
        break;
    case 0x7cf414: { // Native collision consumed. No damage applied yet.
        r[3] = m.Read8(boss + 0xbd);
        switch (Hit(attack())) {
        case Reaction::Ignore: r[15] = 0x7cf5d8; break;
        case Reaction::Stun: r[15] = 0x7cf770; break;
        case Reaction::Daze:
            // Match the native hit path at 7cf464 when bypassing HP subtraction.
            if (const U32 swarm = m.Read32(r[8] + 0xf004))
                m.Write16(swarm + 0x1fe, 0);
            if (m.Read32(boss + Action) == Weakened && m.Read32(boss + State) == Dazed) {
                m.Write16(boss + 0x210, Ticks(15));
                r[15] = 0x7cf5d8;
            } else {
                m.Write32(boss + State, Dazed);
                m.Write16(boss + Timer, Ticks(70));
                r[15] = 0x7cf54c;
            }
            break;
        case Reaction::Timed: case Reaction::Damage: r[15] = 0x7cf460; break;
        case Reaction::Elemental: break; // native particles and freeze
        }
        break;
    }
    case 0x7cf4c4: {
        const auto type = attack();
        if (type == 3 || type == 17 || type == 31)
            r[1] = r[2] = 1;
        r[3] = m.Read8(boss + 0xbb);
        break;
    }
    case 0x7cf528: // Only reached after the normal death check.
        if (m.Read32(boss + Action) != Weakened || m.Read32(boss + State) == Dazed) {
            m.Write32(boss + State, 0);
            // The native handler compares r3 to Weakened. Daze also
            // uses that function, but still needs the first recoil here.
            r[3] = 0;
            r[15] = 0x7cf860; // eye closure and damaged animation
            // Entering damage from daze shares the same 3DS action.
            m.Write16(boss + Timer, Ticks(20));
        } else {
            if (Hit(attack()) == Reaction::Timed) {
                if (m.Read16(boss + Timer) > Ticks(5))
                    m.Write16(boss + NoCollision, Ticks(20));
                else
                    m.Write16(boss + Timer, Ticks(20));
            }
            r[15] = 0x7cf8c8;
        }
        break;
    case 0x27e1b0:
        if (m.Read32(boss + Animation) == 10 && value(Frame) >= 8.f) {
            r[0] = boss + 0x21c;
            r[1] = 13; // jmp_dm01, loop after the initial recoil
            fp[0] = m.Read32(boss + 0x20c);
            call(0x51689c, 0x27e1b4);
        } else {
            call(0x226210, 0x27e1b4);
        }
        break;
    case 0x27e1d4: // Daze ends in a random wait. Damage ends in a jump.
        r[2] = 100;
        if (m.Read32(boss + State) != Dazed) {
            r[0] = boss;
            r[1] = r[5];
            r[2] = 2;
            call(SetupJump, 0x27e1e4);
        }
        break;
    default: return false;
    }
    return true;
}
} // namespace MM3D::ClassicOdolwa
