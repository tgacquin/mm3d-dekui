// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "mm3d/region.h"
#include <array>
#include <string>
#include <string_view>
namespace MM3D::PromptText {
struct Entry {std::string_view english,french,spanish,german,italian;};
inline constexpr std::array Entries{
    Entry{"Change tab","Changer d'onglet","Cambiar pestaña","Reiter wechseln","Cambia scheda"},
    Entry{"Confirm","Confirmer","Confirmar","Bestätigen","Conferma"},
    Entry{"Select","Choisir","Elegir","Wählen","Seleziona"},
    Entry{"Choose","Choisir","Elegir","Wählen","Scegli"}, Entry{"Return","Retour","Volver","Zurück","Indietro"},
    Entry{"Equip to I","Assigner I","Asignar a I","I zuweisen","Assegna a I"}, Entry{"Equip to II","Assigner II","Asignar a II","II zuweisen","Assegna a II"},
    Entry{"Items","Inventaire","Inventario","Inventar","Strumenti"}, Entry{"Map","Carte","Mapa","Karte","Mappa"},
    Entry{"Zoom in","Zoom +","Acercar","Heranzoomen","Zoom +"}, Entry{"Zoom out","Zoom -","Alejar","Wegzoomen","Zoom -"},
    Entry{"View schedule","Voir horaires","Ver horarios","Zeitplan ansehen","Vedi programmi"}, Entry{"View events","Voir l'historique","Ver eventos","Fälle ansehen","Vedi eventi"},
    Entry{"View map","Carte","Mapa","Karte ansehen","Vedi mappa"}, Entry{"Set alarm","Alarme","Alarma","Wecker stellen","Imposta sveglia"},
    Entry{"Schedule details","Détails horaires","Detalles horario","Zeitplandetails","Dettagli programma"},
    Entry{"Event details","Détails","Detalles suceso","Falldetails","Dettagli evento"},
    Entry{"Songs","Chants","Canciones","Lieder","Canzoni"}, Entry{"Cancel","Annuler","Cancelar","Abbrechen","Annulla"},
    Entry{"Move map","Déplacer la carte","Mover mapa","Karte bewegen","Sposta mappa"},
    Entry{"Back","Retour","Volver","Zurück","Indietro"}, Entry{"Move cursor","Déplacer","Mover cursor","Cursor bewegen","Sposta cursore"},
};
inline constexpr std::string_view Translate(unsigned language,const Entry& e) {
    switch (language) {
    case 4: return e.french;
    case 8: return e.spanish;
    case 0x20: return e.german;
    case 0x100: return e.italian;
    default: return e.english;
    }
}
inline std::string_view Translate(unsigned language,std::string_view english) {
    for(const auto& e:Entries)if(e.english==english)return Translate(language,e);
    return english;
}
// Read the active message archive, not a requested language awaiting restart.
template<class M> unsigned Language(M& m) {
    const auto base=m.Read(0x6b373c);
    if(!base||*base<0x100000||*base>0x3fffffef||m.Read(*base)!=0x47534d47||m.Read(*base+4)!=1)return 2;
    return Region::TextLanguage(m.Read(*base+12).value_or(2));
}
template<class M> std::string_view Get(M& m,std::string_view english) {return Translate(Language(m),english);}
// Prompt literals are UTF-8; font lookup takes Unicode code points.
inline std::u32string Codes(std::string_view text) {
    std::u32string out;
    for(size_t i=0;i<text.size();) {
        unsigned c=static_cast<unsigned char>(text[i++]),n=0,min=0;
        if(c<0x80){}else if((c&0xe0)==0xc0){c&=31;n=1;min=0x80;}
        else if((c&0xf0)==0xe0){c&=15;n=2;min=0x800;}
        else if((c&0xf8)==0xf0){c&=7;n=3;min=0x10000;}else return {};
        if(i+n>text.size())return {};
        while(n--) {unsigned b=static_cast<unsigned char>(text[i++]);if((b&0xc0)!=0x80)return {};c=(c<<6)|(b&63);}
        if(c<min||c>0x10ffff||(c>=0xd800&&c<=0xdfff))return {};
        out.push_back(c);
    }
    return out;
}
}
