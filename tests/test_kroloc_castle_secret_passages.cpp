// Uebersetzt aus tests/test_kroloc_castle_secret_passages.gd
#include "tests/suite.h"

#include "game/dungeon3d/dungeon_catalog.h"
#include "game/dungeon3d/dungeon_cell_data.h"
#include "game/dungeon3d/dungeon_door_service.h"
#include "game/dungeon3d/dungeon_level_data.h"
#include "game/dungeon3d/dungeon_map_data.h"
#include "game/dungeon3d/dungeon_move_result.h"
#include "game/dungeon3d/dungeon_movement_service.h"
#include "game/dungeon3d/dungeon_runtime_state.h"

namespace ddd {

// Geheimgang-Tests fuer Burg Kroloc (Tile 2, Original Zeile 6010/6020-6022) --
// wortgleich zur Schatzhoehle, hier gegen die echten extrahierten Kroloc-
// Kartendaten verifiziert (siehe
// docs/kroloc_castle_map_format_and_extraction.md Abschnitt 4: Geheimtuer
// im Sonderabschnitt bei Ebene-Index 3, Spalte 10).
class TestKrolocCastleSecretPassages : public McpTestSuite {
    DDD_CLASS(TestKrolocCastleSecretPassages, McpTestSuite)
public:
    String suite_name() override;
    void test_search_finds_secret_passage_in_special_section();
    void test_secret_passage_pass_flag_is_single_use();
};

String TestKrolocCastleSecretPassages::suite_name() {
    return "kroloc_castle_secret_passages"_s;
}

void TestKrolocCastleSecretPassages::test_search_finds_secret_passage_in_special_section() {
    Ref<DungeonCatalog> catalog = make<DungeonCatalog>();
    Ref<DungeonMapData> map_data = catalog->load_by_id("kroloc_castle"_s);
    assert_true(map_data != nullptr, catalog->last_error);
    Ref<DungeonLevelData> special_level = map_data->get_level(3);
    assert_eq(special_level->get_tile_code(1, 10), DungeonCellData::DOOR);
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    state->level_index = 3;
    state->row = 1;
    state->col = 9;
    state->facing = DungeonRuntimeState::Facing::EAST;
    TypedArray<String> messages = DungeonDoorService::search(special_level, state, nullptr, true, "kroloc_castle"_s);
    assert_true(messages.has(DungeonDoorService::MSG_FOUND_SECRET_LINES()[1]));
    assert_true(state->door_pass_flag);
}

void TestKrolocCastleSecretPassages::test_secret_passage_pass_flag_is_single_use() {
    // Zwei Geheimgang-Zellen hintereinander: der erste Schritt verbraucht
    // den einmaligen Passierschein, der zweite (ohne erneutes Suchen)
    // bleibt blockiert -- kein dauerhafter Tuerzustand (siehe
    // dungeon_door_service.gd Klassendoku).
    Ref<DungeonLevelData> level = make<DungeonLevelData>(0, 1, 3, 1);
    level->cells = array_of<Ref<DungeonCellData>>(
        {make<DungeonCellData>(DungeonCellData::FREE, 0, 0), make<DungeonCellData>(DungeonCellData::DOOR, 0, 1),
         make<DungeonCellData>(DungeonCellData::DOOR, 0, 2)});
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    state->row = 0;
    state->col = 0;
    state->facing = DungeonRuntimeState::Facing::EAST;
    DungeonDoorService::search(level, state, nullptr, true, "kroloc_castle"_s);
    assert_true(state->door_pass_flag);
    Ref<DungeonMoveResult> move = DungeonMovementService::try_move_forward(level, state);
    assert_eq(move->outcome, DungeonMoveResult::MOVED);
    assert_eq(state->col, 1);
    assert_false(state->door_pass_flag);  // Passierschein ist nach einem Schritt verbraucht
    Ref<DungeonMoveResult> second_move = DungeonMovementService::try_move_forward(level, state);
    assert_eq(second_move->outcome, DungeonMoveResult::BLOCKED_WALL);
    assert_eq(state->col, 1);
}

static const ClassBinder<TestKrolocCastleSecretPassages> binder_TestKrolocCastleSecretPassages(
    "TestKrolocCastleSecretPassages", "res://tests/test_kroloc_castle_secret_passages.gd", [](ClassInfo& c) {
        c.test(
            "test_search_finds_secret_passage_in_special_section",
            &TestKrolocCastleSecretPassages::test_search_finds_secret_passage_in_special_section);
        c.test("test_secret_passage_pass_flag_is_single_use", &TestKrolocCastleSecretPassages::test_secret_passage_pass_flag_is_single_use);
    });

}  // namespace ddd
