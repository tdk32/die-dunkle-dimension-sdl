// Uebersetzt aus scripts/boot/runtime_state_rebuild_service.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class GameStateData;
class SaveGameData;
class SaveGameOperationResult;
class SaveGameRestoreService;

class RuntimeStateRebuildService : public Resource {
    DDD_CLASS(RuntimeStateRebuildService, Resource)
public:
    Ref<SaveGameOperationResult> last_result;

    bool rebuild_for_new_game(Ref<GameStateData> target_state);
    bool rebuild_from_save(Ref<GameStateData> target_state, Ref<SaveGameData> save_game_data, Ref<SaveGameRestoreService> restore_service);
};

}  // namespace ddd
