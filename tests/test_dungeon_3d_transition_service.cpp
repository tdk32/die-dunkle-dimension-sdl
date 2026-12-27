// Uebersetzt aus tests/test_dungeon_3d_transition_service.gd
#include "tests/suite.h"

#include "game/dungeon3d/dungeon_cell_data.h"
#include "game/dungeon3d/dungeon_level_data.h"
#include "game/dungeon3d/dungeon_map_data.h"
#include "game/dungeon3d/dungeon_runtime_state.h"
#include "game/dungeon3d/dungeon_transition_service.h"

namespace ddd {

// Stufe 16: Tests fuer DungeonTransitionService (Original Zeile 900-980,
// siehe docs/original_3d_dungeon_map_format.md Abschnitt 5).
class TestDungeon3dTransitionService : public McpTestSuite {
    DDD_CLASS(TestDungeon3dTransitionService, McpTestSuite)
public:
    String suite_name() override;
    Ref<DungeonLevelData> _flat_level(Int level_index, Int tile_code, Int width = 3, Int height = 3);
    Ref<DungeonMapData> _make_map(TypedArray<Ref<DungeonLevelData>> levels, Int exit_level_index = -1);
    void test_climb_on_non_ladder_cell_fails();
    void test_climb_down_moves_to_next_level_same_row_col();
    void test_climb_up_moves_to_previous_level();
    void test_climb_up_from_level_zero_exits_to_overworld();
    void test_landing_on_another_ladder_up_does_not_skip_a_level();
};

String TestDungeon3dTransitionService::suite_name() {
    return "dungeon_3d_transition_service"_s;
}

Ref<DungeonLevelData> TestDungeon3dTransitionService::_flat_level(Int level_index, Int tile_code, Int width, Int height) {
    Ref<DungeonLevelData> level = make<DungeonLevelData>(level_index, level_index + 1, width, height);
    TypedArray<Ref<DungeonCellData>> cells;
    for (Int row = 0, row_end = height; row < row_end; ++row) {
        for (Int col = 0, col_end = width; col < col_end; ++col) {
            cells.append(make<DungeonCellData>(tile_code, row, col));
        }
    }
    level->cells = cells;
    return level;
}

Ref<DungeonMapData> TestDungeon3dTransitionService::_make_map(TypedArray<Ref<DungeonLevelData>> levels, Int exit_level_index) {
    Ref<DungeonMapData> map_data = make<DungeonMapData>();
    map_data->id = "test_dungeon"_s;
    map_data->levels = levels;
    map_data->exit_level_index = exit_level_index;
    return map_data;
}

void TestDungeon3dTransitionService::test_climb_on_non_ladder_cell_fails() {
    Ref<DungeonLevelData> level = _flat_level(0, DungeonCellData::FREE);
    Ref<DungeonMapData> map_data = _make_map(array_of<Ref<DungeonLevelData>>({level}));
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    state->level_index = 0;
    state->row = 1;
    state->col = 1;
    Ref<DungeonTransitionService> service = make<DungeonTransitionService>();
    String outcome = service->try_climb(map_data, state);
    assert_eq(outcome, DungeonTransitionService::RESULT_NOT_A_LADDER);
    assert_eq(state->level_index, 0);
}

void TestDungeon3dTransitionService::test_climb_down_moves_to_next_level_same_row_col() {
    Ref<DungeonLevelData> level0 = _flat_level(0, DungeonCellData::LADDER_DOWN);
    Ref<DungeonLevelData> level1 = _flat_level(1, DungeonCellData::FREE);
    Ref<DungeonMapData> map_data = _make_map(array_of<Ref<DungeonLevelData>>({level0, level1}));
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    state->level_index = 0;
    state->row = 1;
    state->col = 1;
    state->door_pass_flag = true;
    Ref<DungeonTransitionService> service = make<DungeonTransitionService>();
    String outcome = service->try_climb(map_data, state);
    assert_eq(outcome, DungeonTransitionService::RESULT_MOVED);
    assert_eq(state->level_index, 1);
    assert_eq(state->row, 1);
    assert_eq(state->col, 1);
    // Z. 900-930 druckt vier Zeilen; `last_message` ist die letzte davon.
    assert_eq(service->last_messages[0], DungeonTransitionService::MSG_CLIMB_ACTION);
    assert_eq(service->last_messages[1], DungeonTransitionService::MSG_CLIMB_LEAD_IN);
    assert_eq(service->last_messages[2], "LEITER HINAB"_s);
    assert_eq(service->last_message, "NACH GEWÖLBE 2."_s, "Z. 930 nennt die Nummer der ZIELebene"_s);
    assert_false(state->door_pass_flag);  // Ebenenwechsel verbraucht den Passierschein
}

void TestDungeon3dTransitionService::test_climb_up_moves_to_previous_level() {
    Ref<DungeonLevelData> level0 = _flat_level(0, DungeonCellData::FREE);
    Ref<DungeonLevelData> level1 = _flat_level(1, DungeonCellData::LADDER_UP);
    Ref<DungeonMapData> map_data = _make_map(array_of<Ref<DungeonLevelData>>({level0, level1}));
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    state->level_index = 1;
    state->row = 0;
    state->col = 0;
    Ref<DungeonTransitionService> service = make<DungeonTransitionService>();
    String outcome = service->try_climb(map_data, state);
    assert_eq(outcome, DungeonTransitionService::RESULT_MOVED);
    assert_eq(state->level_index, 0);
    assert_eq(service->last_messages[2], "LEITER HINAUF"_s, "Z. 920 baut HINAB per CRSR-LEFT zu HINAUF um"_s);
    assert_eq(service->last_message, "NACH GEWÖLBE 1."_s);
}

void TestDungeon3dTransitionService::test_climb_up_from_level_zero_exits_to_overworld() {
    Ref<DungeonLevelData> level0 = _flat_level(0, DungeonCellData::LADDER_UP);
    Ref<DungeonMapData> map_data = _make_map(array_of<Ref<DungeonLevelData>>({level0}), -1);
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    state->level_index = 0;
    state->row = 0;
    state->col = 0;
    state->is_active = true;
    Ref<DungeonTransitionService> service = make<DungeonTransitionService>();
    String outcome = service->try_climb(map_data, state);
    assert_eq(outcome, DungeonTransitionService::RESULT_EXITED);
    assert_eq(state->level_index, -1);
    assert_false(state->is_active);
}

void TestDungeon3dTransitionService::test_landing_on_another_ladder_up_does_not_skip_a_level() {
    // Regressionstest fuer eine korrigierte Fehlannahme (siehe
    // dungeon_transition_service.gd-Klassendoku und Quelldoku Abschnitt 5,
    // per vollstaendiger Detokenisierung von ddd.twnm.prg Zeile 900-930
    // widerlegt sowie live in VICE bestaetigt): landet ein Abstieg auf
    // einer Zelle, die in der Zielebene selbst wieder "Leiter hoch" ist
    // (wie bei der Schatzhoehle Gewoelbe 1 -> Gewoelbe 2 der Fall), bleibt
    // es bei genau einem Ebenenwechsel -- kein zweiter Sprung.
    Ref<DungeonLevelData> level0 = _flat_level(0, DungeonCellData::LADDER_DOWN);
    Ref<DungeonLevelData> level1 = _flat_level(1, DungeonCellData::LADDER_UP);  // Zielzelle selbst wieder "hoch"
    Ref<DungeonLevelData> level2 = _flat_level(2, DungeonCellData::FREE);
    Ref<DungeonMapData> map_data = _make_map(array_of<Ref<DungeonLevelData>>({level0, level1, level2}));
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    state->level_index = 0;
    state->row = 0;
    state->col = 0;
    Ref<DungeonTransitionService> service = make<DungeonTransitionService>();
    String outcome = service->try_climb(map_data, state);
    assert_eq(outcome, DungeonTransitionService::RESULT_MOVED);
    assert_eq(state->level_index, 1);  // NICHT 2
}

static const ClassBinder<TestDungeon3dTransitionService> binder_TestDungeon3dTransitionService(
    "TestDungeon3dTransitionService", "res://tests/test_dungeon_3d_transition_service.gd", [](ClassInfo& c) {
        c.test("test_climb_on_non_ladder_cell_fails", &TestDungeon3dTransitionService::test_climb_on_non_ladder_cell_fails);
        c.test(
            "test_climb_down_moves_to_next_level_same_row_col",
            &TestDungeon3dTransitionService::test_climb_down_moves_to_next_level_same_row_col);
        c.test("test_climb_up_moves_to_previous_level", &TestDungeon3dTransitionService::test_climb_up_moves_to_previous_level);
        c.test(
            "test_climb_up_from_level_zero_exits_to_overworld",
            &TestDungeon3dTransitionService::test_climb_up_from_level_zero_exits_to_overworld);
        c.test(
            "test_landing_on_another_ladder_up_does_not_skip_a_level",
            &TestDungeon3dTransitionService::test_landing_on_another_ladder_up_does_not_skip_a_level);
    });

}  // namespace ddd
