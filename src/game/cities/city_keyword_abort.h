// Uebersetzt aus scripts/cities/city_keyword_abort.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Zufaelliger Gespraechsabbruch nach einem eingegebenen Schluesselwort.
//
// Original `ddd.twnd.prg` Zeile 400 -- wortgleich in allen Stadt-, Schloss-
// und Ordenstreibern (`twnc`, `twne`-`twnj`, `twnk`, `twnl`) und als Zeile
// 410 in der Druidenhuette:
//
// ```basic
// 400 GOSUB900:IFRND(TI)<.05THENPRINT" {HOME}":GOTO880
// ```
//
// `GOSUB900` ist die Vierbuchstaben-Eingabe; kehrt sie zurueck, wuerfelt das
// Original **einmal**. Bei einem Treffer wird das gerade eingegebene Wort
// verworfen (statt der Wortergaenzung erscheint nur ein Leerzeichen) und der
// NPC verabschiedet sich -- Zeile 880 ist dasselbe Ziel, das auch das
// regulaere Schluesselwort "WIED" ansteuert (Zeile 420).
//
// **`GOSUB900` kehrt auf zwei Wegen zurueck** -- nach vier Buchstaben
// (Z. 930) und nach einem RETURN auf leerer Zeile (Z. 910). Fuer den
// zweiten gilt derselbe Wurf; siehe should_abort_on_farewell().
//
// Der Wurf gehoert damit **zwischen** Eingabe und Auswertung und nicht in die
// einzelnen Gespraechsklassen: er gilt fuer jeden ansprechbaren NPC gleich,
// unabhaengig davon, ob dahinter ein Haendler, Heiler, Trainer, Wirt, Koenig
// oder ein reiner Schluesselwort-NPC steckt.
//
// `chance` ist bewusst oeffentlich, damit Tests den Zufall abschalten koennen
// (siehe CityController.get_keyword_abort()).
class CityKeywordAbort : public RefCounted {
    DDD_CLASS(CityKeywordAbort, RefCounted)
public:
    static constexpr double DEFAULT_CHANCE = 0.05;
    // Laenge eines vollstaendigen Schluesselworts (Original Zeile 930: `IFZ=4`).
    static constexpr Int KEYWORD_LENGTH = 4;

    double chance = DEFAULT_CHANCE;
    Ref<RandomNumberGenerator> rng;

    void _init(Ref<RandomNumberGenerator> p_rng = nullptr);
    bool should_abort(Int buffer_length);
    bool should_abort_on_farewell(bool can_say_farewell);
};

}  // namespace ddd
