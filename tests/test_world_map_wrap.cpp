// Uebersetzt aus tests/test_world_map_wrap.gd
#include "tests/suite.h"

#include "game/map/map_data.h"
#include "game/map/map_loader.h"
#include "game/map/world_map_wrap_service.h"
#include "game/map/world_player.h"
#include "game/map/world_tile_types.h"

namespace ddd {

// Prueft den Kartenrandumschlag der Weltkarte (siehe
// `scripts/map/world_map_wrap_service.gd`). Belege sind die vier
// Bewegungsunterroutinen im Assemblat -- `$11D3` Nord, `$120D` Sued,
// `$124D` West, `$128F` Ost -- und die Kartendaten selbst.
class TestWorldMapWrap : public McpTestSuite {
    DDD_CLASS(TestWorldMapWrap, McpTestSuite)
public:
    inline static const String MAP_PATH = "res://data/maps/world_map.json"_s;

    String suite_name() override;
    Ref<MapData> _world_map();
    Ref<WorldPlayer> _player(Vector2i start, Int mode = WorldTileTypes::TravelMode::SHIP);
    void test_north_wraps_row_four_to_one_hundred_fifty();
    void test_south_wraps_row_one_hundred_fiftyone_to_five();
    void test_west_wraps_column_minus_one_to_one_hundred_fiftyfive();
    void test_east_wraps_column_one_hundred_fiftysix_to_zero();
    void test_a_position_inside_the_map_is_untouched();
    void test_the_padding_rows_are_copies_of_the_opposite_edge();
    void test_the_map_is_exactly_as_wide_as_the_wrap_expects();
    void test_a_step_over_the_northern_edge_lands_in_the_south();
    void test_a_step_over_the_southern_edge_lands_in_the_north();
    void test_a_step_over_the_western_edge_lands_in_the_east();
    void test_a_step_over_the_eastern_edge_lands_in_the_west();
    void test_the_wrap_does_not_override_the_terrain_rule();
    void test_no_edge_reports_out_of_bounds_any_more();
    void test_the_derived_wrap_matches_the_original_literals();
    void test_a_map_too_small_for_the_padding_does_not_wrap();
};

String TestWorldMapWrap::suite_name() {
    return "world_map_wrap"_s;
}

Ref<MapData> TestWorldMapWrap::_world_map() {
    Ref<MapLoader> loader = make<MapLoader>();
    Ref<MapData> map_data = loader->load_from_file(MAP_PATH);
    assert_true(map_data != nullptr, "Weltkarte laedt nicht: %s"_s % loader->last_error);
    return map_data;
}

// Der ganze Kartenrand (Zeile 5, Zeile 150, Spalte 0, Spalte 155) ist
// durchgehend Tiefes Wasser -- dorthin kommt nur ein Schiff. Deshalb ist
// SHIP die Standardfortbewegung dieser Suite; zu Fuss waere schon der
// Startpunkt unerreichbar.
Ref<WorldPlayer> TestWorldMapWrap::_player(Vector2i start, Int mode) {
    Ref<WorldPlayer> player = make<WorldPlayer>();
    player->configure(_world_map(), 16, start);
    player->travel_mode = mode;
    return player;
}

// --- Die vier Originalzeilen ---

void TestWorldMapWrap::test_north_wraps_row_four_to_one_hundred_fifty() {
    // $11D3: `DEC $C003 : CMP #$04 : BEQ -> LDA #$96`.
    assert_eq(WorldMapWrapService::wrap(Vector2i(40, 4)), Vector2i(40, 150));
}

void TestWorldMapWrap::test_south_wraps_row_one_hundred_fiftyone_to_five() {
    // $120D: `INC $C003 : CMP #$97 : BEQ -> LDA #$05`.
    assert_eq(WorldMapWrapService::wrap(Vector2i(40, 151)), Vector2i(40, 5));
}

void TestWorldMapWrap::test_west_wraps_column_minus_one_to_one_hundred_fiftyfive() {
    // $124D: `DEC $C002 : CMP #$FF : BNE -> LDA #$9B` (155).
    assert_eq(WorldMapWrapService::wrap(Vector2i(-1, 80)), Vector2i(155, 80));
}

void TestWorldMapWrap::test_east_wraps_column_one_hundred_fiftysix_to_zero() {
    // $128F: `INC $C002 : CMP #$9C : BNE -> LDA #$00`.
    assert_eq(WorldMapWrapService::wrap(Vector2i(156, 80)), Vector2i(0, 80));
}

// Innerhalb der Karte darf nichts passieren -- der Umschlag ist eine
// Randregel, keine Dauerrechnung.
void TestWorldMapWrap::test_a_position_inside_the_map_is_untouched() {
    for (Vector2i position : array_of<Vector2i>({Vector2i(0, 5), Vector2i(155, 150), Vector2i(64, 89)})) {
        assert_eq(WorldMapWrapService::wrap(position), position);
    }
}

// --- Die Kartendaten belegen dieselbe Grenze ---

// Die fuenf Randzeilen oben und unten sind exakte Kopien der
// gegenueberliegenden Seite. Genau deshalb ist der Umschlag nahtlos: das
// Feld, das der Spieler beim Schritt ueber die Kante zu betreten glaubt, IST
// das Feld, auf dem er landet.
void TestWorldMapWrap::test_the_padding_rows_are_copies_of_the_opposite_edge() {
    Ref<MapData> map_data = _world_map();
    for (Int offset = 0; offset < 5; ++offset) {
        Int padding_row = offset;
        Int mirrored_row = WorldMapWrapService::LAST_ROW - 4 + offset;
        for (Int x = 0; x < WorldMapWrapService::COLUMN_COUNT; x += 17) {
            [&] {
                const Int part1 = map_data->get_tile_id(Vector2i(x, padding_row));
                const Int part2 = map_data->get_tile_id(Vector2i(x, mirrored_row));
                const String part3 = "Randzeile %d muss Zeile %d spiegeln (x=%d)"_s % array({padding_row, mirrored_row, x});
                return assert_eq(part1, part2, part3);
            }();
        }
    }
}

void TestWorldMapWrap::test_the_map_is_exactly_as_wide_as_the_wrap_expects() {
    Ref<MapData> map_data = _world_map();
    assert_eq(map_data->width, WorldMapWrapService::COLUMN_COUNT);
    assert_true(map_data->height > WorldMapWrapService::LAST_ROW, "die Karte muss das Band 5-150 ganz enthalten"_s);
}

// --- Die Bewegung selbst ---

// Vor der Korrektur fiel ein Schritt ueber den Rand einfach aus
// ("out_of_bounds"); im Original gibt es diesen Ausgang gar nicht.
void TestWorldMapWrap::test_a_step_over_the_northern_edge_lands_in_the_south() {
    Ref<WorldPlayer> player = _player(Vector2i(64, WorldMapWrapService::FIRST_ROW));
    assert_eq(player->try_move(Vector2i::UP), WorldPlayer::RESULT_MOVED);
    assert_eq(player->map_position, Vector2i(64, WorldMapWrapService::LAST_ROW));
}

void TestWorldMapWrap::test_a_step_over_the_southern_edge_lands_in_the_north() {
    Ref<WorldPlayer> player = _player(Vector2i(64, WorldMapWrapService::LAST_ROW));
    assert_eq(player->try_move(Vector2i::DOWN), WorldPlayer::RESULT_MOVED);
    assert_eq(player->map_position, Vector2i(64, WorldMapWrapService::FIRST_ROW));
}

void TestWorldMapWrap::test_a_step_over_the_western_edge_lands_in_the_east() {
    Ref<WorldPlayer> player = _player(Vector2i(0, 80));
    assert_eq(player->try_move(Vector2i::LEFT), WorldPlayer::RESULT_MOVED);
    assert_eq(player->map_position, Vector2i(WorldMapWrapService::COLUMN_COUNT - 1, 80));
}

void TestWorldMapWrap::test_a_step_over_the_eastern_edge_lands_in_the_west() {
    Ref<WorldPlayer> player = _player(Vector2i(WorldMapWrapService::COLUMN_COUNT - 1, 80));
    assert_eq(player->try_move(Vector2i::RIGHT), WorldPlayer::RESULT_MOVED);
    assert_eq(player->map_position, Vector2i(0, 80));
}

// Der Umschlag ersetzt die Gelaendepruefung NICHT: was auf dem Zielfeld
// liegt, entscheidet weiterhin. Zu Fuss ueber Wasser geht auch am Rand nicht.
void TestWorldMapWrap::test_the_wrap_does_not_override_the_terrain_rule() {
    Ref<MapData> map_data = _world_map();
    Vector2i target = Vector2i(0, 80);
    Vector2i origin = Vector2i(WorldMapWrapService::COLUMN_COUNT - 1, 80);
    Int target_tile = map_data->get_tile_id(target);
    if (!WorldTileTypes::is_access_blocked(target_tile, WorldTileTypes::TravelMode::FOOT)) {
        // Kein gesperrtes Feld an dieser Kante -- dann prueft dieser Test
        // nichts und darf auch nichts behaupten.
        return;
    }
    Ref<WorldPlayer> player = _player(origin, WorldTileTypes::TravelMode::FOOT);
    assert_eq(player->try_move(Vector2i::RIGHT), WorldPlayer::RESULT_BLOCKED);
    assert_eq(player->map_position, origin, "geblockt heisst stehenbleiben"_s);
}

// Es gibt keinen Ausgang "out_of_bounds" mehr auf der Weltkarte -- an jeder
// der vier Kanten landet der Schritt irgendwo.
void TestWorldMapWrap::test_no_edge_reports_out_of_bounds_any_more() {
    Dictionary edges = dict(
        {{Vector2i(64, WorldMapWrapService::FIRST_ROW), Vector2i::UP},
         {Vector2i(64, WorldMapWrapService::LAST_ROW), Vector2i::DOWN},
         {Vector2i(0, 80), Vector2i::LEFT},
         {Vector2i(WorldMapWrapService::COLUMN_COUNT - 1, 80), Vector2i::RIGHT}});
    for (Vector2i start : each<Vector2i>(edges.keys())) {
        Ref<WorldPlayer> player = _player(start);
        assert_true(
            player->try_move(edges[start].to<Vector2i>()) != WorldPlayer::RESULT_OUT_OF_BOUNDS,
            "Kante %s meldet noch out_of_bounds"_s % start);
    }
}

// --- Die Kartengroesse muss die Literale des Originals ergeben ---

// `wrap_for_map()` rechnet den Umschlag aus der tatsaechlichen Kartengroesse
// aus, statt die Konstanten anzunehmen. Fuer die echte Weltkarte muss dabei
// Zeile fuer Zeile das herauskommen, was die vier Assemblatzeilen setzen --
// sonst waere die Ableitung nur zufaellig richtig.
void TestWorldMapWrap::test_the_derived_wrap_matches_the_original_literals() {
    Ref<MapData> map_data = _world_map();
    assert_eq(WorldMapWrapService::wrap_for_map(Vector2i(40, 4), map_data), Vector2i(40, 150));
    assert_eq(WorldMapWrapService::wrap_for_map(Vector2i(40, 151), map_data), Vector2i(40, 5));
    assert_eq(WorldMapWrapService::wrap_for_map(Vector2i(-1, 80), map_data), Vector2i(155, 80));
    assert_eq(WorldMapWrapService::wrap_for_map(Vector2i(156, 80), map_data), Vector2i(0, 80));
}

// Eine Karte, die zu klein fuer den Fuenfzeilenrand ist, schlaegt gar nicht
// um. Sonst landete ein 3x3-Testraster auf Zeile 147.
void TestWorldMapWrap::test_a_map_too_small_for_the_padding_does_not_wrap() {
    TypedArray<PackedInt32Array> rows;
    for (Int _y = 0; _y < 3; ++_y) {
        rows.append(PackedInt32Array::of({3, 3, 3}));
    }
    Ref<MapData> tiny = make<MapData>(3, 3, rows);
    assert_eq(WorldMapWrapService::wrap_for_map(Vector2i(-1, -1), tiny), Vector2i(-1, -1));
    assert_eq(WorldMapWrapService::wrap_for_map(Vector2i(3, 3), tiny), Vector2i(3, 3));
}

static const ClassBinder<TestWorldMapWrap> binder_TestWorldMapWrap(
    "TestWorldMapWrap", "res://tests/test_world_map_wrap.gd", [](ClassInfo& c) {
        c.test("test_north_wraps_row_four_to_one_hundred_fifty", &TestWorldMapWrap::test_north_wraps_row_four_to_one_hundred_fifty);
        c.test("test_south_wraps_row_one_hundred_fiftyone_to_five", &TestWorldMapWrap::test_south_wraps_row_one_hundred_fiftyone_to_five);
        c.test(
            "test_west_wraps_column_minus_one_to_one_hundred_fiftyfive",
            &TestWorldMapWrap::test_west_wraps_column_minus_one_to_one_hundred_fiftyfive);
        c.test(
            "test_east_wraps_column_one_hundred_fiftysix_to_zero", &TestWorldMapWrap::test_east_wraps_column_one_hundred_fiftysix_to_zero);
        c.test("test_a_position_inside_the_map_is_untouched", &TestWorldMapWrap::test_a_position_inside_the_map_is_untouched);
        c.test(
            "test_the_padding_rows_are_copies_of_the_opposite_edge",
            &TestWorldMapWrap::test_the_padding_rows_are_copies_of_the_opposite_edge);
        c.test(
            "test_the_map_is_exactly_as_wide_as_the_wrap_expects", &TestWorldMapWrap::test_the_map_is_exactly_as_wide_as_the_wrap_expects);
        c.test(
            "test_a_step_over_the_northern_edge_lands_in_the_south",
            &TestWorldMapWrap::test_a_step_over_the_northern_edge_lands_in_the_south);
        c.test(
            "test_a_step_over_the_southern_edge_lands_in_the_north",
            &TestWorldMapWrap::test_a_step_over_the_southern_edge_lands_in_the_north);
        c.test(
            "test_a_step_over_the_western_edge_lands_in_the_east", &TestWorldMapWrap::test_a_step_over_the_western_edge_lands_in_the_east);
        c.test(
            "test_a_step_over_the_eastern_edge_lands_in_the_west", &TestWorldMapWrap::test_a_step_over_the_eastern_edge_lands_in_the_west);
        c.test("test_the_wrap_does_not_override_the_terrain_rule", &TestWorldMapWrap::test_the_wrap_does_not_override_the_terrain_rule);
        c.test("test_no_edge_reports_out_of_bounds_any_more", &TestWorldMapWrap::test_no_edge_reports_out_of_bounds_any_more);
        c.test(
            "test_the_derived_wrap_matches_the_original_literals", &TestWorldMapWrap::test_the_derived_wrap_matches_the_original_literals);
        c.test("test_a_map_too_small_for_the_padding_does_not_wrap", &TestWorldMapWrap::test_a_map_too_small_for_the_padding_does_not_wrap);
    });

}  // namespace ddd
