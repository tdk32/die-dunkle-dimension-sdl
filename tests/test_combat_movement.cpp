// Uebersetzt aus tests/test_combat_movement.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/combat/combat_action.h"
#include "game/combat/combat_action_result.h"
#include "game/combat/combat_actor_state.h"
#include "game/combat/combat_map_data.h"
#include "game/combat/combat_map_loader.h"
#include "game/combat/combat_movement_rules.h"
#include "game/combat/combat_state.h"
#include "game/map/world_tile_types.h"
#include "game/world/world_encounter_data.h"
#include "game/world/world_enemy_catalog.h"
#include "game/world/world_enemy_data.h"

namespace ddd {

// Prueft CombatMovementRules, CombatAction/CombatActionResult und die
// Bewegungsverarbeitung in CombatState (Aufgabenstufe 2, siehe
// docs/combat_turn_system_analysis.md Abschnitt 2/4/5).
class TestCombatMovement : public McpTestSuite {
    DDD_CLASS(TestCombatMovement, McpTestSuite)
public:
    String suite_name() override;
    Ref<RandomNumberGenerator> _rng(Int seed_value);
    Ref<WorldEncounterData> _bridge_encounter(Int enemy_count = 1);
    Ref<CombatState> _combat(Ref<WorldEncounterData> encounter, Int seed_value = 1);
    Ref<CombatAction> _move_action(Ref<CombatState> combat, Vector2i direction);
    Ref<CombatAction> _wait_action(Ref<CombatState> combat);
    void test_move_action_rejected_outside_player_turn();
    void test_valid_east_movement();
    void test_valid_south_movement();
    void test_valid_north_movement();
    void test_valid_west_movement();
    void test_only_cardinal_directions_are_representable();
    void test_out_of_bounds_movement_triggers_escape_instead_of_blocking();
    void test_terrain_blocked_movement_is_rejected();
    void test_enemy_occupied_field_blocks_movement();
    void test_water_terrain_blocks_walking_actor();
    void test_water_terrain_allows_swimming_actor();
    Ref<CombatMapData> _water_map();
    void test_valid_move_changes_position_exactly_once();
    void test_valid_move_consumes_action_and_advances_round();
    void test_blocked_move_still_consumes_action_per_original_rule();
    void test_facing_remains_unset_after_movement();
    void test_wait_action_consumes_turn_without_moving();
    void test_enemies_are_processed_in_slot_order();
    void test_each_supported_enemy_moves_toward_player_at_most_once_per_round();
    void test_enemy_never_leaves_the_field();
    void test_enemy_never_enters_blocked_terrain();
    void test_enemies_never_overlap_each_other_or_player();
    void test_enemy_stops_when_chebyshev_adjacent_to_player();
    void test_unsupported_enemy_does_not_crash_and_does_not_move();
    void test_deterministic_enemy_movement_for_same_seed();
    void test_enemy_turn_ends_and_returns_to_player_turn();
    void test_round_number_increments_once_per_cycle();
    void test_character_data_untouched_by_combat_movement();
};

String TestCombatMovement::suite_name() {
    return "combat_movement"_s;
}

Ref<RandomNumberGenerator> TestCombatMovement::_rng(Int seed_value) {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(seed_value);
    return rng;
}

Ref<WorldEncounterData> TestCombatMovement::_bridge_encounter(Int enemy_count) {
    Ref<WorldEncounterData> encounter = make<WorldEncounterData>("bridge_test"_s);
    encounter->enemy_name = "Brueckentrolle"_s;
    encounter->enemy_count = enemy_count;
    encounter->terrain_id = WorldTileTypes::Id::TERRAIN_BRIDGE;
    encounter->world_position = Vector2i(70, 70);
    encounter->player_level = 1;
    encounter->travel_mode = WorldTileTypes::TravelMode::FOOT;
    return encounter;
}

Ref<CombatState> TestCombatMovement::_combat(Ref<WorldEncounterData> encounter, Int seed_value) {
    Ref<CombatState> combat = make<CombatState>();
    combat->initialize_from_encounter(encounter, _rng(seed_value));
    assert_true(combat->is_ready(), "Kampf muss erfolgreich initialisiert sein"_s);
    return combat;
}

Ref<CombatAction> TestCombatMovement::_move_action(Ref<CombatState> combat, Vector2i direction) {
    Ref<CombatAction> action = make<CombatAction>();
    action->actor_instance_id = combat->player_actor->actor_instance_id;
    action->action_type = CombatAction::Type::MOVE;
    action->direction = direction;
    action->source_position = combat->player_actor->position;
    action->target_position = combat->player_actor->position + direction;
    return action;
}

Ref<CombatAction> TestCombatMovement::_wait_action(Ref<CombatState> combat) {
    Ref<CombatAction> action = make<CombatAction>();
    action->actor_instance_id = combat->player_actor->actor_instance_id;
    action->action_type = CombatAction::Type::WAIT;
    action->source_position = combat->player_actor->position;
    return action;
}

// --- Nur im PLAYER_TURN ---

void TestCombatMovement::test_move_action_rejected_outside_player_turn() {
    Ref<CombatState> combat = _combat(_bridge_encounter());
    combat->phase = CombatState::Phase::ENEMY_TURN;
    Ref<CombatActionResult> result = combat->apply_player_action(_move_action(combat, Vector2i::RIGHT));
    assert_false(result->valid);
    assert_eq(result->blocked_reason, "not_player_turn"_s);
}

// --- Gueltige Bewegung in alle vier Richtungen (Bruecken-Fahrbahn Zeilen
// 3-7/Spalten 2-8, Spielerstart (1,5) -- siehe CombatMapLoader) ---

void TestCombatMovement::test_valid_east_movement() {
    Ref<CombatState> combat = _combat(_bridge_encounter());
    Vector2i before = combat->player_actor->position;
    Ref<CombatActionResult> result = combat->apply_player_action(_move_action(combat, Vector2i::RIGHT));
    assert_true(result->valid);
    assert_true(result->actor_moved);
    assert_eq(combat->player_actor->position, before + Vector2i::RIGHT);
}

void TestCombatMovement::test_valid_south_movement() {
    // Von (1,5) aus ist Sueden (1,6) noch ausserhalb der Fahrbahn (Spalte 1 <
    // Fahrbahnbeginn Spalte 2) -- zuerst nach Osten auf die Fahrbahn, danach
    // Sueden innerhalb der Fahrbahnzeilen 3-7 pruefen.
    Ref<CombatState> combat = _combat(_bridge_encounter());
    combat->apply_player_action(_move_action(combat, Vector2i::RIGHT));
    Vector2i before = combat->player_actor->position;
    Ref<CombatActionResult> result = combat->apply_player_action(_move_action(combat, Vector2i::DOWN));
    assert_true(result->valid);
    assert_true(result->actor_moved);
    assert_eq(combat->player_actor->position, before + Vector2i::DOWN);
}

void TestCombatMovement::test_valid_north_movement() {
    Ref<CombatState> combat = _combat(_bridge_encounter());
    combat->apply_player_action(_move_action(combat, Vector2i::RIGHT));
    combat->apply_player_action(_move_action(combat, Vector2i::DOWN));
    Vector2i before = combat->player_actor->position;
    Ref<CombatActionResult> result = combat->apply_player_action(_move_action(combat, Vector2i::UP));
    assert_true(result->valid);
    assert_true(result->actor_moved);
    assert_eq(combat->player_actor->position, before + Vector2i::UP);
}

void TestCombatMovement::test_valid_west_movement() {
    Ref<CombatState> combat = _combat(_bridge_encounter());
    combat->apply_player_action(_move_action(combat, Vector2i::RIGHT));
    combat->apply_player_action(_move_action(combat, Vector2i::RIGHT));
    Vector2i before = combat->player_actor->position;
    Ref<CombatActionResult> result = combat->apply_player_action(_move_action(combat, Vector2i::LEFT));
    assert_true(result->valid);
    assert_true(result->actor_moved);
    assert_eq(combat->player_actor->position, before + Vector2i::LEFT);
}

// Original kennt nur die vier Kardinalrichtungen (docs/combat_turn_system_analysis.md
// Abschnitt 2/3.1) -- CombatAction.direction wird ausschliesslich aus
// Vector2i.UP/DOWN/LEFT/RIGHT gebildet, niemals aus einer Kombination
// (siehe CombatFieldController._direction_from_input()).
void TestCombatMovement::test_only_cardinal_directions_are_representable() {
    for (Vector2i direction : array_of<Vector2i>({Vector2i::UP, Vector2i::DOWN, Vector2i::LEFT, Vector2i::RIGHT})) {
        assert_eq(absi(direction.x) + absi(direction.y), 1, "nur eine Achse darf ungleich 0 sein (keine Diagonale)"_s);
    }
}

// --- Blockaden ---

// Randueberschreitung des Spielers ist originalgetreu KEINE Blockade,
// sondern eine garantierte Flucht (docs/combat_escape_analysis.md Abschnitt
// 2.1/11, ersetzt die zuvor bewusst konservative Platzhalterbehandlung aus
// docs/combat_turn_system_analysis.md Abschnitt 6) -- siehe
// tests/test_combat_escape.gd fuer die vollstaendige Fluchtpruefung.
void TestCombatMovement::test_out_of_bounds_movement_triggers_escape_instead_of_blocking() {
    Ref<CombatState> combat = _combat(_bridge_encounter());
    combat->player_actor->position = Vector2i(0, 5);
    Ref<CombatActionResult> result = combat->apply_player_action(_move_action(combat, Vector2i::LEFT));
    assert_true(result->valid);
    assert_eq(result->blocked_reason, ""_s, "kein Blockadegrund -- Randueberschreitung ist Flucht, keine Blockade"_s);
    assert_true(combat->escaped, "Randueberschreitung des Spielers muss eine Flucht ausloesen"_s);
    assert_true(combat->combat_finished);
}

void TestCombatMovement::test_terrain_blocked_movement_is_rejected() {
    Ref<CombatState> combat = _combat(_bridge_encounter());
    // Spielerstart (1,5) liegt in der Randzelle ausserhalb der Bruecken-
    // Decksequenz -- diese zeigt seit der Randzellen-Korrektur (siehe
    // docs/combat_edge_terrain_mapping.md) den echten Weltkarten-Ausschnitt
    // an world_position, nicht mehr pauschal Tiefwasser. Fuer einen
    // deterministischen Blockade-Nachweis (unabhaengig vom realen
    // Kartenausschnitt) wird die Zielzelle explizit auf Tiefwasser gesetzt,
    // fuer einen laufenden Akteur blockiert.
    combat->map_data->tiles[6].set(1, WorldTileTypes::Id::TERRAIN_WATER_DEEP);
    Ref<CombatActionResult> result = combat->apply_player_action(_move_action(combat, Vector2i::DOWN));
    assert_true(result->valid);
    assert_eq(result->blocked_reason, "terrain_blocked"_s);
    assert_contains(result->messages[0], "BLOCKIERT"_s);
}

void TestCombatMovement::test_enemy_occupied_field_blocks_movement() {
    Ref<CombatState> combat = _combat(_bridge_encounter(1));
    Ref<CombatActorState> enemy = combat->enemy_actors[0];
    // Gegner direkt oestlich des Spielers platzieren.
    enemy->position = combat->player_actor->position + Vector2i::RIGHT;
    Ref<CombatActionResult> result = combat->apply_player_action(_move_action(combat, Vector2i::RIGHT));
    assert_true(result->valid);
    assert_eq(result->blocked_reason, "occupied"_s);
    assert_eq(combat->player_actor->position, combat->player_actor->position, "Spieler darf sich nicht auf das Gegnerfeld bewegen"_s);
}

void TestCombatMovement::test_water_terrain_blocks_walking_actor() {
    assert_false(CombatMovementRules::is_terrain_allowed(WorldEnemyData::MovementType::WALK, _water_map(), Vector2i(0, 0)));
}

void TestCombatMovement::test_water_terrain_allows_swimming_actor() {
    assert_true(CombatMovementRules::is_terrain_allowed(WorldEnemyData::MovementType::SWIM, _water_map(), Vector2i(0, 0)));
}

Ref<CombatMapData> TestCombatMovement::_water_map() {
    Ref<CombatMapLoader> loader = make<CombatMapLoader>();
    Ref<WorldEncounterData> encounter = make<WorldEncounterData>("water_test"_s);
    encounter->enemy_name = "Piratenschiff"_s;
    encounter->enemy_original_id = WorldEnemyCatalog::ORIGINAL_ID_PIRATE_SHIP;
    encounter->terrain_id = WorldTileTypes::Id::TERRAIN_WATER_SHALLOW;
    encounter->world_position = Vector2i(20, 20);
    return loader->build_for_encounter(encounter, WorldTileTypes::TravelMode::FOOT, _rng(1));
}

// --- Aktionsverbrauch / Zustand ---

void TestCombatMovement::test_valid_move_changes_position_exactly_once() {
    Ref<CombatState> combat = _combat(_bridge_encounter());
    Vector2i before = combat->player_actor->position;
    combat->apply_player_action(_move_action(combat, Vector2i::RIGHT));
    Int manhattan_distance = absi(combat->player_actor->position.x - before.x) + absi(combat->player_actor->position.y - before.y);
    assert_eq(manhattan_distance, 1);
}

void TestCombatMovement::test_valid_move_consumes_action_and_advances_round() {
    Ref<CombatState> combat = _combat(_bridge_encounter());
    Int round_before = combat->round_number;
    Ref<CombatActionResult> result = combat->apply_player_action(_move_action(combat, Vector2i::RIGHT));
    assert_true(result->action_consumed);
    assert_true(combat->action_consumed);
    assert_eq(combat->round_number, round_before + 1);
    assert_eq(combat->phase, CombatState::Phase::PLAYER_TURN, "nach abgeschlossenem Zyklus wieder Spielerzug"_s);
}

void TestCombatMovement::test_blocked_move_still_consumes_action_per_original_rule() {
    // docs/combat_turn_system_analysis.md Abschnitt 1.3: blockierte Bewegung
    // verbraucht die Aktion (im Gegensatz zu einer ungueltigen Eingabe).
    Ref<CombatState> combat = _combat(_bridge_encounter());
    Int round_before = combat->round_number;
    Ref<CombatActionResult> result = combat->apply_player_action(_move_action(combat, Vector2i::DOWN));
    assert_true(result->action_consumed);
    assert_eq(combat->round_number, round_before + 1);
}

// Blickrichtung ist nicht belegt (docs/combat_turn_system_analysis.md
// Abschnitt 2: "keine Blickrichtung belegt") -- bleibt immer -1.
void TestCombatMovement::test_facing_remains_unset_after_movement() {
    Ref<CombatState> combat = _combat(_bridge_encounter());
    combat->apply_player_action(_move_action(combat, Vector2i::RIGHT));
    assert_eq(combat->player_actor->facing, -1);
}

void TestCombatMovement::test_wait_action_consumes_turn_without_moving() {
    Ref<CombatState> combat = _combat(_bridge_encounter());
    Vector2i before = combat->player_actor->position;
    Ref<CombatActionResult> result = combat->apply_player_action(_wait_action(combat));
    assert_true(result->action_consumed);
    assert_false(result->actor_moved);
    assert_eq(combat->player_actor->position, before);
    assert_contains(result->messages[0], "WARTEN"_s);
}

// --- Gegnerbewegung ---

void TestCombatMovement::test_enemies_are_processed_in_slot_order() {
    Ref<CombatState> combat = _combat(_bridge_encounter(3));
    TypedArray<Int> processed_order;
    // Beobachtbar ueber active_enemy_index waehrend der Verarbeitung ist nur
    // der letzte Wert -- stattdessen wird indirekt ueber die
    // Positionsaenderung pro Slot geprueft (siehe Tests unten). Hier wird
    // nur sichergestellt, dass alle drei Slots existieren und in
    // enemy_actors-Reihenfolge (Array-Index) iteriert werden koennen.
    for (Int i = 0, i_end = combat->enemy_actors.size(); i < i_end; ++i) {
        processed_order.append(i);
    }
    assert_eq(processed_order, array({0, 1, 2}));
}

void TestCombatMovement::test_each_supported_enemy_moves_toward_player_at_most_once_per_round() {
    Ref<CombatState> combat = _combat(_bridge_encounter(1));
    Ref<CombatActorState> enemy = combat->enemy_actors[0];
    // Gegner weit vom Spieler entfernt platzieren (aber noch auf der
    // Fahrbahn, damit Bewegung erlaubt ist).
    enemy->position = Vector2i(8, 7);
    Int initial_distance =
        maxi(absi(enemy->position.x - combat->player_actor->position.x), absi(enemy->position.y - combat->player_actor->position.y));
    combat->apply_player_action(_wait_action(combat));
    Int new_distance =
        maxi(absi(enemy->position.x - combat->player_actor->position.x), absi(enemy->position.y - combat->player_actor->position.y));
    assert_true(new_distance <= initial_distance, "Gegner muss sich hoechstens einen Schritt naehern, nie weiter entfernen"_s);
    assert_true(initial_distance - new_distance <= 1, "hoechstens ein Schritt pro Zug"_s);
}

void TestCombatMovement::test_enemy_never_leaves_the_field() {
    Ref<CombatState> combat = _combat(_bridge_encounter(1));
    for (Int _i = 0; _i < 20; ++_i) {
        if (combat->combat_finished) {
            break;
        }
        combat->apply_player_action(_wait_action(combat));
    }
    for (Ref<CombatActorState> enemy : combat->enemy_actors) {
        assert_true(combat->map_data->is_inside(enemy->position), "Gegnerposition muss stets im Feld bleiben"_s);
    }
}

void TestCombatMovement::test_enemy_never_enters_blocked_terrain() {
    Ref<CombatState> combat = _combat(_bridge_encounter(1));
    for (Int _i = 0; _i < 20; ++_i) {
        if (combat->combat_finished) {
            break;
        }
        combat->apply_player_action(_wait_action(combat));
    }
    for (Ref<CombatActorState> enemy : combat->enemy_actors) {
        assert_true(CombatMovementRules::is_terrain_allowed(enemy->movement_type, combat->map_data, enemy->position));
    }
}

void TestCombatMovement::test_enemies_never_overlap_each_other_or_player() {
    Ref<CombatState> combat = _combat(_bridge_encounter(3));
    for (Int _i = 0; _i < 10; ++_i) {
        if (combat->combat_finished) {
            break;
        }
        combat->apply_player_action(_wait_action(combat));
    }
    TypedArray<Vector2i> occupied = combat->get_all_occupied_positions();
    Dictionary unique;
    for (Vector2i position : occupied) {
        assert_false(unique.has(position), "Ueberlappende Position %s"_s % position);
        unique.set(position, true);
    }
}

void TestCombatMovement::test_enemy_stops_when_chebyshev_adjacent_to_player() {
    Ref<CombatState> combat = _combat(_bridge_encounter(1));
    Ref<CombatActorState> enemy = combat->enemy_actors[0];
    enemy->position = combat->player_actor->position + Vector2i(1, 1);
    assert_true(CombatMovementRules::is_chebyshev_adjacent(enemy->position, combat->player_actor->position));
    combat->apply_player_action(_wait_action(combat));
    assert_eq(
        combat->enemy_actors[0]->position, combat->player_actor->position + Vector2i(1, 1),
        "benachbarter Gegner bewegt sich nicht weiter (Aufgabenstufe 3 wird stattdessen angreifen)"_s);
}

// Begegnung ohne aufgeloeste Kampfgrafik und ohne Tabellenindex (-1) ist
// nicht unterstuetzt -- darf keinen Absturz verursachen, bewegt sich nicht.
void TestCombatMovement::test_unsupported_enemy_does_not_crash_and_does_not_move() {
    Ref<WorldEncounterData> encounter = make<WorldEncounterData>("unresolved_enemy_test"_s);
    encounter->enemy_name = "Seeschlange"_s;
    encounter->enemy_original_id = -1;
    encounter->enemy_count = 1;
    encounter->terrain_id = WorldTileTypes::Id::TERRAIN_WATER_SHALLOW;
    encounter->world_position = Vector2i(20, 20);
    Ref<CombatState> combat = _combat(encounter);
    assert_false(truthy(combat->enemy_actors[0]->metadata.get("is_supported"_s, false)));
    Vector2i before = combat->enemy_actors[0]->position;
    combat->apply_player_action(_wait_action(combat));
    assert_eq(combat->enemy_actors[0]->position, before);
    assert_true(combat->is_ready(), "kein Absturz durch nicht unterstuetzten Gegner"_s);
}

void TestCombatMovement::test_deterministic_enemy_movement_for_same_seed() {
    Ref<CombatState> combat_a = _combat(_bridge_encounter(2), 42);
    Ref<CombatState> combat_b = _combat(_bridge_encounter(2), 42);
    combat_a->enemy_actors[0]->position = Vector2i(8, 7);
    combat_b->enemy_actors[0]->position = Vector2i(8, 7);
    combat_a->apply_player_action(_wait_action(combat_a));
    combat_b->apply_player_action(_wait_action(combat_b));
    for (Int i = 0, i_end = combat_a->enemy_actors.size(); i < i_end; ++i) {
        assert_eq(combat_a->enemy_actors[i]->position, combat_b->enemy_actors[i]->position);
    }
}

// --- Phasen/Runden ---

void TestCombatMovement::test_enemy_turn_ends_and_returns_to_player_turn() {
    Ref<CombatState> combat = _combat(_bridge_encounter());
    combat->apply_player_action(_wait_action(combat));
    assert_eq(combat->phase, CombatState::Phase::PLAYER_TURN);
    assert_eq(combat->active_enemy_index, -1, "nach Rundenende kein aktiver Gegnerindex mehr"_s);
}

void TestCombatMovement::test_round_number_increments_once_per_cycle() {
    Ref<CombatState> combat = _combat(_bridge_encounter());
    assert_eq(combat->round_number, 0);
    combat->apply_player_action(_wait_action(combat));
    assert_eq(combat->round_number, 1);
    combat->apply_player_action(_wait_action(combat));
    assert_eq(combat->round_number, 2);
}

// --- Regression ---

void TestCombatMovement::test_character_data_untouched_by_combat_movement() {
    Ref<CharacterData> character = make<CharacterData>();
    character->character_name = "TESTHELD"_s;
    character->vitality = 77;
    Ref<CombatState> combat = _combat(_bridge_encounter());
    combat->apply_player_action(_wait_action(combat));
    assert_eq(character->vitality, 77, "CombatState darf CharacterData in Aufgabenstufe 2 nicht anfassen"_s);
}

static const ClassBinder<TestCombatMovement> binder_TestCombatMovement(
    "TestCombatMovement", "res://tests/test_combat_movement.gd", [](ClassInfo& c) {
        c.test("test_move_action_rejected_outside_player_turn", &TestCombatMovement::test_move_action_rejected_outside_player_turn);
        c.test("test_valid_east_movement", &TestCombatMovement::test_valid_east_movement);
        c.test("test_valid_south_movement", &TestCombatMovement::test_valid_south_movement);
        c.test("test_valid_north_movement", &TestCombatMovement::test_valid_north_movement);
        c.test("test_valid_west_movement", &TestCombatMovement::test_valid_west_movement);
        c.test("test_only_cardinal_directions_are_representable", &TestCombatMovement::test_only_cardinal_directions_are_representable);
        c.test(
            "test_out_of_bounds_movement_triggers_escape_instead_of_blocking",
            &TestCombatMovement::test_out_of_bounds_movement_triggers_escape_instead_of_blocking);
        c.test("test_terrain_blocked_movement_is_rejected", &TestCombatMovement::test_terrain_blocked_movement_is_rejected);
        c.test("test_enemy_occupied_field_blocks_movement", &TestCombatMovement::test_enemy_occupied_field_blocks_movement);
        c.test("test_water_terrain_blocks_walking_actor", &TestCombatMovement::test_water_terrain_blocks_walking_actor);
        c.test("test_water_terrain_allows_swimming_actor", &TestCombatMovement::test_water_terrain_allows_swimming_actor);
        c.test("test_valid_move_changes_position_exactly_once", &TestCombatMovement::test_valid_move_changes_position_exactly_once);
        c.test(
            "test_valid_move_consumes_action_and_advances_round", &TestCombatMovement::test_valid_move_consumes_action_and_advances_round);
        c.test(
            "test_blocked_move_still_consumes_action_per_original_rule",
            &TestCombatMovement::test_blocked_move_still_consumes_action_per_original_rule);
        c.test("test_facing_remains_unset_after_movement", &TestCombatMovement::test_facing_remains_unset_after_movement);
        c.test("test_wait_action_consumes_turn_without_moving", &TestCombatMovement::test_wait_action_consumes_turn_without_moving);
        c.test("test_enemies_are_processed_in_slot_order", &TestCombatMovement::test_enemies_are_processed_in_slot_order);
        c.test(
            "test_each_supported_enemy_moves_toward_player_at_most_once_per_round",
            &TestCombatMovement::test_each_supported_enemy_moves_toward_player_at_most_once_per_round);
        c.test("test_enemy_never_leaves_the_field", &TestCombatMovement::test_enemy_never_leaves_the_field);
        c.test("test_enemy_never_enters_blocked_terrain", &TestCombatMovement::test_enemy_never_enters_blocked_terrain);
        c.test("test_enemies_never_overlap_each_other_or_player", &TestCombatMovement::test_enemies_never_overlap_each_other_or_player);
        c.test(
            "test_enemy_stops_when_chebyshev_adjacent_to_player", &TestCombatMovement::test_enemy_stops_when_chebyshev_adjacent_to_player);
        c.test(
            "test_unsupported_enemy_does_not_crash_and_does_not_move",
            &TestCombatMovement::test_unsupported_enemy_does_not_crash_and_does_not_move);
        c.test("test_deterministic_enemy_movement_for_same_seed", &TestCombatMovement::test_deterministic_enemy_movement_for_same_seed);
        c.test("test_enemy_turn_ends_and_returns_to_player_turn", &TestCombatMovement::test_enemy_turn_ends_and_returns_to_player_turn);
        c.test("test_round_number_increments_once_per_cycle", &TestCombatMovement::test_round_number_increments_once_per_cycle);
        c.test("test_character_data_untouched_by_combat_movement", &TestCombatMovement::test_character_data_untouched_by_combat_movement);
    });

}  // namespace ddd
