// Uebersetzt aus tests/test_dragon_lair_movement_service.gd
#include "tests/suite.h"

#include "game/dragon_lair/dragon_lair_encounter_state.h"
#include "game/dragon_lair/dragon_lair_movement_service.h"

namespace ddd {

// Deckt DragonLairMovementService ab (siehe
// docs/giant_lindworm_escape_and_regeneration.md Abschnitt 1, echte X/Y-
// Werte statt abstraktem Raster).
class TestDragonLairMovementService : public McpTestSuite {
    DDD_CLASS(TestDragonLairMovementService, McpTestSuite)
public:
    String suite_name() override;
    void test_entry_position_matches_original_line_20();
    void test_north_moves_to_battle_position();
    void test_north_already_in_battle_row_is_blocked();
    void test_south_from_battle_position_moves_to_retreat();
    void test_south_at_west_pillar_column_is_blocked();
    void test_south_at_east_pillar_column_is_blocked();
    void test_south_from_retreat_position_leaves_the_encounter();
    void test_west_and_east_traverse_all_three_head_columns_in_battle_row();
    void test_east_is_blocked_at_battle_row_boundary_column_seven();
    void test_retreat_row_is_narrower_than_battle_row();
};

String TestDragonLairMovementService::suite_name() {
    return "dragon_lair_movement_service"_s;
}

void TestDragonLairMovementService::test_entry_position_matches_original_line_20() {
    Ref<DragonLairEncounterState> state = make<DragonLairEncounterState>();
    assert_eq(state->column, 5);
    assert_eq(state->row, DragonLairEncounterState::RETREAT_ROW);
}

void TestDragonLairMovementService::test_north_moves_to_battle_position() {
    Ref<DragonLairEncounterState> state = make<DragonLairEncounterState>();
    state->row = DragonLairEncounterState::RETREAT_ROW;
    String result = DragonLairMovementService::try_move(state, DragonLairMovementService::Direction::NORTH);
    assert_eq(result, DragonLairMovementService::RESULT_MOVED);
    assert_eq(state->row, DragonLairEncounterState::BATTLE_ROW);
    assert_true(state->is_in_battle_position());
}

void TestDragonLairMovementService::test_north_already_in_battle_row_is_blocked() {
    Ref<DragonLairEncounterState> state = make<DragonLairEncounterState>();
    state->row = DragonLairEncounterState::BATTLE_ROW;
    String result = DragonLairMovementService::try_move(state, DragonLairMovementService::Direction::NORTH);
    assert_eq(result, DragonLairMovementService::RESULT_BLOCKED);
}

void TestDragonLairMovementService::test_south_from_battle_position_moves_to_retreat() {
    Ref<DragonLairEncounterState> state = make<DragonLairEncounterState>();
    state->row = DragonLairEncounterState::BATTLE_ROW;
    state->column = 4;
    String result = DragonLairMovementService::try_move(state, DragonLairMovementService::Direction::SOUTH);
    assert_eq(result, DragonLairMovementService::RESULT_MOVED);
    assert_eq(state->row, DragonLairEncounterState::RETREAT_ROW);
}

void TestDragonLairMovementService::test_south_at_west_pillar_column_is_blocked() {
    // Original Zeile 212: `IFY>9ORX=2ORX=7GOTO222` -- Sheilas Kettenpfosten
    // blockieren den Rueckzug an X=2 und X=7.
    Ref<DragonLairEncounterState> state = make<DragonLairEncounterState>();
    state->row = DragonLairEncounterState::BATTLE_ROW;
    state->column = 2;
    String result = DragonLairMovementService::try_move(state, DragonLairMovementService::Direction::SOUTH);
    assert_eq(result, DragonLairMovementService::RESULT_BLOCKED);
    assert_eq(state->row, DragonLairEncounterState::BATTLE_ROW);
}

void TestDragonLairMovementService::test_south_at_east_pillar_column_is_blocked() {
    Ref<DragonLairEncounterState> state = make<DragonLairEncounterState>();
    state->row = DragonLairEncounterState::BATTLE_ROW;
    state->column = 7;
    String result = DragonLairMovementService::try_move(state, DragonLairMovementService::Direction::SOUTH);
    assert_eq(result, DragonLairMovementService::RESULT_BLOCKED);
}

void TestDragonLairMovementService::test_south_from_retreat_position_leaves_the_encounter() {
    Ref<DragonLairEncounterState> state = make<DragonLairEncounterState>();
    state->row = DragonLairEncounterState::RETREAT_ROW;
    state->column = 5;
    String result = DragonLairMovementService::try_move(state, DragonLairMovementService::Direction::SOUTH);
    assert_eq(result, DragonLairMovementService::RESULT_LEFT);
}

void TestDragonLairMovementService::test_west_and_east_traverse_all_three_head_columns_in_battle_row() {
    Ref<DragonLairEncounterState> state = make<DragonLairEncounterState>();
    state->row = DragonLairEncounterState::BATTLE_ROW;
    state->column = 4;
    assert_eq(
        DragonLairMovementService::try_move(state, DragonLairMovementService::Direction::WEST), DragonLairMovementService::RESULT_MOVED);
    assert_eq(state->column, 3);
    assert_eq(
        DragonLairMovementService::try_move(state, DragonLairMovementService::Direction::WEST), DragonLairMovementService::RESULT_MOVED);
    assert_eq(state->column, 2);
    assert_eq(
        DragonLairMovementService::try_move(state, DragonLairMovementService::Direction::WEST), DragonLairMovementService::RESULT_BLOCKED);
    assert_eq(state->column, 2);
}

void TestDragonLairMovementService::test_east_is_blocked_at_battle_row_boundary_column_seven() {
    Ref<DragonLairEncounterState> state = make<DragonLairEncounterState>();
    state->row = DragonLairEncounterState::BATTLE_ROW;
    state->column = 6;
    assert_eq(
        DragonLairMovementService::try_move(state, DragonLairMovementService::Direction::EAST), DragonLairMovementService::RESULT_MOVED);
    assert_eq(state->column, 7);
    assert_eq(
        DragonLairMovementService::try_move(state, DragonLairMovementService::Direction::EAST), DragonLairMovementService::RESULT_BLOCKED);
}

void TestDragonLairMovementService::test_retreat_row_is_narrower_than_battle_row() {
    // Original Zeile 214/216 mit Y=10: begehbarer Bereich 3..6, enger als
    // die Kampfreihe (2..7).
    Ref<DragonLairEncounterState> state = make<DragonLairEncounterState>();
    state->row = DragonLairEncounterState::RETREAT_ROW;
    state->column = 4;
    assert_eq(
        DragonLairMovementService::try_move(state, DragonLairMovementService::Direction::WEST), DragonLairMovementService::RESULT_MOVED);
    assert_eq(state->column, 3);
    assert_eq(
        DragonLairMovementService::try_move(state, DragonLairMovementService::Direction::WEST), DragonLairMovementService::RESULT_BLOCKED);
    state->column = 5;
    assert_eq(
        DragonLairMovementService::try_move(state, DragonLairMovementService::Direction::EAST), DragonLairMovementService::RESULT_MOVED);
    assert_eq(state->column, 6);
    assert_eq(
        DragonLairMovementService::try_move(state, DragonLairMovementService::Direction::EAST), DragonLairMovementService::RESULT_BLOCKED);
}

static const ClassBinder<TestDragonLairMovementService> binder_TestDragonLairMovementService(
    "TestDragonLairMovementService", "res://tests/test_dragon_lair_movement_service.gd", [](ClassInfo& c) {
        c.test(
            "test_entry_position_matches_original_line_20", &TestDragonLairMovementService::test_entry_position_matches_original_line_20);
        c.test("test_north_moves_to_battle_position", &TestDragonLairMovementService::test_north_moves_to_battle_position);
        c.test("test_north_already_in_battle_row_is_blocked", &TestDragonLairMovementService::test_north_already_in_battle_row_is_blocked);
        c.test(
            "test_south_from_battle_position_moves_to_retreat",
            &TestDragonLairMovementService::test_south_from_battle_position_moves_to_retreat);
        c.test("test_south_at_west_pillar_column_is_blocked", &TestDragonLairMovementService::test_south_at_west_pillar_column_is_blocked);
        c.test("test_south_at_east_pillar_column_is_blocked", &TestDragonLairMovementService::test_south_at_east_pillar_column_is_blocked);
        c.test(
            "test_south_from_retreat_position_leaves_the_encounter",
            &TestDragonLairMovementService::test_south_from_retreat_position_leaves_the_encounter);
        c.test(
            "test_west_and_east_traverse_all_three_head_columns_in_battle_row",
            &TestDragonLairMovementService::test_west_and_east_traverse_all_three_head_columns_in_battle_row);
        c.test(
            "test_east_is_blocked_at_battle_row_boundary_column_seven",
            &TestDragonLairMovementService::test_east_is_blocked_at_battle_row_boundary_column_seven);
        c.test(
            "test_retreat_row_is_narrower_than_battle_row", &TestDragonLairMovementService::test_retreat_row_is_narrower_than_battle_row);
    });

}  // namespace ddd
