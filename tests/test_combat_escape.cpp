// Uebersetzt aus tests/test_combat_escape.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/combat/combat_action.h"
#include "game/combat/combat_action_result.h"
#include "game/combat/combat_actor_state.h"
#include "game/combat/combat_map_data.h"
#include "game/combat/combat_state.h"
#include "game/map/world_tile_types.h"
#include "game/world/world_encounter_data.h"

namespace ddd {

// Prueft die reguläre Spielerflucht (Aufgabenstufe 2, siehe
// docs/combat_escape_analysis.md): Randueberschreitung des Spielers,
// Erfahrungsstrafe, Gegnerentfernung, Kampfabschluss als eigenstaendiger
// dritter Ausgang. Verwendet ein manuell gebautes, vollstaendig begehbares
// 11x11-Testfeld (analog zu tests/test_combat_state.gd), damit die
// Fluchtpruefung unabhaengig von der konkreten Bruecken-/Wasser-
// Kartengeometrie bleibt.
class TestCombatEscape : public McpTestSuite {
    DDD_CLASS(TestCombatEscape, McpTestSuite)
public:
    static constexpr Int TROLL_EXPERIENCE = 12;  // data/enemies/combat_enemy_stats.json Index TROLL

    String suite_name() override;
    Ref<RandomNumberGenerator> _rng(Int seed_value);
    Ref<WorldEncounterData> _bridge_encounter(Int enemy_count = 1);
    Ref<CombatMapData> _open_map();
    Ref<CombatState> _combat(Int seed_value = 1, Int enemy_count = 1);
    Ref<CharacterData> _character();
    Ref<CombatAction> _move_action(Ref<CombatState> combat, Vector2i direction);
    Ref<CombatAction> _wait_action(Ref<CombatState> combat);
    bool _messages_contain(TypedArray<String> messages, String keyword);
    void test_north_edge_crossing_triggers_escape();
    void test_south_edge_crossing_triggers_escape();
    void test_west_edge_crossing_triggers_escape();
    void test_east_edge_crossing_triggers_escape();
    void test_stepping_onto_edge_cell_is_not_an_escape();
    void test_enemy_on_edge_cell_blocks_reaching_it_normally();
    void test_escape_is_deterministic_regardless_of_seed();
    void test_no_enemy_turn_happens_after_escape();
    void test_escape_penalizes_experience_by_sum_of_living_enemies();
    void test_escape_penalty_floors_at_zero_and_preserves_prior_experience();
    void test_already_killed_enemy_does_not_contribute_to_escape_penalty();
    void test_escape_removes_all_remaining_enemies_without_kill_credit();
    void test_escape_leaves_vitality_and_character_otherwise_unchanged();
    void test_escape_shows_original_flee_message();
    void test_escape_sets_escaped_phase_without_victory_or_defeat();
    void test_normal_movement_within_field_still_works_after_escape_support();
    void test_wait_action_still_consumes_turn_without_escape();
    void test_the_escape_drops_the_output_of_the_previous_enemy_turn();
};

String TestCombatEscape::suite_name() {
    return "combat_escape"_s;
}

Ref<RandomNumberGenerator> TestCombatEscape::_rng(Int seed_value) {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(seed_value);
    return rng;
}

Ref<WorldEncounterData> TestCombatEscape::_bridge_encounter(Int enemy_count) {
    Ref<WorldEncounterData> encounter = make<WorldEncounterData>("escape_test"_s);
    encounter->enemy_name = "Brueckentrolle"_s;
    encounter->enemy_count = enemy_count;
    encounter->terrain_id = WorldTileTypes::Id::TERRAIN_BRIDGE;
    encounter->world_position = Vector2i(70, 70);
    encounter->player_level = 1;
    encounter->travel_mode = WorldTileTypes::TravelMode::FOOT;
    return encounter;
}

// Vollstaendig begehbares 11x11-Feld (Tile-Wert 5, innerhalb der
// Original-Landterrain-Regel 3..11, siehe CombatMovementRules) -- entkoppelt
// die Fluchtpruefung von der Bruecken-/Wasser-Kartengeometrie, analog zu den
// manuell gebauten CombatMapData-Faellen in tests/test_combat_state.gd.
Ref<CombatMapData> TestCombatEscape::_open_map() {
    Ref<CombatMapData> map_data = make<CombatMapData>();
    TypedArray<PackedInt32Array> tiles;
    for (Int _y = 0, y_end = map_data->height; _y < y_end; ++_y) {
        PackedInt32Array row;
        for (Int _x = 0, x_end = map_data->width; _x < x_end; ++_x) {
            // Tile 3 (Grasland-Grundflaeche) statt 5: Tile 5 ist zwar begehbar,
            // stoppt im Original aber jede Spieler-Geschossbahn (Z. 117, siehe
            // docs/combat_message_flow_analysis.md Abschnitt 11) und taugt daher
            // nicht als "freies Testfeld". Die echten Kampfkartenvorlagen nutzen
            // ohnehin 3/4/7 als Grundflaeche, nie 5 (CombatMapLoader._*_FILL).
            row.append(3);
        }
        tiles.append(row);
    }
    map_data->tiles = tiles;
    map_data->map_variant_id = "test_open_field"_s;
    map_data->source_type = "fixed_template"_s;
    map_data->player_spawn_candidates = array_of<Vector2i>({Vector2i(5, 5)});
    map_data->enemy_spawn_candidates = array_of<Vector2i>({Vector2i(5, 5)});
    return map_data;
}

Ref<CombatState> TestCombatEscape::_combat(Int seed_value, Int enemy_count) {
    Ref<CombatState> combat = make<CombatState>();
    [&] {
        const Ref<WorldEncounterData> part1 = _bridge_encounter(enemy_count);
        const Ref<RandomNumberGenerator> part2 = _rng(seed_value);
        return combat->initialize_from_encounter(part1, part2);
    }();
    assert_true(combat->is_ready(), "Kampf muss erfolgreich initialisiert sein"_s);
    combat->map_data = _open_map();
    combat->character = _character();
    combat->player_actor->position = Vector2i(5, 5);
    for (Int i = 0, i_end = combat->enemy_actors.size(); i < i_end; ++i) {
        combat->enemy_actors[i]->position = Vector2i(9, 9 - i);
    }
    return combat;
}

Ref<CharacterData> TestCombatEscape::_character() {
    Ref<CharacterData> character = make<CharacterData>();
    character->character_name = "TESTHELD"_s;
    character->level = 1;
    character->experience = 0;
    character->vitality = 77;
    character->vitality_max = 99;
    return character;
}

Ref<CombatAction> TestCombatEscape::_move_action(Ref<CombatState> combat, Vector2i direction) {
    Ref<CombatAction> action = make<CombatAction>();
    action->actor_instance_id = combat->player_actor->actor_instance_id;
    action->action_type = CombatAction::Type::MOVE;
    action->direction = direction;
    action->source_position = combat->player_actor->position;
    action->target_position = combat->player_actor->position + direction;
    return action;
}

Ref<CombatAction> TestCombatEscape::_wait_action(Ref<CombatState> combat) {
    Ref<CombatAction> action = make<CombatAction>();
    action->actor_instance_id = combat->player_actor->actor_instance_id;
    action->action_type = CombatAction::Type::WAIT;
    action->source_position = combat->player_actor->position;
    return action;
}

bool TestCombatEscape::_messages_contain(TypedArray<String> messages, String keyword) {
    for (String message : messages) {
        if (message.contains(keyword)) {
            return true;
        }
    }
    return false;
}

// --- Ausloeser (Analyse Abschnitt 2): alle vier Raender gleichwertig ---

void TestCombatEscape::test_north_edge_crossing_triggers_escape() {
    Ref<CombatState> combat = _combat();
    combat->player_actor->position = Vector2i(5, 0);
    Ref<CombatActionResult> result = combat->apply_player_action(_move_action(combat, Vector2i::UP));
    assert_true(combat->escaped);
    assert_true(result->action_consumed);
}

void TestCombatEscape::test_south_edge_crossing_triggers_escape() {
    Ref<CombatState> combat = _combat();
    combat->player_actor->position = Vector2i(5, 10);
    combat->apply_player_action(_move_action(combat, Vector2i::DOWN));
    assert_true(combat->escaped);
}

void TestCombatEscape::test_west_edge_crossing_triggers_escape() {
    Ref<CombatState> combat = _combat();
    combat->player_actor->position = Vector2i(0, 5);
    combat->apply_player_action(_move_action(combat, Vector2i::LEFT));
    assert_true(combat->escaped);
}

void TestCombatEscape::test_east_edge_crossing_triggers_escape() {
    Ref<CombatState> combat = _combat();
    combat->player_actor->position = Vector2i(10, 5);
    combat->apply_player_action(_move_action(combat, Vector2i::RIGHT));
    assert_true(combat->escaped);
}

// Ein einzelner Schritt AUF das Randfeld ist normale Bewegung, keine Flucht
// (Analyse Abschnitt 2.1: der Spieler muss BEREITS auf dem Randfeld stehen
// und dann erneut nach aussen draengen).
void TestCombatEscape::test_stepping_onto_edge_cell_is_not_an_escape() {
    Ref<CombatState> combat = _combat();
    combat->player_actor->position = Vector2i(1, 5);
    Ref<CombatActionResult> result = combat->apply_player_action(_move_action(combat, Vector2i::LEFT));
    assert_false(combat->escaped, "ein einzelner Schritt auf das Randfeld ist keine Flucht"_s);
    assert_true(result->actor_moved);
    assert_eq(combat->player_actor->position, Vector2i(0, 5));
}

// Ein besetztes Randfeld blockiert normal (Analyse Abschnitt 2.5) -- der
// Fluchtschritt selbst kann nicht blockiert werden, aber das ERREICHEN des
// Randfeldes unterliegt der normalen Kollisionsregel.
void TestCombatEscape::test_enemy_on_edge_cell_blocks_reaching_it_normally() {
    Ref<CombatState> combat = _combat();
    combat->player_actor->position = Vector2i(1, 5);
    combat->enemy_actors[0]->position = Vector2i(0, 5);
    Ref<CombatActionResult> result = combat->apply_player_action(_move_action(combat, Vector2i::LEFT));
    assert_false(combat->escaped);
    assert_eq(result->blocked_reason, "occupied"_s);
    assert_eq(combat->player_actor->position, Vector2i(1, 5));
}

// --- Erfolgsprüfung (Analyse Abschnitt 3): deterministisch, kein Gegnerzug ---

void TestCombatEscape::test_escape_is_deterministic_regardless_of_seed() {
    for (Int seed_value : array_of<Int>({1, 2, 3, 42, 999})) {
        Ref<CombatState> combat = _combat(seed_value);
        combat->player_actor->position = Vector2i(0, 5);
        combat->apply_player_action(_move_action(combat, Vector2i::LEFT));
        assert_true(combat->escaped, "Flucht muss unabhaengig vom RNG-Seed immer gelingen (Seed %d)"_s % seed_value);
    }
}

void TestCombatEscape::test_no_enemy_turn_happens_after_escape() {
    Ref<CombatState> combat = _combat(1, 1);
    combat->enemy_actors[0]->position = Vector2i(9, 9);
    Int round_before = combat->round_number;
    combat->player_actor->position = Vector2i(0, 5);
    combat->apply_player_action(_move_action(combat, Vector2i::LEFT));
    assert_eq(combat->round_number, round_before, "kein Rundenabschluss/Gegnerzug nach erfolgreicher Flucht"_s);
    assert_eq(combat->phase, CombatState::Phase::ESCAPED);
}

// --- Folgen einer Flucht (Analyse Abschnitt 4) ---

void TestCombatEscape::test_escape_penalizes_experience_by_sum_of_living_enemies() {
    Ref<CombatState> combat = _combat(1, 2);
    combat->player_actor->position = Vector2i(0, 5);
    combat->apply_player_action(_move_action(combat, Vector2i::LEFT));
    assert_eq(combat->character->experience, 0, "Untergrenze 0 -- Erfahrung kann durch Flucht nicht negativ werden"_s);
    assert_eq(combat->total_experience_penalty, TROLL_EXPERIENCE * 2);
}

void TestCombatEscape::test_escape_penalty_floors_at_zero_and_preserves_prior_experience() {
    Ref<CombatState> combat = _combat(1, 1);
    combat->character->experience = 5;  // weniger als die Strafe (TROLL_EXPERIENCE)
    combat->player_actor->position = Vector2i(0, 5);
    combat->apply_player_action(_move_action(combat, Vector2i::LEFT));
    assert_eq(combat->character->experience, 0);
}

void TestCombatEscape::test_already_killed_enemy_does_not_contribute_to_escape_penalty() {
    Ref<CombatState> combat = _combat(1, 2);
    combat->character->experience = 100;
    // Simuliert eine bereits erfolgte Toetung ausserhalb dieses Tests (siehe
    // CombatState._kill_enemy()): der getoetete Gegner ist bereits aus
    // enemy_actors entfernt, bevor die Flucht ausgeloest wird.
    combat->enemy_actors.remove_at(0);
    combat->player_actor->position = Vector2i(0, 5);
    combat->apply_player_action(_move_action(combat, Vector2i::LEFT));
    assert_eq(combat->total_experience_penalty, TROLL_EXPERIENCE, "nur der noch lebende Gegner zaehlt zur Strafe"_s);
    assert_eq(combat->character->experience, 100 - TROLL_EXPERIENCE);
}

void TestCombatEscape::test_escape_removes_all_remaining_enemies_without_kill_credit() {
    Ref<CombatState> combat = _combat(1, 2);
    combat->player_actor->position = Vector2i(0, 5);
    combat->apply_player_action(_move_action(combat, Vector2i::LEFT));
    assert_true(combat->enemy_actors.is_empty());
    assert_true(combat->defeated_enemy_ids.is_empty(), "geflohene Gegner zaehlen nicht als besiegt (keine Beute/Toetungsmeldung)"_s);
    assert_eq(combat->total_experience_awarded, 0, "Fluchtstrafe ist getrennt von total_experience_awarded gefuehrt"_s);
}

void TestCombatEscape::test_escape_leaves_vitality_and_character_otherwise_unchanged() {
    Ref<CombatState> combat = _combat(1, 1);
    combat->player_actor->position = Vector2i(0, 5);
    combat->apply_player_action(_move_action(combat, Vector2i::LEFT));
    assert_eq(combat->character->vitality, 77, "Vitalitaet bleibt bei Flucht unveraendert"_s);
}

void TestCombatEscape::test_escape_shows_original_flee_message() {
    Ref<CombatState> combat = _combat(1, 1);
    combat->player_actor->position = Vector2i(0, 5);
    Ref<CombatActionResult> result = combat->apply_player_action(_move_action(combat, Vector2i::LEFT));
    assert_true(_messages_contain(result->messages, "DU FLIEHST"_s));
    assert_true(_messages_contain(result->messages, "ABGEZOGEN"_s));
}

// --- Kampfausgang (Analyse Abschnitt 7): eigenstaendiger dritter Ausgang ---

void TestCombatEscape::test_escape_sets_escaped_phase_without_victory_or_defeat() {
    Ref<CombatState> combat = _combat(1, 1);
    combat->player_actor->position = Vector2i(0, 5);
    combat->apply_player_action(_move_action(combat, Vector2i::LEFT));
    assert_true(combat->escaped);
    assert_true(combat->combat_finished);
    assert_false(combat->victory);
    assert_false(combat->defeat);
    assert_eq(combat->phase, CombatState::Phase::ESCAPED);
}

// --- Regression: bestehende Bewegung bleibt unveraendert ---

void TestCombatEscape::test_normal_movement_within_field_still_works_after_escape_support() {
    Ref<CombatState> combat = _combat();
    Vector2i before = combat->player_actor->position;
    Ref<CombatActionResult> result = combat->apply_player_action(_move_action(combat, Vector2i::RIGHT));
    assert_true(result->actor_moved);
    assert_false(combat->escaped);
    assert_eq(combat->player_actor->position, before + Vector2i::RIGHT);
}

void TestCombatEscape::test_wait_action_still_consumes_turn_without_escape() {
    Ref<CombatState> combat = _combat();
    Ref<CombatActionResult> result = combat->apply_player_action(_wait_action(combat));
    assert_true(result->action_consumed);
    assert_false(combat->escaped);
}

// Nr. 398: nach der Flucht laeuft kein Gegnerzug mehr -- seine alten Klaenge
// und Bahnen duerfen nicht stehen bleiben. Sie schnitten den Fluchtklang ab.
void TestCombatEscape::test_the_escape_drops_the_output_of_the_previous_enemy_turn() {
    Ref<CombatState> combat = _combat();
    combat->last_enemy_turn_sound_events = array_of<String>({"world_combat_enemy_steps"_s});
    combat->last_enemy_turn_messages = array_of<String>({"ALT"_s});
    combat->player_actor->position = Vector2i(5, 0);
    Ref<CombatActionResult> result = combat->apply_player_action(_move_action(combat, Vector2i::UP), true);
    combat->run_enemy_turn();
    assert_eq(result->sound_event_id, "world_combat_player_flees"_s);
    assert_true(combat->last_enemy_turn_sound_events.is_empty());
    assert_true(combat->last_enemy_turn_messages.is_empty());
}

static const ClassBinder<TestCombatEscape> binder_TestCombatEscape(
    "TestCombatEscape", "res://tests/test_combat_escape.gd", [](ClassInfo& c) {
        c.test("test_north_edge_crossing_triggers_escape", &TestCombatEscape::test_north_edge_crossing_triggers_escape);
        c.test("test_south_edge_crossing_triggers_escape", &TestCombatEscape::test_south_edge_crossing_triggers_escape);
        c.test("test_west_edge_crossing_triggers_escape", &TestCombatEscape::test_west_edge_crossing_triggers_escape);
        c.test("test_east_edge_crossing_triggers_escape", &TestCombatEscape::test_east_edge_crossing_triggers_escape);
        c.test("test_stepping_onto_edge_cell_is_not_an_escape", &TestCombatEscape::test_stepping_onto_edge_cell_is_not_an_escape);
        c.test(
            "test_enemy_on_edge_cell_blocks_reaching_it_normally", &TestCombatEscape::test_enemy_on_edge_cell_blocks_reaching_it_normally);
        c.test("test_escape_is_deterministic_regardless_of_seed", &TestCombatEscape::test_escape_is_deterministic_regardless_of_seed);
        c.test("test_no_enemy_turn_happens_after_escape", &TestCombatEscape::test_no_enemy_turn_happens_after_escape);
        c.test(
            "test_escape_penalizes_experience_by_sum_of_living_enemies",
            &TestCombatEscape::test_escape_penalizes_experience_by_sum_of_living_enemies);
        c.test(
            "test_escape_penalty_floors_at_zero_and_preserves_prior_experience",
            &TestCombatEscape::test_escape_penalty_floors_at_zero_and_preserves_prior_experience);
        c.test(
            "test_already_killed_enemy_does_not_contribute_to_escape_penalty",
            &TestCombatEscape::test_already_killed_enemy_does_not_contribute_to_escape_penalty);
        c.test(
            "test_escape_removes_all_remaining_enemies_without_kill_credit",
            &TestCombatEscape::test_escape_removes_all_remaining_enemies_without_kill_credit);
        c.test(
            "test_escape_leaves_vitality_and_character_otherwise_unchanged",
            &TestCombatEscape::test_escape_leaves_vitality_and_character_otherwise_unchanged);
        c.test("test_escape_shows_original_flee_message", &TestCombatEscape::test_escape_shows_original_flee_message);
        c.test(
            "test_escape_sets_escaped_phase_without_victory_or_defeat",
            &TestCombatEscape::test_escape_sets_escaped_phase_without_victory_or_defeat);
        c.test(
            "test_normal_movement_within_field_still_works_after_escape_support",
            &TestCombatEscape::test_normal_movement_within_field_still_works_after_escape_support);
        c.test(
            "test_wait_action_still_consumes_turn_without_escape", &TestCombatEscape::test_wait_action_still_consumes_turn_without_escape);
        c.test(
            "test_the_escape_drops_the_output_of_the_previous_enemy_turn",
            &TestCombatEscape::test_the_escape_drops_the_output_of_the_previous_enemy_turn);
    });

}  // namespace ddd
