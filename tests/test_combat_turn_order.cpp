// Uebersetzt aus tests/test_combat_turn_order.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/combat/combat_action.h"
#include "game/combat/combat_actor_state.h"
#include "game/combat/combat_state.h"
#include "game/core/game_state.h"
#include "game/map/world_tile_types.h"
#include "game/world/world_encounter_data.h"

namespace ddd {

// Abweichung Nr. 288, zweiter Teil — **erst fliegt das Geschoss, dann
// ziehen die Gegner.**
//
// Das Original lässt beides nacheinander laufen:
//
// ```
// 110-121  die Bahnschleife: der Marker wandert Feld für Feld
// 122-147  Trefferauswertung und Meldung
// 153/154  LD=LD+1:POKE198,0 … -- Zugende, Absprünge
// 155      IFFNR(7)=7ANDAS<AMTHENGOSUB269   Astralregeneration
// 158-217  der Gegnerzug, Bewegung in Z. 202-214
// ```
//
// Der Port löste bis zum 2026-09-09 den **ganzen** Zug synchron auf und
// spielte die Animation als Zugabe hinterher — die Gegner standen damit
// schon auf ihren neuen Feldern, während das Geschoss noch flog. Bei einem
// Fernkampfschuss über fünf Felder sind das fast zwei Sekunden
// (`PROJECTILE_STEP_SECONDS` 0,22 je Feld plus 0,4 für den Marker).
//
// `apply_player_action(action, true)` hält deshalb nach dem
// **Spielerhalbzug** an; `run_enemy_turn()` holt den zweiten nach.
class TestCombatTurnOrder : public McpTestSuite {
    DDD_CLASS(TestCombatTurnOrder, McpTestSuite)
public:
    Ref<GameStateData> _created_game_state;

    String suite_name() override;
    Ref<SceneTree> _scene_tree();
    Ref<GameStateData> _game_state();
    void _cleanup();
    Ref<WorldEncounterData> _encounter();
    Ref<CombatState> _combat(Int seed_value = 1);
    Ref<CombatAction> _wait_action(Ref<CombatState> combat);
    Dictionary _enemy_turn_footprint(Ref<CombatState> combat);
    void test_the_enemy_does_nothing_during_the_player_half_turn();
    void test_without_the_flag_the_turn_stays_in_one_piece();
    void test_a_second_run_enemy_turn_does_nothing();
    void test_the_round_counter_advances_with_the_enemy_half_turn();
    void test_an_escape_leaves_no_pending_enemy_turn();
    void test_the_controller_defers_the_enemy_turn_into_the_animation();
    void test_the_miracle_heal_also_shows_the_enemy_paths();
};

String TestCombatTurnOrder::suite_name() {
    return "combat_turn_order"_s;
}

Ref<SceneTree> TestCombatTurnOrder::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<GameStateData> TestCombatTurnOrder::_game_state() {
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

void TestCombatTurnOrder::_cleanup() {
    if (_created_game_state != nullptr) {
        _created_game_state->queue_free();
        _created_game_state = nullptr;
    }
}

Ref<WorldEncounterData> TestCombatTurnOrder::_encounter() {
    Ref<WorldEncounterData> encounter = make<WorldEncounterData>("turn_order_test"_s);
    encounter->enemy_name = "Brueckentrolle"_s;
    encounter->enemy_count = 1;
    // Grasland statt Bruecke: die Brueckenkarte ist ein schmaler Streifen,
    // auf dem `CombatMovementRules.resolve_enemy_step()` in allen drei
    // Kandidaten blockiert -- der Gegner koennte dort gar keinen Schritt tun,
    // und der Test praefte nichts.
    encounter->terrain_id = WorldTileTypes::Id::TERRAIN_GRASSLAND;
    encounter->world_position = Vector2i(70, 70);
    encounter->player_level = 3;
    encounter->travel_mode = WorldTileTypes::TravelMode::FOOT;
    encounter->return_scene = "res://scenes/combat/combat_field.tscn"_s;
    return encounter;
}

Ref<CombatState> TestCombatTurnOrder::_combat(Int seed_value) {
    Ref<GameStateData> state = _game_state();
    if (state == nullptr) {
        return nullptr;
    }
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(seed_value);
    Ref<CharacterData> character = make<CharacterData>();
    character->character_name = "TESTHELD"_s;
    character->vitality = 90;
    character->vitality_max = 90;
    character->strength = 12;
    Ref<CombatState> combat = make<CombatState>();
    combat->initialize_from_encounter(_encounter(), rng);
    combat->character = character;
    combat->game_state = state;
    return combat;
}

Ref<CombatAction> TestCombatTurnOrder::_wait_action(Ref<CombatState> combat) {
    Ref<CombatAction> action = make<CombatAction>();
    action->actor_instance_id = combat->player_actor->actor_instance_id;
    action->action_type = CombatAction::Type::WAIT;
    return action;
}

// Was der Gegnerzug HINTERLÄSST -- daran ist er zu erkennen, ohne sich auf
// eine Bewegung verlassen zu müssen: der Brückentroll greift aus der Ferne
// an, statt zu laufen, und auf einer schmalen Karte ist ohnehin jeder
// Schritt blockiert. Gemessen wird deshalb an Rundenzahl, Meldungen und
// Angriffsanimationen zugleich.
Dictionary TestCombatTurnOrder::_enemy_turn_footprint(Ref<CombatState> combat) {
    return dict(
        {{"runde"_s, combat->round_number},
         {"meldungen"_s, combat->last_enemy_turn_messages.size()},
         {"animationen"_s, combat->last_enemy_attack_animations.size()},
         {"vitalitaet"_s, combat->character != nullptr ? combat->character->vitality : -1},
         {"position"_s, combat->enemy_actors.size() > 0 ? combat->enemy_actors[0]->position : Vector2i::ZERO}});
}

// Der Kern: nach dem Spielerhalbzug hat der Gegner noch **nichts** getan.
void TestCombatTurnOrder::test_the_enemy_does_nothing_during_the_player_half_turn() {
    Ref<CombatState> combat = _combat();
    if (combat == nullptr) {
        return;
    }
    // Weit genug weg, dass ein Angriff aus der Nachbarschaft ausscheidet.
    combat->enemy_actors[0]->position = combat->player_actor->position + Vector2i(4, 0);
    Dictionary before = _enemy_turn_footprint(combat);
    combat->apply_player_action(_wait_action(combat), true);
    assert_eq(_enemy_turn_footprint(combat), before, "Z. 110-121 fliegen VOR Z. 158-217 -- der Gegner hat noch nicht gehandelt"_s);
    assert_true(combat->has_pending_enemy_turn(), "der Gegnerzug steht aus und wird geschuldet"_s);
    assert_true(combat->run_enemy_turn(), "run_enemy_turn() holt ihn nach"_s);
    assert_true(_enemy_turn_footprint(combat) != before, "und danach hat er gehandelt"_s);
    assert_false(combat->has_pending_enemy_turn(), "danach steht keiner mehr aus"_s);
    _cleanup();
}

// Ohne den Parameter bleibt alles wie bisher — jeder bestehende Aufrufer
// bekommt den Zug in einem Stück.
void TestCombatTurnOrder::test_without_the_flag_the_turn_stays_in_one_piece() {
    Ref<CombatState> combat = _combat();
    if (combat == nullptr) {
        return;
    }
    combat->enemy_actors[0]->position = combat->player_actor->position + Vector2i(4, 0);
    Dictionary before = _enemy_turn_footprint(combat);
    combat->apply_player_action(_wait_action(combat));
    assert_false(combat->has_pending_enemy_turn(), "kein zurueckgestellter Zug"_s);
    assert_true(_enemy_turn_footprint(combat) != before, "der Gegner hat im selben Aufruf gehandelt"_s);
    _cleanup();
}

// Ein zweiter Aufruf ist harmlos: er tut nichts und meldet das.
void TestCombatTurnOrder::test_a_second_run_enemy_turn_does_nothing() {
    Ref<CombatState> combat = _combat();
    if (combat == nullptr) {
        return;
    }
    combat->apply_player_action(_wait_action(combat), true);
    assert_true(combat->run_enemy_turn());
    Vector2i position_after = combat->enemy_actors[0]->position;
    assert_false(combat->run_enemy_turn(), "der zweite Aufruf laeuft ins Leere"_s);
    assert_eq(combat->enemy_actors[0]->position, position_after, "und bewegt niemanden ein zweites Mal"_s);
    _cleanup();
}

// Die Runde zählt erst mit dem Gegnerzug hoch — er ist ihr zweiter Halbzug.
void TestCombatTurnOrder::test_the_round_counter_advances_with_the_enemy_half_turn() {
    Ref<CombatState> combat = _combat();
    if (combat == nullptr) {
        return;
    }
    Int round_before = combat->round_number;
    combat->apply_player_action(_wait_action(combat), true);
    assert_eq(combat->round_number, round_before, "nach dem Spielerhalbzug ist die Runde noch nicht um"_s);
    combat->run_enemy_turn();
    assert_eq(combat->round_number, round_before + 1, "erst der Gegnerzug schliesst sie ab"_s);
    _cleanup();
}

// Nach einer Flucht darf gar kein Gegnerzug mehr kommen — auch kein
// zurückgestellter (`GOTO150` überspringt ihn im Original komplett).
void TestCombatTurnOrder::test_an_escape_leaves_no_pending_enemy_turn() {
    Ref<CombatState> combat = _combat();
    if (combat == nullptr) {
        return;
    }
    Ref<CombatAction> action = make<CombatAction>();
    action->actor_instance_id = combat->player_actor->actor_instance_id;
    action->action_type = CombatAction::Type::MOVE;
    // Ein Schritt ueber den westlichen Rand ist die Flucht.
    combat->player_actor->position = Vector2i(0, 5);
    action->direction = Vector2i::LEFT;
    combat->apply_player_action(action, true);
    if (combat->escaped) {
        assert_false(combat->has_pending_enemy_turn(), "GOTO150 ueberspringt den Gegnerzug -- es bleibt keiner offen"_s);
        assert_false(combat->run_enemy_turn(), "und es laesst sich keiner nachholen"_s);
    } else {
        // Kein Randfeld getroffen -- dann muss der Zug regulaer offen sein.
        assert_true(combat->has_pending_enemy_turn());
    }
    _cleanup();
}

// Der Controller muss die Klammer wirklich benutzen: er hält den Gegnerzug
// zurück und holt ihn erst in `_play_turn_animations()` nach.
void TestCombatTurnOrder::test_the_controller_defers_the_enemy_turn_into_the_animation() {
    String source = FileAccess::get_file_as_string("res://scripts/combat/combat_field_controller.gd"_s);
    assert_true(
        source.contains("combat.apply_player_action(action, true)"_s), "_perform_player_action() muss den Gegnerzug zurueckstellen"_s);
    assert_true(source.contains("combat.run_enemy_turn()"_s), "und ihn in der Animationsklammer nachholen"_s);
    // Der ZUSTAND bleibt synchron -- zurueckgehalten wird nur das BILD.
    Int deferred = source.find("combat.apply_player_action(action, true)"_s);
    Int run_call = source.find("combat.run_enemy_turn()"_s);
    assert_true(deferred >= 0 && run_call > deferred, "erst der Spielerhalbzug, dann der Gegnerzug"_s);
    Int animation_start = source.find("func _play_turn_animations"_s);
    Int player_call = source.find("await _run_player_attack_animation"_s);
    Int redraw = source.find("_draw_combat_field()"_s, animation_start);
    // Mit `ticks` als erstem Schritt: die Giftzeichen davor stehen noch auf
    // dem alten Bild (Nr. 521).
    Int enemy_call = source.find("await _run_enemy_attack_animations(combat, ticks)"_s);
    assert_true(animation_start >= 0 && player_call > animation_start, "die Bahn des Spielers laeuft in der Animationsklammer"_s);
    assert_true(redraw > player_call, "und erst DANACH wandern die Gegner ins Bild (Z. 110-121 vor Z. 158-217)"_s);
    assert_true(enemy_call > redraw, "danach ihre eigenen Bahnen"_s);
}

// Auch der zweite Halbzug von WUNDERHEILUNG bekommt seine Gegnerbahnen
// (Nr. 288, dritter Punkt). `twna` Z. 320 endet auf `GOTO466` — der
// Gegnerzug läuft danach ganz normal, und seine Marker (Z. 169-187)
// gehören dazu. Bis zum 2026-09-09 spielte der Port sie hier gar nicht.
void TestCombatTurnOrder::test_the_miracle_heal_also_shows_the_enemy_paths() {
    String source = FileAccess::get_file_as_string("res://scripts/combat/combat_field_controller.gd"_s);
    Int start = source.find("func _complete_heal("_s);
    assert_true(start >= 0, "_complete_heal() fehlt"_s);
    if (start < 0) {
        return;
    }
    Int body_end = source.find("\nfunc "_s, start + 1);
    String body = source.substr(start, maxi(body_end - start, 0));
    assert_true(body.contains("_play_enemy_only_animations(combat)"_s), "der Gegenangriff darf nicht nur als Text erscheinen"_s);
    // Und die Bahnen laufen in derselben Eingabesperre wie ein ganzer Zug.
    Int animation_start = source.find("func _play_enemy_only_animations("_s);
    assert_true(animation_start >= 0, "_play_enemy_only_animations() fehlt"_s);
    if (animation_start < 0) {
        return;
    }
    Int animation_end = source.find("\nfunc "_s, animation_start + 1);
    String animation = source.substr(animation_start, maxi(animation_end - animation_start, 0));
    assert_true(animation.contains("_attack_animation_running = true"_s));
    assert_true(animation.contains("_attack_animation_running = false"_s), "die Sperre muss eine Klammer sein, sonst haengt der Kampf"_s);
}

static const ClassBinder<TestCombatTurnOrder> binder_TestCombatTurnOrder(
    "TestCombatTurnOrder", "res://tests/test_combat_turn_order.gd", [](ClassInfo& c) {
        c.test(
            "test_the_enemy_does_nothing_during_the_player_half_turn",
            &TestCombatTurnOrder::test_the_enemy_does_nothing_during_the_player_half_turn);
        c.test(
            "test_without_the_flag_the_turn_stays_in_one_piece", &TestCombatTurnOrder::test_without_the_flag_the_turn_stays_in_one_piece);
        c.test("test_a_second_run_enemy_turn_does_nothing", &TestCombatTurnOrder::test_a_second_run_enemy_turn_does_nothing);
        c.test(
            "test_the_round_counter_advances_with_the_enemy_half_turn",
            &TestCombatTurnOrder::test_the_round_counter_advances_with_the_enemy_half_turn);
        c.test("test_an_escape_leaves_no_pending_enemy_turn", &TestCombatTurnOrder::test_an_escape_leaves_no_pending_enemy_turn);
        c.test(
            "test_the_controller_defers_the_enemy_turn_into_the_animation",
            &TestCombatTurnOrder::test_the_controller_defers_the_enemy_turn_into_the_animation);
        c.test("test_the_miracle_heal_also_shows_the_enemy_paths", &TestCombatTurnOrder::test_the_miracle_heal_also_shows_the_enemy_paths);
    });

}  // namespace ddd
