// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/fan_text.h"
#include <type_traits>
#include <array>
#include <string>
#include <string_view>

namespace MM3D::PromptText {

struct Entry {
    std::string_view english, french, spanish, german, italian;
    std::array<std::string_view, FanText::Count> extra{}; // Japanese, then fan profiles
};

inline constexpr std::array Entries{
    Entry{
        "Change tab",
        "Changer d'onglet",
        "Cambiar pestaña",
        "Reiter wechseln",
        "Cambia scheda",
        {"タブ切替", "Trocar aba", "Сменить вкладку", "Zmień kartę", "ﺐﻳﻮﺒﺘﻟﺍ ﻞﻳﺪﺒﺗ", "切换分页"}},
    Entry{"Confirm",
          "Confirmer",
          "Confirmar",
          "Bestätigen",
          "Conferma",
          {"決定", "Confirmar", "Принять", "Potwierdź", "ﺪﻴﻛﺄﺗ", "确定"}},
    Entry{"Select",
          "Choisir",
          "Elegir",
          "Wählen",
          "Seleziona",
          {"選択", "Selecionar", "Выбрать", "Wybierz", "ﺭﺎﻴﺘﺧﺍ", "选择"}},
    Entry{"Choose",
          "Choisir",
          "Elegir",
          "Wählen",
          "Scegli",
          {"選ぶ", "Escolher", "Выбрать", "Wybierz", "ﺭﺎﻴﺘﺧﺍ", "选择"}},
    Entry{"Return",
          "Retour",
          "Volver",
          "Zurück",
          "Indietro",
          {"もどる", "Voltar", "Назад", "Wróć", "ﻉﻮﺟﺭ", "返回"}},
    Entry{"Equip to I",
          "Assigner I",
          "Asignar a I",
          "I zuweisen",
          "Assegna a I",
          {"Ｉにセット", "Equipar em I", "Назначить I", "Przypisz I", "I ﻲﻓ ﺰﻴﻬﺠﺗ", "装备到 I"}},
    Entry{
        "Equip to II",
        "Assigner II",
        "Asignar a II",
        "II zuweisen",
        "Assegna a II",
        {"Ⅱにセット", "Equipar em II", "Назначить II", "Przypisz II", "II ﻲﻓ ﺰﻴﻬﺠﺗ", "装备到 II"}},
    Entry{"Items",
          "Inventaire",
          "Inventario",
          "Inventar",
          "Strumenti",
          {"アイテム", "Itens", "Предметы", "Przedmioty", "ﺕﺍﻭﺩﻷﺍ", "道具"}},
    Entry{"Map",
          "Carte",
          "Mapa",
          "Karte",
          "Mappa",
          {"マップ", "Mapa", "Карта", "Mapa", "ﺔﻄﻳﺮﺨﻟﺍ", "地图"}},
    Entry{"Zoom in",
          "Zoom +",
          "Acercar",
          "Heranzoomen",
          "Zoom +",
          {"拡大", "Ampliar", "Приблизить", "Przybliż", "ﺮﻴﺒﻜﺗ", "放大"}},
    Entry{"Zoom out",
          "Zoom -",
          "Alejar",
          "Wegzoomen",
          "Zoom -",
          {"縮小", "Reduzir", "Отдалить", "Oddal", "ﺮﻴﻐﺼﺗ", "缩小"}},
    Entry{"View schedule",
          "Voir horaires",
          "Ver horarios",
          "Zeitplan ansehen",
          "Vedi programmi",
          {"よていを見る", "Ver horários", "Расписание", "Terminarz", "ﻝﻭﺪﺠﻟﺍ ﺽﺮﻋ", "查看日程"}},
    Entry{"View events",
          "Voir l'historique",
          "Ver eventos",
          "Fälle ansehen",
          "Vedi eventi",
          {"じけんを見る", "Ver eventos", "События", "Wydarzenia", "ﺙﺍﺪﺣﻷﺍ ﺽﺮﻋ", "查看事件"}},
    Entry{"View map",
          "Carte",
          "Mapa",
          "Karte ansehen",
          "Vedi mappa",
          {"マップを見る", "Ver mapa", "Открыть карту", "Pokaż mapę", "ﺔﻄﻳﺮﺨﻟﺍ ﺽﺮﻋ", "查看地图"}},
    Entry{"Set alarm",
          "Alarme",
          "Alarma",
          "Wecker stellen",
          "Imposta sveglia",
          {"アラーム設定", "Definir alarme", "Будильник", "Ustaw alarm", "ﻪﺒﻨﻤﻟﺍ ﻂﺒﺿ", "设置闹钟"}},
    Entry{"Schedule details",
          "Détails horaires",
          "Detalles horario",
          "Zeitplandetails",
          "Dettagli programma",
          {"よていの詳細", "Detalhes do horário", "О расписании", "Plan dnia", "ﻝﻭﺪﺠﻟﺍ ﻞﻴﺻﺎﻔﺗ",
           "日程详情"}},
    Entry{"Event details",
          "Détails",
          "Detalles suceso",
          "Falldetails",
          "Dettagli evento",
          {"じけんの詳細", "Detalhes do evento", "О событии", "Opis wydarzenia", "ﺙﺪﺤﻟﺍ ﻞﻴﺻﺎﻔﺗ",
           "事件详情"}},
    Entry{"Songs",
          "Chants",
          "Canciones",
          "Lieder",
          "Canzoni",
          {"曲", "Canções", "Песни", "Pieśni", "ﻲﻧﺎﻏﻷﺍ", "歌曲"}},
    Entry{"Cancel",
          "Annuler",
          "Cancelar",
          "Abbrechen",
          "Annulla",
          {"やめる", "Cancelar", "Отмена", "Anuluj", "ﺀﺎﻐﻟﺇ", "取消"}},
    Entry{
        "Move map",
        "Déplacer la carte",
        "Mover mapa",
        "Karte bewegen",
        "Sposta mappa",
        {"マップ移動", "Mover mapa", "Двигать карту", "Przesuń mapę", "ﺔﻄﻳﺮﺨﻟﺍ ﻚﻳﺮﺤﺗ", "移动地图"}},
    Entry{"Back",
          "Retour",
          "Volver",
          "Zurück",
          "Indietro",
          {"もどる", "Voltar", "Назад", "Wróć", "ﻉﻮﺟﺭ", "返回"}},
    Entry{"Move cursor",
          "Déplacer",
          "Mover cursor",
          "Cursor bewegen",
          "Sposta cursore",
          {"カーソル移動", "Mover cursor", "Двигать курсор", "Przesuń kursor", "ﺮﺷﺆﻤﻟﺍ ﻚﻳﺮﺤﺗ",
           "移动光标"}},
};

inline constexpr std::string_view Translate(unsigned language, const Entry& e) {
    if (language == 1 && !e.extra[0].empty())
        return e.extra[0];
    if (!std::is_constant_evaluated()) {
        const auto fan = FanText::ForSlot(language);
        if (fan && !e.extra[fan].empty())
            return e.extra[fan];
    }
    switch (language) {
    case 4:
        return e.french;
    case 8:
        return e.spanish;
    case 0x20:
        return e.german;
    case 0x100:
        return e.italian;
    default:
        return e.english;
    }
}

inline std::string_view Translate(unsigned language, std::string_view english) {
    for (const auto& e : Entries)
        if (e.english == english)
            return Translate(language, e);
    return english;
}

// Read the active message archive, not a requested language awaiting restart.
template <class Memory>
unsigned Language(Memory& memory) {
    const auto base = memory.Read(0x6b373c);
    if (!base || *base < 0x100000 || *base > 0x3fffffef || memory.Read(*base) != 0x47534d47 ||
        memory.Read(*base + 4) != 1)
        return 2;
    return Region::TextLanguage(memory.Read(*base + 12).value_or(2));
}

template <class Memory>
std::string_view Get(Memory& memory, std::string_view english) {
    return Translate(Language(memory), english);
}

// Prompt literals are UTF-8; font lookup takes Unicode code points.
inline std::u32string Codes(std::string_view text) {
    std::u32string out;
    for (size_t i = 0; i < text.size();) {
        unsigned c = static_cast<unsigned char>(text[i++]), n = 0, min = 0;
        if (c < 0x80) {
        } else if ((c & 0xe0) == 0xc0) {
            c &= 31;
            n = 1;
            min = 0x80;
        } else if ((c & 0xf0) == 0xe0) {
            c &= 15;
            n = 2;
            min = 0x800;
        } else if ((c & 0xf8) == 0xf0) {
            c &= 7;
            n = 3;
            min = 0x10000;
        } else
            return {};
        if (i + n > text.size())
            return {};
        while (n--) {
            unsigned b = static_cast<unsigned char>(text[i++]);
            if ((b & 0xc0) != 0x80)
                return {};
            c = (c << 6) | (b & 63);
        }
        if (c < min || c > 0x10ffff || (c >= 0xd800 && c <= 0xdfff))
            return {};
        out.push_back(c);
    }
    return out;
}

// Japanese GMSG spans use UTF-16LE. All of our Japanese literals are in the BMP.
inline std::string JapaneseSpan(std::string_view text) {
    std::string out;
    for (const auto c : Codes(text)) {
        if (c > 0xffff)
            return {};
        out.push_back(static_cast<char>(c & 0xff));
        out.push_back(static_cast<char>(c >> 8));
    }
    return out;
}
}
