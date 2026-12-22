// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <algorithm>
#include "mm3d/classic_bomber_dialogue.h"
#include "mm3d/notebook_popups.h"

namespace MM3D::NotebookPopups {
// Operate on a private copy at mount time. Classic Bombers has already verified
// the original archive before inserting Jim's lines, if that option is enabled.
inline bool PrepareDialogue(ClassicBombers::Bytes& data, U language, bool expanded) {
    using namespace ClassicBombers;
    const auto count = expanded ? Count : OriginalCount;
    if ((language != 2 && language != 4 && language != 8) ||
        data.size() < Header + count * Stride || Read(data, 8) != count ||
        Read(data, 12) != language ||
        (!expanded && Hash(data, 0, data.size()) != FindArchive(language)->hash))
        return false;

    unsigned records = 0, rumors = 0;
    for (U row = Header; row < Header + count * Stride; row += Stride) {
        const auto id = Read(data, row, 2);
        if (!id)
            continue;
        if (IsRumor(id)) {
            const auto start = Read(data, row + 12);
            const auto size = Read(data, row + 16);
            if (start > data.size() || size > data.size() - start || size < 18 ||
                Read(data, row + 8) != 0xff0060 || Read(data, start) != 0x32007f ||
                Read(data, start + 4) != cue || Read(data, start + size - 10) != 0x31007f)
                return false;
            // The popup plays the jingle once. Skip the scripted sound and return
            // the final advance to the Bomber. Keep the full-width text and no icon.
            Put(data, row + 12, start + 8);
            Put(data, row + 16, size - 8);
            Put(data, start + size - 8, 0x2b, 2);
            ++rumors;
        } else if (std::find(std::begin(notices), std::end(notices), id) != std::end(notices)) {
            ++records;
        } else {
            continue;
        }
        // Use ordinary dialogue styling while retaining the native portrait/item.
        Put(data, row + 8, 0, 2);
    }
    return records == 192 && rumors == 62;
}
} // namespace MM3D::NotebookPopups
