// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <array>
#include "mm3d/classic_anju_kafei.h"
#include "mm3d/classic_bomber_dialogue.h"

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

inline bool PrepareDialogue(Bytes& data, U32 language, bool imported) {
    using namespace ClassicBombers;
    if (data.size() < Header || Read(data, 0) != 0x47534d47 || Read(data, 12) != language)
        return false;
    const auto count = Read(data, 8);
    if (!count || count > 20000 || Header + count * Stride > data.size())
        return false;

    // Preserve the speaker cue, name substitution and native continue commands.
    // Fan translations use just the guest's name, without inserting English.
    const bool japanese = language == 1;
    const auto question = imported ? "{name}...?" : [&] {
        switch (Region::TextLanguage(language)) {
        case 2: return "A reservation for {name},\nis that right?";
        case 4: return "Une réservation au nom\nde {name}, c'est bien ça ?";
        case 8: return "¿Una reserva a nombre\nde {name}?";
        case 32: return "Eine Reservierung auf\nden Namen {name}?";
        case 256: return "Una prenotazione a nome\ndi {name}?";
        default: return "{name}様ですね？";
        }
    }();
    const auto greeting = Dialogue::Encode({0x28a9, question}, japanese);
    U32 greeting_row = 0, room_row = 0, room_skip = 0;
    U32 replies[2]{};
    for (U32 row = Header; row < Header + count * Stride; row += Stride) {
        const auto id = Read(data, row, 2);
        const bool booked = id == 0x28a3 || id == 0x28a4;
        if (!booked && id != 0x28a9 && id != 0x28ab)
            continue;
        const auto offset = Read(data, row + 12), size = Read(data, row + 16);
        if (offset < Header + count * Stride || offset > data.size() || size > data.size() - offset ||
            size < 24 || size > 2048 || size % 2)
            return false;
        const auto first = data.cbegin() + offset;
        const auto end = first + size;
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
        } else {
            // Drop only the first page addressing "Mr. Goron". The second page
            // already gives the room and key in the selected translation.
            constexpr std::uint8_t page[]{0x31, 0, 0, 0, 0x7f, 0, 2, 0, 0x7f, 0, 0x3a, 0, 11, 0};
            const auto split = std::search(first, end, std::begin(page), std::end(page));
            if (room_row || (split - first) % 2 || end - split < 24)
                return false;
            room_row = row;
            room_skip = static_cast<U32>(split - first) + sizeof(page);
        }
    }
    if (!greeting_row || !room_row)
        return false;
    const auto intro = Read(data, greeting_row + 12), room = Read(data, room_row + 12);
    const auto size = Read(data, room_row + 16);
    if (intro < room + size && room < intro + Read(data, greeting_row + 16))
        return false;
    for (const auto row : replies)
        if (row)
            RemoveGoronHint(data, row, language);
    std::copy(greeting.begin(), greeting.end(), data.begin() + intro + 8);
    Put(data, greeting_row + 16, 8 + greeting.size());
    std::copy(data.begin() + room + room_skip, data.begin() + room + size, data.begin() + room);
    Put(data, room_row + 16, size - room_skip);
    return true;
}
} // namespace MM3D::ClassicAnjuKafei
