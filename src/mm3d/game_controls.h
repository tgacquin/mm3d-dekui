// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include "mm3d/guest_addresses.h"

namespace MM3D::GameControls {

struct Field {
    const char* key;
    const char* label;
    std::uint32_t offset;
    std::array<const char*, 4> choices;
    int count;
    bool camera_axes = false;
};

constexpr std::array<const char*, 4> Camera{"Normal", "Invert Y-axis", "Invert X-axis",
                                            "Invert both axes"};
inline constexpr std::array<Field, 5> Fields{
    {{"l_targeting", "L-Targeting", 0x51f, {"Switch", "Hold"}, 2},
     {"free_camera_axes", "Free Camera", 0x52d, Camera, 4, true},
     {"first_person_axes", "First-Person Camera", 0x524, Camera, 4, true},
     {"swimming_controls", "Swimming Controls", 0x52c, {"Normal", "Invert Y-axis"}, 2},
     {"motion_controls", "Motion Controls", 0x520, {"On", "Off"}, 2}}};
using Values = std::array<int, Fields.size()>;
constexpr Values Defaults{}; // Switch, normal camera axes and swimming, motion controls on.
inline std::array<std::atomic<int>, 5> overrides{};

inline void Configure(const Values& values) {
    for (unsigned i = 0; i < Fields.size(); ++i)
        overrides[i] = values[i];
}

// The original Options handler reads/writes these individual bytes in the loaded file.
// Apply on the emulation thread so native gameplay and normal saves see the same values.
template <class Memory>
void Update(Memory& memory) {
    constexpr std::uint32_t base = GuestAddress::SettingsBase;
    const auto owner = memory.Read32OrNullopt(GuestAddress::CurrentPagePointer).value_or(0);
    if (!owner || memory.Read32OrNullopt(owner) != 0x639e44 ||
        memory.Read32OrNullopt(0x5a35f4) != base || memory.Read32OrNullopt(0x5a3b00) != base)
        return;
    for (unsigned i = 0; i < Fields.size(); ++i) {
        const auto& f = Fields[i];
        const int requested = overrides[i].load();
        const int value = memory.Read8(base + f.offset);
        if (requested >= 0 && requested < f.count && requested != value)
            memory.Write8(base + f.offset, requested);
    }
    if (memory.Read8(base + 0x521) != 1)
        memory.Write8(base + 0x521, 1); // Circle Pad Pro enabled.
}
}
