// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <algorithm>
#include <span>
#include "mm3d/classic_bomber_dialogue.h"
#include "mm3d/notebook_popups.h"

namespace MM3D::NotebookPopups {
// Use the archive's own GMSG language ID, including distinct US and PAL slots.
struct DialogueFile {
    const char* path;
    U language;
};
inline std::span<const DialogueFile> DialogueFiles(std::uint64_t title, bool imported) {
    static constexpr DialogueFile usa[]{
        {"/message/us/use.gmsg", 2}, {"/message/us/usf.gmsg", 4}, {"/message/us/uss.gmsg", 8}};
    static constexpr DialogueFile europe[]{
        {"/message/eu/eue.gmsg", 16}, {"/message/eu/eug.gmsg", 32}, {"/message/eu/euf.gmsg", 64},
        {"/message/eu/eus.gmsg", 128}, {"/message/eu/eui.gmsg", 256}};
    static constexpr DialogueFile japan[]{{"/message/jp/jpj.gmsg", 1}};
    if (imported)
        return {};
    switch (title) {
    case Region::USA: return usa;
    case Region::Europe: return europe;
    case Region::Japan: return japan;
    default: return {};
    }
}

// Operate on a private copy at mount time. Classic Bombers has already verified
// the original archive before inserting Jim's lines, if that option is enabled.
inline bool PrepareDialogue(ClassicBombers::Bytes& data, U language, bool expanded) {
    using namespace ClassicBombers;
    const auto count = expanded ? Count : OriginalCount;
    const auto* archive = FindArchive(language);
    if (!archive ||
        data.size() < Header + count * Stride || Read(data, 8) != count ||
        Read(data, 12) != language ||
        (!expanded && Hash(data, 0, data.size()) != archive->hash))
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
