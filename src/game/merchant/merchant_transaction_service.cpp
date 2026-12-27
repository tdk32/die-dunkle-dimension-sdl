#include "game/merchant/merchant_transaction_service.h"

#include "game/character/character_data.h"
#include "game/items/equipment_service.h"
#include "game/items/inventory_service.h"
#include "game/loot/gold_result.h"
#include "game/loot/gold_service.h"
#include "game/merchant/merchant_catalog.h"
#include "game/merchant/merchant_data.h"
#include "game/merchant/merchant_price_result.h"
#include "game/merchant/merchant_price_service.h"
#include "game/merchant/merchant_transaction_request.h"
#include "game/merchant/merchant_transaction_result.h"

namespace ddd {

Ref<MerchantTransactionResult> MerchantTransactionService::buy(Ref<CharacterData> character, Ref<MerchantTransactionRequest> request) {
    Ref<MerchantTransactionResult> result = _base_result(request);
    if (character == nullptr) {
        result->errors.append("Kein Charakter -- Kauf nicht moeglich."_s);
        return result;
    }
    Ref<MerchantData> merchant = MerchantCatalog::get_merchant(request->merchant_id);
    if (merchant == nullptr || !merchant->buy_enabled) {
        result->unknown_merchant = true;
        return result;
    }
    Ref<MerchantInventoryEntry> entry = MerchantCatalog::get_entry(request->merchant_id, request->category, request->catalog_index);
    if (entry == nullptr) {
        result->unsupported_item = true;
        return result;
    }
    if (_is_owned(character, request->category, request->catalog_index)) {
        result->item_already_owned = true;
        result->messages = array_of<String>({MESSAGE_ALREADY_OWNED});
        return result;
    }
    Ref<MerchantPriceResult> price = MerchantPriceService::calculate_buy_price(merchant, entry, character);
    result->unit_price = price->final_price;
    result->gold_before = character->gold;
    if (!GoldService::can_afford(character, price->final_price)) {
        result->insufficient_gold = true;
        result->messages = array_of<String>({MESSAGE_INSUFFICIENT_GOLD});
        result->gold_after = character->gold;
        return result;
    }
    // Itemuebernahme zuerst (Analyse Abschnitt 3: "kein Goldabzug, wenn
    // Itemuebernahme scheitert") -- grant_item() kann an dieser Stelle nur
    // noch scheitern, wenn der Katalogeintrag inzwischen ungueltig wurde
    // (bereits oben geprueft, hier nur als Sicherheitsnetz).
    if (!InventoryService::grant_item(character, request->category, request->catalog_index)) {
        result->unsupported_item = true;
        return result;
    }
    Ref<GoldResult> gold_result = GoldService::remove_gold(character, price->final_price);
    result->gold_after = gold_result->gold_after;
    result->success = true;
    result->messages = array_of<String>({MESSAGE_DEAL});
    return result;
}

Ref<MerchantTransactionResult> MerchantTransactionService::sell(Ref<CharacterData> character, Ref<MerchantTransactionRequest> request) {
    Ref<MerchantTransactionResult> result = _base_result(request);
    if (character == nullptr) {
        result->errors.append("Kein Charakter -- Verkauf nicht moeglich."_s);
        return result;
    }
    Ref<MerchantData> merchant = MerchantCatalog::get_merchant(request->merchant_id);
    if (merchant == nullptr || !merchant->sell_enabled) {
        result->unknown_merchant = true;
        return result;
    }
    Ref<MerchantInventoryEntry> entry = MerchantCatalog::get_entry(request->merchant_id, request->category, request->catalog_index);
    if (entry == nullptr) {
        result->unsupported_item = true;
        return result;
    }
    if (!_is_owned(character, request->category, request->catalog_index)) {
        result->item_not_owned = true;
        result->messages = array_of<String>({MESSAGE_NOT_OWNED});
        return result;
    }
    Ref<MerchantPriceResult> price = MerchantPriceService::calculate_sell_price(merchant, entry, character);
    result->unit_price = price->final_price;
    result->gold_before = character->gold;
    // Besitzentzug zuerst (Analyse Abschnitt 3: "kein Itemverlust, wenn
    // Goldgutschrift scheitert") -- revoke_item() kann hier nur noch
    // scheitern, wenn der Besitz zwischen der obigen Pruefung und hier
    // veraendert wurde (Sicherheitsnetz, im Ein-Thread-Ablauf praktisch
    // ausgeschlossen).
    if (!InventoryService::revoke_item(character, request->category, request->catalog_index)) {
        result->item_not_owned = true;
        result->messages = array_of<String>({MESSAGE_NOT_OWNED});
        return result;
    }
    Ref<GoldResult> gold_result = GoldService::add_gold(character, price->final_price);
    result->gold_after = gold_result->gold_after;
    result->success = true;
    result->messages = array_of<String>({MESSAGE_DEAL});
    return result;
}

bool MerchantTransactionService::_is_owned(Ref<CharacterData> character, String category, Int catalog_index) {
    if (category == EquipmentService::SLOT_WEAPON) {
        return character->owned_weapon_ids.has(catalog_index);
    } else if (category == EquipmentService::SLOT_ARMOR) {
        return character->owned_armor_ids.has(catalog_index);
    } else if (category == EquipmentService::SLOT_SHIELD) {
        return character->owned_shield_ids.has(catalog_index);
    }
    return false;
}

Ref<MerchantTransactionResult> MerchantTransactionService::_base_result(Ref<MerchantTransactionRequest> request) {
    Ref<MerchantTransactionResult> result = make<MerchantTransactionResult>();
    result->merchant_id = request->merchant_id;
    result->transaction_type = request->transaction_type;
    result->category = request->category;
    result->catalog_index = request->catalog_index;
    return result;
}

static const ClassBinder<MerchantTransactionService> binder_MerchantTransactionService(
    "MerchantTransactionService", "res://scripts/merchant/merchant_transaction_service.gd", [](ClassInfo&) {

    });

}  // namespace ddd
