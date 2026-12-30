// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <algorithm>
#include <array>
#include <string_view>
#include "mm3d/classic_fan_dialogue.h"
#include "mm3d/classic_stone_mask.h"
#include "mm3d/region.h"
#include "mm3d/scene_resources.h"

namespace MM3D::ClassicStoneMask {

using ClassicBombers::Bytes;
using ClassicBombers::Hash;
using ClassicBombers::Put;
using ClassicBombers::Read;

using SceneResources::Unpack;

inline bool PrepareRoad(Bytes scene, Bytes& room) {
    // The 3DS room already loads Shiro's object (0x1b6). Check both the
    // terrain and room before relying on its object list and actor offsets.
    if (!Unpack(scene, 72436) || Hash(scene, 0, scene.size()) != 0x5fc272d44d6e95c2ULL ||
        !Unpack(room, 604996) || Hash(room, 0, room.size()) != 0xf38fbb8549d59010ULL)
        return false;

    // The actor list ends at EOF. Keep every existing actor index intact.
    // This shelf is flat at y=200 past the second fence, east of the pillar.
    // Face the road (-Z) and leave the front of the ring open for talking.
    const auto spawn = [&](unsigned id, unsigned x, int z, unsigned yaw) {
        const size_t offset = room.size();
        room.resize(offset + 16);
        const U32 fields[]{id, x, 200, static_cast<U32>(z), 7, (yaw << 7) | 0x7f, 0x7f, 0};
        for (size_t i = 0; i < std::size(fields); ++i)
            Put(room, offset + 2 * i, fields[i], 2);
        ++room[0x41];
    };

    constexpr int x = 1550, z = 50;
    spawn(0x1d9, x, z, 180);
    constexpr int stones[][2]{{-78, -78}, {-110, 0}, {-78, 78}, {0, 110},
                              {78, 78},   {110, 0},  {78, -78}};
    for (const auto& [dx, dz] : stones)
        spawn(0x7c, x + dx, z + dz, 0);
    return true;
}

inline bool PrepareSchedule(Bytes& schedule) {
    // The event map is a baked image (genbamap/022.ctxb). No map image
    // exists for the road. Use the game's "no map" value for this event
    // only, keeping the location label, schedule, flags and reward intact.
    constexpr size_t event = 0x1130;
    if (schedule.size() != 14896 || Read(schedule, 0) != 0x01646373 ||
        Read(schedule, event + 12) != 0x507c || Read(schedule, event + 36) != 0x5160 ||
        schedule[event + 49] != 22 || Read(schedule, event + 84) != 0x51bd)
        return false;
    schedule[event + 49] = 0xff;
    return true;
}

struct Text {
    std::string_view patrol, farewell, healed, gossip, bomber, rumor, missed;
};

inline Text Localize(U32 language) {
    switch (Region::TextLanguage(language)) {
    case 2:
        return {
            "I was on patrol on the road to\nIkana when my legs gave out.\nI've been calling for help, but...\nEveryone just walks right by!",
            "I'll rest here a bit.\nThanks again!",
            "Think anyone will notice me\nwhen I go back on patrol?",
            "A soldier with a [mask] that lets\nhim go unnoticed is in trouble\non the [Road to Ikana].",
            "They say a soldier's sitting in a\nring of stones on the [Road to Ikana].\nHow come nobody's seen him?",
            "A soldier went missing on the\nRoad to Ikana...",
            "Shiro needed medicine on the\nRoad to Ikana, but you had none."};
    case 4:
        return {
            "Je patrouillais sur la route\nd'Ikana quand mes jambes ont\nlâché. J'appelle au secours,\nmais personne ne me voit !",
            "Je vais me reposer ici.\nMerci !",
            "Tu crois qu'on va enfin me voir\nà ma prochaine ronde ?",
            "Un soldat portant un [masque]\nqui le rend invisible a besoin\nd'aide sur la [route d'Ikana].",
            "Il paraît qu'un soldat se cache\ndans un cercle de pierres sur\nla [route d'Ikana] !",
            "Un soldat a disparu sur la\nroute d'Ikana...",
            "Shiro avait besoin d'une potion\nsur la route d'Ikana, mais tu\nn'en avais pas."};
    case 8:
        return {
            "Estaba de guardia en el camino\na Ikana y me quedé sin fuerzas.\n¡Pido ayuda, pero nadie\nse fija en mí!",
            "Voy a descansar aquí.\n¡Gracias!",
            "¿Crees que me verán cuando\nvuelva a hacer la ronda?",
            "Un soldado con una [máscara]\nque lo hace invisible está en\napuros en el [camino a Ikana].",
            "Dicen que hay un soldado en\nun círculo de piedras en el\n[camino a Ikana]. ¡Nadie lo ve!",
            "Un soldado desapareció en el\ncamino a Ikana...",
            "Shiro necesitaba una medicina\nen el camino a Ikana, pero no\ntenías ninguna."};
    case 32:
        return {
            "Auf dem Ikana-Weg verließen\nmich die Kräfte. Ich rufe schon\newig um Hilfe, aber alle gehen\nan mir vorbei!",
            "Ich ruhe mich hier aus.\nDanke!",
            "Ob mich wohl jemand bemerkt,\nwenn ich wieder Wache stehe?",
            "Ein Soldat mit einer [Maske],\ndie ihn unsichtbar macht, ist\nauf dem [Ikana-Weg] in Not.",
            "Im Steinkreis am [Ikana-Weg]\nsoll ein Soldat sitzen. Aber\nkeiner hat ihn je gesehen!",
            "Ein Soldat ist auf dem\nIkana-Weg verschwunden...",
            "Auf dem Ikana-Weg brauchte\nShiro Medizin.\nDu hattest keine."};
    case 256:
        return {
            "Ero di guardia sul sentiero\nper Ikana. Mi sono mancate\nle forze e ho chiesto aiuto,\nma nessuno mi ha visto!",
            "Mi riposo qui.\nGrazie ancora!",
            "Chissà se mi noteranno quando\ntornerò di guardia...",
            "Un soldato con una [maschera]\nche lo rende invisibile è in\npericolo sul [sentiero per Ikana].",
            "Si dice che ci sia un soldato\nin un cerchio di pietre sul\n[sentiero per Ikana]. Lo vedi?",
            "Un soldato è scomparso sul\nsentiero per Ikana...",
            "Sul sentiero per Ikana, Shiro\nvoleva una pozione, ma non\nne avevi nessuna."};
    case 1:
        return {
            "見回り中に　力つきてしまってさ…\nずっと　助けを呼んでるのに\nみんな　通りすぎちゃうんだ",
            "ここで　少し休むよ\nありがとう！",
            "見回りにもどったら　今度こそ\n気づいてもらえるかな…",
            "目立たなくなる[お面]を持った兵士が\n[イカーナへの道]で\n困っているらしい…",
            "[イカーナへの道]の　石の輪の中に\nだれにも気づかれない兵士が\nいるんだってさ！",
            "イカーナへの道で　目立たない兵士が\n行方不明になったらしい…",
            "イカーナへの道にいるシロウくんに\n元気になるクスリを\nわたせなかった…"};
    default:
        return {};
    }
}

// Keep each message in its original allocation. PAL variant tables, other
// quests and the Classic Bombers expansion all retain their existing offsets.
inline bool PrepareLocalized(Bytes& data, U32 language, bool verified, FanText::Language fan) {
    using namespace ClassicBombers;
    const auto* archive = FindArchive(language);
    if (!archive || data.size() < Header || Read(data, 12) != language ||
        (!verified && Hash(data, 0, data.size()) != archive->hash))
        return false;
    const U32 count = Read(data, 8);
    if ((count != OriginalCount && count != Count) || data.size() < Header + count * Stride)
        return false;

    const auto local = [fan](U32 id) { return ClassicFan::Text(id, fan); };
    const Text text = fan ? Text{local(0x1474), local(0x147a), local(0x1480), local(0x20b5),
                                 local(0x521c), local(0x50f0), local(0x51bd)}
                          : Localize(language);
    Bytes road;
    unsigned changed = 0;
    for (U32 row = Header; row < Header + count * Stride; row += Stride) {
        const U32 id = Read(data, row, 2);
        std::string_view line;
        switch (id) {
        case 0x014e:
        case 0x1091:
        case 0x507c:
            break;
        case 0x1474:
            line = text.patrol;
            break;
        case 0x147a:
            line = text.farewell;
            break;
        case 0x1480:
            line = text.healed;
            break;
        case 0x20b5:
            line = text.gossip;
            break;
        case 0x521c:
            line = text.bomber;
            break;
        case 0x50f0:
            line = text.rumor;
            break;
        case 0x51bd:
            line = text.missed;
            break;
        default:
            continue;
        }
        const auto start = Read(data, row + 12), size = Read(data, row + 16);
        if (start < Header + count * Stride || start > data.size() || size > data.size() - start ||
            size < 10)
            return false;
        const auto length = ResourceBytes::MessageSize(data, start, size);
        if (length < 10 || (Read(data, start + length - 4, 2) != 0x7f &&
                            data[start + length - 3] != 0x7f))
            return false;
        const auto first = data.begin() + start, last = first + length;
        Bytes replacement;
        if (id == 0x014e) {
            road.assign(first, last);
            continue;
        }
        if (id == 0x1091) {
            // Keep the warning about fortress security. Only the second
            // page sends the player there to look for a Clock Town soldier.
            constexpr std::uint8_t next[]{0x7f, 0, 2, 0};
            const auto page = std::search(first, last, std::begin(next), std::end(next));
            if (page == last || page - first < 4 || Read(data, start + length - 8, 2) != 0x2b)
                return false;
            replacement.assign(first, page - 4);
            replacement.insert(replacement.end(), last - 8, last);
        } else if (id == 0x507c) {
            // Only Shiro's event uses this label. Reuse the game's local
            // name for the road, retaining the flag icon on either side.
            constexpr std::uint8_t flag[]{0x7f, 0, 0x25, 0, 0x2f, 0};
            if (road.empty() || !std::equal(std::begin(flag), std::end(flag), first))
                return false;
            replacement.assign(first, first + 6);
            replacement.insert(replacement.end(), road.begin(), road.end());
            if (std::equal(std::begin(flag), std::end(flag), last - 10)) {
                // Western text can share the last halfword with the escape.
                if (replacement[replacement.size() - 4] != 0x7f &&
                    replacement[replacement.size() - 3] != 0x7f)
                    return false;
                replacement.resize(replacement.size() - 2);
                replacement.insert(replacement.end(), std::begin(flag) + 2, std::end(flag));
                replacement.insert(replacement.end(), {0x7f, 0, 0, 0});
            }
        } else {
            if (line.empty())
                return false;
            replacement = Dialogue::Encode({id, line}, language == 1);
            if (replacement.size() < 10)
                return false;
            // Retain the native advance / end commands for each dialogue
            // type. Notebook descriptions have just a terminator.
            replacement.resize(replacement.size() - 8);
            if (id == 0x1474 || id == 0x20b5) {
                // Keep Shiro's introduction and final page, and the
                // localized Lens of Truth hint on the gossip stone.
                constexpr std::uint8_t page[]{0x7f, 0, 2, 0, 0x7f, 0, 0x3a, 0, 11, 0};
                const auto tail = std::find_end(first, last, std::begin(page), std::end(page));
                if (tail == last || tail - first < 4)
                    return false;
                if (id == 0x1474) {
                    const auto intro = std::search(first, tail, std::begin(page), std::end(page));
                    if (intro == tail)
                        return false;
                    replacement.insert(replacement.begin(), first, intro + std::size(page));
                }
                replacement.insert(replacement.end(), tail - 4, last);
            } else if (id == 0x50f0 || id == 0x51bd) {
                replacement.insert(replacement.end(), {0, 0});
            } else {
                replacement.insert(replacement.end(), last - 8, last);
            }
        }
        if (replacement.size() > size)
            return false;
        std::copy(replacement.begin(), replacement.end(), first);
        std::fill(first + replacement.size(), last, 0);
        Put(data, row + 16, replacement.size());
        ++changed;
    }
    return changed == 9;
}
inline bool PrepareDialogue(Bytes& data, U32 language, bool verified) {
    return PrepareLocalized(data, language, verified, FanText::Off);
}
} // namespace MM3D::ClassicStoneMask
