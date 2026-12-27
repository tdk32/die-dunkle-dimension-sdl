// Uebersetzt aus scripts/loot/loot_catalog.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class LootTableData;

// Einzige Quelle der Loottabellen (siehe docs/combat_loot_analysis.md,
// Aufgabenstufe 2). Laedt data/loot/enemy_loot_tables.json bei jedem
// Aufruf frisch (kein static-Caching, siehe EquipmentCatalog fuer dasselbe
// dokumentierte Muster). Reine Nachschlagelogik -- keine Wuerfe (siehe
// LootRollService), keine CharacterData-Aenderung, keine UI.
class LootCatalog : public RefCounted {
    DDD_CLASS(LootCatalog, RefCounted)
public:
    inline static const String DATA_FILE_PATH = "res://data/loot/enemy_loot_tables.json"_s;

    static Dictionary _load_json(String path);
    static TypedArray<Ref<LootTableData>> get_all_tables(String path = DATA_FILE_PATH);
    static Ref<LootTableData> get_loot_table_for_enemy(Int enemy_id, String path = DATA_FILE_PATH);
    static Ref<LootTableData> get_loot_table_for_category(Int category, String path = DATA_FILE_PATH);
    static TypedArray<Ref<LootTableData>> get_loot_tables_for_encounter(TypedArray<Int> enemy_ids, String path = DATA_FILE_PATH);
    static bool is_item_supported(String category);
    static TypedArray<String> validate_loot_data(String path = DATA_FILE_PATH);
};

}  // namespace ddd
