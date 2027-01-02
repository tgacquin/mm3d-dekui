// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cmath>
#include "mm3d/guest_layout.h"
#include "mm3d/resource_bytes.h"

namespace MM3D::ClassicDekuShrine {
using ResourceBytes::Bytes;
using ResourceBytes::U32;
inline std::atomic_bool requested{false}, compatible{false}, enabled{false};

constexpr char Room[] = "/scenes/z2_danpei_5_info.zsi";
constexpr char WallArchive[] = "/actors/zelda2_fwall.gar.lzs";
constexpr U32 FireWall = 0xb5, Grate = 0x10b;
constexpr U32 Idle = 0x56fd98;
constexpr float MeshWidth = 1600.f, RootScaleX = 3.f;
constexpr float ShrineWidth = 180.f, GraveyardWidth = MeshWidth * RootScaleX * .12f;
constexpr float ShrineScaleX = ShrineWidth / (MeshWidth * RootScaleX);

// The bundled regional patches share this actor layout. Check before substituting
// any actors, since an unmodified Bg_Fire_Wall spans several maze lanes.
inline bool Matches(const Bytes& code) {
    using ResourceBytes::Hash;
    constexpr U32 base = 0x100000;
    return code.size() >= 0x65e3ac - base &&
           Hash(code, 0x65cdcc - base, 0x65ce24 - base) == 0xf8c62bd892379bc5ULL && // profile and collider
           Hash(code, 0x65e38c - base, 0x65e3ac - base) == 0x7d1df76b22741824ULL && // grate profile
           Hash(code, 0x44d1b4 - base, 0x44d2f4 - base) == 0x6f1461243cab6372ULL && // init
           Hash(code, 0x4952a0 - base, 0x495598 - base) == 0x56cd29f9ca1aab7eULL && // draw and update
           Hash(code, Idle - base, 0x56fe34 - base) == 0x48191893964aeaaeULL &&
           Hash(code, 0x558880 - base, 0x558950 - base) == 0x465c387956bfdb59ULL;
}

inline bool Prepare(Bytes& room, const Bytes& archive) {
    using namespace ResourceBytes;
    // Both actors use object 0x153, already loaded by the shrine.
    if (room.size() != 341072 || Hash(room, 0, room.size()) != 0x2a446ce391573debULL ||
        archive.size() != 41424)
        return false;
    const auto hash = Hash(archive, 0, archive.size());
    if (hash != 0x0f8466452af43544ULL && hash != 0xcc271b85ec8e471bULL &&
        hash != 0x5e88c11f5387dde6ULL)
        return false;

    // The last 14 records are the maze grates. Keep positions, yaw and zero
    // parameters (proximity mode). The Butler's timed doors are separate.
    constexpr U32 first = 7, end = 21, stride = 16;
    const auto actors = 16 + Read(room, 0x44);
    for (U32 i = first; i < end; ++i) {
        const auto at = actors + stride * i;
        if (Read(room, at, 2) != Grate || Read(room, at + 14, 2) != 0)
            return false;
    }
    for (U32 i = first; i < end; ++i)
        Put(room, actors + stride * i, FireWall, 2);
    return true;
}

// All nine rooms in the N64 shrine use MAP_DATA_NO_MAP, even before the race.
template <class Memory>
bool HideGameplayMap(Memory& memory, U32 play) {
    if (!enabled || play < 0x100000 || play >= 0x40000000 - PlayField::SceneWord || (play & 3))
        return false;
    const auto scene = memory.Read(play + PlayField::SceneWord);
    return scene && (*scene & 0xffff) == SceneId::DekuShrine;
}

// The wall has one set of UVs and three scrolling texture layers. Crop the
// input U around its midpoint, retaining the animation offsets on every layer.
struct FlameCrop {
    static constexpr std::array<unsigned, 6> Rows{10, 11, 14, 15, 17, 18};
    static constexpr float Fraction = ShrineWidth / GraveyardWidth;
    struct Pair {
        float x, w;
    };
    std::array<Pair, Rows.size()> original;

    template <class Uniforms>
    bool Begin(Uniforms& f) {
        // The first layer repeats 24 times. Measure the X axis of the model-view
        // matrix so the full-width graveyard walls are excluded at any camera angle.
        if (f[10].x.ToFloat32() != 24.f)
            return false;
        float lengthSquared = 0;
        for (unsigned i = 20; i < 23; ++i) {
            const float x = f[i].x.ToFloat32();
            lengthSquared += x * x;
        }
        constexpr float axis = ShrineScaleX * RootScaleX;
        if (!(std::abs(lengthSquared - axis * axis) < .0001f))
            return false;

        for (unsigned i = 0; i < Rows.size(); ++i) {
            auto& row = f[Rows[i]];
            const float x = row.x.ToFloat32(), w = row.w.ToFloat32();
            original[i] = {x, w};
            row.x = decltype(row.x)::FromFloat32(x * Fraction);
            row.w = decltype(row.w)::FromFloat32(w + x * (.5f * (1.f - Fraction)));
        }
        return true;
    }

    template <class Uniforms>
    void End(Uniforms& f) const {
        for (unsigned i = 0; i < Rows.size(); ++i) {
            auto& row = f[Rows[i]];
            row.x = decltype(row.x)::FromFloat32(original[i].x);
            row.w = decltype(row.w)::FromFloat32(original[i].w);
        }
    }
};

constexpr U32 FirstSVC = 0xfff97c;
enum Site { Init, AfterAction, Knockback, Contact, Retract, Count };
constexpr U32 Instruction(U32 pc, U32 word) {
    constexpr U32 service = 0xef000000 | FirstSVC;
    switch (pc) {
    case 0x44d228: return word == 0xe3a01007 ? service + Init : word;
    case 0x4952e4: return word == 0xe2846c02 ? service + AfterAction : word;
    case 0x495364: return word == 0xe1a01004 ? service + Knockback : word;
    case 0x49542c: return word == 0xed8d0a00 ? service + Contact : word;
    case 0x5588f4: return word == 0xe284005c ? service + Retract : word;
    default: return word;
    }
}

constexpr U32 Bits(float value) {
    return std::bit_cast<U32>(value);
}

// Bg_Spout_Fire in the N64 game uses a smaller trigger and a gentler hit
// than the fire walls in Captain Keeta's chase. Preserve the latter everywhere else.
template <class Memory, class Registers, class Floats>
void Handle(Memory& memory, Registers& regs, Floats& fp, U32 site) {
    constexpr U32 scaleX = 0x58, scaleY = 0x5c, draw = 0x144, action = 0x1f8;
    constexpr U32 mode = 0x200, side = 0x204, extraHeight = 0x208, riseStep = 0x20c, trigger = 0x214;
    constexpr U32 radius = 0x258, height = 0x25c;
    const U32 actor = regs[4], play = regs[5];
    // The retract routine has reused r5. Identify the configured wall by its
    // reduced trigger radius there. All other sites have PlayState in r5.
    const bool shrine = enabled && memory.Read16(actor) == FireWall && memory.Read16(actor + mode) == 0 &&
                        (site == Retract ? memory.Read32(actor + trigger) == Bits(100.f)
                                         : memory.Read16(play + PlayField::SceneWord) == SceneId::DekuShrine);
    switch (site) {
    case Init:
        regs[1] = 7; // mov r1, #7
        if (shrine) {
            memory.Write32(actor + scaleX, Bits(ShrineScaleX));
            memory.Write32(actor + scaleY, Bits(.01f));
            memory.Write32(actor + trigger, Bits(100.f)); // depth is width + 20
            memory.Write32(actor + extraHeight, Bits(.01f)); // .09 + .01 at full height
            memory.Write32(actor + riseStep, Bits(.025f * 20 / 30));
            memory.Write32(actor + radius, Bits(30.f));
            memory.Write32(actor + height, Bits(83.f));
        }
        break;
    case AfterAction:
        regs[6] = actor + mode; // add r6, r4, #512
        if (shrine && memory.Read32(actor + action) == Idle) {
            // Hide the last sliver and let Link approach from either side again.
            memory.Write32(actor + draw, 0);
            memory.Write32(actor + side, 0);
            memory.Write32(actor + scaleY, Bits(.01f));
        }
        break;
    case Retract:
        regs[0] = actor + scaleY; // add r0, r4, #92
        if (shrine) {
            fp[0] = Bits(.01f);
            fp[1] = Bits(.01f * 20 / 30);
            memory.Write32(actor + side, 0);
        }
        break;
    case Knockback:
        regs[1] = actor; // mov r1, r4
        if (shrine) {
            fp[2] = Bits(5.f);
            fp[3] = Bits(1.f);
        }
        break;
    case Contact:
        // vstr s0, [sp]. The native collider follows Link across the wall.
        // Limit its travel to avoid catching Link in the adjacent lane.
        memory.Write32(regs[13], shrine ? Bits(std::clamp(std::bit_cast<float>(fp[0]), -74.25f, 74.25f))
                                       : fp[0]);
        break;
    }
}
} // namespace MM3D::ClassicDekuShrine
