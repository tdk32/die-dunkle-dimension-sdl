// Uebersetzt aus scripts/gambling/gambling_card.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Eine ausgeteilte Karte des Spiels "TEUFEL" (ddd.twnj.prg Z. 5000-5090).
//
// Das Original kennt kein Kartendeck: Z. 5030 wuerfelt fuer jede Karte neu
// (`L=INT(7*RND(TI)+1)`), ein Wert kann also beliebig oft vorkommen. Und
// Z. 5040 wuerfelt zusaetzlich die Farbe des Symbols in der Kartenmitte --
// die hat keinerlei Bedeutung fuer das Spiel, gehoert aber zur Karte und
// nicht zur Darstellung, weil sie einmal gezogen und danach nicht mehr
// veraendert wird.
class GamblingCard : public RefCounted {
    DDD_CLASS(GamblingCard, RefCounted)
public:
    // Z. 5030: 1..7.
    Int value = 0;
    // Index in GamblingCardGameService.PIP_COLOR_INDICES (0..7), NICHT die
    // C64-Farbe selbst -- welche Farbe dahinter steht, sagt das Manifest
    // data/cities/gambling_cards.json.
    Int pip_color = 0;
    // False, solange nur die Rueckseite liegt (Z. 5000-5020); Z. 5040/5050
    // decken auf.
    bool face_up = false;

    static Ref<GamblingCard> make(Int card_value, Int card_pip_color);
};

}  // namespace ddd
