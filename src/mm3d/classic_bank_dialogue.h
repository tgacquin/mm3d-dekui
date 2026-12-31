// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <algorithm>
#include <iterator>
#include <string_view>
#include "mm3d/classic_fan_dialogue.h"

namespace MM3D::ClassicBank {
inline constexpr ResourceBytes::U32 BomberAdvice = 0x0763;

inline std::string_view Directions(unsigned slot, FanText::Language fan) {
    if (fan)
        return ClassicFan::Text(BomberAdvice, fan);
    switch (slot) {
    case 1:
        return "[銀行]は　クロックタウンの西にあるぞ。\n時計塔の裏には　ヘンな\n[フクロウの像]があるんだ。";
    case 2:
    case 16:
        return "You know there's a [bank] over in\nWest Clock Town, right? Oh, and\n"
               "there's this weird [owl statue]\nbehind the Clock Tower, too.";
    case 4:
        return "La [banque] est à Cadranbourg-Ouest.\nEt derrière la tour du cadran,\ny a une drôle de [statue de hibou] !";
    case 8:
    case 128:
        return "El [banco] está al oeste de la\nciudad. Detrás de la torre del\nreloj hay una [estatua de búho]\nmuy rara.";
    case 32:
        return "Die [Bank] ist in West-Unruh-Stadt.\nHinter dem Uhrturm steht eine\nseltsame [Eulenstatue].";
    case 64:
        return "La [banque] est à l'ouest de\nBourg-Clocher. Et derrière la tour\ndu clocher, y a une drôle de\n[statue de hibou] !";
    case 256:
        return "La [banca] è a Cronopoli Ovest.\nDietro la torre dell'orologio\nc'è una strana [statua di gufo]...";
    default:
        return {};
    }
}

// Keep the native greeting, farewell and page transitions. Only the middle
// page gives directions. The owl statue still stands behind the tower.
inline bool PrepareDirections(ResourceBytes::Bytes& data, unsigned slot, FanText::Language fan) {
    using namespace ClassicBombers;
    const auto line = Directions(slot, fan);
    if (line.empty() || data.size() < Header || Read(data, 0) != 0x47534d47 ||
        Read(data, 12) != slot || Read(data, 8) > (data.size() - Header) / Stride)
        return false;
    const auto table_end = Header + Read(data, 8) * Stride;
    for (U32 row = Header; row < table_end; row += Stride) {
        if (Read(data, row, 2) != BomberAdvice)
            continue;
        const auto start = Read(data, row + 12), size = Read(data, row + 16);
        if (start < table_end || start > data.size() || size > data.size() - start)
            return false;
        constexpr std::uint8_t page[]{0x7f, 0, 2, 0, 0x7f, 0, 0x3a, 0, 11, 0};
        const auto end = data.begin() + start + size;
        const auto next = [&](auto pos) { return std::search(pos, end, std::begin(page), std::end(page)); };
        const auto first = next(data.begin() + start);
        if (first == end)
            return false;
        const auto body = first + std::size(page);
        const auto last = next(body);
        if (last == end || last - body < 6 || next(last + std::size(page)) != end ||
            Read(data, last - data.begin() - 4) != 0x10031)
            return false;
        auto encoded = Dialogue::Encode({BomberAdvice, line}, slot == 1);
        if (encoded.size() < 10)
            return false;
        encoded.resize(encoded.size() - 8); // Keep the aligned escape before the advance.
        const size_t capacity = last - body - 4;
        if (encoded.size() > capacity)
            return false;
        std::copy(encoded.begin(), encoded.end(), body);
        if (encoded.size() == capacity)
            return true;
        const auto tail = std::copy(last - 4, end, body + encoded.size());
        std::fill(tail, end, 0);
        Put(data, row + 16, size - capacity + encoded.size());
        return true;
    }
    return false;
}
} // namespace MM3D::ClassicBank
