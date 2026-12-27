// Uebersetzt aus tests/test_combat_bridge_color_mapping.gd
#include "tests/suite.h"

#include "game/combat/combat_tileset_builder.h"
#include "game/map/world_tile_types.h"

namespace ddd {

// Prueft die Bruecken-Deckfarbe (Stufe 10/11, siehe
// docs/combat_bridge_color_analysis.md): DDD-Quellcode.bas Z. 0/471
// ("GOSUB471"/"POKE51211,8") ueberschreibt den rohen Farbtabellenwert
// (1/Weiss) unbedingt vor jedem Kampf auf 8/Orange -- der rohe
// ddd.code.prg-Wert ist zur Laufzeit nie sichtbar. Sowohl Metadaten
// (combat_tiles.json) als auch der tatsaechliche Atlas-PNG-Inhalt muessen
// den korrigierten Wert widerspiegeln (siehe
// tools/extract_combat_tiles.py RUNTIME_COLOR_OVERRIDES).
class TestCombatBridgeColorMapping : public McpTestSuite {
    DDD_CLASS(TestCombatBridgeColorMapping, McpTestSuite)
public:
    static const Color& DSCHWEN_ORANGE();
    static const Color& DSCHWEN_WHITE();

    String suite_name() override;
    void test_bridge_deck_color_index_is_orange();
    void test_palette_index_eight_is_orange();
    void test_bridge_deck_atlas_pixels_are_orange_not_white();
};

const Color& TestCombatBridgeColorMapping::DSCHWEN_ORANGE() {
    static const Color value = Color8(111, 79, 37);
    return value;
}

const Color& TestCombatBridgeColorMapping::DSCHWEN_WHITE() {
    static const Color value = Color8(255, 255, 255);
    return value;
}

String TestCombatBridgeColorMapping::suite_name() {
    return "combat_bridge_color_mapping"_s;
}

// Metadaten: Bruecken-Decke (original_tile_id=11) hat Farbindex 8
// (Orange), nicht mehr 1 (Weiss).
void TestCombatBridgeColorMapping::test_bridge_deck_color_index_is_orange() {
    Dictionary tile = CombatTilesetBuilder::get_tile_metadata(WorldTileTypes::Id::TERRAIN_BRIDGE);
    assert_false(tile.is_empty());
    assert_eq(
        to_int(tile["foreground_color_index"_s]), 8,
        "Bruecken-Decke muss Farbindex 8 (Orange) verwenden, siehe docs/combat_bridge_color_analysis.md"_s);
}

// Palette: Index 8 der dschwen-Palette ist tatsaechlich "orange" mit den
// erwarteten RGB-Werten (Regressionsschutz gegen eine falsche
// Paletten-Zuordnung).
void TestCombatBridgeColorMapping::test_palette_index_eight_is_orange() {
    Dictionary data = CombatTilesetBuilder::load_data();
    Array palette = data["palette"_s].to<Array>();
    Dictionary entry = palette[8].to<Dictionary>();
    assert_eq(to_string(entry["name"_s]), "orange"_s);
    Array rgb = entry["rgb"_s].to<Array>();
    assert_eq(array({to_int(rgb[0]), to_int(rgb[1]), to_int(rgb[2])}), array({111, 79, 37}));
}

// Atlas-PNG: die tatsaechlich gerenderten Pixel der Bruecken-Decke-Kachel
// sind orange, nicht mehr weiss -- die reine JSON-Korrektur allein reicht
// nicht, da CombatTilesetBuilder eine vorgerenderte PNG laedt (siehe
// tools/extract_combat_tiles.py, keine Laufzeit-Neueinfaerbung).
void TestCombatBridgeColorMapping::test_bridge_deck_atlas_pixels_are_orange_not_white() {
    Dictionary tile = CombatTilesetBuilder::get_tile_metadata(WorldTileTypes::Id::TERRAIN_BRIDGE);
    Int atlas_x = to_int(tile["atlas_position"_s]["x"_s]);
    Int tile_size = to_int(tile["width"_s]);
    Ref<Image> image = make<Image>();
    Int error = image->load("res://assets/combat/tiles/combat_tiles_16x16.png"_s);
    assert_eq(error, OK);
    bool found_orange = false;
    bool found_white = false;
    for (Int y = 0, y_end = tile_size; y < y_end; ++y) {
        for (Int x = 0, x_end = tile_size; x < x_end; ++x) {
            Color pixel = image->get_pixel(atlas_x * tile_size + x, y);
            if (pixel.is_equal_approx(DSCHWEN_ORANGE())) {
                found_orange = true;
            }
            if (pixel.is_equal_approx(DSCHWEN_WHITE())) {
                found_white = true;
            }
        }
    }
    assert_true(found_orange, "Bruecken-Decke-Kachel muss orange Pixel enthalten"_s);
    assert_false(found_white, "Bruecken-Decke-Kachel darf keine weissen Pixel mehr enthalten (alter, unkorrigierter Wert)"_s);
}

static const ClassBinder<TestCombatBridgeColorMapping> binder_TestCombatBridgeColorMapping(
    "TestCombatBridgeColorMapping", "res://tests/test_combat_bridge_color_mapping.gd", [](ClassInfo& c) {
        c.test("test_bridge_deck_color_index_is_orange", &TestCombatBridgeColorMapping::test_bridge_deck_color_index_is_orange);
        c.test("test_palette_index_eight_is_orange", &TestCombatBridgeColorMapping::test_palette_index_eight_is_orange);
        c.test(
            "test_bridge_deck_atlas_pixels_are_orange_not_white",
            &TestCombatBridgeColorMapping::test_bridge_deck_atlas_pixels_are_orange_not_white);
    });

}  // namespace ddd
