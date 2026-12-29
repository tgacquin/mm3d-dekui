// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <string_view>
#include "mm3d/classic_fairy_text.h"

namespace MM3D::DefenseText {

using Archive = ClassicFairies::Text;
using U32 = std::uint32_t;
constexpr U32 Reward = 0xcb, Note = 0x5164;

// Retain the original acquisition cue, first page, fairy name and temple.
// The cut points are byte offsets in a verified pair of localized rows.
struct Recipe {
    std::uint64_t hash;
    unsigned reward, note;
    const char *effect, *summary;
};

constexpr Recipe Recipes[]{
    {0x9de20c9a68dfc59bULL, 64, 97, "You now take [25% less]\ndamage!",
     "\nYou take [25% less damage]!"},
    {0x3b63ebecd4ce6356ULL, 66, 89, "Vous subissez désormais\n[25 % de dégâts en moins]!",
     " Vous subissez\n[25 % de dégâts en moins]!"},
    {0x10fa7ca3c3e8f65dULL, 68, 90, "Vous subissez désormais\n[25 % de dégâts en moins] !",
     " Vous subissez\n[25 % de dégâts en moins] !"},
    {0xd50da28473dcb982ULL, 58, 101, "¡Ahora recibes un [25 % menos]\nde daño!",
     "\n¡Recibes un [25 % menos] de daño!"},
    {0x70a7da6e92480c13ULL, 58, 99, "¡Ahora recibes un [25 % menos]\nde daño!",
     "\n¡Recibes un [25 % menos] de daño!"},
    {0xe85a72caaeaf2273ULL, 56, 110, "Ora subisci il [25%]\ndi danni in meno!",
     "Danni ridotti del [25%]!"},
    {0x4d05012d1ec71384ULL, 74, 63, "Du erleidest jetzt\n[25 % weniger Schaden]!",
     "\nund die Große Fee des Mutes befreit.\n[25 % weniger Schaden]!"},
    {0x6b80f3c8db72095fULL, 58, 95, "Agora você sofre\n[25% menos dano]!",
     "\nVocê sofre [25% menos dano]!"},
    {0x61170f1cc2ada593ULL, 68, 168, "Теперь ты получаешь\n[на 25% меньше] урона!",
     "урон снижен [на 25%]!"},
    {0x24a56be05183b32cULL, 64, 121, "Otrzymujesz teraz\n[o 25% mniej] obrażeń!",
     "\nOtrzymujesz [o 25% mniej] obrażeń!"},
    // This Arabic pack uses presentation forms in visual order.
    {0x3b5c62d7c768742eULL, 98, 210, "[25%] ﺔﺒﺴﻨﺑ ﻞﻗﺃ ﺍﺭﺮﺿ ﻥﻵﺍ ﻰﻘﻠﺘﺗ", "[25%] ﺔﺒﺴﻨﺑ ﺭﺮﻀﻟﺍ ﺖﻠﻠﻗ"},
};

// GMSG commands start on a halfword boundary after the escape byte.
// Japanese literals are UTF-16LE. All other supported packs use UTF-8.
template <class Char>
void Finish(std::string& row, const Char* text, bool is_reward) {
    const auto append_unit = [&](std::uint16_t value) {
        row.push_back(char(value));
        row.push_back(char(value >> 8));
    };
    const auto append_command = [&](unsigned id) {
        row.push_back(0x7f);
        if (row.size() & 1)
            row.push_back(0);
        append_unit(id);
    };
    for (; *text; ++text) {
        switch (*text) {
        case '\n':
            append_command(1);
            break;
        case '[':
            append_command(0x3a);
            append_unit(1);
            break;
        case ']':
            append_command(0x3a);
            append_unit(11);
            break;
        default:
            if constexpr (sizeof(Char) == 2)
                append_unit(*text);
            else
                row.push_back(*text);
        }
    }
    if (is_reward) {
        append_command(0x31);
        append_unit(0);
    }
    append_command(0);
}

inline bool Rewrite(std::string& reward, std::string& note, bool chinese) {
    std::uint64_t hash = 0xcbf29ce484222325ULL;
    for (auto* row : {&reward, &note})
        for (unsigned char c : *row)
            hash = (hash ^ c) * 0x100000001b3ULL;
    if (hash == 0xccc0d9c17c9c79f1ULL) {
        reward.resize(148);
        note.resize(188);
        Finish(reward, u"[２５％]　へった！", true);
        Finish(note, u"ダメージが　[２５％]へった！", false);
        return true;
    }
    for (const auto& recipe : Recipes) {
        if (recipe.hash != hash)
            continue;
        reward.resize(recipe.reward);
        note.resize(recipe.note);
        Finish(reward, recipe.effect, true);
        Finish(note, recipe.summary, false);
        return true;
    }

    // Experimental Chinese imports have no fixed archive hash. Only replace
    // a mounted Chinese pair with the expected reward cue and page break.
    if (chinese && reward.starts_with(std::string_view("\x7f\0'\0", 4))) {
        const auto end = reward.find(std::string_view("\x7f\0)\0\n\0", 6));
        if (end == std::string::npos)
            return false;
        reward.resize(end + 6);
        note.clear();
        Finish(reward, "受到的伤害减少了[25%]！", true);
        Finish(note, "集齐海湾神殿的迷途妖精，\n让勇气大妖精复活了！\n受到的伤害减少了[25%]！",
               false);
        return true;
    }
    return false;
}

struct Hook {
    Archive archive;
    template <class Memory>
    void Message(Memory& memory, U32 owner, U32 id, bool weaker_defense, bool chinese = false) {
        if ((id != Reward && id != Note) || !ClassicFairies::Pointer(owner, 20))
            return;
        const U32 archive_base = memory.Read(owner + 4).value_or(0);
        if (archive.self == owner && archive.base == archive_base && !archive.edits.empty()) {
            const auto& first = archive.edits.front();
            if (memory.Read(first.address) == (archive.swapped ? first.swapped : first.original) &&
                archive.Select(memory, weaker_defense))
                return;
        }
        archive = {};
        if (!weaker_defense)
            return;
        const auto size = memory.Read(owner + 12).value_or(0);
        if (size < 16 || !ClassicFairies::Pointer(archive_base, size) ||
            memory.Read(owner + 8) != archive_base + 16 || memory.Read(owner + 16) != 20 ||
            memory.Read(archive_base) != 0x47534d47 || memory.Read(archive_base + 4) != 1)
            return;
        const auto count = memory.Read(archive_base + 8).value_or(0);
        if (!count || count > 20000 || 16 + 20 * count > size)
            return;
        auto reward = Archive::ReadRow(memory, archive_base, size, count, Reward);
        auto note = Archive::ReadRow(memory, archive_base, size, count, Note);
        // Verify space for both rows before writing either one. Keep the
        // original words so switching the setting off restores them exactly.
        Archive staged;
        if (!reward || !note || !Rewrite(reward->bytes, note->bytes, chinese) ||
            !Archive::StageRows(memory, archive_base, {*reward}, staged.edits) ||
            !Archive::StageRows(memory, archive_base, {*note}, staged.edits))
            return;
        staged.self = owner;
        staged.base = archive_base;
        if (staged.Select(memory, true))
            archive = std::move(staged);
    }
};
} // namespace MM3D::DefenseText
