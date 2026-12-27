// Uebersetzt aus tests/test_dungeon_monster_graphics.gd
#include "tests/suite.h"

#include "game/dungeon3d/dungeon_monster_graphics.h"
#include "game/dungeon3d/dungeon_monster_stats.h"

namespace ddd {

// Prueft die Extraktion und den Zugriff auf die grossen
// Dungeon-Monstergrafiken (siehe tools/extract_dungeon_monsters.py,
// docs/dungeon_combat_screen_analysis.md Abschnitt 3).
class TestDungeonMonsterGraphics : public McpTestSuite {
    DDD_CLASS(TestDungeonMonsterGraphics, McpTestSuite)
public:
    inline static const String ATLAS_PATH = "res://assets/dungeon/monsters/dungeon_monsters_64x64.png"_s;
    inline static const String DATA_PATH = "res://assets/dungeon/monsters/dungeon_monsters.json"_s;
    // Original-Grafik-IDs laut ddd.twnm.prg Z. 1000 (Tabelle $C740, 64 Byte je
    // Block) -- Block 26 endet exakt am Dateiende von ddd.assm.prg.
    static constexpr Int FIRST_GRAPHIC_ID = 1;
    static constexpr Int LAST_GRAPHIC_ID = 26;
    static constexpr Int EXPECTED_GRAPHIC_COUNT = 26;
    static constexpr Int TILE_SIZE = 64;

    String suite_name() override;
    Dictionary _load_json();
    void test_atlas_and_metadata_exist();
    void test_atlas_dimensions_match_metadata();
    void test_every_graphic_id_from_one_to_twentysix_is_present();
    void test_blocks_are_eight_by_eight_character_codes();
    void test_graphics_use_transparent_spaces_so_the_dungeon_stays_visible();
    void test_atlas_pixels_are_white_black_or_fully_transparent();
    void test_atlas_regions_do_not_overlap_and_cover_the_atlas();
    void test_every_monster_resolves_to_an_existing_graphic();
    void test_monster_color_comes_from_the_c64_palette();
    void test_shared_graphics_exist_across_monsters();
    void test_build_texture_returns_the_requested_region();
};

String TestDungeonMonsterGraphics::suite_name() {
    return "dungeon_monster_graphics"_s;
}

Dictionary TestDungeonMonsterGraphics::_load_json() {
    Ref<FileAccess> file = FileAccess::open(DATA_PATH, FileAccess::READ);
    assert_true(file != nullptr, "Metadatendatei muss existieren: %s"_s % DATA_PATH);
    Variant parsed = JSON::parse_string(file->get_as_text());
    file->close();
    return parsed.to<Dictionary>();
}

void TestDungeonMonsterGraphics::test_atlas_and_metadata_exist() {
    assert_true(ResourceLoader::exists(ATLAS_PATH));
    assert_true(FileAccess::file_exists(DATA_PATH));
}

void TestDungeonMonsterGraphics::test_atlas_dimensions_match_metadata() {
    Dictionary data = _load_json();
    Ref<Texture2D> texture = cast<Texture2D>(load(ATLAS_PATH));
    assert_true(texture != nullptr);
    assert_eq(Int(texture->get_size().x), to_int(data["atlas_size"_s]["width"_s]));
    assert_eq(Int(texture->get_size().y), to_int(data["atlas_size"_s]["height"_s]));
    assert_eq(to_int(data["graphic_count"_s]), EXPECTED_GRAPHIC_COUNT);
    assert_eq(to_int(data["tile_size"_s]["width"_s]), TILE_SIZE);
}

void TestDungeonMonsterGraphics::test_every_graphic_id_from_one_to_twentysix_is_present() {
    for (Int graphic_id = FIRST_GRAPHIC_ID, graphic_id_end = LAST_GRAPHIC_ID + 1; graphic_id < graphic_id_end; ++graphic_id) {
        Dictionary entry = DungeonMonsterGraphics::get_graphic(graphic_id);
        assert_false(entry.is_empty(), "Grafik-ID %d fehlt"_s % graphic_id);
        assert_eq(to_int(entry["graphic_id"_s]), graphic_id);
    }
}

void TestDungeonMonsterGraphics::test_blocks_are_eight_by_eight_character_codes() {
    // Das Format ist eine 8x8-ZEICHEN-Matrix (nicht eine Pixelbitmap) --
    // 64 Eintraege, jeder ein gueltiger Zeichensatzindex.
    Dictionary data = _load_json();
    for (Variant entry : each<Variant>(data["graphics"_s])) {
        Array codes = entry["character_codes"_s].to<Array>();
        assert_eq(codes.size(), 64, "Grafik %s braucht 64 Zeichencodes"_s % entry["graphic_id"_s]);
        for (Variant code : codes) {
            assert_true(to_int(code) >= 0 && to_int(code) <= 255);
        }
    }
}

void TestDungeonMonsterGraphics::test_graphics_use_transparent_spaces_so_the_dungeon_stays_visible() {
    // Zeichencode 32 (Leerzeichen) wird nicht gezeichnet -- ohne
    // transparente Zellen wuerde das Monster den Dungeonblick zudecken.
    Dictionary data = _load_json();
    assert_eq(to_int(data["transparent_character_code"_s]), 32);
    for (Variant entry : each<Variant>(data["graphics"_s])) {
        assert_gt(to_int(entry["transparent_cells"_s]), 0, "Grafik %s muss transparente Zellen haben"_s % entry["graphic_id"_s]);
    }
}

void TestDungeonMonsterGraphics::test_atlas_pixels_are_white_black_or_fully_transparent() {
    // Der Atlas kennt genau drei Zustände; beide opaken überleben das
    // `modulate` exakt (weiss * Farbe = Farbe, schwarz * Farbe = schwarz):
    //
    // - weiss:       gesetztes Bit eines Zeichens (Vordergrund/Farb-RAM)
    // - schwarz:     gelöschtes Bit INNERHALB einer belegten Zelle. Der C64
    //                füllt diese im Standard-Textmodus mit der
    //                Hintergrundfarbe $D021 = 0; die Zelle stanzt die
    //                Wandtextur aus (im Original der dunkle Saum um die
    //                Figur). Korrektur 2026-08-06 nach Live-VICE-Vergleich,
    //                vorher forderte dieser Test hier fälschlich "nur weiss
    //                oder transparent" -- siehe
    //                docs/dungeon_combat_screen_analysis.md Abschnitt 3.1.
    // - transparent: ganze Leerzeichen-Zelle (Code 32)
    Ref<Texture2D> texture = cast<Texture2D>(load(ATLAS_PATH));
    Ref<Image> image = texture->get_image();
    Int checked = 0;
    Int black = 0;
    for (Int x = 0, x_end = image->get_width(); x < x_end; x += 3) {
        for (Int y = 0, y_end = image->get_height(); y < y_end; y += 3) {
            Color pixel = image->get_pixel(x, y);
            if (pixel.a == 0.0) {
                continue;
            }
            bool is_white = is_equal_approx(pixel.r, 1.0) && is_equal_approx(pixel.g, 1.0) && is_equal_approx(pixel.b, 1.0);
            bool is_black = is_zero_approx(pixel.r) && is_zero_approx(pixel.g) && is_zero_approx(pixel.b);
            assert_true(is_white || is_black, "Atlaspixel bei (%d,%d) ist weder weiss noch schwarz: %s"_s % array({x, y, pixel}));
            if (is_black) {
                black += 1;
            }
            checked += 1;
        }
    }
    assert_gt(checked, 0, "der Atlas darf nicht vollstaendig leer sein"_s);
    assert_gt(black, 0, "ohne schwarze Fuellpixel fehlt der Original-Ausstanzeffekt"_s);
}

void TestDungeonMonsterGraphics::test_atlas_regions_do_not_overlap_and_cover_the_atlas() {
    TypedArray<Int> seen;
    for (Int graphic_id = FIRST_GRAPHIC_ID, graphic_id_end = LAST_GRAPHIC_ID + 1; graphic_id < graphic_id_end; ++graphic_id) {
        Rect2i region = DungeonMonsterGraphics::get_atlas_region(graphic_id);
        assert_eq(region.size, Vector2i(TILE_SIZE, TILE_SIZE));
        assert_eq(region.position.y, 0);
        assert_false(seen.has(region.position.x), "doppelte Atlasposition: %d"_s % region.position.x);
        seen.append(region.position.x);
    }
    assert_eq(seen.size(), EXPECTED_GRAPHIC_COUNT);
}

void TestDungeonMonsterGraphics::test_every_monster_resolves_to_an_existing_graphic() {
    // Gegenprobe gegen die Kampfwerttabelle: jedes der 32 Dungeon-Monster
    // muss auf eine tatsaechlich extrahierte Grafik zeigen.
    for (Int index = 0; index < DungeonMonsterStats::MONSTER_COUNT; ++index) {
        Dictionary stats = DungeonMonsterStats::get_stats(index);
        assert_false(stats.is_empty(), "Kampfwerte fuer Monster %d fehlen"_s % index);
        Int graphic_id = to_int(stats.get("graphic_id"_s, -1));
        assert_false(
            DungeonMonsterGraphics::get_graphic(graphic_id).is_empty(),
            "Monster %d verweist auf unbekannte Grafik-ID %d"_s % array({index, graphic_id}));
    }
}

void TestDungeonMonsterGraphics::test_monster_color_comes_from_the_c64_palette() {
    // Farbe gehoert zum Monster, nicht zur Grafik -- mehrere Monster teilen
    // sich dieselbe Grafik in unterschiedlicher Farbe.
    for (Int index = 0; index < DungeonMonsterStats::MONSTER_COUNT; ++index) {
        Dictionary stats = DungeonMonsterStats::get_stats(index);
        Int color_index = to_int(stats.get("color_index"_s, -1));
        assert_true(color_index >= 0 && color_index <= 15, "ungueltiger Farbindex bei Monster %d"_s % index);
        Color color = DungeonMonsterGraphics::get_monster_color(color_index);
        assert_true(color.a > 0.0);
    }
}

void TestDungeonMonsterGraphics::test_shared_graphics_exist_across_monsters() {
    // Strukturbeleg: 32 Monster, aber nur 26 Grafiken -- es MUSS also
    // mindestens eine mehrfach genutzte Grafik geben.
    Dictionary used;
    for (Int index = 0; index < DungeonMonsterStats::MONSTER_COUNT; ++index) {
        Int graphic_id = to_int(DungeonMonsterStats::get_stats(index).get("graphic_id"_s, -1));
        used.set(graphic_id, to_int(used.get(graphic_id, 0)) + 1);
    }
    assert_eq(used.size(), EXPECTED_GRAPHIC_COUNT);
    Int shared = 0;
    for (Int graphic_id : each<Int>(used.keys())) {
        if (to_int(used[graphic_id]) > 1) {
            shared += 1;
        }
    }
    assert_gt(shared, 0, "mindestens eine Grafik muss von mehreren Monstern genutzt werden"_s);
}

void TestDungeonMonsterGraphics::test_build_texture_returns_the_requested_region() {
    Ref<AtlasTexture> texture = DungeonMonsterGraphics::build_texture(FIRST_GRAPHIC_ID);
    assert_true(texture != nullptr);
    assert_eq(Int(texture->region.size.x), TILE_SIZE);
    assert_eq(Int(texture->region.size.y), TILE_SIZE);
}

static const ClassBinder<TestDungeonMonsterGraphics> binder_TestDungeonMonsterGraphics(
    "TestDungeonMonsterGraphics", "res://tests/test_dungeon_monster_graphics.gd", [](ClassInfo& c) {
        c.test("test_atlas_and_metadata_exist", &TestDungeonMonsterGraphics::test_atlas_and_metadata_exist);
        c.test("test_atlas_dimensions_match_metadata", &TestDungeonMonsterGraphics::test_atlas_dimensions_match_metadata);
        c.test(
            "test_every_graphic_id_from_one_to_twentysix_is_present",
            &TestDungeonMonsterGraphics::test_every_graphic_id_from_one_to_twentysix_is_present);
        c.test(
            "test_blocks_are_eight_by_eight_character_codes", &TestDungeonMonsterGraphics::test_blocks_are_eight_by_eight_character_codes);
        c.test(
            "test_graphics_use_transparent_spaces_so_the_dungeon_stays_visible",
            &TestDungeonMonsterGraphics::test_graphics_use_transparent_spaces_so_the_dungeon_stays_visible);
        c.test(
            "test_atlas_pixels_are_white_black_or_fully_transparent",
            &TestDungeonMonsterGraphics::test_atlas_pixels_are_white_black_or_fully_transparent);
        c.test(
            "test_atlas_regions_do_not_overlap_and_cover_the_atlas",
            &TestDungeonMonsterGraphics::test_atlas_regions_do_not_overlap_and_cover_the_atlas);
        c.test(
            "test_every_monster_resolves_to_an_existing_graphic",
            &TestDungeonMonsterGraphics::test_every_monster_resolves_to_an_existing_graphic);
        c.test("test_monster_color_comes_from_the_c64_palette", &TestDungeonMonsterGraphics::test_monster_color_comes_from_the_c64_palette);
        c.test("test_shared_graphics_exist_across_monsters", &TestDungeonMonsterGraphics::test_shared_graphics_exist_across_monsters);
        c.test(
            "test_build_texture_returns_the_requested_region",
            &TestDungeonMonsterGraphics::test_build_texture_returns_the_requested_region);
    });

}  // namespace ddd
