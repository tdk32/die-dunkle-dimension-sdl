// Uebersetzt aus scripts/merchant/merchant_catalog.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class MerchantData;
class MerchantInventoryEntry;

// Einzige Quelle der Haendlerdaten (siehe docs/merchant_system_analysis.md,
// data/merchants/merchants.json, merchant_inventories.json). Laedt bei
// jedem Aufruf frisch (kein static-Caching, siehe equipment_catalog.gd
// fuer dasselbe Muster). Keine Goldaenderung, keine Inventaraenderung,
// keine UI -- reine Datenauskunft.
class MerchantCatalog : public RefCounted {
    DDD_CLASS(MerchantCatalog, RefCounted)
public:
    inline static const String MERCHANTS_PATH = "res://data/merchants/merchants.json"_s;
    inline static const String INVENTORIES_PATH = "res://data/merchants/merchant_inventories.json"_s;

    static Variant _load_json(String path);
    static TypedArray<Ref<MerchantData>> get_all_merchants(String path = MERCHANTS_PATH);
    static Ref<MerchantData> get_merchant(String id, String path = MERCHANTS_PATH);
    static TypedArray<Ref<MerchantData>> get_merchants_for_location(String location_id, String path = MERCHANTS_PATH);
    static TypedArray<Ref<MerchantInventoryEntry>> get_inventory(String merchant_id, String path = INVENTORIES_PATH);
    static Ref<MerchantInventoryEntry> get_entry(
        String merchant_id, String category, Int catalog_index, String inventories_path = INVENTORIES_PATH);
    static bool can_buy_item(String merchant_id, String category, Int catalog_index);
    static bool can_sell_item(String merchant_id, String category, Int catalog_index);
    static TypedArray<String> validate_data(String merchants_path = MERCHANTS_PATH, String inventories_path = INVENTORIES_PATH);
};

}  // namespace ddd
