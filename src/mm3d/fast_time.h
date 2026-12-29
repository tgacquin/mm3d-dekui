// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <optional>
#include "mm3d/guest_addresses.h"

namespace MM3D::FastTime {

using U32 = std::uint32_t;
inline std::atomic_bool enabled{false}, stop_in_dungeons{false};
constexpr U32 FirstSVC = 0xfffb40;
constexpr U32 StaticPointer = GuestAddress::GraphicsManagerPointer;
constexpr U32 Common = GuestAddress::ActiveSave;
constexpr U32 ExtraTimeSpeed =
    Common + 0x10; // SaveData::extra_time_speed is -1 during Inverted Time.
constexpr U32 SceneSpeedOffset = 0x86b2;
constexpr U32 UpdatePC = 0x172a24;
constexpr U32 ScenePC = 0x40c660;
constexpr U32 InvertedPC = 0x7cfb84;

struct Hook {
    U32 pc, word;
};

constexpr std::array Hooks{
    Hook{UpdatePC, 0xe1d023b2},   // LDRH r2,[r0,#0x32]
    Hook{ScenePC, 0xe1c063b2},    // STRH r6,[r0,#0x32]
    Hook{InvertedPC, 0xe1d432b0}, // LDRH r3,[r4,#0x20]
};

struct Signature {
    U32 start, size, hash;
};

constexpr std::array Signatures{
    Signature{0x172a18, 0x50, 0x99b0405d}, // Native clock + schedule updates, Restoration call
    Signature{0x40c5e4, 0x80, 0x321e311e}, // Scene rate / pre-ocarina override
    Signature{0x7cfb38, 0x68, 0x35301c59}, // Restoration's fractional Inverted Song correction
    Signature{0x201060, 0x14, 0xecd988e7}, // Item lookup used by the native first-cycle check
};

inline U32 Instruction(U32 pc, U32 word) {
    for (U32 i = 0; i < Hooks.size(); ++i)
        if (pc == Hooks[i].pc && word == Hooks[i].word)
            return 0xef000000u | (FirstSVC + i);
    return word;
}

template <class Memory>
bool CodeMatches(Memory& memory) {
    for (const auto& signature : Signatures) {
        U32 hash = 2166136261u;
        for (U32 offset = 0; offset < signature.size; offset += 4) {
            const auto word = memory.Read(signature.start + offset);
            if (!word)
                return false;
            for (unsigned byte = 0; byte < 4; ++byte)
                hash = (hash ^ ((*word >> (byte * 8)) & 255u)) * 16777619u;
        }
        if (hash != signature.hash)
            return false;
    }
    return true;
}

template <class Memory>
std::optional<U32> Half(Memory& memory, U32 at) {
    const auto word = memory.Read(at & ~3u);
    if (!word)
        return std::nullopt;
    return (*word >> ((at & 2u) * 8u)) & 0xffffu;
}

template <class Memory>
void StoreHalf(Memory& memory, U32 at, U32 value) {
    const auto word = memory.Read(at & ~3u);
    if (!word)
        return;
    const auto shift = (at & 2u) * 8u;
    memory.Write(at & ~3u, (*word & ~(0xffffu << shift)) | ((value & 0xffffu) << shift));
}

// Native scene setup changes nonzero scene speed to 5 before obtaining the ocarina.
// It then rounds scene_speed * 2/3: the usual 3 becomes 2, first-cycle 5 becomes 3.
// Keep the scene value intact so disabling the option can recover its native rate.
inline U32 LiveRate(U32 current, U32 scene, bool fast) {
    if ((current != 2 && current != 3) || (scene != 3 && scene != 5))
        return current;
    return fast || scene == 5 ? 3u : 2u;
}

// MM3D SceneId values for each main temple and its boss arena.
constexpr bool TempleScene(U32 scene) {
    switch (scene) {
    case 0x1b:
    case 0x1f: // Woodfall, Odolwa
    case 0x21:
    case 0x44: // Snowhead, Goht
    case 0x49:
    case 0x5f: // Great Bay, Gyorg
    case 0x16:
    case 0x18:
    case 0x36: // Stone Tower (both orientations), Twinmold
        return true;
    default:
        return false;
    }
}

constexpr U32 AfterClockTick = 0x172a68; // native clock-paused branch destination

template <class Memory, class Registers>
void Update(Memory& memory, Registers& regs, U32 svc, bool fast, bool stop_in_temples) {
    if (svc == FirstSVC) {
        const auto speed = Half(memory, regs[0] + 0x32);
        if (speed) {
            // Skip the ordinary clock tick as a unit, including the schedule
            // increment and inverted-song correction. Leave the configured
            // rate intact so an exit or live toggle resumes it immediately.
            if (stop_in_temples && (*speed == 2 || *speed == 3)) {
                const auto scene = Half(memory, regs[4] + 0x148);
                if (scene && TempleScene(*scene)) {
                    const auto extra = memory.Read(ExtraTimeSpeed);
                    if (extra == 0u || extra == 0xffffffffu) {
                        regs[15] = AfterClockTick;
                        return;
                    }
                }
            }
            auto rate = *speed;
            if (const auto scene = Half(memory, regs[4] + SceneSpeedOffset))
                rate = LiveRate(rate, *scene, fast);
            // Change the shared rate, not just this load: schedule/NPC consumers and
            // the second native clock update must see exactly the same increment.
            if (rate != *speed)
                StoreHalf(memory, regs[0] + 0x32, rate);
            regs[2] = rate;
        }
        regs[15] = UpdatePC + 4;
    } else if (svc == FirstSVC + 1) {
        const auto rate = regs[6] & 0xffffu;
        StoreHalf(memory, regs[0] + 0x32, fast && rate == 2 ? 3 : rate);
        regs[15] = ScenePC + 4;
    } else if (svc == FirstSVC + 2) {
        const auto time = Half(memory, regs[4] + 0x20);
        if (time)
            regs[3] = *time;
        regs[15] = InvertedPC + 4;
        if (!fast || !time || regs[4] != Common)
            return;
        const auto pointer = memory.Read(StaticPointer);
        const auto speed = pointer ? Half(memory, *pointer + 0x32) : std::nullopt;
        const auto extra = memory.Read(ExtraTimeSpeed);
        if (speed != 3u || extra != 0xffffffffu)
            return;
        // Reached only when Restoration's ShouldSlowTime() is true. Base 3 plus
        // extra -1 is 2; subtract 1 every tick to get 1/3 of the fast base rate.
        // Restoration's existing scheduled-NPC hook already returns base / 3.
        // Its event exceptions still follow the original native path.
        regs[3] = (*time - 1u) & 0xffffu;
        StoreHalf(memory, Common + 0x20, regs[3]);
        regs[15] = 0x7cfb54; // Native copy to schedule time, then return
    }
}
} // namespace MM3D::FastTime
