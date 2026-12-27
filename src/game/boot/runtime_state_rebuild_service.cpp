#include "game/boot/runtime_state_rebuild_service.h"

#include "game/core/game_state.h"
#include "game/savegame/save_game_data.h"
#include "game/savegame/save_game_operation_result.h"
#include "game/savegame/save_game_restore_service.h"

namespace ddd {

bool RuntimeStateRebuildService::rebuild_for_new_game(Ref<GameStateData> target_state) {
    if (target_state == nullptr) {
        last_result = SaveGameOperationResult::fail("new_game"_s, 1, "state_missing"_s);
        return false;
    }
    Ref<GameStateData> fresh_state = make<GameStateData>();
    fresh_state->prepare_for_character_creation();
    target_state->replace_runtime_state(fresh_state);
    last_result = SaveGameOperationResult::ok("new_game"_s, 1);
    return true;
}

bool RuntimeStateRebuildService::rebuild_from_save(
    Ref<GameStateData> target_state, Ref<SaveGameData> save_game_data, Ref<SaveGameRestoreService> restore_service) {
    if (target_state == nullptr) {
        last_result = SaveGameOperationResult::fail("restore"_s, 1, "state_missing"_s);
        return false;
    }
    if (restore_service == nullptr) {
        last_result = SaveGameOperationResult::fail("restore"_s, 1, "restore_service_missing"_s);
        return false;
    }
    Ref<GameStateData> fresh_state = restore_service->restore_to_new_state(save_game_data);
    if (fresh_state == nullptr) {
        last_result = restore_service->last_result;
        return false;
    }
    target_state->replace_runtime_state(fresh_state);
    last_result = SaveGameOperationResult::ok("restore"_s, save_game_data->slot_id);
    last_result->format_version = save_game_data->format_version;
    return true;
}

static const ClassBinder<RuntimeStateRebuildService> binder_RuntimeStateRebuildService(
    "RuntimeStateRebuildService", "res://scripts/boot/runtime_state_rebuild_service.gd",
    [](ClassInfo& c) { c.field("last_result", &RuntimeStateRebuildService::last_result); });

}  // namespace ddd
