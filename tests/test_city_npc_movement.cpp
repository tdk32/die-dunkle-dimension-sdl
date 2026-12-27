// Uebersetzt aus tests/test_city_npc_movement.gd
#include "tests/suite.h"

#include "game/cities/city_map_data.h"
#include "game/cities/city_map_loader.h"
#include "game/cities/city_npc_move_request.h"
#include "game/cities/city_npc_move_result.h"
#include "game/cities/city_npc_movement_rules.h"
#include "game/cities/city_npc_movement_service.h"
#include "game/cities/city_npc_movement_type.h"
#include "game/cities/city_npc_runtime_state.h"
#include "game/cities/city_turn_processor.h"
#include "game/cities/city_turn_result.h"

namespace ddd {

class TestCityNpcMovement : public McpTestSuite {
    DDD_CLASS(TestCityNpcMovement, McpTestSuite)
public:
    static const TypedArray<String>& CITY_IDS();
    // gaht: 19 statt vormals 18 -- der Trainer-NPC "gaht_young_elf_01" (Questor)
    // war laut tools/extract_city_maps.py-Rollenregel immer belegt, wurde aber
    // nie extrahiert, siehe docs/training_system_analysis.md Offene Frage 1.
    // Damraskan und Muspel haben seit den Kartenkorrekturen der Ortstreiber je
    // eine Figur mehr: `twnh` Z. 3 macht aus (25|16) eine Kellnerin, `twni`
    // Z. 5 aus (8|27) ein Zwergenmaedchen. Beide entstehen erst beim Laden und
    // stehen nicht in ddd.map*.prg -- siehe
    // tools/extract_city_maps.py::MAP_CELL_OVERRIDES.
    static const Dictionary& ORIGINAL_STATIC_COUNTS();

    String suite_name() override;
    void test_all_city_npcs_have_valid_movement_data();
    void test_moving_npc_source_addresses_and_allowed_tiles_match_original();
    void test_runtime_state_source_data_is_reset_on_city_entry();
    void test_trisdic_static_merchants_remain_static_in_source_data();
    void test_all_cities_process_multiple_npc_turns_without_invalid_positions();
    void test_random_movement_is_deterministic_with_same_seed();
    void test_turn_processor_does_not_move_npcs_when_locked();
    TypedArray<Ref<CityNPCRuntimeState>> _runtime_states(Ref<CityMapData> data);
    Ref<RandomNumberGenerator> _seeded_rng(Int seed);
    void _assert_valid_runtime_positions(Ref<CityMapData> data, TypedArray<Ref<CityNPCRuntimeState>> states);
    TypedArray<String> _movement_trace(Ref<CityMapData> data, Int seed, Int turns);
    TypedArray<String> _positions(TypedArray<Ref<CityNPCRuntimeState>> states);
    bool _is_valid_movement_type(String value);
    TypedArray<Int> _int_array(Array values);
    void test_the_seven_cities_carry_the_original_movement_limit();
    void test_the_castle_guards_keep_no_movement_limit();
    void test_every_city_has_walkable_cells_beyond_the_limit();
    void test_two_cities_have_row_35_split_by_the_limit();
    void test_the_service_reads_the_limit_from_the_city_data();
    void test_the_stuck_citizen_of_worthal_never_shows();
    void test_a_wanderer_appears_with_the_first_step();
    Int _drawn_wanderers(Ref<CityMapData> data);
};

const TypedArray<String>& TestCityNpcMovement::CITY_IDS() {
    static const TypedArray<String> value =
        array_of<String>({"trisdic"_s, "worthal"_s, "gaht"_s, "ackbah"_s, "damraskan"_s, "muspel"_s, "mubrak"_s});
    return value;
}

const Dictionary& TestCityNpcMovement::ORIGINAL_STATIC_COUNTS() {
    static const Dictionary value = dict(
        {{"trisdic"_s, 14},
         {"worthal"_s, 19},
         {"gaht"_s, 19},
         {"ackbah"_s, 19},  // Seit 2026-08-14 einer mehr: die Kachel 16 auf (20|21) traegt laut
                            // `twnh` Z. 268 den zweiten Mann in Lederhosen. Die Extraktionsregel las
                            // bis dahin die SPIELERposition (19|21) als NPC-Position und traf nie --
                            // siehe docs/damraskan_drunkard_analysis.md.

         {"damraskan"_s, 20},
         {"muspel"_s, 29},
         {"mubrak"_s, 36}});
    return value;
}

String TestCityNpcMovement::suite_name() {
    return "city_npc_movement"_s;
}

void TestCityNpcMovement::test_all_city_npcs_have_valid_movement_data() {
    Ref<CityMapLoader> loader = make<CityMapLoader>();
    for (String city_id : CITY_IDS()) {
        Ref<CityMapData> data = loader->load_city(city_id);
        assert_true(data != nullptr, city_id);
        Int static_count = 0;
        Int moving_count = 0;
        for (Dictionary npc : data->get_npc_spawns()) {
            String movement_type = to_string(npc.get("movement_type"_s, ""_s));
            assert_true(_is_valid_movement_type(movement_type), "%s %s"_s % array({city_id, npc.get("npc_id"_s, ""_s)}));
            assert_true(npc.has("movement_parameter"_s), "%s movement_parameter"_s % npc.get("npc_id"_s, ""_s));
            assert_true(npc.has("source_reference"_s), "%s source_reference"_s % npc.get("npc_id"_s, ""_s));
            assert_true(npc.has("confidence"_s), "%s confidence"_s % npc.get("npc_id"_s, ""_s));
            assert_true(truthy(npc.get("blocks_player"_s, false)), "%s blocks_player"_s % npc.get("npc_id"_s, ""_s));
            assert_true(truthy(npc.get("blocks_npcs"_s, false)), "%s blocks_npcs"_s % npc.get("npc_id"_s, ""_s));
            if (movement_type == "static"_s) {
                static_count += 1;
            } else if (movement_type == "random_walk_cardinal_once"_s) {
                moving_count += 1;
            }
        }
        assert_eq(static_count, ORIGINAL_STATIC_COUNTS()[city_id].to<Int>());
        assert_eq(moving_count, 4);
    }
}

void TestCityNpcMovement::test_moving_npc_source_addresses_and_allowed_tiles_match_original() {
    Ref<CityMapLoader> loader = make<CityMapLoader>();
    for (String city_id : CITY_IDS()) {
        Ref<CityMapData> data = loader->load_city(city_id);
        Array moving;
        for (Dictionary npc : data->get_npc_spawns()) {
            if (to_string(npc.get("movement_type"_s, ""_s)) == "random_walk_cardinal_once"_s) {
                moving.append(npc);
            }
        }
        assert_eq(moving.size(), 4);
        for (Variant npc : moving) {
            assert_true(
                to_int(invoke(npc, "get"_s, "source_address"_s, 0)) >= 6144,
                "%s source_address"_s % invoke(npc, "get"_s, "npc_id"_s, ""_s));
            Dictionary param = invoke(npc, "get"_s, "movement_parameter"_s, Dictionary()).to<Dictionary>();
            assert_eq(to_string(param.get("rng_expression"_s, ""_s)), "INT(4*RND(TI))"_s);
            assert_true(truthy(param.get("no_reroll_on_block"_s, false)), "%s no_reroll"_s % invoke(npc, "get"_s, "npc_id"_s, ""_s));
            TypedArray<Int> allowed = _int_array(param.get("allowed_tile_values"_s, Array()).to<Array>());
            assert_true(allowed.has(3), "%s allows 3"_s % invoke(npc, "get"_s, "npc_id"_s, ""_s));
            assert_true(allowed.has(8), "%s allows 8"_s % invoke(npc, "get"_s, "npc_id"_s, ""_s));
            assert_true(allowed.has(11), "%s allows 11"_s % invoke(npc, "get"_s, "npc_id"_s, ""_s));
            if (city_id == "ackbah"_s) {
                assert_true(allowed.has(7), "%s allows 7"_s % invoke(npc, "get"_s, "npc_id"_s, ""_s));
            }
        }
    }
}

void TestCityNpcMovement::test_runtime_state_source_data_is_reset_on_city_entry() {
    Ref<CityMapData> data = make<CityMapLoader>()->load_city("trisdic"_s);
    Int moving_count = 0;
    for (Dictionary npc : data->get_npc_spawns()) {
        assert_true(truthy(npc.get("reset_on_city_entry"_s, false)), "%s reset"_s % npc.get("npc_id"_s, ""_s));
        if (to_string(npc.get("movement_type"_s, ""_s)) == "random_walk_cardinal_once"_s) {
            moving_count += 1;
            Dictionary pos = npc.get("local_position"_s, Dictionary()).to<Dictionary>();
            assert_true(pos.has("x"_s), "%s x"_s % npc.get("npc_id"_s, ""_s));
            assert_true(pos.has("y"_s), "%s y"_s % npc.get("npc_id"_s, ""_s));
        }
    }
    assert_eq(moving_count, 4);
}

void TestCityNpcMovement::test_trisdic_static_merchants_remain_static_in_source_data() {
    Ref<CityMapData> data = make<CityMapLoader>()->load_city("trisdic"_s);
    Dictionary gundolf = data->get_npc_at(Vector2i(13, 24));
    Dictionary casparius = data->get_npc_at(Vector2i(19, 24));
    assert_eq(to_string(gundolf.get("movement_type"_s, ""_s)), "static"_s);
    assert_eq(to_string(casparius.get("movement_type"_s, ""_s)), "static"_s);
    assert_true(truthy(gundolf.get("static_during_dialog"_s, false)));
    assert_true(truthy(casparius.get("static_during_dialog"_s, false)));
}

void TestCityNpcMovement::test_all_cities_process_multiple_npc_turns_without_invalid_positions() {
    Ref<CityMapLoader> loader = make<CityMapLoader>();
    for (String city_id : CITY_IDS()) {
        Ref<CityMapData> data = loader->load_city(city_id);
        TypedArray<Ref<CityNPCRuntimeState>> states = _runtime_states(data);
        Ref<CityNPCMovementService> service = make<CityNPCMovementService>(_seeded_rng(1000 + data->area_id));
        for (Int turn = 1; turn < 11; ++turn) {
            TypedArray<Ref<CityNPCMoveResult>> results = service->process_all_npcs(data, data->get_entry_position(), states, turn);
            assert_eq(results.size(), states.size(), "%s result count"_s % city_id);
            _assert_valid_runtime_positions(data, states);
        }
    }
}

void TestCityNpcMovement::test_random_movement_is_deterministic_with_same_seed() {
    Ref<CityMapData> data = make<CityMapLoader>()->load_city("trisdic"_s);
    TypedArray<String> first = _movement_trace(data, 4242, 10);
    TypedArray<String> second = _movement_trace(data, 4242, 10);
    assert_eq(first, second);
}

void TestCityNpcMovement::test_turn_processor_does_not_move_npcs_when_locked() {
    Ref<CityMapData> data = make<CityMapLoader>()->load_city("trisdic"_s);
    TypedArray<Ref<CityNPCRuntimeState>> states = _runtime_states(data);
    TypedArray<String> before = _positions(states);
    Ref<CityTurnProcessor> processor = make<CityTurnProcessor>();
    Ref<CityNPCMovementService> service = make<CityNPCMovementService>(_seeded_rng(99));
    Ref<CityTurnResult> result =
        processor->process_turn(CityTurnProcessor::ACTION_DIALOG_ENDED, data, data->get_entry_position(), states, service, true);
    assert_eq(result->turn_index, 0);
    assert_eq(result->npc_move_results.size(), 0);
    assert_eq(_positions(states), before);
}

TypedArray<Ref<CityNPCRuntimeState>> TestCityNpcMovement::_runtime_states(Ref<CityMapData> data) {
    TypedArray<Ref<CityNPCRuntimeState>> states;
    for (Dictionary npc : data->get_npc_spawns()) {
        states.append(CityNPCRuntimeState::from_spawn(data->city_id, npc));
    }
    return states;
}

Ref<RandomNumberGenerator> TestCityNpcMovement::_seeded_rng(Int seed) {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(seed);
    return rng;
}

void TestCityNpcMovement::_assert_valid_runtime_positions(Ref<CityMapData> data, TypedArray<Ref<CityNPCRuntimeState>> states) {
    Dictionary occupied;
    for (Ref<CityNPCRuntimeState> state : states) {
        assert_true(data->is_inside(state->current_position), "%s inside"_s % state->npc_id);
        if (to_string(state->source_data.get("movement_type"_s, ""_s)) == "random_walk_cardinal_once"_s) {
            TypedArray<Int> allowed = _int_array(state->source_data.get("movement_parameter"_s, Dictionary())
                                                     .to<Dictionary>()
                                                     .get("allowed_tile_values"_s, Array())
                                                     .to<Array>());
            Int original_tile = state->current_position == state->start_position
                                    ? to_int(state->source_data.get("replaced_tile"_s, data->get_tile(state->current_position)))
                                    : data->get_tile(state->current_position);
            assert_true(allowed.has(original_tile), "%s original tile allowed"_s % state->npc_id);
        }
        String key = "%d,%d"_s % array({state->current_position.x, state->current_position.y});
        assert_false(occupied.has(key), "%s duplicate %s"_s % array({state->npc_id, key}));
        occupied.set(key, state->npc_id);
    }
}

TypedArray<String> TestCityNpcMovement::_movement_trace(Ref<CityMapData> data, Int seed, Int turns) {
    TypedArray<Ref<CityNPCRuntimeState>> states = _runtime_states(data);
    Ref<CityNPCMovementService> service = make<CityNPCMovementService>(_seeded_rng(seed));
    TypedArray<String> trace;
    for (Int turn = 1, turn_end = turns + 1; turn < turn_end; ++turn) {
        service->process_all_npcs(data, data->get_entry_position(), states, turn);
        trace.append("|"_s.join(PackedStringArray(_positions(states))));
    }
    return trace;
}

TypedArray<String> TestCityNpcMovement::_positions(TypedArray<Ref<CityNPCRuntimeState>> states) {
    TypedArray<String> result;
    for (Ref<CityNPCRuntimeState> state : states) {
        result.append("%s:%d,%d"_s % array({state->npc_id, state->current_position.x, state->current_position.y}));
    }
    return result;
}

bool TestCityNpcMovement::_is_valid_movement_type(String value) {
    return value == "static"_s || value == "random_walk_cardinal_once"_s;
}

TypedArray<Int> TestCityNpcMovement::_int_array(Array values) {
    TypedArray<Int> result;
    for (Variant value : values) {
        result.append(to_int(value));
    }
    return result;
}

// --- Abweichung Nr. 214.8: die Bewegungsschranke `K<7400` ---
//
// Z. 8 aller sieben Stadttreiber:
//
//     8 IFZ=3ORZ=8ORZ=11THENIFK<7400THENPOKEP(I),Q(I):P(I)=K:...
//
// mit `K = 6144 + x + 35*y` (Z. 7). Der Port hatte die Schranke bis zum
// 2026-09-02 **gar nicht** -- die vier Bewohner jeder Stadt durften in den
// unteren Kartenteil laufen, den das Original ihnen verschliesst.
//
// Das Schloss (`twnc` Z. 7) ist der einzige Ort OHNE die Schranke; seine
// vier Wachen behalten deshalb keine.

void TestCityNpcMovement::test_the_seven_cities_carry_the_original_movement_limit() {
    Ref<CityMapLoader> loader = make<CityMapLoader>();
    for (String city_id : CITY_IDS()) {
        Ref<CityMapData> data = loader->load_city(city_id);
        Int moving = 0;
        for (Dictionary npc : data->get_npc_spawns()) {
            if (to_string(npc.get("movement_type"_s, ""_s)) != "random_walk_cardinal_once"_s) {
                continue;
            }
            moving += 1;
            Dictionary param = npc.get("movement_parameter"_s, Dictionary()).to<Dictionary>();
            // 7400 - 6144 = 1256.
            assert_eq(to_int(param.get("max_cell_index_exclusive"_s, -1)), 1256, "%s: Z. 8 `IFK<7400`"_s % npc.get("npc_id"_s, ""_s));
        }
        assert_eq(moving, 4, "%s hat vier bewegliche Figuren"_s % city_id);
    }
}

// Die Gegenprobe. `twnc` Z. 7 kennt die Schranke nicht -- wer sie pauschal
// an alle Bewegungsdaten haengt, faellt hier auf.
void TestCityNpcMovement::test_the_castle_guards_keep_no_movement_limit() {
    Ref<CityMapData> data = make<CityMapLoader>()->load_city("castle"_s);
    Int guards = 0;
    for (Dictionary npc : data->get_npc_spawns()) {
        if (to_string(npc.get("movement_type"_s, ""_s)) != "random_walk_cardinal_once"_s) {
            continue;
        }
        guards += 1;
        Dictionary param = npc.get("movement_parameter"_s, Dictionary()).to<Dictionary>();
        assert_false(
            param.has("max_cell_index_exclusive"_s), "%s: das Schloss hat weder Zeilen- noch Zellengrenze"_s % npc.get("npc_id"_s, ""_s));
        assert_false(param.has("max_row_exclusive"_s), "%s"_s % npc.get("npc_id"_s, ""_s));
    }
    assert_eq(guards, 4);
}

// **Und die Schranke bindet wirklich.** Anders als in Burg Fulgar (dort
// endet die begehbare Kachel 11 bei Zeile 32) liegen in JEDER der sieben
// Stadtkarten begehbare Zellen jenseits von 1256 -- zwischen 43 und 163.
// Ohne diesen Test bliebe offen, ob die Regel je etwas ändert.
void TestCityNpcMovement::test_every_city_has_walkable_cells_beyond_the_limit() {
    Ref<CityMapLoader> loader = make<CityMapLoader>();
    for (String city_id : CITY_IDS()) {
        Ref<CityMapData> data = loader->load_city(city_id);
        Array allowed = array({3, 8, 11});
        if (city_id == "ackbah"_s) {
            allowed.append(7);
        }
        Int beyond = 0;
        for (Int y = 0, y_end = data->height; y < y_end; ++y) {
            for (Int x = 0, x_end = data->width; x < x_end; ++x) {
                if (!allowed.has(data->get_tile(Vector2i(x, y)))) {
                    continue;
                }
                if (data->width * y + x >= 1256) {
                    beyond += 1;
                }
            }
        }
        assert_true(beyond > 0, "%s: die Schranke waere wirkungslos"_s % city_id);
    }
}

// Zwei der sieben zeigen den Unterschied zwischen Zeilen- und
// Zellenschranke auf der ECHTEN Karte: in Zeile 35 stehen begehbare Felder
// sowohl vor Spalte 31 (erlaubt) als auch dahinter (gesperrt). Eine
// Zeilenschranke koennte das nicht trennen.
void TestCityNpcMovement::test_two_cities_have_row_35_split_by_the_limit() {
    Ref<CityMapLoader> loader = make<CityMapLoader>();
    TypedArray<String> split_cities;
    for (String city_id : CITY_IDS()) {
        Ref<CityMapData> data = loader->load_city(city_id);
        Array allowed = array({3, 8, 11});
        if (city_id == "ackbah"_s) {
            allowed.append(7);
        }
        Int before = 0;
        Int after = 0;
        for (Int x = 0, x_end = data->width; x < x_end; ++x) {
            if (!allowed.has(data->get_tile(Vector2i(x, 35)))) {
                continue;
            }
            if (Int(35) * 35 + x < 1256) {
                before += 1;
            } else {
                after += 1;
            }
        }
        if (before > 0 && after > 0) {
            split_cities.append(city_id);
        }
    }
    assert_eq(split_cities, array_of<String>({"trisdic"_s, "ackbah"_s}));
}

// **Ein Datenschluessel, den niemand liest, ist keine Regel** -- die Lehre
// aus Nr. 176, wo `blocks_player_cell` jahrelang unter `patrol_rules`
// stand und nur zufaellig mit dem fest verdrahteten Verhalten
// uebereinstimmte.
//
// Dieser Test geht deshalb durch den DIENST, nicht durch die Regelklasse:
// er setzt eine echte Trisdic-Figur auf (30|35) und laesst sie nach rechts
// gehen. Zelle 1256 -- das Original laesst sie nicht.
void TestCityNpcMovement::test_the_service_reads_the_limit_from_the_city_data() {
    Ref<CityMapData> data = make<CityMapLoader>()->load_city("trisdic"_s);
    Dictionary spawn;
    for (Dictionary npc : data->get_npc_spawns()) {
        if (to_string(npc.get("movement_type"_s, ""_s)) == "random_walk_cardinal_once"_s) {
            spawn = npc;
            break;
        }
    }
    assert_false(spawn.is_empty(), "keine bewegliche Figur in Trisdic"_s);
    Ref<CityNPCRuntimeState> state = make<CityNPCRuntimeState>();
    state->configure_from_spawn("trisdic"_s, spawn);
    state->current_position = Vector2i(30, 35);
    // Beide Felder sind begehbar -- ohne die Schranke waere der Schritt
    // erlaubt, und genau das macht ihn zum Pruefmass.
    assert_true(array({3, 8, 11}).has(data->get_tile(Vector2i(30, 35))), "Startfeld begehbar"_s);
    assert_true(array({3, 8, 11}).has(data->get_tile(Vector2i(31, 35))), "Zielfeld begehbar"_s);
    TypedArray<Ref<CityNPCRuntimeState>> states = array_of<Ref<CityNPCRuntimeState>>({state});
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(0);
    Ref<CityNPCMovementService> service = make<CityNPCMovementService>(rng);
    // Wurf 1 = RECHTS (DIRECTIONS[1]); der Wurf selbst wird hier nicht
    // geprueft, deshalb die Richtung direkt aus der Anfrage.
    Ref<CityNPCMoveRequest> request = service->_make_request(state, Vector2i::RIGHT, 0);
    assert_eq(request->max_cell_index_exclusive, 1256, "der Dienst liest den Schluessel"_s);
    Ref<CityNPCMoveResult> result = CityNPCMovementRules::can_move(request, data, Vector2i::ZERO, states);
    assert_false(result->moved, "(31|35) ist Zelle 1256"_s);
    assert_eq(result->blocked_reason, CityNPCMovementRules::BLOCK_CELL_LIMIT);
    // Bewegliches Pruefmass: derselbe Schritt eine Spalte weiter links --
    // Zelle 1255, erlaubt.
    state->current_position = Vector2i(29, 35);
    Ref<CityNPCMoveResult> allowed =
        CityNPCMovementRules::can_move(service->_make_request(state, Vector2i::RIGHT, 0), data, Vector2i::ZERO, states);
    assert_true(allowed->moved, "(30|35) ist Zelle 1255"_s);
}

// Nr. 547: `twne` DATA 50100 stellt den ersten Buerger auf (6|10) in den Wald.
// Keins der vier Nachbarfelder ist 3, 8 oder 11, er kommt nie weg -- und Z. 8
// malt eine Figur erst beim Wegziehen. Im Original steht dort nur Wald.
void TestCityNpcMovement::test_the_stuck_citizen_of_worthal_never_shows() {
    Ref<CityMapData> data = make<CityMapLoader>()->load_city("worthal"_s);
    TypedArray<Ref<CityNPCRuntimeState>> states = _runtime_states(data);
    data->set_npc_runtime_states(states);
    Ref<CityNPCMovementService> service = make<CityNPCMovementService>(_seeded_rng(5));
    for (Int turn = 0; turn < 200; ++turn) {
        service->process_all_npcs(data, Vector2i(5, 10), states, turn);
    }
    assert_true(data->get_npc_at(Vector2i(6, 10)).is_empty(), "niemand antwortet"_s);
    assert_true(data->is_walkable(Vector2i(6, 10)), "das Feld ist frei"_s);
    assert_eq(_drawn_wanderers(data), 3, "die drei anderen sind unterwegs"_s);
}

void TestCityNpcMovement::test_a_wanderer_appears_with_the_first_step() {
    Ref<CityMapData> data = make<CityMapLoader>()->load_city("trisdic"_s);
    TypedArray<Ref<CityNPCRuntimeState>> states = _runtime_states(data);
    data->set_npc_runtime_states(states);
    assert_eq(_drawn_wanderers(data), 0, "vor dem ersten Zug ist keiner gemalt"_s);
    Ref<CityNPCMovementService> service = make<CityNPCMovementService>(_seeded_rng(5));
    for (Int turn = 0; turn < 60; ++turn) {
        service->process_all_npcs(data, Vector2i(17, 36), states, turn);
    }
    assert_eq(_drawn_wanderers(data), 4);
}

Int TestCityNpcMovement::_drawn_wanderers(Ref<CityMapData> data) {
    Int count = 0;
    for (Dictionary entry : data->get_npc_draw_entries()) {
        if (to_string(entry.get("movement_type"_s, ""_s)) == CityNPCMovementType::RANDOM_WALK_CARDINAL_ONCE_NAME) {
            count += 1;
        }
    }
    return count;
}

static const ClassBinder<TestCityNpcMovement> binder_TestCityNpcMovement(
    "TestCityNpcMovement", "res://tests/test_city_npc_movement.gd", [](ClassInfo& c) {
        c.test("test_all_city_npcs_have_valid_movement_data", &TestCityNpcMovement::test_all_city_npcs_have_valid_movement_data);
        c.test(
            "test_moving_npc_source_addresses_and_allowed_tiles_match_original",
            &TestCityNpcMovement::test_moving_npc_source_addresses_and_allowed_tiles_match_original);
        c.test(
            "test_runtime_state_source_data_is_reset_on_city_entry",
            &TestCityNpcMovement::test_runtime_state_source_data_is_reset_on_city_entry);
        c.test(
            "test_trisdic_static_merchants_remain_static_in_source_data",
            &TestCityNpcMovement::test_trisdic_static_merchants_remain_static_in_source_data);
        c.test(
            "test_all_cities_process_multiple_npc_turns_without_invalid_positions",
            &TestCityNpcMovement::test_all_cities_process_multiple_npc_turns_without_invalid_positions);
        c.test(
            "test_random_movement_is_deterministic_with_same_seed",
            &TestCityNpcMovement::test_random_movement_is_deterministic_with_same_seed);
        c.test(
            "test_turn_processor_does_not_move_npcs_when_locked", &TestCityNpcMovement::test_turn_processor_does_not_move_npcs_when_locked);
        c.test(
            "test_the_seven_cities_carry_the_original_movement_limit",
            &TestCityNpcMovement::test_the_seven_cities_carry_the_original_movement_limit);
        c.test("test_the_castle_guards_keep_no_movement_limit", &TestCityNpcMovement::test_the_castle_guards_keep_no_movement_limit);
        c.test(
            "test_every_city_has_walkable_cells_beyond_the_limit",
            &TestCityNpcMovement::test_every_city_has_walkable_cells_beyond_the_limit);
        c.test("test_two_cities_have_row_35_split_by_the_limit", &TestCityNpcMovement::test_two_cities_have_row_35_split_by_the_limit);
        c.test(
            "test_the_service_reads_the_limit_from_the_city_data",
            &TestCityNpcMovement::test_the_service_reads_the_limit_from_the_city_data);
        c.test("test_the_stuck_citizen_of_worthal_never_shows", &TestCityNpcMovement::test_the_stuck_citizen_of_worthal_never_shows);
        c.test("test_a_wanderer_appears_with_the_first_step", &TestCityNpcMovement::test_a_wanderer_appears_with_the_first_step);
    });

}  // namespace ddd
