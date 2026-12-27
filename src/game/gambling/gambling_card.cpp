#include "game/gambling/gambling_card.h"

namespace ddd {

Ref<GamblingCard> GamblingCard::make(Int card_value, Int card_pip_color) {
    Ref<GamblingCard> card = ddd::make<GamblingCard>();
    card->value = card_value;
    card->pip_color = card_pip_color;
    return card;
}

static const ClassBinder<GamblingCard> binder_GamblingCard("GamblingCard", "res://scripts/gambling/gambling_card.gd", [](ClassInfo& c) {
    c.field("value", &GamblingCard::value);
    c.field("pip_color", &GamblingCard::pip_color);
    c.field("face_up", &GamblingCard::face_up);
});

}  // namespace ddd
