// Uebersetzt aus scripts/merchant/shop_entry_view_data.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CharacterData;
class MerchantInventoryEntry;
class MerchantPriceResult;

// Reine Praesentationsdaten fuer eine Zeile einer kuenftigen Shop-Ansicht
// (Auftrag Merchant-Stufe 3, siehe docs/merchant_system_analysis.md
// Abschnitt 15). Enthaelt keine Transaktionslogik -- MerchantTransactionService
// bleibt einzige Quelle fuer Kauf/Verkauf. Analog zu InventoryEntryViewData
// (siehe dort).
class ShopEntryViewData : public RefCounted {
    DDD_CLASS(ShopEntryViewData, RefCounted)
public:
    Int catalog_index = -1;
    String category;
    String display_name;
    Int unit_price = 0;
    bool owned = false;
    bool equipped = false;
    bool available = true;
    bool affordable = true;
    bool unlimited_stock = true;
    bool selectable = true;
    String letter;
    Int source_index = -1;

    static Ref<ShopEntryViewData> for_buy(Ref<MerchantInventoryEntry> entry, Ref<MerchantPriceResult> price, Ref<CharacterData> character);
    static Ref<ShopEntryViewData> for_sell(Ref<MerchantInventoryEntry> entry, Ref<MerchantPriceResult> price, Ref<CharacterData> character);
    static bool _owns(Ref<CharacterData> character, String category, Int catalog_index);
    static bool _is_equipped(Ref<CharacterData> character, String category, Int catalog_index);
};

}  // namespace ddd
