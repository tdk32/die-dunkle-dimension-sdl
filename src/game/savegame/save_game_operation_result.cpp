#include "game/savegame/save_game_operation_result.h"

namespace ddd {

Ref<SaveGameOperationResult> SaveGameOperationResult::ok(String operation_name, Int slot, String file_path) {
    Ref<SaveGameOperationResult> result = make<SaveGameOperationResult>();
    result->success = true;
    result->operation = operation_name;
    result->slot_id = slot;
    result->path = file_path;
    return result;
}

Ref<SaveGameOperationResult> SaveGameOperationResult::fail(String operation_name, Int slot, String reason, String file_path) {
    Ref<SaveGameOperationResult> result = make<SaveGameOperationResult>();
    result->success = false;
    result->operation = operation_name;
    result->slot_id = slot;
    result->path = file_path;
    result->blocked_reason = reason;
    result->errors.append(reason);
    return result;
}

void SaveGameOperationResult::add_message(String message) {
    if (!message.is_empty()) {
        messages.append(message);
    }
}

void SaveGameOperationResult::add_warning(String message) {
    if (!message.is_empty()) {
        warnings.append(message);
    }
}

void SaveGameOperationResult::add_error(String message) {
    if (!message.is_empty()) {
        errors.append(message);
        if (blocked_reason.is_empty()) {
            blocked_reason = message;
        }
    }
}

static const ClassBinder<SaveGameOperationResult> binder_SaveGameOperationResult(
    "SaveGameOperationResult", "res://scripts/savegame/save_game_operation_result.gd", [](ClassInfo& c) {
        c.field("success", &SaveGameOperationResult::success);
        c.field("slot_id", &SaveGameOperationResult::slot_id);
        c.field("path", &SaveGameOperationResult::path);
        c.field("used_backup", &SaveGameOperationResult::used_backup);
        c.field("format_version", &SaveGameOperationResult::format_version);
        c.field("blocked_reason", &SaveGameOperationResult::blocked_reason);
        c.field("messages", &SaveGameOperationResult::messages);
        c.method("ok", &SaveGameOperationResult::ok, [] { return array({""_s}); });
        c.method("add_warning", &SaveGameOperationResult::add_warning);
    });

}  // namespace ddd
