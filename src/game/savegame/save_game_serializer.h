// Uebersetzt aus scripts/savegame/save_game_serializer.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class SaveGameData;

class SaveGameSerializer : public Resource {
    DDD_CLASS(SaveGameSerializer, Resource)
public:
    Dictionary to_dictionary(Ref<SaveGameData> save_game_data);
    Ref<SaveGameData> from_dictionary(Dictionary data);
    String to_json(Ref<SaveGameData> save_game_data);
    Ref<SaveGameData> from_json(String text);
    String canonical_payload_json(Ref<SaveGameData> save_game_data);
};

}  // namespace ddd
