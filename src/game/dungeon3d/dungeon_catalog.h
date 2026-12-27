// Uebersetzt aus scripts/dungeon3d/dungeon_catalog.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class DungeonLevelData;
class DungeonMapData;

// Laedt Ego-3D-Dungeon-Kartendaten aus data/dungeons/*.json. Reine
// Ladeklasse, kein Zustand ausser dem letzten Fehler (analog zu
// LocationMapLoader/CityMapLoader, siehe
// .claude/skills/ddd-reverse-engineering/SKILL.md Abschnitt 5).
//
// Erwartetes JSON-Format: siehe data/dungeons/schatzhoehle.json
// (id, display_name, source_reference, width, start_position
// {level_index,row,col}, start_facing, exit_level_index, levels[]
// {level_index, gewoelbe_nr, width, height, tiles[][]}).
class DungeonCatalog : public RefCounted {
    DDD_CLASS(DungeonCatalog, RefCounted)
public:
    inline static const String DUNGEON_DATA_DIR = "res://data/dungeons"_s;

    String last_error;

    Ref<DungeonMapData> load_by_id(String dungeon_id);
    Ref<DungeonMapData> load_from_file(String path);
    Ref<DungeonMapData> _from_dict(Dictionary data);
    Ref<DungeonLevelData> _level_from_dict(Dictionary entry);
    static TypedArray<String> list_available_ids();
};

}  // namespace ddd
