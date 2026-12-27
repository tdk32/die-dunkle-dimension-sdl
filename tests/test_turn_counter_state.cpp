// Uebersetzt aus tests/test_turn_counter_state.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/map/world_tile_types.h"
#include "game/savegame/save_game_restore_service.h"
#include "game/savegame/save_game_snapshot_service.h"
#include "game/world/turn_counter_state.h"
#include "game/world/world_turn_processor.h"
#include "game/world/world_turn_result.h"

namespace ddd {

// Prueft den EINEN Zugzaehler des Spiels (Original 49208-49210) gegen die in
// docs/turn_counter_scope_analysis.md belegten Regeln: geteilt zwischen
// Weltkarte und Dungeon, Teil des Spielstands, Phase nach dem Rundenkopf.
class TestTurnCounterState : public McpTestSuite {
    DDD_CLASS(TestTurnCounterState, McpTestSuite)
public:
    String suite_name() override;
    Ref<CharacterData> _character();
    Ref<RandomNumberGenerator> _rng(Int seed_value);
    void test_new_counter_starts_at_zero_and_reports_turn_one();
    void test_counter_never_goes_negative_or_past_the_24_bit_range();
    void test_two_processors_share_one_counter();
    void test_food_consumption_carries_across_a_location_change();
    void test_processors_are_independent_without_a_shared_counter();
    void test_round_trip_through_a_dictionary();
    void test_missing_section_restores_to_zero();
    void test_the_counter_survives_a_save_and_load();
    void test_a_new_game_resets_the_counter();
};

String TestTurnCounterState::suite_name() {
    return "turn_counter_state"_s;
}

Ref<CharacterData> TestTurnCounterState::_character() {
    Ref<CharacterData> character = make<CharacterData>();
    character->character_name = "TESTHELD"_s;
    character->vitality = 50;
    character->vitality_max = 99;
    character->astral_energy = 0;
    character->astral_energy_max = 20;
    character->food = 10;
    character->poison_level = 0;
    return character;
}

Ref<RandomNumberGenerator> TestTurnCounterState::_rng(Int seed_value) {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(seed_value);
    return rng;
}

void TestTurnCounterState::test_new_counter_starts_at_zero_and_reports_turn_one() {
    Ref<TurnCounterState> counter = make<TurnCounterState>();
    assert_eq(counter->turns, 0, "ddd.prep.prg Z. 1200 nullt 49152-49400"_s);
    assert_eq(counter->current_turn_number(), 1, "nach SYS5440 im ersten Rundenkopf steht 49208 auf 1"_s);
}

void TestTurnCounterState::test_counter_never_goes_negative_or_past_the_24_bit_range() {
    Ref<TurnCounterState> counter = make<TurnCounterState>();
    counter->set_turns(-5);
    assert_eq(counter->turns, 0);
    counter->set_turns(TurnCounterState::MAX_TURNS + 100);
    assert_eq(counter->turns, TurnCounterState::MAX_TURNS, "49208-49210 sind 24 Bit"_s);
}

// Der Kern von Nr. 69: zwei Prozessoren, EIN Zaehler. Im Original lesen
// twna Z. 7 und twnm/twnp Z. 104 dieselbe Adresse.
void TestTurnCounterState::test_two_processors_share_one_counter() {
    Ref<TurnCounterState> counter = make<TurnCounterState>();
    Ref<WorldTurnProcessor> world = make<WorldTurnProcessor>(_rng(0));
    Ref<WorldTurnProcessor> dungeon = make<WorldTurnProcessor>(_rng(0));
    world->use_shared_counter(counter);
    dungeon->use_shared_counter(counter);
    Ref<CharacterData> character = _character();
    for (Int i = 0; i < 20; ++i) {
        world->process_turn(character, WorldTileTypes::Id::TERRAIN_GRASSLAND);
    }
    for (Int i = 0; i < 12; ++i) {
        dungeon->process_turn(character, -1);
    }
    assert_eq(counter->turns, 32, "20 Weltkartenzuege + 12 Dungeonzuege"_s);
    assert_eq(world->get_turn_count(), 32, "der Weltkartenprozessor sieht dieselbe Zahl"_s);
    assert_eq(dungeon->get_turn_count(), 32);
}

// Genau der Spielverlauf, der vor Nr. 69 kaputt war: 20 Zuege draussen,
// dann in den Dungeon. Der Nahrungsverbrauch faellt auf den 32. Zug der
// GESAMTZAEHLUNG, nicht auf den 32. Zug der jeweiligen Szene.
void TestTurnCounterState::test_food_consumption_carries_across_a_location_change() {
    Ref<TurnCounterState> counter = make<TurnCounterState>();
    Ref<WorldTurnProcessor> world = make<WorldTurnProcessor>(_rng(0));
    Ref<WorldTurnProcessor> dungeon = make<WorldTurnProcessor>(_rng(0));
    world->use_shared_counter(counter);
    dungeon->use_shared_counter(counter);
    Ref<CharacterData> character = _character();
    character->food = 10;
    for (Int i = 0; i < 20; ++i) {
        Ref<WorldTurnResult> outside = world->process_turn(character, WorldTileTypes::Id::TERRAIN_GRASSLAND);
        assert_false(outside->food_consumed, "draussen faellt in 20 Zuegen keine Ration"_s);
    }
    TypedArray<Int> consuming_dungeon_turns;
    for (Int i = 0; i < 12; ++i) {
        Ref<WorldTurnResult> inside = dungeon->process_turn(character, -1);
        if (inside->food_consumed) {
            consuming_dungeon_turns.append(i + 1);
        }
    }
    assert_eq(consuming_dungeon_turns, array_of<Int>({12}), "der 12. Dungeonzug ist der 32. Zug insgesamt"_s);
    assert_eq(character->food, 9);
}

// Ohne use_shared_counter() bleibt jeder Prozessor fuer sich -- so laufen
// alle Testaufbauten ohne GameState unveraendert weiter.
void TestTurnCounterState::test_processors_are_independent_without_a_shared_counter() {
    Ref<WorldTurnProcessor> a = make<WorldTurnProcessor>(_rng(0));
    Ref<WorldTurnProcessor> b = make<WorldTurnProcessor>(_rng(0));
    Ref<CharacterData> character = _character();
    a->process_turn(character, WorldTileTypes::Id::TERRAIN_GRASSLAND);
    a->process_turn(character, WorldTileTypes::Id::TERRAIN_GRASSLAND);
    assert_eq(a->get_turn_count(), 2);
    assert_eq(b->get_turn_count(), 0, "ein eigener Zaehler je Instanz"_s);
}

void TestTurnCounterState::test_round_trip_through_a_dictionary() {
    Ref<TurnCounterState> counter = make<TurnCounterState>();
    counter->set_turns(4711);
    Ref<TurnCounterState> restored = TurnCounterState::from_dictionary(counter->to_dictionary());
    assert_eq(restored->turns, 4711);
}

// Aeltere Spielstaende haben den Abschnitt nicht -- das ist ein gueltiger
// Zustand, kein Migrationsschritt.
void TestTurnCounterState::test_missing_section_restores_to_zero() {
    Ref<TurnCounterState> restored = TurnCounterState::from_dictionary(Dictionary());
    assert_eq(restored->turns, 0);
}

// Im Original ist der Zaehler Teil der gespeicherten 209 Bytes (`twna`
// Z. 462 schreibt $C000 + 209 Byte, 49208 liegt bei Offset 56). Ein
// geladener Spielstand setzt den Nahrungstakt also fort.
void TestTurnCounterState::test_the_counter_survives_a_save_and_load() {
    Ref<GameStateData> state = make<GameStateData>();
    state->begin_new_game();
    state->turn_counter_state->set_turns(1234);
    Ref<SaveGameData> snapshot = make<SaveGameSnapshotService>()->create_snapshot(state, state->character, 1);
    Ref<GameStateData> restored = make<SaveGameRestoreService>()->restore_to_new_state(snapshot);
    assert_true(restored != nullptr);
    assert_eq(restored->turn_counter_state->turns, 1234, "der Zugzaehler gehoert in den Spielstand"_s);
}

// begin_new_game() entspricht `ddd.prep.prg` Z. 1200 -- der Zaehler faengt
// bei einem neuen Charakter wieder bei 0 an.
void TestTurnCounterState::test_a_new_game_resets_the_counter() {
    Ref<GameStateData> state = make<GameStateData>();
    state->begin_new_game();
    state->turn_counter_state->set_turns(500);
    state->begin_new_game();
    assert_eq(state->turn_counter_state->turns, 0);
}

static const ClassBinder<TestTurnCounterState> binder_TestTurnCounterState(
    "TestTurnCounterState", "res://tests/test_turn_counter_state.gd", [](ClassInfo& c) {
        c.test(
            "test_new_counter_starts_at_zero_and_reports_turn_one",
            &TestTurnCounterState::test_new_counter_starts_at_zero_and_reports_turn_one);
        c.test(
            "test_counter_never_goes_negative_or_past_the_24_bit_range",
            &TestTurnCounterState::test_counter_never_goes_negative_or_past_the_24_bit_range);
        c.test("test_two_processors_share_one_counter", &TestTurnCounterState::test_two_processors_share_one_counter);
        c.test(
            "test_food_consumption_carries_across_a_location_change",
            &TestTurnCounterState::test_food_consumption_carries_across_a_location_change);
        c.test(
            "test_processors_are_independent_without_a_shared_counter",
            &TestTurnCounterState::test_processors_are_independent_without_a_shared_counter);
        c.test("test_round_trip_through_a_dictionary", &TestTurnCounterState::test_round_trip_through_a_dictionary);
        c.test("test_missing_section_restores_to_zero", &TestTurnCounterState::test_missing_section_restores_to_zero);
        c.test("test_the_counter_survives_a_save_and_load", &TestTurnCounterState::test_the_counter_survives_a_save_and_load);
        c.test("test_a_new_game_resets_the_counter", &TestTurnCounterState::test_a_new_game_resets_the_counter);
    });

}  // namespace ddd
