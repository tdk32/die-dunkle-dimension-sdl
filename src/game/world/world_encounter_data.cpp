#include "game/world/world_encounter_data.h"

namespace ddd {

void WorldEncounterData::_init(String p_encounter_id) {
    encounter_id = p_encounter_id;
}

String WorldEncounterData::describe() {
    String label = is_special_encounter ? special_encounter_type : enemy_name;
    return "%s x%d @ %s (Terrain %d, Stufe %d)"_s % array({label, enemy_count, world_position, terrain_id, player_level});
}

static const ClassBinder<WorldEncounterData> binder_WorldEncounterData(
    "WorldEncounterData", "res://scripts/world/world_encounter_data.gd", [](ClassInfo& c) {
        c.field("world_position", &WorldEncounterData::world_position);
        c.field("travel_mode", &WorldEncounterData::travel_mode);
    });

}  // namespace ddd
