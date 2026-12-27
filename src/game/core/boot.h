// Uebersetzt aus scripts/core/boot.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class GameStateData;
class RuntimeStateRebuildService;
class SaveGameOperationResult;
class SaveLoadController;
class StartMenuController;

class BootController : public Control {
    DDD_CLASS(BootController, Control)
public:
    struct BootState {
        static constexpr Int BOOT = 0;
        static constexpr Int TITLE = 1;
        static constexpr Int START_MENU = 2;
        static constexpr Int INTRO = 3;
        static constexpr Int CHARACTER_CREATION = 4;
        static constexpr Int RESTORING_SAVE = 5;
        static constexpr Int STARTING_GAME = 6;
        static constexpr Int RUNNING = 7;
        static const Dictionary& dictionary();
    };
    inline static const String INTRO_SCENE_PATH = "res://scenes/boot/original_intro.tscn"_s;
    inline static const String WORLD_MAP_SCENE_PATH = "res://scenes/map/world_map.tscn"_s;
    inline static const String CHARACTER_CREATION_SCENE_PATH = "res://scenes/character/character_creation.tscn"_s;
    static const Dictionary& AREA_SCENES();
    // prep Z. 136 `PRINTSPC(90)"{96}LADE SPIELSTAND "U$"{90}"` -- die Meldung
    // nennt die gewaehlte Nummer, so wie die Speicherseite "SPIEL NR. <n>"
    // meldet (WorldMapView.SAVE_SLOT_MESSAGE_PREFIX).
    inline static const String LOAD_SLOT_MESSAGE_PREFIX = "LADE SPIELSTAND "_s;

    Signal boot_state_changed{this, "boot_state_changed"_s};  // state

    bool change_scene_on_start = true;
    Int boot_state = BootState::BOOT;
    Int selected_start_action = 0;
    bool load_in_progress = false;
    // Laeuft die Ziffernabfrage aus prep Z. 134 (siehe _prompt_load_slot()).
    bool awaiting_load_slot = false;
    bool restore_success = false;
    bool used_backup = false;
    Int loaded_location = 0;
    Vector2i loaded_position = Vector2i::ZERO;
    Int format_version = 0;
    String blocked_reason;
    String requested_target_scene_path;
    Int transition_count = 0;
    Ref<SaveGameOperationResult> last_save_game_operation_result;
    Ref<SaveLoadController> save_load_controller;
    Ref<RuntimeStateRebuildService> runtime_rebuild_service;
    Ref<StartMenuController> start_menu;
    Ref<Control> debug_overlay;
    Ref<Label> debug_label;

    BootController();
    void _onready() override;
    void _ready() override;
    void _unhandled_input(Ref<InputEvent> event) override;
    void _on_start_action_selected(Int action);
    void _start_new_game();
    void _prompt_load_slot();
    void _select_load_slot(Int slot);
    void _load_game();
    void _show_failure(Ref<SaveGameOperationResult> result);
    String _message_for_failure(String reason);
    String _scene_for_restored_state(Ref<GameStateData> state);
    void _request_scene(String path);
    Task<void> _perform_scene_change(String path);
    void _set_boot_state(Int value);
    Ref<GameStateData> _get_game_state();
    void _store_boot_debug();
    String get_debug_text();
    void _update_debug_overlay();
    String _boot_state_name();
    void _consume_input();
};

}  // namespace ddd
