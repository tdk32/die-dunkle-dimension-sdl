#include "game/cities/city_keyword_abort.h"

namespace ddd {

void CityKeywordAbort::_init(Ref<RandomNumberGenerator> p_rng) {
    rng = p_rng != nullptr ? p_rng : make<RandomNumberGenerator>();
}

// `buffer_length` ist die Laenge der Eingabe VOR dem gerade gedrueckten
// Buchstaben. Gewuerfelt wird nur, wenn dieser Buchstabe das Wort
// vervollstaendigt -- waehrend der Eingabe selbst kennt das Original keinen
// Abbruch.
bool CityKeywordAbort::should_abort(Int buffer_length) {
    if (buffer_length != KEYWORD_LENGTH - 1) {
        return false;
    }
    return rng->randf() < chance;
}

// **Derselbe Wurf, der zweite Weg dorthin** (Abweichung Nr. 214.8.5).
//
// `GOSUB900` kehrt auf ZWEI Arten zurueck, und Zeile 400 wuerfelt danach
// ohne Ansehen des Weges:
//
// ```basic
// 910 GETU$:IFU$=CHR$(13)ANDZ=0THENN$="WIED":PRINTN$;:RETURN
// 930 PRINTU$"…";:N$=N$+U$:Z=Z+1:IFZ=4THENRETURN
// ```
//
// Der Port kannte bis 2026-09-04 nur den Weg ueber Z. 930. Trifft der Wurf
// nach einem Leer-RETURN, bleibt auf dem Schirm nur `WIED ` stehen: Z. 910
// hat das Wort schon gedruckt, Z. 400 haengt das Leerzeichen an, und die
// Wortergaenzung `ERSEHEN.` aus Z. 420 wird uebersprungen. Der Ausgang ist
// in beiden Faellen Z. 880 -- der Unterschied ist sichtbar, nicht
// folgenreich.
//
// Wortgleich in **zwoelf** Treibern (`twnb`-`twnl`, `twno`); in `twnb`
// heisst das Sprungziel 451 statt 880.
//
// `can_say_farewell` ist die Bedingung aus Z. 910 -- RETURN **und** leere
// Eingabe **und** die Schluesselwortabfrage laeuft ueberhaupt. Ohne sie
// wuerde ein Wurf verbraucht, wo das Original gar nicht bis Z. 400 kommt
// (etwa bei Mubraks Koordinateneingabe).
bool CityKeywordAbort::should_abort_on_farewell(bool can_say_farewell) {
    if (!can_say_farewell) {
        return false;
    }
    return rng->randf() < chance;
}

static const ClassBinder<CityKeywordAbort> binder_CityKeywordAbort(
    "CityKeywordAbort", "res://scripts/cities/city_keyword_abort.gd", [](ClassInfo& c) {
        c.field("chance", &CityKeywordAbort::chance);
        c.field("rng", &CityKeywordAbort::rng);
    });

}  // namespace ddd
