// Uebersetzt aus tests/test_city_world_e2e.gd
#include "tests/suite.h"

#include "game/cities/city_map_data.h"
#include "game/cities/city_map_loader.h"
#include "game/cities/city_map_renderer.h"
#include "game/cities/city_player_controller.h"
#include "game/core/game_state.h"
#include "game/locations/location_registry.h"
#include "game/map/world_map_view.h"
#include "game/map/world_tile_types.h"
#include "game/vision/viewport_visibility.h"
#include "game/vision/viewport_visibility_service.h"

namespace ddd {

class TestCityWorldE2e : public McpTestSuite {
    DDD_CLASS(TestCityWorldE2e, McpTestSuite)
public:
    static const TypedArray<Dictionary>& CITIES();

    Ref<GameStateData> _created_game_state;

    String suite_name() override;
    Ref<SceneTree> _scene_tree();
    Ref<GameStateData> _game_state();
    Ref<GameStateData> _reset_state_at_world(Vector2i world_position);
    void _cleanup_created_state();
    void _press_key(Ref<Node> node, Int keycode);
    Ref<WorldMapView> _load_world_map();
    Ref<CityMapData> _load_city_data(String city_id);
    Ref<WorldMapView> _enter_city_via_b(Dictionary city);
    void test_each_city_enters_from_verified_world_coordinate_with_b();
    void test_each_city_exit_abort_and_confirm_return_to_same_world_position();
    void test_city_player_movement_collision_and_npc_blocking();
    void test_city_viewport_always_centers_the_player();
    void test_the_window_reads_on_into_the_next_map_row();
    void test_location_registry_points_at_the_city_scene();
};

const TypedArray<Dictionary>& TestCityWorldE2e::CITIES() {
    static const TypedArray<Dictionary> value = array_of<Dictionary>(
        {dict(
             {{"city_id"_s, "trisdic"_s},
              {"display_name"_s, "Trisdic"_s},
              {"area_id"_s, 3},
              {"world"_s, Vector2i(79, 49)},
              {"entry"_s, Vector2i(17, 36)},
              {"scene"_s, "res://scenes/cities/trisdic.tscn"_s}}),
         dict(
             {{"city_id"_s, "worthal"_s},
              {"display_name"_s, "Worthal"_s},
              {"area_id"_s, 4},
              {"world"_s, Vector2i(45, 36)},
              {"entry"_s, Vector2i(17, 36)},
              {"scene"_s, "res://scenes/cities/worthal.tscn"_s}}),
         dict(
             {{"city_id"_s, "gaht"_s},
              {"display_name"_s, "Gaht"_s},
              {"area_id"_s, 5},
              {"world"_s, Vector2i(22, 46)},
              {"entry"_s, Vector2i(17, 36)},
              {"scene"_s, "res://scenes/cities/gaht.tscn"_s}}),
         dict(
             {{"city_id"_s, "ackbah"_s},
              {"display_name"_s, "Ackbah"_s},
              {"area_id"_s, 6},
              {"world"_s, Vector2i(28, 113)},
              {"entry"_s, Vector2i(16, 36)},
              {"scene"_s, "res://scenes/cities/ackbah.tscn"_s}}),
         dict(
             {{"city_id"_s, "damraskan"_s},
              {"display_name"_s, "Damraskan"_s},
              {"area_id"_s, 7},
              {"world"_s, Vector2i(101, 58)},
              {"entry"_s, Vector2i(17, 36)},
              {"scene"_s, "res://scenes/cities/damraskan.tscn"_s}}),
         dict(
             {{"city_id"_s, "muspel"_s},
              {"display_name"_s, "Muspel"_s},
              {"area_id"_s, 8},
              {"world"_s, Vector2i(105, 25)},
              {"entry"_s, Vector2i(17, 36)},
              {"scene"_s, "res://scenes/cities/muspel.tscn"_s}}),
         dict(
             {{"city_id"_s, "mubrak"_s},
              {"display_name"_s, "Mubrak"_s},
              {"area_id"_s, 9},
              {"world"_s, Vector2i(9, 61)},
              {"entry"_s, Vector2i(16, 36)},
              {"scene"_s, "res://scenes/cities/mubrak.tscn"_s}})});
    return value;
}

String TestCityWorldE2e::suite_name() {
    return "city_world_e2e"_s;
}

Ref<SceneTree> TestCityWorldE2e::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<GameStateData> TestCityWorldE2e::_game_state() {
    Ref<SceneTree> tree = _scene_tree();
    Ref<GameStateData> existing = cast<GameStateData>(tree->root->get_node_or_null("GameState"_s));
    if (existing != nullptr) {
        return existing;
    }
    _created_game_state = make<GameStateData>();
    _created_game_state->name = "GameState"_s;
    tree->root->add_child(_created_game_state);
    return _created_game_state;
}

Ref<GameStateData> TestCityWorldE2e::_reset_state_at_world(Vector2i world_position) {
    Ref<GameStateData> state = _game_state();
    state->reset_for_tests();
    state->player_map_position = world_position;
    state->set_travel_mode(WorldTileTypes::TravelMode::FOOT);
    state->clear_encounter();
    return state;
}

void TestCityWorldE2e::_cleanup_created_state() {
    if (_created_game_state != nullptr) {
        _created_game_state->queue_free();
        _created_game_state = nullptr;
    }
}

void TestCityWorldE2e::_press_key(Ref<Node> node, Int keycode) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->keycode = keycode;
    event->physical_keycode = keycode;
    event->pressed = true;
    event->echo = false;
    node->_unhandled_input(event);
}

Ref<WorldMapView> TestCityWorldE2e::_load_world_map() {
    Ref<PackedScene> packed_scene =
        cast<PackedScene>(ResourceLoader::load("res://scenes/map/world_map.tscn"_s, ""_s, ResourceLoader::CACHE_MODE_IGNORE_DEEP));
    assert_true(packed_scene != nullptr, "world_map.tscn konnte nicht geladen werden"_s);
    Ref<WorldMapView> scene = cast<WorldMapView>(packed_scene->instantiate());
    assert_true(scene != nullptr, "world_map.tscn hat keinen WorldMapView"_s);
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

Ref<CityMapData> TestCityWorldE2e::_load_city_data(String city_id) {
    Ref<CityMapLoader> loader = make<CityMapLoader>();
    Ref<CityMapData> map_data = loader->load_city(city_id);
    assert_true(map_data != nullptr, loader->last_error);
    return map_data;
}

Ref<WorldMapView> TestCityWorldE2e::_enter_city_via_b(Dictionary city) {
    Ref<GameStateData> state = _reset_state_at_world(city["world"_s].to<Vector2i>());
    Ref<WorldMapView> world_scene = _load_world_map();
    _press_key(world_scene, KEY_B);
    assert_eq(world_scene->last_enter_result, WorldMapView::ENTER_RESULT_ENTERED);
    assert_true(state->is_in_location());
    assert_eq(state->current_area_id, city["area_id"_s]);
    assert_eq(state->player_local_position, city["entry"_s]);
    assert_eq(state->saved_world_position, city["world"_s]);
    assert_eq(state->player_map_position, city["world"_s]);
    assert_eq(state->get_travel_mode(), WorldTileTypes::TravelMode::FOOT);
    assert_false(state->has_pending_encounter());
    return world_scene;
}

void TestCityWorldE2e::test_each_city_enters_from_verified_world_coordinate_with_b() {
    for (Dictionary city : CITIES()) {
        Ref<WorldMapView> world_scene = _enter_city_via_b(city);
        world_scene->queue_free();
    }
    _cleanup_created_state();
}

void TestCityWorldE2e::test_each_city_exit_abort_and_confirm_return_to_same_world_position() {
    for (Dictionary city : CITIES()) {
        Ref<GameStateData> state = _reset_state_at_world(city["world"_s].to<Vector2i>());
        state->enter_location(city["area_id"_s].to<Int>(), city["entry"_s].to<Vector2i>());
        assert_true(state->is_in_location());
        state->leave_location();
        assert_false(state->is_in_location());
        assert_eq(state->current_area_id, GameStateData::AREA_OVERWORLD);
        assert_eq(state->player_map_position, city["world"_s]);
        assert_eq(state->saved_world_position, city["world"_s]);
        assert_eq(state->get_travel_mode(), WorldTileTypes::TravelMode::FOOT);
        assert_false(state->has_pending_encounter());
    }
    _cleanup_created_state();
}

void TestCityWorldE2e::test_city_player_movement_collision_and_npc_blocking() {
    Ref<CityMapData> map_data = _load_city_data("trisdic"_s);
    Ref<CityPlayerController> player = make<CityPlayerController>();
    player->configure(map_data, Vector2i(17, 36));
    assert_eq(player->try_move(Vector2i::UP), CityPlayerController::RESULT_MOVED);
    assert_eq(player->map_position, Vector2i(17, 35));
    // (26|34) ist Tile 8, rechts davon Tile 9 -- von Z. 210 ausdruecklich
    // ausgenommen (`ORJ=9`). Vorher stand hier (23|35) -> (24|35), beide
    // Tile 4 und in Wahrheit begehbar (siehe
    // docs/tablet_quest_analysis.md Abschnitt 8).
    player->map_position = Vector2i(26, 34);
    assert_eq(player->try_move(Vector2i::RIGHT), CityPlayerController::RESULT_BLOCKED);
    assert_eq(player->map_position, Vector2i(26, 34));
    player->map_position = Vector2i(13, 25);
    assert_eq(player->try_move(Vector2i::UP), CityPlayerController::RESULT_BLOCKED);
    assert_eq(player->map_position, Vector2i(13, 25));
}

// Abweichung Nr. 359: das Fenster klemmt nicht am Kartenrand.
void TestCityWorldE2e::test_city_viewport_always_centers_the_player() {
    Ref<CityMapRenderer> renderer = make<CityMapRenderer>();
    for (Vector2i position : array_of<Vector2i>({Vector2i(0, 0), Vector2i(17, 20), Vector2i(33, 14), Vector2i(34, 42)})) {
        assert_eq(renderer->_compute_viewport_origin(position) + Vector2i(5, 5), position);
    }
}

// Rechts von Spalte 34 folgt die naechste Speicherzeile. Am Original in
// Ackbah auf (33|14) gesehen: neben (34|19) steht noch ein Sandfeld.
void TestCityWorldE2e::test_the_window_reads_on_into_the_next_map_row() {
    Ref<CityMapData> map_data = _load_city_data("ackbah"_s);
    assert_eq(map_data->wrap_position(Vector2i(35, 19)), Vector2i(0, 20));
    assert_eq(map_data->wrap_position(Vector2i(-1, 20)), Vector2i(34, 19));
    assert_eq(map_data->wrap_position(Vector2i(3, -1)), Vector2i(-1, -1));
    assert_eq(map_data->wrap_position(Vector2i(3, 43)), Vector2i(-1, -1));
    Ref<ViewportVisibility> sight = ViewportVisibilityService::compute_for_city(map_data, Vector2i(33, 14));
    assert_true(sight->is_visible(Vector2i(35, 19)));
}

// Die alte Platzhalterszene `scenes/locations/trisdic.tscn` ist am
// 2026-08-13 geloescht worden (siehe docs/port_vs_original_deviations.md
// Nr. 52.4) -- sie war seit dem Umstieg auf CityController unerreichbar.
// Der Test bleibt: er haelt fest, dass die Registrierung auf die
// Stadtszene zeigt und nicht wieder auf einen Ortspfad umgebogen wird.
void TestCityWorldE2e::test_location_registry_points_at_the_city_scene() {
    Ref<LocationRegistry::LookupResult> result = LocationRegistry::lookup(12, Vector2i(79, 49));
    assert_eq(result->scene_path, "res://scenes/cities/trisdic.tscn"_s);
    assert_false(
        ResourceLoader::exists("res://scenes/locations/trisdic.tscn"_s),
        "die alte Platzhalterszene ist geloescht und darf nicht wiederkehren"_s);
}

static const ClassBinder<TestCityWorldE2e> binder_TestCityWorldE2e(
    "TestCityWorldE2e", "res://tests/test_city_world_e2e.gd", [](ClassInfo& c) {
        c.test(
            "test_each_city_enters_from_verified_world_coordinate_with_b",
            &TestCityWorldE2e::test_each_city_enters_from_verified_world_coordinate_with_b);
        c.test(
            "test_each_city_exit_abort_and_confirm_return_to_same_world_position",
            &TestCityWorldE2e::test_each_city_exit_abort_and_confirm_return_to_same_world_position);
        c.test(
            "test_city_player_movement_collision_and_npc_blocking",
            &TestCityWorldE2e::test_city_player_movement_collision_and_npc_blocking);
        c.test("test_city_viewport_always_centers_the_player", &TestCityWorldE2e::test_city_viewport_always_centers_the_player);
        c.test("test_the_window_reads_on_into_the_next_map_row", &TestCityWorldE2e::test_the_window_reads_on_into_the_next_map_row);
        c.test("test_location_registry_points_at_the_city_scene", &TestCityWorldE2e::test_location_registry_points_at_the_city_scene);
    });

}  // namespace ddd
