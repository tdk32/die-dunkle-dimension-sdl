// Uebersetzt aus tests/test_combat_line_of_sight.gd
#include "tests/suite.h"

#include "game/combat/combat_actor_state.h"
#include "game/combat/combat_line_of_sight_service.h"
#include "game/combat/combat_map_data.h"
#include "game/combat/combat_map_loader.h"
#include "game/combat/combat_state.h"
#include "game/combat/line_of_sight_result.h"
#include "game/map/world_tile_types.h"
#include "game/world/world_encounter_data.h"

namespace ddd {

// Prueft CombatLineOfSightService (Aufgabenstufe 2, siehe
// docs/combat_ranged_analysis.md Abschnitt 5). Reine Regel-Nachschlagelogik,
// unabhaengig von der konkreten Bruecken-/Wasser-Kartengeometrie -- verwendet
// ein manuell gebautes 11x11-Testfeld (analog zu tests/test_combat_escape.gd).
class TestCombatLineOfSight : public McpTestSuite {
    DDD_CLASS(TestCombatLineOfSight, McpTestSuite)
public:
    // Vollstaendig begehbares 11x11-Feld OHNE Geschossblockade (Tile-Wert 3,
    // "generic_fallback_base"). Bewusst NICHT Tile 5 wie in
    // tests/test_combat_escape.gd: Tile 5 ist zwar begehbar, stoppt im Original
    // aber jede Spieler-Geschossbahn (DDD-Quellcode.bas Z. 117, siehe
    // docs/combat_message_flow_analysis.md Abschnitt 11) und taugt deshalb nicht
    // als "freies Feld" fuer Sichtlinientests.
    static constexpr Int OPEN_TILE_ID = 3;
    // Echtes Original-Hindernis der Spielerbahn (Z. 117: 5/24/25/>69).
    static constexpr Int BLOCKING_TILE_ID = 24;

    String suite_name() override;
    Ref<RandomNumberGenerator> _rng(Int seed_value);
    Ref<WorldEncounterData> _bridge_encounter(Int enemy_count = 1);
    Ref<CombatMapData> _open_map();
    Ref<CombatState> _combat(Int enemy_count = 1);
    void test_clear_line_finds_enemy_in_direction();
    void test_adjacent_enemy_is_found_at_minimum_range();
    void test_line_reaching_map_edge_without_enemy_is_out_of_range();
    void test_projectile_blocking_tile_blocks_the_line();
    void test_water_does_not_block_the_line();
    void test_forest_tile_blocks_only_the_player_line();
    void test_the_ship_superstructure_blocks_both_lines();
    void test_nearer_enemy_blocks_shot_at_farther_enemy();
    void test_pierces_terrain_flag_ignores_terrain_blockage();
    void test_pierces_terrain_flag_still_stops_at_living_enemy();
    void test_all_four_cardinal_directions_are_supported();
    void test_missing_map_reports_error_without_crash();
};

String TestCombatLineOfSight::suite_name() {
    return "combat_line_of_sight"_s;
}

Ref<RandomNumberGenerator> TestCombatLineOfSight::_rng(Int seed_value) {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(seed_value);
    return rng;
}

Ref<WorldEncounterData> TestCombatLineOfSight::_bridge_encounter(Int enemy_count) {
    Ref<WorldEncounterData> encounter = make<WorldEncounterData>("los_test"_s);
    encounter->enemy_name = "Brueckentrolle"_s;
    encounter->enemy_count = enemy_count;
    encounter->terrain_id = WorldTileTypes::Id::TERRAIN_BRIDGE;
    encounter->world_position = Vector2i(70, 70);
    encounter->player_level = 1;
    encounter->travel_mode = WorldTileTypes::TravelMode::FOOT;
    return encounter;
}

Ref<CombatMapData> TestCombatLineOfSight::_open_map() {
    Ref<CombatMapData> map_data = make<CombatMapData>();
    TypedArray<PackedInt32Array> tiles;
    for (Int _y = 0, y_end = map_data->height; _y < y_end; ++_y) {
        PackedInt32Array row;
        for (Int _x = 0, x_end = map_data->width; _x < x_end; ++_x) {
            row.append(OPEN_TILE_ID);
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

Ref<CombatState> TestCombatLineOfSight::_combat(Int enemy_count) {
    Ref<CombatState> combat = make<CombatState>();
    [&] {
        const Ref<WorldEncounterData> part1 = _bridge_encounter(enemy_count);
        const Ref<RandomNumberGenerator> part2 = _rng(1);
        return combat->initialize_from_encounter(part1, part2);
    }();
    assert_true(combat->is_ready(), "Kampf muss erfolgreich initialisiert sein"_s);
    combat->map_data = _open_map();
    combat->player_actor->position = Vector2i(5, 5);
    for (Int i = 0, i_end = combat->enemy_actors.size(); i < i_end; ++i) {
        combat->enemy_actors[i]->position = Vector2i(-1, -1);
    }
    return combat;
}

void TestCombatLineOfSight::test_clear_line_finds_enemy_in_direction() {
    Ref<CombatState> combat = _combat(1);
    combat->enemy_actors[0]->position = Vector2i(8, 5);
    Ref<LineOfSightResult> result = CombatLineOfSightService::check(combat, combat->player_actor, Vector2i::RIGHT);
    assert_true(result->clear);
    assert_eq(result->target_position, Vector2i(8, 5));
    assert_eq(result->blocking_actor_id, combat->enemy_actors[0]->actor_instance_id);
    assert_eq(result->distance, 3);
    assert_eq(result->checked_cells.size(), 3);
    assert_true(result->in_range);
}

void TestCombatLineOfSight::test_adjacent_enemy_is_found_at_minimum_range() {
    Ref<CombatState> combat = _combat(1);
    combat->enemy_actors[0]->position = Vector2i(6, 5);
    Ref<LineOfSightResult> result = CombatLineOfSightService::check(combat, combat->player_actor, Vector2i::RIGHT);
    assert_true(result->clear);
    assert_eq(result->distance, 1);
}

void TestCombatLineOfSight::test_line_reaching_map_edge_without_enemy_is_out_of_range() {
    Ref<CombatState> combat = _combat(1);
    // Gegner ausserhalb der Schusslinie platziert (siehe _combat()).
    Ref<LineOfSightResult> result = CombatLineOfSightService::check(combat, combat->player_actor, Vector2i::RIGHT);
    assert_false(result->clear);
    assert_false(result->in_range);
    assert_eq(result->distance, 6, "Spieler bei X=5, gueltige Zellen bis X=10 (6 Schritte), Schritt 6 verlaesst das Feld bei X=11"_s);
}

// Original-Hindernis (Z. 117) stoppt die Bahn.
void TestCombatLineOfSight::test_projectile_blocking_tile_blocks_the_line() {
    Ref<CombatState> combat = _combat(1);
    combat->map_data->tiles[5].set(7, BLOCKING_TILE_ID);
    combat->enemy_actors[0]->position = Vector2i(9, 5);
    Ref<LineOfSightResult> result = CombatLineOfSightService::check(combat, combat->player_actor, Vector2i::RIGHT);
    assert_false(result->clear);
    assert_eq(result->blocking_position, Vector2i(7, 5));
    assert_eq(result->blocking_tile_id, BLOCKING_TILE_ID);
}

// Gegenprobe zur frueheren, zu strengen Naeherung "nicht begehbar blockiert":
// Wasser steht in KEINER der beiden Original-Hindernislisten (Z. 117/181),
// Geschosse fliegen darueber hinweg.
void TestCombatLineOfSight::test_water_does_not_block_the_line() {
    Ref<CombatState> combat = _combat(1);
    combat->map_data->tiles[5].set(7, WorldTileTypes::Id::TERRAIN_WATER_DEEP);
    combat->enemy_actors[0]->position = Vector2i(9, 5);
    Ref<LineOfSightResult> result = CombatLineOfSightService::check(combat, combat->player_actor, Vector2i::RIGHT);
    assert_true(result->clear, "Wasser blockiert im Original keine Geschossbahn"_s);
    assert_eq(result->target_position, Vector2i(9, 5));
}

// Tile 5 (Wald) ist der einzige Wert, der die Spieler-, aber nicht die
// Gegnerbahn stoppt (Z. 117 vs. Z. 181).
//
// KORREKTUR 2026-08-14: hier stand "Tile 5 (Buschland)", und der Test hiess
// test_bush_tile_blocks_only_the_player_line. Kachel 5 ist **Wald**,
// Kachel 4 ist Buschland (belegt 2026-08-14, siehe world_tile_types.gd
// Klassendoku und docs/world_tile_catalog.md Abschnitt 2.1). Geprueft wurde
// immer schon die richtige Kachel-ID -- nur Name und Kommentar trugen das
// alte Etikett weiter.
void TestCombatLineOfSight::test_forest_tile_blocks_only_the_player_line() {
    Ref<CombatState> combat = _combat(1);
    combat->map_data->tiles[5].set(7, 5);
    combat->enemy_actors[0]->position = Vector2i(9, 5);
    Ref<LineOfSightResult> player_line = CombatLineOfSightService::check(combat, combat->player_actor, Vector2i::RIGHT);
    assert_false(player_line->clear, "Tile 5 stoppt die Spielerbahn"_s);
    assert_eq(player_line->blocking_position, Vector2i(7, 5));
    Ref<LineOfSightResult> enemy_line = CombatLineOfSightService::check_enemy_projectile(combat, combat->enemy_actors[0]);
    assert_true(enemy_line->clear, "Tile 5 stoppt die Gegnerbahn NICHT"_s);
    assert_eq(enemy_line->target_position, combat->player_actor->position);
}

// Abweichung Nr. 484: die Schiffsaufbauten (Kachel 85) liegen ueber 69 und
// stoppen beide Bahnen (Z. 117 `HQ>69`, Z. 181 `HQ<70`).
void TestCombatLineOfSight::test_the_ship_superstructure_blocks_both_lines() {
    Ref<CombatState> combat = _combat(1);
    combat->map_data->tiles[5].set(7, CombatMapLoader::SHIP_TILE_SUPERSTRUCTURE);
    combat->enemy_actors[0]->position = Vector2i(9, 5);
    Ref<LineOfSightResult> player_line = CombatLineOfSightService::check(combat, combat->player_actor, Vector2i::RIGHT);
    assert_false(player_line->clear, "Aufbauten stoppen die Spielerbahn"_s);
    assert_eq(player_line->blocking_position, Vector2i(7, 5));
    Ref<LineOfSightResult> enemy_line = CombatLineOfSightService::check_enemy_projectile(combat, combat->enemy_actors[0]);
    assert_false(enemy_line->clear, "Aufbauten stoppen auch die Gegnerbahn"_s);
}

void TestCombatLineOfSight::test_nearer_enemy_blocks_shot_at_farther_enemy() {
    Ref<CombatState> combat = _combat(2);
    combat->enemy_actors[0]->position = Vector2i(7, 5);
    combat->enemy_actors[1]->position = Vector2i(9, 5);
    Ref<LineOfSightResult> result = CombatLineOfSightService::check(combat, combat->player_actor, Vector2i::RIGHT);
    assert_true(result->clear);
    assert_eq(result->target_position, Vector2i(7, 5), "der naehere Gegner wird getroffen, kein Durchschuss"_s);
    assert_eq(result->blocking_actor_id, combat->enemy_actors[0]->actor_instance_id);
}

// Analyse Abschnitt 5, ELBENBOGEN-Sonderregel: durchdringt Gelaende-
// Hindernisse, aber nicht einen lebenden Gegner in der Bahn.
void TestCombatLineOfSight::test_pierces_terrain_flag_ignores_terrain_blockage() {
    Ref<CombatState> combat = _combat(1);
    combat->map_data->tiles[5].set(7, BLOCKING_TILE_ID);
    combat->enemy_actors[0]->position = Vector2i(9, 5);
    Ref<LineOfSightResult> result = CombatLineOfSightService::check(combat, combat->player_actor, Vector2i::RIGHT, true);
    assert_true(result->clear, "ELBENBOGEN durchdringt Terrainhindernisse"_s);
    assert_eq(result->target_position, Vector2i(9, 5));
}

void TestCombatLineOfSight::test_pierces_terrain_flag_still_stops_at_living_enemy() {
    Ref<CombatState> combat = _combat(2);
    combat->map_data->tiles[5].set(7, BLOCKING_TILE_ID);
    combat->enemy_actors[0]->position = Vector2i(6, 5);
    combat->enemy_actors[1]->position = Vector2i(9, 5);
    Ref<LineOfSightResult> result = CombatLineOfSightService::check(combat, combat->player_actor, Vector2i::RIGHT, true);
    assert_true(result->clear);
    assert_eq(result->target_position, Vector2i(6, 5), "ein lebender Gegner blockiert auch mit pierces_terrain"_s);
}

void TestCombatLineOfSight::test_all_four_cardinal_directions_are_supported() {
    Ref<CombatState> combat = _combat(1);
    for (Vector2i direction : array_of<Vector2i>({Vector2i::UP, Vector2i::DOWN, Vector2i::LEFT, Vector2i::RIGHT})) {
        combat->enemy_actors[0]->position = combat->player_actor->position + direction * 2;
        Ref<LineOfSightResult> result = CombatLineOfSightService::check(combat, combat->player_actor, direction);
        assert_true(result->clear, "Richtung %s muss ein Ziel finden"_s % direction);
    }
}

void TestCombatLineOfSight::test_missing_map_reports_error_without_crash() {
    Ref<CombatState> combat = make<CombatState>();
    Ref<CombatActorState> actor = make<CombatActorState>();
    actor->position = Vector2i(5, 5);
    Ref<LineOfSightResult> result = CombatLineOfSightService::check(combat, actor, Vector2i::RIGHT);
    assert_false(result->clear);
    assert_false(result->errors.is_empty());
}

static const ClassBinder<TestCombatLineOfSight> binder_TestCombatLineOfSight(
    "TestCombatLineOfSight", "res://tests/test_combat_line_of_sight.gd", [](ClassInfo& c) {
        c.test("test_clear_line_finds_enemy_in_direction", &TestCombatLineOfSight::test_clear_line_finds_enemy_in_direction);
        c.test("test_adjacent_enemy_is_found_at_minimum_range", &TestCombatLineOfSight::test_adjacent_enemy_is_found_at_minimum_range);
        c.test(
            "test_line_reaching_map_edge_without_enemy_is_out_of_range",
            &TestCombatLineOfSight::test_line_reaching_map_edge_without_enemy_is_out_of_range);
        c.test("test_projectile_blocking_tile_blocks_the_line", &TestCombatLineOfSight::test_projectile_blocking_tile_blocks_the_line);
        c.test("test_water_does_not_block_the_line", &TestCombatLineOfSight::test_water_does_not_block_the_line);
        c.test("test_forest_tile_blocks_only_the_player_line", &TestCombatLineOfSight::test_forest_tile_blocks_only_the_player_line);
        c.test("test_the_ship_superstructure_blocks_both_lines", &TestCombatLineOfSight::test_the_ship_superstructure_blocks_both_lines);
        c.test("test_nearer_enemy_blocks_shot_at_farther_enemy", &TestCombatLineOfSight::test_nearer_enemy_blocks_shot_at_farther_enemy);
        c.test(
            "test_pierces_terrain_flag_ignores_terrain_blockage",
            &TestCombatLineOfSight::test_pierces_terrain_flag_ignores_terrain_blockage);
        c.test(
            "test_pierces_terrain_flag_still_stops_at_living_enemy",
            &TestCombatLineOfSight::test_pierces_terrain_flag_still_stops_at_living_enemy);
        c.test("test_all_four_cardinal_directions_are_supported", &TestCombatLineOfSight::test_all_four_cardinal_directions_are_supported);
        c.test("test_missing_map_reports_error_without_crash", &TestCombatLineOfSight::test_missing_map_reports_error_without_crash);
    });

}  // namespace ddd
