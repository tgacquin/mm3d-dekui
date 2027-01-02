// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <array>
#include <atomic>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <random>

namespace MM3D::Fisherman {

using U32 = std::uint32_t;
inline std::atomic_bool enabled{false};

struct Layout {
    U32 timer, landing, score;
};
constexpr Layout Layouts[]{{0x4292cc, 0x39c570, 0x49e364}, {0x429424, 0x39c538, 0x49e4bc}};
constexpr U32 TimerWord = 0xe3a01078;   // MOV r1, #120 before StartTimer(4, seconds)
constexpr U32 LandingWord = 0x0a000035; // BEQ after recording the island under Link
constexpr U32 ScoreWord = 0x2a000011;   // BHS to the win path after CMP r0, #20
constexpr U32 AirOffset = 0x64;        // Relative to the landing branch
constexpr U32 AirWord = 0xe1a00006;    // MOV r0, r6 after loading player ground flags
constexpr U32 ScoreSVC = 0xfff958, AirSVC = 0xfff959;
constexpr U32 TimerSVC = 0xfff956, LandingSVC = 0xfff957;

constexpr U32 Instruction(U32 pc, U32 word) {
    if (word == TimerWord && (pc == Layouts[0].timer || pc == Layouts[1].timer))
        return 0xef000000 | TimerSVC;
    if (word == LandingWord && (pc == Layouts[0].landing || pc == Layouts[1].landing))
        return 0x0f000000 | LandingSVC; // SVCEQ leaves the normal scoring path alone.
    if (word == AirWord && (pc == Layouts[0].landing - AirOffset || pc == Layouts[1].landing - AirOffset))
        return 0xef000000 | AirSVC;
    if (word == ScoreWord && (pc == Layouts[0].score || pc == Layouts[1].score))
        return 0x2f000000 | ScoreSVC;
    return word;
}

template <class Memory>
bool CodeMatches(Memory& code, U32 pc) {
    for (auto [timer, landing, score] : Layouts) {
        if (pc != timer && pc != landing && pc != score && pc != landing - AirOffset)
            continue;
        return code.Read(score - 12) == 0xe59f128c && code.Read(score - 8) == 0xe1d009b8 &&
               code.Read(score - 4) == 0xe3500014 && code.Read(score) == ScoreWord &&
               code.Read(score + 4) == 0xe3a02000 &&
               code.Read(timer - 4) == 0xe5c012aa && code.Read(timer) == TimerWord &&
               code.Read(timer + 4) == 0xe3a00004 && code.Read(timer + 8) == 0xebfe3af5 &&
               code.Read(landing - 0x68) == 0xe1d619b4 && code.Read(landing - AirOffset) == AirWord &&
               code.Read(landing - 0x60) == 0xe3e05000 && code.Read(landing - 0x5c) == 0xe3110002 &&
               code.Read(landing - 0x40) == 0xe3110080 && code.Read(landing - 0x10) == 0xe5940bac &&
               code.Read(landing - 12) == 0xe3750001 && code.Read(landing - 8) == 0xe5845bac &&
               code.Read(landing - 4) == 0x11550000 && code.Read(landing) == LandingWord &&
               code.Read(landing + 0x48) == 0xe59f12e0 && code.Read(landing + 0x4c) == 0xe1c8aab8 &&
               code.Read(landing + 0x60) == 0xe5941320 && code.Read(landing + 0x70) == 0xe5840320 &&
               code.Read(landing + 0xdc) == 0xe1d80ab8 && code.Read(landing + 0x330) == 0xaaaaaaab;
    }
    return false;
}

// SVCHS only runs for scores of at least 20. The original branch target
// is 18 instructions past the resume address. Fall through for 20 and 21.
template <class Registers>
void HandleScore(Registers& regs) {
    if (!enabled.load() || regs[0] >= 22)
        regs[15] += 0x48;
}

// En_Jgame_Tsn stores the center island's convex path immediately after
// the four torch paths. Only X and Z matter for the game's island test.
template <class Read>
bool OnCenter(U32 fisherman, U32 player, Read read) {
    const auto path = read(fisherman + 0x300);
    const auto x = read(player + 0x24), z = read(player + 0x2c);
    if (!path || !*path || *path > 0xffffffe8 || read(fisherman + 0x304) != 4 || !x || !z)
        return false;
    const float px = std::bit_cast<float>(*x), pz = std::bit_cast<float>(*z);
    if (!std::isfinite(px) || !std::isfinite(pz))
        return false;

    // Two packed Vec3s points occupy three words.
    std::array<std::int16_t, 12> points{};
    for (unsigned i = 0; i < 6; ++i) {
        const auto word = read(*path + 4 * i);
        if (!word)
            return false;
        points[2 * i] = static_cast<std::int16_t>(*word);
        points[2 * i + 1] = static_cast<std::int16_t>(*word >> 16);
    }
    bool positive = false, negative = false;
    for (unsigned i = 0; i < 12; i += 3) {
        const unsigned j = (i + 3) % 12;
        const float cross = (points[j] - points[i]) * (pz - points[i + 2]) -
                            (points[j + 2] - points[i + 2]) * (px - points[i]);
        positive |= cross > 0;
        negative |= cross < 0;
    }
    return positive != negative;
}

inline unsigned Roll(unsigned outcomes) {
    static thread_local std::minstd_rand generator{
        static_cast<U32>(std::chrono::steady_clock::now().time_since_epoch().count())};
    return std::uniform_int_distribution<unsigned>(0, outcomes - 1)(generator);
}

// Six winning rolls divide evenly over two destinations, or three if the
// island Link left is still lit. The native code skips the lit island itself.
template <class Registers, class Read, class Random>
void TrySwitch(Registers& regs, U32 previous, U32 target, unsigned outcomes, Read read, Random roll) {
    const auto lit = read(regs[4] + 0x320);
    if (!lit || *lit >= 4 || previous >= 4)
        return;
    const unsigned choice = roll(outcomes);
    if (choice >= 6)
        return;
    unsigned rank = choice % (*lit == previous ? 3 : 2);
    if (*lit != previous && rank >= previous - (previous > *lit))
        ++rank;
    // Rejoin after the game's RNG call, bypassing the score increment.
    // The game resets the timer and updates all four flames.
    regs[0] = rank;
    regs[15] = target;
}

struct Jump {
    unsigned remaining{};

    template <class Registers, class Read, class Random>
    void Update(Registers& regs, Read read, Random roll) {
        regs[0] = regs[6]; // Original MOV
        const U32 flags = regs[1];
        constexpr U32 ground = 1 | 2 | 128, water = 32 | 64;
        if (!enabled.load() || (flags & water)) {
            remaining = 0;
        } else if (flags & ground) {
            // The game records the island later in this update and retains
            // it until the next landing. Center and non-game islands are -1.
            remaining = 6;
        } else if (remaining && --remaining == 0) {
            const U32 previous = read(regs[4] + 0xbac).value_or(0xffffffff);
            TrySwitch(regs, previous, regs[15] + AirOffset + 0x44, 30, read, roll);
        }
    }
};

template <class Registers, class Read, class Random>
void HandleLanding(Registers& regs, Read read, Random roll) {
    const U32 resume = regs[15];
    regs[15] = resume + 0xd8; // Original BEQ destination, increment the torch timer.
    const U32 previous = regs[0], fisherman = regs[4], player = regs[6];
    if (!enabled.load() || previous >= 4 || regs[5] != 0xffffffff ||
        !(read(player + 0x94).value_or(0) & 2) || !OnCenter(fisherman, player, read))
        return;
    TrySwitch(regs, previous, resume + 0x44, 12, read, roll);
}

} // namespace MM3D::Fisherman
