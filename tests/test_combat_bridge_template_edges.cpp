// Uebersetzt aus tests/test_combat_bridge_template_edges.gd
#include "tests/suite.h"

#include "game/combat/combat_map_data.h"
#include "game/combat/combat_map_loader.h"
#include "game/map/world_tile_types.h"
#include "game/world/world_encounter_data.h"

namespace ddd {

// Prueft die Randzellen der Bruecken-Vorlage (siehe
// docs/combat_generic_terrain_pattern_analysis.md): Zellen ausserhalb der
// beiden explizit gePOKEten Bereiche (Wasserstreifen/Decksequenz) zeigen
// die Standardgrundflaeche aus DDD-Quellcode.bas Z. 63 (Grasland + 2x
// Buschland(4) + 3x Dekor-A(24)), NICHT den Weltkarten-Ausschnitt (frueherer,
// live per VICE-MCP widerlegter Stand dieser Suite -- ein echter
// Bruecken-Zufallskampf zeigte im $0340-Kampfpuffer exakt diese
// Wertverteilung in den Randzellen, siehe Analyse Abschnitt 3).
// Deck/Wasserstreifen selbst bleiben unveraendert (Regressionsschutz fuer
// bereits bestehende, quellcodebelegte Zellen).
class TestCombatBridgeTemplateEdges : public McpTestSuite {
    DDD_CLASS(TestCombatBridgeTemplateEdges, McpTestSuite)
public:
    static const TypedArray<Int>& _EDGE_ALLOWED_VALUES();

    String suite_name() override;
    Ref<WorldEncounterData> _encounter();
    void test_deck_cells_remain_bridge_tile();
    void test_water_strip_cells_remain_shoal_tile();
    void test_corner_cells_use_default_fill_value_set();
    void test_default_fill_obstacle_counts_never_exceed_source_maximum();
    void test_player_spawn_cell_uses_default_fill_value_set();
    void test_bridge_player_cell_is_always_grassland();
};

const TypedArray<Int>& TestCombatBridgeTemplateEdges::_EDGE_ALLOWED_VALUES() {
    static const TypedArray<Int> value = array_of<Int>({WorldTileTypes::Id::TERRAIN_GRASSLAND, WorldTileTypes::Id::TERRAIN_BUSHLAND, 24});
    return value;
}

String TestCombatBridgeTemplateEdges::suite_name() {
    return "combat_bridge_template_edges"_s;
}

Ref<WorldEncounterData> TestCombatBridgeTemplateEdges::_encounter() {
    Ref<WorldEncounterData> encounter = make<WorldEncounterData>("bridge_edge_test"_s);
    encounter->enemy_name = "Brueckentrolle"_s;
    encounter->enemy_count = 2;
    encounter->terrain_id = WorldTileTypes::Id::TERRAIN_BRIDGE;
    encounter->world_position = Vector2i(58, 84);
    encounter->player_level = 1;
    encounter->travel_mode = WorldTileTypes::TravelMode::FOOT;
    return encounter;
}

// Deckflaeche (Zeilen 3-7/Spalten 2-8) bleibt TERRAIN_BRIDGE, unabhaengig
// vom Randzellen-Fix (Regressionsschutz).
void TestCombatBridgeTemplateEdges::test_deck_cells_remain_bridge_tile() {
    Ref<CombatMapLoader> loader = make<CombatMapLoader>();
    Ref<CombatMapData> map_data = [&] {
        const Ref<WorldEncounterData> part1 = _encounter();
        const Int part2 = WorldTileTypes::TravelMode::FOOT;
        const Ref<RandomNumberGenerator> part3 = make<RandomNumberGenerator>();
        return loader->build_for_encounter(part1, part2, part3);
    }();
    assert_true(map_data != nullptr);
    for (Int row = 3; row < 8; ++row) {
        for (Int col = 2; col < 9; ++col) {
            assert_eq(
                map_data->tiles[row][col], WorldTileTypes::Id::TERRAIN_BRIDGE,
                "Deckzelle (%d,%d) muss TERRAIN_BRIDGE bleiben"_s % array({col, row}));
        }
    }
}

// Wasserstreifen (Zeilen 0-2/8-10, Spalten 3-7) bleiben TERRAIN_WATER_SHOAL.
void TestCombatBridgeTemplateEdges::test_water_strip_cells_remain_shoal_tile() {
    Ref<CombatMapLoader> loader = make<CombatMapLoader>();
    Ref<CombatMapData> map_data = [&] {
        const Ref<WorldEncounterData> part1 = _encounter();
        const Int part2 = WorldTileTypes::TravelMode::FOOT;
        const Ref<RandomNumberGenerator> part3 = make<RandomNumberGenerator>();
        return loader->build_for_encounter(part1, part2, part3);
    }();
    assert_true(map_data != nullptr);
    for (Int row : array_of<Int>({0, 1, 2, 8, 9, 10})) {
        for (Int col = 3; col < 8; ++col) {
            assert_eq(
                map_data->tiles[row][col], WorldTileTypes::Id::TERRAIN_WATER_SHOAL,
                "Wasserstreifenzelle (%d,%d) muss TERRAIN_WATER_SHOAL bleiben"_s % array({col, row}));
        }
    }
}

// Eckzellen (ausserhalb beider POKE-Bereiche) zeigen die Standardgrundflaeche
// (Grasland/Buschland/Dekor-A), nicht mehr den Weltkarten-Ausschnitt.
void TestCombatBridgeTemplateEdges::test_corner_cells_use_default_fill_value_set() {
    Ref<CombatMapLoader> loader = make<CombatMapLoader>();
    Ref<CombatMapData> map_data = [&] {
        const Ref<WorldEncounterData> part1 = _encounter();
        const Int part2 = WorldTileTypes::TravelMode::FOOT;
        const Ref<RandomNumberGenerator> part3 = make<RandomNumberGenerator>();
        return loader->build_for_encounter(part1, part2, part3);
    }();
    assert_true(map_data != nullptr);
    for (Int row : array_of<Int>({0, 1, 2, 8, 9, 10})) {
        for (Int col : array_of<Int>({0, 1, 2, 8, 9, 10})) {
            Int actual = map_data->tiles[row][col];
            assert_true(
                _EDGE_ALLOWED_VALUES().has(actual),
                "Eckzelle (%d,%d) muss Standardgrundflaeche zeigen (Grasland/Buschland/Dekor-A), nicht %d"_s % array({col, row, actual}));
        }
    }
}

// Hoechstens 2x Buschland(4) und hoechstens 3x Dekor-A(24) in der gesamten Karte
// (Z. 63: "POKE2,4:SYS5856:SYS5856:POKE2,24:FORI=1TO3:SYS5856:NEXT") -- NICHT
// zwingend exakt, da ein Standardgrundflaechen-Poke zufaellig in den
// nachfolgend ueberschriebenen Wasserstreifen/Deckbereich fallen und dort
// wieder verschwinden kann (live per VICE-MCP an einem konkreten Kampf exakt
// 2/3 beobachtet, aber das ist KEINE algorithmische Garantie -- nur eine
// unveraenderliche Obergrenze).
// **Der Gegenfall zu Abweichung Nr. 113** (siehe
// test_combat_water_template_edges.gd): die Bruecke bleibt bei DREI. Z. 483
// endet auf `POKE888,3:IFK=2THENL=3:GOTO63` und setzt kein weiteres `,24` --
// die Wasservorlage (Z. 482) tut es und kommt deshalb auf vier. Wer die
// Grenze hier ebenfalls auf vier hebt, macht diesen Test rot.
//
// Der Lauf geht ueber 200 Runden mit festem Seed: die alte Fassung baute
// EINE Karte mit ungeseedetem RNG und traf die Obergrenze deshalb nur
// zufaellig -- genau die Schwaeche, die Nr. 113 in der Wasser-Suite
// jahrelang gruen gehalten hat.
void TestCombatBridgeTemplateEdges::test_default_fill_obstacle_counts_never_exceed_source_maximum() {
    Ref<CombatMapLoader> loader = make<CombatMapLoader>();
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(20260820);
    Int highest_decor = 0;
    for (Int _round = 0; _round < 200; ++_round) {
        Ref<CombatMapData> map_data = loader->build_for_encounter(_encounter(), WorldTileTypes::TravelMode::FOOT, rng);
        assert_true(map_data != nullptr);
        Int bush_count = 0;
        Int decor_a_count = 0;
        for (Int y = 0, y_end = map_data->height; y < y_end; ++y) {
            for (Int x = 0, x_end = map_data->width; x < x_end; ++x) {
                switch (map_data->tiles[y][x]) {
                    case WorldTileTypes::Id::TERRAIN_BUSHLAND: {
                        bush_count += 1;
                        break;
                    }
                    case 24: {
                        decor_a_count += 1;
                        break;
                    }
                }
            }
        }
        assert_true(bush_count <= 2, "hoechstens 2x Buschland(4) moeglich (POKE2,4:SYS5856:SYS5856), gefunden: %d"_s % bush_count);
        assert_true(
            decor_a_count <= 3, "hoechstens 3x Dekor-A(24) moeglich (POKE2,24:FORI=1TO3:SYS5856:NEXT), gefunden: %d"_s % decor_a_count);
        highest_decor = maxi(highest_decor, decor_a_count);
    }
    assert_eq(highest_decor, 3, "In 200 Durchlaeufen muss die Drei aus Z. 63 mindestens einmal vorkommen"_s);
}

// Spielerfeld (1,5) liegt in der Randzone -- muss ebenfalls die
// Standardgrundflaeche zeigen (kein Weltkarten-Ausschnitt mehr).
void TestCombatBridgeTemplateEdges::test_player_spawn_cell_uses_default_fill_value_set() {
    Ref<CombatMapLoader> loader = make<CombatMapLoader>();
    Ref<CombatMapData> map_data = [&] {
        const Ref<WorldEncounterData> part1 = _encounter();
        const Int part2 = WorldTileTypes::TravelMode::FOOT;
        const Ref<RandomNumberGenerator> part3 = make<RandomNumberGenerator>();
        return loader->build_for_encounter(part1, part2, part3);
    }();
    assert_true(map_data != nullptr);
    assert_true(_EDGE_ALLOWED_VALUES().has(map_data->tiles[5][1]));
}

// Z. 483 `POKE888,3`: `888` ist $0340+56, also die Zelle (1,5) -- der
// Brueckenspawn. Er liegt neben der Fahrbahn auf der Standardgrundflaeche,
// wo eines der fuenf Z.-63-Hindernisse landen kann; das Original raeumt ihn
// deshalb genauso frei wie (5,9) im Normalfall.
void TestCombatBridgeTemplateEdges::test_bridge_player_cell_is_always_grassland() {
    Ref<CombatMapLoader> loader = make<CombatMapLoader>();
    for (Int seed_value = 0; seed_value < 16; ++seed_value) {
        Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
        rng->set_seed(seed_value);
        Ref<CombatMapData> map_data = loader->build_for_encounter(_encounter(), WorldTileTypes::TravelMode::FOOT, rng);
        Vector2i spawn = CombatMapLoader::BRIDGE_PLAYER_SPAWN;
        assert_eq(
            map_data->tiles[spawn.y][spawn.x], WorldTileTypes::Id::TERRAIN_GRASSLAND,
            "Wurf %d: der Brueckenspawn (1,5) muss Grasland sein"_s % seed_value);
    }
}

static const ClassBinder<TestCombatBridgeTemplateEdges> binder_TestCombatBridgeTemplateEdges(
    "TestCombatBridgeTemplateEdges", "res://tests/test_combat_bridge_template_edges.gd", [](ClassInfo& c) {
        c.test("test_deck_cells_remain_bridge_tile", &TestCombatBridgeTemplateEdges::test_deck_cells_remain_bridge_tile);
        c.test("test_water_strip_cells_remain_shoal_tile", &TestCombatBridgeTemplateEdges::test_water_strip_cells_remain_shoal_tile);
        c.test(
            "test_corner_cells_use_default_fill_value_set", &TestCombatBridgeTemplateEdges::test_corner_cells_use_default_fill_value_set);
        c.test(
            "test_default_fill_obstacle_counts_never_exceed_source_maximum",
            &TestCombatBridgeTemplateEdges::test_default_fill_obstacle_counts_never_exceed_source_maximum);
        c.test(
            "test_player_spawn_cell_uses_default_fill_value_set",
            &TestCombatBridgeTemplateEdges::test_player_spawn_cell_uses_default_fill_value_set);
        c.test("test_bridge_player_cell_is_always_grassland", &TestCombatBridgeTemplateEdges::test_bridge_player_cell_is_always_grassland);
    });

}  // namespace ddd
