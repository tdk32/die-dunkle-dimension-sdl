#include "game/combat/combat_enemy_stats.h"

namespace ddd {

const TypedArray<Int>& CombatEnemyStats::UNSUPPORTED_SPECIAL_ABILITY_IDS() {
    static const TypedArray<Int> value = array_of<Int>({6, 7, 8, 13});
    return value;
}

Dictionary CombatEnemyStats::load_data(String data_file_path) {
    if (!FileAccess::file_exists(data_file_path)) {
        push_error("CombatEnemyStats: Datendatei nicht gefunden: %s"_s % data_file_path);
        return Dictionary();
    }
    Ref<FileAccess> file = FileAccess::open(data_file_path, FileAccess::READ);
    if (file == nullptr) {
        push_error("CombatEnemyStats: Datendatei konnte nicht geoeffnet werden: %s"_s % data_file_path);
        return Dictionary();
    }
    Variant parsed = JSON::parse_string(file->get_as_text());
    file->close();
    if (typeof_(parsed) != TYPE_DICTIONARY || !truthy(invoke(parsed, "has"_s, "enemies"_s))) {
        push_error("CombatEnemyStats: Ungueltiges JSON-Format in %s"_s % data_file_path);
        return Dictionary();
    }
    return parsed.to<Dictionary>();
}

// Original-Monstertabellenindex (0-37, siehe docs/combat_screen_analysis.md
// Abschnitt 8.2) -- NICHT die Grafik-ID (Grafik-ID = Index + 32).
Dictionary CombatEnemyStats::get_stats_by_index(Int index, String data_file_path) {
    Dictionary data = load_data(data_file_path);
    for (Variant entry : each<Variant>(data.get("enemies"_s, Array()))) {
        if (to_int(invoke(entry, "get"_s, "index"_s, -1)) == index) {
            return entry.to<Dictionary>();
        }
    }
    push_error("CombatEnemyStats: Unbekannter Monstertabellenindex: %d"_s % index);
    return Dictionary();
}

Dictionary CombatEnemyStats::get_stats_by_graphic_id(Int graphic_id, String data_file_path) {
    if (graphic_id < 32) {
        push_error("CombatEnemyStats: Grafik-ID %d liegt ausserhalb des Monstertabellenbereichs (>=32)."_s % graphic_id);
        return Dictionary();
    }
    return get_stats_by_index(graphic_id - 32, data_file_path);
}

// true nur, wenn Statdaten vorliegen UND der Gegner im Original
// tatsaechlich zuschlaegt statt zu zaubern (siehe Klassendoku). Liefert
// false bei fehlenden Statdaten (z.B. Debug-Platzhalter ohne Grafik-ID).
//
// ACHTUNG: `false` heisst NICHT "nicht spielbar" -- die vier
// Zaubergegner sind gebaut. Wer wissen will, ob ein Gegner ueberhaupt
// kaempffaehig ist, fragt CombatState._blueprint_from_stats()
// (`is_supported`), nicht diese Funktion.
bool CombatEnemyStats::is_supported_for_melee(Int index, String data_file_path) {
    Dictionary stats = get_stats_by_index(index, data_file_path);
    if (stats.is_empty()) {
        return false;
    }
    return !UNSUPPORTED_SPECIAL_ABILITY_IDS().has(to_int(stats.get("special_ability_id"_s, -1)));
}

Int CombatEnemyStats::get_unarmed_damage_base(String data_file_path) {
    Dictionary data = load_data(data_file_path);
    return to_int(data.get("unarmed_damage_base"_s, 0));
}

static const ClassBinder<CombatEnemyStats> binder_CombatEnemyStats(
    "CombatEnemyStats", "res://scripts/combat/combat_enemy_stats.gd", [](ClassInfo& c) {
        c.method(
            "is_supported_for_melee", &CombatEnemyStats::is_supported_for_melee, [] { return array({CombatEnemyStats::DATA_FILE_PATH}); });
    });

}  // namespace ddd
