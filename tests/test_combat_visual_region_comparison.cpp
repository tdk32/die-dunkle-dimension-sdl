// Uebersetzt aus tests/test_combat_visual_region_comparison.gd
#include "tests/suite.h"

#include "game/combat/combat_map_data.h"
#include "game/map/world_viewport_renderer.h"

namespace ddd {

// Vertragspruefung fuer die in Stufe 15 ergaenzten benannten Bildregionen
// (tools/report_combat_visual_regression.py DEFAULT_REGIONS:
// combat_edges/bridge_deck/water_area/full_frame, siehe
// docs/combat_edge_terrain_mapping.md). Das Python-Werkzeug kann Godot-
// Konstanten nicht direkt importieren -- diese Suite haelt die
// GDScript-seitige Geometrie fest, auf der die Python-Regionsrechtecke
// beruhen, damit eine kuenftige Aenderung an einer Seite hier auffaellt,
// statt still auseinanderzulaufen. Keine echte Pixel-Screenshot-Erfassung
// (das leistet ausschliesslich der Python-/Live-VICE-Workflow, siehe
// .claude/skills/vice-mcp) -- reiner Geometrie-/Datenvertrag.
class TestCombatVisualRegionComparison : public McpTestSuite {
    DDD_CLASS(TestCombatVisualRegionComparison, McpTestSuite)
public:
    // Muss mit tools/report_combat_visual_regression.py _TILE/_FIELD_ORIGIN uebereinstimmen.
    static constexpr Int EXPECTED_TILE_SIZE = 16;
    static constexpr Vector2i EXPECTED_FIELD_ORIGIN = Vector2i(8, 8);

    String suite_name() override;
    void test_tile_size_matches_python_region_tooling();
    void test_field_origin_matches_python_region_tooling();
    void test_combat_map_is_eleven_by_eleven();
    void test_bridge_deck_region_geometry_matches_loader_constants();
    void test_water_area_region_geometry_matches_loader_constants();
    void test_python_tool_declares_all_required_regions();
    String _read_text(String path);
};

String TestCombatVisualRegionComparison::suite_name() {
    return "combat_visual_region_comparison"_s;
}

// CombatFieldController.TILE_SIZE muss mit der von den Python-
// Vergleichswerkzeugen angenommenen Kachelgroesse uebereinstimmen.
void TestCombatVisualRegionComparison::test_tile_size_matches_python_region_tooling() {
    String text = _read_text("res://scripts/combat/combat_field_controller.gd"_s);
    assert_contains(text, "TILE_SIZE := %d"_s % EXPECTED_TILE_SIZE);
}

// WorldViewportRenderer.SCREEN_ORIGIN ist der Feldursprung, den
// CombatFieldController._configure_layers() uebernimmt (siehe dortige
// Klassendoku) -- muss mit dem in report_combat_visual_regression.py
// hartkodierten _FIELD_ORIGIN uebereinstimmen.
void TestCombatVisualRegionComparison::test_field_origin_matches_python_region_tooling() {
    Ref<WorldViewportRenderer> renderer = make<WorldViewportRenderer>();
    assert_eq(renderer->get_screen_origin(), EXPECTED_FIELD_ORIGIN);
}

// CombatMapData ist ein 11x11-Feld -- Grundlage jeder Zellkoordinaten-
// Umrechnung (_cell_rect() in report_combat_visual_regression.py).
void TestCombatVisualRegionComparison::test_combat_map_is_eleven_by_eleven() {
    assert_eq(CombatMapData::WIDTH, 11);
    assert_eq(CombatMapData::HEIGHT, 11);
}

// Bruecken-Deck-Geometrie (Zeilen 3-7/Spalten 2-8) -- Grundlage der
// Python-Region "bridge_deck".
void TestCombatVisualRegionComparison::test_bridge_deck_region_geometry_matches_loader_constants() {
    String text = _read_text("res://scripts/combat/combat_map_loader.gd"_s);
    assert_contains(text, "BRIDGE_DECK_ROW_MIN := 3"_s);
    assert_contains(text, "BRIDGE_DECK_ROW_MAX := 7"_s);
    assert_contains(text, "BRIDGE_DECK_COL_MIN := 2"_s);
    assert_contains(text, "BRIDGE_DECK_COL_MAX := 8"_s);
}

// Wasserflaeche (Zeilen 0-5) -- Grundlage der Python-Region "water_area"
// (5 deterministische Zeilen + 1 Untiefen-Hindernisreihe).
void TestCombatVisualRegionComparison::test_water_area_region_geometry_matches_loader_constants() {
    String text = _read_text("res://scripts/combat/combat_map_loader.gd"_s);
    assert_contains(text, "WATER_ROWS_FILLED := 5"_s);
    assert_contains(text, "WATER_OBSTACLE_ROW := 5"_s);
}

// report_combat_visual_regression.py muss die vier Stufe-15-Regionen
// unterstuetzen (combat_edges/bridge_deck/water_area/full_frame), nicht
// nur die drei bereits vorher vorhandenen (combat_viewport/status_panel/
// message_window).
void TestCombatVisualRegionComparison::test_python_tool_declares_all_required_regions() {
    String text = _read_text("res://tools/report_combat_visual_regression.py"_s);
    for (String region_name : array_of<String>(
             {"full_frame"_s, "combat_viewport"_s, "status_panel"_s, "message_window"_s, "bridge_deck"_s, "water_area"_s,
              "combat_edges"_s})) {
        assert_contains(text, "\"%s\":"_s % region_name, "Python-Regionswerkzeug muss Region '%s' definieren"_s % region_name);
    }
}

String TestCombatVisualRegionComparison::_read_text(String path) {
    Ref<FileAccess> file = FileAccess::open(path, FileAccess::READ);
    assert_true(file != nullptr, "Datei konnte nicht geoeffnet werden: %s"_s % path);
    String text = file->get_as_text();
    file->close();
    return text;
}

static const ClassBinder<TestCombatVisualRegionComparison> binder_TestCombatVisualRegionComparison(
    "TestCombatVisualRegionComparison", "res://tests/test_combat_visual_region_comparison.gd", [](ClassInfo& c) {
        c.test(
            "test_tile_size_matches_python_region_tooling",
            &TestCombatVisualRegionComparison::test_tile_size_matches_python_region_tooling);
        c.test(
            "test_field_origin_matches_python_region_tooling",
            &TestCombatVisualRegionComparison::test_field_origin_matches_python_region_tooling);
        c.test("test_combat_map_is_eleven_by_eleven", &TestCombatVisualRegionComparison::test_combat_map_is_eleven_by_eleven);
        c.test(
            "test_bridge_deck_region_geometry_matches_loader_constants",
            &TestCombatVisualRegionComparison::test_bridge_deck_region_geometry_matches_loader_constants);
        c.test(
            "test_water_area_region_geometry_matches_loader_constants",
            &TestCombatVisualRegionComparison::test_water_area_region_geometry_matches_loader_constants);
        c.test(
            "test_python_tool_declares_all_required_regions",
            &TestCombatVisualRegionComparison::test_python_tool_declares_all_required_regions);
    });

}  // namespace ddd
