// Uebersetzt aus tests/test_travel_state.gd
#include "tests/suite.h"

#include "game/core/game_state.h"
#include "game/map/map_data.h"
#include "game/map/map_loader.h"
#include "game/map/world_tile_types.h"
#include "game/savegame/save_game_restore_service.h"
#include "game/savegame/save_game_snapshot_service.h"
#include "game/world/travel_state.h"

namespace ddd {

// Prueft die Fahrzeugtabelle der Weltkarte gegen die in
// docs/ship_system_analysis.md Abschnitt 1 zitierten BASIC-Zeilen
// (DDD-Quellcode.bas Z. 389-423, ddd.twne.prg Z. 1180).
class TestTravelState : public McpTestSuite {
    DDD_CLASS(TestTravelState, McpTestSuite)
public:
    String suite_name() override;
    Ref<TravelState> _with_ship();
    void test_starts_on_foot_without_any_vehicle();
    void test_bought_ship_waits_at_its_anchor_north_of_the_town();
    void test_boarding_takes_the_ship_off_the_map();
    void test_disembarking_leaves_the_ship_where_the_player_stands();
    void test_disembarking_on_foot_does_nothing();
    void test_boarding_an_unowned_vehicle_fails();
    void test_higher_slot_wins_when_two_vehicles_share_a_field();
    void test_on_foot_is_not_a_vehicle_slot();
    void test_round_trips_through_a_dictionary();
    void test_restoring_an_invalid_mode_falls_back_to_on_foot();
    void test_maps_the_five_original_modes_onto_the_four_travel_modes();
    void test_maps_travel_modes_back_to_original_slots();
    void test_vehicle_names_follow_the_zero_based_monster_name_array();
    void test_ship_anchor_lies_on_shallow_water_north_of_thorwal();
    void test_writing_back_the_world_mode_keeps_the_unicorn();
    void test_the_save_game_keeps_unicorn_and_gallop();
};

String TestTravelState::suite_name() {
    return "travel_state"_s;
}

Ref<TravelState> TestTravelState::_with_ship() {
    Ref<TravelState> state = make<TravelState>();
    state->acquire_vehicle(TravelState::Mode::SHIP, TravelState::SHIP_ANCHOR_POSITION);
    return state;
}

// Z. 418: ein neues Spiel beginnt zu Fuss.
void TestTravelState::test_starts_on_foot_without_any_vehicle() {
    Ref<TravelState> state = make<TravelState>();
    assert_true(state->is_on_foot());
    assert_false(state->is_aboard_ship());
    assert_false(state->owns_vehicle(TravelState::Mode::SHIP));
    assert_eq(state->vehicle_slot_at(Vector2i(48, 35)), 0);
}

// `ddd.twne.prg` Z. 1180: `POKE49160,48:POKE49164,35` -- im Kartenraster des
// Ports (45|35), siehe den Versatz-Kommentar an SHIP_ANCHOR_POSITION.
void TestTravelState::test_bought_ship_waits_at_its_anchor_north_of_the_town() {
    Ref<TravelState> state = _with_ship();
    assert_eq(TravelState::SHIP_ANCHOR_POSITION, Vector2i(45, 35));
    assert_true(state->owns_vehicle(TravelState::Mode::SHIP));
    // Der Spieler steht noch in der Stadt, nicht an Bord.
    assert_true(state->is_on_foot());
    assert_eq(state->vehicle_slot_at(TravelState::SHIP_ANCHOR_POSITION), TravelState::Mode::SHIP);
}

// Z. 419-423: aufsteigen setzt 49157 und legt den Slot auf 255/255.
void TestTravelState::test_boarding_takes_the_ship_off_the_map() {
    Ref<TravelState> state = _with_ship();
    assert_true(state->board(TravelState::Mode::SHIP));
    assert_true(state->is_aboard_ship());
    assert_false(state->is_on_foot());
    assert_eq(state->vehicle_positions[TravelState::Mode::SHIP], TravelState::STOWED);
    assert_eq(state->vehicle_slot_at(TravelState::SHIP_ANCHOR_POSITION), 0);
    // Besessen wird es weiterhin -- er sitzt ja darauf.
    assert_true(state->owns_vehicle(TravelState::Mode::SHIP));
}

// Z. 417-418: absteigen legt das Fahrzeug auf die aktuelle Position.
void TestTravelState::test_disembarking_leaves_the_ship_where_the_player_stands() {
    Ref<TravelState> state = _with_ship();
    state->board(TravelState::Mode::SHIP);
    assert_true(state->disembark(Vector2i(118, 137)));
    assert_true(state->is_on_foot());
    assert_eq(state->vehicle_slot_at(Vector2i(118, 137)), TravelState::Mode::SHIP);
    // Der alte Ankerplatz ist frei.
    assert_eq(state->vehicle_slot_at(TravelState::SHIP_ANCHOR_POSITION), 0);
}

// Wer zu Fuss geht, kann nicht absteigen (Z. 389 springt dann gar nicht
// nach 417).
void TestTravelState::test_disembarking_on_foot_does_nothing() {
    Ref<TravelState> state = make<TravelState>();
    assert_false(state->disembark(Vector2i(10, 10)));
    assert_true(state->is_on_foot());
}

// Ein Fahrzeug, das man nicht besitzt, laesst sich nicht besteigen.
void TestTravelState::test_boarding_an_unowned_vehicle_fails() {
    Ref<TravelState> state = make<TravelState>();
    assert_false(state->board(TravelState::Mode::SHIP));
    assert_true(state->is_on_foot());
}

// Z. 390: `FORJ=5TO2STEP-1` -- der hoehere Slot gewinnt.
void TestTravelState::test_higher_slot_wins_when_two_vehicles_share_a_field() {
    Ref<TravelState> state = make<TravelState>();
    Vector2i field = Vector2i(60, 60);
    state->acquire_vehicle(TravelState::Mode::HORSE, field);
    state->acquire_vehicle(TravelState::Mode::FLYING_MOUNT, field);
    assert_eq(state->vehicle_slot_at(field), TravelState::Mode::FLYING_MOUNT);
}

// Slot 1 ist "zu Fuss" und kein Fahrzeug.
void TestTravelState::test_on_foot_is_not_a_vehicle_slot() {
    Ref<TravelState> state = make<TravelState>();
    state->acquire_vehicle(TravelState::Mode::ON_FOOT, Vector2i(5, 5));
    assert_eq(state->vehicle_slot_at(Vector2i(5, 5)), 0);
}

void TestTravelState::test_round_trips_through_a_dictionary() {
    Ref<TravelState> state = _with_ship();
    state->acquire_vehicle(TravelState::Mode::HORSE, Vector2i(70, 20));
    state->board(TravelState::Mode::SHIP);
    Ref<TravelState> restored = TravelState::from_dictionary(state->to_dictionary());
    assert_eq(restored->mode, TravelState::Mode::SHIP);
    assert_eq(restored->vehicle_positions[TravelState::Mode::SHIP], TravelState::STOWED);
    assert_eq(restored->vehicle_positions[TravelState::Mode::HORSE], Vector2i(70, 20));
}

// Ein kaputter Spielstand darf keinen unmoeglichen Modus erzeugen.
void TestTravelState::test_restoring_an_invalid_mode_falls_back_to_on_foot() {
    Ref<TravelState> restored = TravelState::from_dictionary(dict({{"mode"_s, 99}}));
    assert_true(restored->is_on_foot());
}

// Der Port kennt vier Fortbewegungsarten, das Original fuenf: Pferd (2) und
// Reittier (3) fallen beide auf MOUNTED, weil die Original-Kollisionsroutine
// sie nicht unterscheidet (docs/ship_system_analysis.md Abschnitt 2.1).
void TestTravelState::test_maps_the_five_original_modes_onto_the_four_travel_modes() {
    assert_eq(TravelState::to_world_travel_mode(TravelState::Mode::ON_FOOT), WorldTileTypes::TravelMode::FOOT);
    assert_eq(TravelState::to_world_travel_mode(TravelState::Mode::HORSE), WorldTileTypes::TravelMode::MOUNTED);
    assert_eq(TravelState::to_world_travel_mode(TravelState::Mode::MOUNT), WorldTileTypes::TravelMode::MOUNTED);
    assert_eq(TravelState::to_world_travel_mode(TravelState::Mode::SHIP), WorldTileTypes::TravelMode::SHIP);
    assert_eq(TravelState::to_world_travel_mode(TravelState::Mode::FLYING_MOUNT), WorldTileTypes::TravelMode::FLIGHT);
}

// Rueckrichtung: MOUNTED ist mehrdeutig und wird zu HORSE aufgeloest.
void TestTravelState::test_maps_travel_modes_back_to_original_slots() {
    assert_eq(TravelState::from_world_travel_mode(WorldTileTypes::TravelMode::FOOT), TravelState::Mode::ON_FOOT);
    assert_eq(TravelState::from_world_travel_mode(WorldTileTypes::TravelMode::MOUNTED), TravelState::Mode::HORSE);
    assert_eq(TravelState::from_world_travel_mode(WorldTileTypes::TravelMode::SHIP), TravelState::Mode::SHIP);
    assert_eq(TravelState::from_world_travel_mode(WorldTileTypes::TravelMode::FLIGHT), TravelState::Mode::FLYING_MOUNT);
}

// Z. 419-422 mit M$ aus Z. 472 (`FORI=0TO37`, also 0-basiert): M$(12) ist
// das EINHORN, M$(7) die FEUERECHSE. Das Schiff hat keinen Namen -- es
// meldet `AN BORD`.
void TestTravelState::test_vehicle_names_follow_the_zero_based_monster_name_array() {
    assert_eq(TravelState::vehicle_name(TravelState::Mode::HORSE), "PFERD"_s);
    assert_eq(TravelState::vehicle_name(TravelState::Mode::MOUNT), "EINHORN"_s);
    assert_eq(TravelState::vehicle_name(TravelState::Mode::FLYING_MOUNT), "FEUERECHSE"_s);
    assert_eq(TravelState::vehicle_name(TravelState::Mode::SHIP), ""_s);
}

// Der Ankerplatz muss im Kartenraster des Ports auf flachem Wasser liegen
// (Kachel 1) und direkt noerdlich der Stadtkachel von Thorwal -- sonst
// haengt das gekaufte Schiff in unerreichbarem Gelaende.
void TestTravelState::test_ship_anchor_lies_on_shallow_water_north_of_thorwal() {
    Ref<MapLoader> loader = make<MapLoader>();
    Ref<MapData> map_data = loader->load_from_file("res://data/maps/world_map.json"_s);
    assert_true(map_data != nullptr, "Weltkarte konnte nicht geladen werden"_s);
    assert_eq(map_data->get_tile_id(TravelState::SHIP_ANCHOR_POSITION), WorldTileTypes::Id::TERRAIN_WATER_SHALLOW);
    assert_eq(map_data->get_tile_id(TravelState::SHIP_ANCHOR_POSITION + Vector2i::DOWN), WorldTileTypes::Id::LOCATION_TOWN);
}

// Nr. 399: `WorldPlayer` schreibt seine Skala nach jedem Schritt zurueck.
// Aus dem Einhorn darf dabei kein Pferd werden.
void TestTravelState::test_writing_back_the_world_mode_keeps_the_unicorn() {
    Ref<GameStateData> state = make<GameStateData>();
    state->travel_state->mode = TravelState::Mode::MOUNT;
    state->set_travel_mode(state->get_travel_mode());
    assert_eq(state->travel_state->mode, TravelState::Mode::MOUNT);
    state->set_travel_mode(WorldTileTypes::TravelMode::FLIGHT);
    assert_eq(state->travel_state->mode, TravelState::Mode::FLYING_MOUNT);
    state->free();
}

void TestTravelState::test_the_save_game_keeps_unicorn_and_gallop() {
    Ref<GameStateData> state = make<GameStateData>();
    state->begin_new_game();
    state->travel_state->mode = TravelState::Mode::MOUNT;
    state->travel_state->gallop_active = true;
    Ref<SaveGameData> save = make<SaveGameSnapshotService>()->create_snapshot(state, state->character, 0);
    Ref<GameStateData> loaded = make<GameStateData>();
    loaded->begin_new_game();
    assert_true(make<SaveGameRestoreService>()->restore_into_state(loaded, save));
    assert_eq(loaded->travel_state->mode, TravelState::Mode::MOUNT);
    assert_true(loaded->travel_state->gallop_active);
    state->free();
    loaded->free();
}

static const ClassBinder<TestTravelState> binder_TestTravelState("TestTravelState", "res://tests/test_travel_state.gd", [](ClassInfo& c) {
    c.test("test_starts_on_foot_without_any_vehicle", &TestTravelState::test_starts_on_foot_without_any_vehicle);
    c.test(
        "test_bought_ship_waits_at_its_anchor_north_of_the_town", &TestTravelState::test_bought_ship_waits_at_its_anchor_north_of_the_town);
    c.test("test_boarding_takes_the_ship_off_the_map", &TestTravelState::test_boarding_takes_the_ship_off_the_map);
    c.test(
        "test_disembarking_leaves_the_ship_where_the_player_stands",
        &TestTravelState::test_disembarking_leaves_the_ship_where_the_player_stands);
    c.test("test_disembarking_on_foot_does_nothing", &TestTravelState::test_disembarking_on_foot_does_nothing);
    c.test("test_boarding_an_unowned_vehicle_fails", &TestTravelState::test_boarding_an_unowned_vehicle_fails);
    c.test(
        "test_higher_slot_wins_when_two_vehicles_share_a_field", &TestTravelState::test_higher_slot_wins_when_two_vehicles_share_a_field);
    c.test("test_on_foot_is_not_a_vehicle_slot", &TestTravelState::test_on_foot_is_not_a_vehicle_slot);
    c.test("test_round_trips_through_a_dictionary", &TestTravelState::test_round_trips_through_a_dictionary);
    c.test("test_restoring_an_invalid_mode_falls_back_to_on_foot", &TestTravelState::test_restoring_an_invalid_mode_falls_back_to_on_foot);
    c.test(
        "test_maps_the_five_original_modes_onto_the_four_travel_modes",
        &TestTravelState::test_maps_the_five_original_modes_onto_the_four_travel_modes);
    c.test("test_maps_travel_modes_back_to_original_slots", &TestTravelState::test_maps_travel_modes_back_to_original_slots);
    c.test(
        "test_vehicle_names_follow_the_zero_based_monster_name_array",
        &TestTravelState::test_vehicle_names_follow_the_zero_based_monster_name_array);
    c.test(
        "test_ship_anchor_lies_on_shallow_water_north_of_thorwal",
        &TestTravelState::test_ship_anchor_lies_on_shallow_water_north_of_thorwal);
    c.test("test_writing_back_the_world_mode_keeps_the_unicorn", &TestTravelState::test_writing_back_the_world_mode_keeps_the_unicorn);
    c.test("test_the_save_game_keeps_unicorn_and_gallop", &TestTravelState::test_the_save_game_keeps_unicorn_and_gallop);
});

}  // namespace ddd
