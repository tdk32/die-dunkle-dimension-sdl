#include "game/dungeon3d/dungeon_encounter_service.h"

#include "game/character/character_data.h"
#include "game/map/world_tile_types.h"
#include "game/world/world_encounter_data.h"

namespace ddd {

bool DungeonEncounterService::should_trigger(Ref<RandomNumberGenerator> rng, Int denominator) {
    return rng->randi_range(1, denominator) == 1;
}

// `dungeon_level_number` ist die 1-basierte Gewoelbe-Nummer (level_index+1).
// `grid_position_placeholder` haelt nur die Dungeon-Rasterkoordinate fest
// (WorldEncounterData.world_position hat kein eigenes "Dungeon"-Feld) --
// dient ausschliesslich der Diagnose/F3-Anzeige, keiner Weltkarten-Logik.
// `level_divisor` siehe DungeonMapData.encounter_level_divisor.
//
// Liefert `null`, wenn die gewuerfelte Monster-ID auf dieser Ebene noch
// nicht freigeschaltet ist -- das ist ORIGINALGETREUES Verhalten (Original
// Zeile 240: kein GOTO1000, Turn endet ohne sichtbare Begegnung), KEIN
// Fehlerfall und KEIN Anlass fuer einen erneuten Wurf.
Ref<WorldEncounterData> DungeonEncounterService::build_encounter(
    Int dungeon_level_number, Ref<CharacterData> character, Vector2i grid_position_placeholder, Ref<RandomNumberGenerator> rng,
    Int level_divisor) {
    Int dungeon_monster_index = rng->randi_range(0, DUNGEON_MONSTER_COUNT - 1);
    if (idiv(dungeon_monster_index, level_divisor) >= dungeon_level_number) {
        return nullptr;
    }
    Dictionary stats = DungeonMonsterStats::get_stats(dungeon_monster_index);
    if (stats.is_empty()) {
        push_error("DungeonEncounterService: Keine Kampfwerte fuer Dungeon-Monsterindex %d gefunden."_s % dungeon_monster_index);
        return nullptr;
    }
    Ref<WorldEncounterData> encounter = make<WorldEncounterData>("dungeon_encounter_%d_%d"_s % array({dungeon_level_number, rng->randi()}));
    encounter->enemy_name = to_string(stats.get("name"_s, ""_s));
    encounter->dungeon_monster_index = dungeon_monster_index;
    encounter->dungeon_level_number = dungeon_level_number;
    encounter->resolved_stats = stats;
    encounter->enemy_count = 1;
    encounter->terrain_id = -1;
    encounter->world_position = grid_position_placeholder;
    encounter->player_level = character != nullptr ? character->level : 1;
    encounter->travel_mode = WorldTileTypes::TravelMode::FOOT;
    encounter->is_special_encounter = false;
    encounter->special_encounter_type = ""_s;
    encounter->source_rolls = array({dungeon_monster_index});
    return encounter;
}

static const ClassBinder<DungeonEncounterService> binder_DungeonEncounterService(
    "DungeonEncounterService", "res://scripts/dungeon3d/dungeon_encounter_service.gd", [](ClassInfo&) {

    });

}  // namespace ddd
