// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/actor_draw_distance.h"

namespace MM3D::PropDrawDistance {

using U32 = std::uint32_t;
inline std::atomic<float> multiplier{1.f};

// Verified native profiles: En_Kusa65 and En_Kusa2 10A,
// category6, En_Kanban (signs) 78, En_Ishi (rocks) 7C/category6,
// Obj_Yasi (Great Bay palms) 1CB/category6 and Obj_Etcetera (Deku flowers) 11B/category1.
// Obj_Bombiwa (bombable boulders) 67, Obj_Comb (beehives) 9A and
// En_Gs (Gossip Stones) A1 are category 6.
// Woodfall also uses Obj_Lotus (background), Obj_Warpstone (item action)
// and En_Box (chest). Each uses the shared visibility test.
// Never extend every prop (bombs, puzzles, effects, etc.).
inline bool Eligible(U32 header) {
    const unsigned id = header & 0xffff, category = (header >> 16) & 255;
    return (category == 6 && (id == 0x65 || id == 0x67 || id == 0x78 || id == 0x7c || id == 0x9a ||
                              id == 0xa1 || id == 0x10a || id == 0x1cb)) ||
           (category == 1 && (id == 0x11b || id == 0x14d)) ||
           // En_Elforg and En_Elfbub are separate actors. Extend both together.
           (category == 7 && (id == 0x145 || id == 0x1b2)) || (category == 8 && id == 0x146) ||
           (category == 11 && id == 0x06);
}

template <class Memory>
U32 Apply(Memory& memory, U32 actor, U32 original, float factor) {
    if (ActorDrawDistance::Clamp(factor) == 1.f || actor < 0x100000 || actor > 0x3ffffe00)
        return original;
    const auto header = memory.Read(actor);
    return header && Eligible(*header) ? ActorDrawDistance::ScaleDistance(original, factor)
                                       : original;
}

// Bush draw functions ALSO impose an explicit 1200..1300 fade window.
// Move that window outward, preserving its 100-unit width and native alpha,
// water handling, sway distances, positions, collisions and cut/regrow states.
// Constants load into R1/R0/S2; no game data is written. Both game builds
// have identical instruction sequences, at the verified addresses below.
constexpr U32 FirstSVC = 0xfffe74;

struct Hook {
    U32 pc, stock_pc, word;
    unsigned reg;
    bool floating;
    float value;
    float fade_start = 1200.f;
};

constexpr std::array<Hook, 12> Hooks{{
    {0x4cb0f8, 0x4cb240, 0xe59f1194, 1, false, 1200.f},
    {0x4cb10c, 0x4cb254, 0xe59f0184, 0, false, 1300.f},
    {0x4cb230, 0x4cb378, 0xed9f1a1f, 2, true, 1300.f},
    {0x5094fc, 0x50965c, 0xe59f1208, 1, false, 1200.f},
    {0x509654, 0x5097b4, 0xe59f10cc, 1, false, 1300.f},
    {0x509698, 0x5097f8, 0xed9f1a23, 2, true, 1300.f},
    // Obj_Bombiwa's intact boulder and its alternate model use a 2200..2300 fade.
    {0x48728c, 0x4873e4, 0xe59f110c, 1, false, 2200.f, 2200.f},
    {0x4872a0, 0x4873f8, 0xe59f00fc, 0, false, 2300.f, 2200.f},
    {0x48730c, 0x487464, 0xed9f1a25, 2, true, 2300.f, 2200.f},
    {0x4a8018, 0x4a8160, 0xe59f1200, 1, false, 2200.f, 2200.f},
    // The second model computes its upper bound by adding to the float bits.
    {0x4a802c, 0x4a8174, 0xe2811919, 1, false, 2300.f, 2200.f},
    {0x4a809c, 0x4a81e4, 0xeddf0a60, 1, true, 2300.f, 2200.f},
}};

constexpr std::array<U32, 12> BushStart{0xed940a3e, 0xe59f1194, 0xee100a10, 0xe1500001,
                                        0xda000005, 0xe5d41258, 0xe59f0184, 0xe3110001,
                                        0x1e101a10, 0x11500001, 0xda00003f, 0xe59f0174};
constexpr std::array<U32, 9> BushFade{0xee101a10, 0xe1510000, 0xaafffff9, 0xe594025c, 0xed9f1a1f,
                                      0xeddf0a1f, 0xe3500000, 0xee310a40, 0xee208a20};
constexpr std::array<U32, 4> CircleStart{0xe59f1208, 0xe59400f8, 0xe1500001, 0xca000051};
constexpr std::array<U32, 3> CircleEnd{0xe59f10cc, 0xe1510000, 0xdafffff9};
constexpr std::array<U32, 8> CircleFade{0xedd40a3e, 0xed9f1a23, 0xed9f0a23, 0xe5940294,
                                        0xee710a60, 0xe3500000, 0xee200a80, 0xeebd8ac0};
constexpr std::array<U32, 11> BoulderStart{0xed940a3e, 0xe59f110c, 0xee100a10, 0xe1500001,
                                           0xda000005, 0xe5d412c3, 0xe59f00fc, 0xe3110001,
                                           0x1e101a10, 0x11500001, 0xda00000f};
constexpr std::array<U32, 7> BoulderFade{0xe59f10a4, 0xed9f1a25, 0xeddf1a25, 0xeddf0a25,
                                         0xee310a40, 0xee208a21, 0xee180a10};
constexpr std::array<U32, 11> AlternateBoulderStart{0xed940a3e, 0xe59f1200, 0xee100a10, 0xe1500001,
                                                    0xda000005, 0xe5d402c3, 0xe2811919, 0xe3100001,
                                                    0x1e100a10, 0x11510000, 0xda000012};
constexpr std::array<U32, 7> AlternateBoulderFade{0xe59f118c, 0xeddf0a60, 0xed9f1a60, 0xee300ac0,
                                                  0xee208a01, 0xee180a10, 0xe1510000};

inline U32 Instruction(U32 pc, U32 word) {
    for (unsigned i = 0; i < Hooks.size(); ++i)
        if ((pc == Hooks[i].pc || pc == Hooks[i].stock_pc) && word == Hooks[i].word)
            return 0xef000000 | (FirstSVC + i);
    return word;
}

template <class Memory, std::size_t N>
bool Matches(Memory& memory, U32 at, const std::array<U32, N>& words) {
    for (unsigned i = 0; i < N; ++i)
        if (memory.Read(at + 4 * i) != std::optional<U32>(words[i]))
            return false;
    return true;
}

template <class Memory>
bool CodeMatches(Memory& memory, U32 pc) {
    for (unsigned i = 0; i < Hooks.size(); ++i) {
        const auto& h = Hooks[i];
        if (pc != h.pc && pc != h.stock_pc)
            continue;
        const U32 offset = pc == h.pc ? 0 : h.stock_pc - h.pc;
        if (i < 3)
            return Matches(memory, 0x4cb0f4 + offset, BushStart) &&
                   Matches(memory, 0x4cb220 + offset, BushFade) &&
                   memory.Read(0x4cb294 + offset) == std::optional<U32>(0x44960000) &&
                   memory.Read(0x4cb298 + offset) == std::optional<U32>(0x44a28000) &&
                   memory.Read(0x4cb2b4 + offset) == std::optional<U32>(0x44a28000) &&
                   memory.Read(0x4cb2b8 + offset) == std::optional<U32>(0x3c23d70b);
        if (i < 6)
            return Matches(memory, 0x5094fc + offset, CircleStart) &&
                   Matches(memory, 0x509654 + offset, CircleEnd) &&
                   Matches(memory, 0x509694 + offset, CircleFade) &&
                   memory.Read(0x50970c + offset) == std::optional<U32>(0x44960000) &&
                   memory.Read(0x509728 + offset) == std::optional<U32>(0x44a28000) &&
                   memory.Read(0x50972c + offset) == std::optional<U32>(0x44a28000) &&
                   memory.Read(0x509730 + offset) == std::optional<U32>(0x40233333);
        if (i < 9)
            return Matches(memory, 0x487288 + offset, BoulderStart) &&
                   Matches(memory, 0x487308 + offset, BoulderFade) &&
                   Matches(memory, 0x4873a0 + offset,
                           std::array<U32, 4>{0x45098000, 0x450fc000, 0x450fc000, 0x40233333});
        return Matches(memory, 0x4a8014 + offset, AlternateBoulderStart) &&
               Matches(memory, 0x4a8098 + offset, AlternateBoulderFade) &&
               Matches(memory, 0x4a8220 + offset,
                       std::array<U32, 3>{0x45098000, 0x450fc000, 0x40233333});
    }
    return false;
}

inline U32 Threshold(float native, float factor, float fade_start = 1200.f) {
    return std::bit_cast<U32>(native + fade_start * (ActorDrawDistance::Clamp(factor) - 1.f));
}

template <class Registers, class Floats>
void Load(unsigned index, Registers& regs, Floats& floats, float factor) {
    if (index >= Hooks.size())
        return;
    const auto& h = Hooks[index];
    const auto value = Threshold(h.value, factor, h.fade_start);
    if (h.floating)
        floats[h.reg] = value;
    else
        regs[h.reg] = value;
}
}
