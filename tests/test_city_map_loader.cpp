// Uebersetzt aus tests/test_city_map_loader.gd
#include "tests/suite.h"

#include "game/cities/city_map_data.h"
#include "game/cities/city_map_loader.h"

namespace ddd {

class TestCityMapLoader : public McpTestSuite {
    DDD_CLASS(TestCityMapLoader, McpTestSuite)
public:
    String suite_name() override;
    void test_loads_all_seven_city_maps_plus_castle();
    void test_world_positions_and_area_ids_match_verified_coordinates();
    void test_trisdic_contains_existing_merchants_at_original_map_positions();
    void test_castle_contains_casiodorus_rex();
    void test_invalid_city_returns_error();
    void test_the_wizard_greeting_uses_the_corrected_spelling();
    void test_every_walkable_field_of_the_exit_row_is_an_exit();
    void test_the_row_above_the_exit_is_not_an_exit();
    void test_the_stable_exit_stays_column_exact();
};

String TestCityMapLoader::suite_name() {
    return "city_map_loader"_s;
}

void TestCityMapLoader::test_loads_all_seven_city_maps_plus_castle() {
    Array ids = array({"trisdic"_s, "worthal"_s, "gaht"_s, "ackbah"_s, "damraskan"_s, "muspel"_s, "mubrak"_s, "castle"_s});
    Ref<CityMapLoader> loader = make<CityMapLoader>();
    for (Variant city_id : ids) {
        Ref<CityMapData> data = loader->load_city(city_id.to<String>());
        assert_true(data != nullptr, "%s konnte nicht geladen werden: %s"_s % array({city_id, loader->last_error}));
        assert_eq(data->width, 35);
        assert_eq(data->height, 43);
        assert_eq(data->tiles.size(), 43);
        assert_eq(data->tiles[0].size(), 35);
        assert_eq(data->get_entry_position().y, 36);
        assert_true(data->get_entry_position().x >= 0 && data->get_entry_position().x < data->width);
        assert_true(data->is_exit(Vector2i(data->get_entry_position().x, 37)));
    }
}

void TestCityMapLoader::test_world_positions_and_area_ids_match_verified_coordinates() {
    Dictionary expected = dict(
        {{"trisdic"_s, array({3, Vector2i(79, 49)})},
         {"worthal"_s, array({4, Vector2i(45, 36)})},
         {"gaht"_s, array({5, Vector2i(22, 46)})},
         {"ackbah"_s, array({6, Vector2i(28, 113)})},
         {"damraskan"_s, array({7, Vector2i(101, 58)})},
         {"muspel"_s, array({8, Vector2i(105, 25)})},
         {"mubrak"_s, array({9, Vector2i(9, 61)})}});
    Ref<CityMapLoader> loader = make<CityMapLoader>();
    for (Variant city_id : expected.keys()) {
        Ref<CityMapData> data = loader->load_city(city_id.to<String>());
        assert_eq(data->area_id, expected[city_id][0]);
        Dictionary raw = JSON::parse_string(FileAccess::get_file_as_string("res://data/cities/%s.json"_s % city_id)).to<Dictionary>();
        Dictionary pos = raw["world_position"_s].to<Dictionary>();
        assert_eq(Vector2i(to_int(pos["x"_s]), to_int(pos["y"_s])), expected[city_id][1]);
    }
}

void TestCityMapLoader::test_trisdic_contains_existing_merchants_at_original_map_positions() {
    Ref<CityMapData> data = make<CityMapLoader>()->load_city("trisdic"_s);
    Dictionary gundolf = data->get_npc_at(Vector2i(13, 24));
    Dictionary casparius = data->get_npc_at(Vector2i(19, 24));
    assert_eq(to_string(gundolf.get("merchant_id"_s, ""_s)), "trisdic_armorer"_s);
    assert_eq(to_string(gundolf.get("display_name"_s, ""_s)), "Gundolf"_s);
    assert_eq(to_string(casparius.get("merchant_id"_s, ""_s)), "trisdic_weaponsmith"_s);
    assert_eq(to_string(casparius.get("display_name"_s, ""_s)), "Casparius"_s);
}

void TestCityMapLoader::test_castle_contains_casiodorus_rex() {
    Ref<CityMapData> data = make<CityMapLoader>()->load_city("castle"_s);
    assert_true(data != nullptr);
    assert_eq(data->area_id, 2);
    Dictionary king = data->get_npc_at(Vector2i(16, 2));
    assert_eq(to_string(king.get("npc_id"_s, ""_s)), "castle_king_01"_s);
    assert_eq(to_string(king.get("king_id"_s, ""_s)), "casiodorus_rex"_s);
    assert_eq(to_string(king.get("movement_type"_s, ""_s)), "static"_s);
    assert_eq(to_int(king.get("raw_tile"_s, -1)), 51);
    assert_eq(to_int(king.get("sprite_id"_s, -1)), 51);
}

void TestCityMapLoader::test_invalid_city_returns_error() {
    Ref<CityMapLoader> loader = make<CityMapLoader>();
    assert_true(loader->load_city("missing_city"_s) == nullptr);
    assert_true(loader->last_error.contains("nicht gefunden"_s));
}

// Abweichung Nr. 170. Z. 292 der drei Treiber, die die Rolle H=9 als
// Zauberer ansprechen, schreibt in der Referenzauflage "EINEN ZUBERER":
//
//   twnh/twni/twnj 292 IFH=9THENPRINT"EINEN ZUBERER{13}":SYS5681
//   G64            292 IFH=9THENPRINT"EINEN ZAUBERER{13}":SYS5681
//
// Ein reiner Tippfehler, in der spaeteren Auflage behoben -- der
// Musterfall der Projektregel "im Zweifel gilt die G64" (AGENTS.md).
// Beide Ausnahmen greifen nicht: das Handbuch kennt das Wort ueberhaupt
// nur richtig geschrieben, und falsch liegt hier die Referenzauflage.
//
// Das Pruefmass muss sich bewegen koennen: geprueft wird nicht nur, DASS
// "ZAUBERER" dasteht, sondern auch, dass die alte Schreibweise nirgends
// mehr auftaucht -- sonst waere der Test auch mit beiden Zeilen gruen.
void TestCityMapLoader::test_the_wizard_greeting_uses_the_corrected_spelling() {
    for (String city_id : array_of<String>({"damraskan"_s, "muspel"_s, "mubrak"_s})) {
        Ref<CityMapData> data = make<CityMapLoader>()->load_city(city_id);
        assert_true(data != nullptr, "Stadt %s laedt"_s % city_id);
        bool found = false;
        for (Dictionary spawn : data->get_npc_spawns()) {
            Array lines = spawn.get("greeting_lines"_s, Array()).to<Array>();
            for (Variant line : lines) {
                assert_false(
                    to_string(line).contains("ZUBERER"_s), "%s: Z. 292 der Referenzauflage darf nicht mehr durchschlagen"_s % city_id);
                if (to_string(line) == "EINEN ZAUBERER"_s) {
                    found = true;
                }
            }
        }
        assert_true(found, "%s hat die Anrede aus Z. 292"_s % city_id);
    }
}

// --- Abweichung Nr. 273: der Ausgang ist eine ZEILE, keine Stelle ---

// `105 PRINT"{05}@{C7}{9D}";:Z=0:IFY=37GOTO3300`
//
// Die Bedingung ist allein `Y=37`; die Spalte kommt darin nicht vor.
// Zeichengleich in elf Ortstreibern (`twnc`-`twnl`, `twno`, `twnq`) und in
// beiden Auflagen. Bis zum 2026-09-06 verglich `is_exit()` ganze
// (x|y)-Paare, und `exit_positions` traegt je Ort nur ein bis zwei davon --
// in den zwoelf Orten fuehrten 246 begehbare Felder der Zeile 37 ungefragt
// hinaus. Am Geraet gefunden: Ackbah liess sich ueber Spalte 15 verlassen,
// ohne dass die Frage kam.
void TestCityMapLoader::test_every_walkable_field_of_the_exit_row_is_an_exit() {
    Ref<CityMapLoader> loader = make<CityMapLoader>();
    for (String city_id :
         array_of<String>({"trisdic"_s, "worthal"_s, "gaht"_s, "ackbah"_s, "damraskan"_s, "muspel"_s, "mubrak"_s, "castle"_s})) {
        Ref<CityMapData> data = loader->load_city(city_id);
        assert_true(data != nullptr, "%s fehlt: %s"_s % array({city_id, loader->last_error}));
        if (data == nullptr) {
            continue;
        }
        Int exit_row = to_int(data->exit_positions[0].get("y"_s, -1));
        assert_eq(exit_row, 37, "%s: die Ausgangszeile des Originals ist 37"_s % city_id);
        Int walkable = 0;
        for (Int x = 0, x_end = data->width; x < x_end; ++x) {
            if (!data->walkable_tile_values.has(data->tiles[exit_row][x])) {
                continue;
            }
            walkable += 1;
            assert_true(
                data->is_exit(Vector2i(x, exit_row)),
                "%s: (%d|%d) liegt in der Ausgangszeile und muss fragen (Z. 105)"_s % array({city_id, x, exit_row}));
        }
        // Wachposten: eine Stadt ohne begehbares Ausgangsfeld wuerde die
        // Schleife oben leer durchlaufen und den Test grundlos gruen machen.
        assert_true(walkable > 1, "%s: die Ausgangszeile hat nur %d begehbare Felder -- Messung wertlos"_s % array({city_id, walkable}));
    }
}

// Bewegliches Gegenstueck: die Zeile DARUEBER ist kein Ausgang. Ohne das
// waere der Test oben auch dann gruen, wenn `is_exit()` schlicht `true`
// zurueckgaebe.
void TestCityMapLoader::test_the_row_above_the_exit_is_not_an_exit() {
    Ref<CityMapLoader> loader = make<CityMapLoader>();
    for (String city_id : array_of<String>({"trisdic"_s, "ackbah"_s, "worthal"_s})) {
        Ref<CityMapData> data = loader->load_city(city_id);
        if (data == nullptr) {
            continue;
        }
        for (Int x = 0, x_end = data->width; x < x_end; ++x) {
            assert_false(data->is_exit(Vector2i(x, 36)), "%s: (%d|36) ist die Torzeile, nicht der Ausgang"_s % array({city_id, x}));
            assert_false(data->is_exit(Vector2i(x, 30)), "%s: (%d|30) liegt mitten in der Stadt"_s % array({city_id, x}));
        }
    }
}

// Der zweite Ausgang bleibt punktgenau: `twng` Z. 6015
// (`IFX=29THENPOKE49157,2`) und `twnf` Z. 6015 (`IFX=6THENPOKE49157,3`)
// haengen an der SPALTE. Nur dort wechselt die Fortbewegungsart -- die
// uebrigen Felder derselben Zeile fuehren zu Fuss hinaus.
void TestCityMapLoader::test_the_stable_exit_stays_column_exact() {
    Ref<CityMapLoader> loader = make<CityMapLoader>();
    Ref<CityMapData> ackbah = loader->load_city("ackbah"_s);
    assert_true(ackbah != nullptr);
    if (ackbah != nullptr) {
        assert_eq(ackbah->get_exit_travel_mode(Vector2i(29, 37)), 2, "twng Z. 6015"_s);
        assert_eq(ackbah->get_exit_travel_mode(Vector2i(16, 37)), 0, "das Stadttor bleibt zu Fuss"_s);
        assert_eq(ackbah->get_exit_travel_mode(Vector2i(15, 37)), 0, "und jedes andere Feld auch"_s);
        // ... obwohl alle drei Ausgaenge sind.
        assert_true(ackbah->is_exit(Vector2i(15, 37)));
    }
    Ref<CityMapData> gaht = loader->load_city("gaht"_s);
    if (gaht != nullptr) {
        assert_eq(gaht->get_exit_travel_mode(Vector2i(6, 37)), 3, "twnf Z. 6015"_s);
        assert_eq(gaht->get_exit_travel_mode(Vector2i(17, 37)), 0);
    }
}

static const ClassBinder<TestCityMapLoader> binder_TestCityMapLoader(
    "TestCityMapLoader", "res://tests/test_city_map_loader.gd", [](ClassInfo& c) {
        c.test("test_loads_all_seven_city_maps_plus_castle", &TestCityMapLoader::test_loads_all_seven_city_maps_plus_castle);
        c.test(
            "test_world_positions_and_area_ids_match_verified_coordinates",
            &TestCityMapLoader::test_world_positions_and_area_ids_match_verified_coordinates);
        c.test(
            "test_trisdic_contains_existing_merchants_at_original_map_positions",
            &TestCityMapLoader::test_trisdic_contains_existing_merchants_at_original_map_positions);
        c.test("test_castle_contains_casiodorus_rex", &TestCityMapLoader::test_castle_contains_casiodorus_rex);
        c.test("test_invalid_city_returns_error", &TestCityMapLoader::test_invalid_city_returns_error);
        c.test(
            "test_the_wizard_greeting_uses_the_corrected_spelling",
            &TestCityMapLoader::test_the_wizard_greeting_uses_the_corrected_spelling);
        c.test(
            "test_every_walkable_field_of_the_exit_row_is_an_exit",
            &TestCityMapLoader::test_every_walkable_field_of_the_exit_row_is_an_exit);
        c.test("test_the_row_above_the_exit_is_not_an_exit", &TestCityMapLoader::test_the_row_above_the_exit_is_not_an_exit);
        c.test("test_the_stable_exit_stays_column_exact", &TestCityMapLoader::test_the_stable_exit_stays_column_exact);
    });

}  // namespace ddd
