// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "mm3d/classic_bomber_dialogue.h"

namespace MM3D::ClassicBombers {
namespace Tower {
constexpr U32 GiftStart = 420, StationaryShot = 710, Farewell = 810;
constexpr U32 RemovedFrames = Farewell - GiftStart;
constexpr U32 Text = 10, Salesman = 130, Fanfare = 300;

inline U32 Retime(U32 track, U32 frame) {
    // The salesman's poses are keyed one frame ahead of the camera.
    const U32 cut = track == Salesman ? GiftStart - 1 : GiftStart;
    if (frame <= cut)
        return frame;
    return frame - std::min(frame - cut, RemovedFrames);
}

inline size_t RowSize(U32 track) {
    switch (track) {
    case Text:
        return 12;
    case 150:
    case 152:
        return 8;
    default:
        return 48;
    }
}
} // namespace Tower

// Edit only the known meetmask_link_end script. Keep its slot the same
// size so all scene pointers and the other cutscenes remain valid.
inline Bytes SkipSalesmanGift(const Bytes& scene) {
    constexpr size_t start = 0x8d9c, end = 0x9edc;
    if (scene.size() != 50076 || Hash(scene, start, end) != 0x6b5f7a379a06a6caULL)
        return {};
    constexpr size_t firstShot = 0x93fc, nextShot = 0x9750, tracks = 0x9964;
    // The two gift shots end at 710. The explanation also occupies the
    // first 100 frames of the stationary shot shared with the farewell.
    constexpr U32 explanation = Tower::Farewell - Tower::StationaryShot;
    Bytes out(scene.begin(), scene.begin() + firstShot);
    out.insert(out.end(), scene.begin() + nextShot, scene.begin() + tracks);
    // The shot header, target and eye each carry the same duration.
    for (auto offset : {6, 10, 22}) {
        const U32 duration = Read(scene, nextShot + offset, 2);
        Put(out, firstShot + offset, duration - explanation, 2);
    }
    Put(out, start + 48, 9); // omit the gift fanfare track
    Put(out, start + 52, Read(scene, start + 52) - Tower::RemovedFrames);
    Put(out, start + 60, Read(scene, start + 60) - (nextShot - firstShot));

    for (size_t pos = tracks; pos < end;) {
        const auto type = Read(scene, pos), count = Read(scene, pos + 4);
        if (type == Tower::Fanfare)
            break;
        const auto width = Tower::RowSize(type);
        const auto header = out.size();
        out.insert(out.end(), scene.begin() + pos, scene.begin() + pos + 8);
        pos += 8;
        U32 kept = 0;
        for (U32 i = 0; i < count; ++i, pos += width) {
            // The same cut removes the gift text, popup and silent intervals.
            const U32 from = Tower::Retime(type, Read(scene, pos + 2, 2));
            const U32 to = Tower::Retime(type, Read(scene, pos + 4, 2));
            if (from == to)
                continue;

            const auto row = out.size();
            out.insert(out.end(), scene.begin() + pos, scene.begin() + pos + width);
            if (type == Tower::Text && Read(scene, pos, 2) == 0x2053)
                Put(out, row, 0x71c, 2); // private farewell triggers save compatibility
            Put(out, row + 2, from, 2);
            Put(out, row + 4, to, 2);
            ++kept;
        }
        Put(out, header + 4, kept);
    }
    out.resize(end);
    out.insert(out.end(), scene.begin() + end, scene.end());
    return out;
}
} // namespace MM3D::ClassicBombers
