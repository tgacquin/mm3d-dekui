// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <array>
#include <atomic>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <random>

#include "mm3d/guest_addresses.h"

namespace MM3D::KoumeTargets {

using U32 = std::uint32_t;
inline std::atomic_bool enabled{false};

constexpr U32 MinimumHits = 30;
constexpr U32 RecordBase = GuestAddress::ActiveSave + 0x1000;
constexpr U32 RecordOffset = GuestAddress::KoumeRecordWord - RecordBase;

namespace Offset {
constexpr U32 WorldX = 0x24, WorldY = 0x28, WorldZ = 0x2c;
constexpr U32 ShapeRotation = 0xc0, Child = 0x12c;
constexpr U32 TargetAction = 0x1f8, TargetModel = 0x274;
// The countdown and the hit flag share one aligned word, in that order.
constexpr U32 DespawnTimer = 0x264, HitFlag = DespawnTimer + 2;
constexpr U32 ChainModel = 0xd18, ChainMatrixOnStack = 24;
constexpr U32 CollisionContext = 0xc400;
} // namespace Offset

constexpr U32 HitFlagLiteral = 0x2b27f4, ClearHitPC = 0x3fc734, SetHitPC = 0x45a334;
constexpr U32 SpawnPC = 0x3fc740, ChainPC = 0x2b2628;
constexpr U32 TargetPC = 0x45a248, RegisterCollisionPC = 0x45a2e8;
constexpr U32 FinishRecordPC = 0x2b2aec, ReturnRecordPC = 0x52a1b4, MessageRecordPC = 0x6131b8;
constexpr U32 FinishBaseLiteral = 0x2b2b3c, ReturnBaseLiteral = 0x52a478, MessageBaseLiteral = 0x6131c4;
constexpr U32 FirstSVC = 0xfff910;
enum SiteIndex : U32 {
    Spawn, Chain, Target, RegisterCollision, FinishRecord, ReturnRecord, DisplayRecord
};
struct Site {
    U32 pc, word, next;
};
constexpr std::array Sites{
    Site{SpawnPC, 0xe58401f8, 0xe8bd8070}, // Target initializer stores its action
    Site{ChainPC, 0xe5950d18, 0xe3500000}, // Koume's broom attachment, before drawing the chain
    Site{TargetPC, 0xe5940274, 0xe3500000}, // Target's local copy of the model matrix
    Site{RegisterCollisionPC, 0xe2851b31, 0xe2811f4e}, // Register next collision after resolving the last hit
    Site{FinishRecordPC, 0xe592123c, 0xe1500821}, // LDR r1, [r2, #0x23c] before score comparison
    Site{ReturnRecordPC, 0xe590223c, 0xe1510822}, // LDR r2, [r0, #0x23c] on the other finish path
    Site{MessageRecordPC, 0xe590023c, 0xe1a00820}, // GMSG record substitution
};
constexpr U32 TargetReturnPC = 0x45a344;
constexpr U32 Guards[][2]{
    {FinishBaseLiteral, RecordBase}, {ReturnBaseLiteral, RecordBase}, {MessageBaseLiteral, RecordBase},
    {FinishRecordPC + 8, 0x9a000005}, {ReturnRecordPC + 8, 0x9a000005}, // Ties lose on both paths
    {HitFlagLiteral, Offset::HitFlag}, {ClearHitPC, 0xe1c026b6}, {SetHitPC, 0xe1c606b6},
    {0x2b2980, 0x1be},      {0x2b2648, 0xe595012c}, // Child actor ID and pointer
    {0x2b2678, 0xe5802024}, {0x2b2684, 0xe5820028}, {0x2b2690, 0xe582002c}, // Attachment XYZ
    {0x3fc760, 0x3c03126f}, // Native target scale
    {0x45a274, 0xebf72935}, {0x45a28c, 0xc51c4000}, // Transform (0,-2500,0) to the hit center
    {0x45a2c8, 0xe886000e}, {0x45a310, 0xeaf6e2b1}, {TargetReturnPC, 0xe8bd8070},
};

constexpr U32 Instruction(U32 pc, U32 word) {
    for (U32 i = 0; i < Sites.size(); ++i)
        if (pc == Sites[i].pc && word == Sites[i].word)
            return 0xef000000 | (FirstSVC + i);
    return word;
}

template <class Memory>
bool CodeMatches(Memory& memory) {
    for (const auto& [pc, word, next] : Sites) {
        const auto actual = memory.Read(pc);
        if ((actual != word && actual != Instruction(pc, word)) || memory.Read(pc + 4) != next)
            return false;
    }
    for (const auto& [pc, word] : Guards)
        if (memory.Read(pc) != word)
            return false;
    return true;
}

enum class Pattern { Stationary, Clockwise, Counterclockwise, Flash, Pendulum, Blink, Count };
constexpr float Turn = 2.f * std::numbers::pi_v<float>;
constexpr U32 SwingFrames = 40;
constexpr float SwingLimit = 55.f * Turn / 360.f;
constexpr U32 BlinkPositions = 8;
// 1.25 s is 37.5 game ticks. Alternate 38 and 37 with a 0.1 s gap after each.
constexpr U32 BlinkGap = 3;
constexpr U32 BlinkLong = 38;
constexpr U32 BlinkShort = 37;
constexpr U32 BlinkPair = BlinkLong + BlinkShort + 2 * BlinkGap;
constexpr U32 OrbitFrames = 48;
constexpr U32 HalfSecond = 15; // Native gameplay ticks, independent of presentation FPS.
constexpr float Radius = 48.f;
// The visual midpoint between the broom and hat is below the +16 hit center.
constexpr float OrbitCenterY = 8.f;
constexpr float Scale = 0.008f;
constexpr float Drop = 2500.f * Scale;

struct TargetState {
    U32 actor{};
    Pattern pattern{};
    U32 frame{};
    bool drawn{};
    U32 blinkPosition{};
    float drawnYaw{}, drawnSwing{};

    template <class Memory>
    bool Hit(Memory& memory) const {
        return (memory.Read(actor + Offset::DespawnTimer).value_or(0) >> 16) != 0;
    }

    bool Detached() const {
        return pattern == Pattern::Clockwise || pattern == Pattern::Counterclockwise ||
               pattern == Pattern::Blink;
    }

    float Swing() const {
        if (pattern != Pattern::Pendulum)
            return 0.f;
        return SwingLimit * std::sin(Turn * (frame % SwingFrames) / SwingFrames);
    }

    bool Visible() const {
        if (pattern == Pattern::Flash)
            return frame % (2 * HalfSecond) < HalfSecond;
        if (pattern == Pattern::Blink) {
            const U32 tick = frame % BlinkPair;
            return tick < BlinkLong ||
                   (tick >= BlinkLong + BlinkGap && tick < BlinkPair - BlinkGap);
        }
        return true;
    }

    void Advance(std::minstd_rand& generator) {
        const bool visible = Visible();
        ++frame;
        drawn = false;
        if (pattern == Pattern::Blink && !visible && Visible()) {
            // Choose any other spot once per reappearance, never per draw.
            const U32 step = std::uniform_int_distribution<U32>{1, BlinkPositions - 1}(generator);
            blinkPosition = (blinkPosition + step) % BlinkPositions;
        }
    }
};

template <class Memory>
float ReadFloat(Memory& memory, U32 at) {
    return std::bit_cast<float>(memory.Read(at).value_or(0));
}

template <class Memory>
void WriteFloat(Memory& memory, U32 at, float value) {
    memory.Write(at, std::bit_cast<U32>(value));
}

// Rotate the chain and target about the same broom attachment in the
// camera-facing plane. The game derives the hit center from this basis.
template <class Memory>
void FaceCamera(Memory& memory, U32 matrix, float x, float z, float swing) {
    const float c = std::cos(swing), s = std::sin(swing);
    const float basis[][3]{{x * c, -x * s, -z}, {s, c, 0}, {z * c, -z * s, x}};
    for (U32 row = 0; row < 3; ++row)
        for (U32 col = 0; col < 3; ++col)
            WriteFloat(memory, matrix + 16 * row + 4 * col, basis[row][col] * Scale);
}

struct Hook {
    TargetState target;
    std::minstd_rand generator{
        static_cast<U32>(std::chrono::steady_clock::now().time_since_epoch().count())};

    template <class Memory>
    void Place(Memory& memory, U32 koume, U32 matrix) const {
        // Project the chain's first column onto XZ to recover screen-right.
        const float x = ReadFloat(memory, matrix);
        const float z = ReadFloat(memory, matrix + 32);
        const float length = std::hypot(x, z);
        if (!(length > 0 && std::isfinite(length)))
            return;
        if (!target.Detached()) {
            FaceCamera(memory, matrix, x / length, z / length, target.Swing());
            return;
        }

        // After drawing the chain the game copies this matrix's translation
        // to the child. Blink holds one of eight spots on the same orbit.
        const float angle = target.pattern == Pattern::Blink
                                ? Turn * target.blinkPosition / BlinkPositions
                                : Turn * (target.frame % OrbitFrames) / OrbitFrames;
        const float side = (target.pattern == Pattern::Clockwise ? -Radius : Radius) * std::sin(angle);
        WriteFloat(memory, matrix + 12, ReadFloat(memory, koume + Offset::WorldX) + side * x / length);
        const float centerY = ReadFloat(memory, koume + Offset::WorldY) + OrbitCenterY;
        WriteFloat(memory, matrix + 28, centerY + Drop - Radius * std::cos(angle));
        WriteFloat(memory, matrix + 44, ReadFloat(memory, koume + Offset::WorldZ) + side * z / length);
    }

    template <class Memory, class Registers>
    void Handle(Memory& memory, Registers& regs, U32 hook) {
        const U32 actor = regs[4];
        // Both finish paths require strictly more hits than the upper halfword.
        // Only raise the record for these reads. Leave the saved best and the
        // unrelated lower halfword intact until the game records a win.
        const auto loadRecord = [&](U32 base) {
            const U32 word = memory.Read(base + RecordOffset).value_or(0);
            if (base == RecordBase && enabled.load() && (word >> 16) < MinimumHits - 1)
                return (word & 0xffffu) | ((MinimumHits - 1) << 16);
            return word;
        };
        switch (hook) {
        case FinishRecord:
            regs[1] = loadRecord(regs[2]);
            break;
        case ReturnRecord:
            regs[2] = loadRecord(regs[0]);
            break;
        case DisplayRecord:
            regs[0] = loadRecord(regs[0]);
            break;
        case Spawn:
            memory.Write(actor + Offset::TargetAction, regs[0]);
            target = {};
            if (enabled.load()) {
                constexpr U32 last = static_cast<U32>(Pattern::Count) - 1;
                const U32 roll = std::uniform_int_distribution<U32>{0, last}(generator);
                target = {actor, static_cast<Pattern>(roll)};
                if (target.pattern == Pattern::Blink)
                    target.blinkPosition = std::uniform_int_distribution<U32>{0, BlinkPositions - 1}(generator);
            }
            break;
        case Chain: {
            const U32 koume = regs[5];
            regs[0] = memory.Read(koume + Offset::ChainModel).value_or(0);
            if (target.actor && memory.Read(koume + Offset::Child) == target.actor) {
                const bool hit = target.Hit(memory);
                if (!hit)
                    Place(memory, koume, regs[13] + Offset::ChainMatrixOnStack);
                if (target.Detached() || (!hit && !target.Visible()))
                    regs[0] = 0; // Skip only the chain submission.
            }
            break;
        }
        case Target: {
            regs[0] = memory.Read(actor + Offset::TargetModel).value_or(0);
            if (!target.actor || actor != target.actor)
                break;
            // A hit uses the previous draw's collider. Keep that exact pose while
            // the arrow carries the target, leaving translation to the game.
            if (!target.Hit(memory)) {
                target.drawn = true;
                if (!target.Visible()) {
                    regs[0] = 0;
                    break;
                }
                const U32 yaw = memory.Read(actor + Offset::ShapeRotation).value_or(0) >> 16;
                target.drawnYaw = yaw * (std::numbers::pi_v<float> / 32768.f);
                target.drawnSwing = target.Swing();
            }
            FaceCamera(memory, regs[13], std::cos(target.drawnYaw), -std::sin(target.drawnYaw),
                       target.drawnSwing);
            break;
        }
        case RegisterCollision:
            regs[1] = regs[5] + Offset::CollisionContext;
            if (target.actor && actor == target.actor && !target.Hit(memory)) {
                // The native collider consumes the preceding draw's center.
                // Skip both registrations on hidden frames, preserving any
                // valid hit the game already resolved above this branch.
                if (!target.drawn || !target.Visible())
                    regs[15] = TargetReturnPC;
                if (target.drawn)
                    target.Advance(generator);
            }
            break;
        }
    }
};
} // namespace MM3D::KoumeTargets
