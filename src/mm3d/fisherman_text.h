// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <string_view>
#include "mm3d/classic_fairy_text.h"

namespace MM3D::FishermanText {

using Archive = ClassicFairies::Text;
using U32 = std::uint32_t;
constexpr U32 Rules = 0x109a, Note = 0x51a5;

// Japanese GMSG uses full-width UTF-16LE digits. Only the low byte changes.
inline size_t ScoreDigit(std::string_view text, bool japanese, bool hard) {
    const auto pos = text.find(japanese ? (hard ? "\x12\xff\x10\xff" : "\x12\xff\x12\xff")
                                        : (hard ? "20" : "22"));
    if (pos == text.npos || (japanese && pos % 2))
        return text.npos;
    return pos + (japanese ? 2 : 1);
}

inline bool RewriteNote(std::string& text, bool japanese, bool hard) {
    using namespace std::string_view_literals;
    const auto digit = ScoreDigit(text, japanese, hard);
    if (digit == text.npos)
        return false;
    if (japanese) {
        // ２分 (ふん) → １分 (ぷん). Keep the ruby controls and base text.
        constexpr auto two = "\x12\xff\x7f\0;\0\x75\x30\x93\x30\0\0\x06\x52"sv;
        constexpr auto one = "\x11\xff\x7f\0;\0\x77\x30\x93\x30\0\0\x06\x52"sv;
        const auto at = text.find(hard ? two : one);
        if (at == text.npos || at % 2)
            return false;
        text[digit] = hard ? '\x12' : '\x10';
        text.replace(at, two.size(), hard ? one : two);
        return true;
    }

    struct Time { std::string_view normal, shorter; };
    constexpr Time times[]{
        {"two minutes", "one minute"}, {"deux minutes", "une minute"},
        {"dos minutos", "un minuto"}, {"2 minuti", "1 minuto"},
        {"2 Minuten", "1 Minute"}, {"dois minutos", "um minuto"},
        {"punktów w ciągu dwóch minut", "punkty w ciągu minuty"},
        {"очков за две минуты", "очка за минуту"},
        {"ﻦﻴﺘﻘﻴﻗﺩ", "ﺔﻘﻴﻗﺩ"}, // Arabic in visual order
        {"2分钟", "1分钟"}, {"两分钟", "一分钟"},
    };
    for (auto [from, to] : times) {
        if (!hard)
            std::swap(from, to);
        const auto at = text.find(from);
        if (at == text.npos)
            continue;
        // Keep the original line breaks, control alignment and row capacity.
        auto source = text;
        source[digit] = hard ? '2' : '0';
        auto head = source.substr(0, at);
        head += to;
        auto result = ClassicFairies::Join(std::move(head), source, at + from.size());
        if (result.empty() || (result.size() > text.size() &&
            result.find_last_not_of('\0') >= text.size() - 2))
            return false;
        result.resize(text.size(), '\0');
        text = std::move(result);
        return true;
    }
    return false;
}

template <class Memory>
void Message(Memory& memory, U32 owner, U32 id, bool hard) {
    if ((id != Rules && id != Note) || !ClassicFairies::Pointer(owner, 20))
        return;
    const U32 base = memory.Read(owner + 4).value_or(0), size = memory.Read(owner + 12).value_or(0);
    if (size < 16 || !ClassicFairies::Pointer(base, size) || memory.Read(owner + 8) != base + 16 ||
        memory.Read(owner + 16) != 20 || memory.Read(base) != 0x47534d47 || memory.Read(base + 4) != 1)
        return;
    const auto count = memory.Read(base + 8).value_or(0);
    if (!count || count > 20000 || 16 + 20 * count > size)
        return;
    auto row = Archive::ReadRow(memory, base, size, count, id, id == Rules);
    if (!row)
        return;
    const bool japanese = memory.Read(base + 12) == 1;
    if (id == Rules) {
        // The score is first. Require a separate 20/40/60 fee after it so
        // we can never mistake the entry fee for the points on repeat visits.
        const std::string_view text = row->bytes;
        const auto digit = ScoreDigit(text, japanese, hard);
        if (digit == text.npos)
            return;
        const auto rest = text.substr(digit + 1);
        if (japanese ? (rest.find("\x12\xff\x10\xff") == text.npos &&
                        rest.find("\x14\xff\x10\xff") == text.npos &&
                        rest.find("\x16\xff\x10\xff") == text.npos)
                     : (rest.find("20") == text.npos && rest.find("40") == text.npos &&
                        rest.find("60") == text.npos))
            return;
        const U32 at = base + row->offset + U32(digit);
        const auto word = memory.Read(at & ~3u);
        if (word)
            memory.Write(at & ~3u, *word ^ (2u << (8 * (at % 4))));
        return;
    }
    Archive staged;
    staged.self = owner;
    staged.base = base;
    if (RewriteNote(row->bytes, japanese, hard) &&
        Archive::StageRows(memory, base, {*row}, staged.edits))
        staged.Select(memory, true);
}

} // namespace MM3D::FishermanText
