// Uebersetzt aus tests/test_city_walkability.gd
#include "tests/suite.h"

#include "game/cities/city_map_data.h"
#include "game/cities/city_map_loader.h"

namespace ddd {

// Die Bewegungsbedingung der Ortstreiber (Z. 210/220/230/234), siehe
// docs/tablet_quest_analysis.md Abschnitt 8.
//
// Die Regel ist weder ueber alle Staedte gleich noch ueber alle
// Richtungen -- genau daran ist die erste Fassung der Analyse
// gescheitert.
class TestCityWalkability : public McpTestSuite {
    DDD_CLASS(TestCityWalkability, McpTestSuite)
public:
    static const TypedArray<String>& CITIES();
    // Z. 210/220/230: blockiert bei J<3, J=5, J=9, J>11.
    static const TypedArray<Int>& BASE_WALKABLE();
    // Nur twne: `...AND J<>119 AND J<>120` -- die Hafenstege.
    static const TypedArray<Int>& WORTHAL_EXTRA();
    // Nur twni/twnj: Z. 234 (OSTEN) traegt zusaetzlich `ORJ=6`.
    static const TypedArray<String>& EAST_BLOCKED_CITIES();

    String suite_name() override;
    Ref<CityMapData> _load(String city);
    void test_walkable_values_match_each_driver();
    void test_only_thorwal_allows_the_piers();
    void test_east_exception_is_declared_where_the_driver_has_it();
    void test_east_exception_stays_without_effect_but_for_a_new_reason();
    void test_direction_is_honoured();
    void test_catalog_file_matches_the_map_data();
};

String TestCityWalkability::suite_name() {
    return "city_walkability"_s;
}

const TypedArray<String>& TestCityWalkability::CITIES() {
    static const TypedArray<String> value =
        array_of<String>({"trisdic"_s, "worthal"_s, "gaht"_s, "ackbah"_s, "damraskan"_s, "muspel"_s, "mubrak"_s});
    return value;
}

const TypedArray<Int>& TestCityWalkability::BASE_WALKABLE() {
    static const TypedArray<Int> value = array_of<Int>({3, 4, 6, 7, 8, 10, 11});
    return value;
}

const TypedArray<Int>& TestCityWalkability::WORTHAL_EXTRA() {
    static const TypedArray<Int> value = array_of<Int>({119, 120});
    return value;
}

const TypedArray<String>& TestCityWalkability::EAST_BLOCKED_CITIES() {
    static const TypedArray<String> value = array_of<String>({"muspel"_s, "mubrak"_s});
    return value;
}

Ref<CityMapData> TestCityWalkability::_load(String city) {
    Ref<CityMapLoader> loader = make<CityMapLoader>();
    Ref<CityMapData> data = loader->load_city(city);
    assert_true(data != nullptr, loader->last_error);
    return data;
}

void TestCityWalkability::test_walkable_values_match_each_driver() {
    for (String city : CITIES()) {
        Ref<CityMapData> data = _load(city);
        TypedArray<Int> expected = BASE_WALKABLE().duplicate();
        if (city == "worthal"_s) {
            expected.append_array(WORTHAL_EXTRA());
        }
        TypedArray<Int> actual;
        for (Int value : data->walkable_tile_values) {
            actual.append(value);
        }
        actual.sort();
        expected.sort();
        assert_eq(actual, expected, "Begehbarkeit %s"_s % city);
    }
}

void TestCityWalkability::test_only_thorwal_allows_the_piers() {
    // 119/120 sind eine Thorwaler Besonderheit -- live bestaetigt: in
    // Trisdic blieb die Bewegung auf einem 119-Feld stehen.
    for (String city : CITIES()) {
        Ref<CityMapData> data = _load(city);
        bool allows = data->walkable_tile_values.has(119);
        assert_eq(allows, city == "worthal"_s, "Stege in %s"_s % city);
    }
}

void TestCityWalkability::test_east_exception_is_declared_where_the_driver_has_it() {
    for (String city : CITIES()) {
        Ref<CityMapData> data = _load(city);
        bool has = data->east_blocked_tile_values.has(6);
        assert_eq(has, EAST_BLOCKED_CITIES().has(city), "Ost-Ausnahme (Z. 234 ORJ=6) in %s"_s % city);
    }
}

// Die Ausnahme bleibt im Ergebnis wirkungslos -- aber nicht mehr aus dem
// Grund, den eine frühere Fassung dieses Tests angab.
//
// Damals hiess es: in Muspel und Mubrak liege gar kein Tile 6 auf der
// Karte. Fuer Mubrak stimmt das weiterhin. Muspel dagegen **hat** eines,
// seit die Kartenkorrekturen der Ortstreiber nachgezogen sind: `twni` Z. 5
// (`POKE7097,6`) setzt (8|27) auf Tile 6. Es steht nur nicht in
// ddd.mapi.prg, weshalb es beim ersten Hinsehen fehlte.
//
// Wirkungslos ist die Ausnahme dort trotzdem, weil auf demselben Feld das
// Zwergenmaedchen steht (Tile 6 ist in Muspel eine NPC-Rolle) -- der NPC
// sperrt das Feld ohnehin aus jeder Richtung.
void TestCityWalkability::test_east_exception_stays_without_effect_but_for_a_new_reason() {
    Ref<CityMapData> mubrak = _load("mubrak"_s);
    Int mubrak_hits = 0;
    for (Int y = 0, y_end = mubrak->height; y < y_end; ++y) {
        for (Int x = 0, x_end = mubrak->width; x < x_end; ++x) {
            if (mubrak->get_tile(Vector2i(x, y)) == 6) {
                mubrak_hits += 1;
            }
        }
    }
    assert_eq(mubrak_hits, 0, "Mubrak hat weiterhin kein Tile 6"_s);
    Ref<CityMapData> muspel = _load("muspel"_s);
    TypedArray<Vector2i> muspel_cells;
    for (Int y = 0, y_end = muspel->height; y < y_end; ++y) {
        for (Int x = 0, x_end = muspel->width; x < x_end; ++x) {
            if (muspel->get_tile(Vector2i(x, y)) == 6) {
                muspel_cells.append(Vector2i(x, y));
            }
        }
    }
    assert_eq(muspel_cells, array_of<Vector2i>({Vector2i(8, 27)}), "Muspels einziges Tile 6 stammt aus twni Z. 5"_s);
    // Der NPC sperrt das Feld unabhaengig von der Richtung -- die
    // Ost-Ausnahme kommt gar nicht erst zum Tragen.
    assert_false(muspel->get_npc_at(Vector2i(8, 27)).is_empty());
    for (Vector2i direction : array_of<Vector2i>({Vector2i::RIGHT, Vector2i::LEFT, Vector2i::UP, Vector2i::DOWN})) {
        assert_false(muspel->is_walkable(Vector2i(8, 27), direction));
    }
    // In Trisdic gibt es Tile 6 mehrfach -- dort fehlt die Ausnahme aber.
    Ref<CityMapData> trisdic = _load("trisdic"_s);
    assert_true(trisdic->get_tile(Vector2i(17, 14)) == 6);
    assert_false(trisdic->east_blocked_tile_values.has(6));
}

// Die Richtung erreicht is_walkable() tatsaechlich.
void TestCityWalkability::test_direction_is_honoured() {
    Ref<CityMapData> data = _load("mubrak"_s);
    // Kuenstlich, weil die echte Karte kein Tile 6 hat (siehe oben):
    // ein begehbares Feld auf 6 setzen und beide Richtungen pruefen.
    Vector2i probe = Vector2i(-1, -1);
    for (Int y = 0, y_end = data->height; y < y_end; ++y) {
        for (Int x = 0, x_end = data->width; x < x_end; ++x) {
            Vector2i pos = Vector2i(x, y);
            if (data->get_collision(pos) == "walkable"_s && data->get_npc_at(pos).is_empty()) {
                probe = pos;
                break;
            }
        }
        if (probe.x >= 0) {
            break;
        }
    }
    assert_true(probe.x >= 0, "kein freies Feld gefunden"_s);
    data->tiles[probe.y].set(probe.x, 6);
    assert_false(data->is_walkable(probe, Vector2i::RIGHT), "von Westen her gesperrt (Z. 234)"_s);
    assert_true(data->is_walkable(probe, Vector2i::LEFT), "aus anderen Richtungen frei"_s);
    assert_true(data->is_walkable(probe, Vector2i::UP));
    assert_true(data->is_walkable(probe, Vector2i::DOWN));
    // Ohne Richtungsangabe bleibt es bei der richtungslosen Pruefung.
    assert_true(data->is_walkable(probe));
}

void TestCityWalkability::test_catalog_file_matches_the_map_data() {
    // data/cities/city_tile_catalog.json wird von keinem Skript gelesen,
    // fuehrte aber lange die alten, zu engen Listen -- als Dokument darf
    // es nicht in die Irre fuehren.
    Ref<FileAccess> file = FileAccess::open("res://data/cities/city_tile_catalog.json"_s, FileAccess::READ);
    assert_true(file != nullptr);
    Variant parsed = JSON::parse_string(file->get_as_text());
    file->close();
    Dictionary walkable = parsed.to<Dictionary>().get("walkable_by_city"_s, Dictionary()).to<Dictionary>();
    Dictionary east = parsed.to<Dictionary>().get("east_blocked_by_city"_s, Dictionary()).to<Dictionary>();
    for (String city : CITIES()) {
        Ref<CityMapData> data = _load(city);
        Array declared = walkable.get(city, Array()).to<Array>();
        TypedArray<Int> actual;
        for (Int value : data->walkable_tile_values) {
            actual.append(value);
        }
        actual.sort();
        TypedArray<Int> declared_ints;
        for (Variant value : declared) {
            declared_ints.append(to_int(value));
        }
        declared_ints.sort();
        assert_eq(declared_ints, actual, "Katalog %s"_s % city);
        assert_eq(east.get(city, Array()).to<Array>().size(), data->east_blocked_tile_values.size(), "Ost-Ausnahme im Katalog %s"_s % city);
    }
}

static const ClassBinder<TestCityWalkability> binder_TestCityWalkability(
    "TestCityWalkability", "res://tests/test_city_walkability.gd", [](ClassInfo& c) {
        c.test("test_walkable_values_match_each_driver", &TestCityWalkability::test_walkable_values_match_each_driver);
        c.test("test_only_thorwal_allows_the_piers", &TestCityWalkability::test_only_thorwal_allows_the_piers);
        c.test(
            "test_east_exception_is_declared_where_the_driver_has_it",
            &TestCityWalkability::test_east_exception_is_declared_where_the_driver_has_it);
        c.test(
            "test_east_exception_stays_without_effect_but_for_a_new_reason",
            &TestCityWalkability::test_east_exception_stays_without_effect_but_for_a_new_reason);
        c.test("test_direction_is_honoured", &TestCityWalkability::test_direction_is_honoured);
        c.test("test_catalog_file_matches_the_map_data", &TestCityWalkability::test_catalog_file_matches_the_map_data);
    });

}  // namespace ddd
