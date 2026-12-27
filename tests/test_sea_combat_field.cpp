// Uebersetzt aus tests/test_sea_combat_field.gd
#include "tests/suite.h"

#include "game/combat/combat_map_data.h"
#include "game/combat/combat_map_loader.h"
#include "game/combat/combat_tileset_builder.h"
#include "game/map/world_tile_types.h"
#include "game/world/world_encounter_data.h"

namespace ddd {

// Seekampf-Feldaufbau (DDD-Quellcode.bas Z. 494-526, Herleitung in
// docs/ship_system_analysis.md Abschnitt 5).
//
// Drei Varianten, unterschieden am Gegnerindex `K`:
//   K >= 10        Landgegner, Kampf an der Kueste (Z. 495)
//   K < 10, K != 2 Seegegner auf offener See (Z. 497)
//   K = 2          Piratenschiff, zwei Schiffe im Feld (Z. 498)
class TestSeaCombatField : public McpTestSuite {
    DDD_CLASS(TestSeaCombatField, McpTestSuite)
public:
    static constexpr Int DECK = WorldTileTypes::Id::TERRAIN_BRIDGE;
    static constexpr Int SUPERSTRUCTURE = 85;

    String suite_name() override;
    Ref<RandomNumberGenerator> _rng(Int seed_value = 1);
    Ref<WorldEncounterData> _encounter(Int enemy_index);
    Ref<CombatMapData> _build(Int enemy_index, Int travel_mode = WorldTileTypes::TravelMode::SHIP);
    void test_sea_template_only_applies_while_aboard_a_ship();
    void test_enemy_index_selects_the_variant();
    void test_ship_hull_middle_row_is_wider_and_has_two_superstructures();
    void test_player_spawns_on_the_ship();
    void test_open_sea_is_all_water_except_the_ship();
    void test_open_sea_enemies_come_from_above_or_below();
    void test_pirate_variant_draws_two_ships();
    void test_pirates_stand_only_on_the_enemy_ships_deck();
    void test_coast_variant_keeps_land_on_top_and_water_below();
    void test_coast_ship_lies_low_and_has_the_extra_deck_cells();
    void test_coast_enemies_stand_in_the_upper_rows();
    void test_superstructure_tile_exists_in_the_combat_atlas();
};

String TestSeaCombatField::suite_name() {
    return "sea_combat_field"_s;
}

Ref<RandomNumberGenerator> TestSeaCombatField::_rng(Int seed_value) {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(seed_value);
    return rng;
}

Ref<WorldEncounterData> TestSeaCombatField::_encounter(Int enemy_index) {
    Ref<WorldEncounterData> encounter = make<WorldEncounterData>("sea_test"_s);
    encounter->world_monster_index = enemy_index;
    encounter->enemy_original_id = enemy_index;
    encounter->enemy_name = "TESTGEGNER"_s;
    encounter->enemy_count = 1;
    encounter->terrain_id = WorldTileTypes::Id::TERRAIN_WATER_SHALLOW;
    encounter->world_position = Vector2i(47, 32);
    encounter->player_level = 5;
    return encounter;
}

Ref<CombatMapData> TestSeaCombatField::_build(Int enemy_index, Int travel_mode) {
    Ref<CombatMapLoader> loader = make<CombatMapLoader>();
    Ref<CombatMapData> map_data = [&] {
        const Ref<WorldEncounterData> part1 = _encounter(enemy_index);
        const Int part2 = travel_mode;
        const Ref<RandomNumberGenerator> part3 = _rng();
        return loader->build_for_encounter(part1, part2, part3);
    }();
    assert_true(map_data != nullptr, loader->last_error);
    return map_data;
}

// Z. 65 `IFPEEK(49157)=4GOTO494`: der Seekampf haengt am Transportmittel,
// nicht am Terrain -- zu Fuss ergibt derselbe Gegner ein normales Feld.
void TestSeaCombatField::test_sea_template_only_applies_while_aboard_a_ship() {
    assert_eq(_build(3)->map_variant_id, "sea_open"_s);
    assert_true(_build(3, WorldTileTypes::TravelMode::FOOT)->map_variant_id != "sea_open"_s);
}

// Z. 494 `IFK<10GOTO496`: der Gegnerindex waehlt die Variante.
void TestSeaCombatField::test_enemy_index_selects_the_variant() {
    assert_eq(_build(22)->map_variant_id, "sea_coast"_s, "Landgegner (K>=10) kaempfen an der Kueste"_s);
    assert_eq(_build(2)->map_variant_id, "sea_pirate"_s, "K=2 ist das Piratenschiff"_s);
    assert_eq(_build(3)->map_variant_id, "sea_open"_s, "Seegegner K<10 auf offener See"_s);
}

// Z. 499: Rumpf aus Deckkacheln, die MITTLERE Zeile eine Spalte breiter
// (`2+(I=1)` ist in C64-BASIC `2+(-1)=1`), Aufbauten auf Spalte 4 und 8.
void TestSeaCombatField::test_ship_hull_middle_row_is_wider_and_has_two_superstructures() {
    Ref<CombatMapData> map_data = _build(3);
    Int row = 5;
    assert_eq(map_data->tiles[row][1], DECK, "Die mittlere Rumpfzeile beginnt bei Spalte 1"_s);
    assert_eq(map_data->tiles[row - 1][1], WorldTileTypes::Id::TERRAIN_WATER_SHALLOW);
    assert_eq(map_data->tiles[row + 1][1], WorldTileTypes::Id::TERRAIN_WATER_SHALLOW);
    for (Int x = 2; x < 10; ++x) {
        assert_eq(map_data->tiles[row - 1][x], DECK, "Obere Rumpfzeile Spalte %d"_s % x);
        assert_eq(map_data->tiles[row + 1][x], DECK, "Untere Rumpfzeile Spalte %d"_s % x);
    }
    assert_eq(map_data->tiles[row][4], SUPERSTRUCTURE);
    assert_eq(map_data->tiles[row][8], SUPERSTRUCTURE);
}

// Z. 494/497: der Spieler steht mittig auf seinem Schiff.
void TestSeaCombatField::test_player_spawns_on_the_ship() {
    Ref<CombatMapData> map_data = _build(3);
    assert_eq(map_data->player_spawn_candidates, array_of<Vector2i>({Vector2i(6, 5)}));
    assert_eq(map_data->tiles[5][6], DECK, "Der Spielerplatz ist eine Deckzelle"_s);
}

// Z. 496-497: auf offener See ist das ganze Feld Wasser -- ausser dem Schiff.
void TestSeaCombatField::test_open_sea_is_all_water_except_the_ship() {
    Ref<CombatMapData> map_data = _build(3);
    Int water_count = 0;
    for (Int y = 0; y < CombatMapData::HEIGHT; ++y) {
        for (Int x = 0; x < CombatMapData::WIDTH; ++x) {
            if (map_data->tiles[y][x] == WorldTileTypes::Id::TERRAIN_WATER_SHALLOW) {
                water_count += 1;
            }
        }
    }
    // 121 Zellen minus Rumpf (8+9+8) minus die beiden Aufbauten.
    assert_eq(water_count, 121 - 25);
}

// Z. 520-523 `IFRND(TI)<.5THENY(I)=10-Y(I)`: die Gegner koennen von oben
// ODER unten kommen, aber nur auf Wasser.
void TestSeaCombatField::test_open_sea_enemies_come_from_above_or_below() {
    Ref<CombatMapData> map_data = _build(3);
    Dictionary rows;
    for (Vector2i cell : map_data->enemy_spawn_candidates) {
        rows.set(cell.y, true);
        assert_true(
            map_data->tiles[cell.y][cell.x] <= WorldTileTypes::Id::TERRAIN_WATER_SHOAL,
            "Seegegner stehen nur auf Wasser, nicht auf %s"_s % cell);
    }
    assert_true(rows.has(0) && rows.has(10), "Beide Zonen muessen vorkommen"_s);
    assert_false(rows.has(5), "Die Schiffszeile ist keine Gegnerzone"_s);
}

// Z. 498: zwei Schiffe -- das obere traegt die Piraten, das untere den
// Spieler (Z. 69 nimmt das zuletzt gesetzte Y).
void TestSeaCombatField::test_pirate_variant_draws_two_ships() {
    Ref<CombatMapData> map_data = _build(2);
    assert_eq(map_data->tiles[3][6], DECK, "Oberes Schiff (Piraten)"_s);
    assert_eq(map_data->tiles[7][6], DECK, "Unteres Schiff (Spieler)"_s);
    assert_eq(map_data->player_spawn_candidates, array_of<Vector2i>({Vector2i(6, 7)}));
}

// Z. 524-526 `IFPEEK(Z)<>11GOTO525`: Piraten stehen ausschliesslich auf
// Deckzellen des oberen Schiffs.
void TestSeaCombatField::test_pirates_stand_only_on_the_enemy_ships_deck() {
    Ref<CombatMapData> map_data = _build(2);
    assert_false(map_data->enemy_spawn_candidates.is_empty());
    for (Vector2i cell : map_data->enemy_spawn_candidates) {
        assert_true(cell.y == 2 || cell.y == 3, "Zeile %d liegt nicht auf dem oberen Schiff"_s % cell.y);
        assert_eq(map_data->tiles[cell.y][cell.x], DECK);
        assert_true(cell.x >= 2 && cell.x <= 9);
    }
}

// Z. 495: unten Wasser, oben Land -- der Kuestenkampf behaelt die
// Landgrundflaeche der Zeilen 0-3 aus Z. 58-63.
void TestSeaCombatField::test_coast_variant_keeps_land_on_top_and_water_below() {
    Ref<CombatMapData> map_data = _build(22);
    for (Int x = 0; x < CombatMapData::WIDTH; ++x) {
        assert_true(map_data->tiles[0][x] != WorldTileTypes::Id::TERRAIN_WATER_SHALLOW, "Zeile 0 muss Land bleiben (Spalte %d)"_s % x);
    }
    Int water_in_bottom_row = 0;
    for (Int x = 0; x < CombatMapData::WIDTH; ++x) {
        if (map_data->tiles[10][x] == WorldTileTypes::Id::TERRAIN_WATER_SHALLOW) {
            water_in_bottom_row += 1;
        }
    }
    assert_true(water_in_bottom_row >= 8, "Die unterste Zeile ist Wasser"_s);
}

// Z. 495 `Y=8:GOSUB499` plus der Zusatz am Ende von Z. 499 (`IFY>5`).
void TestSeaCombatField::test_coast_ship_lies_low_and_has_the_extra_deck_cells() {
    Ref<CombatMapData> map_data = _build(22);
    assert_eq(map_data->player_spawn_candidates, array_of<Vector2i>({Vector2i(6, 8)}));
    assert_eq(map_data->tiles[8][4], SUPERSTRUCTURE);
    assert_eq(map_data->tiles[8][8], SUPERSTRUCTURE);
    for (Int y : array_of<Int>({6, 5})) {
        assert_eq(map_data->tiles[y][4], DECK, "Zusatzdeck in Zeile %d"_s % y);
        assert_eq(map_data->tiles[y][7], DECK, "Zusatzdeck in Zeile %d"_s % y);
    }
}

// Z. 515 mit L=5: die Landgegner der Kuestenvariante stehen oben.
void TestSeaCombatField::test_coast_enemies_stand_in_the_upper_rows() {
    Ref<CombatMapData> map_data = _build(22);
    assert_false(map_data->enemy_spawn_candidates.is_empty());
    for (Vector2i cell : map_data->enemy_spawn_candidates) {
        assert_true(cell.y <= 2, "Kuestengegner stehen in den Zeilen 0-2, nicht in %d"_s % cell.y);
    }
}

// Die Schiffsaufbauten brauchen eine echte Kachel im Kampfatlas -- ohne
// sie bliebe die Zelle beim Zeichnen leer (siehe
// CombatTilesetBuilder.get_atlas_x_for_original_tile_id()).
void TestSeaCombatField::test_superstructure_tile_exists_in_the_combat_atlas() {
    assert_true(CombatTilesetBuilder::get_atlas_x_for_original_tile_id(SUPERSTRUCTURE) >= 0);
}

static const ClassBinder<TestSeaCombatField> binder_TestSeaCombatField(
    "TestSeaCombatField", "res://tests/test_sea_combat_field.gd", [](ClassInfo& c) {
        c.test(
            "test_sea_template_only_applies_while_aboard_a_ship", &TestSeaCombatField::test_sea_template_only_applies_while_aboard_a_ship);
        c.test("test_enemy_index_selects_the_variant", &TestSeaCombatField::test_enemy_index_selects_the_variant);
        c.test(
            "test_ship_hull_middle_row_is_wider_and_has_two_superstructures",
            &TestSeaCombatField::test_ship_hull_middle_row_is_wider_and_has_two_superstructures);
        c.test("test_player_spawns_on_the_ship", &TestSeaCombatField::test_player_spawns_on_the_ship);
        c.test("test_open_sea_is_all_water_except_the_ship", &TestSeaCombatField::test_open_sea_is_all_water_except_the_ship);
        c.test("test_open_sea_enemies_come_from_above_or_below", &TestSeaCombatField::test_open_sea_enemies_come_from_above_or_below);
        c.test("test_pirate_variant_draws_two_ships", &TestSeaCombatField::test_pirate_variant_draws_two_ships);
        c.test("test_pirates_stand_only_on_the_enemy_ships_deck", &TestSeaCombatField::test_pirates_stand_only_on_the_enemy_ships_deck);
        c.test(
            "test_coast_variant_keeps_land_on_top_and_water_below",
            &TestSeaCombatField::test_coast_variant_keeps_land_on_top_and_water_below);
        c.test(
            "test_coast_ship_lies_low_and_has_the_extra_deck_cells",
            &TestSeaCombatField::test_coast_ship_lies_low_and_has_the_extra_deck_cells);
        c.test("test_coast_enemies_stand_in_the_upper_rows", &TestSeaCombatField::test_coast_enemies_stand_in_the_upper_rows);
        c.test(
            "test_superstructure_tile_exists_in_the_combat_atlas",
            &TestSeaCombatField::test_superstructure_tile_exists_in_the_combat_atlas);
    });

}  // namespace ddd
