// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <array>
#include <cstdint>

namespace MM3D::Rumble {
enum class Event {
    ActorQuake, Bonk, Fall, FallShort, Freeze, Shock, MountedDamage, Damage,
    LightDamage, GameOver, HorseJump, HorseLand, Hard, ActorHard, Switch, Gaze,
    FishBite, FishLoach, FishHook, FishFight, FishJump, FishEnd,
    Cutscene, Secret, HookReturn, Charge, Bomb, ActorSwitch, LikeLike, Drain,
    CeilingHard, CeilingLight, Twinmold, Odolwa, Erase, Release, HookFlight, Trot, Gallop,
    Dowsing, KeetaStep, Boulder, SilverBoulder, GoronSwitch, FileStart, FileProgress,
};
struct Site {
    std::uint32_t pc;
    std::array<std::uint32_t, 3> words;
    Event event;
    unsigned first_reg, second_reg;
    unsigned stack_actor_offset = 0;
};
// USA Rev 1 with the bundled Restoration v110 patch. Only unconditional ARM
// instructions are observed. The guest executes every original instruction.
inline constexpr Site Sites[]{
    {0x185bbc, {0xe2800001, 0xe1510000, 0xe284400c}, Event::Cutscene, 4, 5}, // Script command 400, each native 12-byte rumble entry
    {0x1db0d8, {0xe59f10d0, 0xebffdca4, 0xe2841024}, Event::HookReturn, 0, 0}, // Hookshot received by Link
    {0x1db190, {0xed848a1d, 0xe1d413f0, 0xe28400c0}, Event::HookFlight, 0, 0}, // Hookshot flight, while being pulled
    {0x1e7608, {0xe59f1078, 0xe1a05000, 0xeb009641}, Event::Fall, 7, 0}, // Damaging fall (r7 is the selected impact tier)
    {0x1e7648, {0xe59a0230, 0xe3500006, 0x1a000002}, Event::FallShort, 0, 0}, // Medium fall, above 200 units
    {0x1ef0c4, {0xe3500000, 0x0a000018, 0xe2840b47}, Event::Release, 0, 0}, // Projectile release, r0 is Player_IsHoldingHookshot
    {0x1f8054, {0xeb0053b0, 0xe3a0b000, 0xe58db000}, Event::Bonk, 0, 0},
    {0x2062c4, {0xe3a02014, 0xe1c02abc, 0xe51f03ac}, Event::GameOver, 0, 0}, // Bottled fairy revival
    {0x206340, {0xe3a01001, 0xe1c01abc, 0xe3a00000}, Event::GameOver, 0, 0}, // Death without a bottled fairy
    {0x207f38, {0xeb0013f7, 0xe3a00000, 0xe1a03000}, Event::Bonk, 0, 0},
    {0x2082d0, {0xed9f0a51, 0xed860a8c, 0xe5d40a24}, Event::Hard, 0, 0}, // Melee rebound from a wall or blocked strike
    {0x20c6e0, {0xe5960db0, 0xe59f13b4, 0xe1100001}, Event::Hard, 0, 0}, // Successful shield block, after both recoil paths converge
    {0x210fe4, {0xe59f11e8, 0xebff04e1, 0xe1a01004}, Event::HookReturn, 0, 0},
    {0x211404, {0xe59f1094, 0xe1a06000, 0xebffeec2}, Event::Bonk, 0, 0}, // Player wall impact and quake/rumble impacts
    {0x21f714, {0xe59f1038, 0xebfecb15, 0xe1a01004}, Event::HookReturn, 0, 0},
    {0x2356d8, {0xed9f0a65, 0xe2846b47, 0xe2847c01}, Event::Hard, 0, 0},
    {0x2398fc, {0xe59f22f0, 0xe3a03000, 0xe1a01004}, Event::MountedDamage, 0, 0}, // Damage while swimming / in the special movement state
    {0x2399b8, {0xe59f124c, 0xed848a1a, 0xe1a00004}, Event::Freeze, 0, 0}, // Frozen damage reaction
    {0x239a48, {0xe3a0001e, 0xed848a1a, 0xe1cb04be}, Event::Shock, 0, 0}, // Electric damage reaction
    {0x239af0, {0xe59f2138, 0xe3a03000, 0xe1a01004}, Event::Bonk, 0, 0}, // Airborne knockback
    {0x239d28, {0xe1a00004, 0xebffc50d, 0xe3500000}, Event::Damage, 4, 0}, // Grounded damage reaction (actor collision damage)
    {0x239d54, {0xe3a00014, 0xe5c60ecc, 0xe51f1168}, Event::LightDamage, 0, 0}, // Running damage reaction
    {0x23e5cc, {0xebff3a52, 0xe3a03000, 0xe1a02003}, Event::Bonk, 0, 0},
    {0x246140, {0xe59f10b8, 0xe3800001, 0xe1c500b4}, Event::HorseLand, 0, 0}, // Horse lands
    {0x251258, {0xe59f10dc, 0xe1a00005, 0xebff53ec}, Event::Hard, 0, 0}, // Gomess scythe lands
    {0x257814, {0xebfed5c0, 0xe3a03000, 0xe6bf1075}, Event::Boulder, 13, 0, 0x58}, // Bombable boulder fragments, actor saved on the guest stack
    {0x258ae4, {0xebfed10c, 0xe3a03000, 0xe1a02003}, Event::Hard, 0, 0}, // Dungeon shutter hits its stop
    {0x258f64, {0xebfecfec, 0xe3a05000, 0xe1a03005}, Event::ActorHard, 4, 0},
    {0x25bc34, {0xebfec4b8, 0xe3a00000, 0xe1a03000}, Event::Switch, 0, 0}, // Clock Tower staircase locks into place
    {0x263840, {0xe350002d, 0x3a00002e, 0xe1da00b8}, Event::Twinmold, 0, 0}, // Intro sequence in 30 Hz native frames
    {0x272250, {0xeb0ea739, 0xe5d404f0, 0xe3a0b01e}, Event::ActorHard, 4, 0}, // Famos hits the ground, dungeon shutter closes
    {0x273770, {0xebfe65e9, 0xe3a03000, 0xe1a02003}, Event::Hard, 0, 0}, // Gekko mount and Mad Jelly ground impacts
    {0x2837ac, {0xebfe25da, 0xe3a01000, 0xe1a03001}, Event::Boulder, 13, 0, 0x40}, // Second boulder fragment path
    {0x2ab710, {0xebfd8601, 0xe3a00000, 0xe1a03000}, Event::CeilingLight, 0, 0}, // Ikana Castle ceiling shudders
    {0x2ad440, {0xebfd7eb5, 0xe3a00000, 0xe1a03000}, Event::CeilingHard, 0, 0}, // Ikana Castle ceiling lands
    {0x2ae734, {0xe92d4070, 0xe2805c02, 0xe1a04000}, Event::ActorSwitch, 0, 0}, // Floor switch fully depressed
    {0x2b6414, {0xe20110ff, 0xe3a02000, 0xe3800501}, Event::Hard, 0, 0}, // Epona consumes a boost carrot
    {0x2b78a4, {0xe59f1170, 0xe1a00004, 0xebfdba57}, Event::Bomb, 4, 0},
    {0x308814, {0xe59f0080, 0xebfbdfb1, 0xed9f0a1f}, Event::Odolwa, 0, 0}, // Odolwa intro landing, after ten dust puffs
    {0x3106f0, {0xebfbf209, 0xe3a00000, 0xe1a03000}, Event::Bonk, 0, 0},
    {0x310a24, {0xebfbf13c, 0xe3a00000, 0xe1a03000}, Event::Bonk, 0, 0},
    {0x328b68, {0xe59f105c, 0xe1a00004, 0xebfbf5a6}, Event::Gaze, 4, 0}, // ReDead / Gibdo stops Link
    {0x32cff0, {0xe59f1050, 0xe3800007, 0xe5840f28}, Event::HorseJump, 0, 0}, // Horse takes off
    {0x33a854, {0xebfb45cb, 0xe59f1054, 0xe1c401b8}, Event::Bonk, 0, 0}, // Gekko mount bursts out of the floor
    {0x3449a0, {0xed940a03, 0xedd40a17, 0xe5d4101c}, Event::GoronSwitch, 4, 0}, // Goron floor switch arrives at its depressed position
    {0x345c24, {0xe2845c02, 0xe1a00004, 0xe1d511d5}, Event::ActorSwitch, 4, 0}, // Large floor switch fully depressed
    {0x346b18, {0xe59f01ec, 0xe5941008, 0xe1a02006}, Event::FileStart, 0, 0}, // Selected file loaded successfully
    {0x379f04, {0xe1d608b0, 0xe3500000, 0x1a00001b}, Event::KeetaStep, 4, 0}, // Captain Keeta, Animation_OnFrame(1) result
    {0x38423c, {0xe5d4001c, 0xedd40a03, 0xe3a01000}, Event::GoronSwitch, 4, 0}, // Goron floor switch arrives at its raised position
    {0x392da0, {0xe5940004, 0xe3801020, 0xe5841004}, Event::Bomb, 4, 0}, // Bomb / powder keg blast first update and bomb flower burst
    {0x3a4e84, {0xe59f1144, 0xe1a00004, 0xebfa04df}, Event::Gaze, 4, 0},
    {0x3a629c, {0xe12fff32, 0xe1c6bab2, 0xe5991dac}, Event::Drain, 4, 0}, // ReDead / Gibdo drains health while holding Link
    {0x3bc134, {0xe59f115c, 0xee400a08, 0xedcd0a02}, Event::ActorHard, 4, 0}, // Iron Knuckle axe strikes the floor
    {0x3d457c, {0xe59f11a8, 0xe1a00004, 0xebf94721}, Event::Gaze, 4, 0}, // ReDead and Gibdo paralysis
    {0x3d5a34, {0xe59f1144, 0xe1a00005, 0xebf941f3}, Event::Gaze, 5, 0}, // Gibdo stops Link
    {0x3f0758, {0xe1a00001, 0xe92d40f8, 0xe2800b01}, Event::ActorQuake, 0, 2}, // Combined quake and rumble helper, including bombs, bosses, and the gong
    {0x40105c, {0xe12fff32, 0xe1a01007, 0xe1a00006}, Event::Drain, 4, 0},
    {0x40d430, {0xebf7feb9, 0xe3a06000, 0xe1a03006}, Event::Hard, 0, 0},
    {0x432588, {0xe12fff32, 0xe1a01007, 0xe1a00006}, Event::Drain, 4, 0},
    {0x44c660, {0xe2811a02, 0xed900a26, 0xe59110dc}, Event::Secret, 0, 1}, // Shared nearest-secret reporter for grottos and hidden chests
    {0x4873d0, {0xe12fff1e, 0xe92d40f0, 0xe1a06001}, Event::Dowsing, 0, 1}, // Obj_Dowsing update, guarded by actor ID and scene flags
    {0x4a42b0, {0xe59f1130, 0xe1a00004, 0xebf607d4}, Event::Gaze, 4, 0},
    {0x4bcb6c, {0xe59f1130, 0xe1a00004, 0xebf5a5a5}, Event::Gaze, 4, 0},
    {0x4bcd18, {0xe59f10cc, 0xe1a00004, 0xe1c789b8}, Event::Gaze, 4, 0},
    {0x4cfc78, {0xebf4f0c2, 0xe1a0100b, 0xe58d0004}, Event::ActorHard, 5, 0}, // Goht hoof impact
    {0x4d4f84, {0xebf4dfe4, 0xe3a03000, 0xe1a02003}, Event::Bonk, 0, 0}, // Snowhead pillar sections hit and move
    {0x4e2550, {0xe59f1094, 0xe2840024, 0xebf50f2e}, Event::HorseLand, 0, 0},
    {0x4f9928, {0xe59f1014, 0xe8bd4070, 0xeaf4b238}, Event::HorseJump, 0, 0},
    {0x4fbc40, {0xee000a90, 0xed9f0a1a, 0xe5940288}, Event::FishBite, 4, 0}, // Bite window before conversion to 30 Hz
    {0x4fbe94, {0xe3a0102d, 0xe2800b01, 0xe1c01bb6}, Event::FishLoach, 4, 0}, // Second bite path with fixed bite window
    {0x50632c, {0xe59f10c0, 0xe2840024, 0xebf47fb7}, Event::HorseLand, 0, 0},
    {0x506598, {0xe59f10cc, 0xe2840024, 0xebf47f1c}, Event::HorseLand, 0, 0},
    {0x506b40, {0xe59f01e8, 0xebf3e6e5, 0xe5981ab0}, Event::FishHook, 4, 0}, // Successful hook (NA_SE_IT_FISHING_HIT)
    {0x506b98, {0xe350002d, 0xda0000ce, 0xe3a01004}, Event::FishFight, 4, 0}, // Submerged fish, r0 is the struggle timer
    {0x506d7c, {0xe3a0001e, 0xe3a01096, 0xe1c50cbe}, Event::FishJump, 4, 0}, // Hooked fish changes target to above the water
    {0x507560, {0xe594030c, 0xe59f1334, 0xe2842008}, Event::FishEnd, 0, 0}, // Fight lost or fish landed
    {0x507668, {0xe5940288, 0xe59f1248, 0xeddf0a90}, Event::FishEnd, 0, 0},
    {0x50d68c, {0xe59f1014, 0xe8bd4070, 0xeaf462df}, Event::HorseJump, 0, 0},
    {0x50d754, {0xe59f1014, 0xe8bd4070, 0xeaf462ad}, Event::HorseJump, 0, 0},
    {0x50f904, {0xe5d40204, 0xe3500002, 0x0a00001c}, Event::Gallop, 0, 0}, // Mounted gallop animation completes or wraps
    {0x51017c, {0xe5d40204, 0xe3500002, 0x0a000027}, Event::Trot, 0, 0}, // Mounted trot animation completes or wraps
    {0x510330, {0xe59f11cc, 0xe2840024, 0xebf457b6}, Event::Hard, 0, 0}, // Mounted rearing hoof impact
    {0x512184, {0xe59f1074, 0xe2840024, 0xebf45021}, Event::Hard, 0, 0}, // Horse skid
    {0x524294, {0xebf3a320, 0xe3a03000, 0xe1a02003}, Event::SilverBoulder, 4, 0}, // Thrown silver boulder, require En_Ishi actor
    {0x526180, {0xebf39b65, 0xe3a03000, 0xe1a02003}, Event::SilverBoulder, 4, 0}, // Thrown silver boulder, require En_Ishi actor
    {0x526318, {0xebf39aff, 0xe3a03000, 0xe1a02003}, Event::SilverBoulder, 4, 0}, // Thrown silver boulder, require En_Ishi actor
    {0x52f130, {0xe92d47f0, 0xe1a04000, 0xe1a00001}, Event::LikeLike, 0, 0}, // Like Like holding Link
    {0x541b4c, {0xe59f1020, 0xe1a00004, 0xebf391ad}, Event::Switch, 0, 0}, // Stone Tower block switch
    {0x54d104, {0xebf2ff84, 0xe3a03000, 0xe58d6000}, Event::Switch, 0, 0}, // Gekko mount shake
    {0x55ca10, {0xebf2bd5c, 0xe1a0b000, 0xe1a01009}, Event::ActorHard, 4, 0}, // Goht heavy impact
    {0x58d1e0, {0xe2850a11, 0xe59f2380, 0xe5901db4}, Event::Charge, 6, 0}, // Player spin attack charge after the magic check
    {0x5ff3a4, {0xe59f002c, 0xebf004cd, 0xe320f000}, Event::Erase, 0, 0}, // File deletion confirmed
    {0x5ff884, {0xebee49df, 0xe5d40174, 0xe59f10e0}, Event::FileProgress, 5, 0}, // Popup starts the selected progress animation
};
}
