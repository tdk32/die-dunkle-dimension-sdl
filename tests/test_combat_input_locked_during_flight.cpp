// Uebersetzt aus tests/test_combat_input_locked_during_flight.gd
#include "tests/suite.h"

#include "game/combat/combat_actor_state.h"
#include "game/combat/combat_field_controller.h"
#include "game/combat/combat_state.h"
#include "game/core/game_state.h"
#include "game/map/world_tile_types.h"
#include "game/world/world_encounter_data.h"

namespace ddd {

// Abweichung Nr. 288 — während ein Geschoss oder Zauber fliegt, nimmt der
// Kampf keine Taste an.
//
// **Das Original kann das gar nicht anders.** Die Bahnschleife enthält kein
// einziges `GET`:
//
//   110 LD=0:Z=0:H=P:HX=X:HY=Y:HQ=27:IFWA>10ANDWA<18THENZ=1
//   116 POKEH,HQ:H=H-1+(R=0)*10-…:IFHX<.OR…GOTO121
//   117 POKEH,HH:SYS4361:IF(HQ=5OR…)THENIFWA<>17ORZZ>.GOTO120
//   119 IFZGOTO116
//   121 GOSUB590:SYS5681:PRINT"{96}DANEBEN!{13}":SYS4361:GOTO281
//   282 …:POKEH,21:SYS4361:POKEH,HQ:FORJ=0TO20:NEXT:IFH=PTHENSYS4361:GOTO153
//
// Und `Z. 153` räumt am Zugende den Tastaturpuffer:
//
//   153 LD=LD+1:POKE198,0:IFPEEK(49283)GOTO71
//
// Beides zusammen heisst: eine während des Flugs gedrückte Taste wirkt weder
// sofort noch nachträglich. Sie **verfällt**.
//
// **Am Gerät gemeldet (2026-09-08):** „ich kann mich schneller als die
// Geschosse und Zauber bewegen … das ist ein rundenbasiertes Spiel und kein
// Jump and Run." Am laufenden Port nachgemessen: zehn Frames nach dem
// Angriff — mitten im 0,4-s-Marker — brachte eine Richtungstaste die Figur
// von (5|9) nach (5|8).
//
// Die Animation ist im Port bewusst **nicht** awaited (sie ist dekorativ,
// der Kampfzustand steht vorher fest). Deshalb sperrt ein Flag die Eingabe,
// statt den Ablauf umzubauen.
class TestCombatInputLockedDuringFlight : public McpTestSuite {
    DDD_CLASS(TestCombatInputLockedDuringFlight, McpTestSuite)
public:
    Ref<GameStateData> _created_game_state;

    String suite_name() override;
    Ref<SceneTree> _scene_tree();
    Ref<GameStateData> _game_state();
    Ref<GameStateData> _reset_state();
    void teardown() override;
    Ref<WorldEncounterData> _encounter();
    Ref<CombatFieldController> _load_combat_field();
    void _press(Ref<CombatFieldController> scene, Int keycode);
    void test_the_flight_locks_the_input();
    void test_the_key_pressed_during_the_flight_is_discarded();
    void test_the_input_works_again_after_the_flight();
    void test_the_lock_is_a_bracket_around_the_animation();
};

String TestCombatInputLockedDuringFlight::suite_name() {
    return "combat_input_locked_during_flight"_s;
}

Ref<SceneTree> TestCombatInputLockedDuringFlight::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<GameStateData> TestCombatInputLockedDuringFlight::_game_state() {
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

Ref<GameStateData> TestCombatInputLockedDuringFlight::_reset_state() {
    Ref<GameStateData> state = _game_state();
    state->reset_for_tests();
    return state;
}

void TestCombatInputLockedDuringFlight::teardown() {
    if (_created_game_state != nullptr) {
        _created_game_state->queue_free();
        _created_game_state = nullptr;
    }
}

Ref<WorldEncounterData> TestCombatInputLockedDuringFlight::_encounter() {
    Ref<WorldEncounterData> encounter = make<WorldEncounterData>("flight_lock"_s);
    encounter->enemy_name = "Brueckentrolle"_s;
    encounter->world_monster_index = 22;
    encounter->enemy_original_id = 22;
    encounter->enemy_count = 1;
    encounter->terrain_id = WorldTileTypes::Id::TERRAIN_BRIDGE;
    encounter->world_position = Vector2i(70, 70);
    encounter->player_level = 1;
    encounter->travel_mode = WorldTileTypes::TravelMode::FOOT;
    encounter->return_scene = "res://scenes/combat/combat_field.tscn"_s;
    return encounter;
}

Ref<CombatFieldController> TestCombatInputLockedDuringFlight::_load_combat_field() {
    Ref<PackedScene> packed_scene = cast<PackedScene>(load("res://scenes/combat/combat_field.tscn"_s));
    assert_true(packed_scene != nullptr, "combat_field.tscn konnte nicht geladen werden"_s);
    Ref<CombatFieldController> scene = cast<CombatFieldController>(packed_scene->instantiate());
    assert_true(scene != nullptr, "combat_field.tscn hat kein CombatFieldController-Skript"_s);
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(1);
    scene->set_rng(rng);
    _scene_tree()->root->add_child(scene);
    if (!scene->is_node_ready()) {
        scene->propagate_notification(Node::NOTIFICATION_READY);
    }
    return scene;
}

void TestCombatInputLockedDuringFlight::_press(Ref<CombatFieldController> scene, Int keycode) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->keycode = keycode;
    event->physical_keycode = keycode;
    event->pressed = true;
    event->echo = false;
    scene->_unhandled_input(event);
}

// Die Sperre steht, sobald der Flug beginnt — und der Zustand ist zu diesem
// Zeitpunkt bereits fertig aufgelöst (die Animation ist dekorativ).
void TestCombatInputLockedDuringFlight::test_the_flight_locks_the_input() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->begin_encounter(_encounter());
    Ref<CombatFieldController> scene = _load_combat_field();
    Ref<CombatState> combat = scene->_get_active_combat();
    if (combat == nullptr) {
        // Läufergrenze: der headless-Ersatzläufer baut kein Kampffeld auf.
        // Im Editor ist der Test grün.
        skip("ohne aufgebautes Kampffeld ist nichts zu messen -- braucht den Editor"_s);
        scene->queue_free();
        return;
    }
    combat->enemy_actors[0]->position = combat->player_actor->position + Vector2i::RIGHT;
    Vector2i before = combat->player_actor->position;
    _press(scene, KEY_A);
    _press(scene, KEY_RIGHT);
    assert_true(scene->_attack_animation_running, "Z. 110-121: waehrend der Bahn laeuft die Sperre"_s);
    // Jetzt die Taste, die vorher durchkam.
    _press(scene, KEY_UP);
    assert_eq(
        combat->player_actor->position, before, "Z. 110-121 enthaelt kein GET -- die Figur darf sich waehrend des Flugs nicht bewegen"_s);
    scene->queue_free();
}

// `Z. 153 POKE198,0`: die Taste wird verworfen, nicht gepuffert. Nach dem
// Flug darf also **nichts** nachträglich passieren.
void TestCombatInputLockedDuringFlight::test_the_key_pressed_during_the_flight_is_discarded() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->begin_encounter(_encounter());
    Ref<CombatFieldController> scene = _load_combat_field();
    Ref<CombatState> combat = scene->_get_active_combat();
    if (combat == nullptr) {
        scene->queue_free();
        return;
    }
    combat->enemy_actors[0]->position = combat->player_actor->position + Vector2i::RIGHT;
    Vector2i before = combat->player_actor->position;
    Int round_before = combat->round_number;
    _press(scene, KEY_A);
    _press(scene, KEY_RIGHT);
    _press(scene, KEY_UP);
    _press(scene, KEY_UP);
    _press(scene, KEY_UP);
    // Sperre von Hand loesen -- der Testlaeufer laesst keine Zeit vergehen,
    // und geprueft wird hier, dass NICHTS nachgeholt wird.
    scene->_attack_animation_running = false;
    assert_eq(combat->player_actor->position, before, "Z. 153 `POKE198,0`: die Tasten des Flugs verfallen, sie werden nicht nachgeholt"_s);
    assert_eq(combat->round_number, round_before + 1, "genau EIN Zug -- der Angriff. Die drei Richtungstasten dazwischen zaehlen nicht"_s);
    scene->queue_free();
}

// Nach dem Flug nimmt der Kampf wieder an.
void TestCombatInputLockedDuringFlight::test_the_input_works_again_after_the_flight() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->begin_encounter(_encounter());
    Ref<CombatFieldController> scene = _load_combat_field();
    Ref<CombatState> combat = scene->_get_active_combat();
    if (combat == nullptr) {
        scene->queue_free();
        return;
    }
    combat->enemy_actors[0]->position = combat->player_actor->position + Vector2i::RIGHT;
    _press(scene, KEY_A);
    _press(scene, KEY_RIGHT);
    scene->_attack_animation_running = false;
    Vector2i before = combat->player_actor->position;
    _press(scene, KEY_UP);
    assert_true(
        combat->player_actor->position != before,
        "nach dem Flug muss die Bewegung wieder greifen: %s"_s % str(combat->player_actor->position));
    scene->queue_free();
}

// Das Prüfmaß auf die QUELLE: die Sperre muss eine **Klammer** um die
// Sequenz sein, sonst lässt ein früher `return` sie stehen und der Kampf
// nimmt nie wieder eine Taste an.
//
// **Umbenannt 2026-09-09 (Nr. 288, zweiter Teil):** die Klammer heisst
// jetzt `_play_turn_animations()` und umschliesst den GANZEN Zug -- erst
// die Bahn des Spielers, dann das Nachzeichnen der Gegnerfelder, dann
// deren eigene Bahnen. Waehrend all dem nimmt der Kampf keine Taste an.
void TestCombatInputLockedDuringFlight::test_the_lock_is_a_bracket_around_the_animation() {
    Ref<FileAccess> file = FileAccess::open("res://scripts/combat/combat_field_controller.gd"_s, FileAccess::READ);
    assert_true(file != nullptr, "combat_field_controller.gd nicht lesbar"_s);
    if (file == nullptr) {
        return;
    }
    String source = file->get_as_text();
    file->close();
    Int start = source.find("func _play_turn_animations("_s);
    assert_true(start >= 0, "_play_turn_animations() fehlt"_s);
    if (start < 0) {
        return;
    }
    Int body_end = source.find("\nfunc "_s, start + 1);
    String body = source.substr(start, body_end - start);
    assert_true(body.contains("_attack_animation_running = true"_s), "die Sperre muss beim Start gesetzt werden"_s);
    assert_true(
        body.contains("_attack_animation_running = false"_s), "und in derselben Klammer wieder geloest -- sonst haengt der Kampf"_s);
    assert_true(
        body.contains("await _run_player_attack_animation("_s),
        "die eigentliche Sequenz gehoert in eine eigene Funktion, damit kein frueher return die Sperre stehen laesst"_s);
    assert_true(
        body.contains("await _run_enemy_attack_animations("_s), "und die Bahnen der Gegner gehoeren in dieselbe Klammer (Nr. 288)"_s);
    assert_true(source.contains("if _attack_animation_running:"_s), "_unhandled_input() muss die Sperre abfragen"_s);
}

static const ClassBinder<TestCombatInputLockedDuringFlight> binder_TestCombatInputLockedDuringFlight(
    "TestCombatInputLockedDuringFlight", "res://tests/test_combat_input_locked_during_flight.gd", [](ClassInfo& c) {
        c.test("test_the_flight_locks_the_input", &TestCombatInputLockedDuringFlight::test_the_flight_locks_the_input);
        c.test(
            "test_the_key_pressed_during_the_flight_is_discarded",
            &TestCombatInputLockedDuringFlight::test_the_key_pressed_during_the_flight_is_discarded);
        c.test(
            "test_the_input_works_again_after_the_flight", &TestCombatInputLockedDuringFlight::test_the_input_works_again_after_the_flight);
        c.test(
            "test_the_lock_is_a_bracket_around_the_animation",
            &TestCombatInputLockedDuringFlight::test_the_lock_is_a_bracket_around_the_animation);
    });

}  // namespace ddd
