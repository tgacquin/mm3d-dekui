// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <bit>
#include <cmath>
#include "mm3d/rumble.h"
#include "mm3d/rumble_sites.h"

namespace MM3D::Rumble {
// Cues from zeldaret/mm z_actor.c, ovl_player_actor, ovl_En_Horse and
// ovl_En_Fishing. The 3DS fish actor stores its length at +0x30c.
template<class Memory>
Cue EventCue(Event event, std::uint32_t first, std::uint32_t second, Memory& mem, std::uint32_t context = 0) {
    auto field = [&](unsigned offset) {
        if (first < 0x100000 || first > 0x3ffff000 || (first & 3))
            return 0u;
        return mem.Read32OrNullopt(first + offset).value_or(0);
    };
    auto attenuate = [&](Cue cue, unsigned offset) {
        if (first < 0x100000 || first > 0x3ffff000 || (first & 3)) return Cue{};
        const auto bits = mem.Read32OrNullopt(first + offset);
        if (!bits) return Cue{};
        const float squared = std::bit_cast<float>(*bits);
        if (!std::isfinite(squared) || squared < 0 || squared >= 1000000) return Cue{};
        cue.intensity -= static_cast<int>(std::sqrt(squared)) * 255 / 1000;
        return cue;
    };
    switch (event) {
    case Event::Cutscene: {
        const auto play = context;
        if (first < 0x100000 || first > 0x3ffff000 || second < 0x100000 || second > 0x3ffff000 ||
            play < 0x100000 || play > 0x3ffff000 || ((first | second | play) & 3)) return {};
        const auto header = mem.Read32OrNullopt(first);
        const auto data = mem.Read32OrNullopt(first + 4);
        const auto tail = mem.Read32OrNullopt(first + 8);
        const auto frame = mem.Read32OrNullopt(second + 32);
        const auto state_frame = mem.Read32OrNullopt(play + 0x138);
        if (!header || !data || !tail || !frame || !state_frame) return {};
        const unsigned type = *header & 65535, start = *header >> 16;
        const unsigned current = *frame & 65535, end = *data & 65535;
        const bool once = type == 1 && current == start;
        const bool pulse = type == 2 && current >= start && current <= end &&
                           (current == start || *state_frame % 64 == 0);
        if (!once && !pulse) return {};
        return {int((*data >> 16) & 255), int(*data >> 24), int(*tail & 255)};
    }
    case Event::Dowsing:
    case Event::Secret: {
        if (first < 0x100000 || first > 0x3ffff000 || second < 0x100000 || second > 0x3ffff000 ||
            ((first | second) & 3)) return {};
        if (event == Event::Dowsing) {
            if ((field(0) & 65535) != 0x17c) return {};
            const auto params = mem.Read32OrNullopt(first + 0x1c);
            if (!params) return {};
            const unsigned type = (*params & 65535) >> 7, flag = *params & 127;
            // Native getters at 0x23c9b4, 0x177864 and 0x176bc4.
            unsigned offset = 0;
            if (type == 1 && flag) offset = 0x2310 + 4 * (flag / 32);
            if (type == 2 && flag < 32) offset = 0x2304;
            if (type == 3) offset = 0x22f4 + 4 * (flag / 32);
            if (offset) {
                const auto flags = mem.Read32OrNullopt(second + offset);
                if (!flags || (*flags & (1u << (flag % 32)))) return {};
            }
        }
        const auto distance = mem.Read32OrNullopt(first + 0x98);
        const auto frame = mem.Read32OrNullopt(second + 0x138);
        if (!frame || !distance) return {};
        const float squared = std::bit_cast<float>(*distance);
        if (!std::isfinite(squared) || squared < 0 || squared >= 40000) return {};
        std::lock_guard lock{mutex};
        return secrets.Update(second, *frame, squared) ? Cue{120,20,10} : Cue{};
    }
    case Event::Charge: {
        const float charge = std::bit_cast<float>(field(0x26c));
        if (!std::isfinite(charge) || charge < .1f) return {};
        const int level = int(std::min(1.f, charge) * 150);
        return {level,2,level};
    }
    case Event::Boulder:
        first = field(context);
        if ((field(0) & 65535) != 0x106) return {};
        return attenuate({255,20,150}, 0x98);
    case Event::SilverBoulder:
        if ((field(0) & 65535) != 0x7c) return {};
        return attenuate({255,20,150}, 0x98);
    case Event::KeetaStep: {
        if (second != 1 || first < 0x100000 || first > 0x3ffff000 || (first & 3)) return {};
        const auto bits = mem.Read32OrNullopt(first + 0x9c);
        if (!bits) return {};
        const float distance = std::bit_cast<float>(*bits);
        if (!std::isfinite(distance) || distance < 0 || distance >= 400) return {};
        return {int(std::min(70.f, 160.f - .3f * distance)),15,70,true};
    }
    case Event::GoronSwitch:
        if (!(field(0x204) & (2u << 16))) return {};
        return attenuate({120,20,10}, 0x98);
    case Event::ActorSwitch: return attenuate({120,20,10}, 0x98);
    case Event::LikeLike: return attenuate({120,2,120}, 0x98);
    case Event::Bomb: return attenuate({255,20,150}, 0x9c);
    case Event::Drain: return attenuate({240,1,12}, 0x9c);
    case Event::Release: return first ? Cue{255,20,150} : Cue{150,10,150};
    case Event::HookFlight: return {100,2,100};
    case Event::Trot: return {60,8,255};
    case Event::Gallop: return {120,8,255};
    case Event::HookReturn: return {255,10,250};
    case Event::CeilingHard: return {230,20,150};
    case Event::CeilingLight: return {95,20,10};
    case Event::Twinmold:
        if (first == 45) return {50,200,1,true};
        if (first == 138) return {255,30,100,true};
        return {};
    case Event::Odolwa: return {200,20,20,true};
    case Event::FileProgress:
        // The guest animation table at 0x656520 names these copy_progress_ani
        // and name_save_progress_ani. Cursor movement and cancellation are silent.
        return first == 2 || first == 11 ? Cue{176,20,100} : Cue{};
    case Event::FileStart: return {176,20,100};
    case Event::Erase: return {252,20,150};
    case Event::ActorQuake:
        return attenuate(static_cast<std::int16_t>(second) >= 5 ? Cue{255,20,150} : Cue{180,20,100}, 0x98);
    case Event::ActorHard: return attenuate({180,20,100}, 0x98);
    case Event::Gaze: return attenuate({255,20,150}, 0x9c);
    case Event::Bonk: return {255,20,150};
    case Event::Fall: return first ? Cue{255,140,150} : Cue{180,40,100};
    case Event::FallShort: return {255,25,255};
    case Event::Freeze: return {255,10,40};
    case Event::Shock: return {255,80,150};
    case Event::MountedDamage: return {180,20,50};
    case Event::Damage: {
        if (first < 0x100000 || first > 0x3ffff000 || (first & 3)) return {};
        const auto damage = mem.Read32OrNullopt(first + 0xbc);
        if (!damage) return {};
        return (*damage & 255) >= 5 ? Cue{180,20,100} : Cue{120,20,10};
    }
    case Event::LightDamage: case Event::Switch: return {120,20,10};
    case Event::GameOver: return {126,124,63};
    case Event::HorseJump: return {170,10,10};
    case Event::HorseLand: return {255,10,80};
    case Event::Hard: return {180,20,100};
    case Event::FishEnd: return {1,3,1,true};
    default: break;
    }
    float length = std::bit_cast<float>(field(0x30c));
    if (!std::isfinite(length) || length <= 0) return {};
    length = std::min(length, 255.f);
    if (event == Event::FishBite || event == Event::FishLoach) {
        const auto pond = field(0x288);
        if (pond < 0x100000 || pond > 0x3ffff000 || (pond & 3)) return {};
        const auto tackle = mem.Read32OrNullopt(pond + 0x490);
        if (!tackle) return {};
        const bool sinking = ((*tackle >> 8) & 255) == 1;
        const int hold = event == Event::FishLoach ? 90 : 3 * int(std::min(second, 85u));
        return {sinking ? 60 : 180, hold, 10, true};
    }
    if (event == Event::FishHook) return {int(std::min(255.f, 120.f + length * 2)),120,5,true};
    if (event == Event::FishJump) return {length >= 60 ? 255 : length >= 50 ? 200 : 180,90,2,true};
    if (event != Event::FishFight) return {};
    const auto pond = field(0x288);
    if (pond < 0x100000 || pond > 0x3ffff000 || (pond & 3)) return {};
    const auto flags = mem.Read32OrNullopt(pond + 0x494);
    const auto clock = mem.Read32OrNullopt(pond + 0x4bc);
    if (!flags || !clock || !(*flags & 0x00ff0000)) return {};
    const unsigned elapsed = *clock >> 16;
    const bool tired = static_cast<std::int16_t>(second) <= 45;
    const unsigned interval = tired ? 24 : 12;
    if (elapsed < 60 || elapsed % interval) return {};
    // Vary struggle pulses without advancing the game's random sequence.
    const unsigned noise = ((first ^ elapsed) * 2654435761u) >> 24;
    if (noise >= 192) return {};
    const int amplitude = length >= 70 ? 255 : length >= 60 ? 230 : length >= 50 ? 200 : length >= 40 ? 170 : 140;
    return {tired ? amplitude * 3 / 4 : amplitude, 10 + int(noise % 5), 5, true};
}
}
