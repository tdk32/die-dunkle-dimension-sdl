// Uebersetzt aus scripts/savegame/save_game_data.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class SaveGameOperationResult;

class SaveGameData : public Resource {
    DDD_CLASS(SaveGameData, Resource)
public:
    inline static const String FORMAT_NAME = "die_dunkle_dimension_save"_s;
    static constexpr Int FORMAT_VERSION = 1;

    String format_name;
    Int format_version = FORMAT_VERSION;
    String game_version = "godot-4.7.1"_s;
    String created_at;
    String updated_at;
    Int slot_id = 1;
    Dictionary character;
    Dictionary world;
    Dictionary quests;
    Dictionary flags;
    Dictionary quest_items;
    Dictionary map_mutations;
    Dictionary locations;
    Dictionary magic;
    Dictionary inventory;
    Dictionary metadata;

    SaveGameData();
    Ref<SaveGameOperationResult> validate();
};

}  // namespace ddd
