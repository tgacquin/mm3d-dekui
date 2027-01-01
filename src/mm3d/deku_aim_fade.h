// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <atomic>
#include <cstdint>
#include "mm3d/third_person_aim.h"

namespace MM3D::DekuAimFade {

// Keep the amount and its lifetime together across the guest/render threads.
// The renderer can be one top-screen swap behind the camera hook.
inline std::atomic<std::uint64_t> sample{};

inline void Publish(std::uint64_t frame, unsigned generation, std::uint8_t amount) {
    sample.store((frame << 24) | (std::uint64_t(generation & 0xffff) << 8) | amount);
}

inline std::uint8_t Amount(std::uint64_t frame, unsigned generation) {
    const auto value = sample.load();
    if (!(value & 255) || frame - (value >> 24) > 1 ||
        ((value >> 8) & 0xffff) != (generation & 0xffff) || !ThirdPersonAim::enabled.load())
        return 0;
    return static_cast<std::uint8_t>(value);
}

// link_deknuts CMB primitives in index-buffer order. Check the shared first
// primitive even for tiny face details whose own indices are not distinctive.
// Texture replacements are independent of this buffer.
template <class Memory>
bool BodyDraw(Memory& memory, std::uint32_t address, unsigned count, bool wide) {
    struct Primitive {
        unsigned offset, count;
        bool wide;
    };
    static constexpr Primitive body[] = {
        {0,192,false},     {192,108,false},  {300,258,false},  {558,192,false},
        {750,108,false},   {858,258,false},  {1116,318,false}, {1434,108,false},
        {1542,618,true},   {2778,948,true},  {4674,474,true},  {5622,180,true},
        {5982,108,false},  {6090,315,false}, {6406,408,false}, {6814,132,false},
        {6946,132,false},  {7078,3,false},   {7082,48,false},  {7130,378,false},
        {7508,414,false},  {7922,456,false}, {8378,720,false}, {9098,348,false},
        {9446,6,false},
    };
    for (const auto& part : body) {
        if (count != part.count || wide != part.wide || address < part.offset)
            continue;
        const auto ref = memory.GetPhysicalRef(address - part.offset);
        if (ref.GetSize() < 9452)
            continue;
        std::uint32_t hash = 2166136261u;
        for (auto byte : ref.template GetReadBytes<std::uint8_t>(body[0].count))
            hash = (hash ^ byte) * 16777619u;
        if (hash == 0x973e9ed4u)
            return true;
    }
    return false;
}
} // namespace MM3D::DekuAimFade
