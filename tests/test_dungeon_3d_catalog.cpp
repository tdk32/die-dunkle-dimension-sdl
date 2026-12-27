// Uebersetzt aus tests/test_dungeon_3d_catalog.gd
#include "tests/suite.h"

#include "game/dungeon3d/dungeon_catalog.h"
#include "game/dungeon3d/dungeon_cell_data.h"
#include "game/dungeon3d/dungeon_level_data.h"
#include "game/dungeon3d/dungeon_map_data.h"
#include "game/dungeon3d/dungeon_runtime_state.h"

namespace ddd {

// Stufe 16: Katalogtests fuer DungeonCatalog (Auflistung/Laden per ID,
// siehe docs/dungeon3d_architecture.md).
class TestDungeon3dCatalog : public McpTestSuite {
    DDD_CLASS(TestDungeon3dCatalog, McpTestSuite)
public:
    String suite_name() override;
    void test_list_available_ids_contains_schatzhoehle();
    void test_load_by_id_returns_valid_map();
    void test_load_by_id_start_position_matches_verified_original();
    void test_load_by_id_unknown_id_fails_gracefully();
    void test_load_from_file_with_malformed_json_fails_gracefully();
    void test_load_from_file_missing_path_fails_gracefully();
    void test_all_nine_levels_have_documented_tile_counts();
    void test_every_vault_has_a_way_back_up();
    void test_the_two_corrected_cells_match_the_letters_and_the_runtime_poke();
};

String TestDungeon3dCatalog::suite_name() {
    return "dungeon_3d_catalog"_s;
}

void TestDungeon3dCatalog::test_list_available_ids_contains_schatzhoehle() {
    TypedArray<String> ids = DungeonCatalog::list_available_ids();
    assert_true(ids.has("schatzhoehle"_s), "data/dungeons/schatzhoehle.json sollte gelistet werden"_s);
}

void TestDungeon3dCatalog::test_load_by_id_returns_valid_map() {
    Ref<DungeonCatalog> catalog = make<DungeonCatalog>();
    Ref<DungeonMapData> map_data = catalog->load_by_id("schatzhoehle"_s);
    assert_true(map_data != nullptr, catalog->last_error);
    assert_eq(map_data->id, "schatzhoehle"_s);
    assert_eq(map_data->width, 12);
    assert_eq(map_data->level_count(), 9);
}

void TestDungeon3dCatalog::test_load_by_id_start_position_matches_verified_original() {
    // Verifiziert gegen docs/original_3d_dungeon_inventory.md Abschnitt 2.2:
    // Ebene 0, Zeile 3, Spalte 2, auf Tile 3 (Leiter hoch).
    Ref<DungeonCatalog> catalog = make<DungeonCatalog>();
    Ref<DungeonMapData> map_data = catalog->load_by_id("schatzhoehle"_s);
    assert_true(map_data != nullptr, catalog->last_error);
    assert_eq(map_data->start_level_index, 0);
    assert_eq(map_data->start_row, 3);
    assert_eq(map_data->start_col, 2);
    assert_eq(map_data->start_facing, DungeonRuntimeState::Facing::NORTH);
    Ref<DungeonLevelData> start_level = map_data->get_level(map_data->start_level_index);
    assert_true(start_level != nullptr);
    assert_eq(start_level->get_tile_code(map_data->start_row, map_data->start_col), DungeonCellData::LADDER_UP);
}

void TestDungeon3dCatalog::test_load_by_id_unknown_id_fails_gracefully() {
    Ref<DungeonCatalog> catalog = make<DungeonCatalog>();
    Ref<DungeonMapData> map_data = catalog->load_by_id("does_not_exist"_s);
    assert_true(map_data == nullptr);
    assert_contains(catalog->last_error, "nicht gefunden"_s);
}

// Deckt die im Auftrag als "test_dungeon_3d_map_loader.gd" benannte
// Zustaendigkeit ab -- DungeonCatalog IST der Loader (siehe
// docs/dungeon3d_architecture.md), keine separate Klasse noetig, daher
// hier statt in einer zweiten Testdatei.
void TestDungeon3dCatalog::test_load_from_file_with_malformed_json_fails_gracefully() {
    String tmp_path = "user://_test_malformed_dungeon.json"_s;
    Ref<FileAccess> file = FileAccess::open(tmp_path, FileAccess::WRITE);
    file->store_string("{ this is not valid json"_s);
    file->close();
    Ref<DungeonCatalog> catalog = make<DungeonCatalog>();
    Ref<DungeonMapData> map_data = catalog->load_from_file(tmp_path);
    assert_true(map_data == nullptr);
    assert_contains(catalog->last_error, "Ungueltiges JSON"_s);
    DirAccess::remove_absolute(ProjectSettings::globalize_path(tmp_path));
}

void TestDungeon3dCatalog::test_load_from_file_missing_path_fails_gracefully() {
    Ref<DungeonCatalog> catalog = make<DungeonCatalog>();
    Ref<DungeonMapData> map_data = catalog->load_from_file("res://data/dungeons/does_not_exist.json"_s);
    assert_true(map_data == nullptr);
    assert_contains(catalog->last_error, "nicht gefunden"_s);
}

// Verifiziert alle 9 Ebenen gegen die extrahierten Original-Werte aus
// docs/original_3d_dungeon_inventory.md Abschnitt 2.1 (Wand-/Tuer-/
// Leiterzahlen je Ebene).
void TestDungeon3dCatalog::test_all_nine_levels_have_documented_tile_counts() {
    Ref<DungeonCatalog> catalog = make<DungeonCatalog>();
    Ref<DungeonMapData> map_data = catalog->load_by_id("schatzhoehle"_s);
    assert_true(map_data != nullptr, catalog->last_error);
    assert_eq(map_data->level_count(), 9);
    Array expected_cell_counts = array({144, 144, 144, 144, 144, 144, 144, 144, 36});
    for (Int i = 0; i < 9; ++i) {
        Ref<DungeonLevelData> level = map_data->get_level(i);
        assert_true(level != nullptr, "Ebene %d fehlt"_s % i);
        assert_eq(level->cell_count(), expected_cell_counts[i], "Ebene %d hat falsche Zellenzahl"_s % i);
    }
    Ref<DungeonLevelData> special_level = map_data->get_level(8);
    assert_eq(special_level->height, 3);
    assert_eq(special_level->width, 12);
}

// Der Test, der den Fehler haette finden muessen: aus jedem Gewoelbe muss
// ein Rueckweg nach oben fuehren. Bis 2026-08-12 hatte das 8. Gewoelbe
// KEINE einzige Leiter nach oben -- der Spieler kam hinein und nicht mehr
// heraus. Das ist kein Portierungsfehler, sondern ein Fehler der
// ausgelieferten Originalauflage, den die German Design Group selbst per
// Korrekturbrief behoben hat (`1 POKE 7463,3` in DDD.TWNM, siehe
// data/dungeons/schatzhoehle.json "corrections").
void TestDungeon3dCatalog::test_every_vault_has_a_way_back_up() {
    Ref<DungeonCatalog> catalog = make<DungeonCatalog>();
    Ref<DungeonMapData> map_data = catalog->load_by_id("schatzhoehle"_s);
    assert_true(map_data != nullptr, catalog->last_error);
    for (Int level_index = 0, level_index_end = map_data->level_count(); level_index < level_index_end; ++level_index) {
        Ref<DungeonLevelData> level = map_data->get_level(level_index);
        Int ladders_up = 0;
        for (Int row = 0, row_end = level->height; row < row_end; ++row) {
            for (Int col = 0, col_end = level->width; col < col_end; ++col) {
                if (level->get_tile_code(row, col) == DungeonCellData::LADDER_UP) {
                    ladders_up += 1;
                }
            }
        }
        assert_true(ladders_up > 0, "Gewoelbe %d hat keinen Rueckweg nach oben"_s % level->gewoelbe_nr);
    }
}

// Die beiden Zellen, die von den Rohdaten abweichen. Beide Abweichungen
// sind in der Kartendatei selbst begruendet ("corrections"): die eine ist
// die Herausgeberkorrektur, die andere holt einen Laufzeit-POKE des
// Originals nach (`twnm` Z. 10 `POKE6777,4`, laeuft bei JEDEM Betreten).
void TestDungeon3dCatalog::test_the_two_corrected_cells_match_the_letters_and_the_runtime_poke() {
    Ref<DungeonCatalog> catalog = make<DungeonCatalog>();
    Ref<DungeonMapData> map_data = catalog->load_by_id("schatzhoehle"_s);
    assert_true(map_data != nullptr, catalog->last_error);
    assert_eq(
        map_data->get_level(7)->get_tile_code(11, 0), DungeonCellData::LADDER_UP,
        "8. Gewoelbe, Adresse 7463: Korrekturbrief verlangt Leiter hoch"_s);
    assert_eq(
        map_data->get_level(3)->get_tile_code(1, 10), DungeonCellData::LADDER_DOWN,
        "4. Gewoelbe, Adresse 6777: twnm Z. 10 pokt dort eine Leiter runter"_s);
}

static const ClassBinder<TestDungeon3dCatalog> binder_TestDungeon3dCatalog(
    "TestDungeon3dCatalog", "res://tests/test_dungeon_3d_catalog.gd", [](ClassInfo& c) {
        c.test("test_list_available_ids_contains_schatzhoehle", &TestDungeon3dCatalog::test_list_available_ids_contains_schatzhoehle);
        c.test("test_load_by_id_returns_valid_map", &TestDungeon3dCatalog::test_load_by_id_returns_valid_map);
        c.test(
            "test_load_by_id_start_position_matches_verified_original",
            &TestDungeon3dCatalog::test_load_by_id_start_position_matches_verified_original);
        c.test("test_load_by_id_unknown_id_fails_gracefully", &TestDungeon3dCatalog::test_load_by_id_unknown_id_fails_gracefully);
        c.test(
            "test_load_from_file_with_malformed_json_fails_gracefully",
            &TestDungeon3dCatalog::test_load_from_file_with_malformed_json_fails_gracefully);
        c.test(
            "test_load_from_file_missing_path_fails_gracefully", &TestDungeon3dCatalog::test_load_from_file_missing_path_fails_gracefully);
        c.test("test_all_nine_levels_have_documented_tile_counts", &TestDungeon3dCatalog::test_all_nine_levels_have_documented_tile_counts);
        c.test("test_every_vault_has_a_way_back_up", &TestDungeon3dCatalog::test_every_vault_has_a_way_back_up);
        c.test(
            "test_the_two_corrected_cells_match_the_letters_and_the_runtime_poke",
            &TestDungeon3dCatalog::test_the_two_corrected_cells_match_the_letters_and_the_runtime_poke);
    });

}  // namespace ddd
