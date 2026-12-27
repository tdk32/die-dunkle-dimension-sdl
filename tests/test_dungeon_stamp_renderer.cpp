// Uebersetzt aus tests/test_dungeon_stamp_renderer.gd
#include "tests/suite.h"

#include "game/dungeon3d/dungeon_catalog.h"
#include "game/dungeon3d/dungeon_cell_data.h"
#include "game/dungeon3d/dungeon_level_data.h"
#include "game/dungeon3d/dungeon_map_data.h"
#include "game/dungeon3d/dungeon_runtime_state.h"
#include "game/dungeon3d/dungeon_stamp_renderer.h"
#include "game/ui/c64_palette.h"

namespace ddd {

// Tests fuer den originalgetreuen 2D-Stempel-Renderer (siehe
// docs/kroloc_castle_stamp_renderer_analysis.md, vollstaendige VICE-
// Disassemblierung von SYS49650). compute_sight_mask() bildet die
// Original-BASIC-Strahlformeln nach (Zeile 308 FRONT/310 LINKS/320
// RECHTS), render_viewport() die Stempeltabelle.
class TestDungeonStampRenderer : public McpTestSuite {
    DDD_CLASS(TestDungeonStampRenderer, McpTestSuite)
public:
    // Abweichung Nr. 375: die Schlussszene beim Hinausklettern, Bildschirm-RAM
    // Zeile 1-22 / Spalte 1-22 aus VICE (`twnm`; `twnp` ist zeichengleich).
    static const TypedArray<String>& EXIT_SCREEN_RAM();
    // Bildschirmspeicher von `twnp` nach Z. 5600 (Nr. 376), Zeile 1-22, Spalte 1-22.
    static const TypedArray<String>& ROOM_SCREEN_RAM();

    String suite_name() override;
    Ref<DungeonLevelData> _make_level(Array tiles);
    void test_front_mask_ring1_detects_wall_directly_ahead();
    void test_front_mask_ring1_true_when_wall_immediately_ahead();
    void test_left_mask_ring1_true_when_no_wall_to_the_left();
    void test_left_mask_ring1_true_when_wall_to_the_left();
    void test_right_mask_ring1_true_when_wall_to_the_right();
    void test_compute_sight_mask_returns_all_fifteen_keys();
    void test_compute_sight_mask_null_level_returns_empty();
    void test_render_viewport_dark_state_is_fully_black();
    void test_render_viewport_returns_correct_pixel_dimensions();
    void test_render_viewport_differs_for_different_masks();
    void test_the_climb_out_view_matches_the_original_screen();
    void test_the_daylight_grows_from_the_top();
    Color _as_rgb8(Color color);
    void test_the_special_room_view_matches_the_original_screen();
    void test_a_far_side_passage_leaves_the_back_wall_standing();
    void _assert_grid(TypedArray<String> rows, Int first_row, Int first_column);
};

String TestDungeonStampRenderer::suite_name() {
    return "dungeon_stamp_renderer"_s;
}

Ref<DungeonLevelData> TestDungeonStampRenderer::_make_level(Array tiles) {
    Int height = tiles.size();
    Int width = invoke(tiles[0], "size"_s).to<Int>();
    Ref<DungeonLevelData> level = make<DungeonLevelData>(0, 1, width, height);
    TypedArray<Ref<DungeonCellData>> cells;
    for (Int row = 0, row_end = height; row < row_end; ++row) {
        for (Int col = 0, col_end = width; col < col_end; ++col) {
            cells.append(make<DungeonCellData>(tiles[row][col].to<Int>(), row, col));
        }
    }
    level->cells = cells;
    return level;
}

void TestDungeonStampRenderer::test_front_mask_ring1_detects_wall_directly_ahead() {
    Ref<DungeonLevelData> level = _make_level(array({array({0, 0, 0}), array({0, 0, 0}), array({1, 0, 0})}));
    // Spieler bei (row=1,col=1), Blickrichtung NORTH -> Zelle (0,1) ist frei,
    // aber (row=1,col=0) waere links -- teste stattdessen WEST-Blick auf die Wand bei (2,0).
    Dictionary mask = DungeonStampRenderer::compute_sight_mask(level, 1, 1, DungeonRuntimeState::Facing::SOUTH);
    // Blick SUED von (1,1): Ring1 = (2,1) = frei(0), Ring2 = (3,1) ausserhalb -> frei standardmaessig
    assert_false(mask["0341"_s].to<bool>());
}

void TestDungeonStampRenderer::test_front_mask_ring1_true_when_wall_immediately_ahead() {
    Ref<DungeonLevelData> level = _make_level(array({array({1, 0, 0}), array({0, 0, 0}), array({0, 0, 0})}));
    Dictionary mask = DungeonStampRenderer::compute_sight_mask(level, 1, 0, DungeonRuntimeState::Facing::NORTH);
    assert_true(mask["0341"_s].to<bool>());
}

void TestDungeonStampRenderer::test_left_mask_ring1_true_when_no_wall_to_the_left() {
    Ref<DungeonLevelData> level = _make_level(array({array({0, 0, 0}), array({0, 0, 0}), array({0, 0, 0})}));
    // Blick NORTH von (1,1): "links" ist WEST, Zelle (1,0) ist frei (0) -> Original-Konvention:
    // Maskenwert true bedeutet "Wand vorhanden" -- hier also false (kein Hindernis).
    Dictionary mask = DungeonStampRenderer::compute_sight_mask(level, 1, 1, DungeonRuntimeState::Facing::NORTH);
    assert_false(mask["0346"_s].to<bool>());
}

void TestDungeonStampRenderer::test_left_mask_ring1_true_when_wall_to_the_left() {
    Ref<DungeonLevelData> level = _make_level(array({array({0, 0, 0}), array({1, 0, 0}), array({0, 0, 0})}));
    Dictionary mask = DungeonStampRenderer::compute_sight_mask(level, 1, 1, DungeonRuntimeState::Facing::NORTH);
    assert_true(mask["0346"_s].to<bool>());
}

void TestDungeonStampRenderer::test_right_mask_ring1_true_when_wall_to_the_right() {
    Ref<DungeonLevelData> level = _make_level(array({array({0, 0, 0}), array({0, 0, 1}), array({0, 0, 0})}));
    Dictionary mask = DungeonStampRenderer::compute_sight_mask(level, 1, 1, DungeonRuntimeState::Facing::NORTH);
    assert_true(mask["034B"_s].to<bool>());
}

void TestDungeonStampRenderer::test_compute_sight_mask_returns_all_fifteen_keys() {
    Ref<DungeonLevelData> level = _make_level(array({array({0, 0, 0}), array({0, 0, 0}), array({0, 0, 0})}));
    Dictionary mask = DungeonStampRenderer::compute_sight_mask(level, 1, 1, DungeonRuntimeState::Facing::NORTH);
    Array expected_keys = array(
        {"0341"_s, "0342"_s, "0343"_s, "0344"_s, "0345"_s, "0346"_s, "0347"_s, "0348"_s, "0349"_s, "034A"_s, "034B"_s, "034C"_s, "034D"_s,
         "034E"_s, "034F"_s});
    for (Variant key : expected_keys) {
        assert_true(mask.has(key), "fehlender Maskenschluessel %s"_s % key);
    }
    assert_eq(mask.size(), 15);
}

void TestDungeonStampRenderer::test_compute_sight_mask_null_level_returns_empty() {
    Dictionary mask = DungeonStampRenderer::compute_sight_mask(nullptr, 0, 0, DungeonRuntimeState::Facing::NORTH);
    assert_true(mask.is_empty());
}

void TestDungeonStampRenderer::test_render_viewport_dark_state_is_fully_black() {
    Ref<ImageTexture> texture = DungeonStampRenderer::render_viewport(Dictionary(), false);
    assert_true(texture != nullptr);
    Ref<Image> image = texture->get_image();
    assert_eq(image->get_pixel(88, 88), Color::BLACK);
}

void TestDungeonStampRenderer::test_render_viewport_returns_correct_pixel_dimensions() {
    Ref<ImageTexture> texture = DungeonStampRenderer::render_viewport(Dictionary(), true);
    Ref<Image> image = texture->get_image();
    assert_eq(image->get_width(), 176);
    assert_eq(image->get_height(), 176);
}

// Original-Asymmetrie (siehe Analysedokument Abschnitt 3, zweifach per
// direkter Live-Disassemblierung von $C1F2 verifiziert): FRONT zeichnet
// bei Wand (mask=true), LINKS/RECHTS zeichnen bei offenem Durchgang
// (mask=false) -- ein voll geschlossener Raum (alle Masken true) darf
// daher an den LINKS-/RECHTS-Positionen NICHTS zeichnen, waehrend FRONT
// dort sehr wohl zeichnet. Test belegt indirekt ueber unterschiedliche
// Pixelmengen, dass render_viewport() bei unterschiedlichen Masken
// unterschiedliche Bilder erzeugt (keine Kroloc-/Schatzhoehle-Regression,
// reiner Rauchtest).
void TestDungeonStampRenderer::test_render_viewport_differs_for_different_masks() {
    Dictionary all_walls;
    Dictionary all_open;
    for (String key : array_of<String>(
             {"0341"_s, "0342"_s, "0343"_s, "0344"_s, "0345"_s, "0346"_s, "0347"_s, "0348"_s, "0349"_s, "034A"_s, "034B"_s, "034C"_s,
              "034D"_s, "034E"_s, "034F"_s})) {
        all_walls.set(key, true);
        all_open.set(key, false);
    }
    Ref<ImageTexture> texture_a = DungeonStampRenderer::render_viewport(all_walls, true);
    Ref<ImageTexture> texture_b = DungeonStampRenderer::render_viewport(all_open, true);
    Ref<Image> image_a = texture_a->get_image();
    Ref<Image> image_b = texture_b->get_image();
    bool found_difference = false;
    for (Int y = 0, y_end = image_a->get_height(); y < y_end; y += 4) {
        for (Int x = 0, x_end = image_a->get_width(); x < x_end; x += 4) {
            if (image_a->get_pixel(x, y) != image_b->get_pixel(x, y)) {
                found_difference = true;
                break;
            }
        }
        if (found_difference) {
            break;
        }
    }
    assert_true(found_difference, "Front-voll-Wand vs. rundum-offen sollten unterschiedliche Bilder ergeben"_s);
}

const TypedArray<String>& TestDungeonStampRenderer::EXIT_SCREEN_RAM() {
    static const TypedArray<String> value =
        array_of<String>({"4a20202020202020202020202020202020202020204b"_s, "494a2020202020202020202020202020202020204b49"_s,
                          "49494a202020202020202020202020202020204b4949"_s, "49494955565556555655565556555655565556494949"_s,
                          "49494957585758575857585758575857585758494949"_s, "49494955565556555655565556555655565556494949"_s,
                          "49494957585758575857585758575857585758494949"_s, "49494955565556595a494949495b5c55565556494949"_s,
                          "49494957585758494949494949494957585758494949"_s, "49494955565556494949494949494955565556494949"_s,
                          "49494957585758494949494949494957585758494949"_s, "49494955565556494949494949494955565556494949"_s,
                          "49494957585758494949494949494957585758494949"_s, "49494955565556494949494949494955565556494949"_s,
                          "49494957585758494949494949494957585758494949"_s, "49494955565556494949494949494955565556494949"_s,
                          "49494957585758494949494949494957585758494949"_s, "49494955565556494c202020204d4955565556494949"_s,
                          "494949575857584c2020202020204d57585758494949"_s, "49494c202020202020202020202020202020204d4949"_s,
                          "494c2020202020202020202020202020202020204d49"_s, "4c20202020202020202020202020202020202020204d"_s});
    return value;
}

void TestDungeonStampRenderer::test_the_climb_out_view_matches_the_original_screen() {
    Ref<Image> image = DungeonStampRenderer::render_exit_view(DungeonStampRenderer::EXIT_LIGHT_ROWS)->get_image();
    Array grid = DungeonStampRenderer::get_last_char_grid();
    for (Int row = 0, row_end = EXIT_SCREEN_RAM().size(); row < row_end; ++row) {
        PackedByteArray expected = EXIT_SCREEN_RAM()[row].hex_decode();
        for (Int column = 0, column_end = expected.size(); column < column_end; ++column) {
            Int code = grid[row][column].to<Int>();
            assert_eq(code != 0 ? code : 0x20, expected[column], "Zeile %d, Spalte %d"_s % array({row, column}));
        }
    }
    // Farb-RAM: sieben Zeilen Cyan, zwei Zeilen Braun.
    Int x = Int(11) * 8 + 4;
    assert_true(image->get_pixel(x, Int(8) * 8 + 4).is_equal_approx(_as_rgb8(C64Palette::color(3))), "oben Himmel"_s);
    assert_true(image->get_pixel(x, Int(14) * 8 + 4).is_equal_approx(_as_rgb8(C64Palette::color(3))), "siebte Zeile"_s);
    assert_true(image->get_pixel(x, Int(15) * 8 + 4).is_equal_approx(_as_rgb8(C64Palette::color(9))), "ab I=7 Boden"_s);
}

void TestDungeonStampRenderer::test_the_daylight_grows_from_the_top() {
    DungeonStampRenderer::render_exit_view(2);
    Array grid = DungeonStampRenderer::get_last_char_grid();
    assert_eq(array({grid[8][10], grid[9][10], grid[10][10]}), array({0x49, 0x49, 0x20}));
}

Color TestDungeonStampRenderer::_as_rgb8(Color color) {
    return Color8(color.get_r8(), color.get_g8(), color.get_b8());
}

const TypedArray<String>& TestDungeonStampRenderer::ROOM_SCREEN_RAM() {
    static const TypedArray<String> value =
        array_of<String>({"4a20202020202020202020202020202020202020204b"_s, "494a2020202020202020202020202020202020204b49"_s,
                          "49494a202020202020202020202020202020204b4949"_s, "4949494a20202020202020202020202020204b494949"_s,
                          "494949494a2020202020202020202020204b49494949"_s, "49494949494a202020202020202020204b4949494949"_s,
                          "49494949494951525152515251525152494949494949"_s, "49494949494953545354535453545354494949494949"_s,
                          "49494949494951525152515251525152494949494949"_s, "49494949494953545354535453545354494949494949"_s,
                          "49494949494951525152515251525152494949494949"_s, "49494949494953545354535453545354494949494949"_s,
                          "49494949494951525152515251525152494949494949"_s, "49494949494953545354535453545354494949494949"_s,
                          "49494949494951525152515251525152494949494949"_s, "49494949494953545354535453545354494949494949"_s,
                          "49494949494c202020202020202020204d4949494949"_s, "494949494c2020202020202020202020204d49494949"_s,
                          "4949494c20202020202020202020202020204d494949"_s, "49494c202020202020202020202020202020204d4949"_s,
                          "494c2020202020202020202020202020202020204d49"_s, "4c20202020202020202020202020202020202020204d"_s});
    return value;
}

void TestDungeonStampRenderer::test_the_special_room_view_matches_the_original_screen() {
    DungeonStampRenderer::render_special_room_view();
    _assert_grid(ROOM_SCREEN_RAM(), 0, 0);
}

// Zwei Stellungen in Burg Kroloc, Ebene 1: der Seitengang im vierten Ring
// schreibt nur EINE Spalte (`$C263`-`$C2B2`), die ferne Rueckwand bleibt
// daneben stehen (Nr. 376).
void TestDungeonStampRenderer::test_a_far_side_passage_leaves_the_back_wall_standing() {
    Ref<DungeonLevelData> level = make<DungeonCatalog>()->load_by_id("kroloc_castle"_s)->get_level(0);
    DungeonStampRenderer::render_viewport(DungeonStampRenderer::compute_sight_mask(level, 1, 3, 1), true);
    _assert_grid(array_of<String>({"49494a20204b4f49"_s, "4949494e4e494f49"_s, "4949494e4e494f49"_s}), 9, 7);
    DungeonStampRenderer::render_viewport(DungeonStampRenderer::compute_sight_mask(level, 1, 13, 3), true);
    _assert_grid(array_of<String>({"494f4a20204b4949"_s, "494f494e4e494949"_s, "494f494e4e494949"_s}), 9, 7);
}

void TestDungeonStampRenderer::_assert_grid(TypedArray<String> rows, Int first_row, Int first_column) {
    Array grid = DungeonStampRenderer::get_last_char_grid();
    for (Int index = 0, index_end = rows.size(); index < index_end; ++index) {
        PackedByteArray expected = rows[index].hex_decode();
        for (Int column = 0, column_end = expected.size(); column < column_end; ++column) {
            Int code = grid[first_row + index][first_column + column].to<Int>();
            assert_eq(
                code != 0 ? code : 0x20, expected[column], "Zeile %d, Spalte %d"_s % array({first_row + index, first_column + column}));
        }
    }
}

static const ClassBinder<TestDungeonStampRenderer> binder_TestDungeonStampRenderer(
    "TestDungeonStampRenderer", "res://tests/test_dungeon_stamp_renderer.gd", [](ClassInfo& c) {
        c.test(
            "test_front_mask_ring1_detects_wall_directly_ahead",
            &TestDungeonStampRenderer::test_front_mask_ring1_detects_wall_directly_ahead);
        c.test(
            "test_front_mask_ring1_true_when_wall_immediately_ahead",
            &TestDungeonStampRenderer::test_front_mask_ring1_true_when_wall_immediately_ahead);
        c.test(
            "test_left_mask_ring1_true_when_no_wall_to_the_left",
            &TestDungeonStampRenderer::test_left_mask_ring1_true_when_no_wall_to_the_left);
        c.test(
            "test_left_mask_ring1_true_when_wall_to_the_left", &TestDungeonStampRenderer::test_left_mask_ring1_true_when_wall_to_the_left);
        c.test(
            "test_right_mask_ring1_true_when_wall_to_the_right",
            &TestDungeonStampRenderer::test_right_mask_ring1_true_when_wall_to_the_right);
        c.test(
            "test_compute_sight_mask_returns_all_fifteen_keys",
            &TestDungeonStampRenderer::test_compute_sight_mask_returns_all_fifteen_keys);
        c.test(
            "test_compute_sight_mask_null_level_returns_empty",
            &TestDungeonStampRenderer::test_compute_sight_mask_null_level_returns_empty);
        c.test("test_render_viewport_dark_state_is_fully_black", &TestDungeonStampRenderer::test_render_viewport_dark_state_is_fully_black);
        c.test(
            "test_render_viewport_returns_correct_pixel_dimensions",
            &TestDungeonStampRenderer::test_render_viewport_returns_correct_pixel_dimensions);
        c.test(
            "test_render_viewport_differs_for_different_masks",
            &TestDungeonStampRenderer::test_render_viewport_differs_for_different_masks);
        c.test(
            "test_the_climb_out_view_matches_the_original_screen",
            &TestDungeonStampRenderer::test_the_climb_out_view_matches_the_original_screen);
        c.test("test_the_daylight_grows_from_the_top", &TestDungeonStampRenderer::test_the_daylight_grows_from_the_top);
        c.test(
            "test_the_special_room_view_matches_the_original_screen",
            &TestDungeonStampRenderer::test_the_special_room_view_matches_the_original_screen);
        c.test(
            "test_a_far_side_passage_leaves_the_back_wall_standing",
            &TestDungeonStampRenderer::test_a_far_side_passage_leaves_the_back_wall_standing);
    });

}  // namespace ddd
