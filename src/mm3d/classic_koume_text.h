// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/classic_fairy_text.h"
#include "mm3d/classic_koume.h"

namespace MM3D::ClassicKoume {
// The win dialogue never names the item. Exchange the reward clauses in
// the two completed Event Notes only, after recognizing both original rows.
inline bool SwapNotes(std::string& cruise, std::string& grave) {
    std::uint64_t hash = 0xcbf29ce484222325ULL;
    for (const auto* row : {&cruise, &grave})
        for (unsigned char c : *row)
            hash = (hash ^ c) * 0x100000001b3ULL;
    using ClassicFairies::Join;
    const auto exchange = [&](unsigned a, unsigned b) {
        auto heart = Join(cruise.substr(0, a), grave, b);
        grave = Join(grave.substr(0, b), cruise, a);
        cruise = std::move(heart);
    };
    switch (hash) {
    case 0x426e88195d3894ebULL: // English, include a/an
        exchange(75, 102);
        break;
    case 0xd65d9d0c5e496d27ULL: // US French
        exchange(109, 118);
        break;
    case 0x07738765dd03ad41ULL: // European French
        exchange(109, 110);
        break;
    case 0x478eff5d7392f6c1ULL: { // Spanish, keep the bottle on line four
        auto heart = Join(cruise.substr(0, 84), grave, 100);
        auto bottle = grave.substr(0, 99) + std::string("\x7f\1\0", 3) + cruise.substr(84, 20);
        grave = Join(bottle, grave, 125);
        cruise = std::move(heart);
        break;
    }
    case 0x44cd9630033dda0dULL: { // Italian, un / un'
        auto heart = Join(cruise.substr(0, 89) + std::string("\x7f\1\0", 3), grave, 120);
        grave = Join(grave.substr(0, 117), cruise, 87);
        cruise = std::move(heart);
        break;
    }
    case 0x1b6cf1e7c0e79e85ULL: { // German, ein / eine and final verb
        auto heart = Join(cruise.substr(0, 86) + " ", grave, 108);
        heart = Join(heart.substr(0, heart.find("Herzteil") + 8), cruise, 107);
        auto bottle = grave.substr(0, 105) + "e" + std::string("\x7f\0\1\0", 4);
        bottle = Join(bottle, cruise, 88);
        grave = Join(bottle.substr(0, bottle.find('!')) + " ", grave, 128);
        cruise = std::move(heart);
        break;
    }
    case 0x9e2ca30a6cb572d1ULL: { // Japanese UTF-16, preserve ruby controls
        auto bottle = cruise.substr(184, 8);
        cruise.replace(184, 8, grave, 158, 14);
        grave.replace(158, 14, bottle);
        break;
    }
    default:
        return false;
    }
    return true;
}

struct Text {
    using Archive = ClassicFairies::Text;
    Archive archive;

    template <class M>
    void Message(M& m, U32 owner, U32 id, const RewardHistory& history) {
        if ((id != CruiseText && id != GraveText) || !ClassicFairies::Pointer(owner, 20)) return;
        const U32 start = m.Read(owner + 4).value_or(0);
        const bool on = Swapped(history, m.Read(Slot).value_or(3) & 0xffff);
        if (archive.self == owner && archive.base == start && !archive.edits.empty()) {
            const auto& first = archive.edits.front();
            if (m.Read(first.address) == (archive.swapped ? first.swapped : first.original) &&
                archive.Select(m, on)) return;
        }
        archive = {};
        if (!on) return;
        const auto size = m.Read(owner + 12).value_or(0);
        if (size < 16 || !ClassicFairies::Pointer(start, size) || m.Read(owner + 8) != start + 16 ||
            m.Read(owner + 16) != 20 || m.Read(start) != 0x47534d47 || m.Read(start + 4) != 1)
            return;
        const auto count = m.Read(start + 8).value_or(0);
        if (!count || count > 20000 || 16 + 20 * count > size) return;
        // Pool alignment padding between these rows. StageRows rejects gaps
        // and keeps all intervening notes byte-for-byte intact.
        std::vector<Archive::Row> rows;
        for (U32 key = CruiseText; key <= GraveText; ++key) {
            auto row = Archive::ReadRow(m, start, size, count, key);
            if (!row) return;
            rows.push_back(std::move(*row));
        }
        Archive next;
        if (!SwapNotes(rows.front().bytes, rows.back().bytes) ||
            !Archive::StageRows(m, start, rows, next.edits)) return;
        next.base = start;
        next.self = owner;
        if (next.Select(m, true)) archive = std::move(next);
    }
};
} // namespace MM3D::ClassicKoume
