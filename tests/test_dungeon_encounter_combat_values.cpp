// Uebersetzt aus tests/test_dungeon_encounter_combat_values.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/combat/combat_enemy_stats.h"
#include "game/dungeon3d/dungeon_combat_state.h"
#include "game/dungeon3d/dungeon_monster_stats.h"

namespace ddd {

// Prueft, dass ein Dungeonkampf seine Werte aus der **32-Eintraege-
// Dungeontabelle** zieht (`DungeonMonsterStats`, `ddd.assm.prg`) und nicht
// aus der 38-Eintraege-Weltkartentabelle (`CombatEnemyStats`,
// `ddd.code.prg`) -- siehe docs/dungeon_monster_to_combat_entry_mapping.md.
//
// UMGESTELLT 2026-08-21 (Abweichungen Nr. 127 und Nr. 128). Die Suite
// pruefte bis dahin `CombatState._build_dungeon_enemy_actors()` -- den
// alten Weg, auf dem Dungeonkaempfe im 11x11-Kampffeld landeten. Der ist
// entfernt; der Dungeon kaempft in `DungeonCombatState`.
//
// Beim Umstellen musste das Pruefmass neu gewaehlt werden, und dabei kam
// Nr. 128 heraus: die **Kampfwerte** taugen dafuer gar nicht. Fuer alle 20
// Namen, die in beiden Tabellen stehen, sind Vitalitaet, Ruestung, Parade,
// Angriff, Schaden und Erfahrung **identisch** -- ausgerechnet auch fuer
// GOBLIN, das Beispiel, mit dem das Analysedokument das Gegenteil
// behauptete. Was die beiden Tabellen wirklich trennt:
//
//   index               bei 19 von 20 gemeinsamen Namen verschieden
//   special_ability_id  bei 8 von 20 verschieden
//   12 von 32 Dungeonmonstern kommen auf der Weltkarte gar nicht vor
class TestDungeonEncounterCombatValues : public McpTestSuite {
    DDD_CLASS(TestDungeonEncounterCombatValues, McpTestSuite)
public:
    static constexpr Int FLEDERMAUS = 0;  // nur im Dungeon, xp_sign_positive=false (Tier)
    static constexpr Int GOBLIN = 1;      // in beiden Tabellen, dort aber Index 1 vs. ...
    static constexpr Int ORK = 5;
    static constexpr Int HOEHLENSPINNE = 16;  // special_ability_id weicht zwischen den Tabellen ab
    // Felder, in denen sich die beiden Tabellen bei gleichem Namen NICHT
    // unterscheiden -- deshalb als Pruefmass ungeeignet (Nr. 128).
    static const TypedArray<String>& SHARED_COMBAT_FIELDS();

    String suite_name() override;
    Ref<CharacterData> _character();
    Ref<DungeonCombatState> _combat(Int monster_index, Int level = 1);
    Dictionary _world_entry(String enemy_name);
    void test_the_combat_uses_the_dungeon_table_entry_for_that_index();
    void test_the_same_index_means_a_different_monster_in_the_world_table();
    void test_the_combat_values_alone_could_not_tell_the_tables_apart();
    void test_the_special_ability_id_does_differ_between_the_tables();
    void test_twelve_dungeon_monsters_have_no_world_counterpart();
    void test_the_spitting_cobra_is_an_animal();
    void test_the_animal_flag_is_a_dungeon_table_field();
};

const TypedArray<String>& TestDungeonEncounterCombatValues::SHARED_COMBAT_FIELDS() {
    static const TypedArray<String> value =
        array_of<String>({"vitality_max"_s, "armor"_s, "parry_stat"_s, "attack_stat"_s, "attack_damage_base"_s, "experience_reward"_s});
    return value;
}

String TestDungeonEncounterCombatValues::suite_name() {
    return "dungeon_encounter_combat_values"_s;
}

Ref<CharacterData> TestDungeonEncounterCombatValues::_character() {
    Ref<CharacterData> character = make<CharacterData>();
    character->character_name = "TESTHELD"_s;
    character->level = 3;
    character->attack = 20;
    character->vitality = 200;
    character->vitality_max = 200;
    character->food = 40;
    return character;
}

Ref<DungeonCombatState> TestDungeonEncounterCombatValues::_combat(Int monster_index, Int level) {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(1);
    Ref<DungeonCombatState> state = make<DungeonCombatState>();
    assert_true(state->initialize(monster_index, _character(), level, rng), "Kampf muss initialisierbar sein"_s);
    return state;
}

Dictionary TestDungeonEncounterCombatValues::_world_entry(String enemy_name) {
    for (Int index = 0; index < 38; ++index) {
        Dictionary stats = CombatEnemyStats::get_stats_by_index(index);
        if (to_string(stats.get("name"_s, ""_s)) == enemy_name) {
            return stats;
        }
    }
    return Dictionary();
}

// Die Regel: der Kampf nimmt den Eintrag mit DEM Dungeonindex, nicht den
// mit demselben Index aus der Weltkartentabelle.
void TestDungeonEncounterCombatValues::test_the_combat_uses_the_dungeon_table_entry_for_that_index() {
    for (Int index : array_of<Int>({FLEDERMAUS, GOBLIN, ORK, HOEHLENSPINNE})) {
        Dictionary expected = DungeonMonsterStats::get_stats(index);
        Ref<DungeonCombatState> combat = _combat(index);
        assert_eq(
            combat->monster_name, to_string(expected.get("name"_s, ""_s)).to_upper(), "Index %d muss den Dungeonnamen tragen"_s % index);
        assert_eq(
            combat->monster_vitality_max, DungeonMonsterStats::combat_vitality(expected),
            "Index %d: Kampfvitalitaet aus der Dungeontabelle (Z. 1076 INT(1.5*...))"_s % index);
    }
}

// Bewegliches Pruefmass Nr. 1: derselbe Index steht in den beiden Tabellen
// fuer ein ANDERES Monster. Waere die Weltkartentabelle im Spiel, hiesse
// Index 1 nicht GOBLIN, sondern WASSERMANN.
void TestDungeonEncounterCombatValues::test_the_same_index_means_a_different_monster_in_the_world_table() {
    String dungeon_name = to_string(DungeonMonsterStats::get_stats(GOBLIN).get("name"_s, ""_s));
    String world_name = to_string(CombatEnemyStats::get_stats_by_index(GOBLIN).get("name"_s, ""_s));
    assert_eq(dungeon_name, "GOBLIN"_s);
    assert_ne(world_name, dungeon_name, "Index %d bedeutet in beiden Tabellen dasselbe -- dann prueft der Test darueber nichts"_s % GOBLIN);
    assert_eq(_combat(GOBLIN)->monster_name, "GOBLIN"_s);
}

// Bewegliches Pruefmass Nr. 2 und zugleich der Beleg fuer Nr. 128: die
// KAMPFWERTE taugen als Unterscheidungsmerkmal nicht. Fuer jeden Namen,
// den es in beiden Tabellen gibt, stimmen sie ueberein. Ein Test, der die
// Herkunft an ihnen festmachte, waere immer gruen -- auch bei der falschen
// Tabelle.
void TestDungeonEncounterCombatValues::test_the_combat_values_alone_could_not_tell_the_tables_apart() {
    Int checked = 0;
    for (Int index = 0; index < 32; ++index) {
        Dictionary dungeon = DungeonMonsterStats::get_stats(index);
        String name = to_string(dungeon.get("name"_s, ""_s));
        Dictionary world = _world_entry(name);
        if (world.is_empty()) {
            continue;
        }
        checked += 1;
        for (String field : SHARED_COMBAT_FIELDS()) {
            assert_eq(
                dungeon.get(field), world.get(field),
                "%s: %s weicht ab -- dann stimmt die Begruendung von Nr. 128 nicht mehr"_s % array({name, field}));
        }
    }
    assert_gt(checked, 15, "zu wenige gemeinsame Namen gefunden -- misst der Test noch etwas?"_s);
}

// Was die Tabellen wirklich trennt, neben dem Index: `special_ability_id`.
// Ohne diesen Test bliebe Nr. 128 eine Behauptung.
void TestDungeonEncounterCombatValues::test_the_special_ability_id_does_differ_between_the_tables() {
    TypedArray<String> differing;
    for (Int index = 0; index < 32; ++index) {
        Dictionary dungeon = DungeonMonsterStats::get_stats(index);
        String name = to_string(dungeon.get("name"_s, ""_s));
        Dictionary world = _world_entry(name);
        if (world.is_empty()) {
            continue;
        }
        if (dungeon.get("special_ability_id"_s) != world.get("special_ability_id"_s)) {
            differing.append(name);
        }
    }
    assert_gt(differing.size(), 5, "erwartet werden acht abweichende Faehigkeitskennungen, gefunden: %s"_s % str(differing));
}

// Und das dritte Trennmerkmal: zwoelf Dungeonmonster gibt es auf der
// Weltkarte gar nicht. Ein Namensabgleich haette fuer sie ins Leere
// gegriffen -- der eigentliche Grund, warum die eigene Tabelle noetig ist.
void TestDungeonEncounterCombatValues::test_twelve_dungeon_monsters_have_no_world_counterpart() {
    TypedArray<String> missing;
    for (Int index = 0; index < 32; ++index) {
        String name = to_string(DungeonMonsterStats::get_stats(index).get("name"_s, ""_s));
        if (name.is_empty()) {
            continue;
        }
        if (_world_entry(name).is_empty()) {
            missing.append(name);
        }
    }
    assert_eq(missing.size(), 12, "erwartet: 12 ohne Weltkarten-Gegenstueck, gefunden: %s"_s % str(missing));
    assert_contains(missing, "HÖHLENTROLL"_s);
    assert_contains(missing, "KOBOLD"_s);
}

// `twnm`/`twnp` Z. 20 `POKE50840,.`: 50820+20, die Tierkennung der SPEIKOBRA,
// steht nicht in der Datei, sondern kommt zur Laufzeit (Nr. 377).
void TestDungeonEncounterCombatValues::test_the_spitting_cobra_is_an_animal() {
    Dictionary stats = DungeonMonsterStats::get_stats(20);
    assert_eq(to_string(stats.get("name"_s, ""_s)), "SPEIKOBRA"_s);
    assert_false(truthy(stats.get("xp_sign_positive"_s, true)));
}

// Die Tierkennung kommt ebenfalls aus der Dungeontabelle (`xp_sign_positive`),
// und die Weltkartentabelle hat das Feld gar nicht -- sie fuehrt stattdessen
// `category`.
void TestDungeonEncounterCombatValues::test_the_animal_flag_is_a_dungeon_table_field() {
    assert_false(truthy(DungeonMonsterStats::get_stats(FLEDERMAUS).get("xp_sign_positive"_s, true)));
    assert_true(truthy(DungeonMonsterStats::get_stats(GOBLIN).get("xp_sign_positive"_s, false)));
    assert_false(
        CombatEnemyStats::get_stats_by_index(0).has("xp_sign_positive"_s),
        "die Weltkartentabelle fuehrt category, nicht xp_sign_positive"_s);
}

static const ClassBinder<TestDungeonEncounterCombatValues> binder_TestDungeonEncounterCombatValues(
    "TestDungeonEncounterCombatValues", "res://tests/test_dungeon_encounter_combat_values.gd", [](ClassInfo& c) {
        c.test(
            "test_the_combat_uses_the_dungeon_table_entry_for_that_index",
            &TestDungeonEncounterCombatValues::test_the_combat_uses_the_dungeon_table_entry_for_that_index);
        c.test(
            "test_the_same_index_means_a_different_monster_in_the_world_table",
            &TestDungeonEncounterCombatValues::test_the_same_index_means_a_different_monster_in_the_world_table);
        c.test(
            "test_the_combat_values_alone_could_not_tell_the_tables_apart",
            &TestDungeonEncounterCombatValues::test_the_combat_values_alone_could_not_tell_the_tables_apart);
        c.test(
            "test_the_special_ability_id_does_differ_between_the_tables",
            &TestDungeonEncounterCombatValues::test_the_special_ability_id_does_differ_between_the_tables);
        c.test(
            "test_twelve_dungeon_monsters_have_no_world_counterpart",
            &TestDungeonEncounterCombatValues::test_twelve_dungeon_monsters_have_no_world_counterpart);
        c.test("test_the_spitting_cobra_is_an_animal", &TestDungeonEncounterCombatValues::test_the_spitting_cobra_is_an_animal);
        c.test(
            "test_the_animal_flag_is_a_dungeon_table_field",
            &TestDungeonEncounterCombatValues::test_the_animal_flag_is_a_dungeon_table_field);
    });

}  // namespace ddd
