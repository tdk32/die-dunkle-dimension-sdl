// Uebersetzt aus tests/test_city_map_cell_overrides.gd
#include "tests/suite.h"

#include "game/cities/city_map_data.h"
#include "game/cities/city_map_loader.h"

namespace ddd {

// Die Kartenkorrekturen der Ortstreiber: fuenf der acht Treiber schreiben
// beim Laden einzelne Felder des Kartenpuffers um (Basis 6144 = `$1800`,
// Offset `y*35 + x`). `ddd.map*.prg` allein ist damit **nicht** der Zustand,
// den der Spieler sieht.
//
// Drei der sechs POKEs der Referenzauflage verschieben NPCs -- in Gaht
// tauschen Druide und Zauberer die Plaetze, was fuer die Tafel-Quest den
// Unterschied macht (der Druide nennt die Reihenfolge, der Zauberer den
// Fundort).
//
// Acht weitere kommen aus der G64 (Abweichung Nr. 171): sie malen den
// Stadtnamen in Zeile 31 neu, aus THORWAL wird WORTHAL und aus MADRASKAN
// DAMRASKAN. Zeichensatz und Kartendatei sind zwischen beiden Auflagen
// byteidentisch -- die Aenderung steckt allein in diesen POKEs.
//
// Siehe tools/extract_city_maps.py::MAP_CELL_OVERRIDES und
// docs/city_map_cell_overrides.md.
class TestCityMapCellOverrides : public McpTestSuite {
    DDD_CLASS(TestCityMapCellOverrides, McpTestSuite)
public:
    // Stadt -> [Adresse, x, y, alter Wert, neuer Wert, Belegzeile]
    static const Dictionary& EXPECTED();
    // Diese drei Treiber korrigieren ihre Karte nicht.
    static const TypedArray<String>& WITHOUT_OVERRIDES();
    static constexpr Int MAP_BUFFER_BASE = 6144;
    static constexpr Int MAP_WIDTH = 35;
    // Abweichung Nr. 171: der Stadtname steht als Kachelschrift auf der Karte,
    // und die G64 schreibt ihn um. Das bewegliche Pruefmass ist die
    // Buchstabenfolge selbst -- ein Test nur auf "acht POKEs angekommen" waere
    // auch dann gruen, wenn sie das falsche Wort ergaeben.
    static const Dictionary& BANNERS();

    String suite_name() override;
    Dictionary _raw(String city_id);
    void test_addresses_resolve_to_the_documented_cells();
    void test_every_override_is_applied_to_the_map();
    void test_records_document_where_the_values_come_from();
    void test_cities_without_overrides_stay_empty();
    void test_gaht_druid_and_wizard_swap_places();
    void test_damraskan_gains_a_waitress();
    void test_muspel_gains_a_dwarf_girl_on_walkable_ground();
    void test_purely_cosmetic_overrides_keep_their_collision();
    Vector2i _npc_position(Ref<CityMapData> data, String npc_id);
    void test_the_city_name_on_the_map_reads_the_later_spelling();
    void test_the_earlier_spelling_is_gone_from_the_map();
};

String TestCityMapCellOverrides::suite_name() {
    return "city_map_cell_overrides"_s;
}

const Dictionary& TestCityMapCellOverrides::EXPECTED() {
    static const Dictionary value = dict(
        {{"trisdic"_s, array_of<Array>({array({6241, 27, 2, 12, 113, "ddd.twnd.prg Z. 3"_s})})},
         {"worthal"_s,
          array_of<Array>(
              {array({6794, 20, 18, 8, 3, "ddd.twne.prg Z. 1"_s}),  // THORWAL -> WORTHAL, Zeile 31, Spalten 14-20. Spalte 19 (Adresse
                                                                    // 7248) bleibt stehen: das A steht in beiden Schreibweisen an
                                                                    // derselben Stelle.

               array({7243, 14, 31, 51, 90, "ddd.twne.prg Z. 4 (G64)"_s}), array({7244, 15, 31, 100, 98, "ddd.twne.prg Z. 4 (G64)"_s}),
               array({7245, 16, 31, 98, 99, "ddd.twne.prg Z. 4 (G64)"_s}), array({7246, 17, 31, 99, 101, "ddd.twne.prg Z. 4 (G64)"_s}),
               array({7247, 18, 31, 90, 100, "ddd.twne.prg Z. 4 (G64)"_s}), array({7249, 20, 31, 34, 94, "ddd.twne.prg Z. 4 (G64)"_s})})},
         {"gaht"_s,
          array_of<Array>({array({6216, 2, 2, 28, 18, "ddd.twnf.prg Z. 5"_s}), array({6626, 27, 13, 18, 28, "ddd.twnf.prg Z. 5"_s})})},
         {"damraskan"_s,
          array_of<Array>(
              {array({6729, 25, 16, 16, 30, "ddd.twnh.prg Z. 3"_s}),  // MADRASKAN -> DAMRASKAN: nur M (Kachel 115) und D (Kachel 86)
                                                                      // tauschen die Plaetze, die uebrigen sieben Buchstaben bleiben.

               array({7242, 13, 31, 115, 86, "ddd.twnh.prg Z. 3 (G64)"_s}), array({7244, 15, 31, 86, 115, "ddd.twnh.prg Z. 3 (G64)"_s})})},
         {"muspel"_s, array_of<Array>({array({7097, 8, 27, 16, 6, "ddd.twni.prg Z. 5"_s})})}});
    return value;
}

const TypedArray<String>& TestCityMapCellOverrides::WITHOUT_OVERRIDES() {
    static const TypedArray<String> value = array_of<String>({"ackbah"_s, "mubrak"_s, "castle"_s});
    return value;
}

Dictionary TestCityMapCellOverrides::_raw(String city_id) {
    Ref<FileAccess> file = FileAccess::open("res://data/cities/%s.json"_s % city_id, FileAccess::READ);
    assert_true(file != nullptr, "Stadtdatei fehlt: %s"_s % city_id);
    Variant parsed = JSON::parse_string(file->get_as_text());
    file->close();
    return parsed.to<Dictionary>();
}

// --- Die Adressrechnung ---

void TestCityMapCellOverrides::test_addresses_resolve_to_the_documented_cells() {
    for (String city : each<String>(EXPECTED().keys())) {
        for (Array entry : EXPECTED()[city].to<TypedArray<Array>>()) {
            Int address = entry[0].to<Int>();
            Int offset = address - MAP_BUFFER_BASE;
            assert_eq(imod(offset, MAP_WIDTH), to_int(entry[1]), "x aus %d"_s % address);
            assert_eq(idiv(offset, MAP_WIDTH), to_int(entry[2]), "y aus %d"_s % address);
        }
    }
}

// --- Die Karte traegt die Korrekturen ---

void TestCityMapCellOverrides::test_every_override_is_applied_to_the_map() {
    Ref<CityMapLoader> loader = make<CityMapLoader>();
    for (String city : each<String>(EXPECTED().keys())) {
        Ref<CityMapData> data = loader->load_city(city);
        assert_true(data != nullptr, "Karte fehlt: %s"_s % city);
        for (Array entry : EXPECTED()[city].to<TypedArray<Array>>()) {
            Vector2i position = Vector2i(to_int(entry[1]), to_int(entry[2]));
            assert_eq(data->get_tile(position), to_int(entry[4]), "%s %s traegt den korrigierten Wert nicht"_s % array({city, position}));
        }
    }
}

void TestCityMapCellOverrides::test_records_document_where_the_values_come_from() {
    for (String city : each<String>(EXPECTED().keys())) {
        Array records = _raw(city).get("map_cell_overrides"_s, Array()).to<Array>();
        assert_eq(records.size(), EXPECTED()[city].to<TypedArray<Array>>().size(), "Anzahl in %s"_s % city);
        for (Int index = 0, index_end = records.size(); index < index_end; ++index) {
            Dictionary record = records[index].to<Dictionary>();
            Array entry = EXPECTED()[city].to<TypedArray<Array>>()[index];
            assert_eq(to_int(record.get("address"_s, -1)), to_int(entry[0]));
            Dictionary position = record.get("local_position"_s, Dictionary()).to<Dictionary>();
            assert_eq(to_int(position.get("x"_s, -1)), to_int(entry[1]));
            assert_eq(to_int(position.get("y"_s, -1)), to_int(entry[2]));
            assert_eq(to_int(record.get("previous_tile"_s, -1)), to_int(entry[3]), "der Wert aus ddd.map%s.prg"_s % city);
            assert_eq(to_int(record.get("tile"_s, -1)), to_int(entry[4]));
            assert_eq(to_string(record.get("source_reference"_s, ""_s)), to_string(entry[5]));
        }
    }
}

void TestCityMapCellOverrides::test_cities_without_overrides_stay_empty() {
    for (String city : WITHOUT_OVERRIDES()) {
        Dictionary raw = _raw(city);
        assert_true(raw.has("map_cell_overrides"_s), "%s fuehrt das Feld nicht"_s % city);
        assert_eq(raw["map_cell_overrides"_s].to<Array>().size(), 0, "%s hat keine POKEs"_s % city);
    }
}

// --- Was die Korrekturen bewirken ---

void TestCityMapCellOverrides::test_gaht_druid_and_wizard_swap_places() {
    // twnf Z. 5 macht aus dem Druiden-Tile 28 auf (2|2) ein Zauberer-Tile 18
    // und umgekehrt auf (27|13). Wer die rohe Karte nimmt, spricht in Gaht
    // beide mit vertauschten Rollen an -- und bekommt bei TAFE die falsche
    // Auskunft.
    Ref<CityMapLoader> loader = make<CityMapLoader>();
    Ref<CityMapData> data = loader->load_city("gaht"_s);
    assert_eq(data->get_tile(Vector2i(2, 2)), 18, "(2|2) ist der Zauberer"_s);
    assert_eq(data->get_tile(Vector2i(27, 13)), 28, "(27|13) ist der Druide"_s);
    assert_eq(_npc_position(data, "gaht_wizard_01"_s), Vector2i(2, 2));
    assert_eq(_npc_position(data, "gaht_druid_01"_s), Vector2i(27, 13));
}

void TestCityMapCellOverrides::test_damraskan_gains_a_waitress() {
    // twnh Z. 3: aus Tile 16 wird Tile 30 (H=15, Z. 815 "KELLNERIN").
    Ref<CityMapData> data = make<CityMapLoader>()->load_city("damraskan"_s);
    assert_eq(data->get_tile(Vector2i(25, 16)), 30);
    assert_eq(_npc_position(data, "damraskan_waitress_01"_s), Vector2i(25, 16));
}

void TestCityMapCellOverrides::test_muspel_gains_a_dwarf_girl_on_walkable_ground() {
    // twni Z. 5: aus Tile 16 wird Tile 6. Tile 6 steht in Muspels
    // walkable_tile_values -- das Feld ist also begehbarer Grund, auf dem
    // eine Figur steht; blockiert wird es nur ueber den NPC.
    Ref<CityMapData> data = make<CityMapLoader>()->load_city("muspel"_s);
    assert_eq(data->get_tile(Vector2i(8, 27)), 6);
    assert_eq(data->get_collision(Vector2i(8, 27)), "walkable"_s);
    assert_eq(_npc_position(data, "muspel_dwarf_girl_01"_s), Vector2i(8, 27));
    assert_false(data->is_walkable(Vector2i(8, 27)), "die Figur blockiert das Feld"_s);
}

void TestCityMapCellOverrides::test_purely_cosmetic_overrides_keep_their_collision() {
    // Trisdic und Worthal aendern nur das Aussehen: 12 und 113 sind beide
    // gesperrt, 8 und 3 beide begehbar.
    Ref<CityMapData> trisdic = make<CityMapLoader>()->load_city("trisdic"_s);
    assert_eq(trisdic->get_collision(Vector2i(27, 2)), "blocked"_s);
    Ref<CityMapData> worthal = make<CityMapLoader>()->load_city("worthal"_s);
    assert_eq(worthal->get_collision(Vector2i(20, 18)), "walkable"_s);
}

Vector2i TestCityMapCellOverrides::_npc_position(Ref<CityMapData> data, String npc_id) {
    for (Dictionary spawn : data->get_npc_spawns()) {
        if (to_string(spawn.get("npc_id"_s, ""_s)) != npc_id) {
            continue;
        }
        Dictionary position = spawn.get("local_position"_s, Dictionary()).to<Dictionary>();
        return Vector2i(to_int(position.get("x"_s, -1)), to_int(position.get("y"_s, -1)));
    }
    assert_true(false, "NPC fehlt: %s"_s % npc_id);
    return Vector2i(-1, -1);
}

const Dictionary& TestCityMapCellOverrides::BANNERS() {
    static const Dictionary value = dict(
        {{"worthal"_s, dict({{"row"_s, 31}, {"from"_s, 14}, {"tiles"_s, array_of<Int>({90, 98, 99, 101, 100, 95, 94})}})},
         {"damraskan"_s, dict({{"row"_s, 31}, {"from"_s, 13}, {"tiles"_s, array_of<Int>({86, 95, 115, 99, 95, 96, 93, 95, 97})}})}});
    return value;
}

void TestCityMapCellOverrides::test_the_city_name_on_the_map_reads_the_later_spelling() {
    Ref<CityMapLoader> loader = make<CityMapLoader>();
    for (String city : each<String>(BANNERS().keys())) {
        Ref<CityMapData> data = loader->load_city(city);
        assert_true(data != nullptr, "Karte fehlt: %s"_s % city);
        Dictionary banner = BANNERS()[city].to<Dictionary>();
        Array tiles = banner["tiles"_s].to<Array>();
        for (Int index = 0, index_end = tiles.size(); index < index_end; ++index) {
            Vector2i position = Vector2i(to_int(banner["from"_s]) + index, to_int(banner["row"_s]));
            assert_eq(data->get_tile(position), to_int(tiles[index]), "%s: Buchstabe %d des Stadtschildes"_s % array({city, index + 1}));
        }
    }
}

// Der Gegenfall: die Schreibweise der Referenzauflage darf NICHT mehr
// dastehen. Ohne ihn waere der Test darueber auch dann gruen, wenn beide
// Buchstabenfolgen nebeneinander auf der Karte laegen.
void TestCityMapCellOverrides::test_the_earlier_spelling_is_gone_from_the_map() {
    Ref<CityMapLoader> loader = make<CityMapLoader>();
    // THORWAL begann mit dem gerahmten T (Kachel 51), DAMRASKAN mit dem M.
    assert_false(loader->load_city("worthal"_s)->get_tile(Vector2i(14, 31)) == 51, "Zeile 31 traegt noch das T aus THORWAL"_s);
    assert_false(loader->load_city("damraskan"_s)->get_tile(Vector2i(13, 31)) == 115, "Zeile 31 traegt noch das M aus MADRASKAN"_s);
}

static const ClassBinder<TestCityMapCellOverrides> binder_TestCityMapCellOverrides(
    "TestCityMapCellOverrides", "res://tests/test_city_map_cell_overrides.gd", [](ClassInfo& c) {
        c.test("test_addresses_resolve_to_the_documented_cells", &TestCityMapCellOverrides::test_addresses_resolve_to_the_documented_cells);
        c.test("test_every_override_is_applied_to_the_map", &TestCityMapCellOverrides::test_every_override_is_applied_to_the_map);
        c.test(
            "test_records_document_where_the_values_come_from",
            &TestCityMapCellOverrides::test_records_document_where_the_values_come_from);
        c.test("test_cities_without_overrides_stay_empty", &TestCityMapCellOverrides::test_cities_without_overrides_stay_empty);
        c.test("test_gaht_druid_and_wizard_swap_places", &TestCityMapCellOverrides::test_gaht_druid_and_wizard_swap_places);
        c.test("test_damraskan_gains_a_waitress", &TestCityMapCellOverrides::test_damraskan_gains_a_waitress);
        c.test(
            "test_muspel_gains_a_dwarf_girl_on_walkable_ground",
            &TestCityMapCellOverrides::test_muspel_gains_a_dwarf_girl_on_walkable_ground);
        c.test(
            "test_purely_cosmetic_overrides_keep_their_collision",
            &TestCityMapCellOverrides::test_purely_cosmetic_overrides_keep_their_collision);
        c.test(
            "test_the_city_name_on_the_map_reads_the_later_spelling",
            &TestCityMapCellOverrides::test_the_city_name_on_the_map_reads_the_later_spelling);
        c.test("test_the_earlier_spelling_is_gone_from_the_map", &TestCityMapCellOverrides::test_the_earlier_spelling_is_gone_from_the_map);
    });

}  // namespace ddd
