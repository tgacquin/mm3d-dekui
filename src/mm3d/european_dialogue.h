// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include "mm3d/translation.h"

namespace MM3D::EuropeanDialogue {

// Setup appends immutable variant spans from the player's archive. The native
// row initially points to the original message. Switch only a recognized row.
template <class Memory>
bool Select(Memory& memory, std::uint32_t self, std::uint32_t id, unsigned variants,
            unsigned selected) {
    using U32 = std::uint32_t;
    if (selected >= variants || !Translation::Pointer(self, 20))
        return false;
    const U32 base = memory.Read(self + 4).value_or(0), size = memory.Read(self + 12).value_or(0);
    if (size < 32 || size % 4 || !Translation::Pointer(base, size) ||
        memory.Read(self + 8) != base + 16 || memory.Read(self + 16) != 20 ||
        memory.Read(base) != 0x47534d47 || memory.Read(base + 4) != 1 ||
        memory.Read(base + size - 4) != 0x314c4150)
        return false;
    const U32 language = memory.Read(base + 12).value_or(0);
    if ((language != 1 && language != 32 && language != 64 && language != 128 && language != 256) ||
        memory.Read(base + size - 8) != language)
        return false;
    const U32 count = memory.Read(base + 8).value_or(0),
              entries = memory.Read(base + size - 12).value_or(0);
    const U32 directory = memory.Read(base + size - 16).value_or(0);
    if (!count || count > 20000 || !entries || entries > count || directory % 4 ||
        directory < 16 + 20 * count || size - 16 < entries * 16 ||
        directory != size - 16 - entries * 16)
        return false;
    U32 lo = 0, hi = entries;
    while (lo < hi) {
        const auto mid = lo + (hi - lo) / 2, slot = base + directory + 16 * mid;
        const auto key = memory.Read(slot);
        if (!key)
            return false;
        if (*key < id) {
            lo = mid + 1;
            continue;
        }
        if (*key > id) {
            hi = mid;
            continue;
        }
        const auto row = memory.Read(slot + 4).value_or(0),
                   table = memory.Read(slot + 8).value_or(0);
        if (memory.Read(slot + 12) != variants || row < 16 || (row - 16) % 20 ||
            (row - 16) / 20 >= count || table % 4 || table < 16 + 20 * count || table > directory ||
            16 * variants > directory - table ||
            (memory.Read(base + row).value_or(~0u) & 0xffff) != id)
            return false;
        std::array<U32, 4> current{}, desired{};
        for (unsigned j = 0; j < 4; ++j) {
            auto word = memory.Read(base + row + 4 + 4 * j);
            if (!word)
                return false;
            current[j] = *word;
        }
        bool recognized = false;
        for (unsigned i = 0; i < variants; ++i) {
            std::array<U32, 4> record{};
            for (unsigned j = 0; j < 4; ++j) {
                auto word = memory.Read(base + table + 16 * i + 4 * j);
                if (!word)
                    return false;
                record[j] = *word;
            }
            const auto offset = record[2], length = record[3];
            if (offset % 2 || offset < 16 + 20 * count || offset > table || !length ||
                length > table - offset)
                return false;
            if (i == selected)
                desired = record;
            recognized |= current == record;
        }
        if (!recognized)
            return false;
        for (unsigned j = 0; j < 4; ++j)
            if (current[j] != desired[j])
                memory.Write(base + row + 4 + 4 * j, desired[j]);
        return true;
    }
    return false;
}
}
