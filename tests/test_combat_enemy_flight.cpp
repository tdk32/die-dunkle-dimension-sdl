// Uebersetzt aus tests/test_combat_enemy_flight.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/combat/combat_actor_state.h"
#include "game/combat/combat_map_data.h"
#include "game/combat/combat_state.h"
#include "game/map/world_tile_types.h"
#include "game/world/world_encounter_data.h"

namespace ddd {

// Die GEGNERflucht vom Kampffeld (Abweichung Nr. 125).
//
// Die Spielerflucht hat eine eigene, gruendliche Suite (`combat_escape`).
// Die Gegnerflucht hatte keine -- und stand deshalb in
// `CombatEscapeService` bis zum 2026-08-21 als "separater, hier nicht
// implementierter Mechanismus", obwohl `CombatState` sie (damals in
// `_try_enemy_flee_off_field()`, seit Nr. 156 in
// `CombatMovementRules.resolve_enemy_step()`)
// sie seit langem umsetzt.
//
// Original (Z. 162, 202-216, 228):
//
//   162  Z1=1:IFL(I)/PEEK(50672+M(I))>.2THENZ1=.
//        -> Fluchtzustand ab einschliesslich 20 % Restvitalitaet
//   202  Rueckzugsrichtung: vom Spieler weg, primaere Achse ist die mit
//        dem groesseren Restabstand
//   228  K=2 nur im Fluchtzustand und nur, wenn der Schritt das Feld
//        verlaesst -> der Gegner verschwindet ohne Toetungsmeldung und
//        ohne Erfahrungsgutschrift
class TestCombatEnemyFlight : public McpTestSuite {
    DDD_CLASS(TestCombatEnemyFlight, McpTestSuite)
public:
    String suite_name() override;
    Ref<RandomNumberGenerator> _rng(Int seed_value);
    Ref<WorldEncounterData> _encounter();
    Ref<CombatMapData> _open_map();
    Ref<CharacterData> _character();
    Ref<CombatState> _combat(Vector2i enemy_position, double vitality_share);
    void test_a_wounded_enemy_at_the_edge_flees_off_the_field();
    void test_a_healthy_enemy_at_the_same_edge_stays();
    void test_a_wounded_enemy_in_the_middle_stays_and_acts();
    void test_the_threshold_includes_exactly_twenty_percent();
};

String TestCombatEnemyFlight::suite_name() {
    return "combat_enemy_flight"_s;
}

Ref<RandomNumberGenerator> TestCombatEnemyFlight::_rng(Int seed_value) {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(seed_value);
    return rng;
}

Ref<WorldEncounterData> TestCombatEnemyFlight::_encounter() {
    Ref<WorldEncounterData> encounter = make<WorldEncounterData>("enemy_flight_test"_s);
    encounter->enemy_name = "Brueckentrolle"_s;
    encounter->enemy_count = 1;
    encounter->terrain_id = WorldTileTypes::Id::TERRAIN_BRIDGE;
    encounter->world_position = Vector2i(70, 70);
    encounter->player_level = 1;
    encounter->travel_mode = WorldTileTypes::TravelMode::FOOT;
    return encounter;
}

Ref<CombatMapData> TestCombatEnemyFlight::_open_map() {
    Ref<CombatMapData> map_data = make<CombatMapData>();
    TypedArray<PackedInt32Array> tiles;
    for (Int _y = 0, y_end = map_data->height; _y < y_end; ++_y) {
        PackedInt32Array row;
        for (Int _x = 0, x_end = map_data->width; _x < x_end; ++_x) {
            row.append(3);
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

Ref<CharacterData> TestCombatEnemyFlight::_character() {
    Ref<CharacterData> character = make<CharacterData>();
    character->character_name = "TESTHELD"_s;
    character->level = 1;
    character->experience = 0;
    character->vitality = 77;
    character->vitality_max = 99;
    return character;
}

// Baut einen Kampf mit dem Gegner in `enemy_position` und der angegebenen
// Restvitalitaet als Bruchteil seines Maximums.
Ref<CombatState> TestCombatEnemyFlight::_combat(Vector2i enemy_position, double vitality_share) {
    Ref<CombatState> combat = make<CombatState>();
    [&] {
        const Ref<WorldEncounterData> part1 = _encounter();
        const Ref<RandomNumberGenerator> part2 = _rng(1);
        return combat->initialize_from_encounter(part1, part2);
    }();
    assert_true(combat->is_ready(), "Kampf muss initialisiert sein"_s);
    combat->map_data = _open_map();
    combat->character = _character();
    combat->player_actor->position = Vector2i(5, 5);
    Ref<CombatActorState> enemy = combat->enemy_actors[0];
    enemy->position = enemy_position;
    enemy->current_vitality = maxi(Int(roundf(double(enemy->vitality_max) * vitality_share)), 1);
    return combat;
}

// Die Regel: ein angeschlagener Gegner am Feldrand, der vom Spieler weg
// nach draussen zurueckweicht, verschwindet -- mit "<NAME> IST" /
// "GEFLOHEN." und ohne Erfahrung.
void TestCombatEnemyFlight::test_a_wounded_enemy_at_the_edge_flees_off_the_field() {
    Ref<CombatState> combat = _combat(Vector2i(10, 5), 0.1);
    Int experience_before = combat->character->experience;
    combat->_process_enemy_turn();
    assert_eq(combat->enemy_actors.size(), 0, "der Gegner muss vom Feld verschwunden sein"_s);
    TypedArray<String> messages = combat->last_enemy_turn_messages;
    assert_contains(messages, "GEFLOHEN."_s);
    assert_eq(combat->character->experience, experience_before, "Flucht darf keine Erfahrung gutschreiben -- der Gegner ist nicht tot"_s);
    assert_contains(Array(combat->last_enemy_turn_sound_events), "world_combat_enemy_flees"_s);
}

// Bewegliches Pruefmass Nr. 1 -- die Vitalitaetsschwelle. Derselbe Gegner
// an derselben Randstelle, aber gesund, flieht NICHT. Ohne diesen
// Gegenfall waere "Gegner am Rand verschwindet" die Regel, und jeder
// Kampf endete beim ersten Randkontakt.
void TestCombatEnemyFlight::test_a_healthy_enemy_at_the_same_edge_stays() {
    Ref<CombatState> combat = _combat(Vector2i(10, 5), 1.0);
    combat->_process_enemy_turn();
    assert_eq(combat->enemy_actors.size(), 1, "ein gesunder Gegner flieht nicht"_s);
    assert_false(Array(combat->last_enemy_turn_messages).has("GEFLOHEN."_s));
}

// Bewegliches Pruefmass Nr. 2 -- die Randbedingung. Derselbe angeschlagene
// Gegner mitten auf dem Feld flieht ebenfalls nicht: `K=2` haengt daran,
// dass der Rueckzugsschritt das Feld VERLAESST (Z. 228), nicht am
// Fluchtzustand allein.
void TestCombatEnemyFlight::test_a_wounded_enemy_in_the_middle_stays_and_acts() {
    Ref<CombatState> combat = _combat(Vector2i(7, 5), 0.1);
    combat->_process_enemy_turn();
    assert_eq(combat->enemy_actors.size(), 1, "mitten auf dem Feld fuehrt der Rueckzugsschritt nicht hinaus"_s);
    assert_false(Array(combat->last_enemy_turn_messages).has("GEFLOHEN."_s));
}

// Die Schwelle selbst, an ihren beiden Seiten. Z. 162 setzt den
// Fluchtzustand zurueck, wenn der Anteil GROESSER als 0,2 ist -- genau 20 %
// flieht also noch.
void TestCombatEnemyFlight::test_the_threshold_includes_exactly_twenty_percent() {
    Ref<CombatState> combat = _combat(Vector2i(10, 5), 0.2);
    Ref<CombatActorState> enemy = combat->enemy_actors[0];
    enemy->current_vitality = Int(double(enemy->vitality_max) * 0.2);
    assert_true(combat->_is_enemy_fleeing(enemy), "genau 20 %% ist noch Fluchtzustand"_s);
    enemy->current_vitality = enemy->vitality_max;
    assert_false(combat->_is_enemy_fleeing(enemy), "volle Vitalitaet ist keiner"_s);
}

static const ClassBinder<TestCombatEnemyFlight> binder_TestCombatEnemyFlight(
    "TestCombatEnemyFlight", "res://tests/test_combat_enemy_flight.gd", [](ClassInfo& c) {
        c.test(
            "test_a_wounded_enemy_at_the_edge_flees_off_the_field",
            &TestCombatEnemyFlight::test_a_wounded_enemy_at_the_edge_flees_off_the_field);
        c.test("test_a_healthy_enemy_at_the_same_edge_stays", &TestCombatEnemyFlight::test_a_healthy_enemy_at_the_same_edge_stays);
        c.test(
            "test_a_wounded_enemy_in_the_middle_stays_and_acts", &TestCombatEnemyFlight::test_a_wounded_enemy_in_the_middle_stays_and_acts);
        c.test(
            "test_the_threshold_includes_exactly_twenty_percent",
            &TestCombatEnemyFlight::test_the_threshold_includes_exactly_twenty_percent);
    });

}  // namespace ddd
