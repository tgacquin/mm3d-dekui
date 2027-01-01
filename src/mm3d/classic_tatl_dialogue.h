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

// Directions and observations that share a message with an original clue.
// For 0x215 only the final pages are replaced. Only English adds the weight
// hint to 0x23c in the regional archives.
inline std::string_view ShortHint(U32 id, U32 language) {
    switch (id) {
    case 0x215:
        switch (Region::TextLanguage(language)) {
        case 2: return "The Great Fairy lives in the\nshrine by the [North Gate]!";
        case 4: return "Va au sanctuaire près de la\n[porte nord] ! Tu y trouveras\nla grande fée !";
        case 8: return "¡La Gran Hada está en el\nsantuario que hay junto\na la [puerta norte]!";
        case 32: return "Die Große Fee wohnt im\nSchrein beim [Nordtor]!";
        case 256: return "Troverai la fata radiosa\nnel santuario vicino alla\n[porta settentrionale]!";
        case 1: return "町の[北門]の近くにある　ほこらに\n大妖精さまが　いるわよ！";
        default: return {};
        }
    case 0x21d:
        switch (Region::TextLanguage(language)) {
        case 2: return "Hey, aren't you going to the\nGreat Fairy's shrine by the\n[North Gate]?";
        case 4: return "Hé ! Tu ne vas pas au\nsanctuaire de la grande fée\nprès de la [porte nord] ?";
        case 8: return "¿No vas al santuario de la\nGran Hada, junto a la\n[puerta norte]?";
        case 32: return "Willst du nicht zum Schrein\nder Großen Fee beim [Nordtor]?";
        case 256: return "Ehi, non vai al santuario\ndella fata radiosa vicino alla\n[porta settentrionale]?";
        case 1: return "ねえ　[北門]の近くにある\n大妖精さまのほこらに\n行かないの？";
        default: return {};
        }
    case 0x21f:
        switch (Region::TextLanguage(language)) {
        case 2: return "What are you doing? Take this\nfairy to the shrine by the\n[North Gate]!";
        case 4: return "Qu'est-ce que tu fais ?\nRamène la fée au sanctuaire\nprès de la [porte nord] !";
        case 8: return "¿Qué haces? ¡Lleva al hada\nal santuario que hay junto\na la [puerta norte]!";
        case 32: return "Was machst du denn? Bring die\nFee zum Schrein beim [Nordtor]!";
        case 256: return "Che fai? Porta la fata al\nsantuario vicino alla\n[porta settentrionale]!";
        case 1: return "何してるの？　早く　妖精を\n[北門]の近くのほこらに\n連れてって！";
        default: return {};
        }
    case 0x224:
        switch (Region::TextLanguage(language)) {
        case 2: return "The Clock Tower door opens\njust once a year, at [midnight]\non the eve of the carnival.";
        case 4: return "La porte de la tour ne s'ouvre\nqu'une fois par an, à [minuit],\nla veille du carnaval.";
        case 8: return "La puerta de la torre del reloj\nsolo se abre una vez al año,\na [medianoche] en la víspera\ndel carnaval.";
        case 32: return "Die Tür zum Uhrturm geht\nnur einmal im Jahr auf, um\n[Mitternacht] vor dem Karneval.";
        case 256: return "La porta della torre si apre\nsolo una volta all'anno,\na [mezzanotte] della vigilia\ndel carnevale.";
        case 1: return "時計塔の扉は　年に一度だけ、\nカーニバルの前夜の[１２時]よ。";
        default: return {};
        }
    case 0x230:
        switch (Region::TextLanguage(language)) {
        case 2: return "Next stop, the [mountains]!\nWe've got to do something\nabout that Skull Kid!";
        case 4: return "En route pour la [montagne] !\nIl faut arrêter Skull Kid !";
        case 8: return "¡Ahora a las [montañas]!\n¡Hay que parar a Skull Kid!";
        case 32: return "Weiter geht's in die [Berge]!\nWir müssen Horror Kid\naufhalten!";
        case 256: return "Ora andiamo sulle [montagne]!\nDobbiamo fermare Skull Kid!";
        case 1: return "次は　[山]に行くわよ！\n早く　スタルキッドのヤツを\nなんとかしなくっちゃ！";
        default: return {};
        }
    case 0x23c:
        return Region::TextLanguage(language) == 2 ? "Are these all piled on top\nof one another?" : "";
    case 0x244:
        switch (Region::TextLanguage(language)) {
        case 2: return "You're a Deku, remember?\nWhy don't you try using\nthat [Deku Flower]?";
        case 4: return "Tu es un Mojo, non ?\nEt si tu utilisais cette\n[fleur mojo] ?";
        case 8: return "Eres un deku, ¿recuerdas?\n¿Y si usas esa [flor deku]?";
        case 32: return "Du bist doch ein Deku!\nWarum benutzt du nicht\ndiese [Deku-Blume]?";
        case 256: return "Sei un cespuglio Deku, no?\nPerché non provi a usare\nquel [fiore Deku]?";
        case 1: return "今は　デクナッツなんだから\n[デク花]を使ってみたら？";
        default: return {};
        }
    default: return {};
    }
}

// Return offsets just after aligned page commands. The escape byte can
// start on either parity, including the second Italian Giants page.
inline std::vector<U32> PageEnds(const Bytes& data, U32 offset, U32 length) {
    std::vector<U32> pages;
    for (U32 at = 2; at + 2 <= length; at += 2) {
        if (ResourceBytes::Read(data, offset + at, 2) == 2 &&
            (data[offset + at - 1] == 0x7f ||
             ResourceBytes::Read(data, offset + at - 2, 2) == 0x7f))
            pages.push_back(at + 2);
    }
    return pages;
}

inline Bytes RestoreHint(const Bytes& data, U32 offset, U32 length, U32 id, U32 language,
                         FanText::Language fan) {
    using namespace ClassicBombers;
    const auto first = data.begin() + offset, last = first + length;
    if (id == 0x201 || id == 0x23d) {
        const auto pages = PageEnds(data, offset, length);
        if (pages.size() != 2)
            return {};
        if (id == 0x23d) {
            // Drop only the song reminder between the two original pages.
            Bytes text(first, first + pages[0]);
            text.insert(text.end(), first + pages[1], last);
            return text;
        }
        // End the second Deku Flower page after the descent instruction.
        const auto end = pages[1] - 4;
        if (end < 6 || Read(data, offset + end - 4) != 0x10031)
            return {};
        Bytes text(first, first + end);
        if (language == 32) {
            // In German the descent instruction shares the camera page.
            // Keep the original A glyph, emphasis and ending after "Drücke ".
            constexpr std::uint8_t land[]{0x7f, 0, 0x25, 0, 1, 0};
            const auto page = first + pages[1];
            const auto landing = std::search(page, last, std::begin(land), std::end(land));
            if (landing == last || landing - page < 6 || Read(data, offset + pages[1]) != 0x3a007f)
                return {};
            text.insert(text.end(), first + end, page + 6);
            constexpr std::string_view press = "Drücke ";
            text.insert(text.end(), press.begin(), press.end());
            text.insert(text.end(), landing, last);
        } else {
            Put(text, end - 2, 0, 2); // Final 0x31 page
            text.insert(text.end(), {0x7f, 0, 0x3a, 0, 11, 0, 0x7f, 0, 0, 0});
        }
        return text;
    }

    const auto hint = fan ? ClassicFan::Text(id, fan) : ShortHint(id, language);
    if (hint.empty())
        return {};
    auto text = Dialogue::Encode({id, hint, true}, language == 1, Dialogue::Style::Tatl);
    if (text.size() < 16)
        return {};
    if (id == 0x215) {
        // Preserve the whole introduction up to the three added pages.
        const auto pages = PageEnds(data, offset, length);
        const size_t expected = language == 1 ? 9 : language == 32 ? 7 : 8;
        if (pages.size() != expected)
            return {};
        text.insert(text.begin(), first, first + pages[pages.size() - 3]);
    } else if (id == 0x21d || id == 0x21f || id == 0x244) {
        // Repeatable clues use the game's continuation command.
        Put(text, text.size() - 8, 0x1002b);
    }
    return text;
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

    // Other retail languages already use the original stack observation.
    const bool trim_stack = fan || Region::TextLanguage(language) == 2;
    unsigned changed = 0;
    for (U32 row = Header; row < Header + count * Stride; row += Stride) {
        const U32 id = Read(data, row, 2);
        if (id != 0x201 && id != 0x215 && id != 0x21d && id != 0x21f && id != 0x224 &&
            id != 0x230 && !(trim_stack && id == 0x23c) && id != 0x23d && id != 0x244 &&
            id != 0x251 && id != 0x253 && id != 0x25e)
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
        if (id < 0x251) {
            text = RestoreHint(data, offset, length, id, language, fan);
        } else if (id == 0x25e) {
            constexpr std::uint8_t page[]{0x7f, 0, 2, 0};
            auto split = std::search(first, last, std::begin(page), std::end(page));
            const auto hint = fan ? ClassicFan::Text(id, fan) : HorseHint(language);
            if (split == last || hint.empty())
                return false;
            text.assign(first, split + 4);
            auto tail = Dialogue::Encode({id, hint, true}, language == 1, Dialogue::Style::Tatl);
            text.insert(text.end(), tail.begin(), tail.end());
        } else if (fan || (id == 0x253 && language == 32)) {
            const auto hint = fan ? ClassicFan::Text(id, fan)
                                  : "Warum hat dieser Teil\nder Säule eine andere Farbe?";
            text = Dialogue::Encode({id, hint, true}, false, Dialogue::Style::Tatl);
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
        if (text.empty() || text.size() >= size)
            return false;
        std::copy(text.begin(), text.end(), first);
        std::fill(first + text.size(), last, 0);
        Put(data, row + 16, text.size());
        ++changed;
    }
    return changed == (trim_stack ? 12 : 11);
}
inline bool PrepareDialogue(Bytes& data, U32 language, bool verified) {
    return PrepareLocalized(data, language, verified, FanText::Off);
}
} // namespace MM3D::ClassicTatl
