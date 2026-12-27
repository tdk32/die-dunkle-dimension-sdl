// Uebersetzt aus tests/test_combat_assets.gd
#include "tests/suite.h"

#include "game/combat/combat_actor_catalog.h"
#include "game/combat/combat_tileset_builder.h"
#include "game/map/world_tile_types.h"

namespace ddd {

// Prueft die in Stufe 2 extrahierten Kampf-Assets (Tiles/Akteure) und die
// dazugehoerigen Loader (CombatTilesetBuilder/CombatActorCatalog) gegen
// docs/combat_screen_analysis.md.
class TestCombatAssets : public McpTestSuite {
    DDD_CLASS(TestCombatAssets, McpTestSuite)
public:
    inline static const String TILE_ATLAS_PATH = "res://assets/combat/tiles/combat_tiles_16x16.png"_s;
    inline static const String TILE_JSON_PATH = "res://assets/combat/tiles/combat_tiles.json"_s;
    inline static const String TILE_MANIFEST_PATH = "res://assets/combat/tiles/combat_tiles_manifest.json"_s;
    inline static const String ACTOR_ATLAS_PATH = "res://assets/combat/actors/combat_actors_16x16.png"_s;
    inline static const String ACTOR_JSON_PATH = "res://assets/combat/actors/combat_actors.json"_s;
    inline static const String ACTOR_MANIFEST_PATH = "res://assets/combat/actors/combat_actors_manifest.json"_s;
    static const TypedArray<Int>& REQUIRED_TERRAIN_TILE_IDS();
    // 27 Basiskacheln + 7 Marker-Farbvarianten (siehe
    // test_tile_atlas_dimensions_match_metadata()). Die 27. ist Tile 85, die
    // Schiffsaufbauten aus dem Seekampf (DDD-Quellcode.bas Z. 499
    // `POKEJ-1,85:POKEJ+3,85`) -- ans Ende angehaengt, damit sich keine
    // bestehende Atlasposition verschiebt.
    //
    // Die 7. Variante ist Tile 23 in Hellgruen (Z. 273 `POKE51223,13`): das
    // Sumpfgas im Kampf setzt den Treffer-Doppelkreis auf das Feld des Spielers,
    // siehe docs/combat_swamp_gas_analysis.md.
    //
    // **Die 8. und 9. kamen mit Abweichung Nr. 260 dazu:** Tile 23 in Gelb
    // (Z. 382/386, der Treffermarker der MAG. BOMBE) und in Weiss (Z. 115, die
    // Geschossbahn des TODESBLITZes). Beide haengen ans Ende, damit sich keine
    // bestehende Atlasposition verschiebt -- dieselbe Regel wie bei Tile 85.
    static constexpr Int EXPECTED_BASE_TILE_COUNT = 27;
    static constexpr Int EXPECTED_MARKER_VARIANT_COUNT = 9;
    static constexpr Int EXPECTED_TILE_COUNT = EXPECTED_BASE_TILE_COUNT + EXPECTED_MARKER_VARIANT_COUNT;

    String suite_name() override;
    Dictionary _load_json(String path);
    String _read_text(String path);
    void test_combat_tile_atlas_exists();
    void test_combat_tile_metadata_exists();
    void test_combat_tile_manifest_exists();
    void test_combat_actor_atlas_exists();
    void test_combat_actor_metadata_exists();
    void test_combat_actor_manifest_exists();
    void test_tile_atlas_dimensions_match_metadata();
    void test_actor_atlas_dimensions_match_metadata();
    void test_all_required_encounter_terrain_tiles_present();
    void test_all_twenty_world_tile_ids_are_covered();
    void test_player_combat_graphic_present();
    void test_player_down_combat_graphic_present();
    void test_moor_corpses_graphic_present_and_confirmed();
    void test_bridge_troll_graphic_present_and_confirmed();
    void test_forest_sprites_graphic_present_and_confirmed();
    void test_pirate_graphic_present_and_confirmed();
    void test_unresolved_graphic_mapping_yields_marked_placeholder();
    void test_the_mapping_table_matches_its_generator();
    void test_original_tile_ids_are_unique();
    void test_actor_graphic_ids_are_unique();
    void test_no_overlapping_atlas_regions_for_tiles();
    void test_no_overlapping_atlas_regions_for_actors();
    void test_tile_color_indices_are_valid_c64_indices();
    void test_actor_color_indices_are_valid_c64_indices();
    void test_dschwen_palette_used();
    void test_source_hashes_present();
    void test_no_absolute_windows_paths_in_manifests_or_metadata();
    void test_tileset_builder_reports_missing_data_file_safely();
    void test_tileset_builder_reports_unknown_tile_id_safely();
    void test_actor_catalog_reports_missing_data_file_safely();
    void test_actor_catalog_reports_unknown_actor_id_safely();
    void test_actor_catalog_reports_unknown_graphic_id_safely();
    void test_actor_catalog_reports_unknown_project_encounter_safely();
    void test_combat_tileset_builds_successfully_with_all_tiles();
    void test_combat_actor_tileset_builds_successfully_with_41_tiles();
};

const TypedArray<Int>& TestCombatAssets::REQUIRED_TERRAIN_TILE_IDS() {
    static const TypedArray<Int> value = array_of<Int>(
        {WorldTileTypes::Id::TERRAIN_WATER_SHALLOW, WorldTileTypes::Id::TERRAIN_WATER_SHOAL, WorldTileTypes::Id::TERRAIN_FOREST,
         WorldTileTypes::Id::TERRAIN_SWAMP, WorldTileTypes::Id::TERRAIN_BRIDGE});
    return value;
}

String TestCombatAssets::suite_name() {
    return "combat_assets"_s;
}

Dictionary TestCombatAssets::_load_json(String path) {
    Ref<FileAccess> file = FileAccess::open(path, FileAccess::READ);
    assert_true(file != nullptr, "JSON konnte nicht geoeffnet werden: %s"_s % path);
    Variant parsed = JSON::parse_string(file->get_as_text());
    assert_true(is<Dictionary>(parsed), "JSON ist kein Dictionary: %s"_s % path);
    return parsed.to<Dictionary>();
}

String TestCombatAssets::_read_text(String path) {
    Ref<FileAccess> file = FileAccess::open(path, FileAccess::READ);
    assert_true(file != nullptr, "Datei konnte nicht geoeffnet werden: %s"_s % path);
    String text = file->get_as_text();
    file->close();
    return text;
}

// --- Vorhandensein ---

void TestCombatAssets::test_combat_tile_atlas_exists() {
    assert_true(FileAccess::file_exists(TILE_ATLAS_PATH));
}

void TestCombatAssets::test_combat_tile_metadata_exists() {
    assert_true(FileAccess::file_exists(TILE_JSON_PATH));
}

void TestCombatAssets::test_combat_tile_manifest_exists() {
    assert_true(FileAccess::file_exists(TILE_MANIFEST_PATH));
}

void TestCombatAssets::test_combat_actor_atlas_exists() {
    assert_true(FileAccess::file_exists(ACTOR_ATLAS_PATH));
}

void TestCombatAssets::test_combat_actor_metadata_exists() {
    assert_true(FileAccess::file_exists(ACTOR_JSON_PATH));
}

void TestCombatAssets::test_combat_actor_manifest_exists() {
    assert_true(FileAccess::file_exists(ACTOR_MANIFEST_PATH));
}

// --- Atlasabmessungen ---

void TestCombatAssets::test_tile_atlas_dimensions_match_metadata() {
    Dictionary data = _load_json(TILE_JSON_PATH);
    Ref<Texture2D> texture = cast<Texture2D>(load(TILE_ATLAS_PATH));
    assert_true(texture != nullptr);
    Vector2 size = texture->get_size();
    assert_eq(Int(size.x), to_int(data["atlas_size"_s]["width"_s]));
    assert_eq(Int(size.y), to_int(data["atlas_size"_s]["height"_s]));
    // 20 WorldTileTypes.Id-Werte (0-19) + 3 kampf-eigene Dekor-Kacheln ohne
    // WorldTileTypes-Entsprechung (24/25/70, siehe
    // docs/combat_generic_terrain_pattern_analysis.md Abschnitt 4) + 2
    // Angriffs-/Trefferanimations-Marker (21/23, siehe
    // docs/combat_tile_identity_analysis.md Abschnitt 4) + Zeichen 22
    // (Gegner-Angriffsmarker, Z. 170) + 3 Farbvarianten des Spielermarkers
    // (Z. 111-113: SCHLEUDER/BLASROHR/Waffe>=16) + 3 Farbvarianten des
    // Gegnermarkers (Z. 171-177), siehe
    // docs/combat_message_flow_analysis.md Abschnitt 11.3/11.7 + 1
    // Farbvariante des Treffermarkers (Z. 273, Sumpfgas).
    assert_eq(to_int(data["tile_count"_s]), EXPECTED_TILE_COUNT);
    Int variant_count = 0;
    for (Variant tile : each<Variant>(data["tiles"_s])) {
        if (invoke(tile, "get"_s, "marker_color_variant_of"_s) != nullptr) {
            variant_count += 1;
        }
    }
    assert_eq(variant_count, EXPECTED_MARKER_VARIANT_COUNT);
}

void TestCombatAssets::test_actor_atlas_dimensions_match_metadata() {
    Dictionary data = _load_json(ACTOR_JSON_PATH);
    Ref<Texture2D> texture = cast<Texture2D>(load(ACTOR_ATLAS_PATH));
    assert_true(texture != nullptr);
    Vector2 size = texture->get_size();
    assert_eq(Int(size.x), to_int(data["atlas_size"_s]["width"_s]));
    assert_eq(Int(size.y), to_int(data["atlas_size"_s]["height"_s]));
    assert_eq(to_int(data["actor_count"_s]), 41);
    Dictionary manifest = _load_json(ACTOR_MANIFEST_PATH);
    assert_eq(to_int(manifest["monster_table_count"_s]), 38);
    assert_eq(to_int(manifest["player_actor_count"_s]), 2);
}

// --- Benoetigte Geländetiles ---

void TestCombatAssets::test_all_required_encounter_terrain_tiles_present() {
    for (Int tile_id : REQUIRED_TERRAIN_TILE_IDS()) {
        Dictionary tile = CombatTilesetBuilder::get_tile_metadata(tile_id);
        assert_false(tile.is_empty(), "Kampf-Tile fuer Terrain-ID %d fehlt"_s % tile_id);
    }
}

// Vollstaendigkeits-Regressionsschutz: der Kampf-Tile-Atlas deckt alle 20
// WorldTileTypes.Id-Werte ab (historisch begruendet durch den inzwischen
// entfernten world_viewport_reuse-Pfad, siehe Git-Historie/
// docs/combat_generic_terrain_pattern_analysis.md -- bleibt trotzdem als
// Anforderung bestehen, da einzelne L-Zweig-Vorlagen mehrere dieser IDs als
// Hindernis-/Grundflaechenwerte referenzieren, z.B. Sand/Buschland/Untiefe).
void TestCombatAssets::test_all_twenty_world_tile_ids_are_covered() {
    for (Int tile_id : WorldTileTypes::get_all_ids()) {
        Dictionary tile = CombatTilesetBuilder::get_tile_metadata(tile_id);
        assert_false(tile.is_empty(), "Kampf-Tile-Atlas deckt Welt-Tile-ID %d nicht ab (world_viewport_reuse braeuchte es)"_s % tile_id);
    }
}

// --- Akteur-Grafiken ---

void TestCombatAssets::test_player_combat_graphic_present() {
    Dictionary actor = CombatActorCatalog::get_player_actor(false);
    assert_false(actor.is_empty());
    assert_eq(to_int(actor["original_graphic_id"_s]), 27);
    assert_eq(to_string(actor["confidence"_s]), "confirmed"_s);
}

void TestCombatAssets::test_player_down_combat_graphic_present() {
    Dictionary actor = CombatActorCatalog::get_player_actor(true);
    assert_false(actor.is_empty());
    assert_eq(to_int(actor["original_graphic_id"_s]), 26);
}

void TestCombatAssets::test_moor_corpses_graphic_present_and_confirmed() {
    Dictionary actor = CombatActorCatalog::get_actor_for_project_encounter("Moorleichen"_s);
    assert_false(actor.is_empty());
    assert_eq(to_int(actor["original_graphic_id"_s]), 60);
    assert_eq(to_string(actor["original_name"_s]), "ZOMBIE"_s);
    assert_eq(to_string(actor["confidence"_s]), "confirmed"_s);
}

void TestCombatAssets::test_bridge_troll_graphic_present_and_confirmed() {
    Dictionary actor = CombatActorCatalog::get_actor_for_project_encounter("Brueckentrolle"_s);
    assert_false(actor.is_empty());
    assert_eq(to_int(actor["original_graphic_id"_s]), 54);
    assert_eq(to_string(actor["original_name"_s]), "TROLL"_s);
    assert_eq(to_string(actor["confidence"_s]), "confirmed"_s);
}

void TestCombatAssets::test_forest_sprites_graphic_present_and_confirmed() {
    Dictionary actor = CombatActorCatalog::get_actor_for_project_encounter("Waldschrate"_s);
    assert_false(actor.is_empty());
    assert_eq(to_int(actor["original_graphic_id"_s]), 58);
    assert_eq(to_string(actor["original_name"_s]), "WALDSCHRAT"_s);
    assert_eq(to_string(actor["confidence"_s]), "confirmed"_s);
}

void TestCombatAssets::test_pirate_graphic_present_and_confirmed() {
    Dictionary actor = CombatActorCatalog::get_actor_for_project_encounter("Piratenschiff"_s);
    assert_false(actor.is_empty());
    assert_eq(to_int(actor["original_graphic_id"_s]), 66);
    assert_eq(to_string(actor["original_name"_s]), "RAEUBER"_s);
    assert_eq(to_string(actor["confidence"_s]), "confirmed"_s);
}

// Der Mapping-Eintrag "Seeschlange" bleibt bewusst unaufgeloest und dient dem
// Port als Fixture fuer "Kampfgrafik unbekannt": der Loader muss den
// gekennzeichneten Debug-Platzhalter liefern, niemals eine andere echte
// Monstergrafik als stillschweigenden Ersatz.
//
// Inhaltlich ist die Frage inzwischen geklaert -- die Wasserbegegnung mischt
// RAEUBER (34) und ZAUBERER (36), eine Seeschlange (Index 3) kommt dort nicht
// vor (siehe docs/mixed_enemy_groups_analysis.md Abschnitt 3.2). Der Eintrag
// wird von keinem Produktionspfad mehr erreicht; siehe Uebergabe.
void TestCombatAssets::test_unresolved_graphic_mapping_yields_marked_placeholder() {
    Dictionary actor = CombatActorCatalog::get_actor_for_project_encounter("Seeschlange"_s);
    assert_false(actor.is_empty());
    assert_eq(to_string(actor["actor_id"_s]), "unresolved_placeholder"_s);
    assert_eq(to_string(actor["confidence"_s]), "unresolved"_s);
    assert_true(truthy(actor.get("is_debug_placeholder"_s, false)));
    assert_true(actor["original_graphic_id"_s] == nullptr);
}

// Die Zuordnungstabelle ist erzeugt, nicht gepflegt: sie steht als
// PROJECT_ENCOUNTER_MAPPING in tools/extract_combat_actors.py und wird von
// dort nach combat_actors.json geschrieben.
//
// Am 2026-08-19 hatten beide auseinandergedriftet -- "Wassermann" stand seit
// Commit e339056 nur in der JSON-Datei. Ein erneuter Lauf des Extraktors
// haette den Eintrag geloescht, und mit ihm die Bewegungsart, an der
// CombatMapLoader._is_water_creature() die Wasser-Kampfvorlage festmacht.
// Dieser Test macht die Drift sichtbar, bevor sie ein Asset kostet.
void TestCombatAssets::test_the_mapping_table_matches_its_generator() {
    Dictionary data = _load_json(ACTOR_JSON_PATH);
    String generator = FileAccess::get_file_as_string("res://tools/extract_combat_actors.py"_s);
    assert_false(generator.is_empty(), "Extraktor nicht lesbar"_s);
    Array mapping = data.get("project_encounter_mapping"_s, Array()).to<Array>();
    assert_false(mapping.is_empty(), "leere Zuordnungstabelle"_s);
    for (Variant entry : mapping) {
        String project_name = to_string(entry.to<Dictionary>().get("project_name"_s, ""_s));
        assert_true(
            generator.contains("\"project_name\": \"%s\""_s % project_name),
            "'%s' steht in combat_actors.json, aber nicht im Extraktor"_s % project_name);
    }
}

// --- Eindeutigkeit / Ueberschneidung ---

void TestCombatAssets::test_original_tile_ids_are_unique() {
    Dictionary manifest = _load_json(TILE_MANIFEST_PATH);
    assert_true(truthy(manifest["original_ids_unique"_s]));
    assert_true(truthy(manifest["no_atlas_overlap"_s]));
}

void TestCombatAssets::test_actor_graphic_ids_are_unique() {
    Dictionary manifest = _load_json(ACTOR_MANIFEST_PATH);
    assert_true(truthy(manifest["validation"_s]["actor_ids_unique"_s]));
    assert_true(truthy(manifest["validation"_s]["graphic_ids_unique"_s]));
    assert_true(truthy(manifest["validation"_s]["no_atlas_overlap"_s]));
}

void TestCombatAssets::test_no_overlapping_atlas_regions_for_tiles() {
    Dictionary data = _load_json(TILE_JSON_PATH);
    Dictionary seen;
    for (Variant tile : each<Variant>(data["tiles"_s])) {
        Int x = to_int(tile["atlas_position"_s]["x"_s]);
        assert_false(seen.has(x), "Ueberschneidende Atlasposition x=%d"_s % x);
        seen.set(x, true);
    }
}

void TestCombatAssets::test_no_overlapping_atlas_regions_for_actors() {
    Dictionary data = _load_json(ACTOR_JSON_PATH);
    Dictionary seen;
    for (Variant actor : each<Variant>(data["actors"_s])) {
        Int x = to_int(actor["atlas_position"_s]["x"_s]);
        assert_false(seen.has(x), "Ueberschneidende Atlasposition x=%d"_s % x);
        seen.set(x, true);
    }
}

// --- Farben / Palette ---

void TestCombatAssets::test_tile_color_indices_are_valid_c64_indices() {
    Dictionary data = _load_json(TILE_JSON_PATH);
    for (Variant tile : each<Variant>(data["tiles"_s])) {
        Int color_index = to_int(tile["foreground_color_index"_s]);
        assert_true(color_index >= 0 && color_index <= 15, "Ungueltiger C64-Farbindex: %d"_s % color_index);
    }
}

void TestCombatAssets::test_actor_color_indices_are_valid_c64_indices() {
    Dictionary data = _load_json(ACTOR_JSON_PATH);
    for (Variant actor : each<Variant>(data["actors"_s])) {
        if (truthy(invoke(actor, "get"_s, "is_debug_placeholder"_s, false))) {
            continue;
        }
        Int color_index = to_int(actor["foreground_color_index"_s]);
        assert_true(color_index >= 0 && color_index <= 15, "Ungueltiger C64-Farbindex: %d"_s % color_index);
    }
}

void TestCombatAssets::test_dschwen_palette_used() {
    Dictionary tile_manifest = _load_json(TILE_MANIFEST_PATH);
    assert_eq(to_string(tile_manifest["palette_profile"_s]), "dschwen"_s);
    assert_eq(to_int(invoke(tile_manifest["dschwen_rgb_palette"_s], "size"_s)), 16);
    Dictionary actor_manifest = _load_json(ACTOR_MANIFEST_PATH);
    assert_eq(to_string(actor_manifest["palette_profile"_s]), "dschwen"_s);
    assert_eq(to_int(invoke(actor_manifest["dschwen_rgb_palette"_s], "size"_s)), 16);
}

// --- Quellhashes / Determinismus / Pfade ---

void TestCombatAssets::test_source_hashes_present() {
    for (String manifest_path : array_of<String>({TILE_MANIFEST_PATH, ACTOR_MANIFEST_PATH})) {
        Dictionary manifest = _load_json(manifest_path);
        Dictionary sources = manifest["sources"_s].to<Dictionary>();
        assert_true(sources.size() >= 4);
        for (Variant source_key : sources.keys()) {
            String sha = to_string(sources[source_key]["sha256"_s]);
            assert_eq(sha.length(), 64, "SHA-256 muss 64 Hex-Zeichen haben: %s"_s % source_key);
        }
    }
}

void TestCombatAssets::test_no_absolute_windows_paths_in_manifests_or_metadata() {
    for (String path : array_of<String>({TILE_JSON_PATH, TILE_MANIFEST_PATH, ACTOR_JSON_PATH, ACTOR_MANIFEST_PATH})) {
        String text = _read_text(path);
        assert_false(text.contains("C:\\"_s), "Absoluter Windows-Pfad in %s"_s % path);
        assert_false(text.contains("C:/Users"_s), "Absoluter Benutzerpfad in %s"_s % path);
    }
}

// --- Loader-Fehlerfaelle ---

void TestCombatAssets::test_tileset_builder_reports_missing_data_file_safely() {
    Ref<TileSet> result = CombatTilesetBuilder::build_tileset(16, TILE_ATLAS_PATH, "res://assets/combat/tiles/does_not_exist.json"_s);
    assert_true(result == nullptr);
}

void TestCombatAssets::test_tileset_builder_reports_unknown_tile_id_safely() {
    Dictionary tile = CombatTilesetBuilder::get_tile_metadata(9999);
    assert_true(tile.is_empty());
}

void TestCombatAssets::test_actor_catalog_reports_missing_data_file_safely() {
    Ref<TileSet> result = CombatActorCatalog::build_tileset(16, ACTOR_ATLAS_PATH, "res://assets/combat/actors/does_not_exist.json"_s);
    assert_true(result == nullptr);
}

void TestCombatAssets::test_actor_catalog_reports_unknown_actor_id_safely() {
    Dictionary actor = CombatActorCatalog::get_actor_by_id("does_not_exist"_s);
    assert_true(actor.is_empty());
}

void TestCombatAssets::test_actor_catalog_reports_unknown_graphic_id_safely() {
    Dictionary actor = CombatActorCatalog::get_actor_by_graphic_id(9999);
    assert_true(actor.is_empty());
}

void TestCombatAssets::test_actor_catalog_reports_unknown_project_encounter_safely() {
    Dictionary actor = CombatActorCatalog::get_actor_for_project_encounter("Nichtvorhandene Begegnung"_s);
    assert_true(actor.is_empty());
}

// --- Godot-Integration ---

void TestCombatAssets::test_combat_tileset_builds_successfully_with_all_tiles() {
    Ref<TileSet> tile_set = CombatTilesetBuilder::build_tileset();
    assert_true(tile_set != nullptr);
    Ref<TileSetAtlasSource> source = cast<TileSetAtlasSource>(tile_set->get_source(CombatTilesetBuilder::SOURCE_ID));
    assert_true(source != nullptr);
    // Siehe test_tile_atlas_dimensions_match_metadata() fuer die Aufteilung --
    // jede Marker-Farbvariante ist eine eigene Atlaskachel.
    assert_eq(source->get_tiles_count(), EXPECTED_TILE_COUNT);
}

void TestCombatAssets::test_combat_actor_tileset_builds_successfully_with_41_tiles() {
    Ref<TileSet> tile_set = CombatActorCatalog::build_tileset();
    assert_true(tile_set != nullptr);
    Ref<TileSetAtlasSource> source = cast<TileSetAtlasSource>(tile_set->get_source(CombatActorCatalog::SOURCE_ID));
    assert_true(source != nullptr);
    assert_eq(source->get_tiles_count(), 41);
}

static const ClassBinder<TestCombatAssets> binder_TestCombatAssets(
    "TestCombatAssets", "res://tests/test_combat_assets.gd", [](ClassInfo& c) {
        c.test("test_combat_tile_atlas_exists", &TestCombatAssets::test_combat_tile_atlas_exists);
        c.test("test_combat_tile_metadata_exists", &TestCombatAssets::test_combat_tile_metadata_exists);
        c.test("test_combat_tile_manifest_exists", &TestCombatAssets::test_combat_tile_manifest_exists);
        c.test("test_combat_actor_atlas_exists", &TestCombatAssets::test_combat_actor_atlas_exists);
        c.test("test_combat_actor_metadata_exists", &TestCombatAssets::test_combat_actor_metadata_exists);
        c.test("test_combat_actor_manifest_exists", &TestCombatAssets::test_combat_actor_manifest_exists);
        c.test("test_tile_atlas_dimensions_match_metadata", &TestCombatAssets::test_tile_atlas_dimensions_match_metadata);
        c.test("test_actor_atlas_dimensions_match_metadata", &TestCombatAssets::test_actor_atlas_dimensions_match_metadata);
        c.test("test_all_required_encounter_terrain_tiles_present", &TestCombatAssets::test_all_required_encounter_terrain_tiles_present);
        c.test("test_all_twenty_world_tile_ids_are_covered", &TestCombatAssets::test_all_twenty_world_tile_ids_are_covered);
        c.test("test_player_combat_graphic_present", &TestCombatAssets::test_player_combat_graphic_present);
        c.test("test_player_down_combat_graphic_present", &TestCombatAssets::test_player_down_combat_graphic_present);
        c.test("test_moor_corpses_graphic_present_and_confirmed", &TestCombatAssets::test_moor_corpses_graphic_present_and_confirmed);
        c.test("test_bridge_troll_graphic_present_and_confirmed", &TestCombatAssets::test_bridge_troll_graphic_present_and_confirmed);
        c.test("test_forest_sprites_graphic_present_and_confirmed", &TestCombatAssets::test_forest_sprites_graphic_present_and_confirmed);
        c.test("test_pirate_graphic_present_and_confirmed", &TestCombatAssets::test_pirate_graphic_present_and_confirmed);
        c.test(
            "test_unresolved_graphic_mapping_yields_marked_placeholder",
            &TestCombatAssets::test_unresolved_graphic_mapping_yields_marked_placeholder);
        c.test("test_the_mapping_table_matches_its_generator", &TestCombatAssets::test_the_mapping_table_matches_its_generator);
        c.test("test_original_tile_ids_are_unique", &TestCombatAssets::test_original_tile_ids_are_unique);
        c.test("test_actor_graphic_ids_are_unique", &TestCombatAssets::test_actor_graphic_ids_are_unique);
        c.test("test_no_overlapping_atlas_regions_for_tiles", &TestCombatAssets::test_no_overlapping_atlas_regions_for_tiles);
        c.test("test_no_overlapping_atlas_regions_for_actors", &TestCombatAssets::test_no_overlapping_atlas_regions_for_actors);
        c.test("test_tile_color_indices_are_valid_c64_indices", &TestCombatAssets::test_tile_color_indices_are_valid_c64_indices);
        c.test("test_actor_color_indices_are_valid_c64_indices", &TestCombatAssets::test_actor_color_indices_are_valid_c64_indices);
        c.test("test_dschwen_palette_used", &TestCombatAssets::test_dschwen_palette_used);
        c.test("test_source_hashes_present", &TestCombatAssets::test_source_hashes_present);
        c.test(
            "test_no_absolute_windows_paths_in_manifests_or_metadata",
            &TestCombatAssets::test_no_absolute_windows_paths_in_manifests_or_metadata);
        c.test(
            "test_tileset_builder_reports_missing_data_file_safely",
            &TestCombatAssets::test_tileset_builder_reports_missing_data_file_safely);
        c.test(
            "test_tileset_builder_reports_unknown_tile_id_safely", &TestCombatAssets::test_tileset_builder_reports_unknown_tile_id_safely);
        c.test(
            "test_actor_catalog_reports_missing_data_file_safely", &TestCombatAssets::test_actor_catalog_reports_missing_data_file_safely);
        c.test("test_actor_catalog_reports_unknown_actor_id_safely", &TestCombatAssets::test_actor_catalog_reports_unknown_actor_id_safely);
        c.test(
            "test_actor_catalog_reports_unknown_graphic_id_safely",
            &TestCombatAssets::test_actor_catalog_reports_unknown_graphic_id_safely);
        c.test(
            "test_actor_catalog_reports_unknown_project_encounter_safely",
            &TestCombatAssets::test_actor_catalog_reports_unknown_project_encounter_safely);
        c.test(
            "test_combat_tileset_builds_successfully_with_all_tiles",
            &TestCombatAssets::test_combat_tileset_builds_successfully_with_all_tiles);
        c.test(
            "test_combat_actor_tileset_builds_successfully_with_41_tiles",
            &TestCombatAssets::test_combat_actor_tileset_builds_successfully_with_41_tiles);
    });

}  // namespace ddd
