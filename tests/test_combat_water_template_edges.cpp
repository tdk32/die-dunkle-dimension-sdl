// Uebersetzt aus tests/test_combat_water_template_edges.gd
#include "tests/suite.h"

#include "game/combat/combat_map_data.h"
#include "game/combat/combat_map_loader.h"
#include "game/map/world_tile_types.h"
#include "game/world/world_encounter_data.h"

namespace ddd {

// Prueft die Randzellen der Wasser-Vorlage (siehe
// docs/combat_generic_terrain_pattern_analysis.md): Zeilen 5 (Rest)-10
// (ausserhalb der Untiefen-Hindernisse) zeigen die Standardgrundflaeche aus
// DDD-Quellcode.bas Z. 63 (Grasland + 2x Buschland(4) + 3x Dekor-A(24)), NICHT
// den Weltkarten-Ausschnitt (frueherer, live per VICE-MCP an einem echten
// Bruecken-Zufallskampf widerlegter Stand dieser Suite -- derselbe Z. 63
// Vorlauf gilt fuer Wasser wie fuer Bruecke, siehe Analyse Abschnitt 3).
// Zeilen 0-4 (deterministische Wasserflaeche) bleiben unveraendert
// (Regressionsschutz).
class TestCombatWaterTemplateEdges : public McpTestSuite {
    DDD_CLASS(TestCombatWaterTemplateEdges, McpTestSuite)
public:
    static const TypedArray<Int>& _EDGE_ALLOWED_VALUES();
    // Abweichung Nr. 113. Hier stand bis 2026-08-20 `decor_a_count <= 3` --
    // aus der Bruecken-Suite uebernommen, wo die Zahl stimmt. Fuer die
    // Wasservorlage ist sie falsch, und der Test war deshalb **flaky**:
    //
    //   63  POKE2,3:SYS5782:POKE2,4:SYS5856:SYS5856:POKE2,24:FORI=1TO3:SYS5856:NEXT
    //   482 FORI=0TO54:POKE832+I,1:NEXT:FORI=1TO6:POKE887+11*RND(TI),2:NEXT:
    //       FORI=1TO8:POKE876+11*RND(1),2:NEXT:POKE887+11*RND(TI),24:GOTO67
    //   483 (Bruecke) … :POKE888,3:IFK=2THENL=3:GOTO63     <- KEIN weiteres ,24
    //
    // Z. 63 streut drei Dekor-A ueber das ganze Feld, Z. 482 setzt in Zeile 5
    // ein **viertes**. Sichtbar bleiben bis zu vier -- naemlich dann, wenn alle
    // drei aus Z. 63 in den Zeilen 5-10 landen (die Zeilen 0-4 werden von
    // Z. 482 mit Wasser ueberschrieben) und das vierte auf eine noch freie
    // Zelle faellt. Das passiert selten genug, um jahrelang gruen zu bleiben,
    // und traf am 2026-08-20 im dritten Gesamtlauf des Tages zu.
    //
    // Geprueft wird jetzt die REGEL mit ihrer Herkunft, nicht eine Zahl:
    // die Obergrenze ist vier, sie wird auch tatsaechlich erreicht, und das
    // vierte Stueck liegt in Zeile 5. Der Gegenfall steht in
    // `test_combat_bridge_template_edges.gd` (dort bleibt es bei drei) und
    // unten in `test_no_decor_survives_in_the_water_rows()`.
    static constexpr Int _WATER_DECOR_MAXIMUM = 4;
    static constexpr Int _WATER_DECOR_ROW = 5;

    String suite_name() override;
    Ref<WorldEncounterData> _encounter();
    void test_top_four_rows_remain_shallow_water();
    void test_row_four_carries_the_eight_extra_shoals();
    void test_row_five_mixes_default_fill_shoals_and_the_single_decoration();
    void test_bottom_rows_use_default_fill_value_set();
    Int _count_tiles(Ref<CombatMapData> map_data, Int value);
    void test_default_fill_obstacle_counts_never_exceed_source_maximum();
    void test_no_decor_survives_in_the_water_rows();
};

const TypedArray<Int>& TestCombatWaterTemplateEdges::_EDGE_ALLOWED_VALUES() {
    static const TypedArray<Int> value = array_of<Int>({WorldTileTypes::Id::TERRAIN_GRASSLAND, WorldTileTypes::Id::TERRAIN_BUSHLAND, 24});
    return value;
}

String TestCombatWaterTemplateEdges::suite_name() {
    return "combat_water_template_edges"_s;
}

Ref<WorldEncounterData> TestCombatWaterTemplateEdges::_encounter() {
    Ref<WorldEncounterData> encounter = make<WorldEncounterData>("water_edge_test"_s);
    encounter->enemy_name = "Wassermann"_s;
    encounter->enemy_count = 1;
    encounter->terrain_id = WorldTileTypes::Id::TERRAIN_GRASSLAND;
    encounter->world_position = Vector2i(58, 84);
    encounter->player_level = 1;
    encounter->travel_mode = WorldTileTypes::TravelMode::FOOT;
    return encounter;
}

// Zeilen 0-3 bleiben deterministisch TERRAIN_WATER_SHALLOW
// (Regressionsschutz). Zeile 4 gehoert NICHT mehr dazu: Z. 482 streut dort
// acht weitere Untiefen (`FORI=1TO8:POKE876+11*RND(1),2`), was der Port bis
// 2026-08-20 uebersehen hatte -- dieser Test hat die Luecke mit
// festgeschrieben.
void TestCombatWaterTemplateEdges::test_top_four_rows_remain_shallow_water() {
    Ref<CombatMapLoader> loader = make<CombatMapLoader>();
    Ref<CombatMapData> map_data = [&] {
        const Ref<WorldEncounterData> part1 = _encounter();
        const Int part2 = WorldTileTypes::TravelMode::FOOT;
        const Ref<RandomNumberGenerator> part3 = make<RandomNumberGenerator>();
        return loader->build_for_encounter(part1, part2, part3);
    }();
    assert_true(map_data != nullptr);
    for (Int row = 0; row < 4; ++row) {
        for (Int col = 0; col < 11; ++col) {
            assert_eq(
                map_data->tiles[row][col], WorldTileTypes::Id::TERRAIN_WATER_SHALLOW,
                "Zeile %d Spalte %d muss TERRAIN_WATER_SHALLOW bleiben"_s % array({row, col}));
        }
    }
}

// Zeile 4 traegt die acht Untiefen aus Z. 482 -- mit Wiederholung gewuerfelt,
// es sind also HOECHSTENS acht verschiedene Zellen, und der Rest der Zeile
// bleibt flaches Wasser.
void TestCombatWaterTemplateEdges::test_row_four_carries_the_eight_extra_shoals() {
    Ref<CombatMapLoader> loader = make<CombatMapLoader>();
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(3);
    TypedArray<Int> shoal_counts;
    for (Int _round = 0; _round < 40; ++_round) {
        Ref<CombatMapData> map_data = loader->build_for_encounter(_encounter(), WorldTileTypes::TravelMode::FOOT, rng);
        Int shoals = 0;
        for (Int col = 0; col < 11; ++col) {
            Int value = map_data->tiles[4][col];
            if (value == WorldTileTypes::Id::TERRAIN_WATER_SHOAL) {
                shoals += 1;
            } else {
                assert_eq(value, WorldTileTypes::Id::TERRAIN_WATER_SHALLOW, "Zeile 4 kennt nur Wasser und Untiefen"_s);
            }
        }
        assert_true(shoals > 0 && shoals <= 8, "hoechstens acht Untiefen, waren %d"_s % shoals);
        shoal_counts.append(shoals);
    }
    Int total = 0;
    for (Int value : shoal_counts) {
        total += value;
    }
    double average = double(total) / double(shoal_counts.size());
    // Acht Wuerfe auf elf Spalten mit Wiederholung treffen im Mittel
    // 11 * (1 - (10/11)^8) = 5,6 verschiedene Zellen.
    assert_true(absf(average - 5.6) < 0.6, "im Mittel 5,6 verschiedene Untiefen erwartet, waren %.2f"_s % average);
}

// Zeile 5 traegt drei Dinge uebereinander: die Standardgrundflaeche aus
// Z. 63, die sechs Untiefen und das eine Dekorzeichen aus Z. 482. Der Test
// prueft frueher gegen `blocked_cells` -- die Liste gibt es hier nicht
// mehr, weil das Original keine solche Sonderliste kennt (die
// Begehbarkeit haengt am Kachelwert, Z. 88: `IFJ<3ORJ>11`).
void TestCombatWaterTemplateEdges::test_row_five_mixes_default_fill_shoals_and_the_single_decoration() {
    Ref<CombatMapLoader> loader = make<CombatMapLoader>();
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(7);
    TypedArray<Int> allowed = _EDGE_ALLOWED_VALUES().duplicate();
    allowed.append(WorldTileTypes::Id::TERRAIN_WATER_SHOAL);
    for (Int _round = 0; _round < 20; ++_round) {
        Ref<CombatMapData> map_data = loader->build_for_encounter(_encounter(), WorldTileTypes::TravelMode::FOOT, rng);
        assert_true(map_data != nullptr);
        Int shoals = 0;
        for (Int col = 0; col < 11; ++col) {
            Int actual = map_data->tiles[5][col];
            assert_true(allowed.has(actual), "Zeile 5 Spalte %d: unerwarteter Wert %d"_s % array({col, actual}));
            if (actual == WorldTileTypes::Id::TERRAIN_WATER_SHOAL) {
                shoals += 1;
            }
        }
        assert_true(shoals <= 6, "hoechstens sechs Untiefen in Zeile 5, waren %d"_s % shoals);
    }
}

// Zeilen 6-10 (komplett ausserhalb jeder POKE-Sequenz) zeigen die
// Standardgrundflaeche, nicht mehr pauschal TERRAIN_GRASSLAND und auch
// nicht den Weltkarten-Ausschnitt.
void TestCombatWaterTemplateEdges::test_bottom_rows_use_default_fill_value_set() {
    Ref<CombatMapLoader> loader = make<CombatMapLoader>();
    Ref<CombatMapData> map_data = [&] {
        const Ref<WorldEncounterData> part1 = _encounter();
        const Int part2 = WorldTileTypes::TravelMode::FOOT;
        const Ref<RandomNumberGenerator> part3 = make<RandomNumberGenerator>();
        return loader->build_for_encounter(part1, part2, part3);
    }();
    assert_true(map_data != nullptr);
    for (Int row = 6; row < 11; ++row) {
        for (Int col = 0; col < 11; ++col) {
            Int actual = map_data->tiles[row][col];
            assert_true(
                _EDGE_ALLOWED_VALUES().has(actual),
                "Zelle (%d,%d) muss Standardgrundflaeche zeigen, nicht %d"_s % array({col, row, actual}));
        }
    }
}

Int TestCombatWaterTemplateEdges::_count_tiles(Ref<CombatMapData> map_data, Int value) {
    Int total = 0;
    for (Int y = 0, y_end = map_data->height; y < y_end; ++y) {
        for (Int x = 0, x_end = map_data->width; x < x_end; ++x) {
            if (map_data->tiles[y][x] == value) {
                total += 1;
            }
        }
    }
    return total;
}

void TestCombatWaterTemplateEdges::test_default_fill_obstacle_counts_never_exceed_source_maximum() {
    Ref<CombatMapLoader> loader = make<CombatMapLoader>();
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(20260820);
    Int highest_decor = 0;
    for (Int _round = 0; _round < 200; ++_round) {
        Ref<CombatMapData> map_data = loader->build_for_encounter(_encounter(), WorldTileTypes::TravelMode::FOOT, rng);
        assert_true(map_data != nullptr);
        Int bush_count = _count_tiles(map_data, WorldTileTypes::Id::TERRAIN_BUSHLAND);
        Int decor_a_count = _count_tiles(map_data, 24);
        assert_true(bush_count <= 2, "Z. 63 streut zwei Buschland, gefunden: %d"_s % bush_count);
        assert_true(
            decor_a_count <= _WATER_DECOR_MAXIMUM,
            "Z. 63 (drei) + Z. 482 (eins) ergeben hoechstens vier Dekor-A, gefunden: %d"_s % decor_a_count);
        highest_decor = maxi(highest_decor, decor_a_count);
    }
    // Bewegliches Pruefmass: ohne diesen Satz waere das Anheben der Grenze
    // von drei auf vier eine unpruefbare Lockerung.
    assert_eq(highest_decor, _WATER_DECOR_MAXIMUM, "In 200 Durchlaeufen muss die Vier aus Z. 63+482 mindestens einmal vorkommen"_s);
}

// Woher das vierte Stueck kommt: Z. 482 ueberschreibt die Zeilen 0-4
// vollstaendig mit Wasser, das zusaetzliche `POKE887+11*RND(TI),24` trifft
// Zeile 5. In den Wasserzeilen darf deshalb nie ein Dekor-A stehen -- eine
// Umsetzung, die einfach ein viertes Stueck irgendwohin streut, wird hier
// rot.
void TestCombatWaterTemplateEdges::test_no_decor_survives_in_the_water_rows() {
    Ref<CombatMapLoader> loader = make<CombatMapLoader>();
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(4711);
    for (Int _round = 0; _round < 50; ++_round) {
        Ref<CombatMapData> map_data = loader->build_for_encounter(_encounter(), WorldTileTypes::TravelMode::FOOT, rng);
        for (Int row = 0; row < 5; ++row) {
            for (Int col = 0; col < 11; ++col) {
                assert_true(
                    map_data->tiles[row][col] != 24,
                    "Zeile %d Spalte %d traegt Dekor-A, obwohl Z. 482 dort Wasser setzt"_s % array({row, col}));
            }
        }
    }
}

static const ClassBinder<TestCombatWaterTemplateEdges> binder_TestCombatWaterTemplateEdges(
    "TestCombatWaterTemplateEdges", "res://tests/test_combat_water_template_edges.gd", [](ClassInfo& c) {
        c.test("test_top_four_rows_remain_shallow_water", &TestCombatWaterTemplateEdges::test_top_four_rows_remain_shallow_water);
        c.test("test_row_four_carries_the_eight_extra_shoals", &TestCombatWaterTemplateEdges::test_row_four_carries_the_eight_extra_shoals);
        c.test(
            "test_row_five_mixes_default_fill_shoals_and_the_single_decoration",
            &TestCombatWaterTemplateEdges::test_row_five_mixes_default_fill_shoals_and_the_single_decoration);
        c.test("test_bottom_rows_use_default_fill_value_set", &TestCombatWaterTemplateEdges::test_bottom_rows_use_default_fill_value_set);
        c.test(
            "test_default_fill_obstacle_counts_never_exceed_source_maximum",
            &TestCombatWaterTemplateEdges::test_default_fill_obstacle_counts_never_exceed_source_maximum);
        c.test("test_no_decor_survives_in_the_water_rows", &TestCombatWaterTemplateEdges::test_no_decor_survives_in_the_water_rows);
    });

}  // namespace ddd
