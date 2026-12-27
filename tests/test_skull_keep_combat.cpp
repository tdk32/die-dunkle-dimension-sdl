// Uebersetzt aus tests/test_skull_keep_combat.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/locations/skull_keep_combat_service.h"
#include "game/locations/skull_keep_guardian.h"

namespace ddd {

// Prueft die Waechterkampf-Logik der Schaedelfeste gegen die in
// docs/skull_keep_analysis.md Abschnitt 3 zitierten BASIC-Zeilen
// (ddd.twnq.prg Z. 400-664). Reine Logiktests ohne Szene.
//
// Die Wuerfe laufen ueber einen geseedeten RandomNumberGenerator; wo eine
// Regel an einem bestimmten Wurf haengt, wird der Seed so lange gesucht,
// bis der gewuenschte Wurf faellt -- das haelt die Tests deterministisch,
// ohne die Formeln nachzubauen.
class TestSkullKeepCombat : public McpTestSuite {
    DDD_CLASS(TestSkullKeepCombat, McpTestSuite)
public:
    String suite_name() override;
    Ref<RandomNumberGenerator> _rng(Int seed_value);
    Ref<CharacterData> _character(Int attack = 20, Int weapon = 18);
    void test_phantom_and_golem_hit_points();
    void test_condition_scale_is_normalized_per_type();
    void test_odd_golem_points_are_not_rounded_down();
    void test_condition_lines_follow_the_original_thresholds();
    void test_attack_requires_weapon_index_eighteen();
    void test_ambush_only_rolls_on_corridor_tiles();
    void test_ambush_rate_is_about_one_in_twentyone();
    void test_group_size_stays_between_three_and_ten_and_spawns_on_corridor();
    void test_spawn_respects_the_corridor_only_rule();
    void test_guardians_shift_against_the_walking_direction();
    void test_dead_guardians_do_not_move();
    void test_guardian_at_ignores_the_dead();
    void test_every_attack_resolves_to_one_of_three_outcomes();
    void test_high_attack_never_misses();
    void test_damage_stays_within_the_original_range();
    void test_golems_are_parried_less_often_than_phantoms();
    void test_hit_points_never_fall_below_zero();
    void test_announcement_depends_on_the_type();
    Callable _open_field();
    Ref<CharacterData> _player(Int vitality = 100, Int defense = 10, Int armor = 0);
    void test_a_distant_guardian_steps_towards_the_player();
    void test_a_blocked_diagonal_falls_back_to_one_axis();
    void test_a_completely_blocked_guardian_stays_silent();
    void test_a_guardian_that_cannot_close_the_gap_disappears();
    void test_a_guardian_that_closes_the_gap_stays();
    void test_an_adjacent_guardian_attacks_instead_of_moving();
    void test_a_perfect_defense_parries_everything();
    void test_a_hit_reports_three_lines_and_costs_vitality();
    void test_monster_damage_stays_within_the_original_range();
    void test_magic_armor_takes_one_point_more_than_its_index();
    void test_a_lethal_hit_reports_the_killer();
    void test_victory_is_reported_one_turn_after_the_last_guardian_leaves();
    void test_dead_guardians_take_no_turn();
    void test_two_guardians_never_spawn_on_the_same_cell();
};

String TestSkullKeepCombat::suite_name() {
    return "skull_keep_combat"_s;
}

Ref<RandomNumberGenerator> TestSkullKeepCombat::_rng(Int seed_value) {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(seed_value);
    return rng;
}

Ref<CharacterData> TestSkullKeepCombat::_character(Int attack, Int weapon) {
    Ref<CharacterData> character = make<CharacterData>();
    character->character_name = "TESTHELD"_s;
    character->attack = attack;
    character->equipped_weapon_id = weapon;
    return character;
}

// --- Waechtertypen (Z. 420) ---

void TestSkullKeepCombat::test_phantom_and_golem_hit_points() {
    Ref<SkullKeepGuardian> phantom = SkullKeepGuardian::create(SkullKeepGuardian::Kind::PHANTOM, Vector2i::ZERO);
    Ref<SkullKeepGuardian> golem = SkullKeepGuardian::create(SkullKeepGuardian::Kind::GOLEM, Vector2i::ZERO);
    assert_eq(phantom->hit_points, 30);
    assert_eq(golem->hit_points, 60);
    assert_eq(phantom->display_name(), "PHANTOM"_s);
    assert_eq(golem->display_name(), "GOLEM"_s);
}

// Z. 646: beide Typen teilen sich dieselbe 0-30-Zustandsskala.
void TestSkullKeepCombat::test_condition_scale_is_normalized_per_type() {
    Ref<SkullKeepGuardian> phantom = SkullKeepGuardian::create(SkullKeepGuardian::Kind::PHANTOM, Vector2i::ZERO);
    Ref<SkullKeepGuardian> golem = SkullKeepGuardian::create(SkullKeepGuardian::Kind::GOLEM, Vector2i::ZERO);
    assert_eq(phantom->normalized_hit_points(), 30.0);
    assert_eq(golem->normalized_hit_points(), 30.0);
    golem->hit_points = 20;
    assert_eq(golem->normalized_hit_points(), 10.0);
}

// Nr. 319: `J=M(Z)/(1+MA)` teilt in Gleitkomma -- ungerade Golempunkte
// liegen eine halbe Stufe hoeher, und ein Punkt ist nicht tot.
void TestSkullKeepCombat::test_odd_golem_points_are_not_rounded_down() {
    Ref<SkullKeepGuardian> golem = SkullKeepGuardian::create(SkullKeepGuardian::Kind::GOLEM, Vector2i::ZERO);
    Dictionary expected = dict({{37, "LEICHT VERLETZT"_s}, {25, "VERWUNDET"_s}, {13, "SCHWER VERLETZT"_s}, {1, "FAST SCHON TOT"_s}});
    for (Variant hit_points : expected.keys()) {
        golem->hit_points = to_int(hit_points);
        assert_eq(
            SkullKeepCombatService::condition_line(golem), to_string(expected[hit_points]), "bei %d Trefferpunkten"_s % to_int(hit_points));
    }
}

void TestSkullKeepCombat::test_condition_lines_follow_the_original_thresholds() {
    Ref<SkullKeepGuardian> guardian = SkullKeepGuardian::create(SkullKeepGuardian::Kind::PHANTOM, Vector2i::ZERO);
    Dictionary expected = dict(
        {{30, "KAUM ANGEKRATZT"_s},
         {20, "LEICHT VERLETZT"_s},
         {15, "VERWUNDET"_s},
         {10, "SCHWER VERLETZT"_s},
         {3, "FAST SCHON TOT"_s},
         {0, "GETÖTET!"_s}});
    for (Variant hit_points : expected.keys()) {
        guardian->hit_points = to_int(hit_points);
        assert_eq(
            SkullKeepCombatService::condition_line(guardian), to_string(expected[hit_points]),
            "bei %d Trefferpunkten"_s % to_int(hit_points));
    }
}

// --- Waffenpflicht (Z. 600) ---

void TestSkullKeepCombat::test_attack_requires_weapon_index_eighteen() {
    assert_false(SkullKeepCombatService::can_attack(_character(20, 17)));
    assert_true(SkullKeepCombatService::can_attack(_character(20, 18)));
    assert_true(SkullKeepCombatService::can_attack(_character(20, 25)));
}

// --- Hinterhalt (Z. 102) ---

void TestSkullKeepCombat::test_ambush_only_rolls_on_corridor_tiles() {
    Ref<RandomNumberGenerator> rng = _rng(1);
    for (Int i = 0; i < 200; ++i) {
        assert_false(SkullKeepCombatService::should_ambush(10, rng), "Kachel 10 loest keinen Waechterkampf aus"_s);
    }
}

// G64 Z. 102 `FNR(21)` (Abweichung Nr. 173); die Referenzauflage wuerfelt
// mit 16. Der Nenner steht hier als Zahl, nicht als Konstante -- gegen
// AMBUSH_DENOMINATOR verglichen waere der Test auch bei einem stillen
// Rueckfall gruen.
void TestSkullKeepCombat::test_ambush_rate_is_about_one_in_twentyone() {
    Ref<RandomNumberGenerator> rng = _rng(4242);
    Int hits = 0;
    Int rounds = 21000;
    for (Int i = 0, i_end = rounds; i < i_end; ++i) {
        if (SkullKeepCombatService::should_ambush(11, rng)) {
            hits += 1;
        }
    }
    Int expected = rounds / 21;
    assert_true(hits > expected * 0.8 && hits < expected * 1.2, "erwartet ~%d von %d, gezaehlt %d"_s % array({expected, rounds, hits}));
}

// --- Gruppe (Z. 420-424) ---

void TestSkullKeepCombat::test_group_size_stays_between_three_and_ten_and_spawns_on_corridor() {
    Callable everywhere = lambda(this, [=, this](Vector2i _offset) mutable -> bool { return true; });
    for (Int seed_value = 0; seed_value < 20; ++seed_value) {
        TypedArray<Ref<SkullKeepGuardian>> guardians = SkullKeepCombatService::spawn_group(_rng(seed_value), everywhere);
        assert_true(guardians.size() >= 3 && guardians.size() <= 10, "Gruppengroesse %d"_s % guardians.size());
        Int kind = guardians[0]->kind;
        for (Ref<SkullKeepGuardian> guardian : guardians) {
            assert_eq(guardian->kind, kind, "eine Gruppe ist immer nur ein Typ"_s);
            assert_true(
                absi(guardian->offset.x) <= 4 && absi(guardian->offset.y) <= 4,
                "Startversatz %s liegt ausserhalb -4..+4"_s % guardian->offset);
        }
    }
}

// Z. 422 wuerfelt so lange neu, bis das Feld eine Gangkachel ist.
void TestSkullKeepCombat::test_spawn_respects_the_corridor_only_rule() {
    Callable only_left = lambda(this, [=, this](Vector2i offset) mutable -> bool { return offset.x < 0; });
    TypedArray<Ref<SkullKeepGuardian>> guardians = SkullKeepCombatService::spawn_group(_rng(7), only_left);
    assert_true(guardians.size() >= 3);
    for (Ref<SkullKeepGuardian> guardian : guardians) {
        assert_true(guardian->offset.x < 0, "Waechter ausserhalb der erlaubten Felder"_s);
    }
}

// --- Verschiebung statt Spielerbewegung (Z. 530-564) ---

void TestSkullKeepCombat::test_guardians_shift_against_the_walking_direction() {
    TypedArray<Ref<SkullKeepGuardian>> guardians = array_of<Ref<SkullKeepGuardian>>(
        {SkullKeepGuardian::create(SkullKeepGuardian::Kind::PHANTOM, Vector2i(2, 0)),
         SkullKeepGuardian::create(SkullKeepGuardian::Kind::PHANTOM, Vector2i(0, -3))});
    SkullKeepCombatService::shift_guardians(guardians, Vector2i::RIGHT);
    assert_eq(guardians[0]->offset, Vector2i(1, 0));
    assert_eq(guardians[1]->offset, Vector2i(-1, -3));
}

void TestSkullKeepCombat::test_dead_guardians_do_not_move() {
    TypedArray<Ref<SkullKeepGuardian>> guardians =
        array_of<Ref<SkullKeepGuardian>>({SkullKeepGuardian::create(SkullKeepGuardian::Kind::PHANTOM, Vector2i(1, 1))});
    guardians[0]->hit_points = 0;
    SkullKeepCombatService::shift_guardians(guardians, Vector2i::UP);
    assert_eq(guardians[0]->offset, Vector2i(1, 1));
}

void TestSkullKeepCombat::test_guardian_at_ignores_the_dead() {
    TypedArray<Ref<SkullKeepGuardian>> guardians =
        array_of<Ref<SkullKeepGuardian>>({SkullKeepGuardian::create(SkullKeepGuardian::Kind::GOLEM, Vector2i(0, -1))});
    assert_true(SkullKeepCombatService::guardian_at(guardians, Vector2i(0, -1)) != nullptr);
    guardians[0]->hit_points = 0;
    assert_true(SkullKeepCombatService::guardian_at(guardians, Vector2i(0, -1)) == nullptr);
    assert_eq(SkullKeepCombatService::living_count(guardians), 0);
}

// --- Trefferkette (Z. 622-655) ---

// Ein Angriff endet immer in genau einem der drei Ausgaenge.
void TestSkullKeepCombat::test_every_attack_resolves_to_one_of_three_outcomes() {
    Ref<RandomNumberGenerator> rng = _rng(99);
    Dictionary seen;
    for (Int i = 0; i < 400; ++i) {
        Ref<SkullKeepGuardian> guardian = SkullKeepGuardian::create(i % 2, Vector2i::ZERO);
        Dictionary result = SkullKeepCombatService::resolve_attack(guardian, _character(10), rng);
        seen.set(to_string(result["outcome"_s]), true);
        assert_true(array({"missed"_s, "parried"_s, "hit"_s}).has(to_string(result["outcome"_s])));
    }
    assert_true(seen.has("hit"_s), "Treffer muessen vorkommen"_s);
    assert_true(seen.has("missed"_s) || seen.has("parried"_s), "Fehlschlaege muessen vorkommen"_s);
}

// Z. 623: ein hoher Attackewert kann nur noch an der Parade scheitern.
void TestSkullKeepCombat::test_high_attack_never_misses() {
    Ref<RandomNumberGenerator> rng = _rng(5);
    for (Int i = 0; i < 300; ++i) {
        Ref<SkullKeepGuardian> guardian = SkullKeepGuardian::create(SkullKeepGuardian::Kind::PHANTOM, Vector2i::ZERO);
        Dictionary result = SkullKeepCombatService::resolve_attack(guardian, _character(20), rng);
        assert_true(to_string(result["outcome"_s]) != "missed"_s, "mit Attacke 20 kann K nie groesser sein"_s);
    }
}

// Z. 640: Schaden 10-16, bei K>1 um 2 (Phantom) bzw. 4 (Golem) reduziert.
void TestSkullKeepCombat::test_damage_stays_within_the_original_range() {
    Ref<RandomNumberGenerator> rng = _rng(31);
    for (Int i = 0; i < 400; ++i) {
        Ref<SkullKeepGuardian> guardian = SkullKeepGuardian::create(i % 2, Vector2i::ZERO);
        Int before = guardian->hit_points;
        Dictionary result = SkullKeepCombatService::resolve_attack(guardian, _character(20), rng);
        if (to_string(result["outcome"_s]) != "hit"_s) {
            continue;
        }
        Int damage = to_int(result["damage"_s]);
        assert_true(damage >= 6 && damage <= 16, "Schaden %d ausserhalb 6..16"_s % damage);
        assert_eq(guardian->hit_points, before - damage);
    }
}

// Z. 624: Golems werden leichter getroffen als Phantome (13/20 gegen 9/20).
void TestSkullKeepCombat::test_golems_are_parried_less_often_than_phantoms() {
    Dictionary parried;
    for (Int kind : array_of<Int>({SkullKeepGuardian::Kind::PHANTOM, SkullKeepGuardian::Kind::GOLEM})) {
        Ref<RandomNumberGenerator> rng = _rng(2024);
        Int count = 0;
        for (Int i = 0; i < 2000; ++i) {
            Ref<SkullKeepGuardian> guardian = SkullKeepGuardian::create(kind, Vector2i::ZERO);
            guardian->hit_points = 999;
            if (to_string(SkullKeepCombatService::resolve_attack(guardian, _character(20), rng)["outcome"_s]) == "parried"_s) {
                count += 1;
            }
        }
        parried.set(kind, count);
    }
    assert_true(
        parried[SkullKeepGuardian::Kind::GOLEM] < parried[SkullKeepGuardian::Kind::PHANTOM],
        "Golems muessen seltener parieren (%s)"_s % array({parried}));
}

void TestSkullKeepCombat::test_hit_points_never_fall_below_zero() {
    Ref<RandomNumberGenerator> rng = _rng(11);
    Ref<SkullKeepGuardian> guardian = SkullKeepGuardian::create(SkullKeepGuardian::Kind::PHANTOM, Vector2i::ZERO);
    guardian->hit_points = 3;
    for (Int i = 0; i < 20; ++i) {
        SkullKeepCombatService::resolve_attack(guardian, _character(20), rng);
    }
    assert_eq(guardian->hit_points, 0);
    assert_false(guardian->is_alive());
}

// Z. 412-416.
void TestSkullKeepCombat::test_announcement_depends_on_the_type() {
    assert_true(" "_s.join(PackedStringArray(SkullKeepCombatService::announcement_lines(SkullKeepGuardian::Kind::PHANTOM)))
                    .contains("PHANTOMEN"_s));
    assert_true(
        " "_s.join(PackedStringArray(SkullKeepCombatService::announcement_lines(SkullKeepGuardian::Kind::GOLEM))).contains("GOLEMS"_s));
}

// --- Gegenzug (Z. 1000-1236) ---
//
// Die zweite Haelfte des Kampfes: nach jeder Spieleraktion zieht jeder
// lebende Waechter einmal. Ohne sie verfolgen die Waechter nicht, greifen nie
// an, und der Spieler kann im Endgebiet nicht sterben.

// Ein Raster, auf dem jedes Feld frei ist -- der Regelfall im Gang.
Callable TestSkullKeepCombat::_open_field() {
    return lambda(this, [=, this](Vector2i offset) mutable -> bool { return offset != Vector2i::ZERO; });
}

Ref<CharacterData> TestSkullKeepCombat::_player(Int vitality, Int defense, Int armor) {
    Ref<CharacterData> character = _character();
    character->vitality = vitality;
    character->defense = defense;
    character->equipped_armor_id = armor;
    return character;
}

// Z. 1110: ein Waechter ausser Reichweite rueckt diagonal einen Schritt nach.
void TestSkullKeepCombat::test_a_distant_guardian_steps_towards_the_player() {
    TypedArray<Ref<SkullKeepGuardian>> guardians =
        array_of<Ref<SkullKeepGuardian>>({SkullKeepGuardian::create(SkullKeepGuardian::Kind::PHANTOM, Vector2i(3, -4))});
    Dictionary result = [&] {
        const TypedArray<Ref<SkullKeepGuardian>> part1 = guardians;
        const Ref<CharacterData> part2 = _player();
        const Ref<RandomNumberGenerator> part3 = _rng(1);
        const Callable part4 = _open_field();
        return SkullKeepCombatService::resolve_guardian_turn(part1, part2, part3, part4);
    }();
    assert_eq(guardians[0]->offset, Vector2i(2, -3));
    assert_contains(result["sound_event_ids"_s], SkullKeepCombatService::SOUND_MONSTER_STEPS);
    assert_eq(result["lines"_s].to<Array>().size(), 0, "ein Schritt sagt nichts"_s);
}

// Z. 1112/1114: ist das diagonale Feld belegt, weicht der Waechter auf die
// eine oder andere Achse aus, bevor die Ausweichroutine dran ist.
void TestSkullKeepCombat::test_a_blocked_diagonal_falls_back_to_one_axis() {
    TypedArray<Ref<SkullKeepGuardian>> guardians =
        array_of<Ref<SkullKeepGuardian>>({SkullKeepGuardian::create(SkullKeepGuardian::Kind::PHANTOM, Vector2i(3, 3))});
    Callable no_diagonal = lambda(this, [=, this](Vector2i offset) mutable -> bool { return offset != Vector2i(2, 2); });
    [&] {
        const TypedArray<Ref<SkullKeepGuardian>> part1 = guardians;
        const Ref<CharacterData> part2 = _player();
        const Ref<RandomNumberGenerator> part3 = _rng(1);
        const Callable part4 = no_diagonal;
        return SkullKeepCombatService::resolve_guardian_turn(part1, part2, part3, part4);
    }();
    assert_eq(guardians[0]->offset, Vector2i(3, 2), "erst die senkrechte Achse (Z. 1112)"_s);
}

// Z. 1116 -> 1300-1310: steht der Waechter voellig fest, bleibt er stehen --
// und dann ist er STUMM, weil Z. 1116 an Z. 1122 vorbeispringt.
void TestSkullKeepCombat::test_a_completely_blocked_guardian_stays_silent() {
    TypedArray<Ref<SkullKeepGuardian>> guardians =
        array_of<Ref<SkullKeepGuardian>>({SkullKeepGuardian::create(SkullKeepGuardian::Kind::PHANTOM, Vector2i(3, 3))});
    Callable wall = lambda(this, [=, this](Vector2i _offset) mutable -> bool { return false; });
    Dictionary result = [&] {
        const TypedArray<Ref<SkullKeepGuardian>> part1 = guardians;
        const Ref<CharacterData> part2 = _player();
        const Ref<RandomNumberGenerator> part3 = _rng(1);
        const Callable part4 = wall;
        return SkullKeepCombatService::resolve_guardian_turn(part1, part2, part3, part4);
    }();
    assert_eq(guardians[0]->offset, Vector2i(3, 3));
    assert_eq(result["sound_event_ids"_s].to<Array>().size(), 0);
}

// Z. 1130: wer weiter als vier Felder entfernt ist, verliert den Spieler und
// verschwindet. Das ist der einzige Weg aus dem Kampf ohne Tod.
void TestSkullKeepCombat::test_a_guardian_that_cannot_close_the_gap_disappears() {
    TypedArray<Ref<SkullKeepGuardian>> guardians =
        array_of<Ref<SkullKeepGuardian>>({SkullKeepGuardian::create(SkullKeepGuardian::Kind::PHANTOM, Vector2i(6, 0))});
    Callable wall = lambda(this, [=, this](Vector2i _offset) mutable -> bool { return false; });
    [&] {
        const TypedArray<Ref<SkullKeepGuardian>> part1 = guardians;
        const Ref<CharacterData> part2 = _player();
        const Ref<RandomNumberGenerator> part3 = _rng(1);
        const Callable part4 = wall;
        return SkullKeepCombatService::resolve_guardian_turn(part1, part2, part3, part4);
    }();
    assert_false(guardians[0]->is_alive(), "ausser Sicht heisst raus aus dem Kampf"_s);
}

// Ein Waechter, der noch aufschliessen kann, bleibt -- Z. 1130 prueft den
// NEUEN Versatz.
void TestSkullKeepCombat::test_a_guardian_that_closes_the_gap_stays() {
    TypedArray<Ref<SkullKeepGuardian>> guardians =
        array_of<Ref<SkullKeepGuardian>>({SkullKeepGuardian::create(SkullKeepGuardian::Kind::PHANTOM, Vector2i(5, 0))});
    [&] {
        const TypedArray<Ref<SkullKeepGuardian>> part1 = guardians;
        const Ref<CharacterData> part2 = _player();
        const Ref<RandomNumberGenerator> part3 = _rng(1);
        const Callable part4 = _open_field();
        return SkullKeepCombatService::resolve_guardian_turn(part1, part2, part3, part4);
    }();
    assert_eq(guardians[0]->offset, Vector2i(4, 0));
    assert_true(guardians[0]->is_alive());
}

// Z. 1100: wer neben dem Spieler steht, greift an, statt zu laufen -- und
// sein Angriff klingt immer, auch wenn er folgenlos bleibt (Z. 1204).
void TestSkullKeepCombat::test_an_adjacent_guardian_attacks_instead_of_moving() {
    TypedArray<Ref<SkullKeepGuardian>> guardians =
        array_of<Ref<SkullKeepGuardian>>({SkullKeepGuardian::create(SkullKeepGuardian::Kind::PHANTOM, Vector2i(1, 1))});
    Dictionary result = [&] {
        const TypedArray<Ref<SkullKeepGuardian>> part1 = guardians;
        const Ref<CharacterData> part2 = _player();
        const Ref<RandomNumberGenerator> part3 = _rng(3);
        const Callable part4 = _open_field();
        return SkullKeepCombatService::resolve_guardian_turn(part1, part2, part3, part4);
    }();
    assert_eq(guardians[0]->offset, Vector2i(1, 1), "er bleibt stehen"_s);
    assert_contains(result["sound_event_ids"_s], SkullKeepCombatService::SOUND_MONSTER_ATTACKS);
}

// Z. 1210: ein hoher Paradewert faengt jeden Angriff ab -- FNR(20) kann bei
// PA=20 nie groesser werden.
void TestSkullKeepCombat::test_a_perfect_defense_parries_everything() {
    Ref<RandomNumberGenerator> rng = _rng(5);
    Int parries = 0;
    for (Int i = 0; i < 200; ++i) {
        TypedArray<Ref<SkullKeepGuardian>> guardians =
            array_of<Ref<SkullKeepGuardian>>({SkullKeepGuardian::create(SkullKeepGuardian::Kind::GOLEM, Vector2i(1, 0))});
        Ref<CharacterData> character = _player(100, 20);
        Dictionary result = SkullKeepCombatService::resolve_guardian_turn(guardians, character, rng, _open_field());
        assert_eq(character->vitality, 100, "kein Treffer darf durchkommen"_s);
        if (result["lines"_s].to<Array>().has(SkullKeepCombatService::PLAYER_PARRIES_LINE)) {
            parries += 1;
        }
    }
    assert_true(parries > 0, "Paraden muessen vorkommen"_s);
}

// Z. 1220-1230: ein Treffer meldet drei Zeilen und nimmt Vitalitaet.
void TestSkullKeepCombat::test_a_hit_reports_three_lines_and_costs_vitality() {
    Ref<RandomNumberGenerator> rng = _rng(9);
    for (Int i = 0; i < 200; ++i) {
        TypedArray<Ref<SkullKeepGuardian>> guardians =
            array_of<Ref<SkullKeepGuardian>>({SkullKeepGuardian::create(SkullKeepGuardian::Kind::PHANTOM, Vector2i(0, 1))});
        Ref<CharacterData> character = _player(500, 0);
        Dictionary result = SkullKeepCombatService::resolve_guardian_turn(guardians, character, rng, _open_field());
        if (to_int(result["damage"_s]) <= 0) {
            continue;
        }
        Array lines = result["lines"_s].to<Array>();
        assert_eq(to_string(lines[0]), "PHANTOM HAT DICH"_s);
        assert_true(to_string(lines[1]) == "LEICHT"_s || to_string(lines[1]) == "SCHWER"_s);
        assert_eq(to_string(lines[2]), "GETROFFEN!"_s);
        assert_eq(character->vitality, 500 - to_int(result["damage"_s]));
        assert_contains(result["sound_event_ids"_s], SkullKeepCombatService::SOUND_MONSTER_HITS);
        return;
    }
    assert_true(false, "in 200 Zuegen muss ein Treffer fallen"_s);
}

// Z. 1224-1226 ohne Ruestung: 15-21 (Phantom) bzw. 19-26 (Golem).
//
// Nachgerechnet, nicht geschaetzt: `FNR(X)` ist `INT(X*RND)+1`, und
// `X=22/3.5=6.286` ergibt damit 1..7, `X=27/3.5=7.714` sogar 1..8 -- der
// Hoechstabzug liegt also je eins ueber dem, was der abgerundete Quotient
// vermuten laesst.
void TestSkullKeepCombat::test_monster_damage_stays_within_the_original_range() {
    Ref<RandomNumberGenerator> rng = _rng(17);
    for (Int i = 0; i < 500; ++i) {
        Int phantom = SkullKeepCombatService::monster_damage(SkullKeepGuardian::Kind::PHANTOM, 0, rng);
        assert_true(phantom >= 15 && phantom <= 21, "Phantomschaden %d"_s % phantom);
        Int golem = SkullKeepCombatService::monster_damage(SkullKeepGuardian::Kind::GOLEM, 0, rng);
        assert_true(golem >= 19 && golem <= 26, "Golemschaden %d"_s % golem);
    }
}

// Die MAG. RUESTUNG (Index 6) zieht einen Punkt EXTRA ab -- hier steht
// (RS=6) auf der Schadensseite, anders als beim Erzdaemon (Z. 318).
void TestSkullKeepCombat::test_magic_armor_takes_one_point_more_than_its_index() {
    Int plain = 0;
    Int magic = 0;
    for (Int seed_value = 0; seed_value < 200; ++seed_value) {
        magic += SkullKeepCombatService::monster_damage(SkullKeepGuardian::Kind::PHANTOM, 6, _rng(seed_value));
        plain += SkullKeepCombatService::monster_damage(SkullKeepGuardian::Kind::PHANTOM, 5, _rng(seed_value));
    }
    assert_eq(plain - magic, 400, "je Wurf zwei Punkte Unterschied: Index und Bonus"_s);
}

// Z. 1234: faellt die Vitalitaet auf 0, endet der Kampf toedlich -- und die
// Todesursache haengt am Typ (K=MA+1).
void TestSkullKeepCombat::test_a_lethal_hit_reports_the_killer() {
    Ref<RandomNumberGenerator> rng = _rng(23);
    for (Int i = 0; i < 200; ++i) {
        TypedArray<Ref<SkullKeepGuardian>> guardians =
            array_of<Ref<SkullKeepGuardian>>({SkullKeepGuardian::create(SkullKeepGuardian::Kind::GOLEM, Vector2i(1, 0))});
        Ref<CharacterData> character = _player(1, 0);
        Dictionary result = SkullKeepCombatService::resolve_guardian_turn(guardians, character, rng, _open_field());
        if (!truthy(result["player_killed"_s])) {
            continue;
        }
        assert_eq(character->vitality, 0);
        assert_eq(to_int(result["killer_kind"_s]), SkullKeepGuardian::Kind::GOLEM);
        assert_eq(SkullKeepCombatService::death_source_name(to_int(result["killer_kind"_s])), "EIN GOLEM"_s);
        return;
    }
    assert_true(false, "mit einem Trefferpunkt muss der Spieler fallen"_s);
}

// Z. 1000/1010: der Sieg faellt erst, wenn KEIN lebender Waechter mehr an die
// Reihe kommt. Ein Waechter, der in diesem Zug verschwindet, verhindert ihn
// noch -- ZZ steht da schon auf 0.
void TestSkullKeepCombat::test_victory_is_reported_one_turn_after_the_last_guardian_leaves() {
    TypedArray<Ref<SkullKeepGuardian>> guardians =
        array_of<Ref<SkullKeepGuardian>>({SkullKeepGuardian::create(SkullKeepGuardian::Kind::PHANTOM, Vector2i(6, 0))});
    Callable wall = lambda(this, [=, this](Vector2i _offset) mutable -> bool { return false; });
    Dictionary first = [&] {
        const TypedArray<Ref<SkullKeepGuardian>> part1 = guardians;
        const Ref<CharacterData> part2 = _player();
        const Ref<RandomNumberGenerator> part3 = _rng(1);
        const Callable part4 = wall;
        return SkullKeepCombatService::resolve_guardian_turn(part1, part2, part3, part4);
    }();
    assert_false(truthy(first["victory"_s]), "in diesem Zug lebte er noch"_s);
    Dictionary second = [&] {
        const TypedArray<Ref<SkullKeepGuardian>> part1 = guardians;
        const Ref<CharacterData> part2 = _player();
        const Ref<RandomNumberGenerator> part3 = _rng(1);
        const Callable part4 = wall;
        return SkullKeepCombatService::resolve_guardian_turn(part1, part2, part3, part4);
    }();
    assert_true(truthy(second["victory"_s]));
}

// Ein toter Waechter zieht nicht mehr.
void TestSkullKeepCombat::test_dead_guardians_take_no_turn() {
    TypedArray<Ref<SkullKeepGuardian>> guardians =
        array_of<Ref<SkullKeepGuardian>>({SkullKeepGuardian::create(SkullKeepGuardian::Kind::PHANTOM, Vector2i(1, 0))});
    guardians[0]->hit_points = 0;
    Ref<CharacterData> character = _player();
    Dictionary result = SkullKeepCombatService::resolve_guardian_turn(guardians, character, _rng(1), _open_field());
    assert_eq(character->vitality, 100);
    assert_true(truthy(result["victory"_s]));
}

// Nr. 395: Z. 422/424 -- der Vorgaenger steht schon als Kachel 40 im Puffer.
void TestSkullKeepCombat::test_two_guardians_never_spawn_on_the_same_cell() {
    for (Int seed_value = 0; seed_value < 40; ++seed_value) {
        Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
        rng->set_seed(seed_value);
        Dictionary seen;
        for (Ref<SkullKeepGuardian> guardian :
             SkullKeepCombatService::spawn_group(rng, lambda(this, [=, this](Vector2i _offset) mutable -> bool { return true; }))) {
            assert_false(seen.has(guardian->offset), "doppelt besetzt: %s"_s % guardian->offset);
            seen.set(guardian->offset, true);
        }
    }
}

static const ClassBinder<TestSkullKeepCombat> binder_TestSkullKeepCombat(
    "TestSkullKeepCombat", "res://tests/test_skull_keep_combat.gd", [](ClassInfo& c) {
        c.test("test_phantom_and_golem_hit_points", &TestSkullKeepCombat::test_phantom_and_golem_hit_points);
        c.test("test_condition_scale_is_normalized_per_type", &TestSkullKeepCombat::test_condition_scale_is_normalized_per_type);
        c.test("test_odd_golem_points_are_not_rounded_down", &TestSkullKeepCombat::test_odd_golem_points_are_not_rounded_down);
        c.test(
            "test_condition_lines_follow_the_original_thresholds",
            &TestSkullKeepCombat::test_condition_lines_follow_the_original_thresholds);
        c.test("test_attack_requires_weapon_index_eighteen", &TestSkullKeepCombat::test_attack_requires_weapon_index_eighteen);
        c.test("test_ambush_only_rolls_on_corridor_tiles", &TestSkullKeepCombat::test_ambush_only_rolls_on_corridor_tiles);
        c.test("test_ambush_rate_is_about_one_in_twentyone", &TestSkullKeepCombat::test_ambush_rate_is_about_one_in_twentyone);
        c.test(
            "test_group_size_stays_between_three_and_ten_and_spawns_on_corridor",
            &TestSkullKeepCombat::test_group_size_stays_between_three_and_ten_and_spawns_on_corridor);
        c.test("test_spawn_respects_the_corridor_only_rule", &TestSkullKeepCombat::test_spawn_respects_the_corridor_only_rule);
        c.test(
            "test_guardians_shift_against_the_walking_direction", &TestSkullKeepCombat::test_guardians_shift_against_the_walking_direction);
        c.test("test_dead_guardians_do_not_move", &TestSkullKeepCombat::test_dead_guardians_do_not_move);
        c.test("test_guardian_at_ignores_the_dead", &TestSkullKeepCombat::test_guardian_at_ignores_the_dead);
        c.test(
            "test_every_attack_resolves_to_one_of_three_outcomes",
            &TestSkullKeepCombat::test_every_attack_resolves_to_one_of_three_outcomes);
        c.test("test_high_attack_never_misses", &TestSkullKeepCombat::test_high_attack_never_misses);
        c.test("test_damage_stays_within_the_original_range", &TestSkullKeepCombat::test_damage_stays_within_the_original_range);
        c.test("test_golems_are_parried_less_often_than_phantoms", &TestSkullKeepCombat::test_golems_are_parried_less_often_than_phantoms);
        c.test("test_hit_points_never_fall_below_zero", &TestSkullKeepCombat::test_hit_points_never_fall_below_zero);
        c.test("test_announcement_depends_on_the_type", &TestSkullKeepCombat::test_announcement_depends_on_the_type);
        c.test("test_a_distant_guardian_steps_towards_the_player", &TestSkullKeepCombat::test_a_distant_guardian_steps_towards_the_player);
        c.test("test_a_blocked_diagonal_falls_back_to_one_axis", &TestSkullKeepCombat::test_a_blocked_diagonal_falls_back_to_one_axis);
        c.test("test_a_completely_blocked_guardian_stays_silent", &TestSkullKeepCombat::test_a_completely_blocked_guardian_stays_silent);
        c.test(
            "test_a_guardian_that_cannot_close_the_gap_disappears",
            &TestSkullKeepCombat::test_a_guardian_that_cannot_close_the_gap_disappears);
        c.test("test_a_guardian_that_closes_the_gap_stays", &TestSkullKeepCombat::test_a_guardian_that_closes_the_gap_stays);
        c.test(
            "test_an_adjacent_guardian_attacks_instead_of_moving",
            &TestSkullKeepCombat::test_an_adjacent_guardian_attacks_instead_of_moving);
        c.test("test_a_perfect_defense_parries_everything", &TestSkullKeepCombat::test_a_perfect_defense_parries_everything);
        c.test(
            "test_a_hit_reports_three_lines_and_costs_vitality", &TestSkullKeepCombat::test_a_hit_reports_three_lines_and_costs_vitality);
        c.test(
            "test_monster_damage_stays_within_the_original_range",
            &TestSkullKeepCombat::test_monster_damage_stays_within_the_original_range);
        c.test(
            "test_magic_armor_takes_one_point_more_than_its_index",
            &TestSkullKeepCombat::test_magic_armor_takes_one_point_more_than_its_index);
        c.test("test_a_lethal_hit_reports_the_killer", &TestSkullKeepCombat::test_a_lethal_hit_reports_the_killer);
        c.test(
            "test_victory_is_reported_one_turn_after_the_last_guardian_leaves",
            &TestSkullKeepCombat::test_victory_is_reported_one_turn_after_the_last_guardian_leaves);
        c.test("test_dead_guardians_take_no_turn", &TestSkullKeepCombat::test_dead_guardians_take_no_turn);
        c.test("test_two_guardians_never_spawn_on_the_same_cell", &TestSkullKeepCombat::test_two_guardians_never_spawn_on_the_same_cell);
    });

}  // namespace ddd
