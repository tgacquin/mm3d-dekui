// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <array>
#include "mm3d/classic_bomber_dialogue.h"
#include "mm3d/fan_text.h"

namespace MM3D::ClassicFan {
using ResourceBytes::Bytes;
using ResourceBytes::U32;

// Rows follow FanText::Language, independent of the US slot the pack replaces.
// Arabic uses the same visual order and presentation forms as the pack.
struct Line {
    U32 id;
    std::array<std::string_view, FanText::Count - 1> translations;
};
inline constexpr Line Lines[]{
    // Bomber directions to the bank and owl statue
    {0x0763, {
        "O [banco] fica em Clock Town Oeste.\nE atrás da Clock Tower tem uma\n[estátua de coruja] bem estranha.",
        "[Банк] в Западном Часовом\nгороде. А за Часовой башней\nстоит странная [статуя филина].",
        "[Bank] jest na zachodzie\nZegarowego Miasta. Za Wieżą\nZegarową stoi dziwny [sowi posąg].",
        ".ﺔﻋﺎﺴﻟﺍ ﺔﻨﻳﺪﻣ ﺏﺮﻏ ﻲﻓ [ﻚﻨﺒﻟﺍ]\nﺔﻋﺎﺴﻟﺍ ﺝﺮﺑ ﻒﻠﺧﻭ\n.ﺐﻳﺮﻏ [ﺔﻣﻮﺑ ﻝﺎﺜﻤﺗ] ﺪﺟﻮﻳ",
        "[银行]在时钟镇西区。\n时钟塔后面还有一座\n奇怪的[猫头鹰雕像]。"}},
    // Shiro
    {0x1474, {
        "Eu patrulhava a estrada\npara Ikana quando caí.\nPedi ajuda, mas ninguém\nme viu!",
        "Я упал на дороге в Икану.\nЗвал на помощь, но меня\nникто не заметил!",
        "Padłem na drodze do Ikany.\nWołałem o pomoc, ale nikt\nmnie nie zauważył!",
        ".ﺎﻧﺎﻜﻳﺇ ﻖﻳﺮﻃ ﻰﻠﻋ ﺖﻄﻘﺳ\nﻢﻟ ﻦﻜﻟ ﺓﺪﺠﻨﻟﺍ ﺖﺒﻠﻃ\n!ﺪﺣﺃ ﻲﻧﺮﻳ",
        "我在通往伊卡纳的路上\n巡逻时摔倒了。\n我一直在呼救，\n可谁都没看见我！"}},
    {0x147a, {
        "Vou descansar aqui.\nObrigado!",
        "Отдохну здесь. Спасибо!",
        "Odpocznę tu. Dzięki!",
        "!ﺍﺮﻜﺷ .ﺎﻨﻫ ﺡﺎﺗﺭﺄﺳ",
        "我在这儿歇会儿。谢谢！"}},
    {0x1480, {
        "Será que vão me notar\nna próxima ronda?",
        "Заметят ли меня теперь\nв дозоре?",
        "Czy teraz ktoś mnie\nzauważy na patrolu?",
        "ﻲﻓ ﺪﺣﺃ ﻲﻧﺍﺮﻴﺳ ﻞﻫ\n؟ﺔﻣﺩﺎﻘﻟﺍ ﺔﻳﺭﻭﺪﻟﺍ",
        "下次巡逻时，\n会有人注意到我吗？"}},
    {0x20b5, {
        "Um soldado com uma [máscara]\nque o faz passar despercebido\nprecisa de ajuda na\n[estrada para Ikana].",
        "На [дороге в Икану] в беду\nпопал солдат в [маске],\nделающей его незаметным.",
        "Na [drodze do Ikany] czeka\nna pomoc żołnierz w [masce],\nktóra go ukrywa.",
        "ﻪﻴﻔﺨﻳ [ﺎﻋﺎﻨﻗ] ﻱﺪﺗﺮﻳ ﻱﺪﻨﺟ\nﻰﻠﻋ ﺓﺪﻋﺎﺴﻤﻟ ﺝﺎﺘﺤﻳ\n.[ﺎﻧﺎﻜﻳﺇ ﻖﻳﺮﻃ]",
        "在[通往伊卡纳的路]上，\n有个戴着隐身[面具]的士兵\n遇到了麻烦。"}},
    {0x521c, {
        "Dizem que um soldado está\nnum círculo de pedras na\n[estrada para Ikana].\nNinguém viu ele?",
        "На [дороге в Икану] среди\nкамней сидит солдат.\nКак же его никто не видит?",
        "Podobno w kręgu kamieni\nna [drodze do Ikany] siedzi\nżołnierz. Nikt go nie widzi?",
        "ﺲﻠﺠﻳ ﺎﻳﺪﻨﺟ ﻥﺇ ﻥﻮﻟﻮﻘﻳ\nﻰﻠﻋ ﺭﻮﺨﺻ ﺓﺮﺋﺍﺩ ﻲﻓ\n؟ﺪﺣﺃ ﻩﺍﺮﻳ ﻻﺃ .[ﺎﻧﺎﻜﻳﺇ ﻖﻳﺮﻃ]",
        "听说在[通往伊卡纳的路]上，\n有个士兵坐在石头围成的圈里。\n怎么没人看见他呢？"}},
    {0x50f0, {
        "Um soldado sumiu na\nestrada para Ikana...",
        "На дороге в Икану\nпропал солдат...",
        "Na drodze do Ikany\nzaginął żołnierz...",
        "ﻰﻠﻋ ﻱﺪﻨﺟ ﻰﻔﺘﺧﺍ\n...ﺎﻧﺎﻜﻳﺇ ﻖﻳﺮﻃ",
        "有个士兵在通往伊卡纳的\n路上失踪了……"}},
    {0x51bd, {
        "Shiro precisava de remédio\nna estrada para Ikana,\nmas você não tinha.",
        "На дороге в Икану Сиро\nнужно было лекарство,\nно у тебя его не было.",
        "Shiro czekał na lek na\ndrodze do Ikany. Nie miałeś\nnic dla niego.",
        "ﻰﻠﻋ ءﺍﻭﺩ ﻰﻟﺇ ﻭﺮﻴﺷ ﺝﺎﺘﺣﺍ\n.ﻚﻌﻣ ﻦﻜﻳ ﻢﻟﻭ ﺎﻧﺎﻜﻳﺇ ﻖﻳﺮﻃ",
        "通往伊卡纳的路上，\n希罗需要药，\n可你身上没有。"}},
    // Tatl and the owl
    {0x215, {
        "Vá ao santuário perto do\n[Portão Norte]. A Grande Fada\nestá lá!",
        "Великая фея живёт\nв святилище у [северных ворот]!",
        "Znajdziesz Wielką Wróżkę\nw sanktuarium przy\n[północnej bramie]!",
        "ﺏﺮﻗ ﺢﻳﺮﻀﻟﺍ ﻰﻟﺇ ﺐﻫﺫﺍ\nﺔﻴﻟﺎﻤﺸﻟﺍ ﺔﺑﺍﻮﺒﻟﺍ\n!ﻙﺎﻨﻫ ﺔﻤﻴﻈﻌﻟﺍ ﺔﻴﻨﺠﻟﺍ ﺪﺠﺘﺳ",
        "去[北门]附近的泉水吧！\n大妖精就在那里！"}},
    {0x21d, {
        "Ei, você não vai ao santuário\nda Grande Fada perto do\n[Portão Norte]?",
        "Эй, ты разве не идёшь\nк святилищу Великой феи\nу [северных ворот]?",
        "Hej, nie idziesz do sanktuarium\nWielkiej Wróżki przy\n[północnej bramie]?",
        "ﺢﻳﺮﺿ ﻰﻟﺇ ﺐﻫﺬﺗ ﻦﻟﺃ\nﺏﺮﻗ ﺔﻤﻴﻈﻌﻟﺍ ﺔﻴﻨﺠﻟﺍ\n؟ﺔﻴﻟﺎﻤﺸﻟﺍ ﺔﺑﺍﻮﺒﻟﺍ",
        "喂，不去[北门]附近的\n大妖精之泉吗？"}},
    {0x21f, {
        "O que está fazendo? Leve a\nfada ao santuário perto do\n[Portão Norte]!",
        "Что ты делаешь? Отнеси фею\nк святилищу у [северных ворот]!",
        "Co robisz? Zanieś wróżkę\ndo sanktuarium przy\n[północnej bramie]!",
        "ﺔﻴﻨﺠﻟﺍ ﺬﺧ ؟ﻞﻌﻔﺗ ﺍﺫﺎﻣ\nﺏﺮﻗ ﺢﻳﺮﻀﻟﺍ ﻰﻟﺇ\n!ﺔﻴﻟﺎﻤﺸﻟﺍ ﺔﺑﺍﻮﺒﻟﺍ",
        "你在干什么？快把妖精\n送到[北门]附近的泉水去！"}},
    {0x224, {
        "A porta da Clock Tower\nsó abre uma vez por ano,\nà [meia-noite] da véspera\ndo carnaval.",
        "Дверь Часовой башни\nоткрывают раз в год,\nв [полночь] накануне карнавала.",
        "Drzwi Zegarowej Wieży\notwierają się raz w roku,\no [północy] w przeddzień\nkarnawału.",
        "ﺔﻋﺎﺴﻟﺍ ﺝﺮﺑ ﺏﺎﺑ ﺢﺘﻔﻳ\nﻂﻘﻓ ﺔﻨﺴﻟﺍ ﻲﻓ ﺓﺮﻣ\nﻞﻴﻠﻟﺍ ﻒﺼﺘﻨﻣ ﺪﻨﻋ\n.ﻥﺎﺟﺮﻬﻤﻟﺍ ﺔﻴﺸﻋ",
        "时钟塔的大门一年只开一次，\n就在嘉年华前夜的[午夜]！"}},
    {0x230, {
        "Agora vamos às [montanhas]!\nTemos que deter o Skull Kid!",
        "Теперь в [горы]! Надо\nостановить Скулл Кида!",
        "Teraz w [góry]! Musimy\npowstrzymać Skull Kida!",
        "!ﻝﺎﺒﺠﻟﺍ ﻰﻟﺇ ﻪﺠﺘﻨﻟ\n!ﺔﻤﺠﻤﺠﻟﺍ ﻰﺘﻓ ﻑﺎﻘﻳﺇ ﺎﻨﻴﻠﻋ",
        "接下来去[山里]！\n得想办法阻止骷髅小子！"}},
    {0x23c, {
        "Estão todos empilhados\nuns sobre os outros?",
        "Они что, все сложены\nдруг на друге?",
        "Czy one są ułożone\njedno na drugim?",
        "ﺔﺳﺪﻜﻣ ﻲﻫ ﻞﻫ\n؟ﺎﻬﻀﻌﺑ ﻕﻮﻓ",
        "这些是叠在一起的吗？"}},
    {0x244, {
        "Lembra? Você é um Deku.\nQue tal usar essa [Flor Deku]?",
        "Ты же деку! Почему бы тебе\nне использовать [цветок Деку]?",
        "Jesteś Deku, pamiętasz?\nMoże użyjesz [Kwiatu Deku]?",
        "!ﻮﻜﻳﺩ ﻚﻧﺃ ﺮﻛﺬﺗ\nﻡﺍﺪﺨﺘﺳﺍ ﺏﺮﺟ\n!ﻮﻜﻳﺩ ﺓﺮﻫﺯ",
        "别忘了，你现在是德库！\n要不要试试那朵[德库花]？"}},
    {0x251, {
        "Nossa! Que [roda-d'água]\nenorme!",
        "Ух ты! Какое огромное\n[водяное колесо]!",
        "Ale wielkie [koło wodne]!",
        "!ﺔﻤﺨﺿ [ﺓﺭﻮﻋﺎﻧ] ﻦﻣ ﺎﻬﻟ ﺎﻳ",
        "哇！好大的[水车]！"}},
    {0x253, {
        "Por que só este pilar\né de outra cor?",
        "Почему только эта колонна\nдругого цвета?",
        "Czemu tylko ten filar\nma inny kolor?",
        "ﻥﻮﻟ ﻒﻠﺘﺨﻳ ﺍﺫﺎﻤﻟ\n؟ﻩﺪﺣﻭ ﺩﻮﻤﻌﻟﺍ ﺍﺬﻫ",
        "为什么只有这根柱子\n颜色不一样呢？"}},
    {0x25e, {
        "Se você tivesse um [cavalo]...\n{pause}Ops! Desculpa.",
        "Вот бы тебе [коня]...\n{pause}Ой! Прости.",
        "Gdybyś tak miał [konia]...\n{pause}Oj! Wybacz.",
        "...[ﺎﻧﺎﺼﺣ] ﻚﻳﺪﻟ ﺖﻴﻟ\n{pause}.ﺔﻔﺳﺁ !ﻩﺁ",
        "要是你有匹[马]就好了……\n{pause}啊！对不起。"}},
    {0xbfa, {
        "Viu [estátuas] como eu\nno caminho?",
        "Ты видел по пути\n[статуи], похожие на меня?",
        "Czy po drodze widziałeś\n[figury] podobne do mnie?",
        "ﻲﻨﻬﺒﺸﺗ [ﻞﻴﺛﺎﻤﺗ] ﺖﻳﺃﺭ ﻞﻫ\n؟ﻖﻳﺮﻄﻟﺍ ﻲﻓ",
        "来时见过像我的[石像]吗？"}},
    // Oceanside Spider House
    {0x113c, {
        "É tudo que juntei na vida.\nSe isso me comprar segurança,\nvale a pena.",
        "Это все мои сбережения.\nЗа безопасность я готов\nотдать их все.",
        "To dorobek mojego życia.\nJeśli kupię za to spokój,\nto warto.",
        ".ﻲﺗﺍﺮﺧﺪﻣ ﻞﻛ ﻩﺬﻫ\nﻥﺎﻣﻷﺍ ﻲﻟ ﻱﺮﺘﺸﺘﺳ ﺖﻧﺎﻛ ﻥﺇ\n.ﻚﻟﺫ ﻖﺤﺘﺴﺗ ﻲﻬﻓ",
        "这是我一生的积蓄。\n要是能买个平安，\n那就值得。"}},
    {0x1141, {
        "É tudo que tenho comigo...\nEspero que dê.",
        "Вот и всё, что у меня есть...\nНадеюсь, хватит.",
        "To wszystko, co mam...\nOby wystarczyło.",
        "...ﻲﻌﻣ ﺎﻣ ﻞﻛ ﺍﺬﻫ\n.ﻲﻔﻜﻳ ﻥﺃ ﻞﻣﺁ",
        "我身上只有这么多了……\n希望够用。"}},
    {0x1138, {
        "É tudo que tenho comigo.\nEspero que dê...",
        "Вот и всё, что у меня есть.\nНадеюсь, хватит...",
        "To wszystko, co mam.\nOby wystarczyło...",
        ".ﻲﻌﻣ ﺎﻣ ﻞﻛ ﺍﺬﻫ\n...ﻲﻔﻜﻳ ﻥﺃ ﻞﻣﺁ",
        "我身上只有这么多了。\n希望够用……"}},
    // Beneath the Well
    {0x138c, {
        "Deixe algo azul que\ndevolva a saúde!",
        "Оставь мне что-нибудь\nсинее и целебное!",
        "Zostaw coś niebieskiego,\nco przywraca zdrowie!",
        "ﻕﺭﺯﺃ ﺎﺌﻴﺷ ﻲﻟ ﻙﺮﺗﺍ\n!ﺔﺤﺼﻟﺍ ﺪﻴﻌﻳ",
        "留下蓝色的东西，\n能恢复体力的那种！"}},
    {0x138d, {
        "Deixe algo gostoso que\nbrote ao ser regado...\nDe preferência, cinco!",
        "Оставь то, что вкусно\nхрустит и прорастает\nот воды... Штук пять!",
        "Zostaw coś chrupiącego,\nco kiełkuje po podlaniu...\nNajlepiej pięć sztuk!",
        "ﺖﺒﻨﻳ ﺎﻴﻬﺷ ﺎﺌﻴﺷ ﻲﻟ ﻙﺮﺗﺍ\n...ﻪﺘﻴﻘﺳ ﺍﺫﺇ\n!ﺕﺎﺒﺣ ﺲﻤﺧ ﻞﻀﻔﻳ",
        "留下浇水就会发芽的美味……\n最好有五颗！"}},
    {0x1391, {
        "Deixe algo que produza\num clarão ofuscante...\nDe preferência, dez!",
        "Оставь то, что слепит\nяркой вспышкой...\nЖелательно штук десять!",
        "Zostaw coś, co oślepia\nbłyskiem...\nNajlepiej dziesięć sztuk!",
        "ﻲﻤﻌﻴﻓ ﺾﻣﻮﻳ ﺎﺌﻴﺷ ﻙﺮﺗﺍ\n!ﺓﺮﺸﻋ ﻞﻀﻔﻳ ...ﻥﻮﻴﻌﻟﺍ",
        "留下能发出刺眼闪光的东西……\n最好有十个！"}},
    {0x1392, {
        "Deixe dez explosões\nrevigorantes!",
        "Оставь мне десять\nбодрящих взрывов!",
        "Zostaw mi dziesięć\norzeźwiających wybuchów!",
        "ﺕﺍﺭﺎﺠﻔﻧﺍ ﺓﺮﺸﻋ ﻲﻟ ﻙﺮﺗﺍ\n!ﺔﺸﻌﻨﻣ",
        "留下十声痛快的爆炸！"}},
    {0x1395, {
        "Deixe algo rico em cálcio!",
        "Оставь мне что-нибудь\nбогатое кальцием!",
        "Zostaw coś bogatego\nw wapń!",
        "ﺎﻴﻨﻏ ﺎﺌﻴﺷ ﻲﻟ ﻙﺮﺗﺍ\n!ﻡﻮﻴﺴﻟﺎﻜﻟﺎﺑ",
        "留下富含钙的东西！"}},
    // Inn and notebook
    {0x28a9, {
        "Tem uma reserva?\nQue bom...",
        "У вас забронирован номер?\nКак хорошо...",
        "Ma pan rezerwację?\nTo dobrze...",
        "...ﺪﻴﺟ ﺍﺬﻫ ؟ﺰﺠﺣ ﻚﻳﺪﻟ",
        "您有预约？那就好……"}},
    {0x28aa, {
        "É {name}?\nUm momento, por favor.",
        "Вы {name}?\nОдну минуту.",
        "Pan {name}?\nChwileczkę, proszę.",
        "؟{name} ﺖﻧﺃ ﻞﻫ\n.ﻚﻠﻀﻓ ﻦﻣ ﺔﻈﺤﻟ",
        "您是{name}？请稍等。"}},
    {0x28ab, {
        "{name}, sua chegada\nestava prevista para hoje\nà tarde.\f",
        "{name}, мы ждали вас\nсегодня после полудня.\f",
        "Panie {name}, czekaliśmy\nna pana po południu.\f",
        "ﻚﻟﻮﺻﻭ ﺮﻈﺘﻨﻧ ﺎﻨﻛ ،{name}\n.ﺮﻬﻈﻟﺍ ﺪﻌﺑ\f",
        "{name}，您预约的是\n今天下午入住。\f"}},
    {0x50dd, {
        "Um hóspede chamado\n{name} ficou na pousada.",
        "В гостинице жил гость\nпо имени {name}.",
        "W gospodzie nocował\ngość o imieniu {name}.",
        "ﻒﻴﺿ ﻝﺰﻨﻟﺍ ﻲﻓ ﻝﺰﻧ\n.{name} ﻪﻤﺳﺍ",
        "有位叫{name}的客人\n住在旅馆。"}},
    {0x51b3, {
        "A pousada lotou! Um hóspede\nchega na tarde do primeiro dia.",
        "Мест нет! В первый день\nпосле полудня в гостиницу\nприедет гость.",
        "Brak wolnych pokoi!\nPierwszego dnia po południu\nprzyjedzie gość.",
        "ﻒﻴﺿ ﻞﺼﻴﺳ !ﺊﻠﺘﻤﻣ ﻝﺰﻨﻟﺍ\n.ﻝﻭﻷﺍ ﻡﻮﻴﻟﺍ ﺮﻬﻇ ﺪﻌﺑ",
        "旅馆客满了！\n第一天下午有客人要来。"}},
    {0x5209, {
        "Ouvi dizer que um hóspede\nda [pousada] tem o mesmo\nnome que você!",
        "Говорят, в [гостинице] живёт\nтвой тёзка! Вот это да!",
        "Podobno w [gospodzie] jest\ngość, który ma tak samo\nna imię jak ty!",
        "[ﻝﺰﻨﻟﺍ] ﻲﻓ ﺎﻔﻴﺿ ﻥﺃ ﺖﻌﻤﺳ\n!ﻚﻤﺳﺍ ﺲﻔﻧ ﻞﻤﺤﻳ",
        "听说[旅馆]里有位客人\n和你同名！"}},
    // Swapped rewards
    {0x5189, {
        "Acertou 20 ou mais alvos\nno passeio da Koume e ganhou\num [Pedaço de Coração]!",
        "За 20 и более попаданий\nв тире Коумэ ты получил\n[частицу сердца]!",
        "Za co najmniej 20 trafień\nu Koume zdobyłeś\n[fragment serca]!",
        "ﻊﻣ ﺮﺜﻛﺃ ﻭﺃ ﺎﻓﺪﻫ 20 ﺖﺒﺻﺃ\n![ﺐﻠﻗ ﺔﻌﻄﻘﺑ] ﺕﺰﻓﻭ ﻲﻣﻮﻛ",
        "在小梅的游船上射中至少\n20个靶子，获得了[心之碎片]！"}},
    {0x51a8, {
        "No último dia, derrotou\num Grande Poe no Cemitério\nde Ikana e ganhou um\n[frasco vazio]!",
        "В последний день ты победил\nБольшого По на кладбище\nИканы и получил\n[пустую бутылку]!",
        "Ostatniego dnia pokonałeś\nWielkiego Poe na cmentarzu\nIkany i zdobyłeś\n[pustą butelkę]!",
        "ﺖﻣﺰﻫ ﺮﻴﺧﻷﺍ ﻡﻮﻴﻟﺍ ﻲﻓ\nﺓﺮﺒﻘﻣ ﻲﻓ ﺮﻴﺒﻜﻟﺍ ﺢﺒﺸﻟﺍ\n![ﺔﻏﺭﺎﻓ ﺔﺟﺎﺟﺯ] ﺖﻠﻧﻭ ﺎﻧﺎﻜﻳﺇ",
        "最后一天，你在伊卡纳墓地\n打败了大幽灵，\n获得了[空瓶子]！"}},
};

constexpr std::string_view Text(U32 id, FanText::Language language) {
    if (language > FanText::Off && language < FanText::Count)
        for (const auto& line : Lines)
            if (line.id == id)
                return line.translations[language - 1];
    return {};
}

inline Bytes Note(U32 id, FanText::Language language) {
    auto bytes = ClassicBombers::Dialogue::Encode({id, Text(id, language)});
    if (bytes.size() < 10)
        return {};
    // Notebook entries end directly after the aligned escape.
    bytes.resize(bytes.size() - 8);
    bytes.insert(bytes.end(), {0, 0});
    return bytes;
}
// Only used on the validated session copy. Keep its size and all other row
// offsets stable for runtime variants and save-dependent reward edits.
inline bool OwlQuestion(Bytes& data, U32 slot, FanText::Language language) {
    using namespace ResourceBytes;
    constexpr U32 id = 0xbfa;
    if (data.size() < 16 || Read(data, 0) != 0x47534d47 || Read(data, 12) != slot ||
        Read(data, 8) > (data.size() - 16) / 20 || Text(id, language).empty())
        return false;
    const auto end = 16 + 20 * Read(data, 8);
    for (U32 row = 16; row < end; row += 20) {
        if (Read(data, row, 2) != id)
            continue;
        const auto offset = Read(data, row + 12), size = Read(data, row + 16);
        if (offset < end || offset > data.size() || size > data.size() - offset)
            return false;
        const auto length = MessageSize(data, offset, size);
        const auto text = ClassicBombers::Dialogue::Encode({id, Text(id, language)});
        if (length < 10 || Read(data, offset + length - 8) != 0x1002b ||
            Read(data, offset + length - 4) != 0x7f || text.empty() || text.size() > size)
            return false;
        std::copy(text.begin(), text.end(), data.begin() + offset);
        Put(data, row + 16, text.size());
        return true;
    }
    return false;
}
} // namespace MM3D::ClassicFan
