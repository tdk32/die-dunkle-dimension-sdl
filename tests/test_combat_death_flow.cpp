// Uebersetzt aus tests/test_combat_death_flow.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/combat/combat_action.h"
#include "game/combat/combat_action_result.h"
#include "game/combat/combat_actor_state.h"
#include "game/combat/combat_field_controller.h"
#include "game/combat/combat_state.h"
#include "game/core/game_state.h"
#include "game/death/death_cause_data.h"
#include "game/death/death_state.h"
#include "game/map/world_tile_types.h"
#include "game/world/world_encounter_data.h"

namespace ddd {

// Prueft die Integration von DeathService in den Kampf (siehe
// docs/combat_death_integration.md): toedlicher Nahkampfschaden loest genau
// einmal die zentrale Todesentscheidung aus, keine Folgeangriffe, kein
// normaler Kampfabschluss (Loot/Erfahrung/NIEDERLAGE-Bestaetigung) danach.
class TestCombatDeathFlow : public McpTestSuite {
    DDD_CLASS(TestCombatDeathFlow, McpTestSuite)
public:
    Ref<GameStateData> _created_game_state;

    String suite_name() override;
    Ref<SceneTree> _scene_tree();
    Ref<GameStateData> _game_state();
    Ref<GameStateData> _reset_state();
    void _cleanup_created_state();
    Ref<WorldEncounterData> _bridge_encounter(Int enemy_count = 1);
    Ref<CharacterData> _character(Int vitality = 1);
    Ref<CombatAction> _wait_action(Ref<CombatState> combat);
    void test_lethal_melee_damage_triggers_central_death_service();
    void test_no_follow_up_attacks_or_actions_after_death();
    Ref<CombatFieldController> _load_combat_field(Int rng_seed);
    void test_no_regular_combat_completion_after_death_in_scene();
};

String TestCombatDeathFlow::suite_name() {
    return "combat_death_flow"_s;
}

Ref<SceneTree> TestCombatDeathFlow::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<GameStateData> TestCombatDeathFlow::_game_state() {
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

Ref<GameStateData> TestCombatDeathFlow::_reset_state() {
    Ref<GameStateData> state = _game_state();
    assert_true(state != nullptr, "GameState ist nicht verfuegbar"_s);
    state->reset_for_tests();
    return state;
}

void TestCombatDeathFlow::_cleanup_created_state() {
    if (_created_game_state != nullptr) {
        _created_game_state->queue_free();
        _created_game_state = nullptr;
    }
}

Ref<WorldEncounterData> TestCombatDeathFlow::_bridge_encounter(Int enemy_count) {
    Ref<WorldEncounterData> encounter = make<WorldEncounterData>("death_flow_test"_s);
    encounter->enemy_name = "Brueckentrolle"_s;
    encounter->enemy_count = enemy_count;
    encounter->terrain_id = WorldTileTypes::Id::TERRAIN_BRIDGE;
    encounter->world_position = Vector2i(70, 70);
    encounter->player_level = 1;
    encounter->travel_mode = WorldTileTypes::TravelMode::FOOT;
    encounter->return_scene = "res://scenes/combat/combat_field.tscn"_s;
    return encounter;
}

Ref<CharacterData> TestCombatDeathFlow::_character(Int vitality) {
    Ref<CharacterData> character = make<CharacterData>();
    character->character_name = "TESTHELD"_s;
    character->attack = 0;
    character->defense = 0;
    character->strength = 10;
    character->vitality = vitality;
    character->vitality_max = 99;
    return character;
}

Ref<CombatAction> TestCombatDeathFlow::_wait_action(Ref<CombatState> combat) {
    Ref<CombatAction> action = make<CombatAction>();
    action->actor_instance_id = combat->player_actor->actor_instance_id;
    action->action_type = CombatAction::Type::WAIT;
    return action;
}

// Sucht wie test_combat_attack.gd::test_player_defeat_sets_defeat_state_and_cause()
// einen Seed, unter dem ein benachbarter Gegner (Parade=0, Vitalitaet 1) den
// Spieler toedlich trifft -- prueft zusaetzlich die zentrale
// Todesentscheidung (GameStateData.death_state/death_triggered).
void TestCombatDeathFlow::test_lethal_melee_damage_triggers_central_death_service() {
    Ref<GameStateData> state = _reset_state();
    bool found = false;
    for (Int seed_value = 0; seed_value < 300; ++seed_value) {
        Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
        rng->set_seed(seed_value);
        Ref<CharacterData> character = _character(1);
        Ref<CombatState> combat = make<CombatState>();
        combat->initialize_from_encounter(_bridge_encounter(1), rng);
        combat->character = character;
        combat->game_state = state;
        // GameStateData.request_death() prueft GameStateData.character, nicht
        // CombatState.character -- im echten Spiel dieselbe Instanz (siehe
        // GameStateData.begin_combat()), hier deshalb explizit synchronisiert.
        state->character = character;
        state->death_state = make<DeathState>();
        combat->enemy_actors[0]->position = combat->player_actor->position + Vector2i::RIGHT;
        Array received = array({0});
        Callable handler = lambda(this, [=, this](Variant _result) mutable -> void { received.set(0, received[0] + 1); });
        state->death_triggered.connect(handler);
        combat->apply_player_action(_wait_action(combat));
        state->death_triggered.disconnect(handler);
        if (character->vitality <= 0) {
            found = true;
            assert_true(state->death_state->is_dead());
            assert_eq(state->death_state->cause, DeathCauseData::Cause::MONSTER);
            // Original-Kampfmeldung nutzt den echten M$()-Monsternamen
            // ("TROLL"), nicht den Ansagetext beim Begegnungsstart
            // ("BRUECKENTROLLE") -- siehe CombatState.ENEMY_COMBAT_NAME_OVERRIDES.
            assert_eq(state->death_state->source_id, "TROLL"_s);
            assert_eq(received[0], 1, "genau ein Death-Signal erwartet"_s);
            assert_eq(combat->defeat_cause, "MONSTER"_s, "bestehende Kampf-UI/Debugoverlay-Felder bleiben zusaetzlich gesetzt"_s);
            break;
        }
    }
    assert_true(found, "bei Vitalitaet 1 und Parade 0 muss innerhalb von 300 Seeds ein toedlicher Treffer auftreten"_s);
    _cleanup_created_state();
}

// Mehrere Gegner im selben Zug: sobald der erste toedliche Treffer
// eintritt, bricht _process_enemy_turn() sofort ab (combat_finished-Wache) --
// kein zweiter Gegner kann im selben Zug noch angreifen, und ein weiterer
// Zugversuch des Spielers wird abgelehnt (Phase != PLAYER_TURN).
void TestCombatDeathFlow::test_no_follow_up_attacks_or_actions_after_death() {
    Ref<GameStateData> state = _reset_state();
    bool found = false;
    for (Int seed_value = 0; seed_value < 300; ++seed_value) {
        Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
        rng->set_seed(seed_value);
        Ref<CharacterData> character = _character(1);
        Ref<CombatState> combat = make<CombatState>();
        combat->initialize_from_encounter(_bridge_encounter(2), rng);
        combat->character = character;
        combat->game_state = state;
        // GameStateData.request_death() prueft GameStateData.character, nicht
        // CombatState.character -- im echten Spiel dieselbe Instanz (siehe
        // GameStateData.begin_combat()), hier deshalb explizit synchronisiert.
        state->character = character;
        state->death_state = make<DeathState>();
        combat->enemy_actors[0]->position = combat->player_actor->position + Vector2i::RIGHT;
        combat->enemy_actors[1]->position = combat->player_actor->position + Vector2i::UP;
        Array received = array({0});
        Callable handler = lambda(this, [=, this](Variant _result) mutable -> void { received.set(0, received[0] + 1); });
        state->death_triggered.connect(handler);
        combat->apply_player_action(_wait_action(combat));
        state->death_triggered.disconnect(handler);
        if (character->vitality <= 0) {
            found = true;
            assert_eq(received[0], 1, "auch bei mehreren angreifenden Gegnern im selben Zug genau ein Death-Signal"_s);
            Int vitality_after_death = character->vitality;
            Ref<CombatActionResult> follow_up = combat->apply_player_action(_wait_action(combat));
            assert_false(follow_up->valid);
            assert_eq(follow_up->blocked_reason, "not_player_turn"_s);
            assert_eq(character->vitality, vitality_after_death, "keine weitere Vitalitaetsaenderung nach dem Tod"_s);
            break;
        }
    }
    assert_true(found, "kein toedlicher Seed mit zwei Gegnern innerhalb von 300 Versuchen gefunden"_s);
    _cleanup_created_state();
}

Ref<CombatFieldController> TestCombatDeathFlow::_load_combat_field(Int rng_seed) {
    Ref<PackedScene> packed_scene = cast<PackedScene>(load("res://scenes/combat/combat_field.tscn"_s));
    assert_true(packed_scene != nullptr, "combat_field.tscn konnte nicht geladen werden"_s);
    Ref<CombatFieldController> scene = cast<CombatFieldController>(packed_scene->instantiate());
    assert_true(scene != nullptr, "combat_field.tscn hat kein CombatFieldController-Skript"_s);
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(rng_seed);
    scene->set_rng(rng);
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

// Kein normaler Kampfabschluss nach Tod (docs/death_architecture.md): keine
// NIEDERLAGE-Bestaetigungseingabe, kein CombatCompletionResult -- die Szene
// wird stattdessen durch DeathFlowController abgebaut (hier mit
// change_scene_on_death=false nicht real vollzogen, siehe
// test_death_flow_controller.gd fuer den Abbau selbst).
void TestCombatDeathFlow::test_no_regular_combat_completion_after_death_in_scene() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->character->character_name = "TESTHELD"_s;
    state->character->attack = 0;
    state->character->defense = 0;
    state->player_map_position = Vector2i(70, 70);
    bool found = false;
    Ref<CombatFieldController> last_scene;
    for (Int seed_value = 0; seed_value < 300; ++seed_value) {
        state->clear_active_combat();
        state->clear_encounter();
        state->death_state = make<DeathState>();
        state->character->vitality = 1;
        state->character->vitality_max = 99;
        state->begin_encounter(_bridge_encounter(1));
        Ref<CombatFieldController> scene = _load_combat_field(seed_value);
        last_scene = scene;
        Ref<CombatState> combat = state->active_combat;
        combat->enemy_actors[0]->position = combat->player_actor->position + Vector2i::RIGHT;
        Ref<InputEventKey> wait_event = make<InputEventKey>();
        wait_event->physical_keycode = KEY_SPACE;
        wait_event->pressed = true;
        scene->_unhandled_input(wait_event);
        if (state->character->vitality <= 0) {
            found = true;
            assert_true(state->death_state->is_dead());
            // Nr. 262 hat die Abschluss-Bestaetigung entfernt; entscheidend
            // bleibt, dass nach dem Tod ueberhaupt kein Kampfabschluss laeuft.
            assert_eq(scene->get_pending_completion_result(), Variant(), "kein CombatCompletionResult nach Tod"_s);
            assert_false(scene->is_transitioning_to_overworld(), "nach Tod uebernimmt der DeathFlow, nicht der Kampfabschluss"_s);
            break;
        }
        scene->queue_free();
        last_scene = nullptr;
    }
    assert_true(found, "kein toedlicher Seed innerhalb von 300 Versuchen gefunden"_s);
    if (last_scene != nullptr) {
        last_scene->queue_free();
    }
    _cleanup_created_state();
}

static const ClassBinder<TestCombatDeathFlow> binder_TestCombatDeathFlow(
    "TestCombatDeathFlow", "res://tests/test_combat_death_flow.gd", [](ClassInfo& c) {
        c.test(
            "test_lethal_melee_damage_triggers_central_death_service",
            &TestCombatDeathFlow::test_lethal_melee_damage_triggers_central_death_service);
        c.test("test_no_follow_up_attacks_or_actions_after_death", &TestCombatDeathFlow::test_no_follow_up_attacks_or_actions_after_death);
        c.test(
            "test_no_regular_combat_completion_after_death_in_scene",
            &TestCombatDeathFlow::test_no_regular_combat_completion_after_death_in_scene);
    });

}  // namespace ddd
