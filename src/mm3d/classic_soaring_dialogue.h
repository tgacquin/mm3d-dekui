// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/classic_bomber_dialogue.h"

namespace MM3D::ClassicSoaring {
// US N64 message 0xBFA. The 3DS line points to the entrance owl statue,
// which cannot be seen from the waterfall. Keep the normal advance to 0xBFB.
inline constexpr ClassicBombers::Dialogue::Line OwlQuestion{
    0xbfa, "Before coming here, had you not\n"
           "seen any of the [stone statues] that\n"
           "bear close resemblance to me?"};

inline bool PrepareDialogue(ResourceBytes::Bytes& data, ResourceBytes::U32 language, bool verified) {
    using namespace ClassicBombers;
    const auto* archive = FindArchive(language);
    if (!archive || Region::TextLanguage(language) != 2 || data.size() < Header ||
        Read(data, 12) != language || (!verified && Hash(data, 0, data.size()) != archive->hash))
        return false;
    const U32 count = Read(data, 8);
    if ((count != OriginalCount && count != Count) || data.size() < Header + count * Stride)
        return false;

    for (U32 row = Header; row < Header + count * Stride; row += Stride) {
        if (Read(data, row, 2) != OwlQuestion.id)
            continue;
        const auto offset = Read(data, row + 12), size = Read(data, row + 16);
        if (offset < Header + count * Stride || offset > data.size() || size != 88 ||
            size > data.size() - offset || Hash(data, offset, offset + size) != 0x2081982d3a7c593dULL)
            return false;

        // The longer question needs its own space. English has no PAL1 footer.
        const auto text = Dialogue::Encode(OwlQuestion);
        Put(data, row + 12, data.size());
        Put(data, row + 16, text.size());
        data.insert(data.end(), text.begin(), text.end());
        data.resize((data.size() + 3) & ~size_t(3));
        return true;
    }
    return false;
}
} // namespace MM3D::ClassicSoaring
