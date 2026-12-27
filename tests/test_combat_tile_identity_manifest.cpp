// Uebersetzt aus tests/test_combat_tile_identity_manifest.gd
#include "tests/suite.h"

#include "game/map/world_tile_types.h"

namespace ddd {

// Prueft data/combat/combat_tile_identity_manifest.json (Stufe 5/16 des
// Kampfbildschirm-Folgeauftrags, siehe docs/combat_tile_identity_analysis.md).
// Konsolidiert die per Live-VICE-Beobachtung + Quellcode-Beleg aufgeloeste
// Bedeutung der Kampf-Tile-Puffer-Werte. Diese Suite prueft interne
// Konsistenz und Uebereinstimmung mit den bereits im Projekt vorhandenen
// Terrain-/Formel-Konstanten -- keine erneute VICE-Verifikation (das leistet
// bereits tools/combat_reference_frames/manifest.json + test_combat_visual_manifest.gd).
class TestCombatTileIdentityManifest : public McpTestSuite {
    DDD_CLASS(TestCombatTileIdentityManifest, McpTestSuite)
public:
    inline static const String MANIFEST_PATH = "res://data/combat/combat_tile_identity_manifest.json"_s;

    String suite_name() override;
    Dictionary _load_manifest();
    void test_manifest_file_exists();
    void test_player_tile_is_27();
    void test_attack_marker_tile_is_21();
    void test_hit_marker_tile_is_23_with_forced_light_red_color();
    void test_enemy_tile_formula_examples_are_internally_consistent();
    void test_enemy_tile_formula_examples_have_unique_names_per_tile();
    void test_terrain_background_tiles_match_world_tile_types();
    void test_decoration_tiles_do_not_include_player_or_hit_marker();
    void test_referenced_frame_ids_exist_in_reference_manifest();
};

String TestCombatTileIdentityManifest::suite_name() {
    return "combat_tile_identity_manifest"_s;
}

Dictionary TestCombatTileIdentityManifest::_load_manifest() {
    Ref<FileAccess> file = FileAccess::open(MANIFEST_PATH, FileAccess::READ);
    assert_true(file != nullptr, "Manifest konnte nicht geoeffnet werden: %s"_s % MANIFEST_PATH);
    Variant parsed = JSON::parse_string(file->get_as_text());
    assert_true(is<Dictionary>(parsed), "Manifest ist kein Dictionary"_s);
    return parsed.to<Dictionary>();
}

void TestCombatTileIdentityManifest::test_manifest_file_exists() {
    assert_true(FileAccess::file_exists(MANIFEST_PATH));
}

void TestCombatTileIdentityManifest::test_player_tile_is_27() {
    Dictionary manifest = _load_manifest();
    Dictionary player = manifest["player"_s].to<Dictionary>();
    assert_eq(to_int(player["tile_id"_s]), 27);
    assert_eq(to_string(player["confidence"_s]), "confirmed"_s);
}

void TestCombatTileIdentityManifest::test_attack_marker_tile_is_21() {
    Dictionary manifest = _load_manifest();
    Dictionary marker = manifest["attack_marker"_s].to<Dictionary>();
    assert_eq(to_int(marker["tile_id"_s]), 21);
    assert_eq(to_string(marker["confidence"_s]), "confirmed"_s);
}

void TestCombatTileIdentityManifest::test_hit_marker_tile_is_23_with_forced_light_red_color() {
    Dictionary manifest = _load_manifest();
    Dictionary hit_marker = manifest["hit_marker"_s].to<Dictionary>();
    assert_eq(to_int(hit_marker["tile_id"_s]), 23);
    // C64-Farbindex 10 = hellrot (siehe reverse-engineering-dschwen Palette,
    // bereits in docs/combat_tile_identity_analysis.md Abschnitt 4.1/4.3 belegt).
    assert_eq(to_int(hit_marker["color_forced"_s]), 10);
}

void TestCombatTileIdentityManifest::test_enemy_tile_formula_examples_are_internally_consistent() {
    // tile_id = M(I) + 32 fuer jeden dokumentierten Beispieleintrag --
    // verhindert, dass ein zukuenftiger Bearbeiter versehentlich einen
    // m_index/tile_id/hex-Wert aus der Formel driften laesst.
    Dictionary manifest = _load_manifest();
    Dictionary formula_block = manifest["enemy_tile_formula"_s].to<Dictionary>();
    Array examples = formula_block["confirmed_examples"_s].to<Array>();
    assert_true(examples.size() >= 8, "Erwartete mindestens 8 bestaetigte Gegner-Tile-Beispiele"_s);
    for (Variant example : examples) {
        Dictionary entry = example.to<Dictionary>();
        Int m_index = to_int(entry["m_index"_s]);
        Int tile_id = to_int(entry["tile_id"_s]);
        assert_eq(tile_id, m_index + 32, "Formelabweichung bei %s"_s % to_string(entry["name"_s]));
        // Hex-Feld muss zum Dezimalwert passen (Grossschreibung egal).
        String expected_hex = "$%02X"_s % tile_id;
        assert_eq(to_string(entry["hex"_s]).to_upper(), expected_hex.to_upper());
    }
}

void TestCombatTileIdentityManifest::test_enemy_tile_formula_examples_have_unique_names_per_tile() {
    // ZOMBIE und MOORLEICHE teilen sich laut Analyse denselben Tile-Wert
    // (Original hat keine eigene Moorleichen-Grafik) -- das ist der EINZIGE
    // erlaubte Namenskonflikt, jeder andere doppelte Tile-Wert mit
    // unterschiedlichem Namen waere ein Datenfehler.
    Dictionary manifest = _load_manifest();
    Array examples = manifest["enemy_tile_formula"_s]["confirmed_examples"_s].to<Array>();
    Dictionary names_by_tile;
    for (Variant example : examples) {
        Dictionary entry = example.to<Dictionary>();
        Int tile_id = to_int(entry["tile_id"_s]);
        String enemy_name = to_string(entry["name"_s]);
        if (!names_by_tile.has(tile_id)) {
            names_by_tile.set(tile_id, Array());
        }
        names_by_tile[tile_id].to<Array>().append(enemy_name);
    }
    for (Variant tile_id : names_by_tile.keys()) {
        Array names = names_by_tile[tile_id].to<Array>();
        Dictionary unique_names;
        for (Variant n : names) {
            unique_names.set(n, true);
        }
        if (unique_names.size() > 1) {
            Array sorted_names = unique_names.keys();
            sorted_names.sort();
            assert_eq(
                sorted_names, array({"MOORLEICHE"_s, "ZOMBIE"_s}),
                "Unerwarteter Namenskonflikt bei Tile %d: %s"_s % array({tile_id, str(names)}));
        }
    }
}

void TestCombatTileIdentityManifest::test_terrain_background_tiles_match_world_tile_types() {
    // Kreuzpruefung gegen die tatsaechlichen WorldTileTypes.Id-Werte --
    // verhindert, dass die Manifest-Beispiele von der echten Enum-Definition
    // abdriften (siehe docs/combat_screen_analysis.md Abschnitt 5: Kampfkarten-
    // Terrain-ID = Weltkarten-Terrain-ID).
    Dictionary manifest = _load_manifest();
    Array examples = manifest["terrain_background_tiles"_s]["confirmed_examples"_s].to<Array>();
    assert_true(examples.size() > 0);
    for (Variant example : examples) {
        Dictionary entry = example.to<Dictionary>();
        Int expected_tile_id = to_int(entry["tile_id"_s]);
        String type_name = to_string(entry["name"_s]);
        assert_true(WorldTileTypes::Id::dictionary().has(type_name), "WorldTileTypes.Id kennt keinen Eintrag %s"_s % type_name);
        assert_eq(WorldTileTypes::Id::dictionary()[type_name], expected_tile_id);
    }
}

void TestCombatTileIdentityManifest::test_decoration_tiles_do_not_include_player_or_hit_marker() {
    // Deko-Werte duerfen niemals mit dem eindeutigen Spieler- oder
    // Treffer-Marker-Tile kollidieren (waere sonst eine nicht auflösbare
    // Doppeldeutigkeit). Ueberlappung mit den Angriffs-Marker-VARIANTEN
    // 24/25 ist dagegen dokumentiert und zulaessig (siehe Abschnitt
    // attack_marker.variant_tiles).
    Dictionary manifest = _load_manifest();
    Array decoration_tiles = manifest["decoration_tiles"_s]["tile_ids"_s].to<Array>();
    Int player_tile = to_int(manifest["player"_s]["tile_id"_s]);
    Int hit_marker_tile = to_int(manifest["hit_marker"_s]["tile_id"_s]);
    Int attack_marker_tile = to_int(manifest["attack_marker"_s]["tile_id"_s]);
    for (Variant tile_id : decoration_tiles) {
        assert_ne(to_int(tile_id), player_tile);
        assert_ne(to_int(tile_id), hit_marker_tile);
        assert_ne(to_int(tile_id), attack_marker_tile);
    }
}

void TestCombatTileIdentityManifest::test_referenced_frame_ids_exist_in_reference_manifest() {
    // Jede in combat_tile_identity_manifest.json zitierte Frame-id muss
    // tatsaechlich in tools/combat_reference_frames/manifest.json existieren
    // -- verhindert tote Querverweise.
    Dictionary identity_manifest = _load_manifest();
    Ref<FileAccess> reference_file = FileAccess::open("res://tools/combat_reference_frames/manifest.json"_s, FileAccess::READ);
    assert_true(reference_file != nullptr);
    Dictionary reference_manifest = JSON::parse_string(reference_file->get_as_text()).to<Dictionary>();
    Dictionary known_frame_ids;
    for (Variant frame : reference_manifest["frames"_s].to<Array>()) {
        known_frame_ids.set(to_string(frame.to<Dictionary>()["id"_s]), true);
    }
    Array examples = identity_manifest["enemy_tile_formula"_s]["confirmed_examples"_s].to<Array>();
    for (Variant example : examples) {
        String frame_id = to_string(example.to<Dictionary>()["frame"_s]);
        assert_true(known_frame_ids.has(frame_id), "Unbekannte Frame-id referenziert: %s"_s % frame_id);
    }
}

static const ClassBinder<TestCombatTileIdentityManifest> binder_TestCombatTileIdentityManifest(
    "TestCombatTileIdentityManifest", "res://tests/test_combat_tile_identity_manifest.gd", [](ClassInfo& c) {
        c.test("test_manifest_file_exists", &TestCombatTileIdentityManifest::test_manifest_file_exists);
        c.test("test_player_tile_is_27", &TestCombatTileIdentityManifest::test_player_tile_is_27);
        c.test("test_attack_marker_tile_is_21", &TestCombatTileIdentityManifest::test_attack_marker_tile_is_21);
        c.test(
            "test_hit_marker_tile_is_23_with_forced_light_red_color",
            &TestCombatTileIdentityManifest::test_hit_marker_tile_is_23_with_forced_light_red_color);
        c.test(
            "test_enemy_tile_formula_examples_are_internally_consistent",
            &TestCombatTileIdentityManifest::test_enemy_tile_formula_examples_are_internally_consistent);
        c.test(
            "test_enemy_tile_formula_examples_have_unique_names_per_tile",
            &TestCombatTileIdentityManifest::test_enemy_tile_formula_examples_have_unique_names_per_tile);
        c.test(
            "test_terrain_background_tiles_match_world_tile_types",
            &TestCombatTileIdentityManifest::test_terrain_background_tiles_match_world_tile_types);
        c.test(
            "test_decoration_tiles_do_not_include_player_or_hit_marker",
            &TestCombatTileIdentityManifest::test_decoration_tiles_do_not_include_player_or_hit_marker);
        c.test(
            "test_referenced_frame_ids_exist_in_reference_manifest",
            &TestCombatTileIdentityManifest::test_referenced_frame_ids_exist_in_reference_manifest);
    });

}  // namespace ddd
