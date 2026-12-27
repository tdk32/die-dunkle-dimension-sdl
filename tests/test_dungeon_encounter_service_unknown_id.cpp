// Uebersetzt aus tests/test_dungeon_encounter_service_unknown_id.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/dungeon3d/dungeon_encounter_service.h"
#include "game/dungeon3d/dungeon_monster_stats.h"

namespace ddd {

// Prueft das Fehlerverhalten von DungeonEncounterService bei nicht (mehr)
// freigeschalteten oder unbekannten Zustaenden (Stufe 6 der
// Aufgabenstellung: "unbekannte ID deutlich loggen, Encounter nicht mit
// falschem Gegner starten, kein stiller Fallback"). Gegenstueck zu
// test_normal_combat_variant_catalog.gd (dort: Erfolgsfall).
class TestDungeonEncounterServiceUnknownId : public McpTestSuite {
    DDD_CLASS(TestDungeonEncounterServiceUnknownId, McpTestSuite)
public:
    String suite_name() override;
    void test_not_yet_unlocked_index_returns_null_not_a_fallback_enemy();
    void test_dungeon_monster_stats_reports_out_of_range_index_safely();
    void test_repeated_rolls_at_zero_unlock_level_never_produce_an_encounter();
};

String TestDungeonEncounterServiceUnknownId::suite_name() {
    return "dungeon_encounter_service_unknown_id"_s;
}

// Original Zeile 240: ein gewuerfelter Index, der auf dieser Ebene noch
// nicht freigeschaltet ist, ergibt KEINE Begegnung -- kein Fallback auf
// irgendeinen "naechstbesten" Gegner, keine Exception, einfach null.
void TestDungeonEncounterServiceUnknownId::test_not_yet_unlocked_index_returns_null_not_a_fallback_enemy() {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(42);
    Ref<CharacterData> character = make<CharacterData>();
    character->level = 1;
    // divisor=100 UND dungeon_level_number=1 -> int(idx/100)<1 ist fuer
    // KEINEN der 32 Indizes wahr (int(31/100)=0, aber 0<1 ist wahr...
    // also stattdessen: dungeon_level_number=0 -> int(idx/1)<0 ist fuer
    // KEINEN Index wahr, garantiert leere Freischaltung).
    Ref<WorldEncounterData> encounter = DungeonEncounterService::build_encounter(0, character, Vector2i(0, 0), rng, 1);
    assert_true(encounter == nullptr);
}

// DungeonMonsterStats.get_stats() mit einem ausserhalb 0-31 liegenden
// Index liefert ein leeres Dictionary und einen push_error()-Log-Eintrag
// (sicherer Fehlerfall) statt eines geratenen/gemittelten Ersatzwerts.
void TestDungeonEncounterServiceUnknownId::test_dungeon_monster_stats_reports_out_of_range_index_safely() {
    assert_true(DungeonMonsterStats::get_stats(32).is_empty());
    assert_true(DungeonMonsterStats::get_stats(-1).is_empty());
    assert_true(DungeonMonsterStats::get_stats(999).is_empty());
}

// Wiederholte Wuerfe bei garantiert leerer Freischaltung duerfen niemals
// doch noch eine Begegnung liefern (kein versteckter Neuwurf-Mechanismus,
// kein "beim dritten Versuch klappt's doch").
void TestDungeonEncounterServiceUnknownId::test_repeated_rolls_at_zero_unlock_level_never_produce_an_encounter() {
    Ref<CharacterData> character = make<CharacterData>();
    character->level = 1;
    for (Int seed_value = 0; seed_value < 30; ++seed_value) {
        Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
        rng->set_seed(seed_value);
        Ref<WorldEncounterData> encounter = DungeonEncounterService::build_encounter(0, character, Vector2i(0, 0), rng, 1);
        assert_true(encounter == nullptr, "Seed %d haette bei Ebene 0 keine Begegnung liefern duerfen"_s % seed_value);
    }
}

static const ClassBinder<TestDungeonEncounterServiceUnknownId> binder_TestDungeonEncounterServiceUnknownId(
    "TestDungeonEncounterServiceUnknownId", "res://tests/test_dungeon_encounter_service_unknown_id.gd", [](ClassInfo& c) {
        c.test(
            "test_not_yet_unlocked_index_returns_null_not_a_fallback_enemy",
            &TestDungeonEncounterServiceUnknownId::test_not_yet_unlocked_index_returns_null_not_a_fallback_enemy);
        c.test(
            "test_dungeon_monster_stats_reports_out_of_range_index_safely",
            &TestDungeonEncounterServiceUnknownId::test_dungeon_monster_stats_reports_out_of_range_index_safely);
        c.test(
            "test_repeated_rolls_at_zero_unlock_level_never_produce_an_encounter",
            &TestDungeonEncounterServiceUnknownId::test_repeated_rolls_at_zero_unlock_level_never_produce_an_encounter);
    });

}  // namespace ddd
