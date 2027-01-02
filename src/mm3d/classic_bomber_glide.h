// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <iterator>
#include "mm3d/classic_bomber_locations.h"
#include "mm3d/guest_layout.h"

namespace MM3D::ClassicBomberGlide {

using U32 = std::uint32_t;
constexpr U32 FirstSVC = 0xfff978;

enum Site { SavePlay, Spawn, FinishInit, Update };

struct InstructionSite {
    U32 pc, word;
};

constexpr InstructionSite Sites[]{
    {0x3f74f8, 0xe2845c0b},
    {0x3f764c, 0xe5840b60},
    {0x3f7650, 0xe28dd014},
    {0x453da8, 0xe5942b60},
};

constexpr U32 SpawnActor = 0x22074c, ChangeAnim = 0x2f7130, Wander = 0x56e5ec;
constexpr U32 Surprise = 0x556fa0;
constexpr U32 Move = 0x453db8, CuccoUpdate = 0x3a0a18;
constexpr InstructionSite Guards[]{
    {0x3f73fc, 0xe1a05001},    {0x3f7654, 0xe8bd80f0},   {0x3f7678, Wander},
    {SpawnActor, 0xe92d4070},  {ChangeAnim, 0xe92d4070}, {Wander, 0xe92d4ff0},
    {Move, 0xe1a00007},        {0x453dcc, 0xe5940bc0},   {0x453e08, 0xed800a0a},
    {CuccoUpdate, 0xe92d4ff3}, {0x27c94c, 0xed900abe},   {0x67f51c, CuccoUpdate},
    {0x3f7538, 0xe3a06000},    {0x6241b8, 0x01040c0d},   {0x56ea48, Surprise},
    {Surprise, 0xe92d4ff0},    {0x56e9cc, 0xebf621d7},
};

constexpr U32 Instruction(U32 pc, U32 word) {
    for (U32 i = 0; i < std::size(Sites); ++i)
        if (pc == Sites[i].pc && word == Sites[i].word)
            return 0xef000000 | (FirstSVC + i);
    return word;
}

template <class Memory>
bool CodeMatches(Memory& code) {
    for (auto s : Sites)
        if (code.Read(s.pc) != s.word)
            return false;
    for (auto s : Guards)
        if (code.Read(s.pc) != s.word)
            return false;
    return true;
}

constexpr U32 Bits(float value) {
    return std::bit_cast<U32>(value);
}

template <class Memory>
bool Rooftop(Memory& memory, U32 actor) {
    // Match the restored East Town placement, even when another hider uses the same role.
    return ClassicBomberLocations::enabled && memory.Read16(actor) == 0x20e &&
           memory.Read16(actor + 0x1c) == 0x0b22 && memory.Read32(actor + 8) == Bits(1291) &&
           memory.Read32(actor + 12) == Bits(300) && memory.Read32(actor + 16) == Bits(-808);
}

constexpr U32 Action = 0xb60, State = 0xba6, Step = 0xba8, Bird = 0xbc0;
constexpr U32 Speed = 0x70, Gravity = 0x74;
constexpr U32 Cucco = 0x11;

// State zero already attaches the bird above the Bomber after native movement.
// Keep the flight phase on this actor so reloads and savestates need no host state.
template <class Memory>
bool Carry(Memory& memory, U32 actor, U32 play) {
    const U32 bird = memory.Read32(actor + Bird);
    const bool live =
        bird && memory.Read16(bird) == Cucco && memory.Read32(bird + ActorField::Update) == CuccoUpdate;
    const bool ground = memory.Read8(actor + 0x94) & 1;
    const bool hit = memory.Read8(actor + 0xbd5) & 2;
    const auto step = memory.Read16(actor + Step);
    // Step zero waits. Count the run-up so even a blocked ledge can't stall the hunt.
    constexpr int airborne = 90;
    if (!live || hit || (ground && step >= airborne)) {
        if (live)
            memory.Write32(bird + 0x6f8, Bits(90000)); // En_Niw's held-Cucco release signal
        memory.Write32(actor + Bird, 0);
        // Mirror the native surprise transition at 56e9d0. Face Link and
        // anchor the escape to the landing spot instead of the rooftop.
        memory.Write8(actor + 0xbd5, memory.Read8(actor + 0xbd5) & ~2u);
        const auto yaw = memory.Read16(actor + 0x96);
        memory.Write16(actor + 50, yaw);
        memory.Write16(actor + 0xbb2, yaw + 0x8000);
        for (U32 offset : {0u, 4u, 8u})
            memory.Write32(actor + 0xb7c + offset, memory.Read32(actor + 36 + offset));
        memory.Write16(actor + 0xbb0, 0);
        memory.Write16(actor + State, 5);
        memory.Write32(actor + Action, Surprise);
        memory.Write16(actor + Step, 0);
        memory.Write32(actor + Speed, 0);
        memory.Write32(actor + Gravity, Bits(-2));
        return false;
    }

    const auto value = [&](U32 at) { return std::bit_cast<float>(memory.Read32(at)); };
    if (!step) {
        const U32 player = memory.Read32(play + PlayField::Player);
        if (!ground || !player || value(actor + 0x9c) >= 200 ||
            std::abs(value(player + 40) - value(actor + 40)) >= 40)
            return true;
    }
    memory.Write16(actor + Step, ground ? step + 1 : airborne);
    const float speed = value(actor + Speed);
    memory.Write32(actor + Speed, Bits(speed + std::min(2.0f, (6.0f - speed) * 0.5f)));
    return true;
}

template <class Memory, class Registers, class FloatRegisters>
void Handle(Memory& memory, Registers& regs, FloatRegisters& fp, U32 site) {
    const U32 actor = regs[4], sp = regs[13];
    switch (site) {
    case SavePlay:
        // Init has finished using its 20 bytes of outgoing arguments. Preserve
        // play across the native minigame and already-caught checks.
        if (Rooftop(memory, actor))
            memory.Write32(sp + 16, regs[5]);
        regs[5] = actor + 0xb00;
        break;
    case Spawn: {
        memory.Write32(actor + Action, regs[0]);
        if (!Rooftop(memory, actor))
            break;
        const U32 play = memory.Read32(sp + 16);
        regs[0] = play + 0x20b0;
        regs[1] = play;
        regs[2] = Cucco;
        regs[3] = 0;
        fp[0] = memory.Read32(actor + 36);
        fp[1] = Bits(std::bit_cast<float>(memory.Read32(actor + 40)) + 30);
        fp[2] = memory.Read32(actor + 44);
        memory.Write32(sp, static_cast<std::int16_t>(memory.Read16(actor + 50)));
        memory.Write32(sp + 4, 0);
        memory.Write32(sp + 8, 2); // held Cucco
        memory.Write32(sp + 12, 1);
        regs[6] = 1; // normally zero here, preserved by Actor_Spawn
        regs[14] = Sites[FinishInit].pc;
        regs[15] = SpawnActor;
        break;
    }
    case FinishInit:
        if (regs[6] == 1 && Rooftop(memory, actor)) {
            regs[6] = 0;
            if (regs[0] && memory.Read16(regs[0]) == Cucco) {
                memory.Write32(actor + Bird, regs[0]);
                memory.Write16(actor + State, 0);
                memory.Write32(actor + Gravity, Bits(-0.1f));
                regs[0] = actor;
                regs[1] = 11; // csn_fly
                fp[0] = Bits(1);
                regs[14] = Sites[FinishInit].pc;
                regs[15] = ChangeAnim;
                return;
            }
        }
        regs[13] += 20;
        break;
    case Update:
        regs[2] = memory.Read32(actor + Action);
        if (regs[2] != Wander || memory.Read16(actor + State) != 0 || !Rooftop(memory, actor))
            break;
        // Run the rest of Update normally, including movement and collision.
        if (Carry(memory, actor, regs[6])) {
            regs[15] = Move;
        } else {
            regs[0] = actor;
            regs[1] = 6;
            fp[0] = Bits(1);
            regs[14] = Move;
            regs[15] = ChangeAnim;
        }
        break;
    }
}
} // namespace MM3D::ClassicBomberGlide
