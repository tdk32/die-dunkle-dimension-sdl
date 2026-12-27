// Uebersetzt aus tests/test_full_game_start_flow.gd
#include "tests/suite.h"

#include "game/boot/original_intro_controller.h"
#include "game/character/character_creation_controller.h"
#include "game/character/character_data.h"
#include "game/core/boot.h"
#include "game/core/game_state.h"
#include "game/map/world_map_view.h"
#include "game/map/world_player.h"
#include "game/map/world_tile_types.h"

namespace ddd {

// Vollstaendiger End-zu-Ende-Test des Spielstartflusses, originalgetreue
// Reihenfolge (siehe docs/boot_state_order_correction.md):
// Boot -> Intro (automatisch, einmalig) -> Boot/Startmenue -> "N" ->
// Charaktererstellung -> Aussenwelt. Prueft insbesondere, dass der in der
// Charaktererstellung erzeugte Charakter den gesamten Uebergang unbeschadet
// uebersteht (GameStateData.begin_new_game() darf einen bereits gesetzten
// Charakter nicht ueberschreiben, siehe scripts/core/game_state.gd).
class TestFullGameStartFlow : public McpTestSuite {
    DDD_CLASS(TestFullGameStartFlow, McpTestSuite)
public:
    Ref<GameStateData> _created_game_state;

    String suite_name() override;
    Ref<SceneTree> _scene_tree();
    Ref<GameStateData> _game_state();
    Ref<GameStateData> _reset_state();
    void _cleanup_created_state();
    void _press_key(Ref<Node> scene, Int keycode);
    void _finish_bonus_reveal(Ref<CharacterCreationController> scene);
    Ref<BootController> _load_boot_scene();
    Ref<CharacterCreationController> _load_character_creation_scene();
    Ref<OriginalIntroController> _load_original_intro_scene();
    Ref<WorldMapView> _load_world_map_scene();
    void test_fresh_boot_requests_the_original_intro_scene_before_any_menu();
    void test_full_flow_runs_intro_then_start_menu_then_character_creation_then_world_map();
    void test_rejecting_character_restarts_before_reaching_world_map();
};

String TestFullGameStartFlow::suite_name() {
    return "full_game_start_flow"_s;
}

Ref<SceneTree> TestFullGameStartFlow::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<GameStateData> TestFullGameStartFlow::_game_state() {
    Ref<SceneTree> tree = _scene_tree();
    if (tree == nullptr) {
        return nullptr;
    }
    Ref<GameStateData> existing = cast<GameStateData>(tree->root->get_node_or_null("GameState"_s));
    if (existing != nullptr) {
        return existing;
    }
    _created_game_state = make<GameStateData>();
    _created_game_state->name = "GameState"_s;
    tree->root->add_child(_created_game_state);
    return _created_game_state;
}

Ref<GameStateData> TestFullGameStartFlow::_reset_state() {
    Ref<GameStateData> state = _game_state();
    assert_true(state != nullptr, "GameState ist nicht verfuegbar"_s);
    state->reset_for_tests();
    return state;
}

void TestFullGameStartFlow::_cleanup_created_state() {
    if (_created_game_state != nullptr) {
        _created_game_state->queue_free();
        _created_game_state = nullptr;
    }
}

void TestFullGameStartFlow::_press_key(Ref<Node> scene, Int keycode) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->keycode = keycode;
    event->physical_keycode = keycode;
    event->pressed = true;
    event->echo = false;
    scene->_unhandled_input(event);
}

// Abweichung Nr. 274: nach der Schwierigkeitswahl verteilt das Original erst
// alle Bonuspunkte (Z. 1370-1374) und druckt die A/V-Frage erst danach
// (Z. 1380). Solange die Vergabe laeuft, nimmt der Port KEINE Taste an --
// ein Test, der sofort weiterdrueckt, bleibt auf COMBAT_FOCUS_CHOICE stehen.
// Diese Suite hat den Bau vom 2026-09-06 nie nachvollzogen; gefunden am
// 2026-09-07 beim Durchsehen der Editor-Fehlerliste.
void TestFullGameStartFlow::_finish_bonus_reveal(Ref<CharacterCreationController> scene) {
    Variant view = scene->_attribute_values_view;
    if (view == nullptr) {
        return;
    }
    while (truthy(invoke(view, "advance_bonus_reveal"_s))) {
    }
    scene->_update_display();
}

Ref<BootController> TestFullGameStartFlow::_load_boot_scene() {
    Ref<PackedScene> packed_scene =
        cast<PackedScene>(ResourceLoader::load("res://scenes/boot/boot.tscn"_s, ""_s, ResourceLoader::CACHE_MODE_IGNORE_DEEP));
    assert_true(packed_scene != nullptr, "boot.tscn konnte nicht geladen werden"_s);
    Ref<BootController> scene = cast<BootController>(packed_scene->instantiate());
    scene->change_scene_on_start = false;
    _scene_tree()->root->add_child(scene);
    // NOTIFICATION_READY von Hand: `add_child()` stellt sie nicht selbst zu.
    // Godot tut das im naechsten Frame, und der headless-Ersatzlaeufer
    // arbeitet alle Suiten in `_initialize()` ab, ohne einen einzigen
    // Frame -- jedes `@onready`-Feld der Szene bliebe null (2026-09-07
    // gemessen). Im EDITOR stellt `add_child()` READY dagegen SOFORT zu --
    // dort liefe `_ready()` sonst ein zweites Mal (am 2026-09-07 gemessen:
    // `is_node_ready()` ist direkt hinter `add_child()` schon wahr). Daher
    // die Abfrage davor.
    if (!scene->is_node_ready()) {
        scene->propagate_notification(Node::NOTIFICATION_READY);
    }
    return scene;
}

Ref<CharacterCreationController> TestFullGameStartFlow::_load_character_creation_scene() {
    Ref<PackedScene> packed_scene = cast<PackedScene>(load("res://scenes/character/character_creation.tscn"_s));
    assert_true(packed_scene != nullptr, "character_creation.tscn konnte nicht geladen werden"_s);
    Ref<CharacterCreationController> scene = cast<CharacterCreationController>(packed_scene->instantiate());
    scene->change_scene_on_finish = false;
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(99);
    scene->rng = rng;
    _scene_tree()->root->add_child(scene);
    // NOTIFICATION_READY von Hand: `add_child()` stellt sie nicht selbst zu.
    // Godot tut das im naechsten Frame, und der headless-Ersatzlaeufer
    // arbeitet alle Suiten in `_initialize()` ab, ohne einen einzigen
    // Frame -- jedes `@onready`-Feld der Szene bliebe null (2026-09-07
    // gemessen). Im EDITOR stellt `add_child()` READY dagegen SOFORT zu --
    // dort liefe `_ready()` sonst ein zweites Mal (am 2026-09-07 gemessen:
    // `is_node_ready()` ist direkt hinter `add_child()` schon wahr). Daher
    // die Abfrage davor.
    if (!scene->is_node_ready()) {
        scene->propagate_notification(Node::NOTIFICATION_READY);
    }
    return scene;
}

Ref<OriginalIntroController> TestFullGameStartFlow::_load_original_intro_scene() {
    Ref<PackedScene> packed_scene = cast<PackedScene>(load(BootController::INTRO_SCENE_PATH));
    assert_true(packed_scene != nullptr, "Introszene konnte nicht geladen werden"_s);
    Ref<OriginalIntroController> scene = cast<OriginalIntroController>(packed_scene->instantiate());
    scene->change_scene_on_finish = false;
    _scene_tree()->root->add_child(scene);
    // NOTIFICATION_READY von Hand: `add_child()` stellt sie nicht selbst zu.
    // Godot tut das im naechsten Frame, und der headless-Ersatzlaeufer
    // arbeitet alle Suiten in `_initialize()` ab, ohne einen einzigen
    // Frame -- jedes `@onready`-Feld der Szene bliebe null (2026-09-07
    // gemessen). Im EDITOR stellt `add_child()` READY dagegen SOFORT zu --
    // dort liefe `_ready()` sonst ein zweites Mal (am 2026-09-07 gemessen:
    // `is_node_ready()` ist direkt hinter `add_child()` schon wahr). Daher
    // die Abfrage davor.
    if (!scene->is_node_ready()) {
        scene->propagate_notification(Node::NOTIFICATION_READY);
    }
    return scene;
}

Ref<WorldMapView> TestFullGameStartFlow::_load_world_map_scene() {
    Ref<PackedScene> packed_scene = cast<PackedScene>(load("res://scenes/map/world_map.tscn"_s));
    assert_true(packed_scene != nullptr, "world_map.tscn konnte nicht geladen werden"_s);
    Ref<WorldMapView> scene = cast<WorldMapView>(packed_scene->instantiate());
    _scene_tree()->root->add_child(scene);
    // NOTIFICATION_READY von Hand: `add_child()` stellt sie nicht selbst zu.
    // Godot tut das im naechsten Frame, und der headless-Ersatzlaeufer
    // arbeitet alle Suiten in `_initialize()` ab, ohne einen einzigen
    // Frame -- jedes `@onready`-Feld der Szene bliebe null (2026-09-07
    // gemessen). Im EDITOR stellt `add_child()` READY dagegen SOFORT zu --
    // dort liefe `_ready()` sonst ein zweites Mal (am 2026-09-07 gemessen:
    // `is_node_ready()` ist direkt hinter `add_child()` schon wahr). Daher
    // die Abfrage davor.
    if (!scene->is_node_ready()) {
        scene->propagate_notification(Node::NOTIFICATION_READY);
    }
    return scene;
}

void TestFullGameStartFlow::test_fresh_boot_requests_the_original_intro_scene_before_any_menu() {
    Ref<GameStateData> state = _reset_state();
    state->has_shown_boot_intro = false;
    Ref<BootController> boot_scene = _load_boot_scene();
    assert_eq(boot_scene->boot_state, BootController::BootState::INTRO, "Intro muss originalgetreu vor dem Startmenue laufen"_s);
    assert_eq(boot_scene->requested_target_scene_path, BootController::INTRO_SCENE_PATH);
    boot_scene->queue_free();
}

void TestFullGameStartFlow::test_full_flow_runs_intro_then_start_menu_then_character_creation_then_world_map() {
    Ref<GameStateData> state = _reset_state();
    assert_false(state->has_valid_character());
    state->has_shown_boot_intro = false;
    // Stufe 1: Boot startet direkt in die originalgetreue Introsequenz.
    Ref<BootController> boot_scene = _load_boot_scene();
    assert_eq(boot_scene->boot_state, BootController::BootState::INTRO);
    boot_scene->queue_free();
    // Stufe 2: Intro ist reine Praesentation und darf den frischen Zustand
    // nicht veraendern. Sie kehrt nach Abschluss zu boot.tscn zurueck, nicht
    // direkt zur Charaktererstellung (siehe docs/boot_state_order_correction.md).
    Ref<OriginalIntroController> intro_scene = _load_original_intro_scene();
    intro_scene->finish_intro(OriginalIntroController::RESULT_SKIPPED);
    assert_eq(intro_scene->requested_target_scene_path, OriginalIntroController::BOOT_SCENE_PATH);
    assert_false(state->has_valid_character());
    intro_scene->queue_free();
    // Stufe 3: boot.tscn zeigt jetzt (Intro bereits gezeigt) sofort das
    // Startmenue; "N" fuehrt direkt zur Charaktererstellung.
    Ref<BootController> boot_scene_again = _load_boot_scene();
    assert_eq(boot_scene_again->boot_state, BootController::BootState::START_MENU);
    _press_key(boot_scene_again, KEY_N);
    assert_eq(boot_scene_again->requested_target_scene_path, BootController::CHARACTER_CREATION_SCENE_PATH);
    boot_scene_again->queue_free();
    // Stufe 4: Charaktererstellung, komplett getrieben.
    Ref<CharacterCreationController> creation_scene = _load_character_creation_scene();
    creation_scene->submit_name("GARION"_s);
    _press_key(creation_scene, KEY_J);
    _press_key(creation_scene, KEY_S);
    _press_key(creation_scene, KEY_M);
    _finish_bonus_reveal(creation_scene);
    _press_key(creation_scene, KEY_A);
    _press_key(creation_scene, KEY_J);
    assert_eq(creation_scene->get_step(), CharacterCreationController::Step::DONE);
    assert_true(state->has_valid_character());
    Ref<CharacterData> created_character = state->character;
    assert_eq(created_character->character_name, "GARION"_s);
    assert_eq(created_character->vitality, 99);
    assert_eq(creation_scene->target_scene_path, "res://scenes/map/world_map.tscn"_s);
    assert_eq(state->character, created_character);
    creation_scene->queue_free();
    // Stufe 5: Aussenwelt startet an der originalen Startposition, Charakter
    // bleibt weiterhin gueltig.
    Ref<WorldMapView> world_scene = _load_world_map_scene();
    // Startfeld ist der See westlich der Druidenhuette (siehe
    // docs/new_game_start_analysis.md); das Loesungsheft Z. 98 sagt
    // "verlasse sofort den See in Richtung Osten".
    assert_eq(world_scene->get_player()->map_position, GameStateData::NEW_GAME_START_POSITION);
    assert_eq(world_scene->get_player()->get_current_tile_id(), WorldTileTypes::Id::TERRAIN_WATER_SHALLOW);
    assert_true(state->has_valid_character());
    assert_eq(state->character->character_name, "GARION"_s);
    world_scene->queue_free();
    _cleanup_created_state();
}

void TestFullGameStartFlow::test_rejecting_character_restarts_before_reaching_world_map() {
    Ref<GameStateData> state = _reset_state();
    Ref<CharacterCreationController> creation_scene = _load_character_creation_scene();
    creation_scene->submit_name("GARION"_s);
    _press_key(creation_scene, KEY_J);
    _press_key(creation_scene, KEY_S);
    _press_key(creation_scene, KEY_M);
    _finish_bonus_reveal(creation_scene);
    _press_key(creation_scene, KEY_A);
    _press_key(creation_scene, KEY_N);
    assert_eq(creation_scene->get_step(), CharacterCreationController::Step::NAME_INPUT);
    assert_false(state->has_valid_character(), "Ablehnung darf keinen Charakter uebernehmen"_s);
    creation_scene->queue_free();
    _cleanup_created_state();
}

static const ClassBinder<TestFullGameStartFlow> binder_TestFullGameStartFlow(
    "TestFullGameStartFlow", "res://tests/test_full_game_start_flow.gd", [](ClassInfo& c) {
        c.test(
            "test_fresh_boot_requests_the_original_intro_scene_before_any_menu",
            &TestFullGameStartFlow::test_fresh_boot_requests_the_original_intro_scene_before_any_menu);
        c.test(
            "test_full_flow_runs_intro_then_start_menu_then_character_creation_then_world_map",
            &TestFullGameStartFlow::test_full_flow_runs_intro_then_start_menu_then_character_creation_then_world_map);
        c.test(
            "test_rejecting_character_restarts_before_reaching_world_map",
            &TestFullGameStartFlow::test_rejecting_character_restarts_before_reaching_world_map);
    });

}  // namespace ddd
