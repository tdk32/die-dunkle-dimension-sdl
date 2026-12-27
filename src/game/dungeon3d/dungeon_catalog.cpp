#include "game/dungeon3d/dungeon_catalog.h"

#include "game/dungeon3d/dungeon_cell_data.h"
#include "game/dungeon3d/dungeon_level_data.h"
#include "game/dungeon3d/dungeon_map_data.h"
#include "game/dungeon3d/dungeon_runtime_state.h"

namespace ddd {

Ref<DungeonMapData> DungeonCatalog::load_by_id(String dungeon_id) {
    return load_from_file("%s/%s.json"_s % array({DUNGEON_DATA_DIR, dungeon_id}));
}

Ref<DungeonMapData> DungeonCatalog::load_from_file(String path) {
    last_error = ""_s;
    if (!FileAccess::file_exists(path)) {
        last_error = "Dungeon-Datendatei nicht gefunden: %s"_s % path;
        return nullptr;
    }
    Ref<FileAccess> file = FileAccess::open(path, FileAccess::READ);
    if (file == nullptr) {
        last_error = "Dungeon-Datendatei konnte nicht geoeffnet werden: %s"_s % path;
        return nullptr;
    }
    String text = file->get_as_text();
    file->close();
    Variant parsed = JSON::parse_string(text);
    if (!is<Dictionary>(parsed)) {
        last_error = "Ungueltiges JSON-Format in %s"_s % path;
        return nullptr;
    }
    return _from_dict(parsed.to<Dictionary>());
}

Ref<DungeonMapData> DungeonCatalog::_from_dict(Dictionary data) {
    Ref<DungeonMapData> map = make<DungeonMapData>();
    map->id = to_string(data.get("id"_s, ""_s));
    map->display_name = to_string(data.get("display_name"_s, ""_s));
    map->source_reference = to_string(data.get("source_reference"_s, ""_s));
    map->width = to_int(data.get("width"_s, 0));
    map->level_name_prefix = to_string(data.get("level_name_prefix"_s, map->level_name_prefix));
    Dictionary start = data.get("start_position"_s, Dictionary()).to<Dictionary>();
    map->start_level_index = to_int(start.get("level_index"_s, 0));
    map->start_row = to_int(start.get("row"_s, 0));
    map->start_col = to_int(start.get("col"_s, 0));
    map->start_facing = DungeonRuntimeState::facing_from_string(to_string(data.get("start_facing"_s, "NORTH"_s)));
    map->exit_level_index = to_int(data.get("exit_level_index"_s, -1));
    // Nr. 204 -- siehe DungeonMapData.exit_is_upward.
    map->exit_is_upward = truthy(data.get("exit_is_upward"_s, true));
    // Optionale, dungeonspezifische Regelparameter (siehe
    // DungeonMapData-Kopfkommentar) -- fehlen sie im JSON, gelten die
    // Schatzhoehlen-Defaultwerte unveraendert.
    map->trap_chance_denominator = to_int(data.get("trap_chance_denominator"_s, map->trap_chance_denominator));
    map->trap_type_level_divisor = to_float(data.get("trap_type_level_divisor"_s, map->trap_type_level_divisor));
    map->encounter_chance_denominator = to_int(data.get("encounter_chance_denominator"_s, map->encounter_chance_denominator));
    map->encounter_level_divisor = to_int(data.get("encounter_level_divisor"_s, map->encounter_level_divisor));
    map->supports_use_command_in_exploration =
        truthy(data.get("supports_use_command_in_exploration"_s, map->supports_use_command_in_exploration));
    // Z. 15000/15001 je Treiber -- siehe DungeonMapData.entry_description_lines.
    TypedArray<String> entry_lines;
    for (Variant line : each<Variant>(data.get("entry_description_lines"_s, Array()))) {
        entry_lines.append(to_string(line));
    }
    map->entry_description_lines = entry_lines;
    // Z. 6202 je Treiber -- siehe DungeonMapData.locked_arch_color_index.
    map->locked_arch_color_index = to_int(data.get("locked_arch_color_index"_s, map->locked_arch_color_index));
    Array levels_raw = data.get("levels"_s, Array()).to<Array>();
    TypedArray<Ref<DungeonLevelData>> levels;
    for (Variant level_entry : levels_raw) {
        if (is<Dictionary>(level_entry)) {
            levels.append(_level_from_dict(level_entry.to<Dictionary>()));
        }
    }
    map->levels = levels;
    return map;
}

Ref<DungeonLevelData> DungeonCatalog::_level_from_dict(Dictionary entry) {
    Int level_index = to_int(entry.get("level_index"_s, 0));
    Int gewoelbe_nr = to_int(entry.get("gewoelbe_nr"_s, 0));
    Int width = to_int(entry.get("width"_s, 0));
    Int height = to_int(entry.get("height"_s, 0));
    Ref<DungeonLevelData> level = make<DungeonLevelData>(level_index, gewoelbe_nr, width, height);
    Array tiles = entry.get("tiles"_s, Array()).to<Array>();
    TypedArray<Ref<DungeonCellData>> cells;
    for (Int row_index = 0, row_index_end = tiles.size(); row_index < row_index_end; ++row_index) {
        Variant row_values = tiles[row_index];
        if (!is<Array>(row_values)) {
            continue;
        }
        for (Int col_index = 0, col_index_end = row_values.to<Array>().size(); col_index < col_index_end; ++col_index) {
            Variant raw_value = row_values.to<Array>()[col_index];
            cells.append(make<DungeonCellData>(to_int(raw_value), row_index, col_index));
        }
    }
    level->cells = cells;
    return level;
}

// Listet alle in data/dungeons/ vorhandenen Dungeon-IDs (Dateiname ohne
// Endung) auf. Fuer Kataloguebersichten/Tests.
TypedArray<String> DungeonCatalog::list_available_ids() {
    TypedArray<String> ids;
    Ref<DirAccess> dir = DirAccess::open(DUNGEON_DATA_DIR);
    if (dir == nullptr) {
        return ids;
    }
    dir->list_dir_begin();
    String file_name = dir->get_next();
    while (file_name != ""_s) {
        if (!dir->current_is_dir() && file_name.ends_with(".json"_s)) {
            ids.append(file_name.get_basename());
        }
        file_name = dir->get_next();
    }
    dir->list_dir_end();
    return ids;
}

static const ClassBinder<DungeonCatalog> binder_DungeonCatalog(
    "DungeonCatalog", "res://scripts/dungeon3d/dungeon_catalog.gd",
    [](ClassInfo& c) { c.method("load_from_file", &DungeonCatalog::load_from_file); });

}  // namespace ddd
