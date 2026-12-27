// Uebersetzt aus tests/test_equipment_catalog.gd
#include "tests/suite.h"

#include "game/combat/combat_enemy_stats.h"
#include "game/items/armor_data.h"
#include "game/items/equipment_catalog.h"
#include "game/items/shield_data.h"
#include "game/items/weapon_data.h"

namespace ddd {

// Prueft die extrahierten Waffen-/Ruestungs-/Schilddaten und
// EquipmentCatalog (Aufgabenstufe 2, siehe docs/equipment_system_analysis.md).
class TestEquipmentCatalog : public McpTestSuite {
    DDD_CLASS(TestEquipmentCatalog, McpTestSuite)
public:
    inline static const String WEAPONS_PATH = "res://data/items/weapons.json"_s;
    inline static const String ARMOR_PATH = "res://data/items/armor.json"_s;
    inline static const String SHIELDS_PATH = "res://data/items/shields.json"_s;
    inline static const String MANIFEST_PATH = "res://data/items/equipment_manifest.json"_s;

    String suite_name() override;
    Dictionary _load_json(String path);
    void test_weapons_json_exists_and_has_nineteen_entries();
    void test_armor_json_exists_and_has_seven_entries();
    void test_shields_json_exists_and_has_two_entries();
    void test_manifest_exists_with_source_hashes();
    void test_no_absolute_paths_in_equipment_data();
    void test_weapon_value_ranges_are_plausible();
    void test_unarmed_damage_matches_combat_enemy_stats_reference();
    void test_catalog_loads_known_weapon();
    void test_catalog_reports_unknown_weapon_id_safely();
    void test_catalog_reports_missing_data_file_safely();
    void test_two_handed_weapons_are_not_shield_compatible();
    void test_one_handed_and_unarmed_are_shield_compatible();
    void test_ranged_weapons_are_flagged_and_excluded_from_melee_scope();
    void test_ranged_weapons_require_reload_except_magic_axe();
    void test_ranged_weapons_have_ammunition_metadata();
    void test_blowgun_deals_damage_and_additionally_poisons();
    void test_magic_armor_has_strength_override();
    void test_armor_value_equals_index();
    void test_shield_block_values();
    void test_shield_lookup_with_negative_id_is_safe();
    void test_names_use_the_original_spelling_including_abbreviations();
    void test_every_name_fits_the_inventory_column_with_its_letter_prefix();
};

String TestEquipmentCatalog::suite_name() {
    return "equipment_catalog"_s;
}

Dictionary TestEquipmentCatalog::_load_json(String path) {
    Ref<FileAccess> file = FileAccess::open(path, FileAccess::READ);
    assert_true(file != nullptr, "JSON konnte nicht geoeffnet werden: %s"_s % path);
    Variant parsed = JSON::parse_string(file->get_as_text());
    file->close();
    assert_true(is<Dictionary>(parsed), "JSON ist kein Dictionary: %s"_s % path);
    return parsed.to<Dictionary>();
}

// --- Extraktion ---

void TestEquipmentCatalog::test_weapons_json_exists_and_has_nineteen_entries() {
    assert_true(FileAccess::file_exists(WEAPONS_PATH));
    Dictionary data = _load_json(WEAPONS_PATH);
    assert_eq(to_int(data["weapon_count"_s]), 19);
    assert_eq(invoke(data["weapons"_s], "size"_s), 19);
}

void TestEquipmentCatalog::test_armor_json_exists_and_has_seven_entries() {
    assert_true(FileAccess::file_exists(ARMOR_PATH));
    Dictionary data = _load_json(ARMOR_PATH);
    assert_eq(to_int(data["armor_count"_s]), 7);
    assert_eq(invoke(data["armor"_s], "size"_s), 7);
}

void TestEquipmentCatalog::test_shields_json_exists_and_has_two_entries() {
    assert_true(FileAccess::file_exists(SHIELDS_PATH));
    Dictionary data = _load_json(SHIELDS_PATH);
    assert_eq(to_int(data["shield_count"_s]), 2);
    assert_eq(invoke(data["shields"_s], "size"_s), 2);
}

void TestEquipmentCatalog::test_manifest_exists_with_source_hashes() {
    assert_true(FileAccess::file_exists(MANIFEST_PATH));
    Dictionary manifest = _load_json(MANIFEST_PATH);
    assert_true(manifest["weapon_indices_unique"_s].to<bool>());
    assert_true(manifest["armor_indices_unique"_s].to<bool>());
    assert_true(manifest["shield_indices_unique"_s].to<bool>());
    Dictionary sources = manifest["sources"_s].to<Dictionary>();
    Variant code_source = sources.get("source/full/ddd.code.prg"_s, Dictionary());
    assert_eq(to_string(invoke(code_source, "get"_s, "sha256"_s, ""_s)).length(), 64);
}

void TestEquipmentCatalog::test_no_absolute_paths_in_equipment_data() {
    for (String path : array_of<String>({WEAPONS_PATH, ARMOR_PATH, SHIELDS_PATH, MANIFEST_PATH})) {
        Ref<FileAccess> file = FileAccess::open(path, FileAccess::READ);
        String text = file->get_as_text();
        file->close();
        assert_false(text.contains("C:\\"_s), "Absoluter Windows-Pfad in %s"_s % path);
        assert_false(text.contains("C:/Users"_s), "Absoluter Benutzerpfad in %s"_s % path);
    }
}

void TestEquipmentCatalog::test_weapon_value_ranges_are_plausible() {
    Dictionary data = _load_json(WEAPONS_PATH);
    for (Variant weapon : each<Variant>(data["weapons"_s])) {
        assert_true(to_int(weapon["damage_base"_s]) >= 0);
        assert_true(to_int(weapon["minimum_dexterity"_s]) >= 0);
        assert_true(to_string(weapon["name"_s]).length() > 0);
    }
}

void TestEquipmentCatalog::test_unarmed_damage_matches_combat_enemy_stats_reference() {
    // Beide Extraktionen lesen dieselbe Adresse (50512+0) unabhaengig
    // voneinander -- Regressionsschutz gegen Divergenz.
    Dictionary weapons = _load_json(WEAPONS_PATH);
    Variant unarmed = weapons["weapons"_s][0];
    assert_eq(to_string(unarmed["name"_s]), "HÄNDE"_s);
    assert_eq(to_int(unarmed["damage_base"_s]), CombatEnemyStats::get_unarmed_damage_base());
}

// --- Katalog ---

void TestEquipmentCatalog::test_catalog_loads_known_weapon() {
    Ref<WeaponData> weapon = EquipmentCatalog::get_weapon(1);
    assert_true(weapon != nullptr);
    assert_eq(weapon->item_name, "MESSER"_s);
}

void TestEquipmentCatalog::test_catalog_reports_unknown_weapon_id_safely() {
    Ref<WeaponData> weapon = EquipmentCatalog::get_weapon(9999);
    assert_true(weapon == nullptr);
}

void TestEquipmentCatalog::test_catalog_reports_missing_data_file_safely() {
    TypedArray<Ref<WeaponData>> weapons = EquipmentCatalog::get_all_weapons("res://data/items/does_not_exist.json"_s);
    assert_true(weapons.is_empty());
}

void TestEquipmentCatalog::test_two_handed_weapons_are_not_shield_compatible() {
    for (Int index : array_of<Int>({7, 8, 9, 10})) {
        Ref<WeaponData> weapon = EquipmentCatalog::get_weapon(index);
        assert_false(weapon->shield_compatible, "%s muss schildinkompatibel sein"_s % weapon->item_name);
    }
}

void TestEquipmentCatalog::test_one_handed_and_unarmed_are_shield_compatible() {
    for (Int index : array_of<Int>({0, 1, 2, 3, 4, 5, 6})) {
        Ref<WeaponData> weapon = EquipmentCatalog::get_weapon(index);
        assert_true(weapon->shield_compatible, "%s muss schildkompatibel sein"_s % weapon->item_name);
    }
}

void TestEquipmentCatalog::test_ranged_weapons_are_flagged_and_excluded_from_melee_scope() {
    for (Int index = 11; index < 18; ++index) {
        Ref<WeaponData> weapon = EquipmentCatalog::get_weapon(index);
        assert_true(weapon->is_ranged);
        assert_false(weapon->shield_compatible);
    }
}

// docs/combat_ranged_analysis.md Abschnitt 2/4.1: nur die Magische Axt
// (Index 16) ist von der Nachladepflicht ausgenommen.
void TestEquipmentCatalog::test_ranged_weapons_require_reload_except_magic_axe() {
    for (Int index : array_of<Int>({11, 12, 13, 14, 15, 17})) {
        Ref<WeaponData> weapon = EquipmentCatalog::get_weapon(index);
        assert_true(weapon->reload_required, "%s muss Nachladen benoetigen"_s % weapon->item_name);
    }
    Ref<WeaponData> magic_axe = EquipmentCatalog::get_weapon(16);
    assert_false(magic_axe->reload_required, "Magische Axt ist von der Nachladepflicht ausgenommen"_s);
}

// Analyse Abschnitt 4: keine Munitionsmenge, nur eine Munitionsart-Kennung.
void TestEquipmentCatalog::test_ranged_weapons_have_ammunition_metadata() {
    Ref<WeaponData> bow = EquipmentCatalog::get_weapon(12);
    assert_eq(bow->ammunition_type, "arrow"_s);
    assert_eq(bow->ammunition_per_shot, 1);
    assert_eq(bow->minimum_range, 1);
    assert_eq(bow->maximum_range, -1, "-1 bedeutet 'bis Kartenrand', kein fester Original-Wert"_s);
}

// Analyse Abschnitt 6.1: BLASROHR verursacht (deterministischen
// Mindest-)Direktschaden UND vergiftet zusaetzlich bei Ueberleben -- kein
// Ersatz des Schadens, sondern ein Zusatzeffekt.
void TestEquipmentCatalog::test_blowgun_deals_damage_and_additionally_poisons() {
    Ref<WeaponData> blowgun = EquipmentCatalog::get_weapon(13);
    assert_true(blowgun->deals_direct_damage);
    assert_true(blowgun->poison_on_hit);
    for (Int index : array_of<Int>({11, 12, 14, 15, 16, 17})) {
        Ref<WeaponData> weapon = EquipmentCatalog::get_weapon(index);
        assert_true(weapon->deals_direct_damage, "%s muss Direktschaden verursachen"_s % weapon->item_name);
        assert_false(weapon->poison_on_hit);
    }
}

void TestEquipmentCatalog::test_magic_armor_has_strength_override() {
    Ref<ArmorData> armor = EquipmentCatalog::get_armor(6);
    assert_eq(armor->item_name, "MAG. RÜSTUNG"_s);
    assert_true(armor->meets_strength_requirement(10), "Sonderregel: Staerke>9 genuegt fuer Magische Ruestung"_s);
    assert_false(armor->meets_strength_requirement(9));
}

void TestEquipmentCatalog::test_armor_value_equals_index() {
    for (Int i = 0; i < 7; ++i) {
        Ref<ArmorData> armor = EquipmentCatalog::get_armor(i);
        assert_eq(armor->armor_value, i, "Ruestungswert muss dem Index entsprechen (kein separates Table)"_s);
    }
}

void TestEquipmentCatalog::test_shield_block_values() {
    Ref<ShieldData> small_ = EquipmentCatalog::get_shield(0);
    Ref<ShieldData> large = EquipmentCatalog::get_shield(1);
    assert_eq(small_->block_value, 1);
    assert_eq(large->block_value, 2);
}

void TestEquipmentCatalog::test_shield_lookup_with_negative_id_is_safe() {
    assert_true(EquipmentCatalog::get_shield(-1) == nullptr);
}

// --- Originalschreibweise und Spaltenbreite ---

// Die Namen kommen aus den DATA-Zeilen `twna` Z. 594-595. Bis 2026-08-12
// fuehrte der Port sie ASCII-transliteriert UND mit ausgeschriebenen
// Abkuerzungen ("HAENDE", "BASTARDSCHWERT", "ZAUBERSCHWINGEN",
// "SCHUPPENPANZER"). Beides ist falsch, siehe
// docs/port_vs_original_deviations.md Nr. 47.
void TestEquipmentCatalog::test_names_use_the_original_spelling_including_abbreviations() {
    assert_eq(EquipmentCatalog::get_weapon(0)->item_name, "HÄNDE"_s);
    assert_eq(EquipmentCatalog::get_weapon(8)->item_name, "BASTARDSCHW."_s);
    assert_eq(EquipmentCatalog::get_weapon(10)->item_name, "ZWEIHÄNDER"_s);
    assert_eq(EquipmentCatalog::get_weapon(18)->item_name, "ZAUBERSCHWIN."_s);
    assert_eq(EquipmentCatalog::get_armor(2)->item_name, "LEDERRÜSTUNG"_s);
    assert_eq(EquipmentCatalog::get_armor(4)->item_name, "SCHUPPENPANZ."_s);
    assert_eq(EquipmentCatalog::get_armor(5)->item_name, "RITTERRÜSTUNG"_s);
    assert_eq(EquipmentCatalog::get_armor(6)->item_name, "MAG. RÜSTUNG"_s);
}

// Der eigentliche Grund fuer die Abkuerzungen des Originals, und der Test,
// der den Fehler gefunden haette: die rechte Spalte der Inventur ist
// **15 Zeichen** breit (`twna` Z. 567 loescht 15 Leerzeichen ab Spalte 24),
// und Waffen wie Ruestungen stehen dort mit einem zweistelligen
// Buchstabenpraefix ("A ", "S ", ...). Jeder Name muss also in 13 Zeichen
// passen -- die laengsten drei (ZAUBERSCHWIN., SCHUPPENPANZ.,
// RITTERRÜSTUNG) treffen die Grenze exakt.
//
// Geprueft wird die Regel, nicht eine Namensliste: ein kuenftiger Name, der
// zu lang ist, faellt hier auf, egal wie er heisst.
void TestEquipmentCatalog::test_every_name_fits_the_inventory_column_with_its_letter_prefix() {
    Int columns = 15;
    Int prefix = 2;
    for (Ref<WeaponData> weapon : EquipmentCatalog::get_all_weapons()) {
        assert_true(
            weapon->item_name.length() + prefix <= columns,
            "%s ist %d Zeichen zu lang"_s % array({weapon->item_name, weapon->item_name.length() + prefix - columns}));
    }
    for (Ref<ArmorData> armor : EquipmentCatalog::get_all_armor()) {
        assert_true(
            armor->item_name.length() + prefix <= columns,
            "%s ist %d Zeichen zu lang"_s % array({armor->item_name, armor->item_name.length() + prefix - columns}));
    }
    // Schilde stehen ohne Praefix (Z. 545 druckt nur `PRINTW$(J)`).
    for (Ref<ShieldData> shield : EquipmentCatalog::get_all_shields()) {
        assert_true(shield->item_name.length() <= columns, "%s ist zu lang"_s % shield->item_name);
    }
}

static const ClassBinder<TestEquipmentCatalog> binder_TestEquipmentCatalog(
    "TestEquipmentCatalog", "res://tests/test_equipment_catalog.gd", [](ClassInfo& c) {
        c.test(
            "test_weapons_json_exists_and_has_nineteen_entries", &TestEquipmentCatalog::test_weapons_json_exists_and_has_nineteen_entries);
        c.test("test_armor_json_exists_and_has_seven_entries", &TestEquipmentCatalog::test_armor_json_exists_and_has_seven_entries);
        c.test("test_shields_json_exists_and_has_two_entries", &TestEquipmentCatalog::test_shields_json_exists_and_has_two_entries);
        c.test("test_manifest_exists_with_source_hashes", &TestEquipmentCatalog::test_manifest_exists_with_source_hashes);
        c.test("test_no_absolute_paths_in_equipment_data", &TestEquipmentCatalog::test_no_absolute_paths_in_equipment_data);
        c.test("test_weapon_value_ranges_are_plausible", &TestEquipmentCatalog::test_weapon_value_ranges_are_plausible);
        c.test(
            "test_unarmed_damage_matches_combat_enemy_stats_reference",
            &TestEquipmentCatalog::test_unarmed_damage_matches_combat_enemy_stats_reference);
        c.test("test_catalog_loads_known_weapon", &TestEquipmentCatalog::test_catalog_loads_known_weapon);
        c.test("test_catalog_reports_unknown_weapon_id_safely", &TestEquipmentCatalog::test_catalog_reports_unknown_weapon_id_safely);
        c.test("test_catalog_reports_missing_data_file_safely", &TestEquipmentCatalog::test_catalog_reports_missing_data_file_safely);
        c.test(
            "test_two_handed_weapons_are_not_shield_compatible", &TestEquipmentCatalog::test_two_handed_weapons_are_not_shield_compatible);
        c.test(
            "test_one_handed_and_unarmed_are_shield_compatible", &TestEquipmentCatalog::test_one_handed_and_unarmed_are_shield_compatible);
        c.test(
            "test_ranged_weapons_are_flagged_and_excluded_from_melee_scope",
            &TestEquipmentCatalog::test_ranged_weapons_are_flagged_and_excluded_from_melee_scope);
        c.test(
            "test_ranged_weapons_require_reload_except_magic_axe",
            &TestEquipmentCatalog::test_ranged_weapons_require_reload_except_magic_axe);
        c.test("test_ranged_weapons_have_ammunition_metadata", &TestEquipmentCatalog::test_ranged_weapons_have_ammunition_metadata);
        c.test(
            "test_blowgun_deals_damage_and_additionally_poisons",
            &TestEquipmentCatalog::test_blowgun_deals_damage_and_additionally_poisons);
        c.test("test_magic_armor_has_strength_override", &TestEquipmentCatalog::test_magic_armor_has_strength_override);
        c.test("test_armor_value_equals_index", &TestEquipmentCatalog::test_armor_value_equals_index);
        c.test("test_shield_block_values", &TestEquipmentCatalog::test_shield_block_values);
        c.test("test_shield_lookup_with_negative_id_is_safe", &TestEquipmentCatalog::test_shield_lookup_with_negative_id_is_safe);
        c.test(
            "test_names_use_the_original_spelling_including_abbreviations",
            &TestEquipmentCatalog::test_names_use_the_original_spelling_including_abbreviations);
        c.test(
            "test_every_name_fits_the_inventory_column_with_its_letter_prefix",
            &TestEquipmentCatalog::test_every_name_fits_the_inventory_column_with_its_letter_prefix);
    });

}  // namespace ddd
