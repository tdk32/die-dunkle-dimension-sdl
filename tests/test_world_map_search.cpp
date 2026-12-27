// Uebersetzt aus tests/test_world_map_search.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/map/world_map_view.h"
#include "game/map/world_player.h"
#include "game/map/world_tile_types.h"
#include "game/ui/ddd_bitmap_label.h"
#include "game/ui/ingame_screen.h"
#include "game/world/world_encounter_data.h"
#include "game/world/world_turn_processor.h"

namespace ddd {

// Prueft die Weltkarten-Verdrahtung der SUCHEN-Taste "S" (siehe
// scripts/map/world_search_service.gd fuer die Regel-/Quellenherleitung).
// Reine Verdrahtungstests -- die eigentliche Fundlogik wird bereits in
// tests/test_world_search_service.gd geprueft.
class TestWorldMapSearch : public McpTestSuite {
    DDD_CLASS(TestWorldMapSearch, McpTestSuite)
public:
    Ref<GameStateData> _created_game_state;

    String suite_name() override;
    Ref<SceneTree> _scene_tree();
    Ref<GameStateData> _game_state();
    Ref<GameStateData> _reset_state();
    void _cleanup_created_state();
    Ref<WorldMapView> _load_world_scene();
    void _press_key(Ref<WorldMapView> scene, Int keycode);
    void test_s_key_finds_treasure_and_credits_gold();
    void test_s_key_at_ordinary_position_shows_nichts_and_does_not_move_player();
    void test_the_search_output_has_no_blank_line_in_it();
    void test_du_findest_is_yellow_like_its_control_byte();
    void test_s_key_costs_a_turn_but_does_not_move();
    void test_s_key_blocked_during_encounter();
};

String TestWorldMapSearch::suite_name() {
    return "world_map_search"_s;
}

Ref<SceneTree> TestWorldMapSearch::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<GameStateData> TestWorldMapSearch::_game_state() {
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

Ref<GameStateData> TestWorldMapSearch::_reset_state() {
    Ref<GameStateData> state = _game_state();
    assert_true(state != nullptr, "GameState ist nicht verfuegbar"_s);
    state->reset_for_tests();
    return state;
}

void TestWorldMapSearch::_cleanup_created_state() {
    if (_created_game_state != nullptr) {
        _created_game_state->queue_free();
        _created_game_state = nullptr;
    }
}

// `CACHE_MODE_IGNORE_DEEP`, nicht `load()`: ein einfaches `load()` liefert
// die zuletzt kompilierte Fassung von `world_map_view.gd` mitsamt seiner
// Abhaengigkeiten, und die Suite misst dann den Stand von vorhin. Am
// 2026-08-22 hat genau das eine korrigierte Zeilenbilanz als Fehlschlag
// ausgewiesen (siehe feedback_godot_editor_script_cache_staleness).
Ref<WorldMapView> TestWorldMapSearch::_load_world_scene() {
    Ref<PackedScene> packed_scene =
        cast<PackedScene>(ResourceLoader::load("res://scenes/map/world_map.tscn"_s, ""_s, ResourceLoader::CACHE_MODE_IGNORE_DEEP));
    assert_true(packed_scene != nullptr, "world_map.tscn konnte nicht geladen werden"_s);
    Ref<WorldMapView> scene = cast<WorldMapView>(packed_scene->instantiate());
    assert_true(scene != nullptr, "world_map.tscn hat kein WorldMapView-Skript"_s);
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

void TestWorldMapSearch::_press_key(Ref<WorldMapView> scene, Int keycode) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->keycode = keycode;
    event->physical_keycode = keycode;
    event->pressed = true;
    event->echo = false;
    scene->_unhandled_input(event);
}

void TestWorldMapSearch::test_s_key_finds_treasure_and_credits_gold() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->character->gold = 0;
    state->player_map_position = Vector2i(45, 138);
    Ref<WorldMapView> scene = _load_world_scene();
    // Ohne Wartezeit laeuft die Punktausgabe synchron durch (siehe
    // WorldMapView.search_dot_delay_scale) -- sonst stuende zum
    // Pruefzeitpunkt erst "SUCHEN" im Fenster.
    scene->search_dot_delay_scale = 0.0;
    _press_key(scene, KEY_S);
    assert_eq(state->character->gold, 1000);
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(scene->get_ingame_screen()->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    assert_contains(label->text.replace("\n"_s, ""_s), "1000 GOLDSTÜCKE!"_s);
    // Nr. 450: Z. 431 springt nach Z. 257, dort steht ein `SYS5681`.
    TypedArray<String> lines = scene->get_ingame_screen()->_message_lines;
    assert_eq(lines[lines.find("1000 GOLDSTÜCKE!"_s) + 1], ""_s);
    assert_eq(lines.back(), IngameScreen::MOVEMENT_CURSOR);
    assert_eq(lines.find("1000 GOLDSTÜCKE!"_s), lines.size() - 3, str(lines));
    scene->queue_free();
    _cleanup_created_state();
}

void TestWorldMapSearch::test_s_key_at_ordinary_position_shows_nichts_and_does_not_move_player() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->player_map_position = Vector2i(65, 89);
    Ref<WorldMapView> scene = _load_world_scene();
    scene->search_dot_delay_scale = 0.0;
    Vector2i position_before = scene->get_player()->map_position;
    _press_key(scene, KEY_S);
    assert_eq(scene->get_player()->map_position, position_before, "SUCHEN darf den Spieler nicht bewegen"_s);
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(scene->get_ingame_screen()->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    assert_contains(label->text, "NICHTS."_s);
    scene->queue_free();
    _cleanup_created_state();
}

// Die Zeilenbilanz der Suche (twna Z. 426/438/439, danach Z. 4 der
// Hauptschleife). Abgezaehlt vom Original, beginnend bei der Cursorzeile:
//
//     426  PRINT"SUCHEN"; + fuenf Punkte   -> in die BESTEHENDE Cursorzeile
//          SYS5681 / PRINT "DU FINDEST"    -> eine neue Zeile
//          SYS5681                         -> noch eine
//     438  PRINT"NICHTS."                  -> ohne eigenen Zeilenwechsel
//     439  GOTO4, Z. 4 setzt den Cursor    -> eine neue Zeile
//
// Macht drei neue Zeilen und keine Leerzeile dazwischen. Der Port hatte
// bis zum 2026-08-22 eine vierte (`push_blank_line()` vor "DU FINDEST"),
// die ganze Ausgabe stand damit eine Zeile zu hoch.
void TestWorldMapSearch::test_the_search_output_has_no_blank_line_in_it() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->player_map_position = Vector2i(65, 89);
    Ref<WorldMapView> scene = _load_world_scene();
    scene->search_dot_delay_scale = 0.0;
    _press_key(scene, KEY_S);
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(scene->get_ingame_screen()->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    PackedStringArray lines = label->text.split("\n"_s);
    Int last = lines.size() - 1;
    assert_true(lines[last].begins_with(IngameScreen::MOVEMENT_CURSOR), "unterste Zeile ist die Cursorzeile, ist aber: %s"_s % lines[last]);
    assert_eq(lines[last - 1], "NICHTS."_s);
    assert_eq(lines[last - 2], "DU FINDEST"_s);
    // Nr. 308a, am Original gemessen: `▶SUCHEN.....` -- die Kopfzeile
    // haengt an der Cursorzeile; der Port ersetzte sie bis Nr. 308 (`assert_contains`
    // hatte das nicht gesehen).
    assert_eq(lines[last - 3], IngameScreen::MOVEMENT_CURSOR + "SUCHEN....."_s, "war: %s"_s % array({lines}));
    scene->queue_free();
    _cleanup_created_state();
}

// `{9E}` in Z. 426 ist Gelb. Die Stadtvariante derselben Originalzeile
// (`CityController._perform_search()`, twnd-twnj Z. 3201) faerbte laengst,
// die Weltkarte bis zum 2026-08-22 nicht -- zwei Umsetzungen einer Regel.
void TestWorldMapSearch::test_du_findest_is_yellow_like_its_control_byte() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->player_map_position = Vector2i(65, 89);
    Ref<WorldMapView> scene = _load_world_scene();
    scene->search_dot_delay_scale = 0.0;
    _press_key(scene, KEY_S);
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(scene->get_ingame_screen()->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    PackedStringArray lines = label->text.split("\n"_s);
    Int index = lines.size() - 3;
    assert_eq(lines[index], "DU FINDEST"_s, "falsche Zeile geprueft"_s);
    assert_eq(label->line_colors[index], IngameScreen::PROMPT_COLOR());
    // Nr. 421, am Original gemessen (Farb-RAM): eine PETSCII-Farbe gilt bis zur
    // naechsten, `NICHTS.` erbt das Gelb. Erst Z. 9 setzt mit `{05}` wieder Weiss.
    assert_eq(label->line_colors[lines.size() - 2], IngameScreen::PROMPT_COLOR(), "\"NICHTS.\""_s);
    assert_ne(label->line_colors[lines.size() - 1], IngameScreen::PROMPT_COLOR(), "die Cursorzeile ist weiss"_s);
    scene->queue_free();
    _cleanup_created_state();
}

// KORRIGIERT 2026-08-20 (zeilenweiser Abgleich `twna`). Hier stand
// `test_s_key_does_not_consume_a_world_turn()` mit der Begruendung
// "Z. 439 GOTO4 ohne Zug-Subroutine" -- dieselbe Fehllesung, die Nr. 79
// schon fuer die Positionsabfrage aufgeloest hat: `GOTO4` IST der Zug.
//
// Der Test war doppelt wertlos. Er schrieb eine Aussage fest, der der
// Portcode seit langem widersprach (`_perform_search()` ruft
// `_process_turn_and_encounter()`), und er ist trotzdem gruen gewesen --
// weil er `search_dot_delay_scale` nicht auf 0 setzte: die
// Punkteanimation haengt an einem `await`, und der Zug faellt erst
// dahinter. Gemessen wurde also der Zustand VOR dem Zug.
void TestWorldMapSearch::test_s_key_costs_a_turn_but_does_not_move() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->player_map_position = Vector2i(65, 89);
    Ref<WorldMapView> scene = _load_world_scene();
    // Ohne diese Null laeuft _perform_search() in ein `await` und der
    // Zugteil kommt in dieser Testmethode nie an.
    scene->search_dot_delay_scale = 0.0;
    Int turns_before = scene->get_turn_processor()->get_turn_count();
    Vector2i position_before = scene->get_player()->map_position;
    _press_key(scene, KEY_S);
    assert_eq(scene->get_turn_processor()->get_turn_count(), turns_before + 1, "Z. 439 endet auf GOTO4, und Z. 4 ist der Rundenkopf"_s);
    assert_eq(scene->get_player()->map_position, position_before, "SUCHEN bewegt nicht"_s);
    scene->queue_free();
    _cleanup_created_state();
}

void TestWorldMapSearch::test_s_key_blocked_during_encounter() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->character->gold = 0;
    state->player_map_position = Vector2i(45, 138);
    Ref<WorldEncounterData> encounter = make<WorldEncounterData>("test_encounter"_s);
    encounter->enemy_name = "Moorleichen"_s;
    encounter->enemy_count = 1;
    encounter->terrain_id = WorldTileTypes::Id::TERRAIN_SWAMP;
    encounter->world_position = Vector2i(45, 138);
    encounter->player_level = 1;
    state->begin_encounter(encounter);
    Ref<WorldMapView> scene = _load_world_scene();
    _press_key(scene, KEY_S);
    assert_eq(state->character->gold, 0, "SUCHEN darf waehrend einer laufenden Begegnung nicht ausgefuehrt werden"_s);
    scene->queue_free();
    _cleanup_created_state();
}

static const ClassBinder<TestWorldMapSearch> binder_TestWorldMapSearch(
    "TestWorldMapSearch", "res://tests/test_world_map_search.gd", [](ClassInfo& c) {
        c.test("test_s_key_finds_treasure_and_credits_gold", &TestWorldMapSearch::test_s_key_finds_treasure_and_credits_gold);
        c.test(
            "test_s_key_at_ordinary_position_shows_nichts_and_does_not_move_player",
            &TestWorldMapSearch::test_s_key_at_ordinary_position_shows_nichts_and_does_not_move_player);
        c.test("test_the_search_output_has_no_blank_line_in_it", &TestWorldMapSearch::test_the_search_output_has_no_blank_line_in_it);
        c.test("test_du_findest_is_yellow_like_its_control_byte", &TestWorldMapSearch::test_du_findest_is_yellow_like_its_control_byte);
        c.test("test_s_key_costs_a_turn_but_does_not_move", &TestWorldMapSearch::test_s_key_costs_a_turn_but_does_not_move);
        c.test("test_s_key_blocked_during_encounter", &TestWorldMapSearch::test_s_key_blocked_during_encounter);
    });

}  // namespace ddd
