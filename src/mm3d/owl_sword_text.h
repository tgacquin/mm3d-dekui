// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <string>
#include <string_view>
#include "mm3d/owl_sword.h"

namespace MM3D::OwlSword {
inline constexpr U32 WaterfallId = 0xbfc;

// The inscription (0xc00) already exists in the active language. Only the
// waterfall owl's first page describes activating statues by talking to them.
// Edit recognized wording in place, preserving page breaks, color and timing.
inline bool WaterfallText(std::string& text, bool strike) {
    using namespace std::literals;
    const auto edit = [&](std::string_view normal, std::string_view hit) {
        if (hit.size() > normal.size())
            return false;
        std::string padded(hit);
        padded.resize(normal.size(), ' ');
        if (text.starts_with(strike ? normal : std::string_view(padded))) {
            text.replace(0, normal.size(), strike ? std::string_view(padded) : normal);
            return true;
        }
        return text.starts_with(strike ? std::string_view(padded) : normal);
    };
    // Japanese uses UTF-16LE with inline readings. Keep the ruby markers.
    const auto jp = [](std::u16string_view line) {
        return std::string_view(reinterpret_cast<const char*>(line.data()), line.size() * 2);
    };
    constexpr auto french = "Si les \x7f:\0\1\0ailes \x7f\0:\0\v\0d'une statue de pierre"
                            "\x7f\0\1\0\x7f\0:\0\1\0s'ouvrent \x7f\0:\0\v\0"sv;
    if (text.starts_with(french)) {
        constexpr auto original = "à ton passage..."sv, edited = "sous tes coups..."sv;
        static_assert(original.size() == edited.size());
        const auto suffix = std::string_view(text).substr(french.size());
        if (!suffix.starts_with(original) && !suffix.starts_with(edited))
            return false;
        text.replace(french.size(), original.size(), strike ? edited : original);
        return true;
    }
    return edit("If you have spoken forth to any", "If you have ever struck any one") ||
           edit("Si has hablado con alguna de esas", "Si has golpeado ya alguna de esas") ||
           edit("Sprichst du mit diesen Steinstatuen,", "Schlägst du gegen die Steinstatuen,") ||
           edit("Se hai parlato con una di quelle", "Se hai mai colpito una di quelle") ||
           edit(jp(u"お\x7f;まえ\0前\x7f<が　その\x7f;せきぞう\0石像\x7f<に\x7f;かた\0語\x7f<りかけ"sv),
                jp(u"お\x7f;まえ\0前\x7f<が　その\x7f;せきぞう\0石像\x7f<を\x7f;けん\0剣\x7f<でうち"sv)) ||
           // Imported packs. Polish already refers to leaving a mark.
           edit("Se você já falou com alguma ", "Se você já golpeou alguma ") ||
           edit("Если ты поговоришь с любой\x7f\0\1\0моей каменной статуей, и она"sv,
                "Если ты ударишь по любой\x7f\0\1\0моей каменной статуе, и она"sv) ||
           edit("ﻦﻣ ﻱﺃ ﻰﻟﺇ ﺖﺛﺪﺤﺗ ﻥﺇ", "ﻦﻣ ﺎﻳﺃ ﺖﺑﺮﺿ ﻥﺇ");
}
} // namespace MM3D::OwlSword
