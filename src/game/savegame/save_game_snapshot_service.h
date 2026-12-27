// Uebersetzt aus scripts/savegame/save_game_snapshot_service.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CharacterData;
class GameStateData;
class SaveGameData;

class SaveGameSnapshotService : public Resource {
    DDD_CLASS(SaveGameSnapshotService, Resource)
public:
    Ref<SaveGameData> create_snapshot(Ref<GameStateData> game_state_data, Ref<CharacterData> character_data, Int slot_id = 1);
    Dictionary _character_to_dictionary(Ref<CharacterData> character);
    Dictionary _inventory_to_dictionary(Ref<CharacterData> character);
    Dictionary _magic_to_dictionary(Ref<CharacterData> character);
    Dictionary _world_to_dictionary(Ref<GameStateData> game_state);
    Dictionary _locations_to_dictionary(Ref<GameStateData> game_state);
    Dictionary _vector2i_to_dictionary(Vector2i value);
    String _travel_mode_to_string(Int mode);
    Dictionary _copy_dictionary(Dictionary value);
};

}  // namespace ddd
