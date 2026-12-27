// Uebersetzt aus tests/test_combat_visual_manifest.gd
#include "tests/suite.h"

#include "game/ui/ingame_screen.h"

namespace ddd {

// Prueft tools/combat_reference_frames/manifest.json (Stufe 26/27 der
// Kampfbildschirm-Aufgabenstellung: VICE-Live-Referenzrahmen fuer den
// automatisierten Pixelvergleich). Bewusst reduzierter Rahmenumfang
// (Nutzervorgabe, siehe docs/combat_visual_reference_capture_2026-08-04.md)
// -- diese Suite prueft nur, dass die VORHANDENEN Eintraege intern
// konsistent und fuer tools/compare_combat_reference_frames.py nutzbar
// sind, nicht die Vollstaendigkeit der urspruenglich verlangten
// 16-Zustands-Liste.
class TestCombatVisualManifest : public McpTestSuite {
    DDD_CLASS(TestCombatVisualManifest, McpTestSuite)
public:
    inline static const String MANIFEST_PATH = "res://tools/combat_reference_frames/manifest.json"_s;
    static const TypedArray<Int>& EXPECTED_SCREEN_SIZE();
    static const TypedArray<Int>& EXPECTED_GRID();
    static const TypedArray<Int>& EXPECTED_TILE_SIZE();

    String suite_name() override;
    Dictionary _load_manifest();
    void test_manifest_file_exists();
    void test_manifest_declares_320x200_screen_size();
    void test_manifest_combat_field_matches_confirmed_layout();
    void test_every_frame_has_required_fields();
    void test_frame_ids_are_unique();
    void test_frame_screenshot_files_exist_on_disk();
    void test_tile_buffer_hex_matches_121_byte_grid();
    void test_character_stats_are_internally_consistent();
};

const TypedArray<Int>& TestCombatVisualManifest::EXPECTED_SCREEN_SIZE() {
    static const TypedArray<Int> value = array_of<Int>({320, 200});
    return value;
}

const TypedArray<Int>& TestCombatVisualManifest::EXPECTED_GRID() {
    static const TypedArray<Int> value = array_of<Int>({11, 11});
    return value;
}

const TypedArray<Int>& TestCombatVisualManifest::EXPECTED_TILE_SIZE() {
    static const TypedArray<Int> value = array_of<Int>({16, 16});
    return value;
}

String TestCombatVisualManifest::suite_name() {
    return "combat_visual_manifest"_s;
}

Dictionary TestCombatVisualManifest::_load_manifest() {
    Ref<FileAccess> file = FileAccess::open(MANIFEST_PATH, FileAccess::READ);
    assert_true(file != nullptr, "Manifest konnte nicht geoeffnet werden: %s"_s % MANIFEST_PATH);
    Variant parsed = JSON::parse_string(file->get_as_text());
    assert_true(is<Dictionary>(parsed), "Manifest ist kein Dictionary"_s);
    return parsed.to<Dictionary>();
}

void TestCombatVisualManifest::test_manifest_file_exists() {
    assert_true(FileAccess::file_exists(MANIFEST_PATH));
}

void TestCombatVisualManifest::test_manifest_declares_320x200_screen_size() {
    Dictionary manifest = _load_manifest();
    Array size = manifest["screen_size_px"_s].to<Array>();
    assert_eq(to_int(size[0]), EXPECTED_SCREEN_SIZE()[0]);
    assert_eq(to_int(size[1]), EXPECTED_SCREEN_SIZE()[1]);
}

void TestCombatVisualManifest::test_manifest_combat_field_matches_confirmed_layout() {
    // Gegenpruefung gegen docs/combat_screen_analysis.md Abschnitt 3
    // (Q1-Q6, CONFIRMED) und scripts/ui/ingame_screen.gd MAP_ORIGIN/MAP_SIZE.
    Dictionary manifest = _load_manifest();
    Dictionary field = manifest["combat_field"_s].to<Dictionary>();
    Array origin = field["origin_px"_s].to<Array>();
    Array size = field["size_px"_s].to<Array>();
    Array grid = field["grid"_s].to<Array>();
    Array tile_size = field["tile_size_px"_s].to<Array>();
    assert_eq(to_int(origin[0]), IngameScreen::MAP_ORIGIN.x);
    assert_eq(to_int(origin[1]), IngameScreen::MAP_ORIGIN.y);
    assert_eq(to_int(size[0]), IngameScreen::MAP_SIZE.x);
    assert_eq(to_int(size[1]), IngameScreen::MAP_SIZE.y);
    assert_eq(to_int(grid[0]), EXPECTED_GRID()[0]);
    assert_eq(to_int(grid[1]), EXPECTED_GRID()[1]);
    assert_eq(to_int(tile_size[0]), EXPECTED_TILE_SIZE()[0]);
    assert_eq(to_int(tile_size[1]), EXPECTED_TILE_SIZE()[1]);
    // 11 Kacheln * 16px = 176px -- Grid/Kachelgroesse und Feldgroesse
    // muessen intern konsistent sein, nicht nur einzeln plausibel.
    assert_eq(to_int(grid[0]) * to_int(tile_size[0]), to_int(size[0]));
    assert_eq(to_int(grid[1]) * to_int(tile_size[1]), to_int(size[1]));
}

void TestCombatVisualManifest::test_every_frame_has_required_fields() {
    Dictionary manifest = _load_manifest();
    Array frames = manifest["frames"_s].to<Array>();
    assert_true(frames.size() > 0, "Manifest enthaelt keine Referenzrahmen"_s);
    for (Variant frame : frames) {
        Dictionary entry = frame.to<Dictionary>();
        assert_true(entry.has("id"_s));
        assert_true(entry.has("screenshot"_s));
        assert_true(entry.has("screenshot_sha256"_s));
        assert_true(entry.has("tile_buffer_hex"_s));
        assert_true(entry.has("tile_buffer_grid_hex"_s));
        assert_true(entry.has("character_stats"_s));
    }
}

void TestCombatVisualManifest::test_frame_ids_are_unique() {
    Dictionary manifest = _load_manifest();
    Array frames = manifest["frames"_s].to<Array>();
    Dictionary seen;
    for (Variant frame : frames) {
        String id = to_string(frame["id"_s]);
        assert_false(seen.has(id), "Doppelte Frame-id: %s"_s % id);
        seen.set(id, true);
    }
}

void TestCombatVisualManifest::test_frame_screenshot_files_exist_on_disk() {
    Dictionary manifest = _load_manifest();
    Array frames = manifest["frames"_s].to<Array>();
    for (Variant frame : frames) {
        Dictionary entry = frame.to<Dictionary>();
        String screenshot_path = "res://tools/combat_reference_frames/%s"_s % to_string(entry["screenshot"_s]);
        assert_true(FileAccess::file_exists(screenshot_path), "Fehlende Referenzgrafik: %s"_s % screenshot_path);
    }
}

void TestCombatVisualManifest::test_tile_buffer_hex_matches_121_byte_grid() {
    // 11x11-Kampfpuffer (docs/combat_screen_analysis.md Abschnitt 3) =
    // 121 Byte = 242 Hex-Zeichen, und die separate Grid-Darstellung muss
    // exakt dieselben Bytes enthalten (kein Driften zwischen den zwei
    // redundanten Darstellungen im Manifest).
    Dictionary manifest = _load_manifest();
    Array frames = manifest["frames"_s].to<Array>();
    for (Variant frame : frames) {
        Dictionary entry = frame.to<Dictionary>();
        String hex_string = to_string(entry["tile_buffer_hex"_s]);
        assert_eq(hex_string.length(), Int(121) * 2, "tile_buffer_hex hat nicht 121 Byte: %s"_s % to_string(entry["id"_s]));
        Array grid = entry["tile_buffer_grid_hex"_s].to<Array>();
        assert_eq(grid.size(), 11, "Grid hat nicht 11 Zeilen: %s"_s % to_string(entry["id"_s]));
        String rebuilt = ""_s;
        for (Variant row : grid) {
            String row_string = to_string(row);
            PackedStringArray cells = row_string.split(" "_s, false);
            assert_eq(cells.size(), 11, "Zeile hat nicht 11 Kacheln: %s"_s % to_string(entry["id"_s]));
            for (String cell : cells) {
                rebuilt += cell;
            }
        }
        assert_eq(rebuilt.to_upper(), hex_string.to_upper(), "Grid-Darstellung weicht vom Flat-Hex ab: %s"_s % to_string(entry["id"_s]));
    }
}

void TestCombatVisualManifest::test_character_stats_are_internally_consistent() {
    Dictionary manifest = _load_manifest();
    Array frames = manifest["frames"_s].to<Array>();
    for (Variant frame : frames) {
        Dictionary stats = frame["character_stats"_s].to<Dictionary>();
        assert_true(to_int(stats["vitality_current"_s]) <= to_int(stats["vitality_max"_s]));
        assert_true(to_int(stats["astral_current"_s]) <= to_int(stats["astral_max"_s]));
        assert_true(to_int(stats["gold"_s]) >= 0);
    }
}

static const ClassBinder<TestCombatVisualManifest> binder_TestCombatVisualManifest(
    "TestCombatVisualManifest", "res://tests/test_combat_visual_manifest.gd", [](ClassInfo& c) {
        c.test("test_manifest_file_exists", &TestCombatVisualManifest::test_manifest_file_exists);
        c.test("test_manifest_declares_320x200_screen_size", &TestCombatVisualManifest::test_manifest_declares_320x200_screen_size);
        c.test(
            "test_manifest_combat_field_matches_confirmed_layout",
            &TestCombatVisualManifest::test_manifest_combat_field_matches_confirmed_layout);
        c.test("test_every_frame_has_required_fields", &TestCombatVisualManifest::test_every_frame_has_required_fields);
        c.test("test_frame_ids_are_unique", &TestCombatVisualManifest::test_frame_ids_are_unique);
        c.test("test_frame_screenshot_files_exist_on_disk", &TestCombatVisualManifest::test_frame_screenshot_files_exist_on_disk);
        c.test("test_tile_buffer_hex_matches_121_byte_grid", &TestCombatVisualManifest::test_tile_buffer_hex_matches_121_byte_grid);
        c.test("test_character_stats_are_internally_consistent", &TestCombatVisualManifest::test_character_stats_are_internally_consistent);
    });

}  // namespace ddd
