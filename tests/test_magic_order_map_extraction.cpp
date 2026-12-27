// Uebersetzt aus tests/test_magic_order_map_extraction.gd
#include "tests/suite.h"

#include "game/magic_orders/magic_order_tile_catalog.h"

namespace ddd {

class TestMagicOrderMapExtraction : public McpTestSuite {
    DDD_CLASS(TestMagicOrderMapExtraction, McpTestSuite)
public:
    inline static const String REFERENCE_SUFFIX = "OneDrive/Dokumente/DieDunkleDimension-Referenz"_s;
    static const TypedArray<String>& GENERATED_FILES();
    // --- Die Farbtabellen der Ordenstreiber (Abweichung Nr. 255) ------------

    // Beide Treiber schreiben in Z. 2-3 die Farbtabelle `$C800` um, BEVOR die
    // Karte gezeichnet wird -- `twnk` zehn Zellen, `twnl` elf. Der Atlas ist
    // aus `ddd.code.prg` gezeichnet und kannte sie bis zum 2026-09-05 nicht;
    // damit trug **jede einzelne Kachel beider Orte** die falsche Farbe.
    //
    // Die Sollwerte sind **am laufenden Treiber gelesen** (2026-09-05,
    // Speicherabzug `$C800`–`$C8FF` gegen die Datei): genau diese Zellen
    // weichen nach dem Start ab, und keine weitere.
    static const Dictionary& WHITE_CIRCLE_DRIVER_COLOURS();
    static const Dictionary& WHITE_CIRCLE_FILE_COLOURS();
    static const Dictionary& BLACK_TOWER_DRIVER_COLOURS();
    static const Dictionary& BLACK_TOWER_FILE_COLOURS();
    // --- Die Mauerkachel liegt weiss im Atlas (Abweichung Nr. 256) ----------
    //
    // `ddd.twnk.prg`/`ddd.twnl.prg` Z. 3026-3028 blenden die Mauer nach dem
    // gelungenen BANNBRECHER in vier Stufen aus (Weiss, Hellgrau, Mittelgrau,
    // Schwarz). `TileData.modulate` multipliziert -- das trifft nur von einer
    // weiss gezeichneten Kachel aus.
    //
    // Beide Treiber setzen Kachel 0 in Z. 2 ohnehin auf Weiss (`POKE51200,1`),
    // am Bild aendert sich hier also nichts. Genau deshalb steht das Pruefmass
    // da: **die Regel darf nicht von diesem Zufall getragen werden.** Faellt
    // der Startwert einmal anders aus, faellt es hier auf und nicht erst an
    // einer Ausblendung, die niemand ansieht.
    static constexpr Int WALL_TILE_ID = 0;

    String suite_name() override;
    Variant _read_json(String path);
    Dictionary _read_json_dict(String path);
    String _reference_root();
    bool _skip_without_reference();
    Int _run_extractor(String project_root, String reference_root);
    String _sha256(String path);
    bool _contains_absolute_path(Variant value);
    void test_manifest_contains_exactly_two_locations();
    void test_area_ids_match_analysis();
    void test_map_dimensions_and_tile_bounds();
    void test_entry_and_exit_within_bounds();
    void test_white_circle_has_nine_npcs_including_master();
    void test_black_tower_has_eight_npcs_no_master();
    void test_npc_positions_are_unique_and_in_bounds();
    void test_spell_teachers_and_offers_reference_valid_spell_ids();
    void test_generated_metadata_contains_no_absolute_paths();
    void test_extraction_is_reproducible();
    void test_extractor_rejects_missing_reference_root();
    void test_extractor_rejects_damaged_map_source();
    Dictionary _order_tile_colours(String location_id);
    void test_both_orders_carry_the_colours_their_driver_pokes();
    void test_the_order_colours_really_differ_from_the_file();
    void test_the_two_orders_do_not_share_their_colours();
    void test_the_dead_restore_routine_did_not_win();
    Dictionary _runtime_recoloured(String location_id);
    void test_both_orders_mark_the_wall_tile_as_runtime_recoloured();
    void test_the_catalog_hands_the_wall_colour_to_the_controller();
};

const TypedArray<String>& TestMagicOrderMapExtraction::GENERATED_FILES() {
    static const TypedArray<String> value = array_of<String>(
        {"data/magic_orders/white_circle.json"_s, "data/magic_orders/black_tower.json"_s, "data/magic_orders/magic_order_manifest.json"_s,
         "data/magic_orders/magic_order_tile_catalog.json"_s, "data/magic_orders/magic_order_tiles.json"_s,
         "data/magic_orders/magic_order_tiles_manifest.json"_s, "data/magic_orders/spell_teachers.json"_s,
         "data/magic_orders/spell_offers.json"_s, "assets/generated/magic_orders/magic_order_tiles.png"_s});
    return value;
}

String TestMagicOrderMapExtraction::suite_name() {
    return "magic_order_map_extraction"_s;
}

Variant TestMagicOrderMapExtraction::_read_json(String path) {
    String text = FileAccess::get_file_as_string(path);
    assert_true(!text.is_empty(), "Datei leer oder fehlt: %s"_s % path);
    return JSON::parse_string(text);
}

Dictionary TestMagicOrderMapExtraction::_read_json_dict(String path) {
    Variant data = _read_json(path);
    assert_true(is<Dictionary>(data), "JSON ist kein Objekt: %s"_s % path);
    return data.to<Dictionary>();
}

String TestMagicOrderMapExtraction::_reference_root() {
    String configured = OS::get_environment("DDD_REFERENCE"_s);
    return !configured.is_empty() ? configured : OS::get_environment("USERPROFILE"_s).path_join(REFERENCE_SUFFIX);
}

// Die Originaldateien liegen nicht im Projekt; ohne sie gibt es hier nichts zu pruefen.
bool TestMagicOrderMapExtraction::_skip_without_reference() {
    if (DirAccess::dir_exists_absolute(_reference_root().path_join("source/full"_s))) {
        return false;
    }
    skip("Originaldateien fehlen (Umgebungsvariable DDD_REFERENCE)"_s);
    return true;
}

Int TestMagicOrderMapExtraction::_run_extractor(String project_root, String reference_root) {
    Array output;
    return OS::execute(
        "python"_s,
        PackedStringArray::of(
            {"tools/extract_magic_order_maps.py"_s, "--reference-root"_s, reference_root, "--project-root"_s, project_root}),
        output, true);
}

String TestMagicOrderMapExtraction::_sha256(String path) {
    Ref<HashingContext> context = make<HashingContext>();
    Int error = context->start(HashingContext::HASH_SHA256);
    assert_eq(error, OK);
    Ref<FileAccess> file = FileAccess::open(path, FileAccess::READ);
    assert_true(file != nullptr, "Datei fehlt: %s"_s % path);
    while (file->get_position() < file->get_length()) {
        context->update(file->get_buffer(mini(65536, file->get_length() - file->get_position())));
    }
    file->close();
    return context->finish().hex_encode();
}

bool TestMagicOrderMapExtraction::_contains_absolute_path(Variant value) {
    if (is<String>(value)) {
        String text = to_string(value);
        return text.contains("C:\\"_s) || text.contains("C:/"_s) || text.contains("\\Users\\"_s);
    }
    if (is<Dictionary>(value)) {
        for (Variant key : value.to<Dictionary>().keys()) {
            if (_contains_absolute_path(value.to<Dictionary>()[key])) {
                return true;
            }
        }
    }
    if (is<Array>(value)) {
        for (Variant entry : each<Variant>(value)) {
            if (_contains_absolute_path(entry)) {
                return true;
            }
        }
    }
    return false;
}

void TestMagicOrderMapExtraction::test_manifest_contains_exactly_two_locations() {
    Dictionary manifest = _read_json_dict("res://data/magic_orders/magic_order_manifest.json"_s);
    assert_eq(to_int(manifest["location_count"_s]), 2);
    Array ids;
    for (Variant entry : each<Variant>(manifest["locations"_s])) {
        ids.append(to_string(entry["location_id"_s]));
    }
    assert_true(ids.has("white_circle"_s));
    assert_true(ids.has("black_tower"_s));
}

void TestMagicOrderMapExtraction::test_area_ids_match_analysis() {
    Dictionary white = _read_json_dict("res://data/magic_orders/white_circle.json"_s);
    Dictionary black = _read_json_dict("res://data/magic_orders/black_tower.json"_s);
    assert_eq(to_int(white["area_id"_s]), 10);
    assert_eq(to_int(black["area_id"_s]), 11);
    assert_eq(to_string(white["order"_s]), "weisse_magie"_s);
    assert_eq(to_string(black["order"_s]), "schwarze_magie"_s);
    assert_eq(to_int(white["world_tile_id"_s]), 16);
    assert_eq(to_int(black["world_tile_id"_s]), 15);
    assert_eq(to_int(white["world_position"_s]["x"_s]), 87);
    assert_eq(to_int(white["world_position"_s]["y"_s]), 12);
    assert_eq(to_int(black["world_position"_s]["x"_s]), 37);
    assert_eq(to_int(black["world_position"_s]["y"_s]), 63);
}

void TestMagicOrderMapExtraction::test_map_dimensions_and_tile_bounds() {
    for (String location_path :
         array_of<String>({"res://data/magic_orders/white_circle.json"_s, "res://data/magic_orders/black_tower.json"_s})) {
        Dictionary data = _read_json_dict(location_path);
        assert_eq(to_int(data["width"_s]), 35);
        assert_eq(to_int(data["height"_s]), 43);
        assert_eq(to_int(invoke(data["tiles"_s], "size"_s)), 43);
        for (Variant row : each<Variant>(data["tiles"_s])) {
            assert_eq(to_int(invoke(row, "size"_s)), 35);
            for (Variant tile_id : each<Variant>(row)) {
                assert_true(to_int(tile_id) >= 0 && to_int(tile_id) < 256);
            }
        }
    }
}

void TestMagicOrderMapExtraction::test_entry_and_exit_within_bounds() {
    for (String location_path :
         array_of<String>({"res://data/magic_orders/white_circle.json"_s, "res://data/magic_orders/black_tower.json"_s})) {
        Dictionary data = _read_json_dict(location_path);
        Int width = to_int(data["width"_s]);
        Int height = to_int(data["height"_s]);
        Dictionary entry = data["entry_positions"_s][0].to<Dictionary>();
        assert_true(to_int(entry["x"_s]) >= 0 && to_int(entry["x"_s]) < width);
        assert_true(to_int(entry["y"_s]) >= 0 && to_int(entry["y"_s]) < height);
        Dictionary exit_pos = data["exit_positions"_s][0].to<Dictionary>();
        assert_true(to_int(exit_pos["x"_s]) >= 0 && to_int(exit_pos["x"_s]) < width);
        assert_true(to_int(exit_pos["y"_s]) >= 0 && to_int(exit_pos["y"_s]) < height);
    }
}

void TestMagicOrderMapExtraction::test_white_circle_has_nine_npcs_including_master() {
    Dictionary data = _read_json_dict("res://data/magic_orders/white_circle.json"_s);
    assert_eq(to_int(invoke(data["npc_spawns"_s], "size"_s)), 9);
    assert_true(invoke(data["unresolved_values"_s]["missing_teacher_matches"_s], "is_empty"_s).to<bool>());
    bool found_master = false;
    for (Variant npc : each<Variant>(data["npc_spawns"_s])) {
        if (to_string(npc["npc_id"_s]) == "white_circle_garthim"_s) {
            found_master = true;
            assert_eq(to_string(npc["role"_s]), "spell_master"_s);
            assert_eq(to_int(npc["spell_id"_s]), -1);
        }
    }
    assert_true(found_master);
}

void TestMagicOrderMapExtraction::test_black_tower_has_eight_npcs_no_master() {
    Dictionary data = _read_json_dict("res://data/magic_orders/black_tower.json"_s);
    assert_eq(to_int(invoke(data["npc_spawns"_s], "size"_s)), 8);
    assert_true(invoke(data["unresolved_values"_s]["missing_teacher_matches"_s], "is_empty"_s).to<bool>());
    for (Variant npc : each<Variant>(data["npc_spawns"_s])) {
        assert_true(to_string(npc["role"_s]) != "spell_master"_s);
    }
}

void TestMagicOrderMapExtraction::test_npc_positions_are_unique_and_in_bounds() {
    for (String location_path :
         array_of<String>({"res://data/magic_orders/white_circle.json"_s, "res://data/magic_orders/black_tower.json"_s})) {
        Dictionary data = _read_json_dict(location_path);
        Int width = to_int(data["width"_s]);
        Int height = to_int(data["height"_s]);
        Dictionary seen;
        for (Variant npc : each<Variant>(data["npc_spawns"_s])) {
            Dictionary pos = npc["local_position"_s].to<Dictionary>();
            Int x = to_int(pos["x"_s]);
            Int y = to_int(pos["y"_s]);
            assert_true(x >= 0 && x < width);
            assert_true(y >= 0 && y < height);
            String key = "%d,%d"_s % array({x, y});
            assert_false(seen.has(key), "Doppelte NPC-Position in %s: %s"_s % array({location_path, key}));
            seen.set(key, true);
        }
    }
}

void TestMagicOrderMapExtraction::test_spell_teachers_and_offers_reference_valid_spell_ids() {
    Dictionary teachers = _read_json_dict("res://data/magic_orders/spell_teachers.json"_s);
    Dictionary offers = _read_json_dict("res://data/magic_orders/spell_offers.json"_s);
    assert_eq(to_int(teachers["teacher_count"_s]), 17);
    assert_eq(to_int(offers["offer_count"_s]), 16);
    Dictionary seen_spell_ids;
    for (Variant offer : each<Variant>(offers["offers"_s])) {
        Int spell_id = to_int(offer["spell_id"_s]);
        assert_true(spell_id >= 1 && spell_id <= 16);
        assert_false(seen_spell_ids.has(spell_id), "Zauber-ID doppelt vergeben: %d"_s % spell_id);
        seen_spell_ids.set(spell_id, true);
        assert_true(to_int(offer["gold_cost"_s]) > 0);
        assert_true(to_int(offer["intelligence_requirement"_s]) > 0);
    }
    assert_eq(seen_spell_ids.size(), 16);
}

void TestMagicOrderMapExtraction::test_generated_metadata_contains_no_absolute_paths() {
    for (String path : array_of<String>(
             {"res://data/magic_orders/white_circle.json"_s, "res://data/magic_orders/black_tower.json"_s,
              "res://data/magic_orders/magic_order_manifest.json"_s, "res://data/magic_orders/spell_teachers.json"_s,
              "res://data/magic_orders/spell_offers.json"_s})) {
        assert_false(_contains_absolute_path(_read_json(path)), "Absoluter Pfad in %s"_s % path);
    }
}

void TestMagicOrderMapExtraction::test_extraction_is_reproducible() {
    if (_skip_without_reference()) {
        return;
    }
    String base = OS::get_user_data_dir().path_join("magic_order_extract_repro"_s);
    String first = base.path_join("first"_s);
    String second = base.path_join("second"_s);
    DirAccess::make_dir_recursive_absolute(first);
    DirAccess::make_dir_recursive_absolute(second);
    assert_eq(_run_extractor(first, _reference_root()), 0);
    assert_eq(_run_extractor(second, _reference_root()), 0);
    for (String rel : GENERATED_FILES()) {
        [&] {
            const String part1 = _sha256(first.path_join(rel));
            const String part2 = _sha256(second.path_join(rel));
            const String part3 = rel;
            return assert_eq(part1, part2, part3);
        }();
    }
}

void TestMagicOrderMapExtraction::test_extractor_rejects_missing_reference_root() {
    String output_root = OS::get_user_data_dir().path_join("magic_order_extract_missing"_s);
    DirAccess::make_dir_recursive_absolute(output_root);
    assert_true(_run_extractor(output_root, OS::get_user_data_dir().path_join("missing_reference_root"_s)) != 0);
}

void TestMagicOrderMapExtraction::test_extractor_rejects_damaged_map_source() {
    if (_skip_without_reference()) {
        return;
    }
    String script =
        "import pathlib, shutil, sys; src=pathlib.Path(r'%s'); dst=pathlib.Path(r'%s'); full=dst/'source'/'full'; full.mkdir(parents=True, exist_ok=True); [shutil.copy2(p, full/p.name) for p in (src/'source'/'full').glob('ddd.*.prg')]; (full/'ddd.mapk.prg').write_bytes(bytes([0, 24, 98, 97, 100])); sys.exit(0)"_s
        % array({_reference_root(), OS::get_user_data_dir().path_join("damaged_magic_order_reference"_s)});
    Array prep_output;
    assert_eq(OS::execute("python"_s, PackedStringArray::of({"-c"_s, script}), prep_output, true), 0);
    String output_root = OS::get_user_data_dir().path_join("magic_order_extract_damaged"_s);
    DirAccess::make_dir_recursive_absolute(output_root);
    assert_true(_run_extractor(output_root, OS::get_user_data_dir().path_join("damaged_magic_order_reference"_s)) != 0);
}

const Dictionary& TestMagicOrderMapExtraction::WHITE_CIRCLE_DRIVER_COLOURS() {
    static const Dictionary value = dict({{0, 1}, {4, 5}, {5, 8}, {8, 12}, {9, 15}, {11, 11}, {19, 1}, {21, 1}, {23, 15}, {28, 1}});
    return value;
}

const Dictionary& TestMagicOrderMapExtraction::WHITE_CIRCLE_FILE_COLOURS() {
    static const Dictionary value = dict({{0, 6}, {4, 13}, {5, 5}, {8, 15}, {9, 8}, {11, 1}, {19, 8}, {21, 7}, {23, 10}, {28, 15}});
    return value;
}

const Dictionary& TestMagicOrderMapExtraction::BLACK_TOWER_DRIVER_COLOURS() {
    static const Dictionary value =
        dict({{0, 1}, {8, 12}, {9, 15}, {11, 11}, {19, 1}, {21, 1}, {23, 15}, {24, 1}, {26, 12}, {28, 1}, {113, 7}});
    return value;
}

const Dictionary& TestMagicOrderMapExtraction::BLACK_TOWER_FILE_COLOURS() {
    static const Dictionary value =
        dict({{0, 6}, {8, 15}, {9, 8}, {11, 1}, {19, 8}, {21, 7}, {23, 10}, {24, 15}, {26, 1}, {28, 15}, {113, 8}});
    return value;
}

Dictionary TestMagicOrderMapExtraction::_order_tile_colours(String location_id) {
    Dictionary tiles = _read_json_dict("res://data/magic_orders/magic_order_tiles.json"_s);
    Dictionary location = tiles["locations"_s].to<Dictionary>()[location_id].to<Dictionary>();
    Dictionary out;
    for (Variant key : location["tiles"_s].to<Dictionary>().keys()) {
        Dictionary entry = location["tiles"_s].to<Dictionary>()[key].to<Dictionary>();
        out.set(to_int(key), to_int(entry["color_index"_s]));
    }
    return out;
}

void TestMagicOrderMapExtraction::test_both_orders_carry_the_colours_their_driver_pokes() {
    for (Dictionary row : array_of<Dictionary>(
             {dict({{"id"_s, "white_circle"_s}, {"soll"_s, WHITE_CIRCLE_DRIVER_COLOURS()}, {"quelle"_s, "ddd.twnk.prg Z. 2-3"_s}}),
              dict({{"id"_s, "black_tower"_s}, {"soll"_s, BLACK_TOWER_DRIVER_COLOURS()}, {"quelle"_s, "ddd.twnl.prg Z. 2-3"_s}})})) {
        Dictionary colours = _order_tile_colours(to_string(row["id"_s]));
        Dictionary soll = row["soll"_s].to<Dictionary>();
        for (Variant tile_id : soll.keys()) {
            assert_true(colours.has(tile_id), "%s: Kachel %d fehlt"_s % array({row["id"_s], tile_id}));
            assert_eq(colours[tile_id], to_int(soll[tile_id]), "%s Kachel %d -- %s"_s % array({row["id"_s], tile_id, row["quelle"_s]}));
        }
    }
}

// Bewegliches Pruefmass: ohne den Override stuenden die Dateiwerte da, und
// sie sind an JEDER Stelle andere.
void TestMagicOrderMapExtraction::test_the_order_colours_really_differ_from_the_file() {
    for (TypedArray<Dictionary> paar : array_of<TypedArray<Dictionary>>(
             {array_of<Dictionary>({WHITE_CIRCLE_DRIVER_COLOURS(), WHITE_CIRCLE_FILE_COLOURS()}),
              array_of<Dictionary>({BLACK_TOWER_DRIVER_COLOURS(), BLACK_TOWER_FILE_COLOURS()})})) {
        Dictionary treiber = paar[0];
        Dictionary datei = paar[1];
        assert_eq(treiber.size(), datei.size());
        for (Variant tile_id : treiber.keys()) {
            assert_ne(to_int(treiber[tile_id]), to_int(datei[tile_id]), "Kachel %d unterscheidet sich gar nicht"_s % tile_id);
        }
    }
}

// **Die zwei Orden teilen sich einen Atlas, aber nicht ihre Farben.**
// `twnl` faerbt Kachel 24, 26 und 113, `twnk` dafuer 4 und 5. Ein Override,
// der beide Zeilen gleich behandelt, faellt hier auf.
void TestMagicOrderMapExtraction::test_the_two_orders_do_not_share_their_colours() {
    Dictionary weiss = _order_tile_colours("white_circle"_s);
    Dictionary schwarz = _order_tile_colours("black_tower"_s);
    assert_eq(weiss[4], 5, "twnk Z. 3 POKE51204,5"_s);
    assert_eq(schwarz[4], 13, "twnl laesst Kachel 4 in Ruhe -- Dateiwert"_s);
    assert_eq(schwarz[26], 12, "twnl Z. 3 POKE51226,12"_s);
    assert_eq(weiss[26], 1, "twnk laesst Kachel 26 in Ruhe -- Dateiwert"_s);
    assert_ne(weiss[4], schwarz[4]);
    assert_ne(weiss[26], schwarz[26]);
}

// `twnl` Z. 40000/40001 wiederholt die Folge aus Z. 2/3, ist aber toter
// Code -- kein `GOSUB` und kein `GOTO` im ganzen Treiber trifft ihn. Er
// unterscheidet sich in genau EINER Zelle, und am laufenden Treiber steht
// dort die 7 aus Z. 3. Wer die tote Fassung nimmt, faerbt die
// Zauberertafel falsch.
void TestMagicOrderMapExtraction::test_the_dead_restore_routine_did_not_win() {
    assert_eq(_order_tile_colours("black_tower"_s)[113], 7, "ddd.twnl.prg Z. 3 POKE51313,7 -- nicht die 1 aus Z. 40001"_s);
}

Dictionary TestMagicOrderMapExtraction::_runtime_recoloured(String location_id) {
    Dictionary tiles = _read_json_dict("res://data/magic_orders/magic_order_tiles.json"_s);
    Dictionary location = tiles["locations"_s].to<Dictionary>()[location_id].to<Dictionary>();
    Dictionary out;
    for (Variant key : location["tiles"_s].to<Dictionary>().keys()) {
        Dictionary entry = location["tiles"_s].to<Dictionary>()[key].to<Dictionary>();
        if (truthy(entry.get("runtime_recoloured"_s, false))) {
            out.set(to_int(key), to_int(entry["color_index"_s]));
        }
    }
    return out;
}

void TestMagicOrderMapExtraction::test_both_orders_mark_the_wall_tile_as_runtime_recoloured() {
    for (String location_id : array_of<String>({"white_circle"_s, "black_tower"_s})) {
        Dictionary marked = _runtime_recoloured(location_id);
        assert_eq(marked.keys(), array({WALL_TILE_ID}), "%s -- nur die Mauerkachel wird zur Laufzeit umgefaerbt"_s % location_id);
        assert_eq(to_int(marked[WALL_TILE_ID]), 1, "%s -- Grundfarbe aus Z. 2 POKE51200,1"_s % location_id);
    }
}

// Der Katalog reicht die Grundfarbe an den Controller weiter; ohne diesen
// Weg bliebe die Kachel nach dem Laden unmoduliert.
void TestMagicOrderMapExtraction::test_the_catalog_hands_the_wall_colour_to_the_controller() {
    Ref<MagicOrderTileCatalog> catalog = make<MagicOrderTileCatalog>();
    assert_true(catalog->load_default(), catalog->last_error);
    for (String location_id : array_of<String>({"white_circle"_s, "black_tower"_s})) {
        Dictionary base_colors = catalog->get_base_color_indices(location_id);
        assert_eq(base_colors.size(), 1, "%s"_s % location_id);
        assert_eq(to_int(base_colors[WALL_TILE_ID]), 1, "%s"_s % location_id);
    }
}

static const ClassBinder<TestMagicOrderMapExtraction> binder_TestMagicOrderMapExtraction(
    "TestMagicOrderMapExtraction", "res://tests/test_magic_order_map_extraction.gd", [](ClassInfo& c) {
        c.test("test_manifest_contains_exactly_two_locations", &TestMagicOrderMapExtraction::test_manifest_contains_exactly_two_locations);
        c.test("test_area_ids_match_analysis", &TestMagicOrderMapExtraction::test_area_ids_match_analysis);
        c.test("test_map_dimensions_and_tile_bounds", &TestMagicOrderMapExtraction::test_map_dimensions_and_tile_bounds);
        c.test("test_entry_and_exit_within_bounds", &TestMagicOrderMapExtraction::test_entry_and_exit_within_bounds);
        c.test(
            "test_white_circle_has_nine_npcs_including_master",
            &TestMagicOrderMapExtraction::test_white_circle_has_nine_npcs_including_master);
        c.test("test_black_tower_has_eight_npcs_no_master", &TestMagicOrderMapExtraction::test_black_tower_has_eight_npcs_no_master);
        c.test("test_npc_positions_are_unique_and_in_bounds", &TestMagicOrderMapExtraction::test_npc_positions_are_unique_and_in_bounds);
        c.test(
            "test_spell_teachers_and_offers_reference_valid_spell_ids",
            &TestMagicOrderMapExtraction::test_spell_teachers_and_offers_reference_valid_spell_ids);
        c.test(
            "test_generated_metadata_contains_no_absolute_paths",
            &TestMagicOrderMapExtraction::test_generated_metadata_contains_no_absolute_paths);
        c.test("test_extraction_is_reproducible", &TestMagicOrderMapExtraction::test_extraction_is_reproducible);
        c.test(
            "test_extractor_rejects_missing_reference_root", &TestMagicOrderMapExtraction::test_extractor_rejects_missing_reference_root);
        c.test("test_extractor_rejects_damaged_map_source", &TestMagicOrderMapExtraction::test_extractor_rejects_damaged_map_source);
        c.test(
            "test_both_orders_carry_the_colours_their_driver_pokes",
            &TestMagicOrderMapExtraction::test_both_orders_carry_the_colours_their_driver_pokes);
        c.test(
            "test_the_order_colours_really_differ_from_the_file",
            &TestMagicOrderMapExtraction::test_the_order_colours_really_differ_from_the_file);
        c.test(
            "test_the_two_orders_do_not_share_their_colours", &TestMagicOrderMapExtraction::test_the_two_orders_do_not_share_their_colours);
        c.test("test_the_dead_restore_routine_did_not_win", &TestMagicOrderMapExtraction::test_the_dead_restore_routine_did_not_win);
        c.test(
            "test_both_orders_mark_the_wall_tile_as_runtime_recoloured",
            &TestMagicOrderMapExtraction::test_both_orders_mark_the_wall_tile_as_runtime_recoloured);
        c.test(
            "test_the_catalog_hands_the_wall_colour_to_the_controller",
            &TestMagicOrderMapExtraction::test_the_catalog_hands_the_wall_colour_to_the_controller);
    });

}  // namespace ddd
