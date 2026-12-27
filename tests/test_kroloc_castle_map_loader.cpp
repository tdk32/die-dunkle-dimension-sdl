// Uebersetzt aus tests/test_kroloc_castle_map_loader.gd
#include "tests/suite.h"

#include "game/dungeon3d/dungeon_catalog.h"
#include "game/dungeon3d/dungeon_cell_data.h"
#include "game/dungeon3d/dungeon_level_data.h"
#include "game/dungeon3d/dungeon_map_data.h"
#include "game/dungeon3d/dungeon_runtime_state.h"
#include "game/dungeon3d/dungeon_transition_service.h"

namespace ddd {

// Verifiziert die extrahierte Kartenstruktur von Burg Kroloc gegen
// docs/kroloc_castle_map_format_and_extraction.md Abschnitt 1/4.
class TestKrolocCastleMapLoader : public McpTestSuite {
    DDD_CLASS(TestKrolocCastleMapLoader, McpTestSuite)
public:
    String suite_name() override;
    Ref<DungeonMapData> _load();
    void test_three_full_levels_plus_special_section();
    void test_exactly_one_locked_gruft_cell_exists();
    void test_level_zero_has_exactly_one_exit_ladder();
    void test_special_section_back_ladder_leads_to_level_two();
};

String TestKrolocCastleMapLoader::suite_name() {
    return "kroloc_castle_map_loader"_s;
}

Ref<DungeonMapData> TestKrolocCastleMapLoader::_load() {
    Ref<DungeonCatalog> catalog = make<DungeonCatalog>();
    return catalog->load_by_id("kroloc_castle"_s);
}

void TestKrolocCastleMapLoader::test_three_full_levels_plus_special_section() {
    Ref<DungeonMapData> map_data = _load();
    assert_true(map_data != nullptr);
    assert_eq(map_data->level_count(), 4);
    for (Int i = 0; i < 3; ++i) {
        Ref<DungeonLevelData> level = map_data->get_level(i);
        assert_true(level != nullptr, "Ebene %d fehlt"_s % i);
        assert_eq(level->width, 20);
        assert_eq(level->height, 20);
        assert_eq(level->cell_count(), 400);
    }
    Ref<DungeonLevelData> special_level = map_data->get_level(3);
    assert_true(special_level != nullptr);
    assert_eq(special_level->width, 20);
    assert_eq(special_level->height, 3);
    assert_eq(special_level->cell_count(), 60);
}

void TestKrolocCastleMapLoader::test_exactly_one_locked_gruft_cell_exists() {
    Ref<DungeonMapData> map_data = _load();
    assert_true(map_data != nullptr);
    Int locked_count = 0;
    Int found_level = -1;
    Int found_row = -1;
    Int found_col = -1;
    for (Ref<DungeonLevelData> level : map_data->levels) {
        for (Int row = 0, row_end = level->height; row < row_end; ++row) {
            for (Int col = 0, col_end = level->width; col < col_end; ++col) {
                if (level->get_tile_code(row, col) == DungeonCellData::LOCKED) {
                    locked_count += 1;
                    found_level = level->level_index;
                    found_row = row;
                    found_col = col;
                }
            }
        }
    }
    assert_eq(locked_count, 1, "Es darf genau eine Gruft-Zelle (Tile 5) geben"_s);
    assert_eq(found_level, 3);
    assert_eq(found_row, 1);
    assert_eq(found_col, 16);
}

// Ebene 0 hat genau eine "Richtung Ausgang"-Leiter (die Startzelle selbst,
// Original-Kartenlegende "A"=Ausgang) und mehrere gleichwertige
// "tiefer hinein"-Leitern ("B"), siehe Inventaranalyse Abschnitt 4/9.
// Die Kartenlegende des Loesungshefts kennt genau EIN "A" (den Ausgang)
// und mehrere gleichwertige "B"-Leitern.
//
// Nr. 235: die Zaehlung lief frueher ueber `LADDER_UP`, weil die Extraktion
// 3<->4 vertauschte. In Burg Kroloc ist die Ausgangsrichtung die Kachel
// **4** -- Z. 920 zieht dort die Ebenenschrittweite ab. Welche Kachel zum
// Ausgang fuehrt, sagt `exit_is_upward`; der Test fragt sie, statt eine
// der beiden fest zu verdrahten, und bleibt so fuer die Schatzhoehle
// gueltig, wo es genau umgekehrt ist.
void TestKrolocCastleMapLoader::test_level_zero_has_exactly_one_exit_ladder() {
    Ref<DungeonMapData> map_data = _load();
    assert_true(map_data != nullptr);
    Int exit_tile = map_data->exit_is_upward ? DungeonCellData::LADDER_UP : DungeonCellData::LADDER_DOWN;
    Ref<DungeonLevelData> level = map_data->get_level(0);
    Int exit_ladders = 0;
    Int deeper_ladders = 0;
    for (Int row = 0, row_end = level->height; row < row_end; ++row) {
        for (Int col = 0, col_end = level->width; col < col_end; ++col) {
            Int tile = level->get_tile_code(row, col);
            if (tile == exit_tile) {
                exit_ladders += 1;
            } else if (tile == DungeonCellData::LADDER_UP || tile == DungeonCellData::LADDER_DOWN) {
                deeper_ladders += 1;
            }
        }
    }
    assert_eq(exit_ladders, 1, "genau ein 'A' in der Kartenlegende"_s);
    assert_true(deeper_ladders > 1, "Original-Kartenlegende beschreibt mehrere gleichwertige 'B'-Leitern"_s);
}

void TestKrolocCastleMapLoader::test_special_section_back_ladder_leads_to_level_two() {
    Ref<DungeonMapData> map_data = _load();
    assert_true(map_data != nullptr);
    Ref<DungeonLevelData> special_level = map_data->get_level(3);
    // Nr. 235: Rohwert 4 -- in Burg Kroloc die Richtung zum Ausgang, hier
    // also zurueck nach Gewoelbe 3.
    assert_eq(special_level->get_tile_code(1, 0), DungeonCellData::LADDER_DOWN);
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    state->level_index = 3;
    state->row = 1;
    state->col = 0;
    Ref<DungeonTransitionService> service = make<DungeonTransitionService>();
    String outcome = service->try_climb(map_data, state);
    assert_eq(outcome, DungeonTransitionService::RESULT_MOVED);
    assert_eq(state->level_index, 2);
}

static const ClassBinder<TestKrolocCastleMapLoader> binder_TestKrolocCastleMapLoader(
    "TestKrolocCastleMapLoader", "res://tests/test_kroloc_castle_map_loader.gd", [](ClassInfo& c) {
        c.test("test_three_full_levels_plus_special_section", &TestKrolocCastleMapLoader::test_three_full_levels_plus_special_section);
        c.test("test_exactly_one_locked_gruft_cell_exists", &TestKrolocCastleMapLoader::test_exactly_one_locked_gruft_cell_exists);
        c.test("test_level_zero_has_exactly_one_exit_ladder", &TestKrolocCastleMapLoader::test_level_zero_has_exactly_one_exit_ladder);
        c.test(
            "test_special_section_back_ladder_leads_to_level_two",
            &TestKrolocCastleMapLoader::test_special_section_back_ladder_leads_to_level_two);
    });

}  // namespace ddd
