// Uebersetzt aus tests/test_castle_patrol.gd
#include "tests/suite.h"

#include "game/cities/city_map_data.h"
#include "game/cities/city_map_loader.h"
#include "game/cities/city_npc_move_request.h"
#include "game/cities/city_npc_move_result.h"
#include "game/cities/city_npc_movement_rules.h"
#include "game/cities/city_npc_movement_service.h"
#include "game/cities/city_npc_movement_type.h"
#include "game/cities/city_npc_runtime_state.h"
#include "game/quests/generic_npc_reply_catalog.h"

namespace ddd {

class TestCastlePatrol : public McpTestSuite {
    DDD_CLASS(TestCastlePatrol, McpTestSuite)
public:
    // Abweichung Nr. 176: das Schloss patrouilliert.
    //
    // `ddd.twnc.prg` fuehrt dieselben vier Bewegungsakteure wie jede Stadt --
    // und der Port hatte sie als einziger Ort nicht.
    //
    //   6     DIMA(3),P(3):FORI=0TO3:READA(I),P(I):NEXT:GOTO20
    //   7     FORI=0TO3:J=INT(4*RND(TI)):K=P(I)+A(J):IFPEEK(K)=11THENPOKEP(I),11:P(I)=K:POKEP(I),21
    //   51000 DATA-35,6368,1,6601,35,6736,-1,6999
    //
    // Basis 6144, Breite 35 -- die vier Startzellen sind (14|6), (2|13),
    // (32|16) und (15|24).
    //
    // Zeile 7 ist die kuerzeste aller Orte. Gegenueber den sieben Staedten und
    // Burg Fulgar fehlen ihr BEIDE Schranken:
    //
    //   twnd 7 ...:Z=PEEK(K):IFK=6144+X+35*YGOTO9        <- Spielerzelle
    //   twnd 8 IFZ=3ORZ=8ORZ=11THENIFK<7400THEN...       <- Zeilengrenze
    //   twno 7 ...:IFK=6144+X+35*YGOTO9                  <- Fulgar hat beide
    //   twno 8 IFPEEK(K)=11ANDK<7400THEN...
    //
    // Die DATA-Zeile fuehrt ausserdem nur ZWEI Werte je Wache statt vier:
    // begehbare Kachel (11), zurueckgeschriebene Kachel (11) und Wachenkachel
    // (21) stehen fest in Zeile 7.
    static const TypedArray<Vector2i>& PATROL_STARTS();
    static const TypedArray<Int>& PATROL_ADDRESSES();
    static const TypedArray<String>& CITY_IDS();

    String suite_name() override;
    void test_the_castle_has_the_four_moving_actors_of_data_51000();
    void test_every_patrol_starts_on_a_walkable_eleven();
    void test_the_castle_patrol_only_walks_on_tile_eleven_and_has_no_row_limit();
    void test_a_castle_guard_may_step_onto_the_player_cell();
    void test_the_seven_cities_keep_their_player_check();
    void test_a_patrolling_guard_answers_like_a_posted_one();
    void test_ten_turns_keep_every_patrol_on_tile_eleven();
    Ref<CityNPCMoveRequest> _request(Vector2i source, Vector2i direction, bool blocks_player);
};

const TypedArray<Vector2i>& TestCastlePatrol::PATROL_STARTS() {
    static const TypedArray<Vector2i> value = array_of<Vector2i>({Vector2i(14, 6), Vector2i(2, 13), Vector2i(32, 16), Vector2i(15, 24)});
    return value;
}

const TypedArray<Int>& TestCastlePatrol::PATROL_ADDRESSES() {
    static const TypedArray<Int> value = array_of<Int>({6368, 6601, 6736, 6999});
    return value;
}

const TypedArray<String>& TestCastlePatrol::CITY_IDS() {
    static const TypedArray<String> value =
        array_of<String>({"trisdic"_s, "worthal"_s, "gaht"_s, "ackbah"_s, "damraskan"_s, "muspel"_s, "mubrak"_s});
    return value;
}

String TestCastlePatrol::suite_name() {
    return "castle_patrol"_s;
}

void TestCastlePatrol::test_the_castle_has_the_four_moving_actors_of_data_51000() {
    Ref<CityMapData> data = make<CityMapLoader>()->load_city("castle"_s);
    assert_true(data != nullptr, "castle geladen"_s);
    TypedArray<Dictionary> moving;
    for (Dictionary npc : data->get_npc_spawns()) {
        if (to_string(npc.get("movement_type"_s, ""_s)) == "random_walk_cardinal_once"_s) {
            moving.append(npc);
        }
    }
    assert_eq(moving.size(), 4, "vier Wachen wie in jeder Stadt"_s);
    for (Int index = 0; index < 4; ++index) {
        Dictionary npc = moving[index];
        Dictionary pos = npc.get("local_position"_s, Dictionary()).to<Dictionary>();
        assert_eq(Vector2i(to_int(pos.get("x"_s, -1)), to_int(pos.get("y"_s, -1))), PATROL_STARTS()[index], "Startzelle %d"_s % index);
        assert_eq(to_int(npc.get("source_address"_s, 0)), PATROL_ADDRESSES()[index], "DATA-Adresse %d"_s % index);
        assert_eq(to_int(npc.get("raw_tile"_s, -1)), 21, "POKEP(I),21"_s);
        assert_eq(to_int(npc.get("replaced_tile"_s, -1)), 11, "POKEP(I),11"_s);
    }
}

// Die Kachel unter jeder Startzelle ist 11 -- die Wache wird im Original
// erst sichtbar, wenn sie das erste Mal zieht. Genau wie in den Staedten.
void TestCastlePatrol::test_every_patrol_starts_on_a_walkable_eleven() {
    Ref<CityMapData> data = make<CityMapLoader>()->load_city("castle"_s);
    for (Vector2i start : PATROL_STARTS()) {
        assert_eq(data->get_tile(start), 11, "Startkachel %s"_s % start);
    }
}

void TestCastlePatrol::test_the_castle_patrol_only_walks_on_tile_eleven_and_has_no_row_limit() {
    Ref<CityMapData> data = make<CityMapLoader>()->load_city("castle"_s);
    Int checked = 0;
    for (Dictionary npc : data->get_npc_spawns()) {
        if (to_string(npc.get("movement_type"_s, ""_s)) != "random_walk_cardinal_once"_s) {
            continue;
        }
        checked += 1;
        Dictionary param = npc.get("movement_parameter"_s, Dictionary()).to<Dictionary>();
        Array allowed = param.get("allowed_tile_values"_s, Array()).to<Array>();
        assert_eq(allowed.size(), 1, "nur eine begehbare Kachel"_s);
        assert_eq(to_int(allowed[0]), 11, "nur PEEK(K)=11"_s);
        assert_eq(to_string(param.get("rng_expression"_s, ""_s)), "INT(4*RND(TI))"_s);
        assert_true(truthy(param.get("no_reroll_on_block"_s, false)), "ein Wurf je Zug"_s);
        // Zeile 7 kennt kein `K<7400`.
        assert_false(param.has("max_row_exclusive"_s), "keine Zeilengrenze"_s);
        // ... und keine Spielerpruefung.
        assert_false(truthy(param.get("blocks_player_cell"_s, true)), "keine Spielerpruefung"_s);
    }
    assert_eq(checked, 4);
}

// Der Kern der Abweichung: im Schloss laeuft eine Wache dem Spieler auf die
// Zelle, in jeder Stadt nicht. Das Pruefmass bewegt sich -- derselbe Aufruf
// mit `blocks_on_player_cell` = true muss blockieren.
void TestCastlePatrol::test_a_castle_guard_may_step_onto_the_player_cell() {
    Ref<CityMapData> data = make<CityMapLoader>()->load_city("castle"_s);
    Vector2i player = PATROL_STARTS()[0] + Vector2i(1, 0);
    assert_eq(data->get_tile(player), 11, "das Zielfeld ist begehbar"_s);
    Ref<CityNPCMoveRequest> request = _request(PATROL_STARTS()[0], Vector2i::RIGHT, false);
    Ref<CityNPCMoveResult> result = CityNPCMovementRules::can_move(request, data, player, TypedArray<Ref<CityNPCRuntimeState>>());
    assert_true(result->moved, "twnc Z. 7 kennt keine Spielerpruefung"_s);
    assert_false(result->blocked_by_player);
    Ref<CityNPCMoveRequest> city_request = _request(PATROL_STARTS()[0], Vector2i::RIGHT, true);
    Ref<CityNPCMoveResult> city_result = CityNPCMovementRules::can_move(city_request, data, player, TypedArray<Ref<CityNPCRuntimeState>>());
    assert_false(city_result->moved, "twnd Z. 7 kennt sie"_s);
    assert_true(city_result->blocked_by_player);
    assert_eq(city_result->blocked_reason, CityNPCMovementRules::BLOCK_PLAYER);
}

// Die Voreinstellung bleibt die der Staedte: wer nichts sagt, blockiert.
// Burg Fulgar (`twno` Z. 7) und die sieben Staedte haengen daran.
void TestCastlePatrol::test_the_seven_cities_keep_their_player_check() {
    Ref<CityMapLoader> loader = make<CityMapLoader>();
    for (String city_id : CITY_IDS()) {
        Ref<CityMapData> data = loader->load_city(city_id);
        for (Dictionary npc : data->get_npc_spawns()) {
            if (to_string(npc.get("movement_type"_s, ""_s)) != "random_walk_cardinal_once"_s) {
                continue;
            }
            Dictionary param = npc.get("movement_parameter"_s, Dictionary()).to<Dictionary>();
            assert_false(param.has("blocks_player_cell"_s), "%s %s"_s % array({city_id, npc.get("npc_id"_s, ""_s)}));
        }
    }
    Ref<CityNPCMoveRequest> request = make<CityNPCMoveRequest>();
    assert_true(request->blocks_on_player_cell, "Voreinstellung ist die Stadtregel"_s);
}

// Zeile 260 liest die Kachel unter dem Zielfeld: `IFJ=21THENH=1`. Eine
// patrouillierende Wache ist damit ansprechbar wie eine postierte -- Z. 280
// druckt "DU SPRICHST" / "EINE WACHE AN.".
void TestCastlePatrol::test_a_patrolling_guard_answers_like_a_posted_one() {
    Ref<CityMapData> data = make<CityMapLoader>()->load_city("castle"_s);
    Dictionary patrol = data->get_npc_at(PATROL_STARTS()[0]);
    assert_false(patrol.is_empty(), "die Wache steht auf ihrer Startzelle"_s);
    assert_eq(to_string(patrol.get("role"_s, ""_s)), "guard"_s);
    assert_true(truthy(patrol.get("interaction_supported"_s, false)));
    assert_eq(patrol.get("greeting_lines"_s, Array()), array({"DU SPRICHST"_s, "EINE WACHE AN."_s}));
    assert_eq(patrol.get("speaker_header"_s, Array()), array({"DER WÄCHTER"_s}));
    // Und sie hat einen Antwortsatz. Ohne ihn fiele NAME/BERU/GESU still
    // auf "DAZU KANN ICH DIR NICHTS SAGEN." zurueck -- eine Sprecherkopf-
    // zeile ohne Antworten ist eine halbe Figur.
    for (Int index = 1; index < 5; ++index) {
        assert_true(
            GenericNpcReplyCatalog::has_entry("castle"_s, "castle_patrol_%02d"_s % index),
            "castle_patrol_%02d hat Rollenantworten"_s % index);
    }
}

// Zehn Zuege mit festem Startwert: keine Wache verlaesst die Karte, keine
// landet auf einer anderen Kachel als 11.
void TestCastlePatrol::test_ten_turns_keep_every_patrol_on_tile_eleven() {
    Ref<CityMapData> data = make<CityMapLoader>()->load_city("castle"_s);
    TypedArray<Ref<CityNPCRuntimeState>> states;
    for (Dictionary npc : data->get_npc_spawns()) {
        states.append(CityNPCRuntimeState::from_spawn(data->city_id, npc));
    }
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(1976);
    Ref<CityNPCMovementService> service = make<CityNPCMovementService>(rng);
    for (Int turn = 1; turn < 11; ++turn) {
        service->process_all_npcs(data, data->get_entry_position(), states, turn);
        for (Ref<CityNPCRuntimeState> state : states) {
            if (state->movement_type != CityNPCMovementType::RANDOM_WALK_CARDINAL_ONCE) {
                continue;
            }
            assert_true(data->is_inside(state->current_position), "%s innerhalb"_s % state->npc_id);
            assert_eq(data->get_tile(state->current_position), 11, "%s auf Kachel 11"_s % state->npc_id);
        }
    }
}

Ref<CityNPCMoveRequest> TestCastlePatrol::_request(Vector2i source, Vector2i direction, bool blocks_player) {
    Ref<CityNPCMoveRequest> request = make<CityNPCMoveRequest>();
    request->npc_id = "castle_patrol_01"_s;
    request->city_id = "castle"_s;
    request->source_position = source;
    request->requested_direction = direction;
    request->requested_target = source + direction;
    request->movement_type = CityNPCMovementType::RANDOM_WALK_CARDINAL_ONCE;
    request->allowed_tile_values = PackedInt32Array::of({11});
    request->blocks_on_player_cell = blocks_player;
    return request;
}

static const ClassBinder<TestCastlePatrol> binder_TestCastlePatrol(
    "TestCastlePatrol", "res://tests/test_castle_patrol.gd", [](ClassInfo& c) {
        c.test(
            "test_the_castle_has_the_four_moving_actors_of_data_51000",
            &TestCastlePatrol::test_the_castle_has_the_four_moving_actors_of_data_51000);
        c.test("test_every_patrol_starts_on_a_walkable_eleven", &TestCastlePatrol::test_every_patrol_starts_on_a_walkable_eleven);
        c.test(
            "test_the_castle_patrol_only_walks_on_tile_eleven_and_has_no_row_limit",
            &TestCastlePatrol::test_the_castle_patrol_only_walks_on_tile_eleven_and_has_no_row_limit);
        c.test("test_a_castle_guard_may_step_onto_the_player_cell", &TestCastlePatrol::test_a_castle_guard_may_step_onto_the_player_cell);
        c.test("test_the_seven_cities_keep_their_player_check", &TestCastlePatrol::test_the_seven_cities_keep_their_player_check);
        c.test("test_a_patrolling_guard_answers_like_a_posted_one", &TestCastlePatrol::test_a_patrolling_guard_answers_like_a_posted_one);
        c.test("test_ten_turns_keep_every_patrol_on_tile_eleven", &TestCastlePatrol::test_ten_turns_keep_every_patrol_on_tile_eleven);
    });

}  // namespace ddd
