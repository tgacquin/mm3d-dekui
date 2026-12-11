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
struct Sites { U32 yaw, pitch, yaw_call, pitch_call; };
constexpr Sites Retail{0x46fd94, 0x46fdc0, 0xebf484a7, 0xebf4849c};
constexpr Sites Restoration{0x46fc3c, 0x46fc68, 0xebf48554, 0xebf48549};
constexpr U32 Word = 0xe3a02001, SVC = 0xfffb72;
inline const Sites* SitesAt(U32 pc) {
    if (pc == Retail.yaw || pc == Retail.pitch) return &Retail;
    if (pc == Restoration.yaw || pc == Restoration.pitch) return &Restoration;
    return nullptr;
}
template<class M> bool Matches(M& code, const Sites& s) {
    return code.Read(s.yaw - 8) == 0xe1d411f4 && code.Read(s.pitch - 12) == 0xe1d411f6 &&
           code.Read(s.yaw) == Word && code.Read(s.pitch) == Word &&
           code.Read(s.yaw + 4) == s.yaw_call && code.Read(s.pitch + 4) == s.pitch_call &&
           code.Read(s.yaw + 8) == 0xe1c401b4 && code.Read(s.pitch + 8) == 0xe1c401b6;
}

template<class R, class F> void Prepare(R& regs, F& floats) {
    // At the native half-step, trunc(0.5 - velocity / 2) is zero for
    // velocities +1 and +2. Let a released axis settle inside that range.
    regs[2] = regs[0] == 0 ? 3u : 1u;
    const float speed = sensitivity.load();
    const float rise = acceleration.load(), fall = deceleration.load();
    if (speed == 1.f && rise == NativeTime && fall == NativeTime) return;

    const int current = static_cast<std::int16_t>(regs[1]);
    // Keep even a full reversal within the smoother's signed 16-bit difference.
    const int target = std::clamp<int>(std::lround(static_cast<std::int16_t>(regs[0]) * speed), -16383, 16383);
    regs[0] = static_cast<U32>(target);
    const bool reversing = (current < 0 && target > 0) || (current > 0 && target < 0);
    const float seconds = reversing || std::abs(target) > std::abs(current)
                              ? rise : fall;
    if (seconds == NativeTime) {
        regs[2] = target == 0 ? 3u : 1u;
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
