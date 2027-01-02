// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/beaver_race.h"
#include "mm3d/classic_bomber_dialogue.h"
#include "mm3d/classic_fairy_text.h"
#include "mm3d/fan_text.h"

namespace MM3D::BeaverRaceText {

using U32 = std::uint32_t;
using Archive = ClassicFairies::Text;
constexpr U32 Rules[]{0x10d1, 0x10d4, 0x10e8, 0x10fa, 0x1101, 0x1107, 0x1108};

constexpr bool IsRule(U32 id) {
    for (auto rule : Rules)
        if (id == rule)
            return true;
    return false;
}

struct Wording {
    std::string_view first, younger, older, timer;
};

constexpr Wording Localize(U32 language, FanText::Language fan) {
    switch (fan) {
    case FanText::Portuguese:
        return {"Passe por todos os aros!", "Comece com meu irmão caçula!", "Agora são 25 aros!",
                "Comece com % segundos."};
    case FanText::Russian:
        return {"Проплыви сквозь все кольца!", "Сначала мой младший брат!", "Теперь 25 колец!",
                "На старте % сек."};
    case FanText::Polish:
        return {"Przepłyń przez każdą obręcz!", "Najpierw mój młodszy brat!", "Teraz jest 25 obręczy!",
                "Na start masz % s."};
    case FanText::Arabic: // Visual order
        return {"!ﺕﺎﻘﻠﺤﻟﺍ ﻞﻛ ﺮﺒﻋﺍ", "!ﺮﻴﻐﺼﻟﺍ ﻲﺧﺄﺑ ﺃﺪﺑﺍ", "!ﺔﻘﻠﺣ 25 ﺓﺮﻤﻟﺍ ﻩﺬﻫ",
                "ﺔﻴﻧﺎﺛ % ﻚﻟ"};
    case FanText::Chinese:
        return {"穿过所有的圆环！", "先和我弟弟比赛！", "这次有25个圆环！",
                "开始时有%秒。"};
    default:
        break;
    }
    switch (language) {
    case 1:
        return {"うきわを　ぜんぶくぐってくれ！", "まずは　おとうとからだ！", "こんどは　うきわが２５こだ！",
                "はじめは　%びょう。"};
    case 2:
    case 16:
        return {"Swim through every ring!", "Race my little brother first!", "This time there are 25 rings!",
                "You start with % seconds."};
    case 4:
    case 64:
        return {"Passe dans tous les anneaux !", "Mon petit frère en premier !", "Cette fois, il y a 25 anneaux !",
                "Tu as % secondes au départ."};
    case 8:
    case 128:
        return {"¡Pasa por todos los aros!", "¡Primero contra mi hermanito!", "¡Esta vez hay 25 aros!",
                "Empiezas con % segundos."};
    case 32:
        return {"Schwimm durch alle Ringe!", "Zuerst mein kleiner Bruder!", "Diesmal sind es 25 Ringe!",
                "Du hast anfangs % Sekunden."};
    case 256:
        return {"Passa in tutti gli anelli!", "Prima sfida il mio fratellino!", "Stavolta ci sono 25 anelli!",
                "Inizi con % secondi."};
    default:
        return {};
    }
}

// Keep the voice cue, the bottle offer on repeat visits and the original
// page-end commands that advance the conversation to the race.
inline bool Rewrite(Archive::Row& row, U32 id, Wording words, bool japanese) {
    using namespace std::string_view_literals;
    const auto& original = row.bytes;
    const bool first = id == 0x10d1 || id == 0x10d4;
    const auto voice = first ? "\x7f\0\x32\0p\x03\0\x01"sv : "\x7f\0\x32\0o\x03\0\x01"sv;
    if (!IsRule(id) || words.timer.empty() || !original.starts_with(voice))
        return false;
    size_t begin = voice.size();
    if (id == 0x10d4) {
        constexpr auto page = "\x7f\0\x02\0"sv;
        const auto at = original.find(page);
        if (at == original.npos)
            return false;
        begin = at + page.size();
    }
    const auto end = original.find("\x31\0"sv, begin);
    if (end == original.npos || end % 2 ||
        (original[end - 1] != '\x7f' && original.substr(end - 2, 2) != "\x7f\0"sv))
        return false;

    const bool younger = first || id == 0x10fa || id == 0x1107;
    const bool rematch = !first && id != 0x10e8;
    const U32 seconds = BeaverRace::StartSeconds(younger ? 20 : 25, rematch);
    const auto intro = first ? words.first : younger ? words.younger : words.older;
    std::string timer(words.timer);
    const auto slot = timer.find('%');
    if (slot == timer.npos)
        return false;
    auto digits = std::to_string(seconds);
    if (japanese) {
        std::u16string fullwidth;
        for (const char digit : digits)
            fullwidth.push_back(u'０' + digit - '0');
        digits = Common::UTF16ToUTF8(fullwidth);
    }
    timer.replace(slot, 1, digits);
    const auto body = std::string(intro) + "\n" + timer;
    auto bytes = ClassicBombers::Dialogue::Encode({id, body}, japanese);
    // Retain the aligned control introducer, replacing the encoder's final
    // 0x2b and terminator with the beaver's own 0x31 and remaining pages.
    if (bytes.size() < 8 || bytes[bytes.size() - 8] != 0x2b)
        return false;
    auto result = original.substr(0, begin);
    result.append(bytes.begin(), bytes.end() - 8);
    result.append(original, end);
    if (result.size() > row.size)
        return false;
    row.bytes = std::move(result);
    return true;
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
        for (U32 id : Rules) {
            auto row = Archive::ReadRow(memory, base, size, count, id);
            if (!row || !Rewrite(*row, id, text, language == 1) ||
                !Archive::StageRows(memory, base, {*row}, staged.edits))
                return;
        }
        staged.self = owner;
        staged.base = base;
        if (staged.Select(memory, true))
            archive = std::move(staged);
    }
};
} // namespace MM3D::BeaverRaceText
