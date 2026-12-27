// Uebersetzt aus scripts/savegame/save_game_operation_result.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class SaveGameOperationResult : public Resource {
    DDD_CLASS(SaveGameOperationResult, Resource)
public:
    bool success = false;
    String operation;
    Int slot_id = 1;
    String path;
    bool used_backup = false;
    Int format_version = 0;
    String blocked_reason;
    TypedArray<String> messages;
    TypedArray<String> errors;
    TypedArray<String> warnings;

    static Ref<SaveGameOperationResult> ok(String operation_name, Int slot, String file_path = ""_s);
    static Ref<SaveGameOperationResult> fail(String operation_name, Int slot, String reason, String file_path = ""_s);
    void add_message(String message);
    void add_warning(String message);
    void add_error(String message);
};

}  // namespace ddd
