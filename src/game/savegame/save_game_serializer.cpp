#include "game/savegame/save_game_serializer.h"

#include "game/savegame/save_game_data.h"

namespace ddd {

Dictionary SaveGameSerializer::to_dictionary(Ref<SaveGameData> save_game_data) {
    if (save_game_data == nullptr) {
        return Dictionary();
    }
    return dict(
        {{"format_name"_s, save_game_data->format_name},
         {"format_version"_s, save_game_data->format_version},
         {"game_version"_s, save_game_data->game_version},
         {"created_at"_s, save_game_data->created_at},
         {"updated_at"_s, save_game_data->updated_at},
         {"slot_id"_s, save_game_data->slot_id},
         {"character"_s, save_game_data->character.duplicate(true)},
         {"world"_s, save_game_data->world.duplicate(true)},
         {"quests"_s, save_game_data->quests.duplicate(true)},
         {"flags"_s, save_game_data->flags.duplicate(true)},
         {"quest_items"_s, save_game_data->quest_items.duplicate(true)},
         {"map_mutations"_s, save_game_data->map_mutations.duplicate(true)},
         {"locations"_s, save_game_data->locations.duplicate(true)},
         {"magic"_s, save_game_data->magic.duplicate(true)},
         {"inventory"_s, save_game_data->inventory.duplicate(true)},
         {"metadata"_s, save_game_data->metadata.duplicate(true)}});
}

Ref<SaveGameData> SaveGameSerializer::from_dictionary(Dictionary data) {
    if (!data.has("format_name"_s) || !data.has("format_version"_s)) {
        return nullptr;
    }
    if (to_string(data.get("format_name"_s, ""_s)) != SaveGameData::FORMAT_NAME) {
        return nullptr;
    }
    if (to_int(data.get("format_version"_s, 0)) != SaveGameData::FORMAT_VERSION) {
        return nullptr;
    }
    Ref<SaveGameData> save = make<SaveGameData>();
    save->format_name = to_string(data["format_name"_s]);
    save->format_version = to_int(data["format_version"_s]);
    save->game_version = to_string(data.get("game_version"_s, ""_s));
    save->created_at = to_string(data.get("created_at"_s, ""_s));
    save->updated_at = to_string(data.get("updated_at"_s, ""_s));
    save->slot_id = to_int(data.get("slot_id"_s, 1));
    for (String key : array_of<String>(
             {"character"_s, "world"_s, "quests"_s, "flags"_s, "quest_items"_s, "map_mutations"_s, "locations"_s, "magic"_s, "inventory"_s,
              "metadata"_s})) {
        Variant section = data.get(key, Dictionary());
        if (!is<Dictionary>(section)) {
            return nullptr;
        }
        save->set(key, section.to<Dictionary>().duplicate(true));
    }
    return save;
}

String SaveGameSerializer::to_json(Ref<SaveGameData> save_game_data) {
    return JSON::stringify(to_dictionary(save_game_data), "\t"_s, true);
}

Ref<SaveGameData> SaveGameSerializer::from_json(String text) {
    if (text.strip_edges().is_empty()) {
        return nullptr;
    }
    Ref<JSON> json = make<JSON>();
    if (json->parse(text) != OK) {
        return nullptr;
    }
    Variant data = json->get_data();
    if (!is<Dictionary>(data)) {
        return nullptr;
    }
    return from_dictionary(data.to<Dictionary>());
}

String SaveGameSerializer::canonical_payload_json(Ref<SaveGameData> save_game_data) {
    Dictionary data = to_dictionary(save_game_data);
    data.erase("created_at"_s);
    data.erase("updated_at"_s);
    return JSON::stringify(data, ""_s, true);
}

static const ClassBinder<SaveGameSerializer> binder_SaveGameSerializer(
    "SaveGameSerializer", "res://scripts/savegame/save_game_serializer.gd", [](ClassInfo&) {

    });

}  // namespace ddd
