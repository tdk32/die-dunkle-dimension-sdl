// Uebersetzt aus tests/test_poison_death_flow.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/death/death_cause_data.h"
#include "game/death/death_state.h"
#include "game/map/world_map_view.h"
#include "game/map/world_player.h"
#include "game/map/world_tile_types.h"
#include "game/map/world_viewport_renderer.h"
#include "game/world/world_turn_processor.h"
#include "game/world/world_turn_result.h"

namespace ddd {

// Prueft den Gifttod-Ablauf ueber WorldMapView -> WorldTurnProcessor ->
// GameStateData.request_death() (siehe docs/world_death_integration.md).
class TestPoisonDeathFlow : public McpTestSuite {
    DDD_CLASS(TestPoisonDeathFlow, McpTestSuite)
public:
    Ref<GameStateData> _created_game_state;

    String suite_name() override;
    Ref<SceneTree> _scene_tree();
    Ref<GameStateData> _game_state();
    Ref<GameStateData> _reset_state();
    void _cleanup_created_state();
    Ref<WorldMapView> _load_world_scene();
    void _press_key(Ref<WorldMapView> scene, Int keycode);
    Int _find_poison_death_seed();
    void test_poison_death_sets_central_death_state_exactly_once();
    void test_no_further_world_turn_or_encounter_after_poison_death();
    Task<void> test_the_event_marker_survives_a_scene_change();
};

String TestPoisonDeathFlow::suite_name() {
    return "poison_death_flow"_s;
}

Ref<SceneTree> TestPoisonDeathFlow::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<GameStateData> TestPoisonDeathFlow::_game_state() {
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

Ref<GameStateData> TestPoisonDeathFlow::_reset_state() {
    Ref<GameStateData> state = _game_state();
    assert_true(state != nullptr, "GameState ist nicht verfuegbar"_s);
    state->reset_for_tests();
    return state;
}

void TestPoisonDeathFlow::_cleanup_created_state() {
    if (_created_game_state != nullptr) {
        _created_game_state->queue_free();
        _created_game_state = nullptr;
    }
}

Ref<WorldMapView> TestPoisonDeathFlow::_load_world_scene() {
    Ref<PackedScene> packed_scene = cast<PackedScene>(load("res://scenes/map/world_map.tscn"_s));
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

void TestPoisonDeathFlow::_press_key(Ref<WorldMapView> scene, Int keycode) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->keycode = keycode;
    event->physical_keycode = keycode;
    event->pressed = true;
    event->echo = false;
    scene->_unhandled_input(event);
}

// Analog zu test_game_state.gd::_find_death_trigger_seed(), aber mit
// maximalem Giftfaktor und ausreichend Nahrung, damit ausschliesslich Gift
// als Todesursache in Frage kommt.
Int TestPoisonDeathFlow::_find_poison_death_seed() {
    for (Int seed_value = 0; seed_value < 300; ++seed_value) {
        Ref<WorldTurnProcessor> probe = make<WorldTurnProcessor>();
        probe->rng->set_seed(seed_value);
        Ref<CharacterData> probe_character = make<CharacterData>();
        probe_character->vitality = 1;
        probe_character->vitality_max = 99;
        probe_character->poison_level = 9;
        probe_character->food = 50;
        Ref<WorldTurnResult> result = probe->process_turn(probe_character, WorldTileTypes::Id::TERRAIN_GRASSLAND);
        if (result->is_dead) {
            assert_eq(result->death_cause, WorldTurnResult::DeathCause::POISON);
            return seed_value;
        }
    }
    assert_true(false, "kein toedlicher Giftseed innerhalb von 300 Versuchen gefunden"_s);
    return -1;
}

void TestPoisonDeathFlow::test_poison_death_sets_central_death_state_exactly_once() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->character->level = 1;
    state->character->vitality = 99;
    state->character->vitality_max = 99;
    state->character->food = 50;
    state->player_map_position = Vector2i(65, 89);
    Ref<WorldMapView> scene = _load_world_scene();
    // Nr. 79.4: das Laden der Weltkarte laeuft in den Rundenkopf (twna Z. 3
    // faellt auf Z. 4 durch) -- ein Charakter mit 1 Vitalitaet und Gift 9
    // stuerbe also schon beim Aufbau der Szene. Dieser Test will den Tod
    // DURCH DEN SCHRITT messen, deshalb erst danach scharf stellen.
    state->character->vitality = 1;
    state->character->poison_level = 9;
    Int seed_value = _find_poison_death_seed();
    Ref<WorldTurnProcessor> processor = make<WorldTurnProcessor>();
    processor->rng->set_seed(seed_value);
    scene->set_turn_processor(processor);
    Array received = array({0});
    Callable handler = lambda(this, [=, this](Variant _result) mutable -> void { received.set(0, received[0] + 1); });
    state->death_triggered.connect(handler);
    _press_key(scene, KEY_RIGHT);
    state->death_triggered.disconnect(handler);
    assert_true(scene->is_player_dead());
    assert_true(state->death_state->is_dead());
    assert_eq(state->death_state->cause, DeathCauseData::Cause::POISON);
    assert_eq(state->death_state->source_context, "world_turn"_s);
    assert_true(state->death_state->world_turn_aborted);
    assert_false(state->death_state->combat_aborted);
    assert_eq(received[0], 1, "genau ein Death-Signal erwartet"_s);
    scene->queue_free();
    _cleanup_created_state();
}

void TestPoisonDeathFlow::test_no_further_world_turn_or_encounter_after_poison_death() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->character->level = 1;
    state->character->vitality = 99;
    state->character->vitality_max = 99;
    state->character->food = 50;
    state->player_map_position = Vector2i(65, 89);
    Ref<WorldMapView> scene = _load_world_scene();
    // Nr. 79.4: das Laden der Weltkarte laeuft in den Rundenkopf (twna Z. 3
    // faellt auf Z. 4 durch) -- ein Charakter mit 1 Vitalitaet und Gift 9
    // stuerbe also schon beim Aufbau der Szene. Dieser Test will den Tod
    // DURCH DEN SCHRITT messen, deshalb erst danach scharf stellen.
    state->character->vitality = 1;
    state->character->poison_level = 9;
    Int seed_value = _find_poison_death_seed();
    Ref<WorldTurnProcessor> processor = make<WorldTurnProcessor>();
    processor->rng->set_seed(seed_value);
    scene->set_turn_processor(processor);
    _press_key(scene, KEY_RIGHT);
    assert_true(scene->is_player_dead());
    Int turn_count_after_death = processor->get_turn_count();
    Vector2i position_after_death = scene->get_player()->map_position;
    // Kein weiterer WorldTurn, kein Encounter, kein Szenenwechsel.
    _press_key(scene, KEY_LEFT);
    _press_key(scene, KEY_DOWN);
    _press_key(scene, KEY_RIGHT);
    assert_eq(processor->get_turn_count(), turn_count_after_death, "kein weiterer WorldTurn nach Tod"_s);
    assert_eq(scene->get_player()->map_position, position_after_death, "keine Bewegung nach Tod"_s);
    assert_false(state->has_pending_encounter(), "kein Encounter nach Tod"_s);
    scene->queue_free();
    _cleanup_created_state();
}

// Der Konsolenfehler beim Gifttod: `Parameter "data.tree" is null` aus
// `world_map_view.gd @ _play_event_marker`.
//
// Der Marker des Giftschadens (`POKE51223,13`, Z. 266) bleibt eine gute
// halbe Sekunde stehen und hängt so lange an seinem Timer. Stirbt der
// Spieler an derselben Wirkung, wechselt `DeathFlowController` in dieser
// Zeit die Szene — und die Koroutine läuft danach auf einem Knoten weiter,
// den es im Baum nicht mehr gibt.
//
// Bis zum 2026-09-10 prüfte sie nur `is_instance_valid()`. Das reicht
// nicht: ein Knoten kann **gültig und trotzdem ausserhalb des Baums**
// sein, und `erase_cell()` meldet dann genau jenen Fehler. Sichtbar war
// davon nichts, die Meldung stand aber bei jedem Gifttod in der Konsole.
//
// `_perform_gallop()` und `_run_search_animation()` in derselben Datei
// prüfen seit jeher `is_inside_tree()` — hier fehlte es.
//
// **Was dieser Test kann und was nicht.** Er stellt die Lage her, in der
// der Fehler entsteht, und belegt ihre entscheidende Eigenschaft:
// `is_inside_tree()` ist falsch, `is_instance_valid()` aber wahr — genau
// deshalb reichte die alte Prüfung nicht. **Die Konsolenmeldung selbst
// sieht er nicht**: sie hinterlässt keinen Zustand, `erase_cell()` löscht
// ausserhalb des Baums ohnehin nichts, und mit ausgebautem Fix bleibt er
// grün (am 2026-09-10 gegengeprüft). Wer die Meldung prüfen will, muss den
// Editor-Log lesen.
Task<void> TestPoisonDeathFlow::test_the_event_marker_survives_a_scene_change() {
    Ref<WorldMapView> scene = _load_world_scene();
    if (scene == nullptr) {
        co_return;
    }
    // Kurz, aber nicht null: bei 0.0 kehrt die Methode ohne `await` zurück
    // und der Fall entstünde gar nicht.
    scene->event_marker_display_seconds = 0.05;
    // Der Marker startet und wartet auf seinen Timer.
    scene->_play_event_marker(WorldMapView::POISON_MARKER_COLOR_INDEX);
    // Der Szenenwechsel: der Knoten fällt aus dem Baum, bleibt aber gültig
    // — genau die Lage, die `is_instance_valid()` nicht erkennt.
    _scene_tree()->root->remove_child(scene);
    assert_false(scene->is_inside_tree(), "der Knoten ist draussen"_s);
    assert_true(is_instance_valid(scene), "und trotzdem noch gueltig"_s);
    // Die gesetzte Markerzelle ist der Zeuge: solange sie steht, hat die
    // Koroutine `erase_cell()` NICHT aufgerufen.
    Ref<TileMapLayer> layer = scene->_effect_layer;
    assert_true(layer != nullptr, "die Effektebene steht"_s);
    if (layer == nullptr) {
        co_return;
    }
    Vector2i cell = scene->_viewport_renderer->get_center();
    assert_true(layer->get_cell_source_id(cell) >= 0, "vor dem Timer liegt der Marker auf dem Feld"_s);
    // Den Timer ablaufen lassen. Ohne die Absicherung greift hier
    // `erase_cell()` auf einen Knoten ausserhalb des Baums zu und meldet
    // `Parameter "data.tree" is null`.
    co_await _scene_tree()->create_timer(0.12)->timeout;
    assert_true(layer->get_cell_source_id(cell) >= 0, "der Marker steht noch -- ausserhalb des Baums wird nichts geloescht"_s);
    assert_true(is_instance_valid(scene), "und der Knoten uebersteht den Ablauf"_s);
    scene->queue_free();
}

static const ClassBinder<TestPoisonDeathFlow> binder_TestPoisonDeathFlow(
    "TestPoisonDeathFlow", "res://tests/test_poison_death_flow.gd", [](ClassInfo& c) {
        c.test(
            "test_poison_death_sets_central_death_state_exactly_once",
            &TestPoisonDeathFlow::test_poison_death_sets_central_death_state_exactly_once);
        c.test(
            "test_no_further_world_turn_or_encounter_after_poison_death",
            &TestPoisonDeathFlow::test_no_further_world_turn_or_encounter_after_poison_death);
        c.test("test_the_event_marker_survives_a_scene_change", &TestPoisonDeathFlow::test_the_event_marker_survives_a_scene_change);
    });

}  // namespace ddd
