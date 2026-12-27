// Uebersetzt aus tests/test_dungeon_monster_mapping_catalog.gd
#include "tests/suite.h"

#include "game/combat/combat_enemy_stats.h"
#include "game/dungeon3d/dungeon_monster_stats.h"

namespace ddd {

// Validiert die vollstaendige 32-Eintraege-Ego-3D-Dungeon-Monstertabelle
// (DungeonMonsterStats/data/enemies/dungeon_monster_stats.json, siehe
// tools/extract_dungeon_monster_stats.py,
// docs/dungeon_monster_to_combat_entry_mapping.md). Deckt sowohl die
// "alle 32"- als auch die (in der Aufgabenstellung urspruenglich
// vorgesehene) "20 bestaetigt"/"12 offen"-Pruefung ab -- diese Trennung
// entfaellt inhaltlich, weil ALLE 32 Eintraege direkt aus ddd.assm.prg
// extrahiert und in dieser Sitzung unabhaengig gegen die rohen PRG-Bytes
// verifiziert wurden (kein Namensabgleich mit Unsicherheitsrest mehr
// noetig, siehe docs/dungeon_monster_to_combat_entry_mapping.md
// Abschnitt 0).
class TestDungeonMonsterMappingCatalog : public McpTestSuite {
    DDD_CLASS(TestDungeonMonsterMappingCatalog, McpTestSuite)
public:
    inline static const String DATA_FILE_PATH = "res://data/enemies/dungeon_monster_stats.json"_s;
    inline static const String MANIFEST_PATH = "res://data/enemies/dungeon_monster_stats_manifest.json"_s;

    String suite_name() override;
    Dictionary _load_json(String path);
    void test_data_file_exists();
    void test_manifest_exists();
    void test_all_32_monsters_present_with_unique_indices_and_names();
    void test_names_match_original_m_dollar_table_order();
    void test_all_fields_within_plausible_ranges();
    void test_flee_penalty_equals_the_experience_reward();
    void test_the_overflow_outliers_of_the_reference_edition_are_gone();
    void test_combat_vitality_uses_original_one_point_five_multiplier();
    void test_unknown_index_reports_error_safely();
    void test_dungeon_table_is_structurally_independent_from_world_table();
    void test_source_hash_present_and_well_formed();
    void test_no_absolute_windows_paths_in_data_or_manifest();
};

String TestDungeonMonsterMappingCatalog::suite_name() {
    return "dungeon_monster_mapping_catalog"_s;
}

Dictionary TestDungeonMonsterMappingCatalog::_load_json(String path) {
    Ref<FileAccess> file = FileAccess::open(path, FileAccess::READ);
    assert_true(file != nullptr, "JSON konnte nicht geoeffnet werden: %s"_s % path);
    Variant parsed = JSON::parse_string(file->get_as_text());
    assert_true(is<Dictionary>(parsed), "JSON ist kein Dictionary: %s"_s % path);
    return parsed.to<Dictionary>();
}

void TestDungeonMonsterMappingCatalog::test_data_file_exists() {
    assert_true(FileAccess::file_exists(DATA_FILE_PATH));
}

void TestDungeonMonsterMappingCatalog::test_manifest_exists() {
    assert_true(FileAccess::file_exists(MANIFEST_PATH));
}

void TestDungeonMonsterMappingCatalog::test_all_32_monsters_present_with_unique_indices_and_names() {
    Dictionary data = _load_json(DATA_FILE_PATH);
    Array monsters = data.get("monsters"_s, Array()).to<Array>();
    assert_eq(monsters.size(), 32);
    Dictionary seen_indices;
    Dictionary seen_names;
    for (Variant entry : monsters) {
        Int index = to_int(invoke(entry, "get"_s, "index"_s, -1));
        String name = to_string(invoke(entry, "get"_s, "name"_s, ""_s));
        assert_true(index >= 0 && index <= 31, "Index ausserhalb 0-31: %d"_s % index);
        assert_false(seen_indices.has(index), "Doppelter Index: %d"_s % index);
        seen_indices.set(index, true);
        assert_false(name.is_empty(), "Leerer Name bei Index %d"_s % index);
        assert_false(seen_names.has(name), "Doppelter Name: %s"_s % name);
        seen_names.set(name, true);
    }
}

// Kein Eintrag darf einen erfundenen/modernen Fantasienamen tragen (Stufe
// 4 der Aufgabenstellung) -- Gegenprobe gegen die bereits unabhaengig
// bekannte Original-Namensliste (M$(0..31), siehe
// docs/original_3d_dungeon_movement_and_turn_order.md Abschnitt 8a).
//
// KORRIGIERT 2026-08-20 (Nr. 106): fuenf dieser Namen standen hier in
// ASCII-Umschrift (RAEUBER/HOEHLENSCHRAT/HOEHLENSPINNE/HOEHLENTROLL/DAEMON).
// Das Original schreibt sie mit Umlaut -- `ddd.twnm.prg` Z. 60000-60003
// traegt an diesen Stellen die PETSCII-Bytes $5B/$5C ("R[UBER",
// "H\HLENSCHRAT"), und die zweite Fonthaelfte des Spiels stellt sie als
// Ä/Ö dar. Der Test hat die Umschrift des Katalogs bestaetigt statt sie
// zu widerlegen.
void TestDungeonMonsterMappingCatalog::test_names_match_original_m_dollar_table_order() {
    Array expected_names = array({"FLEDERMAUS"_s,   "GOBLIN"_s,      "ZOMBIE"_s,         "SCHLEIM"_s,
                                  "SANDVIPER"_s,    "ORK"_s,         "RÄUBER"_s,         "HÖHLENSCHRAT"_s,
                                  "RIESENRATTE"_s,  "TORSO"_s,       "SKELETT"_s,        "ZAUBERER"_s,
                                  "RIESENPYTHON"_s, "OGER"_s,        "GHOUL"_s,          "GOLEM"_s,
                                  "HÖHLENSPINNE"_s, "HÖHLENTROLL"_s, "VAMPIR"_s,         "KOBOLD"_s,
                                  "SPEIKOBRA"_s,    "ZWEIHAUPT"_s,   "WERWOLF"_s,        "DÄMON"_s,
                                  "ZYKLOP"_s,       "MUMIE"_s,       "POLYPENPFLANZE"_s, "KRIECHENDES AUGE"_s,
                                  "MINOTAURUS"_s,   "BALROG"_s,      "LEBENDE STATUE"_s, "PHANTOM"_s});
    for (Int index = 0, index_end = expected_names.size(); index < index_end; ++index) {
        Dictionary stats = DungeonMonsterStats::get_stats(index);
        assert_false(stats.is_empty(), "Kein Eintrag fuer Index %d"_s % index);
        assert_eq(to_string(stats.get("name"_s, ""_s)), expected_names[index]);
    }
}

void TestDungeonMonsterMappingCatalog::test_all_fields_within_plausible_ranges() {
    Dictionary data = _load_json(DATA_FILE_PATH);
    for (Variant entry : each<Variant>(data.get("monsters"_s, Array()))) {
        Int index = to_int(invoke(entry, "get"_s, "index"_s, -1));
        assert_true(
            to_int(invoke(entry, "get"_s, "graphic_id"_s, -1)) >= 1 && to_int(invoke(entry, "get"_s, "graphic_id"_s, -1)) <= 26,
            "graphic_id ausserhalb 1-26 bei Index %d"_s % index);
        assert_true(
            to_int(invoke(entry, "get"_s, "color_index"_s, -1)) >= 0 && to_int(invoke(entry, "get"_s, "color_index"_s, -1)) <= 15,
            "color_index ausserhalb 0-15 bei Index %d"_s % index);
        assert_true(to_int(invoke(entry, "get"_s, "vitality_max"_s, 0)) > 0, "vitality_max <= 0 bei Index %d"_s % index);
        assert_true(to_int(invoke(entry, "get"_s, "attack_damage_base"_s, 0)) > 0, "attack_damage_base <= 0 bei Index %d"_s % index);
        Int special = to_int(invoke(entry, "get"_s, "special_ability_id"_s, -1));
        assert_true(special >= 0 && special <= 2, "special_ability_id ausserhalb 0-2 bei Index %d"_s % index);
    }
}

// Der Fluchtabzug kommt aus derselben Tabelle wie die Erfahrungsbelohnung.
//
// UMGESTELLT 2026-08-23 (Projektregel "bei Zweifel gilt die G64",
// AGENTS.md). Die Referenzauflage liest in Z. 1810 `L=PEEK(50484+M)`, und
// diese Tabelle hat nur 12 Byte Platz, weil ab 50496 der aus
// `ddd.code.prg` uebernommene Datenblock beginnt -- ab Index 12 las sie
// Fremddaten (176 bei HOEHLENSPINNE, 162 bei KOBOLD, 161 bei
// POLYPENPFLANZE, 193 bei KRIECHENDES AUGE). Die G64 schreibt
// `L=PEEK(50596+M)` und trifft damit die Erfahrungstabelle.
//
// Die beiden Tests hier verlangten bis dahin genau die Zweiteilung und die
// vier Ausreisser. Sie stehen umgedreht statt geloescht: so faellt auf,
// wenn die Adresse zurueckrutscht.
void TestDungeonMonsterMappingCatalog::test_flee_penalty_equals_the_experience_reward() {
    Dictionary data = _load_json(DATA_FILE_PATH);
    Array monsters = data.get("monsters"_s, Array()).to<Array>();
    assert_eq(monsters.size(), 32);
    for (Variant entry : monsters) {
        Int index = to_int(invoke(entry, "get"_s, "index"_s, -1));
        assert_true(invoke(entry, "has"_s, "flee_experience_penalty"_s).to<bool>(), "flee_experience_penalty fehlt bei Index %d"_s % index);
        Int penalty = to_int(invoke(entry, "get"_s, "flee_experience_penalty"_s, -1));
        assert_true(penalty >= 0 && penalty <= 255, "Fluchtabzug ausserhalb eines Bytes bei Index %d"_s % index);
        assert_eq(
            penalty, to_int(invoke(entry, "get"_s, "experience_reward"_s, -1)),
            "Fluchtabzug muss die Erfahrungsbelohnung sein, Index %d"_s % index);
    }
}

void TestDungeonMonsterMappingCatalog::test_the_overflow_outliers_of_the_reference_edition_are_gone() {
    // Genau die vier Werte, die die Referenzauflage aus dem Fremdblock las.
    for (Int index : array_of<Int>({16, 19, 26, 27})) {
        Dictionary stats = DungeonMonsterStats::get_stats(index);
        Int penalty = to_int(stats.get("flee_experience_penalty"_s, -1));
        assert_eq(penalty, to_int(stats.get("experience_reward"_s, -2)), "Index %d traegt noch einen Fremdwert"_s % index);
        assert_false(
            array({176, 162, 161, 193}).has(penalty),
            "Index %d traegt den Ueberlaufwert %d der Referenzauflage"_s % array({index, penalty}));
    }
    // Gegenprobe: innerhalb der ersten zwoelf hat sich nichts geaendert.
    assert_eq(to_int(DungeonMonsterStats::get_stats(11).get("flee_experience_penalty"_s, -1)), 16);  // ZAUBERER
}

void TestDungeonMonsterMappingCatalog::test_combat_vitality_uses_original_one_point_five_multiplier() {
    // Original Zeile 1076: ML = INT(1.5 * PEEK(50628+M)).
    Dictionary stats = DungeonMonsterStats::get_stats(0);  // FLEDERMAUS, vitality_max=5
    assert_eq(to_int(stats.get("vitality_max"_s, 0)), 5);
    assert_eq(DungeonMonsterStats::combat_vitality(stats), 7);  // INT(1.5*5) = 7
}

void TestDungeonMonsterMappingCatalog::test_unknown_index_reports_error_safely() {
    Dictionary stats = DungeonMonsterStats::get_stats(9999);
    assert_true(stats.is_empty());
    Dictionary negative_stats = DungeonMonsterStats::get_stats(-1);
    assert_true(negative_stats.is_empty());
}

// Eigenstaendiger Indexraum -- Gegenprobe, dass keine Verwechslung mit
// der 38-Eintraege-Weltkarten-Tabelle vorliegt (siehe
// docs/monster_catalog_id_space_analysis.md). GOBLIN existiert in BEIDEN
// Tabellen, aber unter STRUKTURELL VERSCHIEDENEN Indizes (Dungeon M=1,
// Welt-Index=19) -- das allein belegt bereits die getrennten
// Nummernraeume, unabhaengig davon, ob einzelne Kampfwerte zufaellig
// uebereinstimmen (bei GOBLIN ist das tatsaechlich der Fall: vitality_max=6/
// attack_damage_base=7 in beiden Tabellen, reiner Zufall, kein Beleg fuer
// eine gemeinsame Quelle -- siehe docs/dungeon_monster_to_combat_entry_mapping.md
// Abschnitt 0 fuer den eigentlichen Beweis per Byte-Diff/Ladeadresse).
void TestDungeonMonsterMappingCatalog::test_dungeon_table_is_structurally_independent_from_world_table() {
    Dictionary dungeon_goblin = DungeonMonsterStats::get_stats(1);       // M=1 -> GOBLIN
    Dictionary world_goblin = CombatEnemyStats::get_stats_by_index(19);  // Welt-Index 19 -> GOBLIN
    assert_eq(to_string(dungeon_goblin.get("name"_s, ""_s)), "GOBLIN"_s);
    assert_eq(to_string(world_goblin.get("name"_s, ""_s)), "GOBLIN"_s);
    assert_true(to_int(dungeon_goblin.get("index"_s, -1)) != to_int(world_goblin.get("index"_s, -2)));
}

void TestDungeonMonsterMappingCatalog::test_source_hash_present_and_well_formed() {
    Dictionary manifest = _load_json(MANIFEST_PATH);
    Dictionary sources = manifest.get("sources"_s, Dictionary()).to<Dictionary>();
    assert_eq(sources.size(), 1);
    for (Variant source_key : sources.keys()) {
        String sha = to_string(sources[source_key]["sha256"_s]);
        assert_eq(sha.length(), 64, "SHA-256 muss 64 Hex-Zeichen haben: %s"_s % source_key);
    }
}

void TestDungeonMonsterMappingCatalog::test_no_absolute_windows_paths_in_data_or_manifest() {
    for (String path : array_of<String>({DATA_FILE_PATH, MANIFEST_PATH})) {
        Ref<FileAccess> file = FileAccess::open(path, FileAccess::READ);
        String text = file->get_as_text();
        file->close();
        assert_false(text.contains("C:\\"_s), "Absoluter Windows-Pfad in %s"_s % path);
        assert_false(text.contains("C:/Users"_s), "Absoluter Benutzerpfad in %s"_s % path);
    }
}

static const ClassBinder<TestDungeonMonsterMappingCatalog> binder_TestDungeonMonsterMappingCatalog(
    "TestDungeonMonsterMappingCatalog", "res://tests/test_dungeon_monster_mapping_catalog.gd", [](ClassInfo& c) {
        c.test("test_data_file_exists", &TestDungeonMonsterMappingCatalog::test_data_file_exists);
        c.test("test_manifest_exists", &TestDungeonMonsterMappingCatalog::test_manifest_exists);
        c.test(
            "test_all_32_monsters_present_with_unique_indices_and_names",
            &TestDungeonMonsterMappingCatalog::test_all_32_monsters_present_with_unique_indices_and_names);
        c.test(
            "test_names_match_original_m_dollar_table_order",
            &TestDungeonMonsterMappingCatalog::test_names_match_original_m_dollar_table_order);
        c.test("test_all_fields_within_plausible_ranges", &TestDungeonMonsterMappingCatalog::test_all_fields_within_plausible_ranges);
        c.test(
            "test_flee_penalty_equals_the_experience_reward",
            &TestDungeonMonsterMappingCatalog::test_flee_penalty_equals_the_experience_reward);
        c.test(
            "test_the_overflow_outliers_of_the_reference_edition_are_gone",
            &TestDungeonMonsterMappingCatalog::test_the_overflow_outliers_of_the_reference_edition_are_gone);
        c.test(
            "test_combat_vitality_uses_original_one_point_five_multiplier",
            &TestDungeonMonsterMappingCatalog::test_combat_vitality_uses_original_one_point_five_multiplier);
        c.test("test_unknown_index_reports_error_safely", &TestDungeonMonsterMappingCatalog::test_unknown_index_reports_error_safely);
        c.test(
            "test_dungeon_table_is_structurally_independent_from_world_table",
            &TestDungeonMonsterMappingCatalog::test_dungeon_table_is_structurally_independent_from_world_table);
        c.test("test_source_hash_present_and_well_formed", &TestDungeonMonsterMappingCatalog::test_source_hash_present_and_well_formed);
        c.test(
            "test_no_absolute_windows_paths_in_data_or_manifest",
            &TestDungeonMonsterMappingCatalog::test_no_absolute_windows_paths_in_data_or_manifest);
    });

}  // namespace ddd
