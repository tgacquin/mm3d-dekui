// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <atomic>
#include "mm3d/scene_resources.h"

namespace MM3D::ClassicStrayFairies {
using ResourceBytes::Bytes;
using ResourceBytes::Hash;
using ResourceBytes::Put;
using ResourceBytes::Read;

inline std::atomic_bool requested{}, enabled{};

// These room files end with the actor list. Move the existing bubble record
// intact between rooms, keeping its switch flag and every other actor index.
inline bool MoveFairies(Bytes& bridge, Bytes& key, Bytes& dragonflies, Bytes& ramp) {
    constexpr size_t count = 0x41;
    constexpr size_t stride = 16;
    const auto list = [](const Bytes& room, size_t expected) -> size_t {
        if (room.size() < 0x48 || room[count - 1] != 1 || room[count] != expected)
            return 0;
        const size_t start = 16 + (Read(room, 0x44) & 0xffffff);
        return start >= 0x48 && start + expected * stride == room.size() ? start : 0;
    };
    const auto from = list(dragonflies, 18);
    const auto east = list(key, 25);
    const auto snow = list(ramp, 18);
    if (!from || !east || !snow || !list(bridge, 19))
        return false;

    const auto bubble = from + 17 * stride;
    const auto hive = east + 22 * stride;
    const auto freezard_side = snow + 15 * stride;
    const auto matches = [](const Bytes& room, size_t at, unsigned actor, unsigned params) {
        return Read(room, at, 2) == actor && Read(room, at + 14, 2) == params;
    };
    if (!matches(dragonflies, bubble, 0x146, 0x5e00) || !matches(key, hive, 0x9a, 0x1e11) ||
        Read(key, hive + 10, 2) != 0x2d7f ||
        !matches(ramp, freezard_side, 0x146, 0x5e00))
        return false;

    const auto place = [](Bytes& room, size_t at, int x, int y, int z) {
        Put(room, at + 2, x, 2);
        Put(room, at + 4, y, 2);
        Put(room, at + 6, z, 2);
    };
    // Woodfall. The bridge room already has the overhead hive. Put the
    // bubble under the bridge just north of the block for a clear shot from
    // the torch. It rises up to 41 units above spawn (floor -1605, water -1515).
    const auto to = bridge.size();
    bridge.insert(bridge.end(), dragonflies.begin() + bubble, dragonflies.end());
    dragonflies.resize(bubble);
    ++bridge[count];
    --dragonflies[count];
    place(bridge, to, -1110, -1598, -120);
    // Center the hive in the north carving's mouth (930, -1352, -686).
    // Its horizontal pose pivots 11.8 units above spawn. The stem reaches
    // 7 units back into the carving. Clear only yaw, preserving time flags.
    place(key, hive, 930, -1364, -680);
    Put(key, hive + 10, 0x007f, 2);
    // Snowhead. The 3DS stair landing has a thicker lip and a shifted support.
    // Tuck the bubble behind the support from the ramp, with a clear shot
    // from the ledge by the pots. Leave the second bubble at the stone column.
    place(ramp, freezard_side, 1222, -315, -140);
    return true;
}

inline bool Prepare(Bytes woodfall, Bytes snowhead, Bytes& bridge, Bytes& key,
                    Bytes& dragonflies, Bytes& ramp) {
    // Validate both collision maps and all four rooms before moving anything.
    // The European Woodfall scene has two different bytes after collision.
    if (!SceneResources::Unpack(woodfall, 189388) || !SceneResources::Unpack(snowhead, 229284))
        return false;
    const auto wood = Hash(woodfall, 0, woodfall.size());
    const auto known = [](const Bytes& room, size_t size, std::uint64_t hash) {
        return room.size() == size && Hash(room, 0, size) == hash;
    };
    if ((wood != 0x2d5514d8129225b2ULL && wood != 0xd34d919ad922d696ULL) ||
        Hash(snowhead, 0, snowhead.size()) != 0x1c5e443b80853da6ULL ||
        !known(bridge, 455372, 0xbcfeab1ed78a8b3dULL) ||
        !known(key, 303788, 0xa8258aa8dcd9b6adULL) ||
        !known(dragonflies, 405436, 0xee45b8d1bbb5f036ULL) ||
        !known(ramp, 370876, 0xa02020ea37f0daf0ULL))
        return false;
    return MoveFairies(bridge, key, dragonflies, ramp);
}
} // namespace MM3D::ClassicStrayFairies
