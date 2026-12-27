#include "game/gambling/gambling_card_game_service.h"

#include "game/gambling/gambling_card.h"

namespace ddd {

GamblingCardGameService::GamblingCardGameService() {
    rng = make<RandomNumberGenerator>();
}

const TypedArray<Int>& GamblingCardGameService::PIP_COLOR_INDICES() {
    static const TypedArray<Int> value = array_of<Int>({3, 4, 5, 7, 8, 10, 13, 14});
    return value;
}

void GamblingCardGameService::_init() {
    rng->randomize();
}

// Z. 5030/5040: eine frisch gewuerfelte Karte.
Ref<GamblingCard> GamblingCardGameService::draw_card() {
    Int value = rng->randi_range(MIN_CARD_VALUE, MAX_CARD_VALUE);
    Int pip_color = rng->randi_range(0, PIP_COLOR_INDICES().size() - 1);
    return GamblingCard::make(value, pip_color);
}

// Z. 5050 `P=P+L`.
Int GamblingCardGameService::total(Array cards) {
    Int sum = 0;
    for (Variant card : cards) {
        sum += cast<GamblingCard>(card)->value;
    }
    return sum;
}

// Z. 4170-4190, in genau dieser Reihenfolge geprueft: ueberkauft schlaegt
// TEUFEL schlaegt "genau 13 oder Kartenlimit".
Int GamblingCardGameService::player_status(Array cards) {
    Int score = total(cards);
    if (score > TARGET_SCORE) {
        return PlayerStatus::BUST;
    }
    if (score == TARGET_SCORE && cards.size() == INITIAL_CARD_COUNT) {
        return PlayerStatus::TEUFEL;
    }
    if (score == TARGET_SCORE || cards.size() >= MAX_CARD_COUNT) {
        return PlayerStatus::STAND;
    }
    return PlayerStatus::CHOICE;
}

// Z. 4320 `IFP<NANDK<6`: der Croupier zieht, bis er den Spieler ueberholt
// hat -- keine feste Grenze wie beim Black Jack.
bool GamblingCardGameService::dealer_draws_again(Array dealer_cards, Int player_score) {
    if (total(dealer_cards) > TARGET_SCORE) {
        return false;
    }
    return total(dealer_cards) < player_score && dealer_cards.size() < MAX_CARD_COUNT;
}

// Z. 4310/4330. Ueberkauft der Croupier, gewinnt der Spieler; sonst
// gewinnt der Spieler nur bei ECHT hoeherer Punktzahl -- Gleichstand geht
// an den Croupier (Z. 4031: "BEI EINEM GLEICHSTAND GEWINNE ICH").
Int GamblingCardGameService::dealer_outcome(Array dealer_cards, Int player_score) {
    if (total(dealer_cards) > TARGET_SCORE) {
        return Outcome::WON;
    }
    return total(dealer_cards) < player_score ? Outcome::WON : Outcome::LOST;
}

// Z. 4128/4129: Mindesteinsatz fuenf, Hoechsteinsatz das vorhandene Gold.
// Zwei getrennte Ablehnungsgruende, weil das Original zwei verschiedene
// Meldungen dafuer hat.
bool GamblingCardGameService::bet_is_too_small(Int bet) {
    return bet < MIN_BET;
}

bool GamblingCardGameService::bet_is_unaffordable(Int bet, Int gold) {
    return bet > gold;
}

static const ClassBinder<GamblingCardGameService> binder_GamblingCardGameService(
    "GamblingCardGameService", "res://scripts/gambling/gambling_card_game_service.gd",
    [](ClassInfo& c) { c.field("rng", &GamblingCardGameService::rng); });

}  // namespace ddd
