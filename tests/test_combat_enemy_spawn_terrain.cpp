// Uebersetzt aus tests/test_combat_enemy_spawn_terrain.gd
#include "tests/suite.h"

#include "game/combat/combat_actor_state.h"
#include "game/combat/combat_enemy_stats.h"
#include "game/combat/combat_map_data.h"
#include "game/combat/combat_state.h"
#include "game/map/world_tile_types.h"
#include "game/world/world_encounter_data.h"
#include "game/world/world_enemy_data.h"

namespace ddd {

// Aufstellung der Gegner nach Bewegungsart (`twna` Z. 484-489, 515-523 und
// 605, Abweichung Nr. 405). Nutzerfund 2026-12-25: auf einer Bruecke stand
// ein Wassermann auf dem Land.
class TestCombatEnemySpawnTerrain : public McpTestSuite {
    DDD_CLASS(TestCombatEnemySpawnTerrain, McpTestSuite)
public:
    static constexpr Int SEAHORSE = 0;
    static constexpr Int MERMAN = 1;
    static constexpr Int PIRATE_SHIP = 2;
    static constexpr Int DEMON = 6;
    static constexpr Int TROLL = 22;
    static const TypedArray<Int>& LEADERS();
    static const TypedArray<Int>& TERRAINS();
    static constexpr Int ROUNDS = 12;
    static constexpr Int HIGH_LEVEL = 21;

    String suite_name() override;
    Ref<CombatState> _start(Int leader, Int terrain, Int travel_mode, Int count, Ref<RandomNumberGenerator> rng);
    bool _fits(Ref<CombatActorState> actor, Ref<CombatState> combat);
    void _check_everywhere(Int travel_mode);
    void test_every_group_member_stands_on_its_own_terrain();
    void test_the_same_holds_on_the_ship();
    void test_a_water_creature_attacks_the_bridge_from_the_water();
    void test_trolls_still_wait_on_the_far_bank();
    void test_a_pirate_ship_leaves_the_bridge_template();
    void test_water_creatures_start_in_the_top_rows_ashore();
};

const TypedArray<Int>& TestCombatEnemySpawnTerrain::LEADERS() {
    static const TypedArray<Int> value = array_of<Int>({SEAHORSE, MERMAN, 3, 4, 5, DEMON, 9, 13, 19, TROLL, 28, 37});
    return value;
}

const TypedArray<Int>& TestCombatEnemySpawnTerrain::TERRAINS() {
    static const TypedArray<Int> value = array_of<Int>(
        {WorldTileTypes::Id::TERRAIN_GRASSLAND, WorldTileTypes::Id::TERRAIN_BUSHLAND, WorldTileTypes::Id::TERRAIN_FOREST,
         WorldTileTypes::Id::TERRAIN_SWAMP, WorldTileTypes::Id::TERRAIN_DESERT, WorldTileTypes::Id::TERRAIN_HILLS,
         WorldTileTypes::Id::TERRAIN_BRIDGE});
    return value;
}

String TestCombatEnemySpawnTerrain::suite_name() {
    return "combat_enemy_spawn_terrain"_s;
}

Ref<CombatState> TestCombatEnemySpawnTerrain::_start(Int leader, Int terrain, Int travel_mode, Int count, Ref<RandomNumberGenerator> rng) {
    Ref<WorldEncounterData> encounter = make<WorldEncounterData>("spawn_%d_%d"_s % array({leader, terrain}));
    encounter->world_monster_index = leader;
    encounter->enemy_original_id = leader;
    encounter->enemy_name = to_string(CombatEnemyStats::get_stats_by_index(leader).get("name"_s, ""_s));
    encounter->enemy_count = count;
    encounter->terrain_id = terrain;
    encounter->player_level = HIGH_LEVEL;
    encounter->travel_mode = travel_mode;
    Ref<CombatState> combat = make<CombatState>();
    combat->initialize_from_encounter(encounter, rng);
    return combat;
}

// Wasser 0-2, Land 3-11, und niemand steht ueber 11 (Baum, Dekor).
bool TestCombatEnemySpawnTerrain::_fits(Ref<CombatActorState> actor, Ref<CombatState> combat) {
    Int tile = combat->map_data->get_tile(actor->position);
    switch (actor->movement_type) {
        case WorldEnemyData::MovementType::SWIM: {
            return tile >= 0 && tile <= 2;
        }
        case WorldEnemyData::MovementType::FLY: {
            return tile >= 0 && tile <= 11;
        }
        default: {
            return tile >= 3 && tile <= 11;
        }
    }
}

void TestCombatEnemySpawnTerrain::_check_everywhere(Int travel_mode) {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(405);
    for (Int leader : LEADERS()) {
        for (Int terrain : TERRAINS()) {
            for (Int _round = 0; _round < ROUNDS; ++_round) {
                Ref<CombatState> combat = _start(leader, terrain, travel_mode, 8, rng);
                assert_false(combat->enemy_actors.is_empty(), "Leittyp %d ohne Gegner"_s % leader);
                for (Ref<CombatActorState> actor : combat->enemy_actors) {
                    [&] {
                        const bool part1 = _fits(actor, combat);
                        const String part2 =
                            "Leittyp %d, Gelaende %d: Gegner %d steht auf Kachel %d"_s
                            % array({leader, terrain, actor->original_enemy_id, combat->map_data->get_tile(actor->position)});
                        return assert_true(part1, part2);
                    }();
                }
            }
        }
    }
}

void TestCombatEnemySpawnTerrain::test_every_group_member_stands_on_its_own_terrain() {
    _check_everywhere(WorldTileTypes::TravelMode::FOOT);
}

void TestCombatEnemySpawnTerrain::test_the_same_holds_on_the_ship() {
    _check_everywhere(WorldTileTypes::TravelMode::SHIP);
}

// Z. 484 mit Z. 520-523.
void TestCombatEnemySpawnTerrain::test_a_water_creature_attacks_the_bridge_from_the_water() {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(7);
    Dictionary rows;
    for (Int _round = 0; _round < 40; ++_round) {
        Ref<CombatState> combat = _start(MERMAN, WorldTileTypes::Id::TERRAIN_BRIDGE, WorldTileTypes::TravelMode::FOOT, 4, rng);
        assert_eq(combat->map_data->map_variant_id, "bridge"_s);
        assert_eq(combat->player_actor->position, Vector2i(5, 5));
        assert_eq(combat->enemy_actors.size(), 4);
        for (Ref<CombatActorState> actor : combat->enemy_actors) {
            assert_true(combat->map_data->get_tile(actor->position) <= 2);
            rows.set(actor->position.y, true);
        }
    }
    assert_eq(rows.size(), 6, "Gegner kommen von oben und von unten"_s);
}

// Z. 486: Landgegner bleiben am rechten Ufer, der Spieler links (Z. 605).
void TestCombatEnemySpawnTerrain::test_trolls_still_wait_on_the_far_bank() {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(8);
    for (Int _round = 0; _round < 20; ++_round) {
        Ref<CombatState> combat = _start(TROLL, WorldTileTypes::Id::TERRAIN_BRIDGE, WorldTileTypes::TravelMode::FOOT, 4, rng);
        assert_eq(combat->player_actor->position, Vector2i(1, 5));
        for (Ref<CombatActorState> actor : combat->enemy_actors) {
            assert_eq(actor->original_enemy_id, TROLL);
            assert_true(actor->position.x >= 8);
        }
    }
}

// Z. 605 `IFK=2THENL=3:GOTO63`.
void TestCombatEnemySpawnTerrain::test_a_pirate_ship_leaves_the_bridge_template() {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(9);
    Ref<CombatState> combat = _start(PIRATE_SHIP, WorldTileTypes::Id::TERRAIN_BRIDGE, WorldTileTypes::TravelMode::FOOT, 3, rng);
    assert_eq(combat->map_data->map_variant_id, "water_pirate"_s);
    assert_eq(combat->player_actor->position, Vector2i(5, 9));
    for (Ref<CombatActorState> actor : combat->enemy_actors) {
        assert_eq(combat->map_data->get_tile(actor->position), WorldTileTypes::Id::TERRAIN_BRIDGE);
    }
}

// Z. 516: am Ufer stehen Wasserwesen in den obersten drei Zeilen.
void TestCombatEnemySpawnTerrain::test_water_creatures_start_in_the_top_rows_ashore() {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(10);
    for (Int _round = 0; _round < 20; ++_round) {
        Ref<CombatState> combat = _start(MERMAN, WorldTileTypes::Id::TERRAIN_GRASSLAND, WorldTileTypes::TravelMode::FOOT, 5, rng);
        for (Ref<CombatActorState> actor : combat->enemy_actors) {
            assert_true(actor->position.y <= 2 && actor->position.x >= 1 && actor->position.x <= 9);
        }
    }
}

static const ClassBinder<TestCombatEnemySpawnTerrain> binder_TestCombatEnemySpawnTerrain(
    "TestCombatEnemySpawnTerrain", "res://tests/test_combat_enemy_spawn_terrain.gd", [](ClassInfo& c) {
        c.test(
            "test_every_group_member_stands_on_its_own_terrain",
            &TestCombatEnemySpawnTerrain::test_every_group_member_stands_on_its_own_terrain);
        c.test("test_the_same_holds_on_the_ship", &TestCombatEnemySpawnTerrain::test_the_same_holds_on_the_ship);
        c.test(
            "test_a_water_creature_attacks_the_bridge_from_the_water",
            &TestCombatEnemySpawnTerrain::test_a_water_creature_attacks_the_bridge_from_the_water);
        c.test("test_trolls_still_wait_on_the_far_bank", &TestCombatEnemySpawnTerrain::test_trolls_still_wait_on_the_far_bank);
        c.test(
            "test_a_pirate_ship_leaves_the_bridge_template", &TestCombatEnemySpawnTerrain::test_a_pirate_ship_leaves_the_bridge_template);
        c.test(
            "test_water_creatures_start_in_the_top_rows_ashore",
            &TestCombatEnemySpawnTerrain::test_water_creatures_start_in_the_top_rows_ashore);
    });

}  // namespace ddd
