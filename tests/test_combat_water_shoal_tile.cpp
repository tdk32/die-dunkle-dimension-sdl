// Uebersetzt aus tests/test_combat_water_shoal_tile.gd
#include "tests/suite.h"

#include "game/combat/combat_map_data.h"
#include "game/combat/combat_map_loader.h"
#include "game/combat/combat_tileset_builder.h"
#include "game/map/world_tile_types.h"
#include "game/world/world_encounter_data.h"

namespace ddd {

// Prueft TERRAIN_WATER_SHOAL im Kampf-Tileset explizit (Stufe 8, siehe
// docs/combat_visual_five_issue_reproduction.md Punkt D). Ergebnis der
// Reproduktion dieser Sitzung: die Terrain-Textur selbst war nie
// fehlerhaft -- das beobachtete Magenta-Schachbrett war der WASSERMANN-
// Grafikplatzhalter (siehe test_combat_wassermann_visual_mapping.gd).
// Diese Suite sichert trotzdem explizit ab, dass TERRAIN_WATER_SHOAL
// korrekt im Atlas vorhanden ist und NICHT als Godot-"fehlende Textur"
// (Magenta/Schwarz-Schachbrett) gerendert wird.
class TestCombatWaterShoalTile : public McpTestSuite {
    DDD_CLASS(TestCombatWaterShoalTile, McpTestSuite)
public:
    static constexpr Color PLACEHOLDER_MAGENTA = Color(1.0, 0.0, 1.0);

    String suite_name() override;
    void test_shoal_tile_metadata_present();
    void test_shoal_tile_has_valid_atlas_region();
    void test_shoal_tile_pixels_are_not_missing_texture_placeholder();
    void test_shoal_used_in_bridge_water_strip();
    void test_shoal_tile_is_animated_with_eight_frames();
    void test_all_four_animated_combat_tiles_have_expected_frame_counts();
    void test_non_animated_combat_tiles_have_single_frame();
    void test_lava_reuses_shoal_animation_frame_count();
};

String TestCombatWaterShoalTile::suite_name() {
    return "combat_water_shoal_tile"_s;
}

// Metadaten fuer TERRAIN_WATER_SHOAL (original_tile_id=2) sind vorhanden.
void TestCombatWaterShoalTile::test_shoal_tile_metadata_present() {
    Dictionary tile = CombatTilesetBuilder::get_tile_metadata(WorldTileTypes::Id::TERRAIN_WATER_SHOAL);
    assert_false(tile.is_empty(), "TERRAIN_WATER_SHOAL muss im Kampf-Tileset gefuehrt werden"_s);
    assert_eq(to_string(tile["combat_role"_s]), "water_and_bridge_template_obstacle"_s);
    assert_eq(to_string(tile["confidence"_s]), "confirmed"_s);
}

// Atlasposition ist gueltig und liefert im gebauten TileSet ein echtes Tile.
void TestCombatWaterShoalTile::test_shoal_tile_has_valid_atlas_region() {
    Int atlas_x = CombatTilesetBuilder::get_atlas_x_for_original_tile_id(WorldTileTypes::Id::TERRAIN_WATER_SHOAL);
    assert_true(atlas_x >= 0, "Atlasposition fuer TERRAIN_WATER_SHOAL muss aufloesbar sein"_s);
    Ref<TileSet> tile_set = CombatTilesetBuilder::build_tileset();
    assert_true(tile_set != nullptr);
    Ref<TileSetAtlasSource> source = cast<TileSetAtlasSource>(tile_set->get_source(CombatTilesetBuilder::SOURCE_ID));
    assert_true(source != nullptr);
    assert_true(source->has_tile(Vector2i(atlas_x, 0)), "TileSet muss an der Shoal-Atlasposition ein echtes Tile besitzen"_s);
}

// Direkte Pixelpruefung des Atlas-PNGs: die Shoal-Kachel darf NICHT das
// Godot-"fehlende Textur"-Muster (Magenta/Schwarz-Schachbrett) zeigen --
// dasselbe Muster, das faelschlich als Terrain-Fehler gedeutet wurde
// (siehe combat_actors.json "unresolved_placeholder", Atlasposition x=40,
// verifiziert als exakt (255,0,255)/(0,0,0) im 50/50-Verhaeltnis).
void TestCombatWaterShoalTile::test_shoal_tile_pixels_are_not_missing_texture_placeholder() {
    Dictionary tile = CombatTilesetBuilder::get_tile_metadata(WorldTileTypes::Id::TERRAIN_WATER_SHOAL);
    assert_false(tile.is_empty());
    Int atlas_x = to_int(tile["atlas_position"_s]["x"_s]);
    Ref<Image> image = make<Image>();
    Int error = image->load("res://assets/combat/tiles/combat_tiles_16x16.png"_s);
    assert_eq(error, OK, "Kampf-Tile-Atlas muss ladbar sein"_s);
    Int tile_size = to_int(tile["width"_s]);
    bool found_non_placeholder_pixel = false;
    for (Int y = 0, y_end = tile_size; y < y_end; ++y) {
        for (Int x = 0, x_end = tile_size; x < x_end; ++x) {
            Color pixel = image->get_pixel(atlas_x * tile_size + x, y);
            assert_false(
                pixel.is_equal_approx(PLACEHOLDER_MAGENTA),
                "Shoal-Kachel enthaelt einen Magenta-Platzhalterpixel bei (%d,%d)"_s % array({x, y}));
            if (!pixel.is_equal_approx(Color::BLACK)) {
                found_non_placeholder_pixel = true;
            }
        }
    }
    assert_true(found_non_placeholder_pixel, "Shoal-Kachel darf nicht komplett leer/schwarz sein"_s);
}

// Korrekte Verwendung im Kampf: Wasser- und Bruecken-Vorlage setzen Shoal
// an den quellcodebelegten Positionen (Regressionsschutz, ergaenzt
// test_combat_water_template_edges.gd/test_combat_bridge_template_edges.gd).
void TestCombatWaterShoalTile::test_shoal_used_in_bridge_water_strip() {
    Ref<WorldEncounterData> encounter = make<WorldEncounterData>("shoal_bridge_test"_s);
    encounter->enemy_name = "Brueckentrolle"_s;
    encounter->enemy_count = 2;
    encounter->terrain_id = WorldTileTypes::Id::TERRAIN_BRIDGE;
    encounter->world_position = Vector2i(58, 84);
    encounter->player_level = 1;
    Ref<CombatMapLoader> loader = make<CombatMapLoader>();
    Ref<CombatMapData> map_data = loader->build_for_encounter(encounter, WorldTileTypes::TravelMode::FOOT, make<RandomNumberGenerator>());
    assert_true(map_data != nullptr);
    assert_eq(map_data->tiles[0][5], WorldTileTypes::Id::TERRAIN_WATER_SHOAL);
}

// --- Wasser-/Lava-Animation (siehe docs/water_animation_original_analysis.md,
// tools/extract_combat_water_lava_animation.py) ---
//
// Live per vice-mcp waehrend eines aktiven Bruecken-Kampfes entdeckt: das
// Zeichen-RAM fuer Zeichen 71 (Bestandteil von TERRAIN_WATER_SHOAL) aendert
// sich zwischen zwei Messungen im Sekundenabstand -- der Kampfbildschirm
// animiert Wasser/Untiefe/Lava wie die Weltkarte. Werte identisch zu
// MapTilesetBuilder.ANIMATED_TILE_FRAME_COUNTS, da derselbe
// Original-Zeichensatz/-Algorithmus.

void TestCombatWaterShoalTile::test_shoal_tile_is_animated_with_eight_frames() {
    Ref<TileSet> tile_set = CombatTilesetBuilder::build_tileset();
    assert_true(tile_set != nullptr);
    Ref<TileSetAtlasSource> source = cast<TileSetAtlasSource>(tile_set->get_source(CombatTilesetBuilder::SOURCE_ID));
    Int atlas_x = CombatTilesetBuilder::get_atlas_x_for_original_tile_id(WorldTileTypes::Id::TERRAIN_WATER_SHOAL);
    Vector2i coords = Vector2i(atlas_x, 0);
    assert_eq(source->get_tile_animation_frames_count(coords), 8);
    assert_eq(source->get_tile_animation_columns(coords), 1);
    for (Int frame_index = 0; frame_index < 8; ++frame_index) {
        // is_equal_approx statt assert_eq: TileData speichert die Framedauer
        // als 32-Bit-Float, 12.0/50.0 rundet dabei sichtbar (siehe
        // test_map_tileset_builder.gd fuer denselben dokumentierten Grund).
        double actual = source->get_tile_animation_frame_duration(coords, frame_index);
        assert_true(
            is_equal_approx(actual, CombatTilesetBuilder::ANIMATION_FRAME_DURATION_SECONDS),
            "Shoal-Tile Frame %d: %s"_s % array({frame_index, actual}));
    }
}

// Tiefes Wasser (Tile 0) hat 16 Frames (gekoppelte Zeichenpaare 65-68),
// flaches Wasser und Lava je 8 -- identisch zur Weltkarte.
void TestCombatWaterShoalTile::test_all_four_animated_combat_tiles_have_expected_frame_counts() {
    Ref<TileSet> tile_set = CombatTilesetBuilder::build_tileset();
    Ref<TileSetAtlasSource> source = cast<TileSetAtlasSource>(tile_set->get_source(CombatTilesetBuilder::SOURCE_ID));
    for (Int original_tile_id : each<Int>(CombatTilesetBuilder::ANIMATED_TILE_FRAME_COUNTS().keys())) {
        Int atlas_x = CombatTilesetBuilder::get_atlas_x_for_original_tile_id(original_tile_id);
        Vector2i coords = Vector2i(atlas_x, 0);
        Int expected = CombatTilesetBuilder::ANIMATED_TILE_FRAME_COUNTS()[original_tile_id].to<Int>();
        assert_eq(source->get_tile_animation_frames_count(coords), expected, "Original-Tile-ID %d"_s % original_tile_id);
    }
}

// Nicht-animierte Kacheln (z.B. Bruecke=11) duerfen weiterhin nur genau
// einen Frame haben -- die Animation darf sich nicht ausweiten.
void TestCombatWaterShoalTile::test_non_animated_combat_tiles_have_single_frame() {
    Ref<TileSet> tile_set = CombatTilesetBuilder::build_tileset();
    Ref<TileSetAtlasSource> source = cast<TileSetAtlasSource>(tile_set->get_source(CombatTilesetBuilder::SOURCE_ID));
    for (Int original_tile_id : WorldTileTypes::get_all_ids()) {
        if (CombatTilesetBuilder::ANIMATED_TILE_FRAME_COUNTS().has(original_tile_id)) {
            continue;
        }
        Int atlas_x = CombatTilesetBuilder::get_atlas_x_for_original_tile_id(original_tile_id);
        assert_eq(source->get_tile_animation_frames_count(Vector2i(atlas_x, 0)), 1, "Original-Tile-ID %d"_s % original_tile_id);
    }
}

// Lava (Tile 10) verwendet dieselben Zeichen wie Untiefe (Tile 2) --
// dieselbe Framezahl, keine eigene Lava-Animation (siehe
// docs/water_animation_original_analysis.md).
void TestCombatWaterShoalTile::test_lava_reuses_shoal_animation_frame_count() {
    assert_eq(
        CombatTilesetBuilder::ANIMATED_TILE_FRAME_COUNTS()[10].to<Int>(), CombatTilesetBuilder::ANIMATED_TILE_FRAME_COUNTS()[2].to<Int>());
}

static const ClassBinder<TestCombatWaterShoalTile> binder_TestCombatWaterShoalTile(
    "TestCombatWaterShoalTile", "res://tests/test_combat_water_shoal_tile.gd", [](ClassInfo& c) {
        c.test("test_shoal_tile_metadata_present", &TestCombatWaterShoalTile::test_shoal_tile_metadata_present);
        c.test("test_shoal_tile_has_valid_atlas_region", &TestCombatWaterShoalTile::test_shoal_tile_has_valid_atlas_region);
        c.test(
            "test_shoal_tile_pixels_are_not_missing_texture_placeholder",
            &TestCombatWaterShoalTile::test_shoal_tile_pixels_are_not_missing_texture_placeholder);
        c.test("test_shoal_used_in_bridge_water_strip", &TestCombatWaterShoalTile::test_shoal_used_in_bridge_water_strip);
        c.test("test_shoal_tile_is_animated_with_eight_frames", &TestCombatWaterShoalTile::test_shoal_tile_is_animated_with_eight_frames);
        c.test(
            "test_all_four_animated_combat_tiles_have_expected_frame_counts",
            &TestCombatWaterShoalTile::test_all_four_animated_combat_tiles_have_expected_frame_counts);
        c.test(
            "test_non_animated_combat_tiles_have_single_frame",
            &TestCombatWaterShoalTile::test_non_animated_combat_tiles_have_single_frame);
        c.test("test_lava_reuses_shoal_animation_frame_count", &TestCombatWaterShoalTile::test_lava_reuses_shoal_animation_frame_count);
    });

}  // namespace ddd
