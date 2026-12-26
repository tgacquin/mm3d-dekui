// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <iterator>
#include "mm3d/classic_bomber_locations.h"

namespace MM3D::ClassicBomberGlide {
using U32 = std::uint32_t;
constexpr U32 FirstSVC = 0xfff978;
enum Site { SavePlay, Spawn, FinishInit, Update };
struct InstructionSite {
    U32 pc, word;
};
constexpr InstructionSite Sites[]{
    {0x3f74f8, 0xe2845c0b}, {0x3f764c, 0xe5840b60},
    {0x3f7650, 0xe28dd014}, {0x453da8, 0xe5942b60},
};
constexpr U32 SpawnActor = 0x22074c, ChangeAnim = 0x2f7130, Wander = 0x56e5ec;
constexpr U32 Surprise = 0x556fa0;
constexpr U32 Move = 0x453db8, CuccoUpdate = 0x3a0a18;
constexpr InstructionSite Guards[]{
    {0x3f73fc, 0xe1a05001}, {0x3f7654, 0xe8bd80f0}, {0x3f7678, Wander},
    {SpawnActor, 0xe92d4070}, {ChangeAnim, 0xe92d4070}, {Wander, 0xe92d4ff0},
    {Move, 0xe1a00007}, {0x453dcc, 0xe5940bc0}, {0x453e08, 0xed800a0a},
    {CuccoUpdate, 0xe92d4ff3}, {0x27c94c, 0xed900abe}, {0x67f51c, CuccoUpdate},
    {0x3f7538, 0xe3a06000}, {0x6241b8, 0x01040c0d}, {0x56ea48, Surprise},
    {Surprise, 0xe92d4ff0}, {0x56e9cc, 0xebf621d7},
};

constexpr U32 Instruction(U32 pc, U32 word) {
    for (U32 i = 0; i < std::size(Sites); ++i)
        if (pc == Sites[i].pc && word == Sites[i].word)
            return 0xef000000 | (FirstSVC + i);
    return word;
}

template <class M>
bool CodeMatches(M& code) {
    for (auto s : Sites)
        if (code.Read(s.pc) != s.word) return false;
    for (auto s : Guards)
        if (code.Read(s.pc) != s.word) return false;
    return true;
}

constexpr U32 Bits(float value) {
    return std::bit_cast<U32>(value);
}

template <class M>
bool Rooftop(M& m, U32 actor) {
    // Match the restored East Town placement, even when another hider uses the same role.
    return ClassicBomberLocations::enabled && m.Read16(actor) == 0x20e &&
           m.Read16(actor + 0x1c) == 0x0b22 && m.Read32(actor + 8) == Bits(1291) &&
           m.Read32(actor + 12) == Bits(300) && m.Read32(actor + 16) == Bits(-808);
}

constexpr U32 Action = 0xb60, State = 0xba6, Step = 0xba8, Bird = 0xbc0;
constexpr U32 Speed = 0x70, Gravity = 0x74;
constexpr U32 Cucco = 0x11;

// State zero already attaches the bird above the Bomber after native movement.
// Keep the flight phase on this actor so reloads and savestates need no host state.
template <class M>
bool Carry(M& m, U32 actor, U32 play) {
    const U32 bird = m.Read32(actor + Bird);
    const bool live = bird && m.Read16(bird) == Cucco && m.Read32(bird + 0x140) == CuccoUpdate;
    const bool ground = m.Read8(actor + 0x94) & 1;
    const bool hit = m.Read8(actor + 0xbd5) & 2;
    const auto step = m.Read16(actor + Step);
    // Step zero waits. Count the run-up so even a blocked ledge can't stall the hunt.
    constexpr int airborne = 90;
    if (!live || hit || (ground && step >= airborne)) {
        if (live)
            m.Write32(bird + 0x6f8, Bits(90000)); // En_Niw's held-Cucco release signal
        m.Write32(actor + Bird, 0);
        // Mirror the native surprise transition at 56e9d0. Face Link and
        // anchor the escape to the landing spot instead of the rooftop.
        m.Write8(actor + 0xbd5, m.Read8(actor + 0xbd5) & ~2u);
        const auto yaw = m.Read16(actor + 0x96);
        m.Write16(actor + 50, yaw);
        m.Write16(actor + 0xbb2, yaw + 0x8000);
        for (U32 offset : {0u, 4u, 8u})
            m.Write32(actor + 0xb7c + offset, m.Read32(actor + 36 + offset));
        m.Write16(actor + 0xbb0, 0);
        m.Write16(actor + State, 5);
        m.Write32(actor + Action, Surprise);
        m.Write16(actor + Step, 0);
        m.Write32(actor + Speed, 0);
        m.Write32(actor + Gravity, Bits(-2));
        return false;
    }

    const auto value = [&](U32 at) { return std::bit_cast<float>(m.Read32(at)); };
    if (!step) {
        const U32 player = m.Read32(play + 0x20dc);
        if (!ground || !player || value(actor + 0x9c) >= 200 ||
            std::abs(value(player + 40) - value(actor + 40)) >= 40)
            return true;
    }
    m.Write16(actor + Step, ground ? step + 1 : airborne);
    const float speed = value(actor + Speed);
    m.Write32(actor + Speed, Bits(speed + std::min(2.0f, (6.0f - speed) * 0.5f)));
    return true;
}

template <class M, class R, class F>
void Handle(M& m, R& r, F& fp, U32 site) {
    const U32 actor = r[4], sp = r[13];
    switch (site) {
    case SavePlay:
        // Init has finished using its 20 bytes of outgoing arguments. Preserve
        // play across the native minigame and already-caught checks.
        if (Rooftop(m, actor))
            m.Write32(sp + 16, r[5]);
        r[5] = actor + 0xb00;
        break;
    case Spawn: {
        m.Write32(actor + Action, r[0]);
        if (!Rooftop(m, actor)) break;
        const U32 play = m.Read32(sp + 16);
        r[0] = play + 0x20b0;
        r[1] = play;
        r[2] = Cucco;
        r[3] = 0;
        fp[0] = m.Read32(actor + 36);
        fp[1] = Bits(std::bit_cast<float>(m.Read32(actor + 40)) + 30);
        fp[2] = m.Read32(actor + 44);
        m.Write32(sp, static_cast<std::int16_t>(m.Read16(actor + 50)));
        m.Write32(sp + 4, 0);
        m.Write32(sp + 8, 2); // held Cucco
        m.Write32(sp + 12, 1);
        r[6] = 1; // normally zero here, preserved by Actor_Spawn
        r[14] = Sites[FinishInit].pc;
        r[15] = SpawnActor;
        break;
    }
    case FinishInit:
        if (r[6] == 1 && Rooftop(m, actor)) {
            r[6] = 0;
            if (r[0] && m.Read16(r[0]) == Cucco) {
                m.Write32(actor + Bird, r[0]);
                m.Write16(actor + State, 0);
                m.Write32(actor + Gravity, Bits(-0.1f));
                r[0] = actor;
                r[1] = 11; // csn_fly
                fp[0] = Bits(1);
                r[14] = Sites[FinishInit].pc;
                r[15] = ChangeAnim;
                return;
            }
        }
        r[13] += 20;
        break;
    case Update:
        r[2] = m.Read32(actor + Action);
        if (r[2] != Wander || m.Read16(actor + State) != 0 || !Rooftop(m, actor))
            break;
        // Run the rest of Update normally, including movement and collision.
        if (Carry(m, actor, r[6])) {
            r[15] = Move;
        } else {
            r[0] = actor;
            r[1] = 6;
            fp[0] = Bits(1);
            r[14] = Move;
            r[15] = ChangeAnim;
        }
        break;
    }
}
} // namespace MM3D::ClassicBomberGlide
