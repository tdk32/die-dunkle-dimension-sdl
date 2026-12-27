// Uebersetzt aus tests/test_spell_catalog.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/magic/spell_catalog.h"
#include "game/magic/spell_data.h"
#include "game/magic/spell_target_type.h"

namespace ddd {

// Prueft SpellCatalog/SpellData (Aufgabenstufe 2, siehe
// docs/combat_magic_analysis.md Abschnitt 2/12).
class TestSpellCatalog : public McpTestSuite {
    DDD_CLASS(TestSpellCatalog, McpTestSuite)
public:
    String suite_name() override;
    Ref<CharacterData> _character_with_spells(TypedArray<Int> spell_ids);
    void test_all_16_player_spells_plus_enemy_spell_are_loaded();
    void test_spell_ids_are_unique();
    void test_get_spell_returns_correct_data_for_donnerkeil();
    void test_get_spell_returns_null_for_unknown_id();
    void test_out_of_combat_only_spells_are_marked_not_implemented();
    void test_gift_neutral_and_wunderheilung_work_in_both_contexts();
    void test_player_knows_no_spells_by_default();
    void test_player_combat_spells_only_returns_known_and_combat_capable_spells();
    void test_enemy_spell_lookup_matches_special_ability_ids();
    void test_enemy_spell_lookup_returns_null_for_non_caster_abilities();
    void test_is_combat_spell_matches_context();
    void test_black_and_white_magic_categories_match_original_grouping();
    void test_flammenspur_hits_multiple_targets_in_line();
    void test_totenbann_and_furchtflucht_have_affected_type_filters();
    void test_mag_bombe_deals_damage_to_all_enemies_and_self();
};

String TestSpellCatalog::suite_name() {
    return "spell_catalog"_s;
}

Ref<CharacterData> TestSpellCatalog::_character_with_spells(TypedArray<Int> spell_ids) {
    Ref<CharacterData> character = make<CharacterData>();
    character->character_name = "TESTHELD"_s;
    character->known_spell_ids = spell_ids;
    return character;
}

void TestSpellCatalog::test_all_16_player_spells_plus_enemy_spell_are_loaded() {
    TypedArray<Ref<SpellData>> spells = SpellCatalog::get_all_spells();
    assert_eq(spells.size(), 17);
}

void TestSpellCatalog::test_spell_ids_are_unique() {
    TypedArray<String> errors = SpellCatalog::validate_spell_data();
    assert_true(errors.is_empty(), "Validierungsfehler: %s"_s % ", "_s.join(PackedStringArray(errors)));
}

void TestSpellCatalog::test_get_spell_returns_correct_data_for_donnerkeil() {
    Ref<SpellData> spell = SpellCatalog::get_spell(9);
    assert_eq(spell->display_name, "DONNERKEIL"_s);
    assert_eq(spell->astral_cost, 5);
    assert_eq(spell->damage_min, 13);
    assert_eq(spell->damage_max, 13);
    assert_eq(spell->target_type, SpellTargetType::Type::DIRECTION_FIRST_ENEMY);
    assert_true(spell->requires_line_of_sight);
}

void TestSpellCatalog::test_get_spell_returns_null_for_unknown_id() {
    assert_true(SpellCatalog::get_spell(9999) == nullptr);
}

// Analyse Abschnitt 2 Punkt 12: MAG. LICHT (1) und BANNBRECHER (5) sind
// reine Aussenweltzauber, in dieser Aufgabenstufe nicht implementiert.
void TestSpellCatalog::test_out_of_combat_only_spells_are_marked_not_implemented() {
    for (Int id : array_of<Int>({1, 5})) {
        Ref<SpellData> spell = SpellCatalog::get_spell(id);
        assert_eq(spell->context, "non_combat_only"_s);
        assert_false(spell->is_implemented());
    }
    assert_eq(SpellCatalog::get_spell(1)->astral_cost, 2);
    assert_eq(SpellCatalog::get_spell(5)->astral_cost, 30);
}

void TestSpellCatalog::test_gift_neutral_and_wunderheilung_work_in_both_contexts() {
    for (Int id : array_of<Int>({2, 4})) {
        Ref<SpellData> spell = SpellCatalog::get_spell(id);
        assert_eq(spell->context, "both"_s);
        assert_true(spell->is_implemented());
    }
}

void TestSpellCatalog::test_player_knows_no_spells_by_default() {
    Ref<CharacterData> character = make<CharacterData>();
    assert_true(character->known_spell_ids.is_empty());
    assert_true(SpellCatalog::get_player_combat_spells(character).is_empty());
}

void TestSpellCatalog::test_player_combat_spells_only_returns_known_and_combat_capable_spells() {
    Ref<CharacterData> character = _character_with_spells(array_of<Int>({9, 3, 1}));
    TypedArray<Ref<SpellData>> spells = SpellCatalog::get_player_combat_spells(character);
    TypedArray<Int> ids;
    for (Ref<SpellData> spell : spells) {
        ids.append(spell->id);
    }
    assert_true(ids.has(9), "DONNERKEIL ist bekannt und kampf-castbar"_s);
    assert_true(ids.has(3), "SCHUTZSCHILD ist bekannt und kampf-castbar"_s);
    assert_false(ids.has(1), "MAG. LICHT ist nicht implementiert, darf nicht erscheinen"_s);
}

void TestSpellCatalog::test_enemy_spell_lookup_matches_special_ability_ids() {
    for (Int special_ability_id : array_of<Int>({6, 7, 8, 13})) {
        Ref<SpellData> spell = SpellCatalog::get_enemy_spell(special_ability_id);
        assert_true(spell != nullptr, "special_ability_id %d muss den Gegnerzauber liefern"_s % special_ability_id);
        assert_eq(spell->caster_type, "enemy"_s);
        assert_eq(spell->effect_type, "stun"_s);
    }
}

void TestSpellCatalog::test_enemy_spell_lookup_returns_null_for_non_caster_abilities() {
    for (Int special_ability_id : array_of<Int>({0, 1, 2, 4})) {
        assert_true(SpellCatalog::get_enemy_spell(special_ability_id) == nullptr);
    }
}

void TestSpellCatalog::test_is_combat_spell_matches_context() {
    assert_true(SpellCatalog::is_combat_spell(9));   // DONNERKEIL, combat_only
    assert_true(SpellCatalog::is_combat_spell(4));   // WUNDERHEILUNG, both
    assert_false(SpellCatalog::is_combat_spell(1));  // MAG. LICHT, non_combat_only
}

void TestSpellCatalog::test_black_and_white_magic_categories_match_original_grouping() {
    for (Int id = 1; id < 9; ++id) {
        assert_eq(SpellCatalog::get_spell(id)->category, "weisse_magie"_s);
    }
    for (Int id = 9; id < 17; ++id) {
        assert_eq(SpellCatalog::get_spell(id)->category, "schwarze_magie"_s);
    }
}

// Analyse Abschnitt 6.1: BLASROHR-Korrektur -- Direktschaden UND Vergiftung.
void TestSpellCatalog::test_flammenspur_hits_multiple_targets_in_line() {
    Ref<SpellData> spell = SpellCatalog::get_spell(12);
    assert_eq(spell->target_type, SpellTargetType::Type::DIRECTION_ALL_IN_LINE);
}

void TestSpellCatalog::test_totenbann_and_furchtflucht_have_affected_type_filters() {
    Ref<SpellData> totenbann = SpellCatalog::get_spell(8);
    assert_eq(totenbann->affected_enemy_type_indices, array({22, 28, 29, 30, 31, 32, 33}));
    Ref<SpellData> furchtflucht = SpellCatalog::get_spell(13);
    assert_eq(furchtflucht->affected_enemy_type_indices, array({0, 10, 11, 12, 18}));
}

void TestSpellCatalog::test_mag_bombe_deals_damage_to_all_enemies_and_self() {
    Ref<SpellData> spell = SpellCatalog::get_spell(16);
    assert_eq(spell->target_type, SpellTargetType::Type::ALL_ENEMIES_AND_SELF);
    assert_eq(spell->damage_min, 20);
}

static const ClassBinder<TestSpellCatalog> binder_TestSpellCatalog(
    "TestSpellCatalog", "res://tests/test_spell_catalog.gd", [](ClassInfo& c) {
        c.test(
            "test_all_16_player_spells_plus_enemy_spell_are_loaded",
            &TestSpellCatalog::test_all_16_player_spells_plus_enemy_spell_are_loaded);
        c.test("test_spell_ids_are_unique", &TestSpellCatalog::test_spell_ids_are_unique);
        c.test("test_get_spell_returns_correct_data_for_donnerkeil", &TestSpellCatalog::test_get_spell_returns_correct_data_for_donnerkeil);
        c.test("test_get_spell_returns_null_for_unknown_id", &TestSpellCatalog::test_get_spell_returns_null_for_unknown_id);
        c.test(
            "test_out_of_combat_only_spells_are_marked_not_implemented",
            &TestSpellCatalog::test_out_of_combat_only_spells_are_marked_not_implemented);
        c.test(
            "test_gift_neutral_and_wunderheilung_work_in_both_contexts",
            &TestSpellCatalog::test_gift_neutral_and_wunderheilung_work_in_both_contexts);
        c.test("test_player_knows_no_spells_by_default", &TestSpellCatalog::test_player_knows_no_spells_by_default);
        c.test(
            "test_player_combat_spells_only_returns_known_and_combat_capable_spells",
            &TestSpellCatalog::test_player_combat_spells_only_returns_known_and_combat_capable_spells);
        c.test(
            "test_enemy_spell_lookup_matches_special_ability_ids", &TestSpellCatalog::test_enemy_spell_lookup_matches_special_ability_ids);
        c.test(
            "test_enemy_spell_lookup_returns_null_for_non_caster_abilities",
            &TestSpellCatalog::test_enemy_spell_lookup_returns_null_for_non_caster_abilities);
        c.test("test_is_combat_spell_matches_context", &TestSpellCatalog::test_is_combat_spell_matches_context);
        c.test(
            "test_black_and_white_magic_categories_match_original_grouping",
            &TestSpellCatalog::test_black_and_white_magic_categories_match_original_grouping);
        c.test("test_flammenspur_hits_multiple_targets_in_line", &TestSpellCatalog::test_flammenspur_hits_multiple_targets_in_line);
        c.test(
            "test_totenbann_and_furchtflucht_have_affected_type_filters",
            &TestSpellCatalog::test_totenbann_and_furchtflucht_have_affected_type_filters);
        c.test(
            "test_mag_bombe_deals_damage_to_all_enemies_and_self", &TestSpellCatalog::test_mag_bombe_deals_damage_to_all_enemies_and_self);
    });

}  // namespace ddd
