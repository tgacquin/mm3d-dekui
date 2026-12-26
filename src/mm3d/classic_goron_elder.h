// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <algorithm>
#include <atomic>
#include "mm3d/scene_resources.h"

namespace MM3D::ClassicGoronElder {
inline std::atomic_bool requested{false}, enabled{false};

// Both winter scenes retain the Elder's walk paths, reveal cameras and linked
// lesson cutscenes. Only publish the two rooms together, with matching scenes.
inline bool Prepare(ResourceBytes::Bytes& islands, ResourceBytes::Bytes& village,
                    ResourceBytes::Bytes& island_scene, ResourceBytes::Bytes& village_scene) {
    using namespace ResourceBytes;
    const auto matches = [](Bytes& data, size_t size, std::uint64_t hash) {
        return SceneResources::Unpack(data, size) && Hash(data, 0, size) == hash;
    };
    if (!matches(islands, 652328, 0xc8ad65cd47f8800eULL) ||
        !matches(village, 904992, 0x50fd3a9e30bef868ULL) ||
        !matches(island_scene, 92520, 0x6fa0551b979a6a8cULL) ||
        !SceneResources::Unpack(village_scene, 94652))
        return false;

    // The three original village scenes differ by one byte at 0x13913.
    const auto hash = Hash(village_scene, 0, village_scene.size());
    if (hash != 0xdd64a81365073604ULL && hash != 0x7c378c40ccf378b3ULL &&
        hash != 0x80927480a8898014ULL)
        return false;

    const auto snowball = [](Bytes& room, size_t index, const Bytes& scene, size_t paths,
                             U32 path, U32 reveal, U32 half_days) {
        const auto actor = 16 + Read(room, 0x44) + index * 16;
        const auto start = 16 + Read(scene, paths + path * 8 + 4);
        Put(room, actor, 0x816d, 2); // Obj_Snowball with the native spawn flags
        std::copy_n(scene.begin() + start, 6, room.begin() + actor + 2);
        Put(room, actor + 8, half_days >> 7, 2);
        Put(room, actor + 10, (1 << 7) | reveal, 2); // type 1 spawns En_Jg
        Put(room, actor + 12, half_days & 0x7f, 2);
        Put(room, actor + 14, (path << 10) | 0x0e, 2);
    };

    // Reuse the exposed Elder and Final Day snowball slots in Twin Islands.
    const auto island_paths = 16 + Read(island_scene, 0x44);
    snowball(islands, 11, island_scene, island_paths, 1, 13, 0xc0);
    snowball(islands, 12, island_scene, island_paths, 2, 14, 0x30);

    // The winter village already loads object 0x1f8. Its actor list ends at EOF.
    village.resize(village.size() + 16);
    snowball(village, village[0x41], village_scene, 16 + Read(village_scene, 0x4c), 3, 14, 0x0c);
    ++village[0x41];
    return true;
}
} // namespace MM3D::ClassicGoronElder
