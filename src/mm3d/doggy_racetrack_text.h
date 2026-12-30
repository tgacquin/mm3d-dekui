// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/classic_bomber_dialogue.h"
#include "mm3d/classic_fairy_text.h"
#include "mm3d/fan_text.h"

namespace MM3D::DoggyRacetrackText {

using U32 = std::uint32_t;
using Archive = ClassicFairies::Text;
constexpr U32 Sign = 0x302, Rules = 0x3527;

struct Wording {
    std::string_view sign, host;
};

constexpr Wording Localize(U32 language, FanText::Language fan) {
    switch (fan) {
    case FanText::Portuguese:
        return {"Escolha um cão e faça sua aposta\n"
                "e ganhe Rúpias se o seu cão\n"
                "ficar entre os três primeiros.\n"
                "Aposta mínima: [10 Rúpias]\f"
                "1º: Triplique a aposta\n"
                "2º: Dobre a aposta\n"
                "3º: Mantenha a aposta\f"
                "Ganhe [150 Rúpias] ou mais em 1º\n"
                "e leve um presente especial!",
                "Em 3º, recebe a aposta de volta.\n"
                "Do 4º em diante, perde tudo.\n"
                "Para ganhar o bônus, fique em\n"
                "[1º] e ganhe [150 Rupees] ou mais!"};
    case FanText::Russian:
        return {"Выберите пса, поставьте на него\n"
                "и выиграйте рупии, если он\n"
                "займёт место с 1 по 3!\n"
                "Минимальная ставка: [10 рупий]\f"
                "1 место: утраивает ставку\n"
                "2 место: удваивает ставку\n"
                "3 место: сохраняет её\f"
                "Займите 1-е место и выиграйте\n"
                "[150 рупий] или больше, чтобы\n"
                "получить специальный приз!",
                "За 3-е место верну ставку.\n"
                "За 4-е и ниже ставка сгорает.\n"
                "Для приза займи [1-е место]\n"
                "и выиграй от [150 рупий]!"};
    case FanText::Polish:
        return {"Wybierz psa, postaw na niego i\n"
                "wygraj parę rupii, jeśli twój pies\n"
                "zajmie 1-3 miejsce.\n"
                "Minimum [10 rupii]\f"
                "1.: Potrójna wygrana\n"
                "2.: Podwójna wygrana\n"
                "3.: Zwrot kasy\f"
                "Zajmij 1. miejsce i wygraj\n"
                "co najmniej [150 rupii], by\n"
                "zdobyć nagrodę!",
                "Za 3. miejsce zwrot stawki.\n"
                "Od 4. miejsca tracisz stawkę.\n"
                "Aby zdobyć bonus, zajmij [1.]\n"
                "miejsce i wygraj min. [150 rupii]!"};
    case FanText::Arabic: // Visual order used by the Arabic pack.
        return {"ﻚﻧﺎﻫﺭ ﻊﺿﻭ ﺎﺒﻠﻛ ﺮﺘﺧﺍ\n"
                "ﻚﺒﻠﻛ ﻞﺘﺣﺍ ﺍﺫﺇ ﺕﺎﻴﺑﻭﺭ ﺢﺑﺮﺗ\n"
                "ﻰﻟﻭﻷﺍ ﺔﺛﻼﺜﻟﺍ ﺰﻛﺍﺮﻤﻟﺍ ﺪﺣﺃ\n"
                "[ﺕﺎﻴﺑﻭﺭ 10 ﻥﺎﻫﺮﻠﻟ ﻰﻧﺩﻷﺍ ﺪﺤﻟﺍ]\f"
                "ﻥﺎﻫﺮﻟﺍ ﻝﺎﺜﻣﺃ ﺔﺛﻼﺛ ﻝﻭﻷﺍ\n"
                "ﻥﺎﻫﺮﻟﺍ ﻼﺜﻣ ﻲﻧﺎﺜﻟﺍ\n"
                "ﻥﺎﻫﺮﻟﺍ ﺩﺮﺘﺴﻳ ﺚﻟﺎﺜﻟﺍ\f"
                "ﺮﺜﻛﺃ ﻭﺃ [ﺔﻴﺑﻭﺭ 150] ﺢﺑﺭﺍ\n"
                "ﻝﻭﻷﺍ ﺰﻛﺮﻤﻟﺍ ﻲﻓ\n"
                "ﺔﺻﺎﺧ ﺔﻳﺪﻫ ﻞﻨﺘﻟ",
                ".ﻚﻧﺎﻫﺭ ﺩﺮﺘﺴﺗ ﺚﻟﺎﺜﻟﺍ ﻲﻓ\n"
                ".ﻚﻧﺎﻫﺭ ﺮﺴﺨﺗ ﻩﺪﻌﺑ ﺎﻣﻭ ﻊﺑﺍﺮﻟﺍ ﻲﻓ\n"
                "ﻝﻭﻷﺍ ﺰﻛﺮﻤﻟﺎﺑ ﺰﻓ ﺓﺰﺋﺎﺠﻠﻟ\n"
                "!ﻞﻗﻷﺍ ﻰﻠﻋ ﺔﻴﺑﻭﺭ 150 ﺢﺑﺭﺍﻭ"};
    case FanText::Chinese:
        return {"选一只狗下注。\n"
                "如果它跑进前三名，就能获得卢比。\n"
                "最少下注[10卢比]。\f"
                "第一名获得三倍赌注。\n"
                "第二名获得两倍赌注。\n"
                "第三名退还赌注。\f"
                "获得第一名并赢得至少\n"
                "[150卢比]就有额外奖励！",
                "第三名退还赌注。\n"
                "第四名及以后会输掉赌注。\n"
                "获得[第一名]并赢得至少\n"
                "[150卢比]就有额外奖励！"};
    default:
        break;
    }
    switch (language) {
    case 1:
        return {"選んだイヌにルピーをかけ　１～３着\n"
                "になれば　賞金がもらえます\n"
                "（かけ金は　最低[１０ルピー]から）\f"
                "１着・・・かけ金Ｘ３\n"
                "２着・・・かけ金Ｘ２\n"
                "３着・・・かけ金そのまま\f"
                "１着の賞金が\n"
                "[１５０ルピー]以上の時は　もれなく\n"
                "プレゼントをさしあげます",
                "３着は返金、４着以下は負け。\n"
                "１着で１５０ルピー以上なら\n"
                "おまけがあるよ！"};
    case 2:
    case 16:
        return {"Choose a dog, place a bet\n"
                "and win Rupees if your dog\n"
                "places first through third.\n"
                "Minimum bet: [10 Rupees]\f"
                "1st: Triple your bet\n"
                "2nd: Double your bet\n"
                "3rd: Keep your bet\f"
                "Finish 1st and win [150 Rupees]\n"
                "or more for a special bonus gift!",
                "In 3rd, you get your bet back.\n"
                "In 4th or worse, you lose it.\n"
                "Take [1st] and win at least\n"
                "[150 Rupees] for a bonus!"};
    case 4:
    case 64:
        return {"Choisissez un chien, pariez et\n"
                "gagnez des rubis si votre chien\n"
                "finit parmi les trois premiers.\n"
                "Mise minimale : [10 rubis]\f"
                "1re : Triplez votre mise\n"
                "2e : Doublez votre mise\n"
                "3e : Gardez votre mise\f"
                "Un prix spécial pour la 1re place\n"
                "avec [150 rubis] de gains ou plus !",
                "En 3e, tu récupères ta mise.\n"
                "Dès la 4e place, tu la perds.\n"
                "Finis [1er] et gagne au moins\n"
                "[150 rubis] pour un bonus !"};
    case 8:
    case 128:
        return {"Elige un perro y apuesta.\n"
                "Ganarás rupias si tu perro queda\n"
                "entre los tres primeros.\n"
                "Apuesta mínima: [10 rupias].\f"
                "1.º: Triplicas tu apuesta.\n"
                "2.º: Doblas tu apuesta.\n"
                "3.º: Recuperas lo jugado.\f"
                "Queda 1.º y gana [150 rupias]\n"
                "o más para recibir un regalo.",
                "En tercer lugar recuperas\n"
                "la apuesta. Del cuarto en\n"
                "adelante, la pierdes.\f"
                "¡Queda [primero] y gana al menos\n"
                "[150 rupias] para recibir un premio!"};
    case 32:
        return {"Wähle einen Hund aus, lege deinen\n"
                "Einsatz fest und gewinne ein\n"
                "Vermögen! (Sofern dein Hund\n"
                "unter den besten drei ist.)\f"
                "Mindesteinsatz: [10 Rubine]\n"
                "1.: Dreifacher Einsatz\n"
                "2.: Doppelter Einsatz\n"
                "3.: Einsatz wird rückerstattet\f"
                "Auf Platz 1 gibt es ab [150 Rubinen]\n"
                "Gewinn einen Sonderpreis.",
                "Platz 3 bringt den Einsatz zurück.\n"
                "Ab Platz 4 verlierst du ihn.\n"
                "Hol dir den Bonus mit [Platz 1]\n"
                "und mindestens [150 Rubinen]!"};
    case 256:
        return {"Scegli un cane, fai una puntata e\n"
                "vinci un premio se il tuo cane\n"
                "si piazza tra i primi tre.\n"
                "Puntata minima: [10 rupie]\f"
                "Primo: triplo della puntata\n"
                "Secondo: doppio della puntata\n"
                "Terzo: riprendi la puntata\f"
                "Se arrivi primo e vinci [150 rupie]\n"
                "o più, riceverai un regalo.",
                "Terzo? Riavrai la puntata.\n"
                "Dal quarto in poi la perdi.\n"
                "Per il premio arriva primo\n"
                "e vinci almeno [150 rupie]!"};
    default:
        return {};
    }
}

// Retain the original Japanese furigana, including the reading of 着 from
// the payout table. Only use these UTF-16LE offsets for the known sign.
inline bool UpdateJapaneseSign(std::string& bytes) {
    constexpr std::uint64_t originalSign = 0x2ec9e756022f7ce5ULL;
    const ResourceBytes::Bytes data(bytes.begin(), bytes.end());
    if (data.size() != 722 || ResourceBytes::Hash(data, 0, data.size()) != originalSign)
        return false;
    constexpr size_t entryRange = 198, refundRange = 476, firstPlace = 368, bonus = 550;
    bytes.replace(bonus, 26, bytes, firstPlace, 20); // １回のレースの → １着の
    bytes.erase(refundRange + 2, 4);                 // ３～５ → ３
    bytes[entryRange + 4] = bytes[refundRange];      // １～５ → １～３
    return true;
}

// Keep the title or voiced opening verbatim. The sign has separate pages
// for entry, payouts and the bonus. The host already explained first and second.
inline bool Rewrite(Archive::Row& row, Wording text, bool japanese, bool sign) {
    constexpr std::string_view page{"\x7f\0\x02\0", 4};
    const auto end = row.bytes.find(page);
    const auto body = sign ? text.sign : text.host;
    if (end == std::string::npos || body.empty())
        return false;
    if (sign && japanese && UpdateJapaneseSign(row.bytes))
        return true;
    namespace Dialogue = ClassicBombers::Dialogue;
    const auto style = sign ? Dialogue::Style::Sign : Dialogue::Style::Standard;
    const auto bytes = Dialogue::Encode({sign ? Sign : Rules, body}, japanese, style);
    if (bytes.empty())
        return false;
    row.bytes.resize(end + page.size());
    row.bytes.append("\x7f\0\x3a\0\x0b\0", 6); // Normal text color
    row.bytes.append(bytes.begin(), bytes.end());
    return row.bytes.size() <= row.size;
}

struct Hook {
    Archive archive;

    template <class Memory>
    void Message(Memory& memory, U32 owner, bool hard, FanText::Language fan) {
        if (!ClassicFairies::Pointer(owner, 20))
            return;
        const U32 base = memory.Read(owner + 4).value_or(0);
        if (archive.self == owner && archive.base == base && !archive.edits.empty()) {
            const auto& first = archive.edits.front();
            if (memory.Read(first.address) == (archive.swapped ? first.swapped : first.original) &&
                archive.Select(memory, hard))
                return;
        }
        archive = {};
        if (!hard)
            return;
        const auto size = memory.Read(owner + 12).value_or(0);
        if (size < 16 || !ClassicFairies::Pointer(base, size) || memory.Read(owner + 8) != base + 16 ||
            memory.Read(owner + 16) != 20 ||
            memory.Read(base) != 0x47534d47 || memory.Read(base + 4) != 1)
            return;
        const auto count = memory.Read(base + 8).value_or(0);
        if (!count || count > 20000 || 16 + 20 * count > size)
            return;
        const auto language = memory.Read(base + 12).value_or(0);
        const auto text = Localize(language, fan);
        Archive staged;
        for (U32 id : {Sign, Rules}) {
            auto row = Archive::ReadRow(memory, base, size, count, id);
            if (!row || !Rewrite(*row, text, language == 1, id == Sign) ||
                !Archive::StageRows(memory, base, {*row}, staged.edits))
                return;
        }
        staged.self = owner;
        staged.base = base;
        if (staged.Select(memory, true))
            archive = std::move(staged);
    }
};
} // namespace MM3D::DoggyRacetrackText
