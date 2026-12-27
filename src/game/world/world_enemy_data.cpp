#include "game/world/world_enemy_data.h"

namespace ddd {

void WorldEnemyData::_init(Int p_original_id, String p_name, Int p_category, Int p_movement_type) {
    original_id = p_original_id;
    name = p_name;
    category = p_category;
    movement_type = p_movement_type;
}

bool WorldEnemyData::is_animal() {
    return category == Category::ANIMAL;
}

bool WorldEnemyData::is_monster() {
    return category == Category::MONSTER;
}

bool WorldEnemyData::matches_level(Int player_level) {
    if (player_level < minimum_level) {
        return false;
    }
    if (maximum_level >= 0 && player_level > maximum_level) {
        return false;
    }
    return true;
}

bool WorldEnemyData::allows_terrain(Int terrain_id) {
    if (forbidden_terrain_ids.has(terrain_id)) {
        return false;
    }
    if (allowed_terrain_ids.is_empty()) {
        return true;
    }
    return allowed_terrain_ids.has(terrain_id);
}

bool WorldEnemyData::allows_travel_mode(Int travel_mode) {
    if (allowed_travel_modes.is_empty()) {
        return true;
    }
    return allowed_travel_modes.has(travel_mode);
}

String WorldEnemyData::category_to_string(Int p_category) {
    switch (p_category) {
        case Category::ANIMAL: {
            return "animal"_s;
        }
        case Category::MONSTER: {
            return "monster"_s;
        }
    }
    return "monster"_s;
}

String WorldEnemyData::movement_type_to_string(Int p_movement_type) {
    switch (p_movement_type) {
        case MovementType::WALK: {
            return "walk"_s;
        }
        case MovementType::SWIM: {
            return "swim"_s;
        }
        case MovementType::FLY: {
            return "fly"_s;
        }
    }
    return "walk"_s;
}

String WorldEnemyData::confidence_to_string(Int p_confidence) {
    switch (p_confidence) {
        case Confidence::CONFIRMED: {
            return "confirmed"_s;
        }
        case Confidence::PROBABLE: {
            return "probable"_s;
        }
        case Confidence::UNRESOLVED: {
            return "unresolved"_s;
        }
    }
    return "unresolved"_s;
}

Int WorldEnemyData::category_from_string(String value) {
    if (value == "animal"_s) {
        return Category::ANIMAL;
    }
    return Category::MONSTER;
}

Int WorldEnemyData::movement_type_from_string(String value) {
    if (value == "swim"_s) {
        return MovementType::SWIM;
    } else if (value == "fly"_s) {
        return MovementType::FLY;
    }
    return MovementType::WALK;
}

Int WorldEnemyData::confidence_from_string(String value) {
    if (value == "confirmed"_s) {
        return Confidence::CONFIRMED;
    } else if (value == "probable"_s) {
        return Confidence::PROBABLE;
    }
    return Confidence::UNRESOLVED;
}

// Baut eine WorldEnemyData-Instanz aus einem geparsten JSON-Eintrag (siehe
// data/enemies/world_enemies.json). Unbekannte/fehlende Schluessel fallen auf
// die Klassendefaults zurueck (kein Absturz bei unvollstaendigen Eintraegen).
Ref<WorldEnemyData> WorldEnemyData::from_dict(Dictionary entry) {
    Ref<WorldEnemyData> enemy = make<WorldEnemyData>(
        to_int(entry.get("original_id"_s, -1)), to_string(entry.get("name"_s, ""_s)),
        category_from_string(to_string(entry.get("category"_s, "monster"_s))),
        movement_type_from_string(to_string(entry.get("movement_type"_s, "walk"_s))));
    enemy->minimum_level = to_int(entry.get("minimum_level"_s, 1));
    enemy->maximum_level = to_int(entry.get("maximum_level"_s, -1));
    enemy->allowed_terrain_ids = _to_int_array(entry.get("allowed_terrain_ids"_s, Array()).to<Array>());
    enemy->forbidden_terrain_ids = _to_int_array(entry.get("forbidden_terrain_ids"_s, Array()).to<Array>());
    enemy->allowed_travel_modes = _to_int_array(entry.get("allowed_travel_modes"_s, Array()).to<Array>());
    enemy->minimum_group_size = to_int(entry.get("minimum_group_size"_s, 1));
    enemy->maximum_group_size = to_int(entry.get("maximum_group_size"_s, 1));
    enemy->encounter_weight = to_float(entry.get("encounter_weight"_s, 1.0));
    enemy->combat_data_reference = to_string(entry.get("combat_data_reference"_s, ""_s));
    enemy->graphic_reference = to_string(entry.get("graphic_reference"_s, ""_s));
    enemy->source_reference = to_string(entry.get("source_reference"_s, ""_s));
    enemy->confidence = confidence_from_string(to_string(entry.get("confidence"_s, "unresolved"_s)));
    enemy->is_special_encounter_only = truthy(entry.get("is_special_encounter_only"_s, false));
    return enemy;
}

TypedArray<Int> WorldEnemyData::_to_int_array(Array values) {
    TypedArray<Int> result;
    for (Variant value : values) {
        result.append(to_int(value));
    }
    return result;
}

static const ClassBinder<WorldEnemyData> binder_WorldEnemyData(
    "WorldEnemyData", "res://scripts/world/world_enemy_data.gd", [](ClassInfo& c) {
        c.field("original_id", &WorldEnemyData::original_id);
        c.field("name", &WorldEnemyData::name);
        c.field("category", &WorldEnemyData::category);
        c.field("movement_type", &WorldEnemyData::movement_type);
        c.field("minimum_level", &WorldEnemyData::minimum_level);
        c.field("maximum_level", &WorldEnemyData::maximum_level);
        c.field("allowed_terrain_ids", &WorldEnemyData::allowed_terrain_ids);
        c.field("forbidden_terrain_ids", &WorldEnemyData::forbidden_terrain_ids);
        c.field("allowed_travel_modes", &WorldEnemyData::allowed_travel_modes);
        c.field("minimum_group_size", &WorldEnemyData::minimum_group_size);
        c.field("maximum_group_size", &WorldEnemyData::maximum_group_size);
        c.field("encounter_weight", &WorldEnemyData::encounter_weight);
        c.field("combat_data_reference", &WorldEnemyData::combat_data_reference);
        c.field("graphic_reference", &WorldEnemyData::graphic_reference);
        c.field("source_reference", &WorldEnemyData::source_reference);
        c.field("confidence", &WorldEnemyData::confidence);
        c.field("is_special_encounter_only", &WorldEnemyData::is_special_encounter_only);
    });

}  // namespace ddd
