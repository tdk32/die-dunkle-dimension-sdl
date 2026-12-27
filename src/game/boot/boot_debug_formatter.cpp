#include "game/boot/boot_debug_formatter.h"

#include "game/boot/start_menu_state.h"
#include "game/core/game_state.h"
#include "game/death/death_cause_data.h"
#include "game/death/death_result.h"
#include "game/death/death_state.h"

namespace ddd {

String BootDebugFormatter::format_block(Ref<GameStateData> game_state) {
    Dictionary data = game_state != nullptr ? game_state->boot_debug : Dictionary();
    return "\n"_s.join(
        PackedStringArray::of(
            {"boot_state: %s"_s % data.get("boot_state"_s, ""_s),
             "selected_start_action: %s"_s % data.get("selected_start_action"_s, StartMenuState::Action::NONE),
             "save_exists: %s"_s % data.get("save_exists"_s, false), "backup_exists: %s"_s % data.get("backup_exists"_s, false),
             "load_in_progress: %s"_s % data.get("load_in_progress"_s, false),
             "restore_success: %s"_s % data.get("restore_success"_s, false), "used_backup: %s"_s % data.get("used_backup"_s, false),
             "loaded_location: %s"_s % data.get("loaded_location"_s, -1),
             "loaded_position: %s"_s % data.get("loaded_position"_s, Vector2i::ZERO),
             "format_version: %s"_s % data.get("format_version"_s, 0), "boot_blocked_reason: %s"_s % data.get("blocked_reason"_s, ""_s),
             "letzter SaveGameOperationResult: %s"_s % data.get("last_save_game_operation_result"_s, ""_s),
             format_death_block(game_state)}));
}

// Todes-Diagnoseblock (Aufgabenstufe 6, siehe docs/death_architecture.md).
// Wird sowohl von format_block() (Weltkarte/Staedte/Orte/Magierorden) als
// auch direkt von boot.gd/combat_field_controller.gd aufgerufen (diese
// bauen ihren Debugtext nicht ueber format_block() zusammen).
String BootDebugFormatter::format_death_block(Ref<GameStateData> game_state) {
    Ref<DeathState> death_state = game_state != nullptr ? game_state->death_state : Ref<DeathState>(nullptr);
    if (death_state == nullptr) {
        return "death_state: ALIVE"_s;
    }
    Ref<DeathResult> last_result = death_state->last_death_result;
    String last_result_text = "keiner"_s;
    if (last_result != nullptr) {
        last_result_text = last_result->triggered ? "ausgeloest"_s : last_result->blocked_reason;
    }
    return "\n"_s.join(
        PackedStringArray::of(
            {"death_state: %s"_s % death_state->status_name(), "death_in_progress: %s"_s % death_state->death_scene_active,
             "death_cause_id: %s"_s % DeathCauseData::get_id(death_state->cause), "death_category: %s"_s % death_state->source_context,
             "vitality_before: %d"_s % death_state->vitality_before, "vitality_after: %d"_s % death_state->vitality_after,
             "source_id: %s"_s % death_state->source_id, "source_context: %s"_s % death_state->source_context,
             "combat_aborted: %s"_s % death_state->combat_aborted, "conversation_aborted: %s"_s % death_state->conversation_aborted,
             "world_turn_aborted: %s"_s % death_state->world_turn_aborted, "death_scene_active: %s"_s % death_state->death_scene_active,
             "return_to_title_pending: %s"_s % death_state->return_to_title_pending, "last_death_result: %s"_s % last_result_text,
             "last_death_interaction_id: %d"_s % death_state->last_death_interaction_id}));
}

static const ClassBinder<BootDebugFormatter> binder_BootDebugFormatter(
    "BootDebugFormatter", "res://scripts/boot/boot_debug_formatter.gd", [](ClassInfo&) {

    });

}  // namespace ddd
