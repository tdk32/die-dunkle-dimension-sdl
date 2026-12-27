// Uebersetzt aus tests/test_combat_enemy_step_chain.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/combat/combat_actor_state.h"
#include "game/combat/combat_map_data.h"
#include "game/combat/combat_map_loader.h"
#include "game/combat/combat_movement_rules.h"
#include "game/combat/combat_state.h"
#include "game/map/world_tile_types.h"
#include "game/world/world_encounter_data.h"
#include "game/world/world_enemy_data.h"

namespace ddd {

// Die Schrittkette des Gegnerzugs, Z. 202-213 und 228 (Abweichung Nr. 156).
//
// Der Port kannte bis zum 2026-08-22 zwei Richtungskandidaten: primaere
// Achse, dann sekundaere. Das Original hat **drei** je Zweig und danach
// einen Wiederholungslauf mit einem Zufallspaar:
//
//   203 IFABS(DX)>ABS(DY)GOTO209
//   204 DY=SGN(DY):...GOSUB223:IFKTHENDX=.:GOTO214
//   205 DX=SGN(DX):...GOSUB223:IFKTHENDY=.:GOTO214
//   206 DX=-DX:....GOSUB223:IFKTHENDY=.:GOTO214
//   207 IFZ1=2GOTO217
//   208 Z1=2:DX=SGN(INT(FNR(3)-2)):DY=SGN(INT(FNR(3)-2)):GOTO204
//   209-213 dasselbe mit vertauschten Achsen
//
// Dazu die Grenzpruefung, die nicht am Zielfeld haengt:
//
//   228 IFX(I)+DX<.ORX(I)+DX>10ORY(I)+DY<.ORY(I)+DY>10THENK=0:IFZ1=1THENK=2
//
// Sie liest **beide** Variablen in ihrem jeweils aktuellen Stand. Beim
// ersten Kandidaten steht die andere Achse noch auf ihrem Rohwert -- und
// der ist im Fluchtfall nicht die Spielerzeile, sondern deren Spiegelung.
// Ein fliehender Gegner verlaesst das Feld deshalb auch dann, wenn sein
// waagerechter Schritt mitten im Feld landet.
class TestCombatEnemyStepChain : public McpTestSuite {
    DDD_CLASS(TestCombatEnemyStepChain, McpTestSuite)
public:
    // --------------------------------------------------------------------------
    // Flieger erreichen die Grenzpruefung nur ueber ein freies Feld (Nr. 540)
    // --------------------------------------------------------------------------

    static constexpr Int NOT_FLYABLE = 84;

    String suite_name() override;
    Ref<WorldEncounterData> _encounter();
    Ref<CombatMapData> _map(Array blocked);
    Ref<CombatState> _combat(Vector2i player_at, Vector2i enemy_at, double vitality_share, Array blocked);
    Dictionary _step(Ref<CombatState> combat, bool flee, Ref<RandomNumberGenerator> rng);
    void test_the_mirrored_secondary_axis_is_the_third_candidate();
    void test_a_flyer_enters_the_tall_tiles();
    void test_all_three_candidates_blocked_means_no_step();
    void test_an_open_field_still_takes_the_primary_axis();
    void test_the_retry_roll_opens_a_step_in_about_a_third_of_the_cases();
    void test_the_retry_happens_exactly_once();
    void test_the_bounds_check_reads_both_axes_in_their_current_state();
    void test_a_healthy_enemy_at_the_same_place_just_walks();
    void test_the_retry_loses_the_flee_state();
    void test_a_fleeing_flier_with_a_blocked_way_stays_on_the_field();
    void test_a_flier_leaves_over_the_edge_unless_the_cell_read_there_is_blocked();
};

String TestCombatEnemyStepChain::suite_name() {
    return "combat_enemy_step_chain"_s;
}

Ref<WorldEncounterData> TestCombatEnemyStepChain::_encounter() {
    Ref<WorldEncounterData> encounter = make<WorldEncounterData>("enemy_step_chain_test"_s);
    encounter->enemy_name = "Brueckentrolle"_s;
    encounter->enemy_count = 1;
    encounter->terrain_id = WorldTileTypes::Id::TERRAIN_BRIDGE;
    encounter->world_position = Vector2i(70, 70);
    encounter->player_level = 1;
    encounter->travel_mode = WorldTileTypes::TravelMode::FOOT;
    return encounter;
}

// Offenes Feld (Kachel 3 ist begehbares Land); `blocked` wird auf Wasser
// gesetzt und sperrt damit einen laufenden Gegner.
Ref<CombatMapData> TestCombatEnemyStepChain::_map(Array blocked) {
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
    for (Variant cell : blocked) {
        tiles[prop(cell, "y"_s).to<Int>()].set(prop(cell, "x"_s).to<Int>(), 0);
    }
    map_data->map_variant_id = "test_step_chain"_s;
    map_data->source_type = "fixed_template"_s;
    map_data->player_spawn_candidates = array_of<Vector2i>({Vector2i(5, 5)});
    map_data->enemy_spawn_candidates = array_of<Vector2i>({Vector2i(5, 5)});
    return map_data;
}

Ref<CombatState> TestCombatEnemyStepChain::_combat(Vector2i player_at, Vector2i enemy_at, double vitality_share, Array blocked) {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(1);
    Ref<CombatState> combat = make<CombatState>();
    combat->initialize_from_encounter(_encounter(), rng);
    combat->map_data = _map(blocked);
    Ref<CharacterData> character = make<CharacterData>();
    character->character_name = "TESTHELD"_s;
    character->level = 1;
    character->vitality = 77;
    character->vitality_max = 99;
    combat->character = character;
    combat->player_actor->position = player_at;
    Ref<CombatActorState> enemy = combat->enemy_actors[0];
    enemy->position = enemy_at;
    enemy->current_vitality = maxi(Int(roundf(double(enemy->vitality_max) * vitality_share)), 1);
    return combat;
}

Dictionary TestCombatEnemyStepChain::_step(Ref<CombatState> combat, bool flee, Ref<RandomNumberGenerator> rng) {
    Ref<CombatActorState> enemy = combat->enemy_actors[0];
    return CombatMovementRules::resolve_enemy_step(combat, enemy, combat->player_actor->position, flee, rng);
}

// --------------------------------------------------------------------------
// Der dritte Kandidat (Z. 206 bzw. 211)
// --------------------------------------------------------------------------

// Gegner auf (4|8), Spieler auf (5|5): `DY` ist die groessere Achse, also
// der Zweig ab Z. 204. Der Y-Schritt (4|7) ist gesperrt, der primaere
// X-Schritt (5|8) auch -- Z. 206 dreht das Vorzeichen und findet (3|8).
// Genau hier blieb der Port bisher stehen.
void TestCombatEnemyStepChain::test_the_mirrored_secondary_axis_is_the_third_candidate() {
    Ref<CombatState> combat = _combat(Vector2i(5, 5), Vector2i(4, 8), 1.0, array({Vector2i(4, 7), Vector2i(5, 8)}));
    Dictionary result = _step(combat, false, nullptr);
    assert_eq(to_int(result["step"_s]), CombatMovementRules::STEP_MOVE, "Z. 206 muss greifen"_s);
    assert_eq(result["direction"_s], Vector2i(-1, 0), "der gespiegelte X-Schritt"_s);
}

// Abweichung Nr. 485: Z. 230 laesst die fliegenden Arten 5-9 auch auf die
// Kacheln 70 und 85; ein Laeufer (Z. 227) weicht ihnen aus.
void TestCombatEnemyStepChain::test_a_flyer_enters_the_tall_tiles() {
    for (Int tile : array_of<Int>({70, CombatMapLoader::SHIP_TILE_SUPERSTRUCTURE})) {
        Ref<CombatState> combat = _combat(Vector2i(6, 6), Vector2i(4, 4), 1.0, Array());
        combat->map_data->tiles[5].set(4, tile);
        assert_eq(_step(combat, false, nullptr)["direction"_s], Vector2i(1, 0), "Laeufer vor Kachel %d"_s % tile);
        combat->enemy_actors[0]->movement_type = WorldEnemyData::MovementType::FLY;
        assert_eq(_step(combat, false, nullptr)["direction"_s], Vector2i(0, 1), "Flieger ueber Kachel %d"_s % tile);
    }
}

// Bewegliches Pruefmass Nr. 1: die Kette darf nicht einfach "irgendwohin"
// ausweichen. Ist auch (3|8) gesperrt, steht der Gegner still -- ohne
// Wuerfel endet Z. 207 den Zug.
void TestCombatEnemyStepChain::test_all_three_candidates_blocked_means_no_step() {
    Ref<CombatState> combat = _combat(Vector2i(5, 5), Vector2i(4, 8), 1.0, array({Vector2i(4, 7), Vector2i(5, 8), Vector2i(3, 8)}));
    Dictionary result = _step(combat, false, nullptr);
    assert_eq(to_int(result["step"_s]), CombatMovementRules::STEP_NONE, "kein vierter Kandidat"_s);
    assert_eq(result["direction"_s], Vector2i::ZERO);
}

// Bewegliches Pruefmass Nr. 2: auf freiem Feld bleibt der erste Kandidat
// der erste. Ohne diesen Gegenfall waere "der Gegner weicht seitlich aus"
// auch dann gruen, wenn die Kette die Reihenfolge verlore.
void TestCombatEnemyStepChain::test_an_open_field_still_takes_the_primary_axis() {
    Ref<CombatState> combat = _combat(Vector2i(5, 5), Vector2i(4, 8), 1.0, Array());
    Dictionary result = _step(combat, false, nullptr);
    assert_eq(to_int(result["step"_s]), CombatMovementRules::STEP_MOVE);
    assert_eq(result["direction"_s], Vector2i(0, -1), "primaere Achse ist Y"_s);
}

// --------------------------------------------------------------------------
// Der Wiederholungslauf (Z. 207/208 bzw. 212/213)
// --------------------------------------------------------------------------

// Dieselbe zugemauerte Lage, aber mit Wuerfel: `FNR(3)-2` ist -1, 0 oder 1
// zu je einem Drittel. Nur `DY=+1` oeffnet hier einen Schritt, also muss
// rund ein Drittel der Seeds den Gegner bewegen -- und der Rest nicht.
void TestCombatEnemyStepChain::test_the_retry_roll_opens_a_step_in_about_a_third_of_the_cases() {
    Int moved = 0;
    Dictionary directions;
    for (Int seed_value = 0; seed_value < 300; ++seed_value) {
        Ref<CombatState> combat = _combat(Vector2i(5, 5), Vector2i(4, 8), 1.0, array({Vector2i(4, 7), Vector2i(5, 8), Vector2i(3, 8)}));
        Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
        rng->set_seed(seed_value);
        Dictionary result = _step(combat, false, rng);
        if (to_int(result["step"_s]) == CombatMovementRules::STEP_MOVE) {
            moved += 1;
            directions.set(result["direction"_s], true);
        }
    }
    // Ein Drittel von 300 sind 100; die Spanne ist rund drei Standard-
    // abweichungen breit und trennt trotzdem 1/3 von 1/2 und von 1/4.
    assert_true(moved >= 75 && moved <= 125, "rund 100 von 300 erwartet, gezaehlt %d"_s % moved);
    Array keys = directions.keys();
    assert_eq(keys.size(), 1, "nur ein Zufallspaar kann hier helfen: %s"_s % array({keys}));
    assert_eq(keys[0], Vector2i(0, 1), "der Schritt vom Spieler weg ist der einzige freie"_s);
}

// Bewegliches Pruefmass Nr. 3: der Wiederholungslauf gibt es GENAU einmal
// (Z. 207 "IFZ1=2GOTO217"). Ist der Gegner vollstaendig eingemauert, darf
// kein Wuerfel der Welt ihn bewegen -- und die Kette darf nicht haengen.
void TestCombatEnemyStepChain::test_the_retry_happens_exactly_once() {
    Array walls = array(
        {Vector2i(3, 7), Vector2i(4, 7), Vector2i(5, 7), Vector2i(3, 8), Vector2i(5, 8), Vector2i(3, 9), Vector2i(4, 9), Vector2i(5, 9)});
    for (Int seed_value = 0; seed_value < 200; ++seed_value) {
        Ref<CombatState> combat = _combat(Vector2i(5, 5), Vector2i(4, 8), 1.0, walls);
        Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
        rng->set_seed(seed_value);
        Dictionary result = _step(combat, false, rng);
        assert_eq(to_int(result["step"_s]), CombatMovementRules::STEP_NONE, "eingemauert, Seed %d"_s % seed_value);
    }
}

// --------------------------------------------------------------------------
// Die gekoppelte Grenzpruefung (Z. 228)
// --------------------------------------------------------------------------

// Gegner auf (9|10), Spieler auf (6|8), Gegner angeschlagen. Rueckzug:
// `DX=3`, `DY=2`, also der Zweig ab Z. 209. Der waagerechte Schritt landet
// auf (10|10) -- mitten im Feld und begehbar. Trotzdem meldet Z. 228 `K=2`,
// weil sie `Y(I)+DY` mit dem ROHEN `DY=2` prueft: 10+2 = 12 liegt
// draussen. Der Gegner ist weg.
void TestCombatEnemyStepChain::test_the_bounds_check_reads_both_axes_in_their_current_state() {
    Ref<CombatState> combat = _combat(Vector2i(6, 8), Vector2i(9, 10), 0.1, Array());
    Dictionary result = _step(combat, true, nullptr);
    assert_eq(
        to_int(result["step"_s]), CombatMovementRules::STEP_FLED,
        "der rohe DY-Wert fuehrt aus dem Feld, obwohl das Zielfeld begehbar ist"_s);
}

// Bewegliches Pruefmass Nr. 4: dieselbe Stelle, derselbe Schritt -- aber
// ein GESUNDER Gegner. Z. 228 gibt `K=2` nur bei `Z1=1` aus; ohne
// Fluchtzustand laeuft der Gegner ganz normal auf den Spieler zu. Ohne
// diesen Gegenfall waere "am Rand verschwindet jeder" gruen.
void TestCombatEnemyStepChain::test_a_healthy_enemy_at_the_same_place_just_walks() {
    Ref<CombatState> combat = _combat(Vector2i(6, 8), Vector2i(9, 10), 1.0, Array());
    Dictionary result = _step(combat, false, nullptr);
    assert_eq(to_int(result["step"_s]), CombatMovementRules::STEP_MOVE);
    assert_eq(result["direction"_s], Vector2i(-1, 0), "Schritt auf den Spieler zu"_s);
}

// `Z1=2` ist Merker UND Ende des Fluchtzustands (Z. 208/213). Ein
// fliehender Gegner, dessen erste Kette nichts findet, kann im
// Wiederholungslauf deshalb NICHT mehr ueber den Rand verschwinden --
// auch wenn der Zufallswurf genau dorthin zeigt.
void TestCombatEnemyStepChain::test_the_retry_loses_the_flee_state() {
    // Gegner am Ostrand (10|5), Spieler noerdlich darueber (10|2):
    // Rueckzug ist rein suedlich, und (10|6) ist gesperrt. Die erste Kette
    // findet nichts und verlaesst das Feld nicht. Im Wiederholungslauf
    // zeigt jedes Zufallspaar mit DX=+1 nach draussen.
    Int fled = 0;
    Int moved = 0;
    for (Int seed_value = 0; seed_value < 300; ++seed_value) {
        Ref<CombatState> combat = _combat(Vector2i(10, 2), Vector2i(10, 5), 0.1, array({Vector2i(10, 6)}));
        Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
        rng->set_seed(seed_value);
        Dictionary result = _step(combat, true, rng);
        if (to_int(result["step"_s]) == CombatMovementRules::STEP_FLED) {
            fled += 1;
        } else if (to_int(result["step"_s]) == CombatMovementRules::STEP_MOVE) {
            moved += 1;
        }
    }
    assert_eq(fled, 0, "nach `Z1=2` gibt Z. 228 kein K=2 mehr aus"_s);
    assert_true(moved > 0, "der Wiederholungswurf muss trotzdem Schritte oeffnen"_s);
}

// Gefunden am Original (Z. 230/231): Feuerechse (1|3), davor besetzt, Spieler
// (6|9). Der rohe `DX=-5` zeigt aus dem Feld, aber Z. 231 kehrt vor Z. 228
// zurueck -- sie weicht nach Westen aus, statt zu verschwinden.
void TestCombatEnemyStepChain::test_a_fleeing_flier_with_a_blocked_way_stays_on_the_field() {
    Ref<CombatState> combat = _combat(Vector2i(6, 9), Vector2i(1, 3), 0.1, Array());
    combat->map_data->tiles[2].set(1, NOT_FLYABLE);
    assert_eq(to_int(_step(combat, true, nullptr)["step"_s]), CombatMovementRules::STEP_FLED, "Laeufer: Z. 226 `GOTO228` in jedem Fall"_s);
    combat->enemy_actors[0]->movement_type = WorldEnemyData::MovementType::FLY;
    Dictionary result = _step(combat, true, nullptr);
    assert_eq(to_int(result["step"_s]), CombatMovementRules::STEP_MOVE);
    assert_eq(result["direction"_s], Vector2i(-1, 0));
    combat->map_data->tiles[2].set(1, 3);
    assert_eq(to_int(_step(combat, true, nullptr)["step"_s]), CombatMovementRules::STEP_FLED, "freies Feld: fort"_s);
}

// `Z=832+X(I)+DX+11*Y(I)`: links vom Rand steht das letzte Feld der Zeile
// darueber, oberhalb des Feldes nichts Hinderliches.
void TestCombatEnemyStepChain::test_a_flier_leaves_over_the_edge_unless_the_cell_read_there_is_blocked() {
    Ref<CombatState> combat = _combat(Vector2i(3, 5), Vector2i(0, 5), 0.1, Array());
    combat->enemy_actors[0]->movement_type = WorldEnemyData::MovementType::FLY;
    assert_eq(to_int(_step(combat, true, nullptr)["step"_s]), CombatMovementRules::STEP_FLED);
    combat->map_data->tiles[4].set(10, NOT_FLYABLE);
    assert_eq(to_int(_step(combat, true, nullptr)["step"_s]), CombatMovementRules::STEP_NONE);
    combat = _combat(Vector2i(5, 3), Vector2i(5, 0), 0.1, Array());
    combat->enemy_actors[0]->movement_type = WorldEnemyData::MovementType::FLY;
    assert_eq(to_int(_step(combat, true, nullptr)["step"_s]), CombatMovementRules::STEP_FLED, "nach oben"_s);
}

static const ClassBinder<TestCombatEnemyStepChain> binder_TestCombatEnemyStepChain(
    "TestCombatEnemyStepChain", "res://tests/test_combat_enemy_step_chain.gd", [](ClassInfo& c) {
        c.test(
            "test_the_mirrored_secondary_axis_is_the_third_candidate",
            &TestCombatEnemyStepChain::test_the_mirrored_secondary_axis_is_the_third_candidate);
        c.test("test_a_flyer_enters_the_tall_tiles", &TestCombatEnemyStepChain::test_a_flyer_enters_the_tall_tiles);
        c.test(
            "test_all_three_candidates_blocked_means_no_step", &TestCombatEnemyStepChain::test_all_three_candidates_blocked_means_no_step);
        c.test(
            "test_an_open_field_still_takes_the_primary_axis", &TestCombatEnemyStepChain::test_an_open_field_still_takes_the_primary_axis);
        c.test(
            "test_the_retry_roll_opens_a_step_in_about_a_third_of_the_cases",
            &TestCombatEnemyStepChain::test_the_retry_roll_opens_a_step_in_about_a_third_of_the_cases);
        c.test("test_the_retry_happens_exactly_once", &TestCombatEnemyStepChain::test_the_retry_happens_exactly_once);
        c.test(
            "test_the_bounds_check_reads_both_axes_in_their_current_state",
            &TestCombatEnemyStepChain::test_the_bounds_check_reads_both_axes_in_their_current_state);
        c.test(
            "test_a_healthy_enemy_at_the_same_place_just_walks",
            &TestCombatEnemyStepChain::test_a_healthy_enemy_at_the_same_place_just_walks);
        c.test("test_the_retry_loses_the_flee_state", &TestCombatEnemyStepChain::test_the_retry_loses_the_flee_state);
        c.test(
            "test_a_fleeing_flier_with_a_blocked_way_stays_on_the_field",
            &TestCombatEnemyStepChain::test_a_fleeing_flier_with_a_blocked_way_stays_on_the_field);
        c.test(
            "test_a_flier_leaves_over_the_edge_unless_the_cell_read_there_is_blocked",
            &TestCombatEnemyStepChain::test_a_flier_leaves_over_the_edge_unless_the_cell_read_there_is_blocked);
    });

}  // namespace ddd
