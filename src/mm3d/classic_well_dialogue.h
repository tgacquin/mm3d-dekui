// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <array>
#include "mm3d/classic_fan_dialogue.h"

namespace MM3D::ClassicWell {
using ClassicBombers::Dialogue::Line;
using ResourceBytes::Bytes;
using ResourceBytes::U32;

// US N64 clues for the five changed requests. Keep MM3D's item-selection
// command so the game still handles wrong items and insufficient quantities.
inline constexpr Line Clues[]{
    {0x138c, "Leeeave me something blue that\nbestows health!"},
    {0x138d, "Leeeave me something delicious to\nchomp on. Something that sprouts\n"
             "when it's watered.\nPreferably five of them..."},
    {0x1391, "Leeeaave me something that\nmakes a blinding flash!\nPreferably ten of them."},
    {0x1392, "Leeeaave me ten refreshing\nblasts!"},
    {0x1395, "Leeeaave me something rich in\ncalcium!"},
};

// Preserve the player's translation. Tint the potion hint blue and include
// the quantity in the other clues. Some packs pad each message with zeros.
inline Bytes LocalizedClue(Bytes text, U32 id, U32 language, bool imported) {
    using ResourceBytes::Read;
    while (text.size() >= 12 && Read(text, text.size() - 4) == 0)
        text.resize(text.size() - 2);
    if (text.size() < 12 || Read(text, text.size() - 8) != 0x1002b ||
        Read(text, text.size() - 4) != 0x7f)
        return {};
    text.resize(text.size() - 8);
    if (text.back() == 0)
        text.pop_back();
    if (text.back() != 0x7f)
        return {};
    text.pop_back();
    if (id == 0x138c) {
        text.insert(text.begin(), {0x7f, 0, 0x3a, 0, 3, 0});
        text.push_back(0x7f);
        if (text.size() % 2)
            text.push_back(0);
        text.insert(text.end(), {0x3a, 0, 11, 0});
    } else if (!imported && Region::TextLanguage(language) == 4 && id != 0x138d) {
        // French asks for "une de ces ...". Keep the same wrapping.
        constexpr std::string_view phrase = "une de ces";
        const auto word = std::search(text.begin(), text.end(), phrase.begin(), phrase.end());
        if (word == text.end())
            return {};
        std::copy_n("dix", 3, word);
    } else if (language == 1) {
        text.insert(text.end(), {0x08, 0xff}); // full-width parentheses and digits
        if (id == 0x138d)
            text.insert(text.end(), {0x15, 0xff});
        else
            text.insert(text.end(), {0x11, 0xff, 0x10, 0xff});
        text.insert(text.end(), {0x09, 0xff});
    } else {
        const std::string_view count = id == 0x138d ? " (5)" : " (10)";
        text.insert(text.end(), count.begin(), count.end());
    }
    text.push_back(0x7f);
    if (text.size() % 2)
        text.push_back(0);
    text.insert(text.end(), {0x2b, 0, 1, 0, 0x7f, 0, 0, 0});
    return text;
}

inline bool PrepareClues(Bytes& data, U32 language, bool verified, bool imported,
                         FanText::Language fan = FanText::Off) {
    using namespace ClassicBombers;
    const auto* archive = FindArchive(language);
    if (!archive || data.size() < Header || Read(data, 0) != 0x47534d47 ||
        Read(data, 12) != language || (!verified && Hash(data, 0, data.size()) != archive->hash))
        return false;
    const auto count = Read(data, 8);
    if (!count || count > 20000 || data.size() < Header + count * Stride)
        return false;

    // Insert before the optional PAL1 directory so its existing variant
    // tables and every unrelated GMSG row stay at their original offsets.
    const bool pal = Read(data, data.size() - 4) == 0x314c4150;
    const auto end = pal ? Read(data, data.size() - 16) : data.size();
    if (end < Header + count * Stride || end > data.size() ||
        (pal && end + 16ull * (1ull + Read(data, data.size() - 12)) != data.size()))
        return false;
    const bool english = !imported && Region::TextLanguage(language) == 2;
    Bytes additions;
    std::array<U32, std::size(Clues)> rows{}, offsets{}, sizes{};
    const auto needed = std::size(Clues) - !(english || fan); // localized cow clue already specifies milk
    size_t i = 0;
    for (U32 row = Header; row < Header + count * Stride && i < needed; row += Stride) {
        const auto& clue = Clues[i];
        if (Read(data, row, 2) != clue.id)
            continue;
        const auto offset = Read(data, row + 12), size = Read(data, row + 16);
        if (offset < Header + count * Stride || offset > end || size > end - offset ||
            size < 12 || size > 1024 || size % 2)
            return false;
        const auto first = data.begin() + offset;
        const auto text = fan ? Dialogue::Encode({clue.id, ClassicFan::Text(clue.id, fan)}) :
            english ? Dialogue::Encode(clue) :
            LocalizedClue(Bytes(first, first + size), clue.id, language, imported);
        if (text.empty())
            return false;
        rows[i] = row;
        offsets[i] = end + additions.size();
        sizes[i++] = text.size();
        additions.insert(additions.end(), text.begin(), text.end());
    }
    if (i != needed)
        return false;
    additions.resize((additions.size() + 3) & ~size_t(3));
    data.insert(data.begin() + end, additions.begin(), additions.end());
    if (pal)
        Put(data, data.size() - 16, end + additions.size());
    for (i = 0; i < needed; ++i) {
        Put(data, rows[i] + 12, offsets[i]);
        Put(data, rows[i] + 16, sizes[i]);
    }
    return true;
}
} // namespace MM3D::ClassicWell
