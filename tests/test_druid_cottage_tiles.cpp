// Uebersetzt aus tests/test_druid_cottage_tiles.gd
#include "tests/suite.h"

namespace ddd {

// Sichert die Kachelfarben der Druidenhuette gegen den Originalbefund ab
// (siehe docs/druid_cottage_tile_colors.md und
// tools/extract_druid_cottage.py).
//
// Die Farben stammen aus `$C800 + tile_id` in ddd.code.prg, drei davon
// ueberschreibt der Ortstreiber selbst (ddd.twnb.prg Z. 2:
// `POKE51211,8:POKE51209,15:POKE51208,12`). Genau diese drei POKEs fehlten
// im frueher als Farbquelle genutzten Fremd-Rendering ddd.mapb.png, wodurch
// Boden, Wand und Tuer vertauscht dargestellt wurden. Alle 21 Zuordnungen
// wurden am laufenden C64 (VICE-Farbspeicher $D800, 2026-08-06) abgelesen.
class TestDruidCottageTiles : public McpTestSuite {
    DDD_CLASS(TestDruidCottageTiles, McpTestSuite)
public:
    inline static const String ATLAS_PATH = "res://assets/locations/druid_cottage/druid_cottage_tiles.png"_s;
    inline static const String MANIFEST_PATH = "res://assets/locations/druid_cottage/druid_cottage_manifest.json"_s;
    inline static const String MAP_PATH = "res://data/locations/druid_cottage_map.json"_s;
    static constexpr Int TILE_SIZE = 16;
    // Rohwert -> C64-Farbindex, live aus dem Farbspeicher abgelesen.
    static const Dictionary& LIVE_COLOR_INDICES();
    // Die drei Eintraege, die der Ortstreiber gegenueber der gemeinsamen Tabelle
    // in ddd.code.prg austauscht -- Rohwert -> [Tabellenwert, tatsaechlicher Wert].
    static const Dictionary& AREA_COLOR_OVERRIDES();
    static constexpr Color BLACK = Color(0.0, 0.0, 0.0, 1.0);

    String suite_name() override;
    Dictionary _load_manifest();
    Dictionary _tiles_by_raw_value(Dictionary manifest);
    void test_manifest_color_indices_match_live_c64();
    void test_area_driver_overrides_are_applied();
    void test_atlas_uses_only_black_and_the_declared_foreground_color();
    void test_atlas_geometry_matches_map_tile_info();
};

const Dictionary& TestDruidCottageTiles::LIVE_COLOR_INDICES() {
    static const Dictionary value =
        dict({{3, 5},   {4, 13}, {5, 5},  {8, 12}, {9, 15}, {11, 8}, {27, 1}, {71, 1}, {72, 1}, {73, 1}, {74, 15},
              {75, 12}, {76, 1}, {77, 1}, {78, 1}, {79, 1}, {80, 1}, {81, 1}, {82, 1}, {83, 1}, {84, 1}});
    return value;
}

const Dictionary& TestDruidCottageTiles::AREA_COLOR_OVERRIDES() {
    static const Dictionary value = dict({{8, array_of<Int>({15, 12})}, {9, array_of<Int>({8, 15})}, {11, array_of<Int>({1, 8})}});
    return value;
}

String TestDruidCottageTiles::suite_name() {
    return "druid_cottage_tiles"_s;
}

Dictionary TestDruidCottageTiles::_load_manifest() {
    Ref<FileAccess> file = FileAccess::open(MANIFEST_PATH, FileAccess::READ);
    assert_true(file != nullptr, "Manifest fehlt: %s"_s % MANIFEST_PATH);
    Ref<JSON> json = make<JSON>();
    assert_eq(json->parse(file->get_as_text()), OK, "Manifest ist kein gueltiges JSON"_s);
    file->close();
    return json->get_data().to<Dictionary>();
}

Dictionary TestDruidCottageTiles::_tiles_by_raw_value(Dictionary manifest) {
    Dictionary by_value;
    for (Variant entry : each<Variant>(manifest.get("tiles"_s, Array()))) {
        by_value.set(to_int(invoke(entry, "get"_s, "raw_value"_s, -1)), entry);
    }
    return by_value;
}

void TestDruidCottageTiles::test_manifest_color_indices_match_live_c64() {
    Dictionary tiles = _tiles_by_raw_value(_load_manifest());
    assert_eq(tiles.size(), LIVE_COLOR_INDICES().size());
    for (Int raw_value : each<Int>(LIVE_COLOR_INDICES().keys())) {
        assert_true(tiles.has(raw_value), "Rohwert %d fehlt im Manifest"_s % raw_value);
        assert_eq(
            to_int(invoke(tiles[raw_value], "get"_s, "foreground_color_index"_s, -1)), LIVE_COLOR_INDICES()[raw_value].to<Int>(),
            "Farbindex fuer Rohwert %d weicht vom Original ab"_s % raw_value);
    }
}

// Regressionsschutz genau gegen den behobenen Fehler: der Innenraum hat
// braunen Boden auf Schwarz, die Wand ist hellgrau -- nicht umgekehrt.
void TestDruidCottageTiles::test_area_driver_overrides_are_applied() {
    Dictionary tiles = _tiles_by_raw_value(_load_manifest());
    for (Int raw_value : each<Int>(AREA_COLOR_OVERRIDES().keys())) {
        Array expected = AREA_COLOR_OVERRIDES()[raw_value].to<TypedArray<Int>>();
        Dictionary entry = tiles[raw_value].to<Dictionary>();
        assert_true(
            truthy(entry.get("color_overridden_by_area_driver"_s, false)),
            "Rohwert %d muss als ortsspezifisch ueberschrieben markiert sein"_s % raw_value);
        assert_eq(to_int(entry.get("table_color_index"_s, -1)), to_int(expected[0]));
        assert_eq(to_int(entry.get("foreground_color_index"_s, -1)), to_int(expected[1]));
    }
}

// Jede Kachel besteht aus genau zwei Farben: schwarzem Hintergrund
// (ddd.twnb.prg Z. 1, POKE53281,0) und einer einzigen Vordergrundfarbe --
// der C64 kennt im Zeichenmodus keine dritte Farbe pro Zeichen.
void TestDruidCottageTiles::test_atlas_uses_only_black_and_the_declared_foreground_color() {
    Dictionary manifest = _load_manifest();
    Ref<Texture2D> texture = cast<Texture2D>(load(ATLAS_PATH));
    assert_true(texture != nullptr, "Atlas fehlt: %s"_s % ATLAS_PATH);
    Ref<Image> image = texture->get_image();
    assert_eq(image->get_height(), TILE_SIZE);
    for (Variant entry : each<Variant>(manifest.get("tiles"_s, Array()))) {
        Array rgb = invoke(entry, "get"_s, "foreground_rgb"_s, Array()).to<Array>();
        assert_eq(rgb.size(), 3, "Manifest ohne foreground_rgb fuer Rohwert %s"_s % invoke(entry, "get"_s, "raw_value"_s));
        Color foreground = Color8(to_int(rgb[0]), to_int(rgb[1]), to_int(rgb[2]));
        Int origin_x = to_int(invoke(entry, "get"_s, "atlas_index"_s, -1)) * TILE_SIZE;
        Int foreground_pixels = 0;
        for (Int y = 0; y < TILE_SIZE; ++y) {
            for (Int x = 0; x < TILE_SIZE; ++x) {
                Color pixel = image->get_pixel(origin_x + x, y);
                if (pixel.is_equal_approx(foreground)) {
                    foreground_pixels += 1;
                } else {
                    assert_true(
                        pixel.is_equal_approx(BLACK),
                        "Rohwert %s hat eine dritte Farbe bei (%d,%d): %s"_s % array({invoke(entry, "get"_s, "raw_value"_s), x, y, pixel}));
                }
            }
        }
        assert_true(foreground_pixels > 0, "Rohwert %s ist vollstaendig schwarz"_s % invoke(entry, "get"_s, "raw_value"_s));
    }
}

// Der Atlas hat genau eine Spalte je vorkommendem Rohwert, in derselben
// Reihenfolge wie die tile_info-Indizes der Kartendatei.
void TestDruidCottageTiles::test_atlas_geometry_matches_map_tile_info() {
    Ref<FileAccess> file = FileAccess::open(MAP_PATH, FileAccess::READ);
    assert_true(file != nullptr, "Kartendatei fehlt: %s"_s % MAP_PATH);
    Ref<JSON> json = make<JSON>();
    assert_eq(json->parse(file->get_as_text()), OK);
    file->close();
    Dictionary tile_info = json->get_data().to<Dictionary>().get("tile_info"_s, Dictionary()).to<Dictionary>();
    Ref<Texture2D> texture = cast<Texture2D>(load(ATLAS_PATH));
    Ref<Image> image = texture->get_image();
    assert_eq(image->get_width(), tile_info.size() * TILE_SIZE);
    Dictionary used_indices;
    for (Variant raw_value : tile_info.keys()) {
        Int atlas_index = to_int(invoke(tile_info[raw_value], "get"_s, "atlas_index"_s, -1));
        assert_true(atlas_index >= 0 && atlas_index < tile_info.size());
        assert_false(used_indices.has(atlas_index), "Atlas-Index %d doppelt vergeben"_s % atlas_index);
        used_indices.set(atlas_index, true);
    }
}

static const ClassBinder<TestDruidCottageTiles> binder_TestDruidCottageTiles(
    "TestDruidCottageTiles", "res://tests/test_druid_cottage_tiles.gd", [](ClassInfo& c) {
        c.test("test_manifest_color_indices_match_live_c64", &TestDruidCottageTiles::test_manifest_color_indices_match_live_c64);
        c.test("test_area_driver_overrides_are_applied", &TestDruidCottageTiles::test_area_driver_overrides_are_applied);
        c.test(
            "test_atlas_uses_only_black_and_the_declared_foreground_color",
            &TestDruidCottageTiles::test_atlas_uses_only_black_and_the_declared_foreground_color);
        c.test("test_atlas_geometry_matches_map_tile_info", &TestDruidCottageTiles::test_atlas_geometry_matches_map_tile_info);
    });

}  // namespace ddd
