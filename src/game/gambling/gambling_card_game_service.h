// Uebersetzt aus scripts/gambling/gambling_card_game_service.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class GamblingCard;

// Die Regeln des Kartenspiels "TEUFEL" im Kasino von Mubrak
// (ddd.twnj.prg Z. 4100-5090). Reine Logik: kein Text, keine Darstellung,
// kein Zugriff auf CharacterData -- siehe docs/gambling_card_game_analysis.md.
//
// Der Zufall steckt hinter `rng`, damit Tests feste Wuerfe vorgeben koennen.
class GamblingCardGameService : public RefCounted {
    DDD_CLASS(GamblingCardGameService, RefCounted)
public:
    // Z. 5030 `L=INT(7*RND(TI)+1)`: gleichverteilt 1..7, ohne Deck.
    static constexpr Int MIN_CARD_VALUE = 1;
    static constexpr Int MAX_CARD_VALUE = 7;
    // Z. 4019-4020: "DREIZEHN PUNKTE (EINEN SATAN)".
    static constexpr Int TARGET_SCORE = 13;
    // Z. 4160 `FORI=1TO2`.
    static constexpr Int INITIAL_CARD_COUNT = 2;
    // Z. 4190/4320 `K=6`: zwei Startkarten plus hoechstens vier ("BIS ZU VIER
    // DA-ZUBEKOMMEN", Z. 4018).
    static constexpr Int MAX_CARD_COUNT = 6;
    // Z. 4128 `IFE<5GOTO1012` und Z. 4122-4126 (genau zwei Ziffern).
    static constexpr Int MIN_BET = 5;
    static constexpr Int MAX_BET = 99;
    static constexpr Int BET_DIGIT_COUNT = 2;
    // Z. 5040: acht gleich wahrscheinliche Symbolfarben. Die Werte sind
    // C64-Farbindizes (siehe C64Palette); die Reihenfolge ist die des
    // MID$-Strings und damit die, auf die sich `GamblingCard.pip_color`
    // bezieht.
    static const TypedArray<Int>& PIP_COLOR_INDICES();
    // Was nach der letzten Karte des Spielers gilt (Z. 4170-4190).
    // `BUST`   -- ueber 13, sofort verloren (Z. 4170).
    // `TEUFEL` -- 13 aus genau zwei Karten, sofort gewonnen (Z. 4180).
    // `STAND`  -- genau 13 oder sechs Karten: der Croupier ist dran (Z. 4190).
    // `CHOICE` -- "NOCH EINE?" (Z. 4200).
    struct PlayerStatus {
        static constexpr Int BUST = 0;
        static constexpr Int TEUFEL = 1;
        static constexpr Int STAND = 2;
        static constexpr Int CHOICE = 3;
    };
    // Ausgang einer Runde. `PENDING` = laeuft noch.
    struct Outcome {
        static constexpr Int PENDING = 0;
        static constexpr Int WON = 1;
        static constexpr Int LOST = 2;
    };

    Ref<RandomNumberGenerator> rng;

    GamblingCardGameService();
    void _init();
    virtual Ref<GamblingCard> draw_card();
    static Int total(Array cards);
    static Int player_status(Array cards);
    static bool dealer_draws_again(Array dealer_cards, Int player_score);
    static Int dealer_outcome(Array dealer_cards, Int player_score);
    static bool bet_is_too_small(Int bet);
    static bool bet_is_unaffordable(Int bet, Int gold);
};

}  // namespace ddd
