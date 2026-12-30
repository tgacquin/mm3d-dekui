// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/classic_fan_dialogue.h"

namespace MM3D::ClassicTatl {
using ResourceBytes::Bytes;
using ResourceBytes::U32;

// Keep the game's localized observations and text styling. The second page
// at the coast still needs the horse hint and Tatl's awkward apology.
inline std::string_view HorseHint(U32 language) {
    switch (Region::TextLanguage(language)) {
    case 2: return "If only you had a [horse]...\n{pause}Oops! Sorry.";
    case 4: return "Si seulement tu avais un\n[cheval]... {pause}Oups ! Désolée...";
    case 8: return "Si tuvieras un [caballo]...\n{pause}¡Uy! Perdona.";
    case 32: return "Wenn du nur ein [Pferd] hättest...\n{pause}Upsi! Tut mir leid.";
    case 256: return "Se solo avessi un [cavallo]...\n{pause}Ops! Scusa...";
    case 1: return "[ウマ]でもあれば…\n{pause}あっ！　ゴメン！";
    default: return {};
    }
}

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
        const U32 id = Read(data, row, 2);
        if (id != 0x251 && id != 0x253 && id != 0x25e)
            continue;
        const auto offset = Read(data, row + 12), size = Read(data, row + 16);
        if (offset < Header + count * Stride || offset > data.size() ||
            size > data.size() - offset || size < 16 || Read(data, offset) != 0x003a007f ||
            Read(data, offset + 4, 2) != 5)
            return false;
        const auto length = ResourceBytes::MessageSize(data, offset, size);
        if (length < 16 || Read(data, offset + length - 4) != 0x7f)
            return false;

        const auto first = data.begin() + offset, last = first + size;
        Bytes text;
        if (id == 0x25e) {
            constexpr std::uint8_t page[]{0x7f, 0, 2, 0};
            auto split = std::search(first, last, std::begin(page), std::end(page));
            const auto hint = fan ? ClassicFan::Text(id, fan) : HorseHint(language);
            if (split == last || hint.empty())
                return false;
            text.assign(first, split + 4);
            auto tail = Dialogue::Encode({id, hint, true}, language == 1, Dialogue::Style::Tatl);
            text.insert(text.end(), tail.begin(), tail.end());
        } else if (fan) {
            text = Dialogue::Encode({id, ClassicFan::Text(id, fan), true}, false, Dialogue::Style::Tatl);
        } else {
            // Keep the wheel observation or the first pillar question.
            // Italian states the color difference before a comma. Japanese
            // ends the wheel observation with an ellipsis and the pillar with 。.
            const bool wheel = id == 0x251;
            if (language == 1) {
                const U32 stop = wheel ? 0x2026 : 0x3002;
                for (U32 at = 6; at + 2 <= size; at += 2) {
                    if (Read(data, offset + at, 2) == stop) {
                        text.assign(first, first + at + 2);
                        break;
                    }
                }
            } else {
                const bool italian = language == 256 && !wheel;
                auto stop = std::find(first, last, wheel ? '!' : italian ? ',' : '?');
                // Some locales open with a separate exclamation.
                if (wheel && stop != last) {
                    const auto next = std::find(stop + 1, last, '!');
                    if (next != last)
                        stop = next;
                }
                if (stop == last)
                    return false;
                text.assign(first, stop + 1);
                if (italian)
                    text.back() = '.';
            }
            if (text.empty())
                return false;
            text.push_back(0x7f);
            if (text.size() % 2)
                text.push_back(0);
            text.insert(text.end(), {0x3a, 0, 11, 0, 0x7f, 0, 0x31, 0, 0, 0, 0x7f, 0, 0, 0});
        }
        if (text.size() >= size)
            return false;
        std::copy(text.begin(), text.end(), first);
        std::fill(first + text.size(), last, 0);
        Put(data, row + 16, text.size());
        ++changed;
    }
    return changed == 3;
}
inline bool PrepareDialogue(Bytes& data, U32 language, bool verified) {
    return PrepareLocalized(data, language, verified, FanText::Off);
}
} // namespace MM3D::ClassicTatl
