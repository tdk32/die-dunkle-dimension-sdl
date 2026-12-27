// Uebersetzt aus tests/test_city_map_extraction.gd
#include "tests/suite.h"

namespace ddd {

class TestCityMapExtraction : public McpTestSuite {
    DDD_CLASS(TestCityMapExtraction, McpTestSuite)
public:
    inline static const String REFERENCE_SUFFIX = "OneDrive/Dokumente/DieDunkleDimension-Referenz"_s;
    static const TypedArray<String>& GENERATED_FILES();
    // --- Nr. 208: gleiche Rolle in einer Stadt heisst gleicher Sprecherkopf -----

    static const TypedArray<String>& CITY_FILES();
    // DREI Rollen tragen im Original ZWEI Sprecherkoepfe, weil das Programm sie
    // ueber verschiedene H-Werte unterscheidet -- der Port fuehrt sie unter
    // demselben `role`-Namen:
    //
    //   twnc 801/802  H=1 "WÄCHTER", H=2 "SCHATZ-WÄCHTER"
    //   twnj 808/816  H=8.8 "KRIEGER", H>8 AND H<8.5 "SPIELER"
    //   twnf 815/---  H=15 "ELFIN", H=16 OHNE Rollenzeile (Abweichung Nr. 212)
    //
    // Der dritte Fall stand bis zum 2026-08-28 nicht hier, und genau daran ist
    // Nr. 208 gescheitert: `gaht_elf_girl_01` ist ueber Z. 269 (J=114) die Rolle
    // H=16, nicht H=15. Fuer H=16 gibt es zwischen Z. 801 und Z. 818 keine
    // Rollenzeile -- der Kopf bleibt beim Artikel aus Z. 800. Der frueher als
    // "Fehler" gewertete Wert war der richtige.
    static const Dictionary& KNOWN_SPLIT_ROLES();
    // Der EINE Sprecherkopf im ganzen Spiel, der nur aus dem Artikel besteht --
    // weil das Original fuer seine Rollennummer keine Rollenzeile hat. Ueber alle
    // acht Treiber maschinell gesucht (Z. 250-279 gegen Z. 801-818): ausser twnf
    // H=16 bleibt nur twne H=11 ohne Rollenzeile, und der ist toter Code (Z. 265
    // setzt ihn fuer Kachel 18, Z. 269 ueberschreibt ihn mit H=16).
    static const Dictionary& ARTICLE_ONLY_HEADERS();

    String suite_name() override;
    Dictionary _read_json(String path);
    String _reference_root();
    bool _skip_without_reference();
    Int _run_extractor(String project_root, String reference_root);
    String _sha256(String path);
    bool _contains_absolute_path(Variant value);
    void test_manifest_contains_seven_cities_plus_castle();
    void test_castle_manifest_source_offsets_and_hashes();
    void test_castle_json_contains_original_king_and_valid_bounds();
    void test_castle_tile_ids_are_valid();
    void test_generated_city_metadata_contains_no_absolute_paths();
    void test_extraction_is_reproducible_for_castle_outputs();
    void test_extractor_rejects_missing_reference_root();
    void test_extractor_rejects_damaged_castle_source();
    void test_the_same_role_always_carries_the_same_speaker_header();
    void test_only_the_documented_headers_are_just_an_article();
    void test_the_article_only_header_keeps_its_trailing_space();
    void test_moving_actors_follow_their_tile_not_their_name();
    void test_patrolling_guards_answer_like_the_standing_ones();
    TypedArray<String> _words_of(Array rules, String npc_id);
    bool _has_reply(Array replies, String npc_id);
};

const TypedArray<String>& TestCityMapExtraction::GENERATED_FILES() {
    static const TypedArray<String> value = array_of<String>(
        {"data/cities/castle.json"_s, "data/cities/city_manifest.json"_s, "data/cities/city_tiles.json"_s,
         "data/cities/city_tiles_manifest.json"_s, "assets/generated/cities/city_tiles.png"_s});
    return value;
}

String TestCityMapExtraction::suite_name() {
    return "city_map_extraction"_s;
}

Dictionary TestCityMapExtraction::_read_json(String path) {
    String text = FileAccess::get_file_as_string(path);
    assert_true(!text.is_empty(), "Datei leer oder fehlt: %s"_s % path);
    Variant data = JSON::parse_string(text);
    assert_true(is<Dictionary>(data), "JSON ist kein Objekt: %s"_s % path);
    return data.to<Dictionary>();
}

String TestCityMapExtraction::_reference_root() {
    String configured = OS::get_environment("DDD_REFERENCE"_s);
    return !configured.is_empty() ? configured : OS::get_environment("USERPROFILE"_s).path_join(REFERENCE_SUFFIX);
}

// Die Originaldateien liegen nicht im Projekt; ohne sie gibt es hier nichts zu pruefen.
bool TestCityMapExtraction::_skip_without_reference() {
    if (DirAccess::dir_exists_absolute(_reference_root().path_join("source/full"_s))) {
        return false;
    }
    skip("Originaldateien fehlen (Umgebungsvariable DDD_REFERENCE)"_s);
    return true;
}

Int TestCityMapExtraction::_run_extractor(String project_root, String reference_root) {
    Array output;
    return OS::execute(
        "python"_s,
        PackedStringArray::of({"tools/extract_city_maps.py"_s, "--reference-root"_s, reference_root, "--project-root"_s, project_root}),
        output, true);
}

String TestCityMapExtraction::_sha256(String path) {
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

bool TestCityMapExtraction::_contains_absolute_path(Variant value) {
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

void TestCityMapExtraction::test_manifest_contains_seven_cities_plus_castle() {
    Dictionary manifest = _read_json("res://data/cities/city_manifest.json"_s);
    assert_eq(to_int(manifest["city_count"_s]), 8);
    Int regular = 0;
    Int castle_count = 0;
    for (Variant entry : each<Variant>(manifest["cities"_s])) {
        if (to_string(entry["city_id"_s]) == "castle"_s) {
            castle_count += 1;
        } else {
            regular += 1;
        }
    }
    assert_eq(regular, 7);
    assert_eq(castle_count, 1);
}

void TestCityMapExtraction::test_castle_manifest_source_offsets_and_hashes() {
    Dictionary manifest = _read_json("res://data/cities/city_manifest.json"_s);
    Dictionary castle;
    for (Variant entry : each<Variant>(manifest["cities"_s])) {
        if (to_string(entry["city_id"_s]) == "castle"_s) {
            castle = entry.to<Dictionary>();
        }
    }
    assert_false(castle.is_empty());
    assert_eq(to_int(castle["area_id"_s]), 2);
    assert_eq(to_int(castle["width"_s]), 35);
    assert_eq(to_int(castle["height"_s]), 43);
    assert_eq(to_int(castle["tile_count"_s]), 1505);
    assert_eq(to_int(castle["data_length"_s]), 1505);
    Dictionary offsets = castle["source_offsets"_s].to<Dictionary>();
    assert_eq(to_string(offsets["map_load_address"_s]), "0x1800"_s);
    assert_eq(to_int(offsets["map_payload_start"_s]), 2);
    assert_eq(to_int(offsets["map_payload_length"_s]), 1505);
    assert_eq(to_string(offsets["town_load_address"_s]), "0x1e01"_s);
    assert_eq(to_int(offsets["town_payload_start"_s]), 2);
    assert_eq(to_int(offsets["town_payload_length"_s]), 19849);
    assert_eq(to_string(offsets["tile_format"_s]), "one unsigned byte per map cell, row-major"_s);
    Dictionary hashes = castle["sha256"_s].to<Dictionary>();
    assert_true(hashes.has("source/full/ddd.mapc.prg"_s));
    assert_true(hashes.has("source/full/ddd.chrc.prg"_s));
    assert_true(hashes.has("source/full/ddd.twnc.prg"_s));
    assert_true(hashes.has("source/full/ddd.code.prg"_s));
}

void TestCityMapExtraction::test_castle_json_contains_original_king_and_valid_bounds() {
    Dictionary data = _read_json("res://data/cities/castle.json"_s);
    assert_eq(to_int(data["area_id"_s]), 2);
    Dictionary entry = data["entry_positions"_s][0].to<Dictionary>();
    assert_true(to_int(entry["x"_s]) >= 0 && to_int(entry["x"_s]) < to_int(data["width"_s]));
    assert_true(to_int(entry["y"_s]) >= 0 && to_int(entry["y"_s]) < to_int(data["height"_s]));
    Dictionary exit = data["exit_positions"_s][0].to<Dictionary>();
    assert_true(to_int(exit["x"_s]) >= 0 && to_int(exit["x"_s]) < to_int(data["width"_s]));
    assert_true(to_int(exit["y"_s]) >= 0 && to_int(exit["y"_s]) < to_int(data["height"_s]));
    bool found = false;
    for (Variant npc : each<Variant>(data["npc_spawns"_s])) {
        if (to_string(invoke(npc, "get"_s, "npc_id"_s, ""_s)) == "castle_king_01"_s) {
            found = true;
            assert_eq(to_string(invoke(npc, "get"_s, "king_id"_s, ""_s)), "casiodorus_rex"_s);
            assert_eq(to_int(npc["local_position"_s]["x"_s]), 16);
            assert_eq(to_int(npc["local_position"_s]["y"_s]), 2);
            assert_eq(to_int(npc["raw_tile"_s]), 51);
            assert_eq(to_int(npc["sprite_id"_s]), 51);
            assert_eq(to_string(npc["movement_type"_s]), "static"_s);
        }
    }
    assert_true(found);
}

void TestCityMapExtraction::test_castle_tile_ids_are_valid() {
    Dictionary data = _read_json("res://data/cities/castle.json"_s);
    for (Variant row : each<Variant>(data["tiles"_s])) {
        for (Variant tile_id : each<Variant>(row)) {
            assert_true(to_int(tile_id) >= 0 && to_int(tile_id) < 256);
        }
    }
}

void TestCityMapExtraction::test_generated_city_metadata_contains_no_absolute_paths() {
    for (String path : array_of<String>(
             {"res://data/cities/castle.json"_s, "res://data/cities/city_manifest.json"_s,
              "res://data/cities/city_tiles_manifest.json"_s})) {
        assert_false(_contains_absolute_path(_read_json(path)), "Absoluter Pfad in %s"_s % path);
    }
}

void TestCityMapExtraction::test_extraction_is_reproducible_for_castle_outputs() {
    if (_skip_without_reference()) {
        return;
    }
    String base = OS::get_user_data_dir().path_join("city_extract_repro"_s);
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

void TestCityMapExtraction::test_extractor_rejects_missing_reference_root() {
    String output_root = OS::get_user_data_dir().path_join("city_extract_missing"_s);
    DirAccess::make_dir_recursive_absolute(output_root);
    assert_true(_run_extractor(output_root, OS::get_user_data_dir().path_join("missing_reference_root"_s)) != 0);
}

void TestCityMapExtraction::test_extractor_rejects_damaged_castle_source() {
    if (_skip_without_reference()) {
        return;
    }
    String script =
        "import pathlib, shutil, sys; src=pathlib.Path(r'%s'); dst=pathlib.Path(r'%s'); full=dst/'source'/'full'; full.mkdir(parents=True, exist_ok=True); [shutil.copy2(p, full/p.name) for p in (src/'source'/'full').glob('ddd.*.prg')]; (full/'ddd.mapc.prg').write_bytes(bytes([0, 24, 98, 97, 100])); sys.exit(0)"_s
        % array({_reference_root(), OS::get_user_data_dir().path_join("damaged_reference"_s)});
    Array prep_output;
    assert_eq(OS::execute("python"_s, PackedStringArray::of({"-c"_s, script}), prep_output, true), 0);
    String output_root = OS::get_user_data_dir().path_join("city_extract_damaged"_s);
    DirAccess::make_dir_recursive_absolute(output_root);
    assert_true(_run_extractor(output_root, OS::get_user_data_dir().path_join("damaged_reference"_s)) != 0);
}

const TypedArray<String>& TestCityMapExtraction::CITY_FILES() {
    static const TypedArray<String> value = array_of<String>(
        {"data/cities/trisdic.json"_s, "data/cities/worthal.json"_s, "data/cities/gaht.json"_s, "data/cities/ackbah.json"_s,
         "data/cities/damraskan.json"_s, "data/cities/muspel.json"_s, "data/cities/mubrak.json"_s, "data/cities/castle.json"_s});
    return value;
}

const Dictionary& TestCityMapExtraction::KNOWN_SPLIT_ROLES() {
    static const Dictionary value = dict(
        {{"data/cities/castle.json"_s, array_of<String>({"guard"_s})},
         {"data/cities/mubrak.json"_s, array_of<String>({"player"_s})},
         {"data/cities/gaht.json"_s, array_of<String>({"elf_girl"_s})}});
    return value;
}

const Dictionary& TestCityMapExtraction::ARTICLE_ONLY_HEADERS() {
    static const Dictionary value = dict({{"data/cities/gaht.json"_s, array_of<String>({"gaht_elf_girl_01"_s})}});
    return value;
}

// Der Sprecherkopf haengt im Original allein an `H`, also an der Rolle
// (Z. 800-819: `GOSUB800` druckt "DER "/"DIE ", die Rollenzeile den Rest).
// Zwei NPCs derselben Rolle koennen deshalb keinen verschiedenen Kopf haben.
void TestCityMapExtraction::test_the_same_role_always_carries_the_same_speaker_header() {
    Int checked = 0;
    for (String path : CITY_FILES()) {
        Dictionary data = _read_json(path);
        Dictionary by_role;
        for (Variant spawn : each<Variant>(data.get("npc_spawns"_s, Array()))) {
            Variant header = invoke(spawn, "get"_s, "speaker_header"_s, Array());
            if (!is<Array>(header) || header.to<Array>().is_empty()) {
                continue;
            }
            String role = to_string(invoke(spawn, "get"_s, "role"_s, ""_s));
            String joined = "|"_s.join(PackedStringArray(header));
            if (!by_role.has(role)) {
                by_role.set(role, Dictionary());
            }
            by_role[role].to<Dictionary>().set(joined, true);
            checked += 1;
        }
        Array allowed = KNOWN_SPLIT_ROLES().get(path, Array()).to<Array>();
        for (Variant role : by_role.keys()) {
            Array variants = by_role[role].to<Dictionary>().keys();
            if (variants.size() <= 1) {
                continue;
            }
            assert_true(
                allowed.has(role),
                "%s: Rolle '%s' traegt %d verschiedene Sprecherkoepfe: %s"_s % array({path, role, variants.size(), variants}));
        }
    }
    assert_gt(checked, 100, "der Lauf muss die Sprecherkoepfe wirklich gesehen haben"_s);
}

// Ein Kopf aus dem blossen Artikel ist die AUSNAHME, nicht der Fehler: er
// steht genau dort, wo das Original fuer die Rollennummer keine Rollenzeile
// hat (ARTICLE_ONLY_HEADERS). Das Pruefmass bleibt beweglich -- es faengt
// jeden weiteren Artikel-Kopf, und es faengt auch den umgekehrten Fehler,
// dass die belegte Ausnahme still ein Rollenwort dazubekommt (Nr. 208).
void TestCityMapExtraction::test_only_the_documented_headers_are_just_an_article() {
    TypedArray<String> seen;
    for (String path : CITY_FILES()) {
        Array expected = ARTICLE_ONLY_HEADERS().get(path, Array()).to<Array>();
        for (Variant spawn : each<Variant>(_read_json(path).get("npc_spawns"_s, Array()))) {
            Variant header = invoke(spawn, "get"_s, "speaker_header"_s, Array());
            if (!is<Array>(header) || header.to<Array>().is_empty()) {
                continue;
            }
            String npc_id = to_string(invoke(spawn, "get"_s, "npc_id"_s, "?"_s));
            String joined = " "_s.join(PackedStringArray(header)).strip_edges();
            bool article_only = joined == "DER"_s || joined == "DIE"_s || joined == "DAS"_s;
            if (article_only) {
                seen.append(npc_id);
                assert_true(
                    expected.has(npc_id), "%s: %s traegt nur den Artikel '%s' -- das Rollenwort fehlt"_s % array({path, npc_id, joined}));
            } else if (expected.has(npc_id)) {
                assert_true(false, "%s: %s hat im Original KEINE Rollenzeile, traegt aber '%s'"_s % array({path, npc_id, joined}));
            }
        }
    }
    for (String path : each<String>(ARTICLE_ONLY_HEADERS().keys())) {
        for (String npc_id : ARTICLE_ONLY_HEADERS()[path].to<TypedArray<String>>()) {
            assert_true(seen.has(npc_id), "%s fehlt ganz -- die belegte Ausnahme muss in den Daten stehen"_s % npc_id);
        }
    }
}

// Z. 800 druckt "DER " und schiebt fuer die weiblichen Rollen drei Stellen
// zurueck, um "DIE " daraus zu machen. Wo keine Rollenzeile folgt, bleibt das
// Nachlaufleerzeichen dieser Korrektur stehen (dieselbe BASIC-Eigenheit wie
// in Nr. 199.2). Es steht am Zeilenende und ist nicht zu sehen -- der Port
// traegt es trotzdem, weil der Kopf sonst kuerzer waere als im Original.
void TestCityMapExtraction::test_the_article_only_header_keeps_its_trailing_space() {
    for (String path : each<String>(ARTICLE_ONLY_HEADERS().keys())) {
        Array wanted = ARTICLE_ONLY_HEADERS()[path].to<TypedArray<String>>();
        for (Variant spawn : each<Variant>(_read_json(path).get("npc_spawns"_s, Array()))) {
            if (!wanted.has(to_string(invoke(spawn, "get"_s, "npc_id"_s, ""_s)))) {
                continue;
            }
            PackedStringArray header = PackedStringArray(invoke(spawn, "get"_s, "speaker_header"_s, Array()));
            assert_eq(header.size(), 1, "der Kopf ist einzeilig"_s);
            assert_eq(header[0], "DIE "_s, "Artikel samt Nachlaufleerzeichen aus Z. 800"_s);
        }
    }
}

// Abweichung Nr. 213 -- das Pruefmass zum groessten Fund der 70. Sitzung.
//
// `DATA 50100` fuehrt je beweglicher Figur VIER Werte
// (`6 ... FORI=0TO3:READA(I),P(I),Q(I),H(I)`); der vierte ist die Kachel, mit
// der sie in den Kartenpuffer gepokt wird (`8 ... POKEP(I),H(I)`). In ALLEN
// sieben Stadttreibern lautet diese Spalte `17,17,21,21`, und Z. 260 liest
// genau sie:
//
//   260 J=PEEK(892+J):SYS5681:H=0:IFJ=21THENH=1
//
// Kachel 21 ist also eine vollwertige Wache, Kachel 17 bekommt keine Rolle
// und faellt in Z. 279 auf "KEINE ANTWORT!". Der Port hielt bis zum
// 2026-08-28 alle vier fuer rollenlose "Bewohner" -- vierzehn Wachen zu
// wenig, vierzehn Gespraeche zu viel.
//
// Beweglich ist das Mass, weil es die Kachel liest und nicht die Namen: eine
// achte Stadt oder eine geaenderte DATA-Zeile faellt sofort auf.
void TestCityMapExtraction::test_moving_actors_follow_their_tile_not_their_name() {
    Int guards = 0;
    Int mutes = 0;
    for (String path : CITY_FILES()) {
        if (path == "data/cities/castle.json"_s) {
            continue;
        }
        for (Variant spawn : each<Variant>(_read_json(path).get("npc_spawns"_s, Array()))) {
            String npc_id = to_string(invoke(spawn, "get"_s, "npc_id"_s, ""_s));
            if (!npc_id.contains("_moving_"_s)) {
                continue;
            }
            switch (to_int(invoke(spawn, "get"_s, "raw_tile"_s, 0))) {
                case 21: {
                    guards += 1;
                    assert_eq(to_string(invoke(spawn, "get"_s, "role"_s, ""_s)), "guard"_s, npc_id);
                    assert_true(truthy(invoke(spawn, "get"_s, "interaction_supported"_s, false)), npc_id);
                    assert_eq(
                        PackedStringArray(invoke(spawn, "get"_s, "speaker_header"_s, Array())), PackedStringArray::of({"DER WÄCHTER"_s}),
                        npc_id);
                    assert_eq(
                        PackedStringArray(invoke(spawn, "get"_s, "greeting_lines"_s, Array())),
                        PackedStringArray::of({"DU SPRICHST"_s, "EINE WACHE AN."_s}), npc_id);
                    break;
                }
                case 17: {
                    mutes += 1;
                    assert_false(
                        truthy(invoke(spawn, "get"_s, "interaction_supported"_s, true)),
                        "%s hat keine Rollennummer und darf kein Gespraech oeffnen"_s % npc_id);
                    assert_eq(to_string(invoke(spawn, "get"_s, "role"_s, ""_s)), ""_s, npc_id);
                    break;
                }
                default: {
                    assert_true(false, "%s traegt eine unerwartete Kachel"_s % npc_id);
                    break;
                }
            }
        }
    }
    assert_eq(guards, 14, "zwei patrouillierende Wachen je Stadt, sieben Staedte"_s);
    assert_eq(mutes, 14, "und zwei stumme Figuren je Stadt"_s);
}

// Die Gegenprobe auf der Sprechseite: jede patrouillierende Wache muss
// dieselben generischen Antworten und dieselben Schluesselwoerter kennen wie
// die stehenden Wachen ihrer Stadt -- Z. 401/402 binden an die ROLLE, nicht
// an die Figur. Ohne diesen Test faellt ein NPC ohne Antwortsatz nicht auf:
// `test_every_npc_with_a_speaker_header_has_a_reply_set` prueft nur NPCs, die
// bereits einen Sprecherkopf haben.
void TestCityMapExtraction::test_patrolling_guards_answer_like_the_standing_ones() {
    Array replies = _read_json("data/quests/generic_npc_replies.json"_s).get("replies"_s, Array()).to<Array>();
    Array rules = _read_json("data/quests/dialogue_rules.json"_s).get("dialogue_rules"_s, Array()).to<Array>();
    for (String path : CITY_FILES()) {
        if (path == "data/cities/castle.json"_s) {
            continue;
        }
        String city = path.get_file().get_basename();
        String model = "%s_guard_01"_s % city;
        TypedArray<String> model_words = _words_of(rules, model);
        assert_gt(model_words.size(), 0, "%s muss es geben"_s % model);
        for (Variant spawn : each<Variant>(_read_json(path).get("npc_spawns"_s, Array()))) {
            String npc_id = to_string(invoke(spawn, "get"_s, "npc_id"_s, ""_s));
            if (!npc_id.contains("_moving_"_s) || to_int(invoke(spawn, "get"_s, "raw_tile"_s, 0)) != 21) {
                continue;
            }
            assert_eq(_words_of(rules, npc_id), model_words, "%s kennt nicht dieselben Woerter wie %s"_s % array({npc_id, model}));
            assert_true(_has_reply(replies, npc_id), "%s ohne generischen Antwortsatz"_s % npc_id);
        }
    }
}

TypedArray<String> TestCityMapExtraction::_words_of(Array rules, String npc_id) {
    TypedArray<String> words;
    for (Variant rule : rules) {
        if (to_string(rule.to<Dictionary>().get("npc_id"_s, ""_s)) == npc_id) {
            words.append(to_string(rule.to<Dictionary>().get("input_text"_s, ""_s)));
        }
    }
    words.sort();
    return words;
}

bool TestCityMapExtraction::_has_reply(Array replies, String npc_id) {
    for (Variant entry : replies) {
        if (to_string(entry.to<Dictionary>().get("npc_id"_s, ""_s)) == npc_id) {
            return true;
        }
    }
    return false;
}

static const ClassBinder<TestCityMapExtraction> binder_TestCityMapExtraction(
    "TestCityMapExtraction", "res://tests/test_city_map_extraction.gd", [](ClassInfo& c) {
        c.test("test_manifest_contains_seven_cities_plus_castle", &TestCityMapExtraction::test_manifest_contains_seven_cities_plus_castle);
        c.test("test_castle_manifest_source_offsets_and_hashes", &TestCityMapExtraction::test_castle_manifest_source_offsets_and_hashes);
        c.test(
            "test_castle_json_contains_original_king_and_valid_bounds",
            &TestCityMapExtraction::test_castle_json_contains_original_king_and_valid_bounds);
        c.test("test_castle_tile_ids_are_valid", &TestCityMapExtraction::test_castle_tile_ids_are_valid);
        c.test(
            "test_generated_city_metadata_contains_no_absolute_paths",
            &TestCityMapExtraction::test_generated_city_metadata_contains_no_absolute_paths);
        c.test(
            "test_extraction_is_reproducible_for_castle_outputs",
            &TestCityMapExtraction::test_extraction_is_reproducible_for_castle_outputs);
        c.test("test_extractor_rejects_missing_reference_root", &TestCityMapExtraction::test_extractor_rejects_missing_reference_root);
        c.test("test_extractor_rejects_damaged_castle_source", &TestCityMapExtraction::test_extractor_rejects_damaged_castle_source);
        c.test(
            "test_the_same_role_always_carries_the_same_speaker_header",
            &TestCityMapExtraction::test_the_same_role_always_carries_the_same_speaker_header);
        c.test(
            "test_only_the_documented_headers_are_just_an_article",
            &TestCityMapExtraction::test_only_the_documented_headers_are_just_an_article);
        c.test(
            "test_the_article_only_header_keeps_its_trailing_space",
            &TestCityMapExtraction::test_the_article_only_header_keeps_its_trailing_space);
        c.test(
            "test_moving_actors_follow_their_tile_not_their_name",
            &TestCityMapExtraction::test_moving_actors_follow_their_tile_not_their_name);
        c.test(
            "test_patrolling_guards_answer_like_the_standing_ones",
            &TestCityMapExtraction::test_patrolling_guards_answer_like_the_standing_ones);
    });

}  // namespace ddd
