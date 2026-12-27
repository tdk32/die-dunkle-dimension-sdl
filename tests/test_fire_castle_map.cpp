// Uebersetzt aus tests/test_fire_castle_map.gd
#include "tests/suite.h"

#include "game/cities/city_map_data.h"
#include "game/cities/city_map_loader.h"
#include "game/cities/city_npc_move_request.h"
#include "game/cities/city_npc_move_result.h"
#include "game/cities/city_npc_movement_rules.h"
#include "game/core/game_state.h"
#include "game/fire_castle/fire_castle_controller.h"
#include "game/fire_castle/fire_castle_tile_catalog.h"
#include "game/locations/location_registry.h"

namespace ddd {

// Burg Fulgar (Area 14): Kartenladung, Aufstellung und Wachenbewegung.
// Wie test_magic_order_controller.gd bewusst ohne editorseitige
// Szeneninstanzierung -- die Live-Szene wird separat ueber project_run
// validiert. Alle Erwartungswerte stammen aus docs/fire_castle_analysis.md
// bzw. direkt aus ddd.twno.prg/ddd.mapo.prg.
class TestFireCastleMap : public McpTestSuite {
    DDD_CLASS(TestFireCastleMap, McpTestSuite)
public:
    String suite_name() override;
    Ref<CityMapData> _map_data();
    void test_map_loads_via_generic_city_map_loader();
    void test_player_starts_at_original_entry();
    void test_exit_prompt_keeps_original_line_breaks();
    void test_string_and_array_confirmation_text_share_one_accessor();
    void test_every_city_asks_with_its_original_name();
    void test_lava_is_walkable_but_wall_is_not();
    void test_named_npcs_stand_on_their_original_cells();
    void test_thirteen_guards_of_which_four_wander();
    void test_wandering_guards_start_on_the_original_data_cells();
    void test_patrol_rule_allows_only_floor_tile_eleven_above_row_35();
    void test_row_limit_never_binds_on_the_real_map();
    void test_row_limit_blocks_a_step_that_terrain_alone_would_allow();
    void test_the_cell_limit_can_end_in_the_middle_of_a_row();
    void test_the_original_limit_splits_row_35_at_column_31();
    void test_fire_lizard_occupies_original_cell();
    void test_tile_catalog_resolves_atlas_row_for_fire_castle();
    void test_world_map_tile_leads_into_the_fire_castle();
    void test_kroloc_castle_tile_is_unaffected_by_the_fire_castle_entry();
};

String TestFireCastleMap::suite_name() {
    return "fire_castle_map"_s;
}

Ref<CityMapData> TestFireCastleMap::_map_data() {
    Ref<CityMapLoader> loader = make<CityMapLoader>();
    Ref<CityMapData> map_data = loader->load_path(FireCastleController::MAP_PATH);
    assert_true(map_data != nullptr, loader->last_error);
    return map_data;
}

void TestFireCastleMap::test_map_loads_via_generic_city_map_loader() {
    Ref<CityMapData> map_data = _map_data();
    assert_eq(map_data->area_id, 14);
    assert_eq(map_data->city_id, "fire_castle"_s);
    assert_eq(map_data->width, 35);
    assert_eq(map_data->height, 43);
}

// Z. 25: `X=17:Y=36`.
void TestFireCastleMap::test_player_starts_at_original_entry() {
    assert_eq(_map_data()->get_entry_position(), Vector2i(17, 36));
}

// Z. 105/3300-3301: der Ausgang liegt eine Zeile suedlich des Starts, die
// Frage steht dreizeilig in der Quelle.
void TestFireCastleMap::test_exit_prompt_keeps_original_line_breaks() {
    Ref<CityMapData> map_data = _map_data();
    Vector2i exit_position = Vector2i(17, 37);
    assert_true(map_data->is_exit(exit_position));
    TypedArray<String> lines = map_data->get_exit_prompt_lines(exit_position);
    assert_eq(lines.size(), 3);
    assert_eq(lines[0], "MÖCHTEST DU"_s);
    assert_eq(lines[1], "DIE FEUERBURG"_s);
    assert_eq(lines[2], "VERLASSEN?"_s);
}

// Regression fuer die frueher einzige, stringbasierte Form: der
// zusammengesetzte Prompt muss weiterhin funktionieren. Seit 2026-08-14
// legen ALLE Orte die drei Originalzeilen als Liste ab (Z. 3300/3301 steht
// in jedem Treiber gleich), deshalb wird die Stringform hier von Hand
// gestellt statt aus einer Stadtdatei geholt.
void TestFireCastleMap::test_string_and_array_confirmation_text_share_one_accessor() {
    Ref<CityMapData> map_data = _map_data();
    assert_contains(map_data->get_exit_prompt(Vector2i(17, 37)), "VERLASSEN?"_s);
    Ref<CityMapData> legacy = make<CityMapData>();
    legacy->exit_positions = array_of<Dictionary>({dict({{"x"_s, 17}, {"y"_s, 37}, {"confirmation_text"_s, "VERLASSEN?"_s}})});
    assert_eq(legacy->get_exit_prompt_lines(Vector2i(17, 37)).size(), 1);
    assert_eq(legacy->get_exit_prompt(Vector2i(17, 37)), "VERLASSEN?"_s);
}

// Z. 3300 nennt in jedem Treiber den Ortsnamen -- und zwar den des
// ORIGINALS: `twnh` schreibt MADRASKAN (der Port fuehrt die Stadt intern
// als "damraskan"), `twne` schrieb THORWAL (intern "worthal"). Bis
// 2026-08-14 stand in sieben der acht Staedte nur "VERLASSEN?", im Schloss
// eine einzige lange Zeile, die das 16 Zeichen breite Fenster mitten im
// Wort zerschnitten haette.
void TestFireCastleMap::test_every_city_asks_with_its_original_name() {
    Dictionary expected = dict(
        {{"castle"_s, "DAS SCHLOSS"_s},
         {"trisdic"_s, "TRISDIC"_s},
         {"worthal"_s, "WORTHAL"_s},
         {"gaht"_s, "DIE STADT GAHT"_s},
         {"ackbah"_s, "ACKBAH"_s},
         {"damraskan"_s, "DAMRASKAN"_s},
         {"muspel"_s, "DIE STADT MUSPEL"_s},
         {"mubrak"_s, "DIE STADT MUBRAK"_s}});
    for (Variant city_id : expected.keys()) {
        Ref<CityMapData> city = make<CityMapLoader>()->load_path("res://data/cities/%s.json"_s % city_id);
        assert_true(city != nullptr, "Stadt %s laedt"_s % city_id);
        bool found = false;
        for (Dictionary exit_position : city->exit_positions) {
            TypedArray<String> lines =
                city->get_exit_prompt_lines(Vector2i(to_int(exit_position.get("x"_s, -1)), to_int(exit_position.get("y"_s, -1))));
            assert_eq(
                lines, array_of<String>({"MÖCHTEST DU"_s, to_string(expected[city_id]), "VERLASSEN?"_s}),
                "Ausgangsfrage in %s"_s % city_id);
            for (String line : lines) {
                assert_true(line.length() <= 16, "%s: '%s' passt ins Textfenster"_s % array({city_id, line}));
            }
            found = true;
        }
        assert_true(found, "Stadt %s hat einen Ausgang"_s % city_id);
    }
}

// Z. 211: blockiert bei `J<6 ODER J=9 ODER (J>11 UND J<119)`. Lava (10) ist
// damit ausdruecklich BEGEHBAR -- die Bestrafung passiert erst in Z. 102.
void TestFireCastleMap::test_lava_is_walkable_but_wall_is_not() {
    Ref<CityMapData> map_data = _map_data();
    Int lava_cells = 0;
    Int wall_cells = 0;
    for (Int y = 0, y_end = map_data->height; y < y_end; ++y) {
        for (Int x = 0, x_end = map_data->width; x < x_end; ++x) {
            Int value = map_data->get_tile(Vector2i(x, y));
            if (value == 10) {
                lava_cells += 1;
                assert_eq(map_data->get_collision(Vector2i(x, y)), "walkable"_s);
            } else if (value == 9) {
                wall_cells += 1;
                assert_eq(map_data->get_collision(Vector2i(x, y)), "blocked"_s);
            }
        }
    }
    assert_eq(lava_cells, 509);
    assert_gt(wall_cells, 0);
}

// Analyse Abschnitt 2.1, byteweise aus ddd.mapo.prg ausgelesen.
void TestFireCastleMap::test_named_npcs_stand_on_their_original_cells() {
    Ref<CityMapData> map_data = _map_data();
    assert_eq(to_string(map_data->get_npc_at(Vector2i(17, 2)).get("npc_id"_s, ""_s)), "fire_castle_fulgar"_s);
    assert_eq(to_string(map_data->get_npc_at(Vector2i(17, 27)).get("npc_id"_s, ""_s)), "fire_castle_fgor"_s);
    assert_eq(to_string(map_data->get_npc_at(Vector2i(28, 23)).get("npc_id"_s, ""_s)), "fire_castle_nlar"_s);
}

// Korrektur der urspruenglichen Analyse: die vier Wanderer aus DATA Z. 50000
// sind SEPARATE Figuren, nicht vier der neun Kartenwachen -- die Burg hat
// dadurch 13 Wachen.
void TestFireCastleMap::test_thirteen_guards_of_which_four_wander() {
    Ref<CityMapData> map_data = _map_data();
    Int guards = 0;
    Int wanderers = 0;
    for (Dictionary npc : map_data->get_npc_spawns()) {
        if (to_string(npc.get("role"_s, ""_s)) != "guard"_s) {
            continue;
        }
        guards += 1;
        if (to_string(npc.get("movement_type"_s, ""_s)) == "random_walk_cardinal_once"_s) {
            wanderers += 1;
        }
    }
    assert_eq(map_data->get_npc_spawns().size(), 16);
    assert_eq(guards, 13);
    assert_eq(wanderers, 4);
}

// DATA Z. 50000: Zellen 6465/6570/6853/7075 mit den Schrittweiten
// -35/+1/+35/-1.
void TestFireCastleMap::test_wandering_guards_start_on_the_original_data_cells() {
    Dictionary expected =
        dict({{Vector2i(6, 9), "north"_s}, {Vector2i(6, 12), "east"_s}, {Vector2i(9, 20), "south"_s}, {Vector2i(21, 26), "west"_s}});
    Ref<CityMapData> map_data = _map_data();
    for (Variant position : expected.keys()) {
        Dictionary npc = map_data->get_npc_at(position.to<Vector2i>());
        assert_eq(to_string(npc.get("movement_type"_s, ""_s)), "random_walk_cardinal_once"_s);
        assert_eq(to_string(npc.get("initial_direction"_s, ""_s)), to_string(expected[position]));
        // Sie stehen im Kartenraster auf Boden (11), nicht auf einer
        // Wachenkachel -- deshalb sind sie reine Laufzeitfiguren.
        assert_eq(map_data->get_tile(position.to<Vector2i>()), 11);
    }
}

// Z. 8: `IFPEEK(K)=11ANDK<7400` -- strenger als die Stadtregel (3/8/11 ohne
// Zeilengrenze).
void TestFireCastleMap::test_patrol_rule_allows_only_floor_tile_eleven_above_row_35() {
    Ref<CityMapData> map_data = _map_data();
    Dictionary npc = map_data->get_npc_at(Vector2i(6, 9));
    Dictionary parameter = npc.get("movement_parameter"_s, Dictionary()).to<Dictionary>();
    Array allowed = parameter.get("allowed_tile_values"_s, Array()).to<Array>();
    // JSON liefert Zahlen als float -- deshalb elementweise als int pruefen.
    assert_eq(allowed.size(), 1);
    assert_eq(to_int(allowed[0]), 11);
    // Nr. 214.8: die Schranke des Originals ist eine ADRESSE (`IFK<7400`),
    // keine Zeile. 7400 - 6144 = 1256, und 1256 % 35 = 31 -- sie endet
    // mitten in Zeile 35. Bis zum 2026-09-02 stand hier eine
    // Ganzzahldivision, die den Rest verschluckt hat.
    assert_eq(to_int(parameter.get("max_cell_index_exclusive"_s, -1)), 1256);
    assert_false(parameter.has("max_row_exclusive"_s), "die Zeilenform ist ersetzt"_s);
    // Abweichung Nr. 176: Fulgars Z. 7 beginnt mit `IFK=6144+X+35*YGOTO9`,
    // das Schloss (`twnc` Z. 7) als einziger Ort NICHT. Der Schluessel steht
    // seither dort, wo `CityNPCMovementService` ihn liest -- vorher lag er
    // nur unter `patrol_rules`, wo ihn nichts las.
    assert_true(truthy(parameter.get("blocks_player_cell"_s, false)), "Fulgar hat die Spielerpruefung"_s);
}

// Negativbefund: auf DIESER Karte kommt Kachel 11 nur bis Zeile 32 vor --
// die `K<7400`-Bedingung aus Z. 8 kann also gar nicht greifen, die
// Kachelpruefung allein haelt die Wachen bereits oberhalb des Torbereichs.
// Sie wird trotzdem umgesetzt, weil sie zur Originalregel gehoert; dieser
// Test haelt den Befund fest, damit ein spaeterer Kartenwechsel auffaellt.
void TestFireCastleMap::test_row_limit_never_binds_on_the_real_map() {
    Ref<CityMapData> map_data = _map_data();
    Int highest_floor_row = -1;
    for (Int y = 0, y_end = map_data->height; y < y_end; ++y) {
        for (Int x = 0, x_end = map_data->width; x < x_end; ++x) {
            if (map_data->get_tile(Vector2i(x, y)) == 11) {
                highest_floor_row = maxi(highest_floor_row, y);
            }
        }
    }
    assert_eq(highest_floor_row, 32);
}

// Die Zeilengrenze selbst wird an einer synthetischen Karte geprueft, weil
// die Originalkarte sie nie ausloest (siehe Test darueber).
void TestFireCastleMap::test_row_limit_blocks_a_step_that_terrain_alone_would_allow() {
    Ref<CityMapData> map_data = make<CityMapData>();
    map_data->city_id = "probe"_s;
    map_data->width = 3;
    map_data->height = 3;
    for (Int y = 0; y < 3; ++y) {
        map_data->tiles.append(PackedInt32Array::of({11, 11, 11}));
        map_data->collision_grid.append(array({"walkable"_s, "walkable"_s, "walkable"_s}));
    }
    Ref<CityNPCMoveRequest> request = make<CityNPCMoveRequest>();
    request->npc_id = "probe"_s;
    request->source_position = Vector2i(1, 0);
    request->requested_direction = Vector2i::DOWN;
    request->requested_target = Vector2i(1, 1);
    request->allowed_tile_values = PackedInt32Array::of({11});
    request->max_row_exclusive = 1;
    TypedArray<Ref<CityNPCRuntimeState>> states;
    Ref<CityNPCMoveResult> blocked = CityNPCMovementRules::can_move(request, map_data, Vector2i(2, 2), states);
    assert_false(blocked->moved);
    assert_eq(blocked->blocked_reason, CityNPCMovementRules::BLOCK_ROW_LIMIT);
    // Ohne Grenze (Default fuer Staedte/Magierorden) bleibt derselbe Schritt
    // erlaubt -- Bestandsverhalten unveraendert.
    request->max_row_exclusive = -1;
    Ref<CityNPCMoveResult> allowed_move = CityNPCMovementRules::can_move(request, map_data, Vector2i(2, 2), states);
    assert_true(allowed_move->moved);
}

// Nr. 214.8: die ZELLEN-Schranke, und warum sie nicht dasselbe ist.
//
// Auf einer 3 breiten Karte liegt Zelle 4 auf (1|1). Eine Schranke von 4
// sperrt diesen Schritt, eine von 5 laesst ihn zu -- **innerhalb derselben
// Zeile**. Genau diesen Unterschied kann `max_row_exclusive` nicht
// ausdruecken; im Original faellt er auf Zeile 35 ab Spalte 31.
void TestFireCastleMap::test_the_cell_limit_can_end_in_the_middle_of_a_row() {
    Ref<CityMapData> map_data = make<CityMapData>();
    map_data->city_id = "probe"_s;
    map_data->width = 3;
    map_data->height = 3;
    for (Int y = 0; y < 3; ++y) {
        map_data->tiles.append(PackedInt32Array::of({11, 11, 11}));
        map_data->collision_grid.append(array({"walkable"_s, "walkable"_s, "walkable"_s}));
    }
    Ref<CityNPCMoveRequest> request = make<CityNPCMoveRequest>();
    request->npc_id = "probe"_s;
    request->source_position = Vector2i(1, 0);
    request->requested_direction = Vector2i::DOWN;
    request->requested_target = Vector2i(1, 1);
    request->allowed_tile_values = PackedInt32Array::of({11});
    TypedArray<Ref<CityNPCRuntimeState>> states;
    request->max_cell_index_exclusive = 4;
    Ref<CityNPCMoveResult> blocked = CityNPCMovementRules::can_move(request, map_data, Vector2i(2, 2), states);
    assert_false(blocked->moved);
    assert_eq(blocked->blocked_reason, CityNPCMovementRules::BLOCK_CELL_LIMIT);
    // Bewegliches Pruefmass: EIN Zaehler weiter, dieselbe Zeile, erlaubt.
    request->max_cell_index_exclusive = 5;
    assert_true(CityNPCMovementRules::can_move(request, map_data, Vector2i(2, 2), states)->moved);
    // Und die Zeilenform kann diesen Unterschied nicht: sie sperrt Zeile 1
    // entweder ganz oder gar nicht.
    request->max_cell_index_exclusive = -1;
    request->max_row_exclusive = 1;
    assert_false(CityNPCMovementRules::can_move(request, map_data, Vector2i(2, 2), states)->moved);
    request->max_row_exclusive = 2;
    assert_true(CityNPCMovementRules::can_move(request, map_data, Vector2i(2, 2), states)->moved);
}

// Die echte Schranke am echten Wert: Zelle 1255 ist (30|35) und erlaubt,
// Zelle 1256 ist (31|35) und gesperrt -- beide in Zeile 35.
void TestFireCastleMap::test_the_original_limit_splits_row_35_at_column_31() {
    Ref<CityMapData> map_data = make<CityMapData>();
    map_data->city_id = "probe"_s;
    map_data->width = 35;
    map_data->height = 43;
    for (Int y = 0; y < 43; ++y) {
        PackedInt32Array row;
        TypedArray<String> collision;
        for (Int x = 0; x < 35; ++x) {
            row.append(11);
            collision.append("walkable"_s);
        }
        map_data->tiles.append(row);
        map_data->collision_grid.append(collision);
    }
    TypedArray<Ref<CityNPCRuntimeState>> states;
    Ref<CityNPCMoveRequest> request = make<CityNPCMoveRequest>();
    request->npc_id = "probe"_s;
    request->allowed_tile_values = PackedInt32Array::of({11});
    request->max_cell_index_exclusive = 1256;
    request->requested_direction = Vector2i::DOWN;
    request->source_position = Vector2i(30, 34);
    request->requested_target = Vector2i(30, 35);
    assert_eq(Int(35) * 35 + 30, 1255);
    assert_true(
        CityNPCMovementRules::can_move(request, map_data, Vector2i::ZERO, states)->moved, "Zelle 1255 liegt noch unter der Schranke"_s);
    request->source_position = Vector2i(31, 34);
    request->requested_target = Vector2i(31, 35);
    assert_eq(Int(35) * 35 + 31, 1256);
    Ref<CityNPCMoveResult> blocked = CityNPCMovementRules::can_move(request, map_data, Vector2i::ZERO, states);
    assert_false(blocked->moved, "Zelle 1256 ist die Schranke selbst"_s);
    assert_eq(blocked->blocked_reason, CityNPCMovementRules::BLOCK_CELL_LIMIT);
}

// Z. 210/2500: die weisse Feuerechse steht auf Zelle 7153.
void TestFireCastleMap::test_fire_lizard_occupies_original_cell() {
    Ref<CityMapData> map_data = _map_data();
    assert_eq(map_data->get_tile(Vector2i(29, 28)), 18);
    assert_eq((7153 - 6144) % 35, 29);
    assert_eq((7153 - 6144) / 35, 28);
}

void TestFireCastleMap::test_tile_catalog_resolves_atlas_row_for_fire_castle() {
    Ref<FireCastleTileCatalog> catalog = make<FireCastleTileCatalog>();
    assert_true(catalog->load_default(), catalog->last_error);
    assert_true(catalog->has_location("fire_castle"_s));
    assert_eq(catalog->get_atlas_coords("fire_castle"_s, 21), Vector2i(21, 0));
    assert_eq(catalog->get_atlas_coords("unbekannt"_s, 21), Vector2i(21, -1));
}

// Weltkarten-Zugang (Kachel 18 an (108,14), siehe LocationRegistry). Die
// zweite Kachel 18 der Karte ist Burg Kroloc bei y=116 -- das Original
// unterscheidet ueber genau diese Y-Koordinate (ddd.twna.prg Z. 407).
void TestFireCastleMap::test_world_map_tile_leads_into_the_fire_castle() {
    Ref<LocationRegistry::LookupResult> result = LocationRegistry::lookup(18, Vector2i(108, 14));
    assert_true(result->is_location_tile);
    assert_true(result->is_implemented);
    assert_eq(result->area_id, GameStateData::AREA_FIRE_CASTLE);
    assert_eq(result->scene_path, "res://scenes/locations/fire_castle.tscn"_s);
    assert_eq(result->local_start_position, Vector2i(17, 36));
    assert_eq(result->display_name, "Burg Fulgar"_s);
    // Kein Reisemodus-Erfordernis -- anders als der Drachenhort ist die Burg
    // zu Fuss erreichbar (kein Zugangsgatter im Treiber).
    assert_eq(result->required_travel_mode, -1);
}

void TestFireCastleMap::test_kroloc_castle_tile_is_unaffected_by_the_fire_castle_entry() {
    Ref<LocationRegistry::LookupResult> result = LocationRegistry::lookup(18, Vector2i(85, 116));
    assert_eq(result->area_id, GameStateData::AREA_KROLOC_CASTLE);
    assert_eq(result->scene_path, "res://scenes/dungeon3d/kroloc_castle.tscn"_s);
}

static const ClassBinder<TestFireCastleMap> binder_TestFireCastleMap(
    "TestFireCastleMap", "res://tests/test_fire_castle_map.gd", [](ClassInfo& c) {
        c.test("test_map_loads_via_generic_city_map_loader", &TestFireCastleMap::test_map_loads_via_generic_city_map_loader);
        c.test("test_player_starts_at_original_entry", &TestFireCastleMap::test_player_starts_at_original_entry);
        c.test("test_exit_prompt_keeps_original_line_breaks", &TestFireCastleMap::test_exit_prompt_keeps_original_line_breaks);
        c.test(
            "test_string_and_array_confirmation_text_share_one_accessor",
            &TestFireCastleMap::test_string_and_array_confirmation_text_share_one_accessor);
        c.test("test_every_city_asks_with_its_original_name", &TestFireCastleMap::test_every_city_asks_with_its_original_name);
        c.test("test_lava_is_walkable_but_wall_is_not", &TestFireCastleMap::test_lava_is_walkable_but_wall_is_not);
        c.test("test_named_npcs_stand_on_their_original_cells", &TestFireCastleMap::test_named_npcs_stand_on_their_original_cells);
        c.test("test_thirteen_guards_of_which_four_wander", &TestFireCastleMap::test_thirteen_guards_of_which_four_wander);
        c.test(
            "test_wandering_guards_start_on_the_original_data_cells",
            &TestFireCastleMap::test_wandering_guards_start_on_the_original_data_cells);
        c.test(
            "test_patrol_rule_allows_only_floor_tile_eleven_above_row_35",
            &TestFireCastleMap::test_patrol_rule_allows_only_floor_tile_eleven_above_row_35);
        c.test("test_row_limit_never_binds_on_the_real_map", &TestFireCastleMap::test_row_limit_never_binds_on_the_real_map);
        c.test(
            "test_row_limit_blocks_a_step_that_terrain_alone_would_allow",
            &TestFireCastleMap::test_row_limit_blocks_a_step_that_terrain_alone_would_allow);
        c.test(
            "test_the_cell_limit_can_end_in_the_middle_of_a_row", &TestFireCastleMap::test_the_cell_limit_can_end_in_the_middle_of_a_row);
        c.test(
            "test_the_original_limit_splits_row_35_at_column_31", &TestFireCastleMap::test_the_original_limit_splits_row_35_at_column_31);
        c.test("test_fire_lizard_occupies_original_cell", &TestFireCastleMap::test_fire_lizard_occupies_original_cell);
        c.test(
            "test_tile_catalog_resolves_atlas_row_for_fire_castle",
            &TestFireCastleMap::test_tile_catalog_resolves_atlas_row_for_fire_castle);
        c.test("test_world_map_tile_leads_into_the_fire_castle", &TestFireCastleMap::test_world_map_tile_leads_into_the_fire_castle);
        c.test(
            "test_kroloc_castle_tile_is_unaffected_by_the_fire_castle_entry",
            &TestFireCastleMap::test_kroloc_castle_tile_is_unaffected_by_the_fire_castle_entry);
    });

}  // namespace ddd
