// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <optional>
#include "mm3d/guest_addresses.h"

namespace MM3D::DeathPenalties {

using U32 = std::uint32_t;
inline std::atomic<bool> lose_rupees{false};
inline std::atomic<bool> world_ends{false};
constexpr int MaxHoursLost = 6;
inline std::atomic<int> hours_lost{0};
constexpr U32 FirstSVC = 0xfffc80;
constexpr U32 DeathPC = 0x206344, DeathWord = 0xe1c01abc;
constexpr U32 ContinuePC = 0x16fa18, ContinueWord = 0xeb00841f;
constexpr U32 SceneSoundSVC = 0xfffc7f;
constexpr U32 SceneSoundPC = 0x13852c, SceneSoundWord = 0xe1d01ab0;
constexpr U32 NativeRespawn = 0x190a9c, NativeMoonCrash = 0x1bfdc8;
constexpr U32 ContinueReturn = 0x16fa64;
constexpr U32 Wallet = GuestAddress::Rupees, Accumulator = GuestAddress::PendingRupees,
              Health = GuestAddress::Health;
constexpr U32 GameOverOffset = 0x86ac;
constexpr U32 Common = GuestAddress::ActiveSave;
constexpr U32 Day = Common + 0x14, TotalDay = Common + 0x18, Time = Common + 0x20;
constexpr U32 Night = Common + 0xc;
constexpr U32 ScheduleTime = Common + 0x36a2, TimeOverride = Common + 0x36a0;
constexpr U32 NoTimeOverride = 0xffff, DawnSound = 0xfffe, DuskSound = 0xfffd;
constexpr U32 PreviousTime = Common + 0x13760;
constexpr U32 DailyFlags = Common + 0x137a, DayFlagA = Common + 0x1299;
constexpr U32 DayFlagB = Common + 0x12a5, DayEvent = 0x68d55c;

struct Signature {
    U32 start, size, hash;
};

// USA Restoration binary: fairy lookup/consumption, the no-fairy branch,
// death-state progression, ordinary respawn, and the complete moon-crash routine.
// Hash the original guest code, never translated SVC instructions.
constexpr std::array<Signature, 12> Signatures{{
    {0x2062b0, 0x38, 0x995c1962},
    {0x206340, 0x44, 0x6eaeefab},
    {0x16f9b0, 0xb8, 0x251abe27},
    {0x1bfdc8, 0x1c4, 0xefb7f3e9},
    {0x20ebd8, 0x110, 0x5766bf1a},
    {0x190a9c, 0x64, 0x1965b18b},
    {0x138c78, 0xa8, 0xef676085},  // day counters and daily-event cleanup
    {0x172a68, 0x40, 0x9bb971b2},  // previous time and day/night classification
    {0x3a8f1c, 0x110, 0x9b4bc98a}, // exact-dawn initialization can advance the day again
    {0x12ac40, 0x1c, 0xbfa1de27},  // scene load consumes the optional time override
    {0x138520, 0x30, 0xcaf292be},  // later initialization converts it to a sound marker
    {0x172874, 0x80, 0x16d4a5eb},  // marker countdown and dawn/dusk sound calls
}};

inline U32 Instruction(U32 pc, U32 word) {
    if (pc == DeathPC && word == DeathWord)
        return 0xef000000 | FirstSVC;
    if (pc == ContinuePC && word == ContinueWord)
        return 0xef000000 | (FirstSVC + 1);
    if (pc == SceneSoundPC && word == SceneSoundWord)
        return 0xef000000 | SceneSoundSVC;
    return word;
}

template <class Memory>
bool CodeMatches(Memory& memory) {
    for (const auto& signature : Signatures) {
        U32 hash = 2166136261u;
        for (U32 offset = 0; offset < signature.size; offset += 4) {
            auto word = memory.Read(signature.start + offset);
            if (!word)
                return false;
            for (unsigned byte = 0; byte < 4; ++byte)
                hash = (hash ^ ((*word >> (8 * byte)) & 255)) * 16777619u;
        }
        if (hash != signature.hash)
            return false;
    }
    return true;
}

inline bool OnMoon(U32 scene) {
    // Majora, Deku/Goron/Zora/Link trials, and the Moon field.
    return scene == 0x0b || scene == 0x2a || scene == 0x3f || scene == 0x47 || scene == 0x66 ||
           scene == 0x67;
}

template <class Memory>
std::optional<U32> Half(Memory& memory, U32 at) {
    auto word = memory.Read(at & ~3u);
    if (!word)
        return std::nullopt;
    return (*word >> ((at & 2) * 8)) & 0xffff;
}

template <class Memory>
void StoreHalf(Memory& memory, U32 at, U32 value) {
    const U32 aligned = at & ~3u, shift = (at & 2) * 8;
    if (auto word = memory.Read(aligned))
        memory.Write(aligned, (*word & ~(0xffffu << shift)) | ((value & 0xffff) << shift));
}

template <class Memory>
bool PlayContext(Memory& memory, U32 ctx) {
    // State::status=Running, State::type=Play. Reject stale/unmapped contexts.
    auto state = memory.Read(ctx + 0x13c);
    return ctx != 0 && (ctx & 3) == 0 && state && (*state & 0xffff) == 0x0402;
}

template <class Memory>
void ClearWallet(Memory& memory) {
    // Clear pending rupee animation too, so a pickup before death cannot refill
    // the wallet afterwards. Preserve the adjacent form/equipment halfwords.
    if (!memory.Read(Wallet) || !memory.Read(Accumulator))
        return;
    StoreHalf(memory, Wallet, 0);
    StoreHalf(memory, Accumulator, 0);
}

struct ClockDestination {
    U32 day, time;
    bool dawn, crash;
    bool dusk;
};

inline std::optional<ClockDestination> HoursLater(U32 day, U32 time, int hours) {
    if (day < 1 || day > 3 || time > 0xffff || hours < 1 || hours > MaxHoursLost)
        return {};

    // Whole hours can fall between clock ticks. Round the jump up so a
    // one-hour penalty from 05:00 reaches dawn instead of stopping a tick short.
    constexpr U32 TicksPerDay = 0x10000;
    constexpr U32 Dawn = 0x4000, Dusk = 0xc000;
    const U32 elapsed = (U32(hours) * TicksPerDay + 23) / 24;
    const U32 arrival = time + elapsed;
    // At most six hours can pass, so a jump across midnight cannot also
    // reach dawn. Only crossing 06:00 advances the cycle day.
    const bool dawn = time < Dawn && arrival >= Dawn;
    const bool dusk = time < Dusk && arrival >= Dusk;
    return ClockDestination{day + U32(dawn), arrival % TicksPerDay, dawn, day == 3 && dawn, dusk};
}

inline U32 DestinationTime(const ClockDestination& target) {
    return (target.dawn && target.time == 0x4000) || (target.dusk && target.time == 0xc000)
               ? target.time + 1
               : target.time;
}

// Owned by the guest CPU callback, not global state shared across games. Queue
// a single call after scene loading has consumed the optional time override.
struct RespawnSound {
    U32 day{}, time{}, marker{NoTimeOverride};

    void Arm(const ClockDestination& target) {
        day = target.day;
        time = DestinationTime(target);
        marker = target.crash  ? NoTimeOverride
                 : target.dawn ? DawnSound
                 : target.dusk ? DuskSound
                               : NoTimeOverride;
    }

    template <class Memory, class Registers>
    void SceneInit(Memory& memory, Registers& regs) {
        // Displaced LDRH r1,[r0,#0xa0]. Leave its result unchanged so the
        // native comparison skips normalization (which would force a howl).
        regs[1] = Half(memory, regs[0] + 0xa0).value_or(0);
        if (marker != NoTimeOverride && regs[0] + 0xa0 == TimeOverride &&
            regs[1] == NoTimeOverride && memory.Read(Day) == day && Half(memory, Time) == time)
            StoreHalf(memory, TimeOverride, marker);
        *this = {};
    }
};

template <class Memory>
bool AdvanceClock(Memory& memory, const ClockDestination& target) {
    // Read everything before writing so an unsupported/unmapped save cannot
    // receive only part of the penalty. Native respawn reloads the scene using
    // the new time; retain native death/entrance handling.
    for (U32 at : {Time, Night, TimeOverride, PreviousTime})
        if (!memory.Read(at))
            return false;
    std::optional<U32> total, flags_a, flags_b, daily;
    if (target.dawn) {
        total = memory.Read(TotalDay);
        flags_a = memory.Read(DayFlagA & ~3u);
        flags_b = memory.Read(DayFlagB & ~3u);
        daily = memory.Read(DailyFlags & ~3u);
        if (!total || *total >= 0x7fffffff || !flags_a || !flags_b || !daily ||
            !memory.Read((DailyFlags & ~3u) + 4) || !memory.Read(DayEvent))
            return false;
    }
    if (target.dawn) {
        // Mirror verified native AdvanceDay (0x138c78): advance both counters,
        // clear the six daily flags and the two per-day event bits.
        memory.Write(Day, target.day);
        memory.Write(TotalDay, *total + 1);
        memory.Write(DailyFlags & ~3u, *daily & 0xffff);
        memory.Write((DailyFlags & ~3u) + 4, 0);
        if ((*flags_a & (0x10u << 8)) || (*flags_b & (2u << 8)))
            memory.Write(DayEvent, 0x27b);
        memory.Write(DayFlagA & ~3u, *flags_a & ~(0x10u << 8));
        memory.Write(DayFlagB & ~3u, *flags_b & ~(2u << 8));
    }

    // Exactly 06:00 is pending dawn on scene load (0x3a8f24); exactly 18:00
    // initializes the actor to await dusk (0x3a8f30). Move one clock unit past
    // either already-processed boundary to avoid a second day advance/call.
    const U32 time = DestinationTime(target);
    StoreHalf(memory, Time, time);
    // This is NOT a clock copy: ordinary scene initialization turns every
    // non-sentinel value except noon into 0xfffd, a delayed evening howl.
    // Noon has its own day-advance behavior. Our clock/day are already updated.
    StoreHalf(memory, TimeOverride, NoTimeOverride);
    StoreHalf(memory, ScheduleTime, time);
    StoreHalf(memory, PreviousTime, time);
    memory.Write(Night, U32(time < 0x4000 || time >= 0xc000));
    return true;
}

template <class Memory, class Registers>
void Death(Memory& memory, Registers& regs, bool remove_rupees) {
    // This STRH is reached only after the native seven-bottle fairy scan fails.
    // Pits/void respawns and successful fairy revivals never reach this site.
    if (remove_rupees && PlayContext(memory, regs[6]) && regs[0] == regs[6] + 0x8600 &&
        regs[1] == 1 && Half(memory, Health) == 0)
        ClearWallet(memory);
    StoreHalf(memory, regs[0] + 0xac, regs[1]); // displaced STRH r1,[r0,#0xac]
}

template <class Memory, class Registers>
void Continue(Memory& memory, Registers& regs, bool end_world, int hours = 0,
              RespawnSound* sound = nullptr) {
    if (sound)
        *sound = {};
    const U32 ctx = regs[0];
    auto scene = Half(memory, ctx + 0x148);
    auto health = Half(memory, Health);
    if ((end_world || hours > 0) && PlayContext(memory, ctx) && regs[9] == ctx &&
        regs[6] == ctx + GameOverOffset && Half(memory, regs[6]) == 3 && scene && *scene <= 0x74 &&
        !OnMoon(*scene) && health && *health == 0) {
        if (!end_world) {
            const auto day = memory.Read(Day), time = Half(memory, Time);
            const auto target = day && time ? HoursLater(*day, *time, hours) : std::nullopt;
            if (target && target->crash)
                end_world = true;
            else if (target && AdvanceClock(memory, *target) && sound)
                sound->Arm(*target);
        }
        if (end_world) {
            // Finish the death state before changing scenes. Native ordinary death
            // also restores three hearts and advances state3->4 at this point.
            StoreHalf(memory, Health, 0x30);
            StoreHalf(memory, regs[6], 4);
            // Call the native moon-crash entry, which sets day/time, both entrance
            // fields, cutscene ID, transition and audio. Skip the ordinary respawn
            // writes after this call; they would overwrite the crash transition.
            regs[14] = ContinueReturn;
            regs[15] = NativeMoonCrash;
            return;
        }
    }
    regs[14] = ContinuePC + 4;
    regs[15] = NativeRespawn; // displaced BL, including every disabled/Moon case
}
} // namespace MM3D::DeathPenalties
