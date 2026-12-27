// Uebersetzt aus tests/test_enemy_group_composition.gd
#include "tests/suite.h"

#include "game/combat/combat_enemy_stats.h"
#include "game/combat/enemy_group_composition.h"
#include "game/combat/enemy_group_composition_service.h"
#include "game/map/world_tile_types.h"
#include "game/world/world_enemy_data.h"

namespace ddd {

// Gruppengroesse und Typmischung gemaess Original Z. 504-514
// (docs/mixed_enemy_groups_analysis.md). Reine Logiktests ohne Szene:
// EnemyGroupCompositionService braucht nur den Kampfwertkatalog und einen RNG.
class TestEnemyGroupComposition : public McpTestSuite {
    DDD_CLASS(TestEnemyGroupComposition, McpTestSuite)
public:
    static constexpr Int BRIDGE = WorldTileTypes::Id::TERRAIN_BRIDGE;
    static constexpr Int GRASSLAND = WorldTileTypes::Id::TERRAIN_GRASSLAND;
    static constexpr Int WATER_SHALLOW = WorldTileTypes::Id::TERRAIN_WATER_SHALLOW;
    // Tabellenindizes aus data/enemies/combat_enemy_stats.json (DATA-Zeile
    // Z. 592/593).
    static constexpr Int INDEX_PIRATE_SHIP = 2;   // PIRATENSCHIFF, Wasser, Monster
    static constexpr Int INDEX_SEA_SERPENT = 3;   // SEESCHLANGE, Wasser, Monster
    static constexpr Int INDEX_YOUNG_DRAGON = 5;  // JUNGDRACHE, Flieger, Monster
    static constexpr Int INDEX_WILD_HORSE = 10;   // WILDPFERD, Land, TIER
    static constexpr Int INDEX_TROLL = 22;        // TROLL, Land, Monster
    static constexpr Int INDEX_ZOMBIE = 28;       // ZOMBIE, Land, Monster
    static constexpr Int INDEX_ROBBER = 34;       // RAEUBER, Land, Monster
    static constexpr Int INDEX_WIZARD = 36;       // ZAUBERER, Land, Monster

    String suite_name() override;
    Ref<RandomNumberGenerator> _rng(Int seed_value);
    Ref<EnemyGroupComposition> _compose(
        Int primary_index, Int group_size, Int player_level, Int seed_value, Int terrain_id = GRASSLAND, Int top_left_tile = GRASSLAND);
    void test_group_size_is_max_index_plus_one();
    void test_group_size_never_zero_and_within_slot_limit();
    void test_group_size_maximum_is_eight_at_highest_level();
    void test_group_size_to_original_mz_is_inverse();
    void test_bridge_trolls_stay_unmixed();
    void test_bridge_uniform_requires_both_terrain_and_troll();
    void test_water_group_below_level_nine_is_all_robbers();
    void test_water_group_mixes_wizard_per_member_from_level_nine();
    void test_pirate_display_name_only_applies_in_water_mode();
    void test_wizard_keeps_its_table_name_in_water_mode();
    void test_primary_type_holds_at_least_half_the_group();
    void test_groups_of_two_or_more_are_usually_mixed();
    void test_single_enemy_group_is_never_mixed();
    void test_filler_respects_minimum_level();
    void test_filler_matches_primary_category();
    void test_animal_primary_produces_animal_only_group();
    void test_pirate_ship_is_never_a_group_member();
    void test_filler_movement_must_match_primary_or_be_a_flyer();
    void test_flying_primary_takes_movement_class_from_first_field_cell();
    void test_same_seed_yields_same_composition();
    void test_unknown_primary_is_reported_and_stays_uniform();
    void test_missing_rng_is_reported_without_crash();
    void test_overleveled_primary_still_fills_without_fallback();
    void test_group_size_is_clamped_to_slot_limit();
};

String TestEnemyGroupComposition::suite_name() {
    return "enemy_group_composition"_s;
}

Ref<RandomNumberGenerator> TestEnemyGroupComposition::_rng(Int seed_value) {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(seed_value);
    return rng;
}

Ref<EnemyGroupComposition> TestEnemyGroupComposition::_compose(
    Int primary_index, Int group_size, Int player_level, Int seed_value, Int terrain_id, Int top_left_tile) {
    return EnemyGroupCompositionService::compose(primary_index, group_size, player_level, terrain_id, top_left_tile, _rng(seed_value));
}

// --- Gruppengroesse (Z. 504) ---

// `MZ` ist ein 0-basierter Hoechstindex, jede Folgeschleife laeuft
// `FORI=0TOMZ` -- die Gruppe hat MZ+1 Mitglieder. Bis 2026-08-09 gab der Port
// `MZ` direkt als Anzahl weiter und war damit durchgaengig einen Gegner zu
// klein.
void TestEnemyGroupComposition::test_group_size_is_max_index_plus_one() {
    bool found_above_one = false;
    for (Int seed_value = 0; seed_value < 200; ++seed_value) {
        Ref<RandomNumberGenerator> rng = _rng(seed_value);
        // Denselben Wurf einmal von Hand nachrechnen: der Dienst darf genau
        // INT(SQR(SU)*1.74*RND)+1 liefern.
        Ref<RandomNumberGenerator> reference_rng = _rng(seed_value);
        Int expected = Int(sqrtf(20.0) * EnemyGroupCompositionService::GROUP_SIZE_FACTOR * reference_rng->randf()) + 1;
        Int actual = EnemyGroupCompositionService::roll_group_size(20, rng);
        assert_eq(actual, expected, "Gruppengroesse muss MZ+1 sein (Seed %d)"_s % seed_value);
        if (actual > 1) {
            found_above_one = true;
        }
    }
    assert_true(found_above_one, "auf Stufe 20 muessen Gruppen mit mehr als einem Gegner vorkommen"_s);
}

void TestEnemyGroupComposition::test_group_size_never_zero_and_within_slot_limit() {
    for (Int level : array_of<Int>({1, 5, 12, 21})) {
        for (Int seed_value = 0; seed_value < 100; ++seed_value) {
            Int size = EnemyGroupCompositionService::roll_group_size(level, _rng(seed_value));
            assert_true(size >= 1, "Gruppengroesse darf nie 0 sein (Stufe %d)"_s % level);
            assert_true(
                size <= EnemyGroupCompositionService::MAX_GROUP_SLOTS,
                "Gruppengroesse darf die 11 Giftfaktor-Slots nicht ueberschreiten (Stufe %d)"_s % level);
        }
    }
}

// SQR(21)*1.74 = 7.97, plus 1 fuer die 0-basierte Zaehlung -- 8 ist die
// faktische Obergrenze, die 11 Slots werden nie ausgeschoepft.
void TestEnemyGroupComposition::test_group_size_maximum_is_eight_at_highest_level() {
    Int maximum = 0;
    for (Int seed_value = 0; seed_value < 2000; ++seed_value) {
        maximum = maxi(maximum, EnemyGroupCompositionService::roll_group_size(21, _rng(seed_value)));
    }
    assert_eq(maximum, 8, "hoechste erreichbare Gruppengroesse auf Stufe 21"_s);
}

// Die Goldformel (Z. 70 `1+FNR(20+SU*(1+MZ/16))`) rechnet mit `MZ`, nicht mit
// der Mitgliederzahl.
void TestEnemyGroupComposition::test_group_size_to_original_mz_is_inverse() {
    assert_eq(EnemyGroupCompositionService::group_size_to_original_mz(1), 0);
    assert_eq(EnemyGroupCompositionService::group_size_to_original_mz(8), 7);
    assert_eq(EnemyGroupCompositionService::group_size_to_original_mz(0), 0, "kein negativer MZ"_s);
}

// --- Sonderfall Bruecke + Trolle (Z. 504) ---

void TestEnemyGroupComposition::test_bridge_trolls_stay_unmixed() {
    for (Int seed_value = 0; seed_value < 50; ++seed_value) {
        Ref<EnemyGroupComposition> composition = _compose(INDEX_TROLL, 8, 20, seed_value, BRIDGE);
        assert_eq(composition->mode, EnemyGroupCompositionService::MODE_BRIDGE_UNIFORM);
        assert_eq(composition->size(), 8);
        assert_false(composition->is_mixed(), "Bruecke + TROLL ist der einzige homogene Fall"_s);
        assert_eq(composition->count_of(INDEX_TROLL), 8);
    }
}

// Die Bedingung verlangt BEIDES. Ein Troll ausserhalb der Bruecke und ein
// anderer Leittyp auf der Bruecke mischen normal.
void TestEnemyGroupComposition::test_bridge_uniform_requires_both_terrain_and_troll() {
    Ref<EnemyGroupComposition> troll_on_land = _compose(INDEX_TROLL, 6, 20, 7, GRASSLAND);
    assert_eq(troll_on_land->mode, EnemyGroupCompositionService::MODE_GENERAL);
    Ref<EnemyGroupComposition> zombie_on_bridge = _compose(INDEX_ZOMBIE, 6, 20, 7, BRIDGE);
    assert_eq(zombie_on_bridge->mode, EnemyGroupCompositionService::MODE_GENERAL);
}

// --- Sonderfall Wasser (Z. 505-507) ---

// `M(I)=34` je Mitglied; unterhalb SU>8 kommt nie ein ZAUBERER dazu.
void TestEnemyGroupComposition::test_water_group_below_level_nine_is_all_robbers() {
    for (Int seed_value = 0; seed_value < 40; ++seed_value) {
        Ref<EnemyGroupComposition> composition = _compose(INDEX_PIRATE_SHIP, 6, 8, seed_value, WATER_SHALLOW, WATER_SHALLOW);
        assert_eq(composition->mode, EnemyGroupCompositionService::MODE_WATER);
        assert_eq(composition->count_of(INDEX_ROBBER), 6);
        assert_eq(composition->count_of(INDEX_WIZARD), 0);
    }
}

// Ab Stufe 9 wird JE MITGLIED gewuerfelt (25 %), nicht einmal fuer die ganze
// Gruppe -- eine Gruppe muss beide Arten gleichzeitig enthalten koennen.
void TestEnemyGroupComposition::test_water_group_mixes_wizard_per_member_from_level_nine() {
    bool found_mixed_within_one_group = false;
    bool found_any_wizard = false;
    for (Int seed_value = 0; seed_value < 120; ++seed_value) {
        Ref<EnemyGroupComposition> composition = _compose(INDEX_PIRATE_SHIP, 6, 9, seed_value, WATER_SHALLOW, WATER_SHALLOW);
        assert_eq(composition->size(), 6);
        assert_eq(
            composition->count_of(INDEX_ROBBER) + composition->count_of(INDEX_WIZARD), 6,
            "die Wassergruppe kennt nur die Indizes 34 und 36"_s);
        if (composition->count_of(INDEX_WIZARD) > 0) {
            found_any_wizard = true;
            if (composition->count_of(INDEX_ROBBER) > 0) {
                found_mixed_within_one_group = true;
            }
        }
    }
    assert_true(found_any_wizard, "ab Stufe 9 muss der ZAUBERER vorkommen"_s);
    assert_true(found_mixed_within_one_group, "RAEUBER und ZAUBERER muessen in DERSELBEN Gruppe vorkommen koennen (Wurf je Mitglied)"_s);
}

// Z. 506 `M$(34)="PIRAT"`, zurueckgesetzt in Z. 150/157 -- die Umbenennung
// gilt nur im Wasserkampf, nicht fuer einen erwanderten RAEUBER.
void TestEnemyGroupComposition::test_pirate_display_name_only_applies_in_water_mode() {
    Ref<EnemyGroupComposition> water = _compose(INDEX_PIRATE_SHIP, 3, 8, 1, WATER_SHALLOW, WATER_SHALLOW);
    assert_eq(EnemyGroupCompositionService::display_name_for(water, INDEX_ROBBER, "RAEUBER"_s), "PIRAT"_s);
    Ref<EnemyGroupComposition> land = _compose(INDEX_ROBBER, 3, 8, 1, GRASSLAND);
    assert_eq(EnemyGroupCompositionService::display_name_for(land, INDEX_ROBBER, "RAEUBER"_s), "RAEUBER"_s);
}

void TestEnemyGroupComposition::test_wizard_keeps_its_table_name_in_water_mode() {
    Ref<EnemyGroupComposition> water = _compose(INDEX_PIRATE_SHIP, 3, 12, 1, WATER_SHALLOW, WATER_SHALLOW);
    assert_eq(EnemyGroupCompositionService::display_name_for(water, INDEX_WIZARD, "ZAUBERER"_s), "ZAUBERER"_s);
}

// --- Regelfall (Z. 508-514) ---

// `J=INT(MZ/(1+RND))` liegt in `[INT(MZ/2), MZ]`: mindestens die Haelfte der
// Gruppe (aufgerundet) ist immer der Leittyp.
void TestEnemyGroupComposition::test_primary_type_holds_at_least_half_the_group() {
    for (Int seed_value = 0; seed_value < 120; ++seed_value) {
        Ref<EnemyGroupComposition> composition = _compose(INDEX_ZOMBIE, 8, 20, seed_value);
        assert_eq(composition->mode, EnemyGroupCompositionService::MODE_GENERAL);
        assert_eq(composition->size(), 8);
        assert_eq(composition->member_indices[0], INDEX_ZOMBIE, "Slot 0 ist immer der Leittyp (M(0)=K)"_s);
        assert_true(
            composition->count_of(INDEX_ZOMBIE) >= 4,
            "mindestens INT(MZ/2)+1 Mitglieder muessen der Leittyp sein (Seed %d)"_s % seed_value);
    }
}

// Die Mischung ist der Regelfall: `IFMZ-J=.THENRETURN` greift praktisch nur
// bei einem Einzelgegner.
void TestEnemyGroupComposition::test_groups_of_two_or_more_are_usually_mixed() {
    Int mixed = 0;
    for (Int seed_value = 0; seed_value < 120; ++seed_value) {
        if (_compose(INDEX_ZOMBIE, 4, 20, seed_value)->is_mixed()) {
            mixed += 1;
        }
    }
    assert_true(mixed > 114, "fast jede Gruppe ab zwei Mitgliedern ist gemischt, war %d von 120"_s % mixed);
}

void TestEnemyGroupComposition::test_single_enemy_group_is_never_mixed() {
    for (Int seed_value = 0; seed_value < 50; ++seed_value) {
        Ref<EnemyGroupComposition> composition = _compose(INDEX_ZOMBIE, 1, 20, seed_value);
        assert_eq(composition->size(), 1);
        assert_eq(composition->member_indices[0], INDEX_ZOMBIE);
        assert_eq(composition->primary_member_count, 1);
    }
}

// Z. 510 `PEEK(50596+Z)>SU`: kein Mitglied darf die Spielerstufe ueberschreiten.
void TestEnemyGroupComposition::test_filler_respects_minimum_level() {
    for (Int seed_value = 0; seed_value < 80; ++seed_value) {
        Ref<EnemyGroupComposition> composition = _compose(INDEX_ZOMBIE, 8, 3, seed_value);
        for (Int member_index : composition->member_indices) {
            if (member_index == INDEX_ZOMBIE) {
                continue;
            }
            Dictionary stats = CombatEnemyStats::get_stats_by_index(member_index);
            assert_true(
                to_int(stats["minimum_level"_s]) <= 3, "%s (Mindeststufe %d) darf auf Stufe 3 nicht beigemischt werden"_s
                                                           % array({stats["name"_s], to_int(stats["minimum_level"_s])}));
        }
    }
}

// Z. 510 `PEEK(50900+Z)<>PEEK(50900+K)`: Tiere und Monster mischen sich nie.
void TestEnemyGroupComposition::test_filler_matches_primary_category() {
    for (Int primary_index : array_of<Int>({INDEX_ZOMBIE, INDEX_WILD_HORSE})) {
        Int expected_category = to_int(CombatEnemyStats::get_stats_by_index(primary_index)["category"_s]);
        for (Int seed_value = 0; seed_value < 60; ++seed_value) {
            Ref<EnemyGroupComposition> composition = _compose(primary_index, 8, 20, seed_value);
            for (Int member_index : composition->member_indices) {
                Dictionary stats = CombatEnemyStats::get_stats_by_index(member_index);
                assert_eq(
                    to_int(stats["category"_s]), expected_category,
                    "%s darf nicht zu Leittyp %d gemischt werden"_s % array({stats["name"_s], primary_index}));
            }
        }
    }
}

// Ein Tier als Leittyp ist ein regulaerer Fall (Kartengegner werden ueber
// INT(38*RND) gezogen) -- die ganze Gruppe besteht dann aus Tieren.
void TestEnemyGroupComposition::test_animal_primary_produces_animal_only_group() {
    bool found_mixed = false;
    for (Int seed_value = 0; seed_value < 80; ++seed_value) {
        Ref<EnemyGroupComposition> composition = _compose(INDEX_WILD_HORSE, 6, 20, seed_value);
        for (Int member_index : composition->member_indices) {
            assert_eq(to_int(CombatEnemyStats::get_stats_by_index(member_index)["category"_s]), 0);
        }
        if (composition->is_mixed()) {
            found_mixed = true;
        }
    }
    assert_true(found_mixed, "auch Tiergruppen mischen sich untereinander"_s);
}

// Z. 511 `IFZ=2GOTO510`: das Piratenschiff kommt nie als Mitglied vor.
void TestEnemyGroupComposition::test_pirate_ship_is_never_a_group_member() {
    for (Int primary_index : array_of<Int>({INDEX_SEA_SERPENT, INDEX_ZOMBIE})) {
        for (Int seed_value = 0; seed_value < 80; ++seed_value) {
            Ref<EnemyGroupComposition> composition = _compose(primary_index, 8, 21, seed_value, GRASSLAND, WATER_SHALLOW);
            assert_eq(
                composition->count_of(EnemyGroupCompositionService::EXCLUDED_FILLER_INDEX), 0,
                "Index 2 (PIRATENSCHIFF) darf nie Gruppenmitglied sein (Leittyp %d)"_s % primary_index);
        }
    }
}

// Z. 513: ein beigemischter Nicht-Flieger muss die Bewegungsart des Leittyps
// treffen; Flieger sind immer erlaubt.
void TestEnemyGroupComposition::test_filler_movement_must_match_primary_or_be_a_flyer() {
    for (Int seed_value = 0; seed_value < 80; ++seed_value) {
        Ref<EnemyGroupComposition> composition = _compose(INDEX_SEA_SERPENT, 8, 21, seed_value, WATER_SHALLOW, WATER_SHALLOW);
        for (Int member_index : composition->member_indices) {
            Int movement = to_int(CombatEnemyStats::get_stats_by_index(member_index)["movement_type"_s]);
            assert_true(
                movement == WorldEnemyData::MovementType::SWIM || movement == WorldEnemyData::MovementType::FLY,
                "zu einem Wasser-Leittyp passen nur Schwimmer und Flieger, nicht Index %d"_s % member_index);
        }
    }
}

// Z. 512 `IFZ1=2THENZ1=1:IFPEEK(832)>2THENZ1=0`: ein fliegender Leittyp wird
// auf die Umgebung abgebildet -- Zelle (0,0) des Kampffeldes entscheidet.
void TestEnemyGroupComposition::test_flying_primary_takes_movement_class_from_first_field_cell() {
    bool land_only = true;
    for (Int seed_value = 0; seed_value < 80; ++seed_value) {
        Ref<EnemyGroupComposition> composition = _compose(INDEX_YOUNG_DRAGON, 8, 21, seed_value, GRASSLAND, GRASSLAND);
        for (Int member_index : composition->member_indices) {
            Int movement = to_int(CombatEnemyStats::get_stats_by_index(member_index)["movement_type"_s]);
            if (movement == WorldEnemyData::MovementType::SWIM) {
                land_only = false;
            }
        }
    }
    assert_true(land_only, "bei Landzelle (0,0) darf kein Schwimmer beigemischt werden"_s);
    bool swim_only = true;
    for (Int seed_value = 0; seed_value < 80; ++seed_value) {
        Ref<EnemyGroupComposition> composition = _compose(INDEX_YOUNG_DRAGON, 8, 21, seed_value, GRASSLAND, WATER_SHALLOW);
        for (Int member_index : composition->member_indices) {
            Int movement = to_int(CombatEnemyStats::get_stats_by_index(member_index)["movement_type"_s]);
            if (movement == WorldEnemyData::MovementType::WALK) {
                swim_only = false;
            }
        }
    }
    assert_true(swim_only, "bei Wasserzelle (0,0) darf kein Landgegner beigemischt werden"_s);
}

// --- Determinismus und Robustheit ---

void TestEnemyGroupComposition::test_same_seed_yields_same_composition() {
    Ref<EnemyGroupComposition> a = _compose(INDEX_ZOMBIE, 7, 15, 99);
    Ref<EnemyGroupComposition> b = _compose(INDEX_ZOMBIE, 7, 15, 99);
    assert_eq(a->member_indices, b->member_indices);
    assert_eq(a->mode, b->mode);
}

// Leittyp ohne Eintrag in der 38er-Tabelle (Dungeon-Monster, Debug-
// Platzhalter): keine Mischung, kein Absturz, aber ein gemeldeter Fehler.
void TestEnemyGroupComposition::test_unknown_primary_is_reported_and_stays_uniform() {
    Ref<EnemyGroupComposition> composition = _compose(-1, 5, 20, 1);
    assert_eq(composition->mode, EnemyGroupCompositionService::MODE_UNIFORM_UNKNOWN_PRIMARY);
    assert_eq(composition->size(), 5);
    assert_false(composition->is_mixed());
    assert_false(composition->errors.is_empty(), "unbekannter Leittyp muss gemeldet werden"_s);
}

void TestEnemyGroupComposition::test_missing_rng_is_reported_without_crash() {
    Ref<EnemyGroupComposition> composition = EnemyGroupCompositionService::compose(INDEX_ZOMBIE, 4, 20, GRASSLAND, GRASSLAND, nullptr);
    assert_eq(composition->size(), 4);
    assert_false(composition->errors.is_empty());
    assert_eq(EnemyGroupCompositionService::roll_group_size(20, nullptr), 1);
}

// Die Ablehnungsstichprobe darf nie ins Leere laufen: die Portsicherung setzt
// dann den Leittyp ein. Bei einem ueberstuften Leittyp (TROLL auf Stufe 1,
// Z. 508 prueft `K` nicht) gibt es genug Mindeststufe-1-Gegner, der Rueckfall
// darf also nicht greifen.
void TestEnemyGroupComposition::test_overleveled_primary_still_fills_without_fallback() {
    for (Int seed_value = 0; seed_value < 60; ++seed_value) {
        Ref<EnemyGroupComposition> composition = _compose(INDEX_TROLL, 6, 1, seed_value);
        assert_eq(composition->size(), 6);
        assert_eq(composition->fallback_member_count, 0, "Rueckfall darf hier nicht noetig sein"_s);
        assert_eq(composition->member_indices[0], INDEX_TROLL, "der Leittyp wird nicht gegen die Mindeststufe geprueft"_s);
    }
}

void TestEnemyGroupComposition::test_group_size_is_clamped_to_slot_limit() {
    Ref<EnemyGroupComposition> composition = _compose(INDEX_ZOMBIE, 9999, 20, 5);
    assert_eq(composition->size(), EnemyGroupCompositionService::MAX_GROUP_SLOTS);
}

static const ClassBinder<TestEnemyGroupComposition> binder_TestEnemyGroupComposition(
    "TestEnemyGroupComposition", "res://tests/test_enemy_group_composition.gd", [](ClassInfo& c) {
        c.test("test_group_size_is_max_index_plus_one", &TestEnemyGroupComposition::test_group_size_is_max_index_plus_one);
        c.test(
            "test_group_size_never_zero_and_within_slot_limit",
            &TestEnemyGroupComposition::test_group_size_never_zero_and_within_slot_limit);
        c.test(
            "test_group_size_maximum_is_eight_at_highest_level",
            &TestEnemyGroupComposition::test_group_size_maximum_is_eight_at_highest_level);
        c.test("test_group_size_to_original_mz_is_inverse", &TestEnemyGroupComposition::test_group_size_to_original_mz_is_inverse);
        c.test("test_bridge_trolls_stay_unmixed", &TestEnemyGroupComposition::test_bridge_trolls_stay_unmixed);
        c.test(
            "test_bridge_uniform_requires_both_terrain_and_troll",
            &TestEnemyGroupComposition::test_bridge_uniform_requires_both_terrain_and_troll);
        c.test(
            "test_water_group_below_level_nine_is_all_robbers",
            &TestEnemyGroupComposition::test_water_group_below_level_nine_is_all_robbers);
        c.test(
            "test_water_group_mixes_wizard_per_member_from_level_nine",
            &TestEnemyGroupComposition::test_water_group_mixes_wizard_per_member_from_level_nine);
        c.test(
            "test_pirate_display_name_only_applies_in_water_mode",
            &TestEnemyGroupComposition::test_pirate_display_name_only_applies_in_water_mode);
        c.test(
            "test_wizard_keeps_its_table_name_in_water_mode", &TestEnemyGroupComposition::test_wizard_keeps_its_table_name_in_water_mode);
        c.test(
            "test_primary_type_holds_at_least_half_the_group", &TestEnemyGroupComposition::test_primary_type_holds_at_least_half_the_group);
        c.test("test_groups_of_two_or_more_are_usually_mixed", &TestEnemyGroupComposition::test_groups_of_two_or_more_are_usually_mixed);
        c.test("test_single_enemy_group_is_never_mixed", &TestEnemyGroupComposition::test_single_enemy_group_is_never_mixed);
        c.test("test_filler_respects_minimum_level", &TestEnemyGroupComposition::test_filler_respects_minimum_level);
        c.test("test_filler_matches_primary_category", &TestEnemyGroupComposition::test_filler_matches_primary_category);
        c.test(
            "test_animal_primary_produces_animal_only_group", &TestEnemyGroupComposition::test_animal_primary_produces_animal_only_group);
        c.test("test_pirate_ship_is_never_a_group_member", &TestEnemyGroupComposition::test_pirate_ship_is_never_a_group_member);
        c.test(
            "test_filler_movement_must_match_primary_or_be_a_flyer",
            &TestEnemyGroupComposition::test_filler_movement_must_match_primary_or_be_a_flyer);
        c.test(
            "test_flying_primary_takes_movement_class_from_first_field_cell",
            &TestEnemyGroupComposition::test_flying_primary_takes_movement_class_from_first_field_cell);
        c.test("test_same_seed_yields_same_composition", &TestEnemyGroupComposition::test_same_seed_yields_same_composition);
        c.test(
            "test_unknown_primary_is_reported_and_stays_uniform",
            &TestEnemyGroupComposition::test_unknown_primary_is_reported_and_stays_uniform);
        c.test("test_missing_rng_is_reported_without_crash", &TestEnemyGroupComposition::test_missing_rng_is_reported_without_crash);
        c.test(
            "test_overleveled_primary_still_fills_without_fallback",
            &TestEnemyGroupComposition::test_overleveled_primary_still_fills_without_fallback);
        c.test("test_group_size_is_clamped_to_slot_limit", &TestEnemyGroupComposition::test_group_size_is_clamped_to_slot_limit);
    });

}  // namespace ddd
