// Uebersetzt aus scripts/quests/map_mutation_service.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CityMapData;
class GameFlagState;

class MapMutationService : public RefCounted {
    DDD_CLASS(MapMutationService, RefCounted)
public:
    Signal map_mutation_applied{this, "map_mutation_applied"_s};  // mutation_id, changed_tiles

    Dictionary apply_mutation(Ref<CityMapData> map_data, Dictionary mutation, Ref<GameFlagState> flag_state = nullptr);
};

}  // namespace ddd
