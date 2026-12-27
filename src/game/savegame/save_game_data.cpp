#include "game/savegame/save_game_data.h"

#include "game/savegame/save_game_operation_result.h"

namespace ddd {

SaveGameData::SaveGameData() {
    format_name = FORMAT_NAME;
}

Ref<SaveGameOperationResult> SaveGameData::validate() {
    Ref<SaveGameOperationResult> result = SaveGameOperationResult::ok("validate"_s, slot_id);
    if (format_name != FORMAT_NAME) {
        return SaveGameOperationResult::fail("validate"_s, slot_id, "invalid_format_name"_s);
    }
    if (format_version != FORMAT_VERSION) {
        return SaveGameOperationResult::fail("validate"_s, slot_id, "unsupported_format_version"_s);
    }
    for (String key : array_of<String>(
             {"character"_s, "world"_s, "quests"_s, "flags"_s, "quest_items"_s, "map_mutations"_s, "locations"_s, "magic"_s, "inventory"_s,
              "metadata"_s})) {
        if (!is<Dictionary>(get(key))) {
            return SaveGameOperationResult::fail("validate"_s, slot_id, "invalid_section:%s"_s % key);
        }
    }
    if (character.is_empty() || world.is_empty() || locations.is_empty()) {
        return SaveGameOperationResult::fail("validate"_s, slot_id, "missing_required_section"_s);
    }
    result->format_version = format_version;
    return result;
}

static const ClassBinder<SaveGameData> binder_SaveGameData("SaveGameData", "res://scripts/savegame/save_game_data.gd", [](ClassInfo& c) {
    c.field("format_name", &SaveGameData::format_name);
    c.field("format_version", &SaveGameData::format_version);
    c.field("game_version", &SaveGameData::game_version);
    c.field("created_at", &SaveGameData::created_at);
    c.field("updated_at", &SaveGameData::updated_at);
    c.field("slot_id", &SaveGameData::slot_id);
    c.field("character", &SaveGameData::character);
    c.field("world", &SaveGameData::world);
    c.field("quests", &SaveGameData::quests);
    c.field("flags", &SaveGameData::flags);
    c.field("quest_items", &SaveGameData::quest_items);
    c.field("map_mutations", &SaveGameData::map_mutations);
    c.field("locations", &SaveGameData::locations);
    c.field("magic", &SaveGameData::magic);
    c.field("inventory", &SaveGameData::inventory);
    c.field("metadata", &SaveGameData::metadata);
    c.method("validate", &SaveGameData::validate);
});

}  // namespace ddd
