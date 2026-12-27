// Uebersetzt aus tests/test_map_tileset_builder.gd
#include "tests/suite.h"

#include "game/map/map_data.h"
#include "game/map/map_loader.h"
#include "game/map/map_tile_palette.h"
#include "game/map/map_tileset_builder.h"
#include "game/map/world_map_debug_view.h"
#include "game/map/world_map_view.h"

namespace ddd {

class TestMapTilesetBuilder : public McpTestSuite {
    DDD_CLASS(TestMapTilesetBuilder, McpTestSuite)
public:
    inline static const String ATLAS_PATH = "res://assets/map/world_tiles/world_tiles_16x16.png"_s;
    inline static const String ACTOR_ATLAS_PATH = "res://assets/map/world_actors/world_actors_16x16.png"_s;
    inline static const String TILE_METADATA_PATH = "res://assets/map/world_tiles/world_tiles_16x16.json"_s;
    inline static const String ACTOR_METADATA_PATH = "res://assets/map/world_actors/world_actors_16x16.json"_s;
    inline static const String MANIFEST_PATH = "res://assets/map/world_tiles/world_tiles_manifest.json"_s;
    inline static const String ACTOR_MANIFEST_PATH = "res://assets/map/world_actors/world_actors_manifest.json"_s;
    inline static const String WORLD_MAP_PATH = "res://data/maps/world_map.json"_s;
    inline static const String WORLD_MAP_SHA256 = "901e2e55d278dd97ed21e16ce538e53d2d56941c7d30d5d01227e2006a6a825e"_s;
    // Kachel 11 traegt **8**, nicht die 1 aus `ddd.code.prg`: `twna` faerbt sie
    // beim Start um (Z. 0 `GOSUB471` -> Z. 471 `POKE51211,8`), und das ist am
    // laufenden Treiber gelesen -- Abweichung Nr. 258.
    static const TypedArray<Int>& EXPECTED_COLOR_INDICES();
    // Die letzte Spalte ist die liegende Spielfigur (Grafik 26, Abweichung
    // Nr. 285). Sie haengt ANS ENDE an, damit sich 27-31 nicht verschieben --
    // die Reihenfolge hier ist die Atlasreihenfolge, nicht die ID-Reihenfolge.
    static const TypedArray<Int>& EXPECTED_ACTOR_GRAPHIC_IDS();
    static const TypedArray<Int>& EXPECTED_ACTOR_COLOR_INDICES();
    static const TypedArray<TypedArray<Int>>& EXPECTED_ACTOR_CHARS();
    static const TypedArray<TypedArray<Int>>& EXPECTED_CHARS();
    // **Dieses Pruefmass hat bis zum 2026-09-05 einen Fehler festgeschrieben.**
    // Es verlangte null abweichende Pixel gegen das dschwen-Referenzbild — und
    // dieses Bild ist aus `ddd.code.prg` gerendert, **ohne** die Umfaerbung,
    // die `twna` beim Start vornimmt. Beide Seiten trugen denselben Fehler,
    // und der Vergleich bestaetigte ihn (Abweichung Nr. 258).
    //
    // Seitdem weicht die Rekonstruktion **absichtlich** ab, und zwar exakt um
    // die neun Felder der Kachel 11: 9 x 144 Vordergrundpixel = 1296. Jede
    // andere Zahl ist ein Fehler.
    static constexpr Int KACHEL_11_FELDER = 9;
    static constexpr Int KACHEL_11_VORDERGRUNDPIXEL = 144;
    static constexpr Int ERWARTETE_ABWEICHUNG = KACHEL_11_FELDER * KACHEL_11_VORDERGRUNDPIXEL;
    // Und die Gegenprobe zur Zaehlung: die Kachel kommt wirklich neunmal vor.
    //
    // **Was sie ist, sagt die Kartengeometrie** -- unabhaengig vom Treiber:
    // jedes der neun Felder hat im Norden UND im Sueden die Flusskachel 2 und
    // links wie rechts Land. Das sind die **Bruecken**, und sie standen im
    // Port weiss statt braun. Der Auftraggeber hat genau das unabhaengig
    // gemeldet, bevor die Messung dokumentiert war.
    static constexpr Int FLUSS_TILE_ID = 2;

    String suite_name() override;
    Dictionary _load_json(String path);
    Array _to_int_array(Array values);
    Ref<Image> _load_atlas_image();
    void test_build_placeholder_tileset_has_expected_source_and_tiles();
    void test_build_placeholder_tileset_uses_requested_tile_size();
    void test_original_tilesheet_exists_and_has_expected_size();
    void test_original_tileset_maps_ground_tiles_directly_and_appends_markers();
    void test_marker_colours_resolve_to_distinct_atlas_columns();
    void test_animated_tiles_have_expected_frame_counts();
    void test_lava_tile_reuses_shoal_water_animation_frame_count();
    void test_non_animated_tiles_have_single_frame();
    void test_build_tileset_modes_separate_original_and_debug();
    void test_manifest_contains_required_source_and_converter_metadata();
    void test_manifest_records_dschwen_palette_rgb_values();
    void test_tile_metadata_contains_all_ids_color_indices_and_character_order();
    void test_known_pixels_match_original_extraction();
    void test_validation_manifest_reports_only_the_driver_recolour_diff();
    void test_the_recoloured_tile_is_the_nine_bridges_over_the_rivers();
    void test_world_map_json_is_unchanged_and_contains_24336_fields();
    void test_world_map_scene_uses_original_tiles_and_debug_scene_uses_color_mode();
    void test_actor_tilesheet_exists_and_has_expected_size();
    void test_actor_tileset_has_six_tiles_and_appended_atlas_mapping();
    void test_actor_manifest_contains_source_hashes_and_dschwen_palette();
    void test_actor_metadata_contains_graphic_ids_color_indices_and_character_order();
};

const TypedArray<Int>& TestMapTilesetBuilder::EXPECTED_COLOR_INDICES() {
    static const TypedArray<Int> value = array_of<Int>({6, 14, 3, 5, 13, 5, 5, 7, 15, 8, 10, 8, 1, 1, 1, 1, 1, 1, 1, 8});
    return value;
}

const TypedArray<Int>& TestMapTilesetBuilder::EXPECTED_ACTOR_GRAPHIC_IDS() {
    static const TypedArray<Int> value = array_of<Int>({27, 28, 29, 30, 31, 26});
    return value;
}

const TypedArray<Int>& TestMapTilesetBuilder::EXPECTED_ACTOR_COLOR_INDICES() {
    static const TypedArray<Int> value = array_of<Int>({1, 15, 1, 1, 1, 1});
    return value;
}

const TypedArray<TypedArray<Int>>& TestMapTilesetBuilder::EXPECTED_ACTOR_CHARS() {
    static const TypedArray<TypedArray<Int>> value = array_of<TypedArray<Int>>(
        {array_of<Int>({153, 154, 155, 156}), array_of<Int>({161, 162, 163, 164}), array_of<Int>({174, 162, 163, 164}),
         array_of<Int>({165, 166, 167, 168}), array_of<Int>({245, 246, 247, 248}), array_of<Int>({157, 158, 159, 160})});
    return value;
}

const TypedArray<TypedArray<Int>>& TestMapTilesetBuilder::EXPECTED_CHARS() {
    static const TypedArray<TypedArray<Int>> value = array_of<TypedArray<Int>>(
        {array_of<Int>({65, 66, 67, 68}),     array_of<Int>({69, 70, 69, 70}),     array_of<Int>({71, 71, 71, 72}),
         array_of<Int>({73, 73, 73, 73}),     array_of<Int>({74, 75, 76, 77}),     array_of<Int>({78, 79, 80, 81}),
         array_of<Int>({90, 91, 92, 93}),     array_of<Int>({73, 73, 73, 73}),     array_of<Int>({82, 83, 84, 85}),
         array_of<Int>({86, 87, 88, 89}),     array_of<Int>({71, 71, 71, 72}),     array_of<Int>({94, 95, 96, 97}),
         array_of<Int>({103, 104, 105, 106}), array_of<Int>({111, 108, 113, 115}), array_of<Int>({116, 117, 118, 119}),
         array_of<Int>({120, 121, 122, 123}), array_of<Int>({124, 126, 127, 128}), array_of<Int>({133, 134, 135, 136}),
         array_of<Int>({129, 130, 131, 132}), array_of<Int>({99, 100, 101, 102})});
    return value;
}

String TestMapTilesetBuilder::suite_name() {
    return "map_tileset_builder"_s;
}

Dictionary TestMapTilesetBuilder::_load_json(String path) {
    Ref<FileAccess> file = FileAccess::open(path, FileAccess::READ);
    assert_true(file != nullptr, "JSON konnte nicht geoeffnet werden: %s"_s % path);
    Variant parsed = JSON::parse_string(file->get_as_text());
    assert_true(is<Dictionary>(parsed), "JSON ist kein Dictionary: %s"_s % path);
    return parsed.to<Dictionary>();
}

Array TestMapTilesetBuilder::_to_int_array(Array values) {
    Array result;
    for (Variant value : values) {
        result.append(to_int(value));
    }
    return result;
}

Ref<Image> TestMapTilesetBuilder::_load_atlas_image() {
    Ref<Texture2D> texture = cast<Texture2D>(load(ATLAS_PATH));
    assert_true(texture != nullptr, "Tilesheet konnte nicht als Texture2D geladen werden"_s);
    Ref<Image> image = texture->get_image();
    assert_true(image != nullptr, "Texture2D lieferte kein Image"_s);
    return image;
}

void TestMapTilesetBuilder::test_build_placeholder_tileset_has_expected_source_and_tiles() {
    Ref<TileSet> tile_set = MapTilesetBuilder::build_placeholder_tileset(16);
    assert_eq(tile_set->get_source_count(), 1);
    Ref<TileSetAtlasSource> source = cast<TileSetAtlasSource>(tile_set->get_source(MapTilesetBuilder::SOURCE_ID));
    assert_true(source != nullptr, "Erwartete TileSetAtlasSource an SOURCE_ID"_s);
    Int expected_tiles = MapTilePalette::TILE_COUNT + 1;
    assert_eq(source->get_tiles_count(), expected_tiles);
}

void TestMapTilesetBuilder::test_build_placeholder_tileset_uses_requested_tile_size() {
    Ref<TileSet> tile_set = MapTilesetBuilder::build_placeholder_tileset(24);
    assert_eq(tile_set->tile_size, Vector2i(24, 24));
}

// Hoehe 256 = 16 Zeilen (groesste Framezahl unter den Wasser-/Lava-Kacheln,
// siehe MapTilesetBuilder.ANIMATED_TILE_FRAME_COUNTS und
// docs/water_lava_animation_implementation.md) -- Zeile 0 bleibt dabei
// exakt der urspruengliche Einzelbild-Atlas (siehe
// test_known_pixels_match_original_extraction()).
// Breite 368 = 23 Spalten: die 20 Gelaendekacheln plus die drei
// Ereignismarker (Zeichen 23 in Farbe 10/3/13, siehe
// tools/extract_world_tiles.py::MARKER_COLOR_VARIANTS). Bis 2026-08-22 waren
// es 320 -- die Marker fehlten, und mit ihnen `twna` Z. 259/263/266/285.
void TestMapTilesetBuilder::test_original_tilesheet_exists_and_has_expected_size() {
    assert_true(FileAccess::file_exists(ATLAS_PATH), "Tilesheet fehlt"_s);
    Ref<Image> image = _load_atlas_image();
    assert_eq(image->get_width(), 368);
    assert_eq(image->get_height(), 256);
}

// Die direkte Zuordnung Atlas-X = Tile-ID gilt weiterhin -- aber nur fuer
// die 20 Gelaendekacheln. Dahinter liegen die Markerspalten, deren Position
// aus world_tiles_16x16.json kommt und NICHT der Tile-ID entspricht (alle
// drei tragen Tile-ID 23).
void TestMapTilesetBuilder::test_original_tileset_maps_ground_tiles_directly_and_appends_markers() {
    Ref<TileSet> tile_set = MapTilesetBuilder::build_original_tileset(16);
    assert_true(tile_set != nullptr, "Original-TileSet konnte nicht erstellt werden"_s);
    assert_eq(tile_set->tile_size, Vector2i(16, 16));
    Ref<TileSetAtlasSource> source = cast<TileSetAtlasSource>(tile_set->get_source(MapTilesetBuilder::SOURCE_ID));
    assert_true(source != nullptr, "Original-TileSet hat keine Atlasquelle"_s);
    assert_eq(source->texture_region_size, Vector2i(16, 16));
    assert_eq(source->get_tiles_count(), 23);
    for (Int tile_id = 0; tile_id < 20; ++tile_id) {
        assert_true(source->has_tile(Vector2i(tile_id, 0)), "Atlas-X fuer Tile-ID %d fehlt"_s % tile_id);
    }
    for (Int atlas_x = 20; atlas_x < 23; ++atlas_x) {
        assert_true(source->has_tile(Vector2i(atlas_x, 0)), "Markerspalte %d fehlt"_s % atlas_x);
    }
}

// Die drei Markerfarben aus `twna`: 13 Gift (Z. 259/266), 3 Hunger (Z. 263),
// 10 Lava (Z. 285). Der Nachschlag geht ueber die Datendatei, damit eine
// verschobene Atlasspalte hier auffaellt und nicht erst im Spiel.
void TestMapTilesetBuilder::test_marker_colours_resolve_to_distinct_atlas_columns() {
    Int gift = MapTilesetBuilder::get_marker_atlas_x_for_color(13);
    Int hunger = MapTilesetBuilder::get_marker_atlas_x_for_color(3);
    Int lava = MapTilesetBuilder::get_marker_atlas_x_for_color(10);
    for (Int atlas_x : array_of<Int>({gift, hunger, lava})) {
        assert_true(atlas_x >= 20, "Markerspalte liegt nicht hinter dem Gelaende: %d"_s % atlas_x);
    }
    assert_true(gift != hunger && gift != lava && hunger != lava, "Die drei Markerfarben muessen verschiedene Spalten belegen"_s);
    // Das bewegliche Pruefmass: eine Farbe, die das Original hier nie setzt,
    // darf keine Spalte liefern -- sonst wuerde jeder beliebige Farbwert
    // stillschweigend irgendeinen Marker zeichnen.
    assert_eq(MapTilesetBuilder::get_marker_atlas_x_for_color(7), -1, "Farbe 7 kommt in twna nicht als Markerfarbe vor"_s);
}

// Wasser-/Lava-Animation (siehe docs/water_animation_original_analysis.md,
// live per vice-mcp aus dem Original disassembliert: Custom-IRQ $1000-$1082,
// Zeichen $41-$48). Tile 0 (tiefes Wasser, Zeichen 65-68, gekoppelte
// Zeilenpaare) hat 16 Frames; Tile 1 (flaches Wasser, 69/70) und Tile 2
// (seichtes Wasser, 71/72) je 8 Frames, alle unabhaengig rotierend.
void TestMapTilesetBuilder::test_animated_tiles_have_expected_frame_counts() {
    Ref<TileSet> tile_set = MapTilesetBuilder::build_original_tileset(16);
    Ref<TileSetAtlasSource> source = cast<TileSetAtlasSource>(tile_set->get_source(MapTilesetBuilder::SOURCE_ID));
    for (Int tile_id : each<Int>(MapTilesetBuilder::ANIMATED_TILE_FRAME_COUNTS().keys())) {
        Vector2i coords = Vector2i(tile_id, 0);
        Int expected_frames = MapTilesetBuilder::ANIMATED_TILE_FRAME_COUNTS()[tile_id].to<Int>();
        assert_eq(source->get_tile_animation_frames_count(coords), expected_frames, "Tile %d"_s % tile_id);
        assert_eq(source->get_tile_animation_columns(coords), 1, "Tile %d Spaltenlayout"_s % tile_id);
        for (Int frame_index = 0, frame_index_end = expected_frames; frame_index < frame_index_end; ++frame_index) {
            // is_equal_approx statt assert_eq: TileData speichert die
            // Framedauer als 32-Bit-Float, 12.0/50.0 rundet dabei sichtbar
            // (0.24 -> 0.239999994635582) -- erwarteter Praezisionsverlust,
            // kein Fehler.
            double actual = source->get_tile_animation_frame_duration(coords, frame_index);
            assert_true(
                is_equal_approx(actual, MapTilesetBuilder::ANIMATION_FRAME_DURATION_SECONDS),
                "Tile %d Frame %d: %s"_s % array({tile_id, frame_index, actual}));
        }
    }
}

// Tile 10 (Lava) verwendet laut Original-Codetabelle (ddd.code.prg) exakt
// dieselben Zeichen wie Tile 2 (seichtes Wasser) -- keine eigene
// Lava-Animation, sondern Wiederverwendung derselben animierten Zeichen mit
// anderer Farbe (siehe Analyse Abschnitt "Implikation").
void TestMapTilesetBuilder::test_lava_tile_reuses_shoal_water_animation_frame_count() {
    assert_eq(MapTilesetBuilder::ANIMATED_TILE_FRAME_COUNTS()[10].to<Int>(), MapTilesetBuilder::ANIMATED_TILE_FRAME_COUNTS()[2].to<Int>());
}

// Nicht-animierte Kacheln (z.B. Wald=4) duerfen weiterhin nur genau einen
// Frame haben -- die Animation darf sich nicht auf unbeteiligte Kacheln
// ausweiten.
void TestMapTilesetBuilder::test_non_animated_tiles_have_single_frame() {
    Ref<TileSet> tile_set = MapTilesetBuilder::build_original_tileset(16);
    Ref<TileSetAtlasSource> source = cast<TileSetAtlasSource>(tile_set->get_source(MapTilesetBuilder::SOURCE_ID));
    for (Int tile_id = 0; tile_id < 20; ++tile_id) {
        if (MapTilesetBuilder::ANIMATED_TILE_FRAME_COUNTS().has(tile_id)) {
            continue;
        }
        assert_eq(source->get_tile_animation_frames_count(Vector2i(tile_id, 0)), 1, "Tile %d"_s % tile_id);
    }
}

void TestMapTilesetBuilder::test_build_tileset_modes_separate_original_and_debug() {
    Ref<TileSet> original = MapTilesetBuilder::build_tileset(16, MapTilesetBuilder::Mode::ORIGINAL_TILES);
    Ref<TileSet> debug = MapTilesetBuilder::build_tileset(16, MapTilesetBuilder::Mode::DEBUG_COLORS);
    Ref<TileSetAtlasSource> original_source = cast<TileSetAtlasSource>(original->get_source(MapTilesetBuilder::SOURCE_ID));
    Ref<TileSetAtlasSource> debug_source = cast<TileSetAtlasSource>(debug->get_source(MapTilesetBuilder::SOURCE_ID));
    assert_eq(original_source->get_tiles_count(), 23);
    assert_eq(debug_source->get_tiles_count(), 21);
}

void TestMapTilesetBuilder::test_manifest_contains_required_source_and_converter_metadata() {
    Dictionary manifest = _load_json(MANIFEST_PATH);
    assert_eq(manifest["palette_profile"_s], "dschwen"_s);
    assert_eq(prop(manifest["converter"_s], "name"_s), "extract_world_tiles.py"_s);
    assert_false(str(prop(manifest["converter"_s], "version"_s)).is_empty());
    assert_true(invoke(manifest["sources"_s], "has"_s, "source/full/ddd.chra.prg"_s).to<bool>());
    assert_true(invoke(manifest["sources"_s], "has"_s, "source/full/ddd.code.prg"_s).to<bool>());
    assert_true(invoke(manifest["sources"_s], "has"_s, "reverse-engineering-dschwen/res/palette.json"_s).to<bool>());
    assert_true(invoke(manifest["sources"_s]["source/full/ddd.chra.prg"_s], "has"_s, "sha256"_s).to<bool>());
    assert_eq(manifest["background_color_index"_s], 0);
}

void TestMapTilesetBuilder::test_manifest_records_dschwen_palette_rgb_values() {
    Dictionary manifest = _load_json(MANIFEST_PATH);
    Array palette = manifest["dschwen_rgb_palette"_s].to<Array>();
    assert_eq(palette.size(), 16);
    assert_eq(_to_int_array(prop(palette[0], "rgb"_s).to<Array>()), array({0, 0, 0}));
    assert_eq(_to_int_array(prop(palette[1], "rgb"_s).to<Array>()), array({255, 255, 255}));
    assert_eq(_to_int_array(prop(palette[6], "rgb"_s).to<Array>()), array({53, 40, 121}));
    assert_eq(_to_int_array(prop(palette[14], "rgb"_s).to<Array>()), array({108, 94, 181}));
}

void TestMapTilesetBuilder::test_tile_metadata_contains_all_ids_color_indices_and_character_order() {
    Dictionary metadata = _load_json(TILE_METADATA_PATH);
    // `tile_count` zaehlt weiterhin nur die Gelaendekacheln -- das ist die
    // Zahl, gegen die world_map.json geprueft wird. Die Marker stehen
    // zusaetzlich in `tiles` und werden ueber `marker_tile_count` gefuehrt.
    assert_eq(metadata["tile_count"_s], 20);
    assert_eq(metadata["marker_tile_count"_s], 3);
    assert_eq(metadata["atlas_columns"_s], 23);
    assert_eq(prop(metadata["tile_size"_s], "width"_s), 16);
    assert_eq(prop(metadata["tile_size"_s], "height"_s), 16);
    Array tiles = metadata["tiles"_s].to<Array>();
    assert_eq(tiles.size(), 23);
    for (Int tile_id = 0; tile_id < 20; ++tile_id) {
        Dictionary tile = tiles[tile_id].to<Dictionary>();
        assert_eq(tile["tile_id"_s], tile_id);
        assert_eq(tile["foreground_color_index"_s], EXPECTED_COLOR_INDICES()[tile_id]);
        assert_true(tile["foreground_color_index"_s] >= 0 && tile["foreground_color_index"_s] <= 15);
        assert_eq(tile["background_color_index"_s], 0);
        assert_eq(tile["character_order"_s], array({"top_left"_s, "top_right"_s, "bottom_left"_s, "bottom_right"_s}));
        assert_eq(prop(tile["atlas_position"_s], "x"_s), tile_id);
        assert_eq(prop(tile["atlas_position"_s], "y"_s), 0);
        assert_eq(prop(tile["character_indices"_s], "top_left"_s), EXPECTED_CHARS()[tile_id][0]);
        assert_eq(prop(tile["character_indices"_s], "top_right"_s), EXPECTED_CHARS()[tile_id][1]);
        assert_eq(prop(tile["character_indices"_s], "bottom_left"_s), EXPECTED_CHARS()[tile_id][2]);
        assert_eq(prop(tile["character_indices"_s], "bottom_right"_s), EXPECTED_CHARS()[tile_id][3]);
    }
}

void TestMapTilesetBuilder::test_known_pixels_match_original_extraction() {
    Ref<Image> image = _load_atlas_image();
    assert_eq(image->get_pixel(0, 0), Color8(53, 40, 121));
    assert_eq(image->get_pixel(0, 1), Color8(0, 0, 0));
    assert_eq(image->get_pixel(7, 0), Color8(0, 0, 0));
    assert_eq(image->get_pixel(15, 15), Color8(53, 40, 121));
    assert_eq(image->get_pixel(Int(16) * 14 + 8, 8), Color8(255, 255, 255));
    assert_eq(image->get_pixel(Int(16) * 17 + 4, 4), Color8(255, 255, 255));
}

void TestMapTilesetBuilder::test_validation_manifest_reports_only_the_driver_recolour_diff() {
    Dictionary manifest = _load_json(MANIFEST_PATH);
    Dictionary compare = prop(manifest["validation"_s], "pixel_compare"_s).to<Dictionary>();
    assert_eq(_to_int_array(compare["generated_size"_s].to<Array>()), array({2496, 2496}));
    assert_eq(_to_int_array(compare["reference_size"_s].to<Array>()), array({2496, 2496}));
    assert_true(compare["geometry_ok"_s].to<bool>());
    assert_eq(to_int(compare["total_pixels"_s]), 6230016);
    assert_eq(to_int(compare["different_pixels"_s]), ERWARTETE_ABWEICHUNG, "twna Z. 471 POKE51211,8 -- neun Felder der Kachel 11"_s);
    assert_eq(to_int(compare["identical_pixels"_s]), 6230016 - ERWARTETE_ABWEICHUNG);
    assert_true(truthy(compare["driver_diff_ok"_s]), "die Abweichung muss die erwartete sein, nicht irgendeine"_s);
    assert_eq(to_int(compare["expected_driver_diff_pixels"_s]), ERWARTETE_ABWEICHUNG);
    // Weiss (255,255,255) gegen Braun (111,79,37): der groesste Kanalabstand
    // ist 255-37. Ohne diese Zeile waere der Test auch fuer eine
    // Abweichung derselben Groesse in einer anderen Farbe gruen.
    assert_eq(to_int(compare["max_rgb_delta"_s]), 218);
}

void TestMapTilesetBuilder::test_the_recoloured_tile_is_the_nine_bridges_over_the_rivers() {
    Ref<MapLoader> loader = make<MapLoader>();
    Ref<MapData> data = loader->load_from_file(WORLD_MAP_PATH);
    assert_true(data != nullptr, loader->last_error);
    TypedArray<Vector2i> bridges;
    for (Int y = 0, y_end = data->get_height(); y < y_end; ++y) {
        for (Int x = 0, x_end = data->get_width(); x < x_end; ++x) {
            if (data->get_tile_id(Vector2i(x, y)) == 11) {
                bridges.append(Vector2i(x, y));
            }
        }
    }
    assert_eq(bridges.size(), KACHEL_11_FELDER);
    for (Vector2i cell : bridges) {
        assert_eq(data->get_tile_id(cell + Vector2i(0, -1)), FLUSS_TILE_ID, "Bruecke %s -- noerdlich muss der Fluss liegen"_s % cell);
        assert_eq(data->get_tile_id(cell + Vector2i(0, 1)), FLUSS_TILE_ID, "Bruecke %s -- suedlich muss der Fluss liegen"_s % cell);
        // Bewegliches Pruefmass: waere die Kachel selbst Wasser, waere der
        // Test oben auch fuer neun beliebige Flussfelder gruen.
        assert_ne(data->get_tile_id(cell + Vector2i(-1, 0)), FLUSS_TILE_ID, "Bruecke %s -- westlich muss Land liegen"_s % cell);
        assert_ne(data->get_tile_id(cell + Vector2i(1, 0)), FLUSS_TILE_ID, "Bruecke %s -- oestlich muss Land liegen"_s % cell);
    }
}

void TestMapTilesetBuilder::test_world_map_json_is_unchanged_and_contains_24336_fields() {
    assert_eq(FileAccess::get_sha256(WORLD_MAP_PATH), WORLD_MAP_SHA256);
    Ref<MapLoader> loader = make<MapLoader>();
    Ref<MapData> data = loader->load_from_file(WORLD_MAP_PATH);
    assert_true(data != nullptr, loader->last_error);
    assert_eq(data->get_width() * data->get_height(), 24336);
}

void TestMapTilesetBuilder::test_world_map_scene_uses_original_tiles_and_debug_scene_uses_color_mode() {
    Ref<PackedScene> world_scene = cast<PackedScene>(load("res://scenes/map/world_map.tscn"_s));
    Ref<PackedScene> debug_scene = cast<PackedScene>(load("res://scenes/map/world_map_debug.tscn"_s));
    assert_true(world_scene != nullptr);
    assert_true(debug_scene != nullptr);
    Ref<WorldMapView> world = cast<WorldMapView>(world_scene->instantiate());
    Ref<WorldMapDebugView> debug = cast<WorldMapDebugView>(debug_scene->instantiate());
    assert_eq(world->tileset_mode, MapTilesetBuilder::Mode::ORIGINAL_TILES);
    assert_eq(debug->tileset_mode, MapTilesetBuilder::Mode::DEBUG_COLORS);
    assert_true(world->use_original_viewport);
    assert_true(
        world->has_node("IngameScreen/ContentRoot/GameViewportContainer/ActorLayer"_s),
        "ActorLayer sollte unter IngameScreen/ContentRoot/GameViewportContainer liegen"_s);
    assert_false(world->has_node("WorldPlayerMarker"_s));
    assert_true(debug->has_node("WorldPlayerMarker"_s));
    world->free();
    debug->free();
}

void TestMapTilesetBuilder::test_actor_tilesheet_exists_and_has_expected_size() {
    assert_true(FileAccess::file_exists(ACTOR_ATLAS_PATH), "Akteur-Tilesheet fehlt"_s);
    Ref<Texture2D> texture = cast<Texture2D>(load(ACTOR_ATLAS_PATH));
    assert_true(texture != nullptr, "Akteur-Tilesheet konnte nicht als Texture2D geladen werden"_s);
    Ref<Image> image = texture->get_image();
    assert_true(image != nullptr, "Akteur-Tilesheet lieferte kein Image"_s);
    // Sechs Spalten seit Nr. 285: 27-31 plus die liegende Figur 26.
    assert_eq(image->get_width(), 96);
    assert_eq(image->get_height(), 16);
}

void TestMapTilesetBuilder::test_actor_tileset_has_six_tiles_and_appended_atlas_mapping() {
    Ref<TileSet> tile_set = MapTilesetBuilder::build_actor_tileset(16);
    assert_true(tile_set != nullptr, "Akteur-TileSet konnte nicht erstellt werden"_s);
    assert_eq(tile_set->tile_size, Vector2i(16, 16));
    Ref<TileSetAtlasSource> source = cast<TileSetAtlasSource>(tile_set->get_source(MapTilesetBuilder::SOURCE_ID));
    assert_true(source != nullptr, "Akteur-TileSet hat keine Atlasquelle"_s);
    assert_eq(source->texture_region_size, Vector2i(16, 16));
    assert_eq(source->get_tiles_count(), 6);
    for (Int atlas_x = 0; atlas_x < 6; ++atlas_x) {
        assert_true(source->has_tile(Vector2i(atlas_x, 0)), "Atlas-X fuer Akteur %d fehlt"_s % atlas_x);
    }
    // Die Fortbewegungsarten liegen unveraendert auf 0-4 ...
    for (Int atlas_x = 0; atlas_x < 5; ++atlas_x) {
        assert_eq(MapTilesetBuilder::get_actor_atlas_x_for_graphic_id(27 + atlas_x), atlas_x);
    }
    // ... und 26 haengt HINTEN an, nicht vorn (Nr. 285).
    assert_eq(MapTilesetBuilder::get_actor_atlas_x_for_graphic_id(26), 5);
}

void TestMapTilesetBuilder::test_actor_manifest_contains_source_hashes_and_dschwen_palette() {
    Dictionary manifest = _load_json(ACTOR_MANIFEST_PATH);
    assert_eq(manifest["palette_profile"_s], "dschwen"_s);
    assert_eq(prop(manifest["converter"_s], "name"_s), "extract_world_actor_tiles.py"_s);
    assert_false(str(prop(manifest["converter"_s], "version"_s)).is_empty());
    assert_true(invoke(manifest["sources"_s], "has"_s, "source/full/ddd.chra.prg"_s).to<bool>());
    assert_true(invoke(manifest["sources"_s], "has"_s, "source/full/ddd.code.prg"_s).to<bool>());
    assert_true(invoke(manifest["sources"_s], "has"_s, "reverse-engineering-dschwen/res/palette.json"_s).to<bool>());
    assert_eq(manifest["background_color_index"_s], 0);
    assert_eq(_to_int_array(prop(manifest["dschwen_rgb_palette"_s][0], "rgb"_s).to<Array>()), array({0, 0, 0}));
    assert_eq(_to_int_array(prop(manifest["dschwen_rgb_palette"_s][1], "rgb"_s).to<Array>()), array({255, 255, 255}));
}

void TestMapTilesetBuilder::test_actor_metadata_contains_graphic_ids_color_indices_and_character_order() {
    Dictionary metadata = _load_json(ACTOR_METADATA_PATH);
    assert_eq(metadata["actor_tile_count"_s], 6);
    assert_eq(prop(metadata["tile_size"_s], "width"_s), 16);
    assert_eq(prop(metadata["tile_size"_s], "height"_s), 16);
    assert_eq(prop(metadata["atlas_size"_s], "width"_s), 96);
    assert_eq(prop(metadata["atlas_size"_s], "height"_s), 16);
    Array actors = metadata["actors"_s].to<Array>();
    assert_eq(actors.size(), 6);
    for (Int atlas_x = 0; atlas_x < 6; ++atlas_x) {
        Dictionary actor = actors[atlas_x].to<Dictionary>();
        assert_eq(actor["graphic_id"_s], EXPECTED_ACTOR_GRAPHIC_IDS()[atlas_x]);
        assert_eq(prop(actor["atlas_position"_s], "x"_s), atlas_x);
        assert_eq(prop(actor["atlas_position"_s], "y"_s), 0);
        assert_eq(actor["foreground_color_index"_s], EXPECTED_ACTOR_COLOR_INDICES()[atlas_x]);
        assert_true(actor["foreground_color_index"_s] >= 0 && actor["foreground_color_index"_s] <= 15);
        assert_eq(actor["background_color_index"_s], 0);
        assert_eq(actor["character_order"_s], array({"top_left"_s, "top_right"_s, "bottom_left"_s, "bottom_right"_s}));
        assert_eq(prop(actor["character_indices"_s], "top_left"_s), EXPECTED_ACTOR_CHARS()[atlas_x][0]);
        assert_eq(prop(actor["character_indices"_s], "top_right"_s), EXPECTED_ACTOR_CHARS()[atlas_x][1]);
        assert_eq(prop(actor["character_indices"_s], "bottom_left"_s), EXPECTED_ACTOR_CHARS()[atlas_x][2]);
        assert_eq(prop(actor["character_indices"_s], "bottom_right"_s), EXPECTED_ACTOR_CHARS()[atlas_x][3]);
    }
}

static const ClassBinder<TestMapTilesetBuilder> binder_TestMapTilesetBuilder(
    "TestMapTilesetBuilder", "res://tests/test_map_tileset_builder.gd", [](ClassInfo& c) {
        c.test(
            "test_build_placeholder_tileset_has_expected_source_and_tiles",
            &TestMapTilesetBuilder::test_build_placeholder_tileset_has_expected_source_and_tiles);
        c.test(
            "test_build_placeholder_tileset_uses_requested_tile_size",
            &TestMapTilesetBuilder::test_build_placeholder_tileset_uses_requested_tile_size);
        c.test(
            "test_original_tilesheet_exists_and_has_expected_size",
            &TestMapTilesetBuilder::test_original_tilesheet_exists_and_has_expected_size);
        c.test(
            "test_original_tileset_maps_ground_tiles_directly_and_appends_markers",
            &TestMapTilesetBuilder::test_original_tileset_maps_ground_tiles_directly_and_appends_markers);
        c.test(
            "test_marker_colours_resolve_to_distinct_atlas_columns",
            &TestMapTilesetBuilder::test_marker_colours_resolve_to_distinct_atlas_columns);
        c.test("test_animated_tiles_have_expected_frame_counts", &TestMapTilesetBuilder::test_animated_tiles_have_expected_frame_counts);
        c.test(
            "test_lava_tile_reuses_shoal_water_animation_frame_count",
            &TestMapTilesetBuilder::test_lava_tile_reuses_shoal_water_animation_frame_count);
        c.test("test_non_animated_tiles_have_single_frame", &TestMapTilesetBuilder::test_non_animated_tiles_have_single_frame);
        c.test(
            "test_build_tileset_modes_separate_original_and_debug",
            &TestMapTilesetBuilder::test_build_tileset_modes_separate_original_and_debug);
        c.test(
            "test_manifest_contains_required_source_and_converter_metadata",
            &TestMapTilesetBuilder::test_manifest_contains_required_source_and_converter_metadata);
        c.test(
            "test_manifest_records_dschwen_palette_rgb_values", &TestMapTilesetBuilder::test_manifest_records_dschwen_palette_rgb_values);
        c.test(
            "test_tile_metadata_contains_all_ids_color_indices_and_character_order",
            &TestMapTilesetBuilder::test_tile_metadata_contains_all_ids_color_indices_and_character_order);
        c.test("test_known_pixels_match_original_extraction", &TestMapTilesetBuilder::test_known_pixels_match_original_extraction);
        c.test(
            "test_validation_manifest_reports_only_the_driver_recolour_diff",
            &TestMapTilesetBuilder::test_validation_manifest_reports_only_the_driver_recolour_diff);
        c.test(
            "test_the_recoloured_tile_is_the_nine_bridges_over_the_rivers",
            &TestMapTilesetBuilder::test_the_recoloured_tile_is_the_nine_bridges_over_the_rivers);
        c.test(
            "test_world_map_json_is_unchanged_and_contains_24336_fields",
            &TestMapTilesetBuilder::test_world_map_json_is_unchanged_and_contains_24336_fields);
        c.test(
            "test_world_map_scene_uses_original_tiles_and_debug_scene_uses_color_mode",
            &TestMapTilesetBuilder::test_world_map_scene_uses_original_tiles_and_debug_scene_uses_color_mode);
        c.test(
            "test_actor_tilesheet_exists_and_has_expected_size", &TestMapTilesetBuilder::test_actor_tilesheet_exists_and_has_expected_size);
        c.test(
            "test_actor_tileset_has_six_tiles_and_appended_atlas_mapping",
            &TestMapTilesetBuilder::test_actor_tileset_has_six_tiles_and_appended_atlas_mapping);
        c.test(
            "test_actor_manifest_contains_source_hashes_and_dschwen_palette",
            &TestMapTilesetBuilder::test_actor_manifest_contains_source_hashes_and_dschwen_palette);
        c.test(
            "test_actor_metadata_contains_graphic_ids_color_indices_and_character_order",
            &TestMapTilesetBuilder::test_actor_metadata_contains_graphic_ids_color_indices_and_character_order);
    });

}  // namespace ddd
