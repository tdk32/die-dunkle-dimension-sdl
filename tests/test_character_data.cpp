// Uebersetzt aus tests/test_character_data.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/training/trainable_stat.h"
#include "game/training/training_point_type.h"

namespace ddd {

class TestCharacterData : public McpTestSuite {
    DDD_CLASS(TestCharacterData, McpTestSuite)
public:
    String suite_name() override;
    void test_new_character_is_invalid_without_name();
    void test_character_with_name_is_valid();
    void test_gender_display_names();
    void test_describe_contains_key_values();
    void test_get_training_points_reads_correct_pool();
    void test_spend_combat_training_points_reduces_pool();
    void test_spend_general_training_points_reduces_pool();
    void test_spend_training_points_never_goes_negative();
    void test_spend_training_points_rejects_more_than_available();
    void test_get_trainable_stat_reads_all_six_values();
    void test_set_trainable_stat_writes_all_six_values();
};

String TestCharacterData::suite_name() {
    return "character_data"_s;
}

void TestCharacterData::test_new_character_is_invalid_without_name() {
    Ref<CharacterData> character = make<CharacterData>();
    assert_false(character->is_valid());
}

void TestCharacterData::test_character_with_name_is_valid() {
    Ref<CharacterData> character = make<CharacterData>();
    character->character_name = "GARION"_s;
    assert_true(character->is_valid());
}

void TestCharacterData::test_gender_display_names() {
    Ref<CharacterData> character = make<CharacterData>();
    character->gender = CharacterData::Gender::MALE;
    assert_eq(character->get_gender_display_name(), "männlich"_s);
    character->gender = CharacterData::Gender::FEMALE;
    assert_eq(character->get_gender_display_name(), "weiblich"_s);
}

void TestCharacterData::test_describe_contains_key_values() {
    Ref<CharacterData> character = make<CharacterData>();
    character->character_name = "GARION"_s;
    character->gender = CharacterData::Gender::MALE;
    character->level = 1;
    character->strength = 6;
    character->dexterity = 5;
    character->intelligence = 5;
    character->charisma = 5;
    character->attack = 9;
    character->defense = 6;
    character->vitality = 99;
    character->vitality_max = 99;
    String text = character->describe();
    assert_contains(text, "GARION"_s);
    assert_contains(text, "99/99"_s);
}

// --- Trainingspunkte und trainierbare Werte (siehe
// docs/training_system_analysis.md) ---

void TestCharacterData::test_get_training_points_reads_correct_pool() {
    Ref<CharacterData> character = make<CharacterData>();
    character->pending_combat_training_points = 3;
    character->pending_attribute_training_points = 5;
    assert_eq(character->get_training_points(TrainingPointType::Type::COMBAT), 3);
    assert_eq(character->get_training_points(TrainingPointType::Type::GENERAL), 5);
}

void TestCharacterData::test_spend_combat_training_points_reduces_pool() {
    Ref<CharacterData> character = make<CharacterData>();
    character->pending_combat_training_points = 2;
    bool spent = character->spend_training_points(TrainingPointType::Type::COMBAT, 1);
    assert_true(spent);
    assert_eq(character->pending_combat_training_points, 1);
}

void TestCharacterData::test_spend_general_training_points_reduces_pool() {
    Ref<CharacterData> character = make<CharacterData>();
    character->pending_attribute_training_points = 4;
    bool spent = character->spend_training_points(TrainingPointType::Type::GENERAL, 2);
    assert_true(spent);
    assert_eq(character->pending_attribute_training_points, 2);
}

void TestCharacterData::test_spend_training_points_never_goes_negative() {
    Ref<CharacterData> character = make<CharacterData>();
    character->pending_combat_training_points = 0;
    bool spent = character->spend_training_points(TrainingPointType::Type::COMBAT, 1);
    assert_false(spent);
    assert_eq(character->pending_combat_training_points, 0);
}

void TestCharacterData::test_spend_training_points_rejects_more_than_available() {
    Ref<CharacterData> character = make<CharacterData>();
    character->pending_attribute_training_points = 1;
    bool spent = character->spend_training_points(TrainingPointType::Type::GENERAL, 2);
    assert_false(spent);
    assert_eq(character->pending_attribute_training_points, 1, "abgelehnte Ausgabe darf den Punktestand nicht veraendern"_s);
}

void TestCharacterData::test_get_trainable_stat_reads_all_six_values() {
    Ref<CharacterData> character = make<CharacterData>();
    character->attack = 9;
    character->defense = 6;
    character->strength = 10;
    character->dexterity = 11;
    character->intelligence = 12;
    character->charisma = 13;
    assert_eq(character->get_trainable_stat(TrainableStat::Stat::ATTACK), 9);
    assert_eq(character->get_trainable_stat(TrainableStat::Stat::PARRY), 6, "Parade entspricht dem bestehenden Feld defense"_s);
    assert_eq(character->get_trainable_stat(TrainableStat::Stat::STRENGTH), 10);
    assert_eq(character->get_trainable_stat(TrainableStat::Stat::DEXTERITY), 11);
    assert_eq(character->get_trainable_stat(TrainableStat::Stat::INTELLIGENCE), 12);
    assert_eq(character->get_trainable_stat(TrainableStat::Stat::CHARISMA), 13);
}

void TestCharacterData::test_set_trainable_stat_writes_all_six_values() {
    Ref<CharacterData> character = make<CharacterData>();
    character->set_trainable_stat(TrainableStat::Stat::ATTACK, 15);
    character->set_trainable_stat(TrainableStat::Stat::PARRY, 14);
    character->set_trainable_stat(TrainableStat::Stat::STRENGTH, 13);
    character->set_trainable_stat(TrainableStat::Stat::DEXTERITY, 12);
    character->set_trainable_stat(TrainableStat::Stat::INTELLIGENCE, 11);
    character->set_trainable_stat(TrainableStat::Stat::CHARISMA, 10);
    assert_eq(character->attack, 15);
    assert_eq(character->defense, 14);
    assert_eq(character->strength, 13);
    assert_eq(character->dexterity, 12);
    assert_eq(character->intelligence, 11);
    assert_eq(character->charisma, 10);
}

static const ClassBinder<TestCharacterData> binder_TestCharacterData(
    "TestCharacterData", "res://tests/test_character_data.gd", [](ClassInfo& c) {
        c.test("test_new_character_is_invalid_without_name", &TestCharacterData::test_new_character_is_invalid_without_name);
        c.test("test_character_with_name_is_valid", &TestCharacterData::test_character_with_name_is_valid);
        c.test("test_gender_display_names", &TestCharacterData::test_gender_display_names);
        c.test("test_describe_contains_key_values", &TestCharacterData::test_describe_contains_key_values);
        c.test("test_get_training_points_reads_correct_pool", &TestCharacterData::test_get_training_points_reads_correct_pool);
        c.test("test_spend_combat_training_points_reduces_pool", &TestCharacterData::test_spend_combat_training_points_reduces_pool);
        c.test("test_spend_general_training_points_reduces_pool", &TestCharacterData::test_spend_general_training_points_reduces_pool);
        c.test("test_spend_training_points_never_goes_negative", &TestCharacterData::test_spend_training_points_never_goes_negative);
        c.test(
            "test_spend_training_points_rejects_more_than_available",
            &TestCharacterData::test_spend_training_points_rejects_more_than_available);
        c.test("test_get_trainable_stat_reads_all_six_values", &TestCharacterData::test_get_trainable_stat_reads_all_six_values);
        c.test("test_set_trainable_stat_writes_all_six_values", &TestCharacterData::test_set_trainable_stat_writes_all_six_values);
    });

}  // namespace ddd
