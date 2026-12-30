// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/classic_fan_dialogue.h"
#include "mm3d/classic_spider_house.h"

namespace MM3D::ClassicSpiderHouse {
// US N64 0x113C/D, 0x1141 and 0x1142. The two final-day versions
// differ only in punctuation. Keep MM3D's 0x1142 for the actual pass.
inline constexpr std::string_view Savings =
    "That's my life savings.\nIf I can buy safety with it,\nthen it's worth it.";
inline constexpr std::string_view LastDay =
    "Well, that's all I have on me...\nI hope it's enough.";
inline constexpr std::string_view LastDayRepeat =
    "Well, that's all I have on me.\nI hope it's enough...";

using ResourceBytes::Bytes;
inline bool PrepareLocalized(Bytes& data, U32 language, bool verified, FanText::Language fan) {
    using namespace ClassicBombers;
    const auto* archive = FindArchive(language);
    if (!archive || data.size() < Header || Read(data, 12) != language ||
        (!verified && Hash(data, 0, data.size()) != archive->hash))
        return false;
    const U32 count = Read(data, 8);
    if ((count != OriginalCount && count != Count) || data.size() < Header + count * Stride)
        return false;

    unsigned changed = 0;
    for (U32 row = Header; row < Header + count * Stride; row += Stride) {
        const auto id = Read(data, row, 2);
        if (id != 0x113c && id != 0x113d && id != 0x1141 && id != RepeatRed)
            continue;
        const auto offset = Read(data, row + 12), size = Read(data, row + 16);
        if (offset < Header + count * Stride || offset > data.size() ||
            size > data.size() - offset || size < 18)
            return false;
        const auto length = ResourceBytes::MessageSize(data, offset, size);
        if (length < 18 || Read(data, offset + length - 8) != 0x2b ||
            Read(data, offset + length - 4) != 0x7f)
            return false;

        const auto first = data.begin() + offset, last = first + size;
        Bytes text;
        if (fan) {
            text = Dialogue::Encode({id, ClassicFan::Text(id == 0x113d ? 0x113c : id, fan), true});
        } else if (Region::TextLanguage(language) == 2) {
            const auto line = id == RepeatRed ? LastDayRepeat : id == 0x1141 ? LastDay : Savings;
            text = Dialogue::Encode({id, line, true});
        } else {
            // The localized apology is on page one. End it with the same
            // actor advance as the original last page, before the fishing tip.
            constexpr std::uint8_t page[]{0x31, 0, 0, 0, 0x7f, 0, 2, 0};
            const auto end = std::search(first, last, std::begin(page), std::end(page));
            if (end == last || end - first < 2)
                return false;
            text.assign(first, end);
            text.insert(text.end(), last - 8, last);
        }
        if (text.empty() || text.size() >= size)
            return false;
        std::copy(text.begin(), text.end(), first);
        std::fill(first + text.size(), last, 0);
        Put(data, row + 16, text.size());
        ++changed;
    }
    return changed == 4;
}
inline bool PrepareDialogue(Bytes& data, U32 language, bool verified) {
    return PrepareLocalized(data, language, verified, FanText::Off);
}
} // namespace MM3D::ClassicSpiderHouse
