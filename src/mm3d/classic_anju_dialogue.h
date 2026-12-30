// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <array>
#include "mm3d/classic_anju_kafei.h"
#include "mm3d/classic_fan_dialogue.h"

namespace MM3D::ClassicAnjuKafei {
// Both fully booked replies have four pages. The highlighted Goron hint is
// on page two for Yes (page three in Italian), and page three for No.
// Keep the original page breaks, voice and continuation in the selected language.
inline void RemoveGoronHint(Bytes& data, U32 row, U32 language) {
    const U32 offset = Read(data, row + 12), size = Read(data, row + 16);
    const auto end = data.begin() + offset + size;
    constexpr std::uint8_t page[]{0x7f, 0, 2, 0, 0x7f, 0, 0x3a, 0, 11, 0};
    constexpr std::uint8_t highlight[]{0x3a, 0, 1, 0};
    // Leave translations with different pagination or emphasis untouched.
    std::array<Bytes::iterator, 4> pages{data.begin() + offset};
    const auto find_break = [&](auto start) {
        return std::search(start, end, std::begin(page), std::end(page));
    };
    for (unsigned i = 1; i < pages.size(); ++i) {
        const auto split = find_break(pages[i - 1]);
        if (split == end || (split - pages[i - 1]) % 2)
            return;
        pages[i] = split + sizeof(page);
    }
    const unsigned hint = Read(data, row, 2) == 0x28a3 && language != 256 ? 1 : 2;
    const auto first = pages[hint], next = pages[hint + 1];
    if (find_break(pages.back()) != end ||
        std::search(first, next, std::begin(highlight), std::end(highlight)) == next)
        return;
    std::move(next, end, first);
    ResourceBytes::Put(data, row + 16, size - static_cast<U32>(next - first));
}

// These two Notebook entries and the Bomber rumor only exist in MM3D.
// Preserve the name, check-in time, highlighting and message commands.
inline void NeutralGuest(Bytes& data, U32 row, U32 language) {
    using namespace std::string_view_literals;
    std::string_view from = "Goron", to;
    switch (Region::TextLanguage(language)) {
    case 2: to = "guest"; break;
    case 4: to = "hôte"; break;
    case 8: from = "goron"; to = "chico"; break;
    case 32: from = "Gorone"; to = "Gast"; break;
    case 256: to = "tizio"; break;
    case 1:
        // UTF-16LE ゴロン, including the ruby annotation on 族 where present.
        from = "\xb4\x30\xed\x30\xf3\x30\x7f\x00\x3b\x00\x5e\x30"
               "\x4f\x30\x00\x00\xcf\x65\x7f\x00\x3c\x00"sv;
        if (Read(data, row, 2) == 0x51b3) from = from.substr(0, 6);
        to = "\x4a\x30\xa2\x5b\xd8\x69"sv; // お客様
        break;
    default: return;
    }
    const U32 offset = Read(data, row + 12), size = Read(data, row + 16);
    const std::string_view line(reinterpret_cast<const char*>(data.data() + offset), size);
    const auto pos = line.find(from);
    if (pos == line.npos || to.size() > from.size() || (from.size() - to.size()) % 2)
        return;
    auto first = data.begin() + offset + pos;
    std::copy(to.begin(), to.end(), first);
    if (to.size() < from.size()) {
        std::move(first + from.size(), data.begin() + offset + size, first + to.size());
        ResourceBytes::Put(data, row + 16, size - (from.size() - to.size()));
    }
}

inline bool PrepareDialogue(Bytes& data, U32 language, bool imported,
                            FanText::Language fan = FanText::Off) {
    using namespace ClassicBombers;
    if (data.size() < Header || Read(data, 0) != 0x47534d47 || Read(data, 12) != language)
        return false;
    const auto count = Read(data, 8);
    if (!count || count > 20000 || Header + count * Stride > data.size())
        return false;

    // Preserve the speaker cue, name substitution and native continue commands.
    // Unrecognized translations use just the guest name.
    const bool japanese = language == 1;
    const auto question = [&]() -> std::string_view {
        if (fan)
            return ClassicFan::Text(0x28a9, fan);
        if (imported)
            return "{name}...?";
        switch (Region::TextLanguage(language)) {
        case 2: return "You do have a reservation?\nThat's good...";
        case 4: return "Une réservation au nom\nde {name}, c'est bien ça ?";
        case 8: return "¿Una reserva a nombre\nde {name}?";
        case 32: return "Eine Reservierung auf\nden Namen {name}?";
        case 256: return "Una prenotazione a nome\ndi {name}?";
        default: return "{name}様ですね？";
        }
    }();
    const auto greeting = Dialogue::Encode({0x28a9, question}, japanese);
    const bool full = fan || (!imported && Region::TextLanguage(language) == 2);
    const auto confirm = Dialogue::Encode(
        {0x28aa, fan ? ClassicFan::Text(0x28aa, fan) : "Mr. {name}, is it?\nOne moment, please."});
    auto arrival = Dialogue::Encode(
        {0x28ab, fan ? ClassicFan::Text(0x28ab, fan) : "Mr. {name}, I have you down\nfor an afternoon arrival.\f"});
    // Keep the page break but reuse the existing room/key page and its continuation.
    constexpr auto continue_size = 10u; // 0x2b, argument and terminator
    if (arrival.size() < continue_size) return false;
    arrival.resize(arrival.size() - continue_size);
    U32 greeting_row = 0, confirm_row = 0, room_row = 0, room_skip = 0;
    std::array<U32, 3> hints{};
    U32 replies[2]{};
    for (U32 row = Header; row < Header + count * Stride; row += Stride) {
        const auto id = Read(data, row, 2);
        const bool booked = id == 0x28a3 || id == 0x28a4;
        const bool hint = (!imported || fan) && (id == 0x50dd || id == 0x51b3 || id == 0x5209);
        if (!booked && !hint && id != 0x28a9 && id != 0x28ab && !(full && id == 0x28aa))
            continue;
        const auto offset = Read(data, row + 12), size = Read(data, row + 16);
        if (offset < Header + count * Stride || offset > data.size() || size > data.size() - offset ||
            size < 24 || size > 2048 || size % 2)
            return false;
        if (hint) {
            hints[id == 0x50dd ? 0 : id == 0x51b3 ? 1 : 2] = row;
            continue;
        }
        const auto first = data.cbegin() + offset;
        const auto length = ResourceBytes::MessageSize(data, offset, size);
        if (length < 10)
            return false;
        const auto end = first + length;
        // Some translated archives add two bytes of padding after the terminator.
        constexpr std::uint8_t tail[]{0x2b, 0, 1, 0, 0x7f, 0, 0, 0};
        const bool continues = std::search(end - 10, end, std::begin(tail), std::end(tail)) != end;
        if (booked) {
            if (continues)
                replies[id - 0x28a3] = row;
            continue;
        }
        if (!continues)
            return false;
        if (id == 0x28a9) {
            if (greeting_row || Read(data, offset) != 0x0032007f ||
                Read(data, offset + 4) != 0x0100091d || greeting.empty() || greeting.size() + 8 > size)
                return false;
            greeting_row = row;
        } else if (id == 0x28aa) {
            if (confirm_row || confirm.size() > size) return false;
            confirm_row = row;
        } else {
            // Keep the localized room and key page after the "Mr. Goron" page.
            constexpr std::uint8_t page[]{0x31, 0, 0, 0, 0x7f, 0, 2, 0, 0x7f, 0, 0x3a, 0, 11, 0};
            const auto split = std::search(first, end, std::begin(page), std::end(page));
            if (room_row || (split - first) % 2 || end - split < 24)
                return false;
            room_row = row;
            room_skip = static_cast<U32>(split - first) + sizeof(page);
        }
    }
    if (!greeting_row || !room_row || (full && (!confirm_row || arrival.size() >= room_skip)))
        return false;
    const auto intro = Read(data, greeting_row + 12), room = Read(data, room_row + 12);
    const auto size = Read(data, room_row + 16);
    if (intro < room + size && room < intro + Read(data, greeting_row + 16))
        return false;
    for (const auto row : hints) {
        if (!row)
            continue;
        if (!fan) {
            NeutralGuest(data, row, language);
            continue;
        }
        const auto id = Read(data, row, 2);
        const auto text = id == 0x5209 ? Dialogue::Encode({id, ClassicFan::Text(id, fan), true})
                                       : ClassicFan::Note(id, fan);
        if (text.empty() || text.size() > Read(data, row + 16))
            return false;
        std::copy(text.begin(), text.end(), data.begin() + Read(data, row + 12));
        Put(data, row + 16, text.size());
    }
    for (const auto row : replies)
        if (row)
            RemoveGoronHint(data, row, language);
    std::copy(greeting.begin(), greeting.end(), data.begin() + intro + 8);
    Put(data, greeting_row + 16, 8 + greeting.size());
    if (full) {
        std::copy(confirm.begin(), confirm.end(), data.begin() + Read(data, confirm_row + 12));
        Put(data, confirm_row + 16, confirm.size());
        std::copy(arrival.begin(), arrival.end(), data.begin() + room);
    }
    const U32 prefix = full ? static_cast<U32>(arrival.size()) : 0;
    std::move(data.begin() + room + room_skip, data.begin() + room + size, data.begin() + room + prefix);
    Put(data, room_row + 16, size - room_skip + prefix);
    return true;
}
} // namespace MM3D::ClassicAnjuKafei
