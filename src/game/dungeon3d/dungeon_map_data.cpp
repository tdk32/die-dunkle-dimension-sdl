#include "game/dungeon3d/dungeon_map_data.h"

#include "game/dungeon3d/dungeon_encounter_service.h"
#include "game/dungeon3d/dungeon_level_data.h"
#include "game/dungeon3d/dungeon_runtime_state.h"
#include "game/dungeon3d/dungeon_trap_data.h"

namespace ddd {

DungeonMapData::DungeonMapData() {
    start_facing = DungeonRuntimeState::Facing::NORTH;
    trap_chance_denominator = DungeonTrapData::TRAP_CHANCE_DENOMINATOR;
    trap_type_level_divisor = DungeonTrapData::TYPE_LEVEL_DIVISOR;
    encounter_chance_denominator = DungeonEncounterService::ENCOUNTER_CHANCE_DENOMINATOR;
    encounter_level_divisor = DungeonEncounterService::ENCOUNTER_LEVEL_DIVISOR;
}

Ref<DungeonLevelData> DungeonMapData::get_level(Int level_index) {
    for (Ref<DungeonLevelData> level : levels) {
        if (level->level_index == level_index) {
            return level;
        }
    }
    return nullptr;
}

bool DungeonMapData::has_level(Int level_index) {
    return get_level(level_index) != nullptr;
}

Int DungeonMapData::level_count() {
    return levels.size();
}

Ref<DungeonRuntimeState> DungeonMapData::make_start_runtime_state() {
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    state->dungeon_id = id;
    state->level_index = start_level_index;
    state->row = start_row;
    state->col = start_col;
    state->facing = start_facing;
    state->is_active = true;
    return state;
}

// Laufende Nummer des Standfelds ueber alle Ebenen, wie der Zeiger `P` des
// Originals sie ab 6323 zaehlt.
Int DungeonMapData::cell_index(Ref<DungeonRuntimeState> state) {
    Int index = state->row * width + state->col;
    for (Ref<DungeonLevelData> level : levels) {
        if (level->level_index < state->level_index) {
            index += level->width * level->height;
        }
    }
    return index;
}

static const ClassBinder<DungeonMapData> binder_DungeonMapData(
    "DungeonMapData", "res://scripts/dungeon3d/dungeon_map_data.gd", [](ClassInfo& c) {
        c.field("id", &DungeonMapData::id);
        c.field("display_name", &DungeonMapData::display_name);
        c.field("source_reference", &DungeonMapData::source_reference);
        c.field("width", &DungeonMapData::width);
        c.field("level_name_prefix", &DungeonMapData::level_name_prefix);
        c.field("start_facing", &DungeonMapData::start_facing);
        c.field("exit_level_index", &DungeonMapData::exit_level_index);
        c.field("exit_is_upward", &DungeonMapData::exit_is_upward);
        c.field("trap_chance_denominator", &DungeonMapData::trap_chance_denominator);
        c.field("trap_type_level_divisor", &DungeonMapData::trap_type_level_divisor);
        c.field("encounter_chance_denominator", &DungeonMapData::encounter_chance_denominator);
        c.field("encounter_level_divisor", &DungeonMapData::encounter_level_divisor);
        c.field("supports_use_command_in_exploration", &DungeonMapData::supports_use_command_in_exploration);
        c.field("locked_arch_color_index", &DungeonMapData::locked_arch_color_index);
        c.field("entry_description_lines", &DungeonMapData::entry_description_lines);
        c.field("levels", &DungeonMapData::levels);
        c.method("get_level", &DungeonMapData::get_level);
        c.method("level_count", &DungeonMapData::level_count);
    });

}  // namespace ddd
