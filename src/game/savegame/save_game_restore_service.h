// Uebersetzt aus scripts/savegame/save_game_restore_service.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CharacterData;
class GameStateData;
class SaveGameData;
class SaveGameOperationResult;

class SaveGameRestoreService : public Resource {
    DDD_CLASS(SaveGameRestoreService, Resource)
public:
    Ref<SaveGameOperationResult> last_result;

    Ref<GameStateData> restore_to_new_state(Ref<SaveGameData> save_game_data);
    bool restore_into_state(Ref<GameStateData> target_state, Ref<SaveGameData> save_game_data);
    Ref<SaveGameOperationResult> _validate_for_restore(Ref<SaveGameData> save_game_data);
    Ref<CharacterData> _dictionary_to_character(Ref<SaveGameData> save_game_data);
    void _restore_inventory(Ref<CharacterData> character, Dictionary inventory);
    void _restore_magic(Ref<CharacterData> character, Dictionary magic);
    void _restore_world(Ref<GameStateData> state, Ref<SaveGameData> save_game_data);
    void _restore_flags(Ref<GameStateData> state, Ref<SaveGameData> save_game_data);
    void _restore_quest_items(Ref<GameStateData> state, Ref<SaveGameData> save_game_data);
    void _restore_quests(Ref<GameStateData> state, Ref<SaveGameData> save_game_data);
    Vector2i _dictionary_to_vector2i(Variant value);
    Int _travel_mode_from_string(String value);
    Array _to_array(Variant value);
    Dictionary _to_dictionary(Variant value);
    TypedArray<Int> _to_int_array(Variant value);
};

}  // namespace ddd
