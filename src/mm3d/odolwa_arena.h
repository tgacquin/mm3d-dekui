// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/project_restoration.h"
#include "mm3d/resource_bytes.h"

namespace MM3D::OdolwaArena {

inline constexpr char Room[] = "/scenes/z2_miturin_bs_0_info.zsi";

inline bool Enabled() {
    namespace PR = ProjectRestoration;
    return !PR::incompatible && !(PR::requested_disabled.load() & (1u << PR::Odolwa));
}

inline bool Prepare(ResourceBytes::Bytes& room) {
    // USA, EUR and JP share this room. The center flower is actor 26 of 30.
    // Only the four outer flowers follow it, so the list can end there.
    constexpr unsigned ActorsThroughCenterFlower = 26;
    // The LzS stream stores the actor count as an unreferenced literal.
    // Match the complete file before editing it in place, including for raw ZSI mods.
    constexpr struct {
        std::size_t size;
        std::uint64_t hash;
        std::size_t count_offset;
    } layouts[] = {
        {437874, 0xd80bde6b57963384ULL, 0x50}, // LzS
        {621536, 0x73ac06719337f41fULL, 0x41}, // ZSI
    };
    for (const auto& layout : layouts) {
        if (room.size() == layout.size && ResourceBytes::Hash(room, 0, room.size()) == layout.hash) {
            room[layout.count_offset] = ActorsThroughCenterFlower;
            return true;
        }
    }
    return false;
}

} // namespace MM3D::OdolwaArena
