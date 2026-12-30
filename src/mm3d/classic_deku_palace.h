// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <algorithm>
#include <atomic>
#include <bit>
#include "mm3d/scene_resources.h"

namespace MM3D::ClassicDekuPalace {

inline std::atomic_bool requested{false}, enabled{false};

// The Bean Seller's post-purchase message leads to the removed fountain exit.
// Keep the localized watering advice on page two, including its closing command.
inline bool RemoveShortcutHint(ResourceBytes::Bytes& data, ResourceBytes::U32 language) {
    using namespace ResourceBytes;
    constexpr U32 header = 16, stride = 20, bean_seller = 0x936;
    if (data.size() < header || Read(data, 0) != 0x47534d47 || Read(data, 12) != language)
        return false;
    const auto count = Read(data, 8);
    if (count > (data.size() - header) / stride)
        return false;
    const auto table_end = header + count * stride;
    for (U32 row = header; row < table_end; row += stride) {
        if (Read(data, row, 2) != bean_seller)
            continue;
        const auto offset = Read(data, row + 12), size = Read(data, row + 16);
        if (offset < table_end || offset > data.size() || size > data.size() - offset ||
            size < 24 || size > 2048 || (offset | size) % 2)
            return false;

        const auto length = MessageSize(data, offset, size);
        const auto first = data.begin() + offset, last = first + length;
        constexpr std::uint8_t page[]{0x31, 0, 1, 0, 0x7f, 0, 2, 0};
        const auto split = std::search(first, last, std::begin(page), std::end(page));
        if (split == last || split - first < 2 || (split - first) % 2 ||
            (split[-1] != 0x7f && !(split[-2] == 0x7f && split[-1] == 0)))
            return false;
        const auto advice = split + sizeof(page);
        if (last - advice < 18 || Read(data, advice - data.begin()) != 0x003a007f ||
            Read(data, offset + length - 8) != 0x31 || Read(data, offset + length - 4) != 0x7f ||
            std::search(advice, last, std::begin(page), std::end(page)) != last)
            return false;
        const auto end = std::copy(advice, last, first);
        std::fill(end, last, 0);
        Put(data, row + 16, end - first);
        return true;
    }
    return false;
}

// Only modify the matched set. The grotto scene also contains every other
// generic grotto, and both routes to the Bean Seller share room 12.
inline bool Prepare(ResourceBytes::Bytes& scene, ResourceBytes::Bytes& cave,
                    ResourceBytes::Bytes& palace) {
    using namespace ResourceBytes;
    if (!SceneResources::Unpack(scene, 175920) || !SceneResources::Unpack(cave, 472636) ||
        !SceneResources::Unpack(palace, 634260) ||
        Hash(scene, 0, scene.size()) != 0x7e0ed29664df5610ULL ||
        Hash(cave, 0, cave.size()) != 0x218bbaf12c74c635ULL ||
        Hash(palace, 0, palace.size()) != 0xaced1c6ac43c2136ULL)
        return false;

    // Use ordinary cave floor for the four exit triangles at (4145, 105, 1341).
    // The original garden exit at the other end uses a different surface.
    // Only the pad uses these six vertices. Match the floor at Y=103.
    for (size_t vertex = 1326; vertex <= 1331; ++vertex)
        Put(scene, 0x3a4 + 6 * vertex + 2, 103, 2);
    for (size_t face = 0xc7c4; face <= 0xc800; face += 20) {
        Put(scene, face, 14, 2);
        Put(scene, face + 16, std::bit_cast<U32>(-103.f));
    }

    // The blue pad and glow are four meshes on bones 10-13. Collapse
    // their triangles without touching the shared materials or bones 14-17.
    std::fill(cave.begin() + 0x25408, cave.begin() + 0x25a98, 0);

    // The grass in shape 3 ends at the pad. Bring its inner rim to one
    // point in bone 0's local space, keeping the existing height and normals.
    constexpr size_t positions = 0x9df4, colors = 0x18ba0, uv = 0x1d54c;
    for (auto i : {118, 119, 120, 121, 122, 123, 124, 125, 126, 127, 130, 131, 315, 316, 317}) {
        Put(cave, positions + 12 * i, std::bit_cast<U32>(383.5f));
        Put(cave, positions + 12 * i + 8, std::bit_cast<U32>(-324.25f));
        Put(cave, colors + 4 * i, Read(cave, colors + 4 * 97)); // adjacent lit grass
    }

    // The grass texture has stretched border pixels. Fit the clearing
    // inside one tile, leaving the outer four texels out on every side.
    // Measure depth and width relative to the path edge from 305 to 310.
    const auto coordinate = [&](size_t i, size_t axis) {
        return std::bit_cast<float>(Read(cave, positions + 12 * i + axis));
    };
    const auto map_grass = [&](size_t i) {
        const float x = coordinate(i, 0) - coordinate(305, 0);
        const float z = coordinate(i, 8) - coordinate(305, 8);
        const float depth = std::max(0.f, 0.5908f * x - 0.8068f * z);
        const float across = 0.8068f * x + 0.5908f * z - 66.f;
        // Ease from the narrower path to the full width of the clearing.
        const float scale = 68.5f + 32.f * std::max(0.f, 1.f - depth / 55.f);
        Put(cave, uv + 4 * i, static_cast<int>(-15520.f + 74.f * depth), 2);
        Put(cave, uv + 4 * i + 2, static_cast<int>(-8224.f + scale * across), 2);
    };
    for (size_t i = 97; i <= 131; ++i)
        map_grass(i);
    for (auto i : {304, 305, 306, 307, 308, 309, 310, 311, 312, 315, 316, 317})
        map_grass(i);
    // The path shares positions but has separate texture coordinates.
    for (auto [floor, path] : {std::pair{305, 303}, {306, 302}, {310, 314}})
        Put(cave, uv + 4 * path, Read(cave, uv + 4 * floor));

    // Room 12 already loads the small chest object. Its actor list ends at EOF.
    // Face the path (324 degrees) and use the first free grotto treasure flag.
    constexpr U32 smallChest = 5, fiveNuts = 0x29, treasure = 7;
    const auto chest = cave.size();
    cave.resize(chest + 16);
    Put(cave, chest, 0x6006, 2); // En_Box, same spawn flags as the existing chest
    Put(cave, chest + 2, 4145, 2);
    Put(cave, chest + 4, 103, 2);
    Put(cave, chest + 6, 1341, 2);
    Put(cave, chest + 8, 7, 2);
    Put(cave, chest + 10, (324 << 7) | 0x7f, 2);
    Put(cave, chest + 12, 0x7f, 2);
    Put(cave, chest + 14, (smallChest << 12) | (fiveNuts << 5) | treasure, 2);
    ++cave[0x41];

    // The exterior hole (Door_Ana 0x305) is the last actor in room 0.
    // Room 1 retains its regular garden entrance (0x306).
    --palace[0x41];
    return true;
}
} // namespace MM3D::ClassicDekuPalace
