// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <span>
#include "mm3d/scene_resources.h"

namespace MM3D::PoePreview {
using namespace ResourceBytes;

inline std::atomic_bool ready{}, enabled{};
inline constexpr char Room[] = "/scenes/z2_alley_0_info.zsi";
constexpr size_t Size = 694508, Header = 0x38;
constexpr size_t Objects = Size, Actors = Objects + 32;

// Keep both original commands and their lists intact. RomFS size is fixed at
// mount time, so stage the extra lists once, even if F1 is opened much later.
inline bool Prepare(Bytes& room) {
    if (!SceneResources::Unpack(room, Size))
        return false;
    const auto hash = Hash(room, 0, Size);
    if (hash != 0x93a84ea057a73c9eULL && hash != 0x6385a310925d8e5cULL) // stock / Classic Bombers
        return false;

    const auto objects = 16 + Read(room, Header + 4);
    const auto actors = 16 + Read(room, Header + 12);
    const auto length = room[Header + 9] * 16;
    room.resize(Actors + length + 16);
    std::copy_n(room.data() + objects, 28, room.data() + Objects);
    Put(room, Objects + 28, 0x1c3, 2); // zelda_po
    std::copy_n(room.data() + actors, length, room.data() + Actors);

    // En_Poh from z2_inisie_r_2, on the bank ahead of the South Clock Town entrance.
    constexpr std::array<int, 8> poe{0x183, -1800, -120, 335, 7, 0x877f, 0x7f, 0xff};
    for (size_t i = 0; i < poe.size(); ++i)
        Put(room, Actors + length + i * 2, poe[i], 2);
    return true;
}

// Switch both commands in one read. Partial header reads always get the
// original pair, so a toggle cannot point a native list at an extra actor.
inline void Apply(std::span<std::uint8_t> data, size_t offset) {
    if (offset > Header || data.size() < Header + 16 - offset || !enabled.load())
        return;
    auto commands = data.subspan(Header - offset, 16);
    ++commands[1];
    ++commands[9];
    for (unsigned i = 0; i < 4; ++i) {
        commands[4 + i] = (Objects - 16) >> (i * 8);
        commands[12 + i] = (Actors - 16) >> (i * 8);
    }
}
} // namespace MM3D::PoePreview
