#include "game/herbalist/herbalist_service.h"

#include "game/character/character_data.h"
#include "game/herbalist/herbalist_catalog.h"

namespace ddd {

// `letter` ist der Auswahlbuchstabe A-D aus dem Dialog.
Ref<HerbalistService::Result> HerbalistService::buy(Ref<CharacterData> character, Ref<HerbalistData> herbalist, String letter) {
    Ref<HerbalistService::Result> result = make<HerbalistService::Result>();
    if (character == nullptr || herbalist == nullptr) {
        result->blocked_reason = BLOCKED_INVALID;
        return result;
    }
    Dictionary slot = _find_slot(herbalist, letter.to_upper());
    if (slot.is_empty() || to_int(slot.get("ingredient_id"_s, -1)) < 0) {
        result->blocked_reason = BLOCKED_UNKNOWN_SLOT;
        return result;
    }
    Int price = HerbalistCatalog::price_gold();
    if (character->gold < price) {
        result->blocked_reason = BLOCKED_NOT_ENOUGH_GOLD;
        result->gold_after = character->gold;
        return result;
    }
    Int ingredient_id = to_int(slot["ingredient_id"_s]);
    Int quantity = to_int(slot["quantity"_s]);
    Int maximum = HerbalistCatalog::maximum_quantity();
    Int before = character->get_ingredient_quantity(ingredient_id);
    // Original Z. 2122: `J=PEEK(49336+K)+ZZ : IFJ>99THENJ=99` -- der Deckel
    // kappt die Menge, das Gold wird trotzdem faellig.
    Int after = mini(before + quantity, maximum);
    character->set_ingredient_quantity(ingredient_id, after);
    character->gold -= price;
    result->success = true;
    result->ingredient_id = ingredient_id;
    result->quantity_added = after - before;
    result->quantity_after = after;
    result->gold_after = character->gold;
    return result;
}

Dictionary HerbalistService::_find_slot(Ref<HerbalistData> herbalist, String letter) {
    for (Dictionary slot : HerbalistCatalog::offer_slots(herbalist)) {
        if (to_string(slot.get("letter"_s, ""_s)) == letter) {
            return slot;
        }
    }
    return Dictionary();
}

static const ClassBinder<HerbalistService> binder_HerbalistService(
    "HerbalistService", "res://scripts/herbalist/herbalist_service.gd", [](ClassInfo&) {

    });

static const ClassBinder<HerbalistService::Result> binder_HerbalistService_Result("HerbalistService::Result", "", [](ClassInfo& c) {
    c.field("success", &HerbalistService::Result::success);
    c.field("blocked_reason", &HerbalistService::Result::blocked_reason);
    c.field("ingredient_id", &HerbalistService::Result::ingredient_id);
    c.field("gold_after", &HerbalistService::Result::gold_after);
});

}  // namespace ddd
