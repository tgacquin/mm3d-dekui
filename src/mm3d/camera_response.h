// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <algorithm>
#include <atomic>
#include <bit>
#include <cmath>
#include <cstdint>

namespace MM3D::CameraResponse {

using U32 = std::uint32_t;

constexpr float NativeTime = .2f;
constexpr float MinimumSensitivity = .25f, MaximumSensitivity = 3.f;

struct Options {
    float sensitivity = 1.f;
    float acceleration = NativeTime;
    float deceleration = NativeTime;
};

inline std::atomic<float> sensitivity{1.f}, acceleration{NativeTime}, deceleration{NativeTime};

inline void Apply(const Options& options) {
    sensitivity.store(options.sensitivity);
    acceleration.store(options.acceleration);
    deceleration.store(options.deceleration);
}

// Both versions prepare (target velocity, previous velocity, snap threshold, blend)
// immediately before the native signed-angle smoother, once for each stick axis.
struct Sites {
    U32 yaw, pitch, yaw_call, pitch_call;
};

constexpr Sites Retail{0x46fd94, 0x46fdc0, 0xebf484a7, 0xebf4849c};
constexpr Sites Restoration{0x46fc3c, 0x46fc68, 0xebf48554, 0xebf48549};
constexpr U32 Word = 0xe3a02001, SVC = 0xfffb72;

inline const Sites* SitesAt(U32 pc) {
    if (pc == Retail.yaw || pc == Retail.pitch)
        return &Retail;
    if (pc == Restoration.yaw || pc == Restoration.pitch)
        return &Restoration;
    return nullptr;
}

template <class Memory>
bool Matches(Memory& code, const Sites& sites) {
    return code.Read(sites.yaw - 8) == 0xe1d411f4 && code.Read(sites.pitch - 12) == 0xe1d411f6 &&
           code.Read(sites.yaw) == Word && code.Read(sites.pitch) == Word &&
           code.Read(sites.yaw + 4) == sites.yaw_call &&
           code.Read(sites.pitch + 4) == sites.pitch_call &&
           code.Read(sites.yaw + 8) == 0xe1c401b4 && code.Read(sites.pitch + 8) == 0xe1c401b6;
}

// A reversal uses the acceleration setting even if the new speed is lower.
inline float ResponseTime(int current, int target, float acceleration_time,
                          float deceleration_time) {
    const bool reversing = (current < 0 && target > 0) || (current > 0 && target < 0);
    return reversing || std::abs(target) > std::abs(current) ? acceleration_time
                                                             : deceleration_time;
}

template <class Registers, class FloatRegisters>
void Prepare(Registers& regs, FloatRegisters& floats) {
    // At the native half-step, trunc(0.5 - velocity / 2) is zero for
    // velocities +1 and +2. Let a released axis settle inside that range.
    regs[2] = regs[0] == 0 ? 3u : 1u;
    const float sensitivity_scale = sensitivity.load();
    const float acceleration_time = acceleration.load(), deceleration_time = deceleration.load();
    if (sensitivity_scale == 1.f && acceleration_time == NativeTime &&
        deceleration_time == NativeTime)
        return;

    const int current_velocity = static_cast<std::int16_t>(regs[1]);
    // Keep even a full reversal within the smoother's signed 16-bit difference.
    const int target_velocity = std::clamp<int>(
        std::lround(static_cast<std::int16_t>(regs[0]) * sensitivity_scale), -16383, 16383);
    regs[0] = static_cast<U32>(target_velocity);
    const float seconds =
        ResponseTime(current_velocity, target_velocity, acceleration_time, deceleration_time);
    if (seconds == NativeTime) {
        regs[2] = target_velocity == 0 ? 3u : 1u;
        return;
    }

    // Free-camera simulation ticks at 30 Hz independently of presentation FPS.
    // The native half-step leaves 1/64 of the error after six ticks.
    const float blend = seconds > 0.f ? 1.f - std::exp2(-NativeTime / seconds) : 1.f;
    floats[0] = std::bit_cast<U32>(blend);
    // The native helper truncates (0.5 + signed step) to an integer. Snap
    // near the target so a small residual velocity cannot coast indefinitely.
    regs[2] = seconds > 0.f ? static_cast<U32>(std::ceil(1.5f / blend)) : 65536u;
}
} // namespace MM3D::CameraResponse
