// Uebersetzt aus tests/test_combat_screen_layout.gd
#include "tests/suite.h"

#include "game/ui/ingame_screen.h"

namespace ddd {

// Regressionsschutz fuer die CONFIRMED-Kampfbildschirmgeometrie aus
// docs/combat_screen_analysis.md Abschnitt 3 (Q1-Q6): der Kampf nutzt
// denselben 320x200-Bildschirm, denselben 11x11-Kartenbereich (8,8)/
// 176x176 und denselben Statusbereich wie die Aussenwelt -- kein eigenes
// Kampf-Layout. Bislang gab es dafuer keine dedizierte Testsuite (siehe
// docs/start_ui_and_combat_existing_implementation_audit.md Abschnitt 8,
// "Kampf-Renderer/Pixelvalidierung fehlt").
class TestCombatScreenLayout : public McpTestSuite {
    DDD_CLASS(TestCombatScreenLayout, McpTestSuite)
public:
    static constexpr Int TILE_SIZE_PX = 16;
    static constexpr Int GRID_COLUMNS = 11;
    static constexpr Int GRID_ROWS = 11;

    String suite_name() override;
    void test_screen_size_is_320x200();
    void test_project_viewport_matches_320x200();
    void test_default_texture_filter_is_nearest();
    void test_combat_field_is_11x11_at_16px_tiles();
    void test_combat_field_and_status_area_do_not_overlap();
    void test_status_area_and_message_window_share_the_right_column();
    void test_combat_field_fits_within_screen_bounds();
};

String TestCombatScreenLayout::suite_name() {
    return "combat_screen_layout"_s;
}

void TestCombatScreenLayout::test_screen_size_is_320x200() {
    assert_eq(IngameScreen::SCREEN_SIZE, Vector2i(320, 200));
}

void TestCombatScreenLayout::test_project_viewport_matches_320x200() {
    // project.godot muss die interne Aufloesung exakt auf 320x200 mit
    // Viewport-Stretch halten (STUFE 25: keine Filterung/Subpixel).
    Int width = to_int(ProjectSettings::get_setting("display/window/size/viewport_width"_s));
    Int height = to_int(ProjectSettings::get_setting("display/window/size/viewport_height"_s));
    assert_eq(width, IngameScreen::SCREEN_SIZE.x);
    assert_eq(height, IngameScreen::SCREEN_SIZE.y);
    String stretch_mode = to_string(ProjectSettings::get_setting("display/window/stretch/mode"_s));
    assert_eq(stretch_mode, "viewport"_s);
}

void TestCombatScreenLayout::test_default_texture_filter_is_nearest() {
    // 0 == CanvasItem.TEXTURE_FILTER_NEAREST -- keine Filterung/Antialiasing
    // (STUFE 25 der Aufgabenstellung).
    Int filter_mode = to_int(ProjectSettings::get_setting("rendering/textures/canvas_textures/default_texture_filter"_s));
    assert_eq(filter_mode, 0);
}

void TestCombatScreenLayout::test_combat_field_is_11x11_at_16px_tiles() {
    assert_eq(IngameScreen::MAP_SIZE, Vector2i(GRID_COLUMNS * TILE_SIZE_PX, GRID_ROWS * TILE_SIZE_PX));
    assert_eq(IngameScreen::MAP_ORIGIN, Vector2i(8, 8));
}

void TestCombatScreenLayout::test_combat_field_and_status_area_do_not_overlap() {
    Int map_right = IngameScreen::MAP_ORIGIN.x + IngameScreen::MAP_SIZE.x;
    assert_true(map_right <= IngameScreen::STATUS_AREA_ORIGIN.x, "Kartenbereich ueberlappt den Statusbereich"_s);
}

void TestCombatScreenLayout::test_status_area_and_message_window_share_the_right_column() {
    // Meldungsbereich beginnt laut scripts/ui/ingame_screen.gd Z. 31-33
    // direkt unterhalb des Statusbereichs, dieselbe Spaltenbreite, bis zum
    // unteren Bildschirmrand.
    Vector2i message_window_origin =
        Vector2i(IngameScreen::STATUS_AREA_ORIGIN.x, IngameScreen::STATUS_AREA_ORIGIN.y + IngameScreen::STATUS_AREA_SIZE.y);
    Int message_window_height = IngameScreen::SCREEN_SIZE.y - message_window_origin.y;
    assert_eq(message_window_origin, Vector2i(184, 96));
    assert_eq(message_window_height, 104);
    assert_true(message_window_origin.y + message_window_height <= IngameScreen::SCREEN_SIZE.y);
}

void TestCombatScreenLayout::test_combat_field_fits_within_screen_bounds() {
    Int map_right = IngameScreen::MAP_ORIGIN.x + IngameScreen::MAP_SIZE.x;
    Int map_bottom = IngameScreen::MAP_ORIGIN.y + IngameScreen::MAP_SIZE.y;
    assert_true(map_right <= IngameScreen::SCREEN_SIZE.x);
    assert_true(map_bottom <= IngameScreen::SCREEN_SIZE.y);
}

static const ClassBinder<TestCombatScreenLayout> binder_TestCombatScreenLayout(
    "TestCombatScreenLayout", "res://tests/test_combat_screen_layout.gd", [](ClassInfo& c) {
        c.test("test_screen_size_is_320x200", &TestCombatScreenLayout::test_screen_size_is_320x200);
        c.test("test_project_viewport_matches_320x200", &TestCombatScreenLayout::test_project_viewport_matches_320x200);
        c.test("test_default_texture_filter_is_nearest", &TestCombatScreenLayout::test_default_texture_filter_is_nearest);
        c.test("test_combat_field_is_11x11_at_16px_tiles", &TestCombatScreenLayout::test_combat_field_is_11x11_at_16px_tiles);
        c.test(
            "test_combat_field_and_status_area_do_not_overlap", &TestCombatScreenLayout::test_combat_field_and_status_area_do_not_overlap);
        c.test(
            "test_status_area_and_message_window_share_the_right_column",
            &TestCombatScreenLayout::test_status_area_and_message_window_share_the_right_column);
        c.test("test_combat_field_fits_within_screen_bounds", &TestCombatScreenLayout::test_combat_field_fits_within_screen_bounds);
    });

}  // namespace ddd
