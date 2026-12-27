#include "game/core/boot.h"

#include "game/boot/boot_debug_formatter.h"
#include "game/boot/runtime_state_rebuild_service.h"
#include "game/boot/start_menu_controller.h"
#include "game/boot/start_menu_state.h"
#include "game/core/game_state.h"
#include "game/core/keyboard_layout.h"
#include "game/savegame/save_game_operation_result.h"
#include "game/savegame/save_game_repository.h"
#include "game/savegame/save_load_controller.h"

namespace ddd {

const Dictionary& BootController::BootState::dictionary() {
    static const Dictionary value = dict(
        {{"BOOT"_s, BOOT},
         {"TITLE"_s, TITLE},
         {"START_MENU"_s, START_MENU},
         {"INTRO"_s, INTRO},
         {"CHARACTER_CREATION"_s, CHARACTER_CREATION},
         {"RESTORING_SAVE"_s, RESTORING_SAVE},
         {"STARTING_GAME"_s, STARTING_GAME},
         {"RUNNING"_s, RUNNING}});
    return value;
}

BootController::BootController() {
    selected_start_action = StartMenuState::Action::NONE;
    loaded_location = GameStateData::AREA_OVERWORLD;
    save_load_controller = make<SaveLoadController>();
    runtime_rebuild_service = make<RuntimeStateRebuildService>();
}

void BootController::_onready() {
    Control::_onready();
    start_menu = cast<StartMenuController>(get_node_or_null("StartMenu"_s));
    debug_overlay = cast<Control>(get_node_or_null("DebugOverlay"_s));
    debug_label = cast<Label>(get_node_or_null("DebugOverlay/DebugLabel"_s));
}

const Dictionary& BootController::AREA_SCENES() {
    static const Dictionary value = dict(
        {{1, "res://scenes/locations/druid_cottage.tscn"_s},
         {2, "res://scenes/cities/castle.tscn"_s},
         {3, "res://scenes/cities/trisdic.tscn"_s},
         {4, "res://scenes/cities/worthal.tscn"_s},
         {5, "res://scenes/cities/gaht.tscn"_s},
         {6, "res://scenes/cities/ackbah.tscn"_s},
         {7, "res://scenes/cities/damraskan.tscn"_s},
         {8, "res://scenes/cities/muspel.tscn"_s},
         {9, "res://scenes/cities/mubrak.tscn"_s},
         {10, "res://scenes/magic_orders/white_circle_temple.tscn"_s},
         {11, "res://scenes/magic_orders/black_circle_tower.tscn"_s}});
    return value;
}

// Originalgetreue Reihenfolge (siehe docs/boot_intro_final_report.md
// Abschnitt 2, Korrektur siehe docs/boot_state_order_correction.md): die
// komplette Introsequenz laeuft VOR dem ersten Startmenue, nicht danach.
// `GameStateData.has_shown_boot_intro` sorgt dafuer, dass sie nur einmal
// pro Anwendungslaufzeit erscheint -- ein spaeteres Neuladen von
// boot.tscn (z.B. nach Tod, siehe DeathFlowController) zeigt direkt das
// Startmenue.
void BootController::_ready() {
    _set_boot_state(BootState::TITLE);
    if (start_menu != nullptr) {
        start_menu->set_process_unhandled_input(false);
        start_menu->action_selected.connect(method(this, &BootController::_on_start_action_selected, "_on_start_action_selected"_s));
    }
    Ref<GameStateData> state = _get_game_state();
    if (state != nullptr && !state->has_shown_boot_intro) {
        state->has_shown_boot_intro = true;
        _set_boot_state(BootState::INTRO);
        _store_boot_debug();
        _request_scene(INTRO_SCENE_PATH);
        return;
    }
    _set_boot_state(BootState::START_MENU);
    _update_debug_overlay();
}

void BootController::_unhandled_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return;
    }
    if (key_event->physical_keycode == KEY_F3) {
        if (debug_overlay != nullptr) {
            debug_overlay->visible = !debug_overlay->visible;
        }
        _update_debug_overlay();
        _consume_input();
        return;
    }
    if (boot_state != BootState::START_MENU || start_menu == nullptr) {
        return;
    }
    // prep Z. 134 `GETU$:IFU$<"0"ORU$>"9"GOTO134`: solange die Frage steht,
    // bringt ausschliesslich eine Ziffer den Ablauf weiter -- jede andere
    // Taste laeuft in den Rueckspruenglauf, einen Abbruch gibt es nicht.
    if (awaiting_load_slot) {
        Int chosen_slot = SaveGameRepository::slot_from_keycode(key_event->physical_keycode);
        if (chosen_slot >= 0) {
            _select_load_slot(chosen_slot);
            _consume_input();
        }
        return;
    }
    if (KeyboardLayout::matches(key_event, KEY_N)) {
        start_menu->select_action(StartMenuState::Action::NEW_GAME);
    } else if (KeyboardLayout::matches(key_event, KEY_L)) {
        start_menu->select_action(StartMenuState::Action::LOAD_GAME);
    }
}

void BootController::_on_start_action_selected(Int action) {
    if (load_in_progress || boot_state != BootState::START_MENU) {
        return;
    }
    selected_start_action = action;
    if (action == StartMenuState::Action::NEW_GAME) {
        _start_new_game();
    } else if (action == StartMenuState::Action::LOAD_GAME) {
        _prompt_load_slot();
    }
}

// Die Introsequenz ist bereits VOR diesem Startmenue gelaufen (siehe
// _ready()) -- "N" fuehrt hier originalgetreu direkt in die
// Charaktererstellung, ohne die Introszene ein zweites Mal zu zeigen.
void BootController::_start_new_game() {
    Ref<GameStateData> state = _get_game_state();
    if (!runtime_rebuild_service->rebuild_for_new_game(state)) {
        _show_failure(runtime_rebuild_service->last_result);
        return;
    }
    restore_success = false;
    used_backup = false;
    loaded_location = GameStateData::AREA_OVERWORLD;
    loaded_position = GameStateData::NEW_GAME_START_POSITION;
    format_version = 0;
    blocked_reason = ""_s;
    _set_boot_state(BootState::CHARACTER_CREATION);
    _store_boot_debug();
    _request_scene(CHARACTER_CREATION_SCENE_PATH);
}

// prep Z. 130-134: "L" laedt nicht sofort, sondern fragt zuerst nach dem
// Speicherplatz. Ohne diese Abfrage blieb `SaveLoadController.current_slot_id`
// auf seinem Vorgabewert 1 -- wer auf Platz 7 speicherte, lud beim naechsten
// Start Platz 1 (Befund der 51. Sitzung, siehe
// docs/original_edition_comparison.md Abschnitt 31).
void BootController::_prompt_load_slot() {
    awaiting_load_slot = true;
    if (start_menu != nullptr) {
        start_menu->show_load_slot_prompt();
    }
    _store_boot_debug();
    _update_debug_overlay();
}

void BootController::_select_load_slot(Int slot) {
    awaiting_load_slot = false;
    save_load_controller->current_slot_id = slot;
    if (start_menu != nullptr) {
        start_menu->show_load_slot_message("%s%d"_s % array({LOAD_SLOT_MESSAGE_PREFIX, slot}));
    }
    _load_game();
}

void BootController::_load_game() {
    load_in_progress = true;
    _set_boot_state(BootState::RESTORING_SAVE);
    _update_debug_overlay();
    Ref<SaveGameOperationResult> result = save_load_controller->load_game_with_rebuild(_get_game_state(), runtime_rebuild_service);
    last_save_game_operation_result = result;
    load_in_progress = false;
    used_backup = result->used_backup;
    format_version = result->format_version;
    blocked_reason = result->blocked_reason;
    if (!result->success) {
        restore_success = false;
        _show_failure(result);
        return;
    }
    restore_success = true;
    Ref<GameStateData> state = _get_game_state();
    loaded_location = state->current_area_id;
    loaded_position = state->is_inside_location ? state->player_local_position : state->player_map_position;
    _set_boot_state(BootState::STARTING_GAME);
    _store_boot_debug();
    _request_scene(_scene_for_restored_state(state));
}

void BootController::_show_failure(Ref<SaveGameOperationResult> result) {
    last_save_game_operation_result = result;
    blocked_reason = result != nullptr ? result->blocked_reason : "unknown_load_error"_s;
    _set_boot_state(BootState::START_MENU);
    if (start_menu != nullptr) {
        start_menu->show_result(_message_for_failure(blocked_reason));
    }
    _store_boot_debug();
    _update_debug_overlay();
}

String BootController::_message_for_failure(String reason) {
    if (reason == "slot_missing"_s) {
        return "KEIN SPIELSTAND."_s;
    } else if (reason == "save_version_too_new"_s) {
        return "SPIELSTAND AUS NEUERER VERSION."_s;
    }
    return "SPEICHERSTAND FEHLERHAFT."_s;
}

String BootController::_scene_for_restored_state(Ref<GameStateData> state) {
    if (state == nullptr || !state->is_inside_location || state->current_area_id == GameStateData::AREA_OVERWORLD) {
        return WORLD_MAP_SCENE_PATH;
    }
    return to_string(AREA_SCENES().get(state->current_area_id, WORLD_MAP_SCENE_PATH));
}

void BootController::_request_scene(String path) {
    if (requested_target_scene_path != ""_s) {
        return;
    }
    requested_target_scene_path = path;
    transition_count += 1;
    if (change_scene_on_start && is_inside_tree()) {
        // Deferred, weil _request_scene() jetzt auch direkt aus _ready()
        // heraus aufgerufen werden kann (siehe originalgetreue Boot-
        // Reihenfolge, docs/boot_state_order_correction.md): waehrend der
        // Knoten noch in den Baum eingefuegt wird, wirft
        // change_scene_to_file() sonst "Parent node is busy adding/
        // removing children". requested_target_scene_path/transition_count
        // sind bereits oben synchron gesetzt -- Tests, die diese direkt
        // nach _ready() pruefen, sind davon nicht betroffen.
        call_deferred("_perform_scene_change"_s, path);
    }
}

Task<void> BootController::_perform_scene_change(String path) {
    // prep Z. 136: "LADE SPIELSTAND <n>" steht waehrend des Ladens. Ohne ein
    // gezeichnetes Bild davor wechselt die Szene, bevor die Zeile erscheint.
    if (restore_success) {
        co_await get_tree()->process_frame;
        co_await get_tree()->process_frame;
    }
    Int change_error = get_tree()->change_scene_to_file(path);
    if (change_error == OK) {
        _set_boot_state(BootState::RUNNING);
        _store_boot_debug();
    } else {
        requested_target_scene_path = ""_s;
        blocked_reason = "scene_change_failed"_s;
        _show_failure(SaveGameOperationResult::fail("scene_change"_s, 1, blocked_reason, path));
    }
}

void BootController::_set_boot_state(Int value) {
    boot_state = value;
    boot_state_changed.emit(value);
    _update_debug_overlay();
}

Ref<GameStateData> BootController::_get_game_state() {
    Ref<SceneTree> tree = cast<SceneTree>(Engine::get_main_loop());
    if (tree == nullptr) {
        return nullptr;
    }
    return cast<GameStateData>(tree->root->get_node_or_null("GameState"_s));
}

void BootController::_store_boot_debug() {
    Ref<GameStateData> state = _get_game_state();
    if (state == nullptr) {
        return;
    }
    state->boot_debug = dict(
        {{"boot_state"_s, _boot_state_name()},
         {"selected_start_action"_s, selected_start_action},
         {"save_exists"_s, save_load_controller->repository->save_exists()},
         {"backup_exists"_s, save_load_controller->repository->backup_exists()},
         {"load_in_progress"_s, load_in_progress},
         {"awaiting_load_slot"_s, awaiting_load_slot},
         {"slot_id"_s, save_load_controller->current_slot_id},
         {"restore_success"_s, restore_success},
         {"used_backup"_s, used_backup},
         {"loaded_location"_s, loaded_location},
         {"loaded_position"_s, loaded_position},
         {"format_version"_s, format_version},
         {"blocked_reason"_s, blocked_reason},
         {"last_save_game_operation_result"_s,
          last_save_game_operation_result != nullptr ? last_save_game_operation_result->blocked_reason : ""_s}});
}

String BootController::get_debug_text() {
    return "\n"_s.join(
        PackedStringArray::of(
            {"DEBUG (F3)"_s, "boot_state: %s"_s % _boot_state_name(), "selected_start_action: %d"_s % selected_start_action,
             "save_exists: %s"_s % save_load_controller->repository->save_exists(),
             "backup_exists: %s"_s % save_load_controller->repository->backup_exists(), "load_in_progress: %s"_s % load_in_progress,
             "awaiting_load_slot: %s"_s % awaiting_load_slot, "slot_id: %d"_s % save_load_controller->current_slot_id,
             "restore_success: %s"_s % restore_success, "used_backup: %s"_s % used_backup, "loaded_location: %d"_s % loaded_location,
             "loaded_position: %s"_s % loaded_position, "format_version: %d"_s % format_version, "blocked_reason: %s"_s % blocked_reason,
             "letzter SaveGameOperationResult: %s"_s
                 % (last_save_game_operation_result != nullptr ? last_save_game_operation_result->blocked_reason : ""_s),
             BootDebugFormatter::format_death_block(_get_game_state())}));
}

void BootController::_update_debug_overlay() {
    if (debug_label != nullptr) {
        debug_label->text = get_debug_text();
    }
}

String BootController::_boot_state_name() {
    return BootController::BootState::dictionary().keys()[boot_state].to<String>();
}

void BootController::_consume_input() {
    Ref<Viewport> viewport = get_viewport();
    if (viewport != nullptr) {
        viewport->set_input_as_handled();
    }
}

static const ClassBinder<BootController> binder_BootController("BootController", "res://scripts/core/boot.gd", [](ClassInfo& c) {
    c.constant("BootState", [] { return Variant(BootController::BootState::dictionary()); });
    c.field("change_scene_on_start", &BootController::change_scene_on_start);
    c.field("boot_state", &BootController::boot_state);
    c.field("selected_start_action", &BootController::selected_start_action);
    c.field("load_in_progress", &BootController::load_in_progress);
    c.field("awaiting_load_slot", &BootController::awaiting_load_slot);
    c.field("restore_success", &BootController::restore_success);
    c.field("used_backup", &BootController::used_backup);
    c.field("loaded_location", &BootController::loaded_location);
    c.field("loaded_position", &BootController::loaded_position);
    c.field("format_version", &BootController::format_version);
    c.field("blocked_reason", &BootController::blocked_reason);
    c.field("last_save_game_operation_result", &BootController::last_save_game_operation_result);
    c.field("save_load_controller", &BootController::save_load_controller);
    c.method("_perform_scene_change", &BootController::_perform_scene_change);
    c.method("_get_game_state", &BootController::_get_game_state);
    c.method("get_debug_text", &BootController::get_debug_text);
});

}  // namespace ddd
