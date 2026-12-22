// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "mm3d/classic_bomber_dialogue.h"
#include "mm3d/fan_text.h"

namespace MM3D::ClassicBombers::Dialogue {
// Fan profiles can occupy any US slot. Use the mounted language for Jim's
// lines and the pack's own messages for the choice and the salesman's farewell.
inline constexpr Translation Portuguese[]{
    {0x710, "{voice3}Você conseguiu!\nComo é que você se chama?\f"
            "{pause}[{name}], é?\f"
            "O Skull Kid quebrou as regras\ne anda aprontando por aí.\f"
            "Ele tá fora!\n[{name}] vai entrar\npros [Bombers] no lugar dele!\nTudo bem, pessoal?"},
    {0x711, "É isso aí!"},
    {0x715, "Este é o [Caderno dos Bombers].\nNele estão todas as nossas\nregras. Leia com atenção!"},
    {0x717, "{voice3}Então tá! Vou te ensinar\nnosso [código secreto]. Pronto?"},
    {0x718, "{voice1}O código é [{code}]!\nAnote aí!"},
    {0x71d, "{voice2}O que você quer, moleque?\nTô treinando com a\nzarabatana! Não me atrapalhe!"},
    {0x71e, "{voice1}Ei, [{name}]!\nTá escrevendo\nno seu caderno?"},
    {0x72f, "Ei, cara! Você nem passou\nno meu teste! Como sabe\no meu [código secreto]?"},
    {0x730, "Ei, cara! Como você sabe\no nosso [código secreto]?"},
    {0x731, "Só os Bombers sabem\nesse [código]! Como\né que você sabe?"},
    {0x732, "Escuta só, cara!"},
    {0x733, "{pause}{voice3}Você é bom mesmo!\f"
            "Descobriu um [código] que só\na gente sabia! Gostei de você!"},
    {0x734, "Como é que você se chama?\f"
            "{pause}{name}, é?\nO Skull Kid quebrou as regras\ne anda aprontando por aí...\f"
            "Vou pôr [{name}]\nno lugar dele nos [Bombers]!"},
    {0x735, "Tatl, avisa o Skull Kid que\nele tá fora! Ele anda se\ncomportando muito mal!"},
    {0x73d, "Quantos anos você tem? Você\nnão é daqui, né? Por que se\nveste assim? Hein? Por quê?\f"
            "Tem algum problema?\nTem? Então conte pros\nBombers! Vai, conte!"},
    {0x753, "{voice3}Foi você que estourou aquele\nbalão lá em cima? Uau!"},
    {0x754, "Quer saber? Vou deixar\nvocê entrar pra nossa\nturma, os [Bombers]!"},
    {0x755, "Mas pra virar um [Bomber],\ntem que passar num\nteste. Vamos lá, tente!"},
    {0x757, "Se encontrar os [cinco]\naté [amanhã de manhã],\nvou te ensinar nosso\ncódigo secreto. Pronto?"},
    {0x758, "{voice0}Qual é, cara? Com essa roupa,\nvocê se acha o máximo,\nmas não é nada demais!"},
    {0x759, "Quê?! Como assim? Não\nquer entrar pros [Bombers]?"},
};

inline constexpr Translation Russian[]{
    {0x710, "{voice3}У тебя получилось!\nКак тебя зовут, парень?\f"
            "{pause}[{name}], да?\f"
            "Скулл Кид нарушил\nнаши правила. Он вечно\nчто-нибудь да натворит!\f"
            "Всё, он выбывает!\n[{name}] с нами!\nБерём его в [Бомберы], ребята?"},
    {0x711, "Да!"},
    {0x715, "Это [блокнот Бомберов]. Тут\nзаписаны все наши правила.\nПрочти их как следует!"},
    {0x717, "{voice3}Ну ладно, скажу тебе наш\n[секретный код]. Готов?"},
    {0x718, "{voice1}Вот код: [{code}]!\nЗапиши его!"},
    {0x71d, "{voice2}Чего тебе, парень? Я тут учусь\nстрелять из трубки! Не мешай!"},
    {0x71e, "{voice1}Эй, [{name}]!\nТы уже ведёшь\nзаписи в блокноте?"},
    {0x72f, "Эй, парень! Ты же не\nпрошёл мой тест! Откуда ты\nзнаешь мой [секретный код]?"},
    {0x730, "Эй, парень! Откуда ты\nзнаешь наш [секретный код]?"},
    {0x731, "Этот [код] знают только\nБомберы! Как же ты его узнал?"},
    {0x732, "Слушай, парень!"},
    {0x733, "{pause}{voice3}А ты молодец!\f"
            "Разгадал [код], который знали\nтолько мы! Ты мне нравишься!"},
    {0x734, "Как тебя зовут, парень?\f"
            "{pause}{name}, да?\nСкулл Кид нарушил\nнаши правила и всё\nвремя бедокурит...\f"
            "Вместо него в [Бомберы]\nвступает [{name}]!"},
    {0x735, "Татл, передай Скулл Киду,\nчто мы его выгнали!\nОн совсем распоясался!"},
    {0x73d, "Сколько тебе лет? Ты же\nне здешний? А почему\nты так одет? А? Почему?\f"
            "У тебя есть проблемы?\nЕсть? Тогда расскажи\nнам, Бомберам! Ну же!"},
    {0x753, "{voice3}Это ты только что лопнул\nвон тот шарик? Ух ты!"},
    {0x754, "Знаешь что? Так уж\nи быть, приму тебя в\nнашу банду [Бомберов]!"},
    {0x755, "Но чтобы стать\n[Бомбером], надо пройти\nтест. Ну же, попробуй!"},
    {0x757, "Найди нас [пятерых]\nдо [завтрашнего утра],\nи я скажу тебе наш\nсекретный код. Готов?"},
    {0x758, "{voice0}Ты чего, парень? Вырядился\nтак, будто ты круче всех,\nа сам ничем не лучше!"},
    {0x759, "Что?! Как это ты не хочешь\nвступить в [Бомберы]?"},
};

inline constexpr Translation Polish[]{
    {0x710, "{voice3}Udało ci się!\nJak masz na imię, kolego?\f"
            "{pause}[{name}], tak?\f"
            "Skull Kid złamał nasze\nzasady i ostatnio ciągle\ncoś przeskrobuje.\f"
            "Od dziś wylatuje!\n[{name}]\nzostaje [Bombiarzem]!\nZgoda, chłopaki?"},
    {0x711, "Zgoda!"},
    {0x715, "To jest [Notes Bombiarzy]. Są\ntu wszystkie nasze zasady.\nPrzeczytaj je uważnie!"},
    {0x717, "{voice3}No dobra, zdradzę ci nasz\n[sekretny kod]. Gotowy?"},
    {0x718, "{voice1}Kod to [{code}]!\nZapisz go sobie!"},
    {0x71d, "{voice2}Czego chcesz, kolego? Ćwiczę\nstrzelanie z dmuchawki!\nNie przeszkadzaj mi!"},
    {0x71e, "{voice1}Hej, [{name}]!\nPiszesz coś w swoim notesie?"},
    {0x72f, "Ej, kolego! Nie zdałeś\nmojego egzaminu! Skąd\nznasz mój [sekretny kod]?"},
    {0x730, "Ej, kolego! Skąd znasz\nnasz [sekretny kod]?"},
    {0x731, "Ten [kod] znają tylko\nBombiarze! Skąd ty go znasz?"},
    {0x732, "Słuchaj, kolego!"},
    {0x733, "{pause}{voice3}Niezły jesteś!\f"
            "Rozgryzłeś [kod], który\nznaliśmy tylko my! Lubię cię!"},
    {0x734, "Jak masz na imię, kolego?\f"
            "{pause}{name}, tak?\nSkull Kid złamał nasze zasady\ni ciągle coś przeskrobuje...\f"
            "Jego miejsce wśród [Bombiarzy]\nzajmie [{name}]!"},
    {0x735, "Tatl, powiedz Skull Kidowi,\nże wylatuje! Ostatnio\nokropnie się zachowuje!"},
    {0x73d, "Ile masz lat? Nie jesteś\nstąd, co? Czemu tak się\nubierasz? No? Czemu?\f"
            "Masz jakieś problemy?\nMasz? To powiedz nam,\nBombiarzom! No, mów!"},
    {0x753, "{voice3}To ty przed chwilą przebiłeś\ntamten balon? Ale czad!"},
    {0x754, "Wiesz co? Dla ciebie zrobię\nwyjątek. Przyjmę cię do\nnaszej paczki [Bombiarzy]!"},
    {0x755, "Ale żeby zostać [Bombiarzem],\nmusisz zdać egzamin.\nNo dalej, spróbuj!"},
    {0x757, "Znajdź naszą [piątkę] do\n[jutra rana], a zdradzę ci\nnasz sekretny kod. Gotowy?"},
    {0x758, "{voice0}Co jest, kolego? Stroisz\nsię jak nie wiadomo kto, a\nwcale nie jesteś taki świetny!"},
    {0x759, "Co?! Jak to? Nie chcesz\ndołączyć do [Bombiarzy]?"},
};

// The Arabic font expects joined forms in visual order. Keep substitution
// tokens and digits left to right and voice commands at the start of the page.
// The pack only maps the ASCII comma and question mark.
inline constexpr Translation Arabic[]{
    {0x710, "{voice3}!ﺡﺎﺻ ﺎﻳ ﺖﺤﺠﻧ\n?ﻚﻤﺳﺍ ﺎﻣ\f"
            "{pause}?[{name}] ﻚﻤﺳﺍ\f"
            "ﺎﻧﺪﻋﺍﻮﻗ ﺔﻤﺠﻤﺠﻟﺍ ﻰﺘﻓ ﻒﻟﺎﺧ\n!ﻡﻮﻳ ﻞﻛ ﻞﻛﺎﺸﻤﻟﺍ ﻞﻌﺘﻔﻳ ﺭﺎﺻﻭ\f"
            "!ﺩﻭﺮﻄﻣ ﻮﻫ ﻡﻮﻴﻟﺍ ﻦﻣ\n[{name}] ﻢﻀﻨﻴﺳ\n!ﻪﻨﻣ ﻻﺪﺑ [ﺯﺮﺒﻣﻮﺑ] ﻰﻟﺇ\n?ﻕﺎﻓﺭ ﺎﻳ ﻥﻮﻘﻓﺍﻮﻣ"},
    {0x711, "!ﻥﻮﻘﻓﺍﻮﻣ"},
    {0x715, "ﻞﻛ ﻪﻴﻓ .[ﺯﺮﺒﻣﻮﺑ ﺮﺘﻓﺩ] ﺍﺬﻫ\n!ﺍﺪﻴﺟ ﺎﻫﺃﺮﻗﺍ .ﺎﻬﻌﺒﺘﻧ ﻲﺘﻟﺍ ﺪﻋﺍﻮﻘﻟﺍ"},
    {0x717, "{voice3}.[ﻱﺮﺴﻟﺍ ﺎﻧﺰﻣﺭ] ﻚﻤﻠﻋﺄﺳ ,ﺎﻨﺴﺣ\n?ﺪﻌﺘﺴﻣ ﺖﻧﺃ ﻞﻫ"},
    {0x718, "{voice1}![{code}] ﻮﻫ ﺰﻣﺮﻟﺍ\n!ﻙﺪﻨﻋ ﻪﺒﺘﻛﺍ"},
    {0x71d, "{voice2}ﺏﺭﺪﺗﺃ ﺎﻧﺃ ?ﺡﺎﺻ ﺎﻳ ﺪﻳﺮﺗ ﺍﺫﺎﻣ\n!ﻲﻨﺠﻋﺰﺗ ﻻ !ﺦﻔﻨﻟﺍ ﺔﺒﺼﻗ ﻰﻠﻋ"},
    {0x71e, "{voice1}![{name}] ﺎﻳ ﻼﻫﺃ\n?ﻙﺮﺘﻓﺩ ﻲﻓ ﻥﻭﺪﺗ ﻞﻫ"},
    {0x72f, "!ﻱﺭﺎﺒﺘﺧﺍ ﺰﺘﺠﺗ ﻢﻟ ,ﺡﺎﺻ ﺎﻳ\n?[ﻱﺮﺴﻟﺍ ﻱﺰﻣﺭ] ﺖﻓﺮﻋ ﻒﻴﻜﻓ"},
    {0x730, "ﺖﻓﺮﻋ ﻒﻴﻛ ,ﺡﺎﺻ ﺎﻳ\n?[ﻱﺮﺴﻟﺍ ﺎﻧﺰﻣﺭ]"},
    {0x731, "ﺀﺎﻀﻋﺃ ﻻﺇ [ﺰﻣﺮﻟﺍ] ﺍﺬﻫ ﻑﺮﻌﻳ ﻻ\n?ﺖﻧﺃ ﻪﺘﻓﺮﻋ ﻒﻴﻜﻓ !ﺯﺮﺒﻣﻮﺑ"},
    {0x732, "!ﺡﺎﺻ ﺎﻳ ﻊﻤﺳﺍ"},
    {0x733, "{pause}{voice3}!ﺎﻘﺣ ﻉﺭﺎﺑ ﺖﻧﺃ\f"
            "ﻪﻓﺮﻌﻳ ﻻ [ﺍﺰﻣﺭ] ﺖﻔﺸﺘﻛﺍ\n!ﻲﻨﺘﺒﺠﻋﺃ ﺪﻘﻟ !ﺎﻧﺍﻮﺳ ﺪﺣﺃ"},
    {0x734, "?ﺡﺎﺻ ﺎﻳ ﻚﻤﺳﺍ ﺎﻣ\f"
            "{pause}?{name} ﻚﻤﺳﺍ\nﺎﻧﺪﻋﺍﻮﻗ ﺔﻤﺠﻤﺠﻟﺍ ﻰﺘﻓ ﻒﻟﺎﺧ\n...ﻞﻛﺎﺸﻤﻟﺍ ﻞﻌﺘﻔﻳ ﺭﺎﺻﻭ\f"
            "[{name}] ﻢﻀﻨﻴﺳ\n!ﻪﻨﻣ ﻻﺪﺑ [ﺯﺮﺒﻣﻮﺑ] ﻰﻟﺇ"},
    {0x735, "ﺔﻤﺠﻤﺠﻟﺍ ﻰﺘﻓ ﻱﺮﺒﺧﺃ ,ﻞﺗﺎﺗ ﺎﻳ\nﻪﻛﻮﻠﺳ ﺀﺎﺳ ﺪﻘﻟ !ﺩﻭﺮﻄﻣ ﻪﻧﺃ\n!ﺓﺮﻴﺧﻷﺍ ﺔﻧﻭﻵﺍ ﻲﻓ ﺍﺮﻴﺜﻛ"},
    {0x73d, "ﻦﻣ ﺖﺴﻟ ?ﻙﺮﻤﻋ ﻢﻛ\nﺲﺒﻠﺗ ﺍﺫﺎﻤﻟ ?ﺢﻴﺤﺻ ,ﺎﻨﻫ\n?ﺍﺫﺎﻤﻟ ,ﺎﻴﻫ ?ﺍﺬﻜﻫ\f"
            "ﺎﻧﺮﺒﺧﺃ ?ﺎﻘﺣ ?ﺔﻠﻜﺸﻣ ﻚﻳﺪﻟ ﻞﻫ\n!ﺎﻧﺮﺒﺧﺃ ,ﺎﻴﻫ !ﺯﺮﺒﻣﻮﺑ ﻦﺤﻨﻓ ,ﺎﻬﺑ"},
    {0x753, "{voice3}ﻙﺎﻨﻫ ﻥﻮﻟﺎﺒﻟﺍ ﻊﻗﺮﻓ ﻦﻣ ﺖﻧﺃ\n!ﺔﻋﻭﺮﻠﻟ ﺎﻳ ?ﻰﻠﻋﻷﺍ ﻲﻓ"},
    {0x754, "ﻰﻟﺇ ﻡﺎﻤﻀﻧﻻﺎﺑ ﻚﻟ ﺢﻤﺳﺄﺳ\n!ﻂﻘﻓ ﻚﻠﺟﺃ ﻦﻣ ,[ﺯﺮﺒﻣﻮﺑ] ,ﺎﻨﺘﺑﺎﺼﻋ"},
    {0x755, "ﺢﺒﺼﺘﻟ ﺭﺎﺒﺘﺧﺍ ﺯﺎﻴﺘﺟﺍ ﻚﻴﻠﻋ ﻦﻜﻟ\n!ﺏﺮﺟ ,ﺎﻴﻫ .[ﺯﺮﺒﻣﻮﺑ] ﻲﻓ ﺍﻮﻀﻋ"},
    {0x757, "ﻞﺒﻗ [ﺔﺴﻤﺨﻟﺍ] ﻦﺤﻧ ﺎﻨﺗﺪﺟﻭ ﻥﺇ\nﺎﻧﺰﻣﺭ ﻚﻤﻠﻋﺄﺴﻓ [ﺪﻐﻟﺍ ﺡﺎﺒﺻ]\n?ﺪﻌﺘﺴﻣ ﺖﻧﺃ ﻞﻫ .ﻱﺮﺴﻟﺍ"},
    {0x758, "{voice0}ﻚﻧﺄﻛ ﻖﻧﺄﺘﺗ ?ﺡﺎﺻ ﺎﻳ ﻚﺑ ﺎﻣ\n!ﻱﺩﺎﻋ ﺺﺨﺷ ﻚﻨﻜﻟ ,ﺰﻴﻤﻣ"},
    {0x759, "ﺪﻳﺮﺗ ﻻﺃ !?ﺍﺫﺎﻣ\n?[ﺯﺮﺒﻣﻮﺑ] ﻰﻟﺇ ﻡﺎﻤﻀﻧﻻﺍ"},
};

inline constexpr Translation Chinese[]{
    {0x710, "{voice3}你做到了！\n小子，你叫什么名字？\f"
            "{pause}叫[{name}]啊？\f"
            "骷髅小子破坏了队规，\n最近还老干坏事。\f"
            "从今天起，把他开除！\n让[{name}]加入\n[炸弹小队]，大家说好不好？"},
    {0x711, "好！"},
    {0x715, "这是[炸弹小队手册]。\n我们的队规全都写在里面，\n好好读一读吧！"},
    {0x717, "{voice3}好，那我就告诉你\n我们的[秘密暗号]。准备好了吗？"},
    {0x718, "{voice1}暗号是[{code}]！\n快记下来！"},
    {0x71d, "{voice2}小子，有什么事？\n我正忙着练吹箭呢！\n别来捣乱！"},
    {0x71e, "{voice1}嘿，[{name}]！\n有在手册上做记录吗？"},
    {0x72f, "喂，小子！你还没通过考验，\n怎么知道我的[秘密暗号]？"},
    {0x730, "喂，小子！你怎么知道\n我们的[秘密暗号]？"},
    {0x731, "只有炸弹小队才知道这个\n[暗号]！你是怎么知道的？"},
    {0x732, "听我说，小子！"},
    {0x733, "{pause}{voice3}你还真有两下子！\f"
            "居然解开了只有我们才知道的\n[暗号]！我挺喜欢你的！"},
    {0x734, "小子，你叫什么名字？\f"
            "{pause}叫{name}啊？\n骷髅小子破坏了队规，\n还老干坏事……\f"
            "就让[{name}]代替他\n加入[炸弹小队]吧！"},
    {0x735, "恰特，告诉骷髅小子，\n他被开除了！\n他最近实在太不像话了！"},
    {0x73d, "你几岁了？你不是本地人吧？\n怎么穿成这样？\n嗯？为什么？\f"
            "你有困难吗？有吗？\n那就告诉我们炸弹小队吧！\n快说嘛！"},
    {0x753, "{voice3}刚才是你打破了\n上面那个气球吗？好厉害！"},
    {0x754, "看在你的面子上，就破例让你\n加入我们的[炸弹小队]吧！"},
    {0x755, "不过要加入[炸弹小队]，\n就得通过考验。\n来，试试看吧！"},
    {0x757, "在[明天早上]之前\n找到我们[五个人]，\n我就告诉你秘密暗号。\n准备好了吗？"},
    {0x758, "{voice0}怎么啦，小子？\n穿得倒挺神气，\n也没什么了不起的嘛！"},
    {0x759, "什么？！怎么回事？\n你不想加入[炸弹小队]吗？"},
};

inline Line LocalizeFan(Line line, FanText::Language language) {
    if (line.source)
        return line;
    const auto find = [id = line.id](const auto& lines) -> std::string_view {
        for (const auto& entry : lines)
            if (entry.id == id)
                return entry.text;
        return {};
    };
    switch (language) {
    case FanText::Portuguese: line.text = find(Portuguese); break;
    case FanText::Russian: line.text = find(Russian); break;
    case FanText::Polish: line.text = find(Polish); break;
    case FanText::Arabic: line.text = find(Arabic); break;
    case FanText::Chinese: line.text = find(Chinese); break;
    default: line.text = {}; break;
    }
    return line;
}
} // namespace MM3D::ClassicBombers::Dialogue
