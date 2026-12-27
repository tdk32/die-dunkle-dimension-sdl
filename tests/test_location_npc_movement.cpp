// Uebersetzt aus tests/test_location_npc_movement.gd
#include "tests/suite.h"

#include "game/locations/location_map_data.h"
#include "game/locations/location_map_loader.h"
#include "game/locations/location_npc_movement_service.h"

namespace ddd {

// Prueft die Zufallsbewegung der Druidenhuetten-Katzen gegen die
// Originalregel aus ddd.twnb.prg Zeilen 300-390 (siehe
// LocationNPCMovementService und docs/druid_cottage_moving_npcs.md).
class TestLocationNpcMovement : public McpTestSuite {
    DDD_CLASS(TestLocationNpcMovement, McpTestSuite)
public:
    inline static const String MAP_PATH = "res://data/locations/druid_cottage_map.json"_s;
    static constexpr Int CERFAX_INDEX = 0;
    static constexpr Int CAT_ONE_INDEX = 1;
    static constexpr Int CAT_TWO_INDEX = 2;
    static constexpr Vector2i CERFAX_POSITION = Vector2i(5, 4);
    static constexpr Vector2i CAT_ONE_START = Vector2i(2, 7);
    static constexpr Vector2i CAT_TWO_START = Vector2i(7, 8);
    static constexpr Vector2i PLAYER_START = Vector2i(5, 9);

    String suite_name() override;
    Ref<LocationMapData> _load_map();
    Ref<LocationNPCMovementService> _service(Int seed_value = 1);
    void test_direction_order_matches_the_original_roll_mapping();
    void test_wall_and_furniture_block_movement();
    void test_player_and_other_npcs_block_movement();
    void test_positions_outside_the_map_block_movement();
    void test_border_and_door_tiles_are_walkable_for_npcs();
    void test_each_npc_moves_at_most_one_step_per_turn();
    void test_static_npc_never_moves();
    void test_npcs_stay_on_valid_fields_over_many_turns();
    void test_cats_actually_wander();
    void test_spawn_definition_is_not_modified_by_movement();
    void test_reset_restores_the_spawn_positions();
};

String TestLocationNpcMovement::suite_name() {
    return "location_npc_movement"_s;
}

Ref<LocationMapData> TestLocationNpcMovement::_load_map() {
    Ref<LocationMapLoader> loader = make<LocationMapLoader>();
    Ref<LocationMapData> data = loader->load_from_file(MAP_PATH);
    assert_true(data != nullptr, loader->last_error);
    return data;
}

Ref<LocationNPCMovementService> TestLocationNpcMovement::_service(Int seed_value) {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(seed_value);
    return make<LocationNPCMovementService>(rng);
}

// Original: `DX=X+(J=0)-(J=1)` und `DY=Y+(J=2)-(J=3)` -- ein wahrer Vergleich
// liefert in C64-BASIC -1, deshalb ist J=0 Westen, J=1 Osten, J=2 Norden,
// J=3 Sueden.
void TestLocationNpcMovement::test_direction_order_matches_the_original_roll_mapping() {
    Ref<LocationNPCMovementService> service = _service();
    assert_eq(service->direction_for_roll(0), Vector2i::LEFT);
    assert_eq(service->direction_for_roll(1), Vector2i::RIGHT);
    assert_eq(service->direction_for_roll(2), Vector2i::UP);
    assert_eq(service->direction_for_roll(3), Vector2i::DOWN);
    assert_eq(service->direction_for_roll(4), Vector2i::ZERO);
    assert_eq(service->direction_for_roll(-1), Vector2i::ZERO);
}

// Original Zeile 310: blockiert bei `PEEK(J)=9` (Wand) und `PEEK(J)>20`
// (Moebel 72-75/83/84 und der Schriftzug 76-82).
void TestLocationNpcMovement::test_wall_and_furniture_block_movement() {
    Ref<LocationMapData> map_data = _load_map();
    Ref<LocationNPCMovementService> service = _service();
    assert_true(service->is_blocked(map_data, Vector2i(1, 4), PLAYER_START), "Wand (9) muss blockieren"_s);
    assert_true(service->is_blocked(map_data, Vector2i(3, 5), PLAYER_START), "Moebel (72) muss blockieren"_s);
    assert_true(service->is_blocked(map_data, Vector2i(5, 6), PLAYER_START), "Moebel (75) muss blockieren"_s);
    assert_true(service->is_blocked(map_data, Vector2i(4, 2), PLAYER_START), "Schriftzug (78) muss blockieren"_s);
    assert_false(service->is_blocked(map_data, Vector2i(4, 4), PLAYER_START), "Fussboden (11) muss frei sein"_s);
}

// Original: der Spieler steht als Wert 27 und Cerfax als 71 im Kartenpuffer,
// beide ueber der Schwelle 20. In dieser Umsetzung stehen die Figuren nicht
// im Gelaenderaster, die Belegung wird deshalb separat geprueft.
void TestLocationNpcMovement::test_player_and_other_npcs_block_movement() {
    Ref<LocationMapData> map_data = _load_map();
    Ref<LocationNPCMovementService> service = _service();
    assert_true(service->is_blocked(map_data, PLAYER_START, PLAYER_START), "Spielerfeld muss blockieren"_s);
    assert_true(service->is_blocked(map_data, CERFAX_POSITION, PLAYER_START), "Cerfax muss blockieren"_s);
    assert_true(service->is_blocked(map_data, CAT_TWO_START, PLAYER_START, CAT_ONE_INDEX), "Die andere Katze muss blockieren"_s);
    assert_false(
        service->is_blocked(map_data, CAT_ONE_START, PLAYER_START, CAT_ONE_INDEX),
        "Das eigene Feld darf den ziehenden NPC nicht blockieren"_s);
}

void TestLocationNpcMovement::test_positions_outside_the_map_block_movement() {
    Ref<LocationMapData> map_data = _load_map();
    Ref<LocationNPCMovementService> service = _service();
    assert_true(service->is_blocked(map_data, Vector2i(-1, 5), PLAYER_START));
    assert_true(service->is_blocked(map_data, Vector2i(5, -1), PLAYER_START));
    assert_true(service->is_blocked(map_data, Vector2i(11, 5), PLAYER_START));
    assert_true(service->is_blocked(map_data, Vector2i(5, 11), PLAYER_START));
}

// Bemerkenswert, aber vom Original so vorgegeben: die Randwerte 3/4/5 und die
// Tuer 8 liegen alle unter der Schwelle 20 und sind fuer NPCs damit begehbar
// -- eine Katze kann durch die Tuer nach draussen laufen.
void TestLocationNpcMovement::test_border_and_door_tiles_are_walkable_for_npcs() {
    Ref<LocationMapData> map_data = _load_map();
    Ref<LocationNPCMovementService> service = _service();
    assert_false(service->is_blocked(map_data, Vector2i(5, 10), PLAYER_START), "Tuer (8) ist fuer NPCs frei"_s);
    assert_false(service->is_blocked(map_data, Vector2i(0, 0), PLAYER_START), "Randkachel (3) ist fuer NPCs frei"_s);
    assert_false(service->is_blocked(map_data, Vector2i(9, 0), PLAYER_START), "Randkachel (5) ist fuer NPCs frei"_s);
}

// Original: ein einziger Wurf je NPC und Zyklus, bei Blockade KEIN zweiter
// Versuch -- die Position aendert sich deshalb nie um mehr als ein Feld.
void TestLocationNpcMovement::test_each_npc_moves_at_most_one_step_per_turn() {
    Ref<LocationMapData> map_data = _load_map();
    Ref<LocationNPCMovementService> service = _service(4711);
    for (Int turn = 0; turn < 40; ++turn) {
        Array before = array({map_data->get_npc_position(CAT_ONE_INDEX), map_data->get_npc_position(CAT_TWO_INDEX)});
        service->process_turn(map_data, PLAYER_START);
        for (Int i = 0, i_end = before.size(); i < i_end; ++i) {
            Vector2i delta = (map_data->get_npc_position(i + CAT_ONE_INDEX) - before[i]).to<Vector2i>();
            assert_true(
                absi(delta.x) + absi(delta.y) <= 1, "NPC %d ist in einem Zyklus um %s gesprungen"_s % array({i + CAT_ONE_INDEX, delta}));
        }
    }
}

void TestLocationNpcMovement::test_static_npc_never_moves() {
    Ref<LocationMapData> map_data = _load_map();
    Ref<LocationNPCMovementService> service = _service(99);
    for (Int turn = 0; turn < 60; ++turn) {
        service->process_turn(map_data, PLAYER_START);
    }
    assert_eq(map_data->get_npc_position(CERFAX_INDEX), CERFAX_POSITION);
}

// Ueber viele Zyklen darf kein NPC die Karte verlassen, auf einem
// blockierenden Feld landen oder mit einem anderen NPC zusammenfallen.
void TestLocationNpcMovement::test_npcs_stay_on_valid_fields_over_many_turns() {
    Ref<LocationMapData> map_data = _load_map();
    Ref<LocationNPCMovementService> service = _service(2026);
    for (Int turn = 0; turn < 300; ++turn) {
        service->process_turn(map_data, PLAYER_START);
        Dictionary occupied;
        for (Int index = 0, index_end = map_data->npc_count(); index < index_end; ++index) {
            Vector2i position = map_data->get_npc_position(index);
            assert_true(map_data->is_in_bounds(position), "NPC %d ausserhalb der Karte: %s"_s % array({index, position}));
            Int value = map_data->get_tile_id(position);
            assert_false(
                value == LocationNPCMovementService::WALL_TILE_VALUE || value > LocationNPCMovementService::BLOCKING_TILE_THRESHOLD,
                "NPC %d steht auf blockierendem Rohwert %d"_s % array({index, value}));
            assert_ne(position, PLAYER_START, "NPC %d steht auf dem Spielerfeld"_s % index);
            assert_false(occupied.has(position), "Zwei NPCs auf %s"_s % position);
            occupied.set(position, true);
        }
    }
}

// Ohne Bewegung waere die Umsetzung wertlos: ueber genuegend Zyklen muss
// sich mindestens eine Katze tatsaechlich von ihrem Startfeld entfernen.
void TestLocationNpcMovement::test_cats_actually_wander() {
    Ref<LocationMapData> map_data = _load_map();
    Ref<LocationNPCMovementService> service = _service(123);
    for (Int turn = 0; turn < 50; ++turn) {
        service->process_turn(map_data, PLAYER_START);
    }
    assert_true(
        map_data->get_npc_position(CAT_ONE_INDEX) != CAT_ONE_START || map_data->get_npc_position(CAT_TWO_INDEX) != CAT_TWO_START,
        "Nach 50 Zyklen hat sich keine Katze bewegt"_s);
}

// Die Startaufstellung aus der Kartendatei bleibt unveraendert, auch wenn die
// Laufzeitpositionen wandern (Regressionsschutz gegen ein Umschreiben der
// geladenen Kartendaten).
void TestLocationNpcMovement::test_spawn_definition_is_not_modified_by_movement() {
    Ref<LocationMapData> map_data = _load_map();
    Ref<LocationNPCMovementService> service = _service(7);
    for (Int turn = 0; turn < 50; ++turn) {
        service->process_turn(map_data, PLAYER_START);
    }
    assert_eq(to_int(map_data->get_npc(CAT_ONE_INDEX).get("x"_s, -1)), CAT_ONE_START.x);
    assert_eq(to_int(map_data->get_npc(CAT_ONE_INDEX).get("y"_s, -1)), CAT_ONE_START.y);
    assert_eq(to_int(map_data->get_npc(CAT_TWO_INDEX).get("x"_s, -1)), CAT_TWO_START.x);
    assert_eq(to_int(map_data->get_npc(CAT_TWO_INDEX).get("y"_s, -1)), CAT_TWO_START.y);
}

void TestLocationNpcMovement::test_reset_restores_the_spawn_positions() {
    Ref<LocationMapData> map_data = _load_map();
    Ref<LocationNPCMovementService> service = _service(31);
    for (Int turn = 0; turn < 50; ++turn) {
        service->process_turn(map_data, PLAYER_START);
    }
    map_data->reset_npc_positions();
    assert_eq(map_data->get_npc_position(CAT_ONE_INDEX), CAT_ONE_START);
    assert_eq(map_data->get_npc_position(CAT_TWO_INDEX), CAT_TWO_START);
    assert_eq(map_data->get_npc_position(CERFAX_INDEX), CERFAX_POSITION);
}

static const ClassBinder<TestLocationNpcMovement> binder_TestLocationNpcMovement(
    "TestLocationNpcMovement", "res://tests/test_location_npc_movement.gd", [](ClassInfo& c) {
        c.test(
            "test_direction_order_matches_the_original_roll_mapping",
            &TestLocationNpcMovement::test_direction_order_matches_the_original_roll_mapping);
        c.test("test_wall_and_furniture_block_movement", &TestLocationNpcMovement::test_wall_and_furniture_block_movement);
        c.test("test_player_and_other_npcs_block_movement", &TestLocationNpcMovement::test_player_and_other_npcs_block_movement);
        c.test("test_positions_outside_the_map_block_movement", &TestLocationNpcMovement::test_positions_outside_the_map_block_movement);
        c.test(
            "test_border_and_door_tiles_are_walkable_for_npcs", &TestLocationNpcMovement::test_border_and_door_tiles_are_walkable_for_npcs);
        c.test("test_each_npc_moves_at_most_one_step_per_turn", &TestLocationNpcMovement::test_each_npc_moves_at_most_one_step_per_turn);
        c.test("test_static_npc_never_moves", &TestLocationNpcMovement::test_static_npc_never_moves);
        c.test("test_npcs_stay_on_valid_fields_over_many_turns", &TestLocationNpcMovement::test_npcs_stay_on_valid_fields_over_many_turns);
        c.test("test_cats_actually_wander", &TestLocationNpcMovement::test_cats_actually_wander);
        c.test(
            "test_spawn_definition_is_not_modified_by_movement",
            &TestLocationNpcMovement::test_spawn_definition_is_not_modified_by_movement);
        c.test("test_reset_restores_the_spawn_positions", &TestLocationNpcMovement::test_reset_restores_the_spawn_positions);
    });

}  // namespace ddd
