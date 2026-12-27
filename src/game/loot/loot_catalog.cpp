#include "game/loot/loot_catalog.h"

#include "game/combat/combat_enemy_stats.h"
#include "game/items/armor_data.h"
#include "game/items/equipment_catalog.h"
#include "game/items/equipment_service.h"
#include "game/items/shield_data.h"
#include "game/items/weapon_data.h"
#include "game/loot/loot_entry_data.h"
#include "game/loot/loot_table_data.h"

namespace ddd {

Dictionary LootCatalog::_load_json(String path) {
    if (!FileAccess::file_exists(path)) {
        push_error("LootCatalog: Datendatei nicht gefunden: %s"_s % path);
        return Dictionary();
    }
    Ref<FileAccess> file = FileAccess::open(path, FileAccess::READ);
    if (file == nullptr) {
        push_error("LootCatalog: Datendatei konnte nicht geoeffnet werden: %s"_s % path);
        return Dictionary();
    }
    Variant parsed = JSON::parse_string(file->get_as_text());
    file->close();
    if (typeof_(parsed) != TYPE_DICTIONARY) {
        push_error("LootCatalog: Ungueltiges JSON-Format in %s"_s % path);
        return Dictionary();
    }
    return parsed.to<Dictionary>();
}

TypedArray<Ref<LootTableData>> LootCatalog::get_all_tables(String path) {
    Dictionary data = _load_json(path);
    TypedArray<Ref<LootTableData>> tables;
    for (Variant entry : each<Variant>(data.get("tables"_s, Array()))) {
        tables.append(LootTableData::from_dict(entry.to<Dictionary>()));
    }
    return tables;
}

// `enemy_id` ist der CombatEnemyStats-Tabellenindex (identisch zu
// CombatActorState.metadata["combat_index"]), NICHT
// WorldEncounterData.enemy_original_id (siehe data/loot/loot_manifest.json
// "known_uncertainties"). Sucht zuerst eine gegnerspezifische Tabelle
// (`enemy_id` exakt passend), sonst faellt auf die kategoriebasierte
// Standardtabelle zurueck (siehe get_loot_table_for_category()).
Ref<LootTableData> LootCatalog::get_loot_table_for_enemy(Int enemy_id, String path) {
    Dictionary stats = CombatEnemyStats::get_stats_by_index(enemy_id);
    if (stats.is_empty()) {
        push_error("LootCatalog: Unbekannter CombatEnemyStats-Index: %d"_s % enemy_id);
        return nullptr;
    }
    for (Ref<LootTableData> table : get_all_tables(path)) {
        if (table->enemy_id == enemy_id) {
            return table;
        }
    }
    return get_loot_table_for_category(to_int(stats.get("category"_s, 1)), path);
}

Ref<LootTableData> LootCatalog::get_loot_table_for_category(Int category, String path) {
    for (Ref<LootTableData> table : get_all_tables(path)) {
        if (table->enemy_id == -1 && table->category == category) {
            return table;
        }
    }
    push_error("LootCatalog: Keine Standard-Loottabelle fuer Kategorie %d."_s % category);
    return nullptr;
}

// Liefert je Gegner der Begegnung die zustaendige Tabelle -- fuer die
// aktuell ausschliesslich eintypigen Begegnungen (siehe
// docs/combat_loot_analysis.md Abschnitt 3) liefert dies eine einzige
// Tabelle, mehrfach.
TypedArray<Ref<LootTableData>> LootCatalog::get_loot_tables_for_encounter(TypedArray<Int> enemy_ids, String path) {
    TypedArray<Ref<LootTableData>> tables;
    for (Int enemy_id : enemy_ids) {
        Ref<LootTableData> table = get_loot_table_for_enemy(enemy_id, path);
        if (table != nullptr) {
            tables.append(table);
        }
    }
    return tables;
}

bool LootCatalog::is_item_supported(String category) {
    return array({EquipmentService::SLOT_WEAPON, EquipmentService::SLOT_ARMOR, EquipmentService::SLOT_SHIELD}).has(category);
}

// Prueft alle Tabellen auf strukturelle Gueltigkeit (bekannte Item-IDs,
// bekannte Kategorien) -- liefert eine lesbare Fehlerliste, keine
// Exception (siehe AGENTS.md-Konvention fuer Katalogklassen).
TypedArray<String> LootCatalog::validate_loot_data(String path) {
    TypedArray<String> errors;
    for (Ref<LootTableData> table : get_all_tables(path)) {
        if (table->enemy_id == -1 && table->category != 0 && table->category != 1) {
            errors.append("%s: unbekannte Kategorie %d."_s % array({table->id, table->category}));
        }
        for (Ref<LootEntryData> entry : table->item_rolls) {
            if (!is_item_supported(entry->category)) {
                errors.append(
                    "%s: Item %d hat nicht unterstuetzte Kategorie '%s'."_s % array({table->id, entry->item_id, entry->category}));
                continue;
            }
            bool known = false;
            const String subject = entry->category;
            if (subject == EquipmentService::SLOT_WEAPON) {
                known = EquipmentCatalog::get_all_weapons().any(
                    lambda([=](Ref<WeaponData> w) mutable -> bool { return w->index == entry->item_id; }));
            } else if (subject == EquipmentService::SLOT_ARMOR) {
                known = EquipmentCatalog::get_all_armor().any(
                    lambda([=](Ref<ArmorData> a) mutable -> bool { return a->index == entry->item_id; }));
            } else if (subject == EquipmentService::SLOT_SHIELD) {
                known = EquipmentCatalog::get_all_shields().any(
                    lambda([=](Ref<ShieldData> s) mutable -> bool { return s->index == entry->item_id; }));
            }
            if (!known) {
                errors.append("%s: unbekannte Item-ID %d in Kategorie '%s'."_s % array({table->id, entry->item_id, entry->category}));
            }
        }
    }
    return errors;
}

static const ClassBinder<LootCatalog> binder_LootCatalog("LootCatalog", "res://scripts/loot/loot_catalog.gd", [](ClassInfo&) {

});

}  // namespace ddd
