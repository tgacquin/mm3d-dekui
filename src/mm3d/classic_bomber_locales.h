// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <cstdint>
#include <string_view>
#include "mm3d/region.h"

namespace MM3D::ClassicBombers::Dialogue {
// Adaptations of the US script for lines absent from the local 3DS archive.
// The English table supplies the message endings and shared MM3D sources.
struct Translation {
    unsigned id;
    std::string_view text;
};

inline constexpr Translation French[]{
    {0x710, "{voice3}Bravo !\nTu t'appelles comment ?\f"
            "{pause}[{name}], hein ?\f"
            "Skull Kid fait que des\nbêtises ces temps-ci.\nIl a même enfreint nos règles !\f"
            "Alors je le vire ! À sa place,\n[{name}] rejoint\n"
            "les [Bombers] ! Vous êtes\nd'accord, les gars ?"},
    {0x711, "Ouais !"},
    {0x715, "Voilà le [journal des Bombers] !\nToutes nos règles sont là.\nLis-les bien !"},
    {0x717, "{voice3}Bon, je vais te donner notre\n[code secret]. T'es prêt ?"},
    {0x718, "{voice1}Le code, c'est\n[{code}] !\nNote-le !"},
    {0x72f, "Hé ! T'as pas passé mon test !\nComment tu connais mon\n[code secret] ?"},
    {0x730, "Hé, dis donc ! D'où tu connais\nnotre [code secret] ?"},
    {0x731, "Y a que les Bombers qui savent\nce [code] ! Qui te l'a donné ?"},
    {0x732, "Écoute un peu !"},
    {0x733, "{pause}{voice3}T'es plutôt doué !\f"
            "T'as trouvé un [code] qu'on\nétait les seuls à connaître !\nÇa alors ! Tu me plais, toi !"},
    {0x734, "Comment tu t'appelles ?\f"
            "{pause}{name}, hein ?\nBon... Skull Kid a enfreint nos\nrègles. Il fait que des bêtises...\f"
            "Alors [{name}] va le\nremplacer chez les [Bombers] !"},
    {0x735, "Dis à Skull Kid qu'il est viré,\nTaya ! Il est vraiment odieux\nces temps-ci !"},
    {0x73d, "T'as quel âge ? T'es pas d'ici,\nhein ? Pourquoi tu t'habilles\ncomme ça ? Hein ? Pourquoi ?\f"
            "T'as des soucis ? Hein ?\nRaconte tout aux Bombers !\nAllez, dis-nous !"},
    {0x753, "{voice3}C'est toi qui viens de faire\néclater ce ballon ? Ouah !"},
    {0x754, "Tu sais quoi ? Je veux bien\nte prendre dans ma bande,\nles [Bombers] !"},
    {0x755, "Mais pour devenir un [Bomber],\nil faut passer un test.\nAllez, essaie !"},
    {0x757, "Si tu nous trouves tous les\n[cinq] avant [demain matin], je te\n"
            "donne le code secret. Prêt ?"},
    {0x758, "{voice0}Alors, quoi ? Tu fais le malin\navec ta drôle de tenue, mais\n"
            "t'as rien d'extraordinaire !"},
    {0x759, "Quoi ?! Tu veux pas faire\npartie des [Bombers] ?"},
};

inline constexpr Translation Spanish[]{
    {0x710, "{voice3}¡Lo lograste!\n¿Cómo te llamas, amigo?\f"
            "{pause}¿[{name}], eh?\f"
            "Últimamente Skull Kid no hace\nmás que portarse mal. ¡Hasta\nse ha saltado las reglas!\f"
            "¡Está fuera! Desde hoy,\n[{name}] será un\n[Bomber]. ¿De acuerdo, chicos?"},
    {0x711, "¡Sí!"},
    {0x715, "Este es el [cuaderno de los\nBomber]. Aquí están nuestras\nreglas. ¡Léelas bien!"},
    {0x717, "{voice3}Bueno, voy a enseñarte\nnuestro [código secreto]. ¿Listo?"},
    {0x718, "{voice1}El código es\n¡[{code}]!\n¡Apúntalo!"},
    {0x72f, "¡Oye! Si no has pasado\nmi prueba, ¿cómo sabes\nmi [código secreto]?"},
    {0x730, "¡Oye, amigo! ¿Cómo sabes\nnuestro [código secreto]?"},
    {0x731, "¡Solo los Bomber conocen ese\n[código]! ¿Cómo lo sabes tú?"},
    {0x732, "¡Escucha, amigo!"},
    {0x733, "{pause}{voice3}¡Qué listo eres!\f¡Has descubierto un [código] que\nsolo sabíamos nosotros!\n"
            "¡Me caes bien!"},
    {0x734, "¿Cómo te llamas, amigo?\f"
            "{pause}¿{name}, eh?\nBueno... Skull Kid se ha saltado\n"
            "las reglas y no para de hacer\ntrastadas...\f"
            "¡Así que [{name}] va a\nocupar su lugar en los [Bomber]!"},
    {0x735, "¡Taya, dile a Skull Kid que está\nfuera del grupo! ¡Últimamente\nse porta fatal!"},
    {0x73d, "¿Cuántos años tienes?\nNo eres de aquí, ¿verdad?\n¿Por qué vas vestido\nasí? ¿Eh? ¿Por qué?\f"
            "¿Tienes algún problema? ¿Sí?\n¡Cuéntaselo a los Bomber!\n¡Venga, cuéntanoslo!"},
    {0x753, "{voice3}¿Has sido tú quien ha hecho\nestallar ese globo? ¡Hala!"},
    {0x754, "¡Por ser tú, voy a dejarte\nentrar en nuestra\npandilla, los [Bomber]!"},
    {0x755, "Pero para ser un\n[Bomber] hay que pasar\nuna prueba. ¡Inténtalo!"},
    {0x757, "Si nos encuentras a los [cinco]\nantes de que [amanezca], te\ndaré el código secreto. ¿Listo?"},
    {0x758, "{voice0}¿Qué te pasa? Con esa ropa te\ncrees muy especial, ¡pero no\neres para tanto!"},
    {0x759, "¿Cómo? ¿Qué dices? ¿No\nquieres ser de los [Bomber]?"},
};

inline constexpr Translation German[]{
    {0x710, "{voice3}Geschafft!\nWie heißt du, Kumpel?\f"
            "{pause}[{name}], ja?\f"
            "Horror Kid macht nur\nnoch Ärger. Er hat sogar\nunsere Regeln gebrochen!\f"
            "Also fliegt er raus! Ab heute ist\n[{name}] ein [Bomber]!\nEinverstanden, Jungs?"},
    {0x711, "Klar!"},
    {0x715, "Das ist das\n[Notizbuch der Bomber].\nDa stehen unsere Regeln drin.\nLies sie dir gut durch!"},
    {0x717, "{voice3}Also gut. Jetzt verrate ich dir\nunseren [Geheimcode]. Bereit?"},
    {0x718, "{voice1}Der Code lautet\n[{code}]!\nSchreib ihn auf!"},
    {0x72f, "He! Du hast meinen Test gar\nnicht bestanden! Woher kennst\ndu meinen [Geheimcode]?"},
    {0x730, "He, du! Woher kennst du\nunseren [Geheimcode]?"},
    {0x731, "Den [Code] kennen doch nur wir\nBomber! Woher hast du ihn?"},
    {0x732, "Hör mal, Kumpel!"},
    {0x733, "{pause}{voice3}Du hast echt was drauf!\f"
            "Du hast den [Code] geknackt,\nden nur wir kennen!\nAlle Achtung! Du gefällst mir!"},
    {0x734, "Wie heißt du denn?\f"
            "{pause}{name}, ja?\nAlso gut... Horror Kid hat\n"
            "unsere Regeln gebrochen und\nstellt nur noch Unsinn an...\f"
            "An seiner Stelle nehme\nich [{name}]\nbei den [Bombern] auf!"},
    {0x735, "Taya, sag Horror Kid, dass er\nraus ist! In letzter Zeit ist er\necht ein Ekel!"},
    {0x73d, "Wie alt bist du? Du bist nicht\nvon hier, oder? Warum ziehst\ndu dich so an? Na? Warum?\f"
            "Hast du Probleme? Na?\nDann sag es uns Bombern!\nLos, erzähl schon!"},
    {0x753, "{voice3}Hast du da oben den Ballon\nzum Platzen gebracht? Wow!"},
    {0x754, "Weißt du was? Dich würde\nich sogar in unsere Bande\naufnehmen, bei den [Bombern]!"},
    {0x755, "Aber wer [Bomber] werden will,\nmuss einen Test bestehen.\nLos, versuch's mal!"},
    {0x757, "Findest du uns alle [fünf] bis\n[morgen früh], verrate ich dir\nden Geheimcode. Bereit?"},
    {0x758, "{voice0}Was ist los? Du hältst dich wohl\n"
            "für toll in dem Aufzug. Dabei\nbist du gar nichts Besonderes!"},
    {0x759, "Was soll das denn?! Willst du\nkein [Bomber] werden?"},
};

inline constexpr Translation Italian[]{
    {0x710, "{voice3}Ce l'hai fatta!\nCome ti chiami, ragazzino?\f"
            "{pause}[{name}], eh?\f"
            "Skull Kid ha infranto le regole\ne ultimamente non fa altro che\ncombinare guai.\f"
            "Da oggi è fuori!\nAl suo posto prendo\n[{name}] nei [Bomber]!\nSiete d'accordo, ragazzi?"},
    {0x711, "Sì!"},
    {0x715, "Questo è il [taccuino dei\nBomber]! Ci sono scritte tutte\nle nostre regole. Leggile bene!"},
    {0x717, "{voice3}Bene, ora ti svelo il nostro\n[codice segreto]. Pronto?"},
    {0x718, "{voice1}Il codice è\n[{code}]!\nScrivitelo!"},
    {0x72f, "Ehi, tu! Non hai superato la mia\nprova! Come fai a conoscere\nil mio [codice segreto]?"},
    {0x730, "Ehi, tu! Come fai a sapere\nil nostro [codice segreto]?"},
    {0x731, "Solo noi Bomber\nconosciamo quel [codice]!\nTu come l'hai scoperto?"},
    {0x732, "Senti un po'!"},
    {0x733, "{pause}{voice3}Ci sai fare, eh!\fHai scoperto un [codice] che\n"
            "sapevamo solo noi! Mica male!\nMi sei simpatico!"},
    {0x734, "Come ti chiami, ragazzino?\f{pause}{name}, eh?\nBeh... Skull Kid ha infranto le\n"
            "regole e non fa che combinare\nguai...\f"
            "Ho deciso! Al suo posto entra\n[{name}] nei [Bomber]!"},
    {0x735, "Taya, di' a Skull Kid che\nè fuori! Ultimamente si\ncomporta proprio da cretino!"},
    {0x73d, "Quanti anni hai? Non sei di qui,\nvero? Perché ti vesti così?\nEh? Perché?\f"
            "Hai qualche problema? Eh?\nSe ce l'hai, dillo a noi Bomber!\nDai, racconta!"},
    {0x753, "{voice3}Sei stato tu a far scoppiare\nquel palloncino lassù? Wow!"},
    {0x754, "Sai che ti dico? Per te faccio\nun'eccezione! Ti prendo nella\nnostra banda, i [Bomber]!"},
    {0x755, "Per diventare un [Bomber],\nperò, devi superare\nuna prova. Dai, provaci!"},
    {0x757, "Se ci trovi tutti e [cinque] prima\ndi [domattina], ti svelo il codice\nsegreto. Sei pronto?"},
    {0x758, "{voice0}Che c'è? Con quei vestiti\nti credi chissà chi, ma non\nsei niente di speciale!"},
    {0x759, "Cosa?! Come sarebbe a dire?\nNon vuoi entrare nei [Bomber]?"},
};

inline constexpr Translation Japanese[]{
    {0x710, "{voice3}やったな！\n兄ちゃん　名前は？\f{pause}[{name}]　か！\f"
            "スタルキッドのヤツ　おきてを\nやぶって　このごろ　わるいこと\nばっかりしてるからな…\f"
            "今日から　アイツはクビだ！\n[{name}]を　[ボンバーズ]に\n入れるぞ！　みんな　いいな？"},
    {0x711, "おう！"},
    {0x715, "これが　[ボンバーズ団員手帳]だ！\nオレたちの　おきてが書いてある。\nよく　読んどけよ！"},
    {0x717, "{voice3}よーし　それじゃ　オレたちの\n[ヒミツの暗号]を　教えるぞ！\nいいか？"},
    {0x718, "{voice1}暗号は　[{code}]だ！\nメモしとけよ！"},
    {0x72f, "おい　兄ちゃん！　オレのテストに\n合格してないのに　なんで\n[ヒミツの暗号]を　知ってるんだ？"},
    {0x730, "おい　兄ちゃん！　なんで\nオレたちの　[ヒミツの暗号]を\n知ってるんだ？"},
    {0x731, "あの[暗号]は　ボンバーズしか\n知らないはずだぞ！\nなんで　知ってるんだよ？"},
    {0x732, "なあ　兄ちゃん！"},
    {0x733, "{pause}{voice3}なかなか　やるじゃん！\fオレたちしか　知らない[暗号]を\nといちまうなんて　すごいぜ！\n気に入った！"},
    {0x734, "兄ちゃん　名前は？\f{pause}{name}　か…\nスタルキッドは　おきてをやぶって\nわるいことばっかり　してるからな…\f"
            "アイツのかわりに　[{name}]を\n[ボンバーズ]の　新しい団員にする！"},
    {0x735, "チャット！　スタルキッドに\nおまえはクビだって　言っとけよ！\nこのごろ　アイツ　ひどいんだ！"},
    {0x73d, "キミ　いくつ？　このへんの子じゃ\nないよね？　なんでそんなカッコ\nしてるの？　ねえ　なんで？\f"
            "こまってること　ない？　ある？\nあったら　オレたちボンバーズに\n言ってよ！　ねえ！"},
    {0x753, "{voice3}あのフーセンを　わったのは\n兄ちゃんか？　すげえ！"},
    {0x754, "兄ちゃんなら　とくべつに\nオレたち　[ボンバーズ]の\nなかまに　してやってもいいぜ！"},
    {0x755, "でも　[ボンバーズ]に入るには\nテストがあるんだ。\nどうだ？　やってみろよ！"},
    {0x757, "[明日の朝]までに　オレたち[５人]を\nみつけたら　ヒミツの暗号を\n教えてやるよ！　いいな？"},
    {0x758, "{voice0}なんだよ　兄ちゃん！\nカッコばっかり　つけちゃって\nたいしたことねーな！"},
    {0x759, "なんだよ！？　[ボンバーズ]に\n入りたくないのかよ？"},
};

inline std::string_view LocalText(unsigned language, unsigned id) {
    if (language == 4 && id == 0x715)
        return "Voilà le [carnet des Bombers] !\nToutes nos règles sont là.\nLis-les bien !";
    const auto find = [id](const auto& lines) -> std::string_view {
        for (const auto& line : lines)
            if (line.id == id)
                return line.text;
        return {};
    };
    switch (Region::TextLanguage(language)) {
    case 1: return find(Japanese);
    case 4: return find(French);
    case 8: return find(Spanish);
    case 32: return find(German);
    case 256: return find(Italian);
    default: return {};
    }
}
} // namespace MM3D::ClassicBombers::Dialogue
