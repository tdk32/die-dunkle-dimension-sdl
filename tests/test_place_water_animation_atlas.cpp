// Uebersetzt aus tests/test_place_water_animation_atlas.gd
#include "tests/suite.h"

#include "game/cities/city_map_renderer.h"
#include "game/locations/tile_atlas_catalog.h"
#include "game/magic_orders/magic_order_tile_catalog.h"
#include "game/map/map_tileset_builder.h"

namespace ddd {

// Abweichung Nr. 378: Wasser, Lava und Zaubermauer bewegen sich auch in
// Tempel, Turm, Schaedelfeste und Burg Fulgar. Der Interrupt des Originals
// schiebt die Zeichen 65-72 dort genauso alle zwoelf Takte wie in den Staedten.
//
// Regel wie in `test_city_water_animation_atlas.gd`: Pixelzeile `y` eines
// Bildes ist Pixelzeile `y-1` des Bildes davor.
class TestPlaceWaterAnimationAtlas : public McpTestSuite {
    DDD_CLASS(TestPlaceWaterAnimationAtlas, McpTestSuite)
public:
    static constexpr Int TILE_SIZE = 16;
    static constexpr Int CHARACTER_SIZE = 8;
    // Atlas -> Anzahl der Orte darin.
    static const Dictionary& ATLASES();

    String suite_name() override;
    Ref<Image> _image(String path);
    Rect2i _character_region(Int tile_id, Int row, Int quadrant, Int first_y, Int height);
    bool _is_scrolled(Ref<Image> image, Int tile_id, Int row);
    void test_every_atlas_has_sixteen_rows_per_place();
    void test_every_frame_is_the_previous_one_scrolled_by_one_row();
    void test_the_tower_starts_below_the_frames_of_the_temple();
    void test_the_tilesets_play_the_frames_at_the_original_speed();
};

const Dictionary& TestPlaceWaterAnimationAtlas::ATLASES() {
    static const Dictionary value = dict(
        {{"res://assets/generated/magic_orders/magic_order_tiles.png"_s, 2},
         {"res://assets/generated/skull_keep/skull_keep_tiles.png"_s, 1},
         {"res://assets/generated/fire_castle/fire_castle_tiles.png"_s, 1}});
    return value;
}

String TestPlaceWaterAnimationAtlas::suite_name() {
    return "place_water_animation_atlas"_s;
}

Ref<Image> TestPlaceWaterAnimationAtlas::_image(String path) {
    Ref<Texture2D> texture = cast<Texture2D>(ResourceLoader::load(path, "Texture2D"_s, ResourceLoader::CACHE_MODE_IGNORE_DEEP));
    return texture == nullptr ? Ref<Image>(nullptr) : texture->get_image();
}

Rect2i TestPlaceWaterAnimationAtlas::_character_region(Int tile_id, Int row, Int quadrant, Int first_y, Int height) {
    Int x = tile_id * TILE_SIZE + quadrant % 2 * CHARACTER_SIZE;
    Int y = row * TILE_SIZE + Int(quadrant / 2.0) * CHARACTER_SIZE + first_y;
    return Rect2i(x, y, CHARACTER_SIZE, height);
}

bool TestPlaceWaterAnimationAtlas::_is_scrolled(Ref<Image> image, Int tile_id, Int row) {
    for (Int quadrant = 0; quadrant < 4; ++quadrant) {
        Ref<Image> before = image->get_region(_character_region(tile_id, row, quadrant, 0, CHARACTER_SIZE - 1));
        Ref<Image> after = image->get_region(_character_region(tile_id, row + 1, quadrant, 1, CHARACTER_SIZE - 1));
        if (before->get_data() != after->get_data()) {
            return false;
        }
    }
    return true;
}

void TestPlaceWaterAnimationAtlas::test_every_atlas_has_sixteen_rows_per_place() {
    for (String path : each<String>(ATLASES().keys())) {
        Ref<Image> image = _image(path);
        assert_true(image != nullptr, "%s ist ladbar"_s % path);
        if (image == nullptr) {
            continue;
        }
        Int places = ATLASES()[path].to<Int>();
        assert_eq(image->get_height(), places * TileAtlasCatalog::ANIMATED_ROWS_PER_BLOCK * TILE_SIZE, path);
    }
}

void TestPlaceWaterAnimationAtlas::test_every_frame_is_the_previous_one_scrolled_by_one_row() {
    for (String path : each<String>(ATLASES().keys())) {
        Ref<Image> image = _image(path);
        if (image == nullptr) {
            continue;
        }
        Int places = ATLASES()[path].to<Int>();
        for (Int place = 0, place_end = places; place < place_end; ++place) {
            Int base = place * TileAtlasCatalog::ANIMATED_ROWS_PER_BLOCK;
            for (Int tile_id : each<Int>(MapTilesetBuilder::ANIMATED_TILE_FRAME_COUNTS().keys())) {
                Int frames = MapTilesetBuilder::ANIMATED_TILE_FRAME_COUNTS()[tile_id].to<Int>();
                for (Int frame = 0, frame_end = frames - 1; frame < frame_end; ++frame) {
                    assert_true(
                        _is_scrolled(image, tile_id, base + frame),
                        "%s, Ort %d, Kachel %d, Bild %d"_s % array({path, place, tile_id, frame}));
                }
                Ref<Image> first = image->get_region(Rect2i(tile_id * TILE_SIZE, base * TILE_SIZE, TILE_SIZE, TILE_SIZE));
                Ref<Image> second = image->get_region(Rect2i(tile_id * TILE_SIZE, (base + 1) * TILE_SIZE, TILE_SIZE, TILE_SIZE));
                assert_true(first->get_data() != second->get_data(), "%s, Ort %d, Kachel %d steht still"_s % array({path, place, tile_id}));
            }
        }
    }
}

void TestPlaceWaterAnimationAtlas::test_the_tower_starts_below_the_frames_of_the_temple() {
    Ref<MagicOrderTileCatalog> catalog = make<MagicOrderTileCatalog>();
    assert_true(catalog->load_default(), catalog->last_error);
    assert_eq(catalog->get_atlas_coords("white_circle"_s, 0).y, 0);
    assert_eq(catalog->get_atlas_coords("black_tower"_s, 0).y, TileAtlasCatalog::ANIMATED_ROWS_PER_BLOCK);
}

// Dass die Szenen diese Bilder benutzen, prueft `location_entry_turn`.
void TestPlaceWaterAnimationAtlas::test_the_tilesets_play_the_frames_at_the_original_speed() {
    for (String path : each<String>(ATLASES().keys())) {
        Ref<CityMapRenderer> renderer = make<CityMapRenderer>();
        Ref<TileSet> tile_set = renderer->build_tileset(
            TILE_SIZE, path, 256, TileAtlasCatalog::ANIMATED_ROWS_PER_BLOCK, MapTilesetBuilder::ANIMATED_TILE_FRAME_COUNTS());
        assert_true(tile_set != nullptr, path);
        if (tile_set == nullptr) {
            continue;
        }
        Ref<TileSetAtlasSource> source = cast<TileSetAtlasSource>(tile_set->get_source(tile_set->get_source_id(0)));
        for (Int tile_id : each<Int>(MapTilesetBuilder::ANIMATED_TILE_FRAME_COUNTS().keys())) {
            Vector2i cell = Vector2i(tile_id, 0);
            assert_eq(
                source->get_tile_animation_frames_count(cell), MapTilesetBuilder::ANIMATED_TILE_FRAME_COUNTS()[tile_id].to<Int>(), path);
            assert_true(is_equal_approx(source->get_tile_animation_frame_duration(cell, 0), 0.2), path);
        }
    }
}

static const ClassBinder<TestPlaceWaterAnimationAtlas> binder_TestPlaceWaterAnimationAtlas(
    "TestPlaceWaterAnimationAtlas", "res://tests/test_place_water_animation_atlas.gd", [](ClassInfo& c) {
        c.test("test_every_atlas_has_sixteen_rows_per_place", &TestPlaceWaterAnimationAtlas::test_every_atlas_has_sixteen_rows_per_place);
        c.test(
            "test_every_frame_is_the_previous_one_scrolled_by_one_row",
            &TestPlaceWaterAnimationAtlas::test_every_frame_is_the_previous_one_scrolled_by_one_row);
        c.test(
            "test_the_tower_starts_below_the_frames_of_the_temple",
            &TestPlaceWaterAnimationAtlas::test_the_tower_starts_below_the_frames_of_the_temple);
        c.test(
            "test_the_tilesets_play_the_frames_at_the_original_speed",
            &TestPlaceWaterAnimationAtlas::test_the_tilesets_play_the_frames_at_the_original_speed);
    });

}  // namespace ddd
