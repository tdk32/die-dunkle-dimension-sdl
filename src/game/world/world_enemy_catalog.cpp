#include "game/world/world_enemy_catalog.h"

#include "game/world/world_enemy_data.h"

namespace ddd {

// Laedt den Gegnerkatalog aus data_file_path (Standard: DATA_FILE_PATH).
// Liefert bei fehlender oder ungueltiger Datei eine leere Liste statt eines
// Absturzes (siehe MapLoader-Muster fuer denselben Grundsatz).
TypedArray<Ref<WorldEnemyData>> WorldEnemyCatalog::build(String data_file_path) {
    TypedArray<Ref<WorldEnemyData>> enemies;
    if (!FileAccess::file_exists(data_file_path)) {
        push_error("WorldEnemyCatalog: Datendatei nicht gefunden: %s"_s % data_file_path);
        return enemies;
    }
    Ref<FileAccess> file = FileAccess::open(data_file_path, FileAccess::READ);
    if (file == nullptr) {
        push_error("WorldEnemyCatalog: Datendatei konnte nicht geoeffnet werden: %s"_s % data_file_path);
        return enemies;
    }
    String text = file->get_as_text();
    file->close();
    Variant parsed = JSON::parse_string(text);
    if (typeof_(parsed) != TYPE_DICTIONARY || !truthy(invoke(parsed, "has"_s, "enemies"_s))) {
        push_error("WorldEnemyCatalog: Ungueltiges JSON-Format in %s"_s % data_file_path);
        return enemies;
    }
    for (Variant entry : each<Variant>(parsed["enemies"_s])) {
        if (typeof_(entry) != TYPE_DICTIONARY) {
            continue;
        }
        enemies.append(WorldEnemyData::from_dict(entry.to<Dictionary>()));
    }
    return enemies;
}

// Sucht einen Gegner ueber seine Original-Tabellen-ID. Liefert null bei
// unbekannter/ungueltiger ID (kein Absturz, siehe WorldEncounterRoller fuer
// denselben "sicher melden statt Exception"-Grundsatz).
Ref<WorldEnemyData> WorldEnemyCatalog::find_by_original_id(Int original_id) {
    if (original_id < 0) {
        return nullptr;
    }
    for (Ref<WorldEnemyData> enemy : build()) {
        if (enemy->original_id == original_id) {
            return enemy;
        }
    }
    return nullptr;
}

// "Besonders" sind genau die drei terraingebundenen Sonderbegegnungen aus
// Z. 10-12 (Sumpf(6)/Bruecke(11)/Wald(5)), die ueber einen eigenen Ansagetext
// eingeleitet werden und keinen Original-Tabellenindex als Begegnungstyp
// haben.
//
// Die Wasserbegegnung gehoerte hier fruehe mit dazu ("Startsee-Sonderfall",
// Index 36 als vermeintliche Seeschlange). Sie ist keine Sonderbegegnung,
// sondern der regulaere Kontakt mit einem Kartengegner (Z. 9/57) -- siehe
// docs/mixed_enemy_groups_analysis.md Abschnitt 1.
bool WorldEnemyCatalog::is_special(Ref<WorldEnemyData> enemy) {
    return enemy->is_special_encounter_only;
}

String WorldEnemyCatalog::get_special_encounter_type_for(Ref<WorldEnemyData> enemy) {
    if (!is_special(enemy)) {
        return ""_s;
    }
    const String subject = enemy->name;
    if (subject == "Moorleichen"_s) {
        return SPECIAL_TYPE_MOOR_CORPSES;
    } else if (subject == "Brueckentrolle"_s) {
        return SPECIAL_TYPE_BRIDGE_TROLLS;
    } else if (subject == "Waldschrate"_s) {
        return SPECIAL_TYPE_FOREST_SPRITES;
    }
    return ""_s;
}

static const ClassBinder<WorldEnemyCatalog> binder_WorldEnemyCatalog(
    "WorldEnemyCatalog", "res://scripts/world/world_enemy_catalog.gd", [](ClassInfo&) {

    });

}  // namespace ddd
