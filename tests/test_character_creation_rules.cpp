// Uebersetzt aus tests/test_character_creation_rules.gd
#include "tests/suite.h"

#include "game/character/character_creation_rules.h"
#include "game/character/character_data.h"

namespace ddd {

// Prueft die originalgetreuen Charaktererstellungsregeln aus ddd.prep.prg
// (siehe docs/character_creation_analysis.md). Zufallsabhaengige Tests
// nutzen einen festen Seed fuer Determinismus.
class TestCharacterCreationRules : public McpTestSuite {
    DDD_CLASS(TestCharacterCreationRules, McpTestSuite)
public:
    String suite_name() override;
    Ref<CharacterCreationRules> _make_rules(Int seed_value = -1);
    void test_base_character_has_base_stat_values();
    void test_male_bonus_applies_to_strength();
    void test_female_bonus_applies_to_charisma();
    void test_chosen_stat_bonus_adds_two_points();
    void test_chosen_stat_can_stack_with_gender_bonus();
    void test_easy_difficulty_distributes_nine_points();
    void test_medium_difficulty_distributes_six_points();
    void test_hard_difficulty_distributes_three_points();
    void test_same_seed_produces_identical_distribution();
    void test_random_bonus_never_exceeds_cap_of_twelve();
    void test_attack_focus_sets_hard_value_and_leaves_defense_at_base();
    void test_defense_focus_sets_hard_value_and_leaves_attack_at_base();
    void test_finalize_start_state_sets_original_start_values();
    void test_name_length_bounds();
    void test_name_allows_extra_characters();
    void test_name_rejects_disallowed_characters();
    void test_gender_guess_female_for_names_ending_in_a_or_e();
    void test_gender_guess_female_for_two_letter_endings();
    void test_gender_guess_defaults_to_male();
    void test_the_combat_start_values_follow_the_later_edition();
    void test_the_focus_bonus_stays_two_points_in_both_editions();
};

String TestCharacterCreationRules::suite_name() {
    return "character_creation_rules"_s;
}

Ref<CharacterCreationRules> TestCharacterCreationRules::_make_rules(Int seed_value) {
    if (seed_value < 0) {
        return make<CharacterCreationRules>();
    }
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(seed_value);
    return make<CharacterCreationRules>(rng);
}

void TestCharacterCreationRules::test_base_character_has_base_stat_values() {
    Ref<CharacterCreationRules> rules = _make_rules();
    Ref<CharacterData> character = rules->create_base_character("TESTNAME"_s, CharacterData::Gender::MALE);
    // Basis 5 je Eigenschaft, +1 maennlicher Bonus auf Staerke (siehe
    // docs/character_creation_analysis.md Abschnitt 2.4).
    assert_eq(character->strength, 6);
    assert_eq(character->dexterity, 5);
    assert_eq(character->intelligence, 5);
    assert_eq(character->charisma, 5);
    assert_eq(character->attack, CharacterCreationRules::BASE_ATTACK);
    assert_eq(character->defense, CharacterCreationRules::BASE_DEFENSE);
}

void TestCharacterCreationRules::test_male_bonus_applies_to_strength() {
    Ref<CharacterCreationRules> rules = _make_rules();
    Ref<CharacterData> character = rules->create_base_character("KONRAD"_s, CharacterData::Gender::MALE);
    assert_eq(character->strength, CharacterCreationRules::BASE_STAT_VALUE + CharacterCreationRules::GENDER_BONUS);
    assert_eq(character->charisma, CharacterCreationRules::BASE_STAT_VALUE);
}

void TestCharacterCreationRules::test_female_bonus_applies_to_charisma() {
    Ref<CharacterCreationRules> rules = _make_rules();
    Ref<CharacterData> character = rules->create_base_character("ANNIKA"_s, CharacterData::Gender::FEMALE);
    assert_eq(character->charisma, CharacterCreationRules::BASE_STAT_VALUE + CharacterCreationRules::GENDER_BONUS);
    assert_eq(character->strength, CharacterCreationRules::BASE_STAT_VALUE);
}

void TestCharacterCreationRules::test_chosen_stat_bonus_adds_two_points() {
    Ref<CharacterCreationRules> rules = _make_rules();
    Ref<CharacterData> character = rules->create_base_character("TESTNAME"_s, CharacterData::Gender::MALE);
    rules->apply_chosen_stat_bonus(character, 1);
    assert_eq(character->dexterity, CharacterCreationRules::BASE_STAT_VALUE + CharacterCreationRules::CHOSEN_STAT_BONUS);
}

void TestCharacterCreationRules::test_chosen_stat_can_stack_with_gender_bonus() {
    Ref<CharacterCreationRules> rules = _make_rules();
    Ref<CharacterData> character = rules->create_base_character("TESTNAME"_s, CharacterData::Gender::MALE);
    rules->apply_chosen_stat_bonus(character, 0);
    assert_eq(
        character->strength,
        CharacterCreationRules::BASE_STAT_VALUE + CharacterCreationRules::GENDER_BONUS + CharacterCreationRules::CHOSEN_STAT_BONUS);
}

void TestCharacterCreationRules::test_easy_difficulty_distributes_nine_points() {
    Ref<CharacterCreationRules> rules = _make_rules(42);
    Ref<CharacterData> character = rules->create_base_character("TESTNAME"_s, CharacterData::Gender::MALE);
    Int total_before = character->strength + character->dexterity + character->intelligence + character->charisma;
    rules->apply_difficulty_bonus(character, CharacterData::Difficulty::EASY);
    Int total_after = character->strength + character->dexterity + character->intelligence + character->charisma;
    assert_eq(total_after - total_before, 9);
    assert_eq(character->difficulty, CharacterData::Difficulty::EASY);
}

void TestCharacterCreationRules::test_medium_difficulty_distributes_six_points() {
    Ref<CharacterCreationRules> rules = _make_rules(42);
    Ref<CharacterData> character = rules->create_base_character("TESTNAME"_s, CharacterData::Gender::MALE);
    Int total_before = character->strength + character->dexterity + character->intelligence + character->charisma;
    rules->apply_difficulty_bonus(character, CharacterData::Difficulty::MEDIUM);
    Int total_after = character->strength + character->dexterity + character->intelligence + character->charisma;
    assert_eq(total_after - total_before, 6);
}

void TestCharacterCreationRules::test_hard_difficulty_distributes_three_points() {
    Ref<CharacterCreationRules> rules = _make_rules(42);
    Ref<CharacterData> character = rules->create_base_character("TESTNAME"_s, CharacterData::Gender::MALE);
    Int total_before = character->strength + character->dexterity + character->intelligence + character->charisma;
    rules->apply_difficulty_bonus(character, CharacterData::Difficulty::HARD);
    Int total_after = character->strength + character->dexterity + character->intelligence + character->charisma;
    assert_eq(total_after - total_before, 3);
}

void TestCharacterCreationRules::test_same_seed_produces_identical_distribution() {
    Ref<CharacterData> character_a = _make_rules(1234)->create_base_character("TESTNAME"_s, CharacterData::Gender::MALE);
    _make_rules(1234)->apply_difficulty_bonus(character_a, CharacterData::Difficulty::EASY);
    Ref<CharacterData> character_b = _make_rules(1234)->create_base_character("TESTNAME"_s, CharacterData::Gender::MALE);
    _make_rules(1234)->apply_difficulty_bonus(character_b, CharacterData::Difficulty::EASY);
    assert_eq(character_a->strength, character_b->strength);
    assert_eq(character_a->dexterity, character_b->dexterity);
    assert_eq(character_a->intelligence, character_b->intelligence);
    assert_eq(character_a->charisma, character_b->charisma);
}

void TestCharacterCreationRules::test_random_bonus_never_exceeds_cap_of_twelve() {
    for (Int seed_value = 0; seed_value < 20; ++seed_value) {
        Ref<CharacterCreationRules> rules = _make_rules(seed_value);
        Ref<CharacterData> character = rules->create_base_character("TESTNAME"_s, CharacterData::Gender::MALE);
        rules->apply_chosen_stat_bonus(character, 0);
        rules->apply_difficulty_bonus(character, CharacterData::Difficulty::EASY);
        assert_true(
            character->strength <= CharacterCreationRules::RANDOM_BONUS_STAT_CAP,
            "Seed %d: Staerke %d > 12"_s % array({seed_value, character->strength}));
        assert_true(character->dexterity <= CharacterCreationRules::RANDOM_BONUS_STAT_CAP);
        assert_true(character->intelligence <= CharacterCreationRules::RANDOM_BONUS_STAT_CAP);
        assert_true(character->charisma <= CharacterCreationRules::RANDOM_BONUS_STAT_CAP);
    }
}

void TestCharacterCreationRules::test_attack_focus_sets_hard_value_and_leaves_defense_at_base() {
    Ref<CharacterCreationRules> rules = _make_rules();
    Ref<CharacterData> character = rules->create_base_character("TESTNAME"_s, CharacterData::Gender::MALE);
    rules->apply_combat_focus(character, CharacterData::CombatFocus::ATTACK);
    assert_eq(character->attack, CharacterCreationRules::ATTACK_FOCUS_VALUE);
    assert_eq(character->defense, CharacterCreationRules::BASE_DEFENSE);
}

void TestCharacterCreationRules::test_defense_focus_sets_hard_value_and_leaves_attack_at_base() {
    Ref<CharacterCreationRules> rules = _make_rules();
    Ref<CharacterData> character = rules->create_base_character("TESTNAME"_s, CharacterData::Gender::MALE);
    rules->apply_combat_focus(character, CharacterData::CombatFocus::DEFENSE);
    assert_eq(character->defense, CharacterCreationRules::DEFENSE_FOCUS_VALUE);
    assert_eq(character->attack, CharacterCreationRules::BASE_ATTACK);
}

void TestCharacterCreationRules::test_finalize_start_state_sets_original_start_values() {
    Ref<CharacterCreationRules> rules = _make_rules();
    Ref<CharacterData> character = rules->create_base_character("TESTNAME"_s, CharacterData::Gender::MALE);
    rules->finalize_start_state(character);
    assert_eq(character->vitality, 99);
    assert_eq(character->vitality_max, 99);
    assert_eq(character->astral_energy, 0);
    assert_eq(character->astral_energy_max, 0);
    assert_eq(character->experience, 0);
    assert_eq(character->level, 1);
    assert_eq(character->gold, 0);
    assert_eq(character->food, 50);
    assert_eq(character->poison_level, 0);
    assert_false(character->stunned);
    assert_eq(character->active_effects.size(), 0);
}

void TestCharacterCreationRules::test_name_length_bounds() {
    assert_false(CharacterCreationRules::is_valid_name("AB"_s));
    assert_true(CharacterCreationRules::is_valid_name("ABC"_s));
    assert_true(CharacterCreationRules::is_valid_name("ABCDEFGHIJKLM"_s));
    assert_false(CharacterCreationRules::is_valid_name("ABCDEFGHIJKLMN"_s));
}

void TestCharacterCreationRules::test_name_allows_extra_characters() {
    assert_true(CharacterCreationRules::is_valid_name("ANNA MARIE"_s));
    assert_true(CharacterCreationRules::is_valid_name("D'ARTAGNAN.!"_s));
    assert_true(CharacterCreationRules::is_valid_name("JÖRG-ÄNNE"_s));
}

void TestCharacterCreationRules::test_name_rejects_disallowed_characters() {
    assert_false(CharacterCreationRules::is_valid_name("GARION#"_s));
    assert_false(CharacterCreationRules::is_valid_name("TEST@NAME"_s));
}

void TestCharacterCreationRules::test_gender_guess_female_for_names_ending_in_a_or_e() {
    assert_eq(CharacterCreationRules::guess_gender_from_name("ANNA"_s), CharacterData::Gender::FEMALE);
    assert_eq(CharacterCreationRules::guess_gender_from_name("MARIE"_s), CharacterData::Gender::FEMALE);
}

void TestCharacterCreationRules::test_gender_guess_female_for_two_letter_endings() {
    assert_eq(CharacterCreationRules::guess_gender_from_name("IRIS"_s), CharacterData::Gender::FEMALE);
    assert_eq(CharacterCreationRules::guess_gender_from_name("MARTIN"_s), CharacterData::Gender::FEMALE);
    assert_eq(CharacterCreationRules::guess_gender_from_name("ASTRID"_s), CharacterData::Gender::FEMALE);
    assert_eq(CharacterCreationRules::guess_gender_from_name("JASMUN"_s), CharacterData::Gender::FEMALE);
}

void TestCharacterCreationRules::test_gender_guess_defaults_to_male() {
    assert_eq(CharacterCreationRules::guess_gender_from_name("KONRAD"_s), CharacterData::Gender::MALE);
    assert_eq(CharacterCreationRules::guess_gender_from_name("GARION"_s), CharacterData::Gender::MALE);
}

// Abweichung Nr. 172. Die vier Kampfstartwerte stehen hier als ZAHLEN,
// nicht als Konstanten -- die uebrigen Tests dieser Suite vergleichen
// gegen `CharacterCreationRules.BASE_DEFENSE` und waeren damit auch dann
// gruen, wenn die Konstante still auf den Wert der Referenzauflage
// zurueckfiele. Genau das soll dieser Test bemerken.
//
//   prep 1220  Referenzauflage  A(4)=7:A(5)=6      G64  A(5)=7
//   prep 1384  beide Auflagen   IFU$="A"THENA(4)=9
//   prep 1386  Referenzauflage  IFU$="V"THENA(5)=8 G64  A(5)=9
//
// Uebernommen ist die G64: der Verteidigungswert startet in beiden Faellen
// einen Punkt hoeher. Das Handbuch nennt fuer diese vier Zahlen nichts, die
// erste Ausnahme der Projektregel kann also nicht greifen.
void TestCharacterCreationRules::test_the_combat_start_values_follow_the_later_edition() {
    Ref<CharacterCreationRules> rules = _make_rules();
    Ref<CharacterData> base = rules->create_base_character("TESTNAME"_s, CharacterData::Gender::MALE);
    assert_eq(base->attack, 7, "prep Z. 1220 A(4)=7 -- in beiden Auflagen gleich"_s);
    assert_eq(base->defense, 7, "prep Z. 1220: G64 A(5)=7, Referenzauflage 6"_s);
    Ref<CharacterData> attacker = rules->create_base_character("TESTNAME"_s, CharacterData::Gender::MALE);
    rules->apply_combat_focus(attacker, CharacterData::CombatFocus::ATTACK);
    assert_eq(attacker->attack, 9, "prep Z. 1384 -- in beiden Auflagen gleich"_s);
    assert_eq(attacker->defense, 7, "der Angriffsfokus laesst die Verteidigung stehen"_s);
    Ref<CharacterData> defender = rules->create_base_character("TESTNAME"_s, CharacterData::Gender::MALE);
    rules->apply_combat_focus(defender, CharacterData::CombatFocus::DEFENSE);
    assert_eq(defender->defense, 9, "prep Z. 1386: G64 A(5)=9, Referenzauflage 8"_s);
    assert_eq(defender->attack, 7, "der Verteidigungsfokus laesst den Angriff stehen"_s);
}

// Das bewegliche Pruefmass daneben: der Abstand zwischen Startwert und
// Fokuswert betraegt in BEIDEN Auflagen genau zwei Punkte. Ein Test nur auf
// die vier Zahlen wuerde eine Uebernahme durchgehen lassen, die den einen
// Wert anhebt und den anderen vergisst.
void TestCharacterCreationRules::test_the_focus_bonus_stays_two_points_in_both_editions() {
    assert_eq(CharacterCreationRules::ATTACK_FOCUS_VALUE - CharacterCreationRules::BASE_ATTACK, 2, "prep Z. 1384 gegen Z. 1220"_s);
    assert_eq(CharacterCreationRules::DEFENSE_FOCUS_VALUE - CharacterCreationRules::BASE_DEFENSE, 2, "prep Z. 1386 gegen Z. 1220"_s);
}

static const ClassBinder<TestCharacterCreationRules> binder_TestCharacterCreationRules(
    "TestCharacterCreationRules", "res://tests/test_character_creation_rules.gd", [](ClassInfo& c) {
        c.test("test_base_character_has_base_stat_values", &TestCharacterCreationRules::test_base_character_has_base_stat_values);
        c.test("test_male_bonus_applies_to_strength", &TestCharacterCreationRules::test_male_bonus_applies_to_strength);
        c.test("test_female_bonus_applies_to_charisma", &TestCharacterCreationRules::test_female_bonus_applies_to_charisma);
        c.test("test_chosen_stat_bonus_adds_two_points", &TestCharacterCreationRules::test_chosen_stat_bonus_adds_two_points);
        c.test("test_chosen_stat_can_stack_with_gender_bonus", &TestCharacterCreationRules::test_chosen_stat_can_stack_with_gender_bonus);
        c.test("test_easy_difficulty_distributes_nine_points", &TestCharacterCreationRules::test_easy_difficulty_distributes_nine_points);
        c.test("test_medium_difficulty_distributes_six_points", &TestCharacterCreationRules::test_medium_difficulty_distributes_six_points);
        c.test("test_hard_difficulty_distributes_three_points", &TestCharacterCreationRules::test_hard_difficulty_distributes_three_points);
        c.test(
            "test_same_seed_produces_identical_distribution", &TestCharacterCreationRules::test_same_seed_produces_identical_distribution);
        c.test("test_random_bonus_never_exceeds_cap_of_twelve", &TestCharacterCreationRules::test_random_bonus_never_exceeds_cap_of_twelve);
        c.test(
            "test_attack_focus_sets_hard_value_and_leaves_defense_at_base",
            &TestCharacterCreationRules::test_attack_focus_sets_hard_value_and_leaves_defense_at_base);
        c.test(
            "test_defense_focus_sets_hard_value_and_leaves_attack_at_base",
            &TestCharacterCreationRules::test_defense_focus_sets_hard_value_and_leaves_attack_at_base);
        c.test(
            "test_finalize_start_state_sets_original_start_values",
            &TestCharacterCreationRules::test_finalize_start_state_sets_original_start_values);
        c.test("test_name_length_bounds", &TestCharacterCreationRules::test_name_length_bounds);
        c.test("test_name_allows_extra_characters", &TestCharacterCreationRules::test_name_allows_extra_characters);
        c.test("test_name_rejects_disallowed_characters", &TestCharacterCreationRules::test_name_rejects_disallowed_characters);
        c.test(
            "test_gender_guess_female_for_names_ending_in_a_or_e",
            &TestCharacterCreationRules::test_gender_guess_female_for_names_ending_in_a_or_e);
        c.test(
            "test_gender_guess_female_for_two_letter_endings",
            &TestCharacterCreationRules::test_gender_guess_female_for_two_letter_endings);
        c.test("test_gender_guess_defaults_to_male", &TestCharacterCreationRules::test_gender_guess_defaults_to_male);
        c.test(
            "test_the_combat_start_values_follow_the_later_edition",
            &TestCharacterCreationRules::test_the_combat_start_values_follow_the_later_edition);
        c.test(
            "test_the_focus_bonus_stays_two_points_in_both_editions",
            &TestCharacterCreationRules::test_the_focus_bonus_stays_two_points_in_both_editions);
    });

}  // namespace ddd
