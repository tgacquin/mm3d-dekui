// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <algorithm>
#include <atomic>
#include "mm3d/scene_resources.h"

namespace MM3D::ClassicBomberLocations {
using ResourceBytes::Bytes;
using ResourceBytes::Hash;
using ResourceBytes::Put;
using ResourceBytes::Read;

inline std::atomic_bool requested{}, enabled{};

// North and East retain the missing hide-and-seek actors in alternate setups.
// Their low parameter bytes (13 and 22) match the two crate hiders' catch
// flags. Keep the local high byte for each destination's scene references.
inline bool Prepare(Bytes& north, Bytes& east, Bytes& south, Bytes& pool) {
    const auto known = [](Bytes& room, size_t size, std::uint64_t hash) {
        return SceneResources::Unpack(room, size) && Hash(room, 0, size) == hash;
    };
    if (!known(north, 1107340, 0x3a90c41176f40f1eULL) ||
        !known(east, 970480, 0x022a276e3ac3086bULL) ||
        !known(south, 987980, 0x713e980bef19108bULL) ||
        !known(pool, 694508, 0x93a84ea057a73c9eULL))
        return false;

    // Only the normal room header changes. Its actor list is followed by
    // other setups, so append a new list without shifting any existing data.
    const auto add = [](Bytes& room, size_t source) {
        constexpr size_t header = 0x48;
        const size_t start = 16 + Read(room, header + 4);
        const size_t size = room[header + 1] * 16;
        const size_t end = room.size();
        room.resize(end + size + 16);
        std::copy_n(room.data() + start, size, room.data() + end);
        std::copy_n(room.data() + source, 16, room.data() + end + size);
        Put(room, header + 4, end - 16);
        ++room[header + 1];
    };
    add(north, 0x10e4cc);
    add(east, 0xecd78);

    // The hiding crate (005b, 8280) immediately precedes its Bomber.
    // South has one more actor after the pair. Leave alternate lists alone.
    const auto remove_pair = [](Bytes& room, size_t header, size_t crate) {
        const size_t end = 16 + Read(room, header + 4) + room[header + 1] * 16;
        std::copy(room.begin() + crate + 32, room.begin() + end, room.begin() + crate);
        room[header + 1] -= 2;
    };
    remove_pair(south, 0x48, 0xf0fb8);
    remove_pair(pool, 0x40, 0xa98cc);
    return true;
}
} // namespace MM3D::ClassicBomberLocations
