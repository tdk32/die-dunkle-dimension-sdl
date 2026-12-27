// Uebersetzt aus scripts/dialogue/city_insult_filter.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Der Beleidigungsfilter des gemeinsamen Gespraechsrahmens (Z. 415/449).
//
// Original (ddd.twnd.prg, wortgleich in jedem Ortstreiber):
//
//     415 IFN$="FICK"ORN$="PISS"ORMID$(N$,2)="OTZ"ORN$="ARSC"ORN$="PORN"GOTO449
//     449 PRINT" ":GOSUB800:PRINT"DU BIST EIN":SYS5681:PRINT"ALTES FERKEL!%":GOTO400
//
// Die Pruefung steht VOR den uebrigen generischen Schluesselwoertern und
// gilt fuer **jeden** NPC -- Haendler, Koenig, Trainer, Heiler, Wirt,
// Kraeuterfrau und die Schluesselwort-NPCs gleichermassen. Deshalb liegt
// sie hier gemeinsam und nicht in den sieben Gespraechsklassen.
//
// Die Antwort ist eine gewoehnliche Rede (gelbe Sprecherkopfzeile,
// hellgruener Text) und fuehrt per `GOTO400` zurueck zum
// Schluesselwort-Prompt; das Gespraech endet nicht.
class CityInsultFilter : public RefCounted {
    DDD_CLASS(CityInsultFilter, RefCounted)
public:
    // Z. 415, erster Zweig: vollstaendige Wortgleichheit.
    static const TypedArray<String>& EXACT_WORDS();
    // Z. 415, `MID$(N$,2)="OTZ"`: die Zeichen 2-4 des getippten Wortes.
    inline static const String TAIL_MATCH = "OTZ"_s;
    // Z. 449.
    static const TypedArray<String>& LINES();

    static bool is_insult(String keyword);
};

}  // namespace ddd
