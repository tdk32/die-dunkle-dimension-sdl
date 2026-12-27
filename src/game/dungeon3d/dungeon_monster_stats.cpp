#include "game/dungeon3d/dungeon_monster_stats.h"

namespace ddd {

Dictionary DungeonMonsterStats::load_data(String data_file_path) {
    if (!FileAccess::file_exists(data_file_path)) {
        push_error("DungeonMonsterStats: Datendatei nicht gefunden: %s"_s % data_file_path);
        return Dictionary();
    }
    Ref<FileAccess> file = FileAccess::open(data_file_path, FileAccess::READ);
    if (file == nullptr) {
        push_error("DungeonMonsterStats: Datendatei konnte nicht geoeffnet werden: %s"_s % data_file_path);
        return Dictionary();
    }
    Variant parsed = JSON::parse_string(file->get_as_text());
    file->close();
    if (typeof_(parsed) != TYPE_DICTIONARY || !truthy(invoke(parsed, "has"_s, "monsters"_s))) {
        push_error("DungeonMonsterStats: Ungueltiges JSON-Format in %s"_s % data_file_path);
        return Dictionary();
    }
    return parsed.to<Dictionary>();
}

// Original-Dungeon-Monsterindex (0-31, M=FNR(32)-1 im Original) --
// NICHT die Grafik-ID und NICHT ein CombatEnemyStats-Index.
Dictionary DungeonMonsterStats::get_stats(Int index, String data_file_path) {
    Dictionary data = load_data(data_file_path);
    for (Variant entry : each<Variant>(data.get("monsters"_s, Array()))) {
        if (to_int(invoke(entry, "get"_s, "index"_s, -1)) == index) {
            return entry.to<Dictionary>();
        }
    }
    push_error("DungeonMonsterStats: Unbekannter Dungeon-Monsterindex: %d"_s % index);
    return Dictionary();
}

// Original-Kampfvitalitaet = INT(1.5 * vitality_max) (Original Zeile 1076,
// siehe docs/dungeon_monster_to_combat_entry_mapping.md Abschnitt 3).
Int DungeonMonsterStats::combat_vitality(Dictionary stats) {
    if (stats.is_empty()) {
        return 0;
    }
    return Int(1.5 * to_int(stats.get("vitality_max"_s, 0)));
}

static const ClassBinder<DungeonMonsterStats> binder_DungeonMonsterStats(
    "DungeonMonsterStats", "res://scripts/dungeon3d/dungeon_monster_stats.gd", [](ClassInfo&) {

    });

}  // namespace ddd
