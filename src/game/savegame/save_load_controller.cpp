#include "game/savegame/save_load_controller.h"

#include "game/boot/runtime_state_rebuild_service.h"
#include "game/core/game_state.h"
#include "game/savegame/save_game_data.h"
#include "game/savegame/save_game_operation_result.h"
#include "game/savegame/save_game_repository.h"
#include "game/savegame/save_game_restore_service.h"
#include "game/savegame/save_game_snapshot_service.h"

namespace ddd {

SaveLoadController::SaveLoadController() {
    repository = make<SaveGameRepository>();
    snapshot_service = make<SaveGameSnapshotService>();
    restore_service = make<SaveGameRestoreService>();
}

Ref<SaveGameOperationResult> SaveLoadController::can_save(Ref<GameStateData> game_state, String context_id) {
    if (game_state == nullptr) {
        return SaveGameOperationResult::fail("save"_s, current_slot_id, "state_missing"_s);
    }
    if (game_state->has_active_combat() || game_state->has_pending_encounter() || context_id == "combat"_s) {
        return SaveGameOperationResult::fail("save"_s, current_slot_id, "combat_active"_s);
    }
    return SaveGameOperationResult::ok("save"_s, current_slot_id);
}

Ref<SaveGameOperationResult> SaveLoadController::save_game(Ref<GameStateData> game_state, String context_id) {
    Ref<SaveGameOperationResult> allowed = can_save(game_state, context_id);
    if (!allowed->success) {
        last_result = allowed;
        save_load_failed.emit(allowed);
        return allowed;
    }
    Ref<SaveGameData> snapshot = snapshot_service->create_snapshot(game_state, game_state->character, current_slot_id);
    Ref<SaveGameOperationResult> result = repository->save(snapshot);
    last_result = result;
    if (result->success) {
        last_save_time = Time::get_datetime_string_from_system(true, true);
        game_saved.emit(result);
    } else {
        save_load_failed.emit(result);
    }
    return result;
}

Ref<SaveGameOperationResult> SaveLoadController::load_game_into(Ref<GameStateData> game_state) {
    Dictionary loaded = repository->load(current_slot_id);
    Ref<SaveGameOperationResult> result = loaded["result"_s].to<SaveGameOperationResult>();
    if (!result->success) {
        last_result = result;
        save_load_failed.emit(result);
        return result;
    }
    Ref<SaveGameData> save_data = loaded["save_game_data"_s].to<SaveGameData>();
    if (!restore_service->restore_into_state(game_state, save_data)) {
        result = restore_service->last_result;
        last_result = result;
        save_load_failed.emit(result);
        return result;
    }
    last_load_time = Time::get_datetime_string_from_system(true, true);
    last_result = result;
    game_loaded.emit(result);
    return result;
}

Ref<SaveGameOperationResult> SaveLoadController::load_game_with_rebuild(
    Ref<GameStateData> game_state, Ref<RuntimeStateRebuildService> rebuild_service) {
    Dictionary loaded = repository->load(current_slot_id);
    Ref<SaveGameOperationResult> result = loaded["result"_s].to<SaveGameOperationResult>();
    if (!result->success) {
        last_result = result;
        save_load_failed.emit(result);
        return result;
    }
    Ref<SaveGameData> save_data = loaded["save_game_data"_s].to<SaveGameData>();
    if (rebuild_service == nullptr || !rebuild_service->rebuild_from_save(game_state, save_data, restore_service)) {
        result = rebuild_service != nullptr ? rebuild_service->last_result
                                            : SaveGameOperationResult::fail("restore"_s, current_slot_id, "rebuild_service_missing"_s);
        last_result = result;
        save_load_failed.emit(result);
        return result;
    }
    last_load_time = Time::get_datetime_string_from_system(true, true);
    last_result = result;
    game_loaded.emit(result);
    return result;
}

static const ClassBinder<SaveLoadController> binder_SaveLoadController(
    "SaveLoadController", "res://scripts/savegame/save_load_controller.gd",
    [](ClassInfo& c) { c.field("last_result", &SaveLoadController::last_result); });

}  // namespace ddd
