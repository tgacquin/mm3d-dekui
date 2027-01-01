// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/resource_bytes.h"

namespace MM3D::ClassicTatl {

// The last actor in the palace garden keeps requesting 0x27a while Deku Link
// is in range. Exclude it from the spawn list without moving any room data.
inline bool SkipPalaceFlightHint(ResourceBytes::Bytes& room) {
    using namespace ResourceBytes;
    constexpr size_t count = 36, stride = 16;
    if (room.size() < 0x48 + count * stride || Read(room, 0) != 0x0949535a ||
        Read(room, 0x40) != (count << 8 | 1) ||
        Read(room, 0x44) != room.size() - count * stride - 16)
        return false;

    const auto at = room.size() - stride;
    if (Read(room, at, 2) != 0xe060 || Read(room, at + 2, 2) != 1255 ||
        Read(room, at + 4, 2) != 160 || Read(room, at + 6, 2) != 900 ||
        Read(room, at + 8, 2) != 0x387 || Read(room, at + 10, 2) != 0 ||
        Read(room, at + 12, 2) != 0x3fff || Read(room, at + 14, 2) != 0x9f7a)
        return false;
    --room[0x41];
    return true;
}

// Leaving the palace for the flower pads starts j_tutorial_pond.jdx through
// a one-shot proximity actor. Classic Soaring appends the owl and engraving
// to this list, so use the relocated list pointer and preserve its tail.
inline bool SkipPondTutorial(ResourceBytes::Bytes& ledge) {
    using namespace ResourceBytes;
    constexpr size_t count = 0x41, stride = 16, trigger = 39;
    if (ledge.size() < 0x48 || Read(ledge, 0) != 0x0949535a || ledge[0x40] != 1 ||
        (ledge[count] != 40 && ledge[count] != 42))
        return false;
    const size_t start = 16 + size_t(Read(ledge, 0x44));
    if (start < 0x48 || start > ledge.size() || ledge.size() - start != ledge[count] * stride)
        return false;

    const size_t at = start + trigger * stride;
    if (Read(ledge, at, 2) != 0x250 || Read(ledge, at + 2, 2) != std::uint16_t(-1507) ||
        Read(ledge, at + 4, 2) != 216 || Read(ledge, at + 6, 2) != 1529 ||
        Read(ledge, at + 8, 2) != 0 || Read(ledge, at + 10, 2) != 36 ||
        Read(ledge, at + 12, 2) != 0 || Read(ledge, at + 14, 2) != 0x8908)
        return false;
    ledge.erase(ledge.begin() + at, ledge.begin() + at + stride);
    --ledge[count];
    return true;
}

} // namespace MM3D::ClassicTatl
