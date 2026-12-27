#include "game/old_sailors/sextant_purchase_service.h"

#include "game/character/character_data.h"
#include "game/quests/game_flag_state.h"

namespace ddd {

// Z. 1131: `Z=420-CHR*10`. Kein Deckel und keine Untergrenze im Original --
// bewusst nicht bei 0 abgefangen, siehe
// docs/old_sailor_sextant_purchase_analysis.md Abschnitt 9.
Int SextantPurchaseService::sextant_price(Ref<CharacterData> character, String data_file_path) {
    if (character == nullptr) {
        return 0;
    }
    Int base = OldSailorCatalog::sextant_price_base_gold(data_file_path);
    Int per_point = OldSailorCatalog::sextant_price_gold_per_charisma(data_file_path);
    return base - character->charisma * per_point;
}

bool SextantPurchaseService::has_sextant(Ref<GameFlagState> flag_state, String data_file_path) {
    if (flag_state == nullptr) {
        return false;
    }
    return truthy(flag_state->get_value(OldSailorCatalog::sextant_flag_id(data_file_path)));
}

// Z. 1123: `Z=2:GOSUB9000`. Setzt kein Flag, veraendert nur das Gold.
Ref<SextantPurchaseService::Result> SextantPurchaseService::buy_beer(
    Ref<CharacterData> character, Ref<GameFlagState> flag_state, String data_file_path) {
    Ref<SextantPurchaseService::Result> result = _pay(character, OldSailorCatalog::beer_price_gold(data_file_path));
    if (result->success) {
        result->already_owns_sextant = has_sextant(flag_state, data_file_path);
    }
    return result;
}

// Z. 1131-1132: bezahlen, dann `POKE49347,1`.
Ref<SextantPurchaseService::Result> SextantPurchaseService::buy_sextant(
    Ref<CharacterData> character, Ref<GameFlagState> flag_state, String data_file_path) {
    Ref<SextantPurchaseService::Result> result = _pay(character, sextant_price(character, data_file_path));
    if (!result->success) {
        return result;
    }
    result->already_owns_sextant = true;
    if (flag_state != nullptr) {
        flag_state->set_flag(OldSailorCatalog::sextant_flag_id(data_file_path), true);
    }
    return result;
}

// Die gemeinsame Bezahlroutine GOSUB9000 (Z. 9003-9004).
Ref<SextantPurchaseService::Result> SextantPurchaseService::_pay(Ref<CharacterData> character, Int price) {
    Ref<SextantPurchaseService::Result> result = make<SextantPurchaseService::Result>();
    result->price = price;
    if (character == nullptr) {
        result->blocked_reason = BLOCKED_INVALID;
        return result;
    }
    result->gold_before = character->gold;
    result->gold_after = character->gold;
    if (character->gold < price) {
        result->blocked_reason = BLOCKED_NOT_ENOUGH_GOLD;
        return result;
    }
    character->gold -= price;
    result->gold_after = character->gold;
    result->success = true;
    return result;
}

static const ClassBinder<SextantPurchaseService> binder_SextantPurchaseService(
    "SextantPurchaseService", "res://scripts/old_sailors/sextant_purchase_service.gd", [](ClassInfo&) {

    });

static const ClassBinder<SextantPurchaseService::Result> binder_SextantPurchaseService_Result(
    "SextantPurchaseService::Result", "", [](ClassInfo& c) {
        c.field("success", &SextantPurchaseService::Result::success);
        c.field("blocked_reason", &SextantPurchaseService::Result::blocked_reason);
        c.field("price", &SextantPurchaseService::Result::price);
        c.field("gold_before", &SextantPurchaseService::Result::gold_before);
        c.field("gold_after", &SextantPurchaseService::Result::gold_after);
    });

}  // namespace ddd
