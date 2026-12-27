#include "game/merchant/merchant_price_service.h"

#include "game/character/character_data.h"
#include "game/core/cbm_float.h"
#include "game/merchant/merchant_data.h"
#include "game/merchant/merchant_inventory_entry.h"
#include "game/merchant/merchant_price_result.h"

namespace ddd {

Dictionary MerchantPriceService::_load_price_formula(String path) {
    if (!FileAccess::file_exists(path)) {
        push_error("MerchantPriceService: Datendatei nicht gefunden: %s"_s % path);
        return Dictionary();
    }
    Ref<FileAccess> file = FileAccess::open(path, FileAccess::READ);
    if (file == nullptr) {
        push_error("MerchantPriceService: Datendatei konnte nicht geoeffnet werden: %s"_s % path);
        return Dictionary();
    }
    Variant parsed = JSON::parse_string(file->get_as_text());
    file->close();
    if (typeof_(parsed) != TYPE_DICTIONARY) {
        push_error("MerchantPriceService: Ungueltiges JSON-Format in %s"_s % path);
        return Dictionary();
    }
    return parsed.to<Dictionary>();
}

Ref<MerchantPriceResult> MerchantPriceService::calculate_buy_price(
    Ref<MerchantData> merchant, Ref<MerchantInventoryEntry> entry, Ref<CharacterData> character, String path) {
    Ref<MerchantPriceResult> result = _base_result(merchant, entry, MerchantPriceResult::TransactionType::BUY);
    if (merchant == nullptr || entry == nullptr) {
        result->errors.append("Haendler oder Sortimentseintrag unbekannt."_s);
        return result;
    }
    if (!merchant->buy_enabled) {
        result->blocked_reason = "buy_disabled"_s;
        return result;
    }
    if (character == nullptr) {
        result->errors.append("Kein Charakter -- Preis nicht berechenbar."_s);
        return result;
    }
    Dictionary formula = _load_price_formula(path);
    Int buy_multiplier = to_int(formula.get("buy_multiplier"_s, 0));
    Int charisma_reference = to_int(formula.get("charisma_reference"_s, 0));
    Ref<CbmFloat> modifier = _charisma_modifier(character, charisma_reference, merchant->charisma_divisor);
    result->charisma_modifier = double(character->charisma - charisma_reference) / double(merchant->charisma_divisor);
    result->final_price = _price(entry, buy_multiplier, CbmFloat::from_int(1)->minus(modifier));
    result->valid = true;
    return result;
}

Ref<MerchantPriceResult> MerchantPriceService::calculate_sell_price(
    Ref<MerchantData> merchant, Ref<MerchantInventoryEntry> entry, Ref<CharacterData> character, String path) {
    Ref<MerchantPriceResult> result = _base_result(merchant, entry, MerchantPriceResult::TransactionType::SELL);
    if (merchant == nullptr || entry == nullptr) {
        result->errors.append("Haendler oder Sortimentseintrag unbekannt."_s);
        return result;
    }
    if (!merchant->sell_enabled) {
        result->blocked_reason = "sell_disabled"_s;
        return result;
    }
    if (character == nullptr) {
        result->errors.append("Kein Charakter -- Preis nicht berechenbar."_s);
        return result;
    }
    Dictionary formula = _load_price_formula(path);
    Int sell_multiplier = to_int(formula.get("sell_multiplier"_s, 0));
    // Eigener Bezugswert und eigener Divisor -- siehe Klassendoku.
    Int charisma_reference = to_int(formula.get("sell_charisma_reference"_s, 0));
    Int charisma_divisor = to_int(formula.get("sell_charisma_divisor"_s, 0));
    if (charisma_divisor == 0) {
        charisma_divisor = merchant->charisma_divisor;
    }
    Ref<CbmFloat> modifier = _charisma_modifier(character, charisma_reference, charisma_divisor);
    result->charisma_modifier = double(character->charisma - charisma_reference) / double(charisma_divisor);
    result->final_price = _price(entry, sell_multiplier, CbmFloat::from_int(1)->plus(modifier));
    result->valid = true;
    return result;
}

Ref<CbmFloat> MerchantPriceService::_charisma_modifier(Ref<CharacterData> character, Int reference, Int divisor) {
    return CbmFloat::from_int(character->charisma - reference)->divided_by(CbmFloat::from_int(divisor));
}

// Reihenfolge wie im Original: `PEEK(50569+K)*8*(...)`, von links nach rechts.
Int MerchantPriceService::_price(Ref<MerchantInventoryEntry> entry, Int multiplier, Ref<CbmFloat> factor) {
    Ref<CbmFloat> scaled = CbmFloat::from_int(entry->base_price)->times(CbmFloat::from_int(multiplier));
    return maxi(0, scaled->times(factor)->to_int());
}

Ref<MerchantPriceResult> MerchantPriceService::_base_result(
    Ref<MerchantData> merchant, Ref<MerchantInventoryEntry> entry, Int transaction_type) {
    Ref<MerchantPriceResult> result = make<MerchantPriceResult>();
    result->transaction_type = transaction_type;
    if (merchant != nullptr) {
        result->merchant_id = merchant->id;
    }
    if (entry != nullptr) {
        result->category = entry->category;
        result->catalog_index = entry->catalog_index;
        result->base_price = entry->base_price;
    }
    return result;
}

static const ClassBinder<MerchantPriceService> binder_MerchantPriceService(
    "MerchantPriceService", "res://scripts/merchant/merchant_price_service.gd", [](ClassInfo&) {

    });

}  // namespace ddd
