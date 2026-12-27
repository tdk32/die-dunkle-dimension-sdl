// Uebersetzt aus tests/test_combat_ranged_attack.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/combat/combat_action.h"
#include "game/combat/combat_action_result.h"
#include "game/combat/combat_actor_state.h"
#include "game/combat/combat_ammunition_service.h"
#include "game/combat/combat_map_data.h"
#include "game/combat/combat_state.h"
#include "game/map/world_tile_types.h"
#include "game/world/world_encounter_data.h"

namespace ddd {

// Prueft den Fernkampf in CombatState (Aufgabenstufe 3, siehe
// docs/combat_ranged_analysis.md). Verwendet ein manuell gebautes,
// vollstaendig begehbares 11x11-Testfeld (analog zu
// tests/test_combat_line_of_sight.gd), unabhaengig von der Bruecken-
// Kartengeometrie (deren Fahrbahn den Feldrand nicht erreicht).
class TestCombatRangedAttack : public McpTestSuite {
    DDD_CLASS(TestCombatRangedAttack, McpTestSuite)
public:
    static constexpr Int KURZBOGEN = 12;
    static constexpr Int BLASROHR = 13;
    static constexpr Int MAGISCHE_AXT = 16;
    static constexpr Int ELBENBOGEN = 17;

    String suite_name() override;
    Ref<RandomNumberGenerator> _rng(Int seed_value);
    Ref<WorldEncounterData> _bridge_encounter(Int enemy_count = 1);
    Ref<CombatMapData> _open_map();
    Ref<CharacterData> _character(Int weapon_id, Int attack = 20, Int strength = 10);
    Ref<CombatState> _combat(Int weapon_id, Int seed_value = 1, Int enemy_count = 1);
    Ref<CombatAction> _ranged_action(Ref<CombatState> combat, Vector2i direction = Vector2i::RIGHT);
    bool _messages_contain(TypedArray<String> messages, String keyword);
    void test_ranged_attack_hits_enemy_in_line_and_deals_damage();
    void test_ranged_attack_into_empty_line_misses();
    void test_shot_consumes_load_state();
    void test_second_shot_forces_reload_instead_of_firing();
    void test_full_fire_reload_cycle_over_three_turns();
    void test_magic_axe_never_requires_reload();
    void test_blowgun_deals_minimum_damage_and_poisons_on_survival();
    void test_blowgun_does_not_poison_when_kill_occurs();
    void test_blowgun_poisons_only_when_it_hits();
    void test_elven_bow_pierces_terrain_obstacle_other_weapons_are_blocked_by();
    void test_normal_bow_is_blocked_by_terrain_obstacle();
    void test_ranged_kill_credits_experience_like_melee();
    void test_ranged_attack_consumed_action_advances_round_like_melee();
    void test_the_magic_axe_flies_back_to_the_thrower();
    void test_a_missed_axe_returns_from_the_edge();
    void test_the_axe_stays_away_after_the_last_enemy();
};

String TestCombatRangedAttack::suite_name() {
    return "combat_ranged_attack"_s;
}

Ref<RandomNumberGenerator> TestCombatRangedAttack::_rng(Int seed_value) {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(seed_value);
    return rng;
}

Ref<WorldEncounterData> TestCombatRangedAttack::_bridge_encounter(Int enemy_count) {
    Ref<WorldEncounterData> encounter = make<WorldEncounterData>("ranged_test"_s);
    encounter->enemy_name = "Brueckentrolle"_s;
    encounter->enemy_count = enemy_count;
    encounter->terrain_id = WorldTileTypes::Id::TERRAIN_BRIDGE;
    encounter->world_position = Vector2i(70, 70);
    encounter->player_level = 1;
    encounter->travel_mode = WorldTileTypes::TravelMode::FOOT;
    return encounter;
}

Ref<CombatMapData> TestCombatRangedAttack::_open_map() {
    Ref<CombatMapData> map_data = make<CombatMapData>();
    TypedArray<PackedInt32Array> tiles;
    for (Int _y = 0, y_end = map_data->height; _y < y_end; ++_y) {
        PackedInt32Array row;
        for (Int _x = 0, x_end = map_data->width; _x < x_end; ++_x) {
            // Tile 3 (Grasland-Grundflaeche) statt 5: Tile 5 ist zwar begehbar,
            // stoppt im Original aber jede Spieler-Geschossbahn (Z. 117, siehe
            // docs/combat_message_flow_analysis.md Abschnitt 11) und taugt daher
            // nicht als "freies Testfeld". Die echten Kampfkartenvorlagen nutzen
            // ohnehin 3/4/7 als Grundflaeche, nie 5 (CombatMapLoader._*_FILL).
            row.append(3);
        }
        tiles.append(row);
    }
    map_data->tiles = tiles;
    map_data->map_variant_id = "test_open_field"_s;
    map_data->source_type = "fixed_template"_s;
    map_data->player_spawn_candidates = array_of<Vector2i>({Vector2i(5, 5)});
    map_data->enemy_spawn_candidates = array_of<Vector2i>({Vector2i(5, 5)});
    return map_data;
}

Ref<CharacterData> TestCombatRangedAttack::_character(Int weapon_id, Int attack, Int strength) {
    Ref<CharacterData> character = make<CharacterData>();
    character->character_name = "TESTHELD"_s;
    character->level = 1;
    character->experience = 0;
    character->attack = attack;
    character->defense = 10;
    character->strength = strength;
    character->vitality = 99;
    character->vitality_max = 99;
    character->equipped_weapon_id = weapon_id;
    return character;
}

Ref<CombatState> TestCombatRangedAttack::_combat(Int weapon_id, Int seed_value, Int enemy_count) {
    Ref<CombatState> combat = make<CombatState>();
    [&] {
        const Ref<WorldEncounterData> part1 = _bridge_encounter(enemy_count);
        const Ref<RandomNumberGenerator> part2 = _rng(seed_value);
        return combat->initialize_from_encounter(part1, part2);
    }();
    assert_true(combat->is_ready(), "Kampf muss erfolgreich initialisiert sein"_s);
    combat->map_data = _open_map();
    combat->character = _character(weapon_id);
    combat->player_actor->position = Vector2i(5, 5);
    for (Int i = 0, i_end = combat->enemy_actors.size(); i < i_end; ++i) {
        combat->enemy_actors[i]->position = Vector2i(-1, -1);
        // Parade deterministisch ausgeschlossen (Analyse Abschnitt 6: Parade
        // ist unabhaengig vom Fernkampf identisch zum Nahkampf, hier nicht
        // Gegenstand dieser Tests -- bereits durch bestehende Nahkampf-Tests
        // geprueft).
        combat->enemy_actors[i]->metadata.set("parry_stat"_s, 0);
    }
    return combat;
}

Ref<CombatAction> TestCombatRangedAttack::_ranged_action(Ref<CombatState> combat, Vector2i direction) {
    Ref<CombatAction> action = make<CombatAction>();
    action->actor_instance_id = combat->player_actor->actor_instance_id;
    action->action_type = CombatAction::Type::RANGED_ATTACK;
    action->direction = direction;
    action->source_position = combat->player_actor->position;
    action->target_position = combat->player_actor->position + direction;
    return action;
}

bool TestCombatRangedAttack::_messages_contain(TypedArray<String> messages, String keyword) {
    for (String message : messages) {
        if (message.contains(keyword)) {
            return true;
        }
    }
    return false;
}

// --- Grundlegender Treffer ---

void TestCombatRangedAttack::test_ranged_attack_hits_enemy_in_line_and_deals_damage() {
    Ref<CombatState> combat = _combat(KURZBOGEN, 1);
    combat->enemy_actors[0]->position = Vector2i(8, 5);
    combat->enemy_actors[0]->current_vitality = 50;
    combat->enemy_actors[0]->vitality_max = 50;
    Ref<CombatActionResult> result = combat->apply_player_action(_ranged_action(combat));
    assert_true(result->valid);
    assert_true(result->action_consumed);
    assert_eq(result->target_actor_id, "enemy_0"_s);
    assert_eq(combat->enemy_actors.size(), 1, "50 Vitalitaet darf durch einen Bogenschuss nicht sterben"_s);
    assert_true(combat->enemy_actors[0]->current_vitality < 50, "Schuss muss Schaden verursachen"_s);
}

void TestCombatRangedAttack::test_ranged_attack_into_empty_line_misses() {
    Ref<CombatState> combat = _combat(KURZBOGEN, 1);
    // kein Gegner in der Schusslinie (siehe _combat()).
    Ref<CombatActionResult> result = combat->apply_player_action(_ranged_action(combat));
    assert_true(result->valid);
    assert_true(_messages_contain(result->messages, "DANEBEN"_s));
}

// --- Ladezustand / Nachladen (Analyse Abschnitt 4.1) ---

// consume_shot() setzt den Ladezustand waehrend der Aktion auf EMPTY (Z. 110),
// apply_player_action() ruft aber im selben Aufruf bereits den Zugabschluss
// (_end_player_turn() -> CombatAmmunitionService.advance_turn(), Z. 153) auf
// -- der von aussen beobachtbare Zustand NACH einem vollstaendigen Zug ist
// deshalb bereits RELOADING (1), nicht mehr EMPTY (Analyse Abschnitt 4.1,
// Zustandsuebergangstabelle: "LD nachher: 0 (Z. 110), danach 1 (Z. 153)").
void TestCombatRangedAttack::test_shot_consumes_load_state() {
    Ref<CombatState> combat = _combat(KURZBOGEN, 1);
    combat->enemy_actors[0]->position = Vector2i(9, 9);  // ausserhalb der Schusslinie -> Fehlschuss, aber Munition wird trotzdem verbraucht
    assert_eq(combat->player_actor->ranged_load_state, CombatAmmunitionService::LOADED);
    combat->apply_player_action(_ranged_action(combat));
    assert_eq(
        combat->player_actor->ranged_load_state, CombatAmmunitionService::RELOADING,
        "ein Schuss verbraucht den Ladezustand, auch bei Fehlschuss -- nach dem vollstaendigen Zug bereits um 1 vorgerueckt"_s);
}

void TestCombatRangedAttack::test_second_shot_forces_reload_instead_of_firing() {
    Ref<CombatState> combat = _combat(KURZBOGEN, 1, 2);
    combat->enemy_actors[0]->position = Vector2i(8, 5);
    combat->enemy_actors[0]->current_vitality = 999;
    combat->enemy_actors[0]->vitality_max = 999;
    combat->enemy_actors[1]->position = Vector2i(-5, -5);
    combat->apply_player_action(_ranged_action(combat));  // Zug 1: Schuss
    Int vitality_after_first_shot = combat->enemy_actors[0]->current_vitality;
    Ref<CombatActionResult> result = combat->apply_player_action(_ranged_action(combat));  // Zug 2: muss Zwangsnachladen sein
    assert_true(_messages_contain(result->messages, "LADEN"_s));
    assert_eq(combat->enemy_actors[0]->current_vitality, vitality_after_first_shot, "kein Schaden waehrend des Zwangsnachladens"_s);
}

void TestCombatRangedAttack::test_full_fire_reload_cycle_over_three_turns() {
    Ref<CombatState> combat = _combat(KURZBOGEN, 1, 2);
    combat->enemy_actors[0]->position = Vector2i(8, 5);
    combat->enemy_actors[0]->current_vitality = 999;
    combat->enemy_actors[0]->vitality_max = 999;
    combat->enemy_actors[1]->position = Vector2i(-5, -5);
    combat->apply_player_action(_ranged_action(combat));  // Zug 1: Schuss (LD 2->0)
    Int vitality_after_shot = combat->enemy_actors[0]->current_vitality;
    combat->apply_player_action(_ranged_action(combat));  // Zug 2: Zwangsnachladen (LD 1->2 am Zugende)
    assert_eq(combat->enemy_actors[0]->current_vitality, vitality_after_shot, "kein Schaden im Nachladezug"_s);
    Ref<CombatActionResult> result = combat->apply_player_action(_ranged_action(combat));  // Zug 3: wieder Schuss moeglich
    assert_false(_messages_contain(result->messages, "LADEN"_s), "Zug 3 muss wieder ein echter Schuss sein"_s);
    assert_true(combat->enemy_actors[0]->current_vitality < vitality_after_shot, "Zug 3 muss erneut Schaden verursachen"_s);
}

// Analyse Abschnitt 2/4.1: Magische Axt ist von der Nachladepflicht
// ausgenommen -- feuert jeden Zug.
void TestCombatRangedAttack::test_magic_axe_never_requires_reload() {
    Ref<CombatState> combat = _combat(MAGISCHE_AXT, 1, 2);
    combat->enemy_actors[0]->position = Vector2i(8, 5);
    combat->enemy_actors[0]->current_vitality = 999;
    combat->enemy_actors[0]->vitality_max = 999;
    combat->enemy_actors[1]->position = Vector2i(-5, -5);
    for (Int _i = 0; _i < 4; ++_i) {
        Ref<CombatActionResult> result = combat->apply_player_action(_ranged_action(combat));
        assert_false(_messages_contain(result->messages, "LADEN"_s), "Magische Axt darf nie Nachladen erfordern"_s);
    }
}

// --- BLASROHR-Sonderregel (Analyse Abschnitt 6.1) ---

void TestCombatRangedAttack::test_blowgun_deals_minimum_damage_and_poisons_on_survival() {
    Ref<CombatState> combat = _combat(BLASROHR, 1);
    combat->enemy_actors[0]->position = Vector2i(8, 5);
    combat->enemy_actors[0]->current_vitality = 50;
    combat->enemy_actors[0]->vitality_max = 50;
    combat->enemy_actors[0]->metadata.set("armor"_s, 0);
    Ref<CombatActionResult> result = combat->apply_player_action(_ranged_action(combat));
    // Aufgabenstufe 3 (siehe docs/combat_magic_analysis.md Abschnitt 8):
    // der frisch vergiftete Gegner erhaelt in DEMSELBEN Kampfzyklus bereits
    // seinen eigenen Gift-Tick (Z. 159-161, vor dem Nahkampf-/Bewegungsschritt)
    // -- 1 Punkt Schusschaden + 1 Punkt sofortiger Gift-Tick (Faktor 1) = 48.
    assert_false(combat->enemy_actors.is_empty(), "50 Vitalitaet darf durch Mindestschaden + einen Gift-Tick nicht sterben"_s);
    assert_eq(combat->enemy_actors[0]->current_vitality, 48, "1 Punkt Blasrohr-Schaden + 1 Punkt sofortiger Gift-Tick (Faktor 1)"_s);
    assert_eq(combat->enemy_actors[0]->poison_factor, 1, "zusaetzliche Vergiftung bei Ueberleben"_s);
    assert_true(_messages_contain(result->messages, "VERGIFTET"_s));
}

void TestCombatRangedAttack::test_blowgun_does_not_poison_when_kill_occurs() {
    Ref<CombatState> combat = _combat(BLASROHR, 1);
    combat->enemy_actors[0]->position = Vector2i(8, 5);
    combat->enemy_actors[0]->current_vitality = 0;  // jeder Treffer toetet (Nr. 432)
    combat->enemy_actors[0]->vitality_max = 50;
    combat->enemy_actors[0]->metadata.set("armor"_s, 0);
    Ref<CombatActionResult> result = combat->apply_player_action(_ranged_action(combat));
    assert_true(combat->enemy_actors.is_empty(), "1 Punkt Mindestschaden muss einen Gegner mit 0 Vitalitaet toeten"_s);
    assert_true(_messages_contain(result->messages, "GETÖTET"_s));
    assert_false(_messages_contain(result->messages, "VERGIFTET"_s), "kein Vergiftungseffekt beim Toetungstreffer"_s);
}

// Nr. 451: Z. 126/131 springen vor Z. 145 ab -- wer nicht trifft, vergiftet nicht.
void TestCombatRangedAttack::test_blowgun_poisons_only_when_it_hits() {
    Dictionary seen;
    for (Int seed_value = 0; seed_value < 60; ++seed_value) {
        Ref<CombatState> combat = _combat(BLASROHR, seed_value);
        combat->character->attack = 12;
        combat->enemy_actors[0]->position = Vector2i(8, 5);
        combat->enemy_actors[0]->current_vitality = 50;
        combat->enemy_actors[0]->vitality_max = 50;
        combat->enemy_actors[0]->metadata.set("parry_stat"_s, 10);
        Ref<CombatActionResult> result = combat->apply_player_action(_ranged_action(combat));
        for (String word : array_of<String>({"VERFEHLT!"_s, "HAT PARIERT."_s})) {
            if (_messages_contain(result->messages, word)) {
                seen.set(word, true);
                assert_false(_messages_contain(result->messages, "VERGIFTET"_s), "%s"_s % array({result->messages}));
            }
        }
    }
    assert_eq(seen.size(), 2, "beide Faelle muessen vorkommen"_s);
}

// --- ELBENBOGEN-Sichtlinien-Sonderregel (Analyse Abschnitt 5) ---

void TestCombatRangedAttack::test_elven_bow_pierces_terrain_obstacle_other_weapons_are_blocked_by() {
    Ref<CombatState> combat = _combat(ELBENBOGEN, 1);
    combat->map_data->tiles[5].set(7, WorldTileTypes::Id::TERRAIN_WATER_DEEP);
    combat->enemy_actors[0]->position = Vector2i(9, 5);
    combat->enemy_actors[0]->current_vitality = 50;
    combat->enemy_actors[0]->vitality_max = 50;
    Ref<CombatActionResult> result = combat->apply_player_action(_ranged_action(combat));
    assert_false(_messages_contain(result->messages, "DANEBEN"_s), "Elbenbogen muss das Hindernis durchdringen"_s);
}

// Hindernis ist Tile 24 (Kampfdekoration) -- eines der vier Zeichen, die die
// Spielerbahn im Original tatsaechlich stoppen (Z. 117: 5/24/25/>69). Wasser
// gehoert ausdruecklich NICHT dazu, siehe
// tests/test_combat_line_of_sight.gd::test_water_does_not_block_the_line().
void TestCombatRangedAttack::test_normal_bow_is_blocked_by_terrain_obstacle() {
    Ref<CombatState> combat = _combat(KURZBOGEN, 1);
    combat->map_data->tiles[5].set(7, 24);
    combat->enemy_actors[0]->position = Vector2i(9, 5);
    Ref<CombatActionResult> result = combat->apply_player_action(_ranged_action(combat));
    assert_true(_messages_contain(result->messages, "DANEBEN"_s));
}

// --- Regression: Erfahrung/Kampfausgang identisch zu Nahkampf ---

void TestCombatRangedAttack::test_ranged_kill_credits_experience_like_melee() {
    Ref<CombatState> combat = _combat(KURZBOGEN, 1);
    combat->enemy_actors[0]->position = Vector2i(8, 5);
    combat->enemy_actors[0]->current_vitality = 0;  // jeder Treffer toetet (Nr. 432)
    combat->apply_player_action(_ranged_action(combat));
    assert_true(combat->enemy_actors.is_empty());
    assert_eq(combat->defeated_enemy_ids.size(), 1);
    assert_true(combat->total_experience_awarded > 0);
}

void TestCombatRangedAttack::test_ranged_attack_consumed_action_advances_round_like_melee() {
    Ref<CombatState> combat = _combat(KURZBOGEN, 1);
    combat->enemy_actors[0]->position = Vector2i(9, 9);  // ausserhalb der Schusslinie
    Int round_before = combat->round_number;
    combat->apply_player_action(_ranged_action(combat));
    assert_eq(combat->round_number, round_before + 1);
    assert_eq(combat->phase, CombatState::Phase::PLAYER_TURN);
}

// Nr. 518: Z. 281-283 holen NUR die MAGISCHE AXT Feld fuer Feld zurueck,
// bis auf das Feld des Werfers.
void TestCombatRangedAttack::test_the_magic_axe_flies_back_to_the_thrower() {
    Ref<CombatState> combat = _combat(MAGISCHE_AXT);
    combat->enemy_actors[0]->position = Vector2i(8, 5);
    combat->enemy_actors[0]->current_vitality = 500;
    Ref<CombatActionResult> result = combat->apply_player_action(_ranged_action(combat));
    assert_eq(result->projectile_path, array_of<Vector2i>({Vector2i(6, 5), Vector2i(7, 5)}));
    assert_eq(result->projectile_return_path, array_of<Vector2i>({Vector2i(7, 5), Vector2i(6, 5), Vector2i(5, 5)}));
    Ref<CombatState> bow = _combat(ELBENBOGEN);
    bow->enemy_actors[0]->position = Vector2i(8, 5);
    bow->enemy_actors[0]->current_vitality = 500;
    assert_true(bow->apply_player_action(_ranged_action(bow))->projectile_return_path.is_empty());
}

// Fliegt sie aus dem Feld, steht `H` schon draussen: der Rueckweg beginnt
// noch einmal auf dem Randfeld.
void TestCombatRangedAttack::test_a_missed_axe_returns_from_the_edge() {
    Ref<CombatState> combat = _combat(MAGISCHE_AXT);
    combat->player_actor->position = Vector2i(8, 5);
    Ref<CombatActionResult> result = combat->apply_player_action(_ranged_action(combat));
    assert_eq(result->projectile_return_path, array_of<Vector2i>({Vector2i(10, 5), Vector2i(9, 5), Vector2i(8, 5)}));
}

// Z. 148 `IFJ=99GOTO4`: mit dem letzten Gegner endet der Kampf sofort.
void TestCombatRangedAttack::test_the_axe_stays_away_after_the_last_enemy() {
    Ref<CombatState> combat = _combat(MAGISCHE_AXT);
    combat->enemy_actors[0]->position = Vector2i(7, 5);
    combat->enemy_actors[0]->current_vitality = 1;
    Ref<CombatActionResult> result = combat->apply_player_action(_ranged_action(combat));
    assert_true(combat->enemy_actors.is_empty(), "Vorbedingung: der Gegner faellt"_s);
    assert_true(result->projectile_return_path.is_empty());
}

static const ClassBinder<TestCombatRangedAttack> binder_TestCombatRangedAttack(
    "TestCombatRangedAttack", "res://tests/test_combat_ranged_attack.gd", [](ClassInfo& c) {
        c.test(
            "test_ranged_attack_hits_enemy_in_line_and_deals_damage",
            &TestCombatRangedAttack::test_ranged_attack_hits_enemy_in_line_and_deals_damage);
        c.test("test_ranged_attack_into_empty_line_misses", &TestCombatRangedAttack::test_ranged_attack_into_empty_line_misses);
        c.test("test_shot_consumes_load_state", &TestCombatRangedAttack::test_shot_consumes_load_state);
        c.test(
            "test_second_shot_forces_reload_instead_of_firing", &TestCombatRangedAttack::test_second_shot_forces_reload_instead_of_firing);
        c.test("test_full_fire_reload_cycle_over_three_turns", &TestCombatRangedAttack::test_full_fire_reload_cycle_over_three_turns);
        c.test("test_magic_axe_never_requires_reload", &TestCombatRangedAttack::test_magic_axe_never_requires_reload);
        c.test(
            "test_blowgun_deals_minimum_damage_and_poisons_on_survival",
            &TestCombatRangedAttack::test_blowgun_deals_minimum_damage_and_poisons_on_survival);
        c.test("test_blowgun_does_not_poison_when_kill_occurs", &TestCombatRangedAttack::test_blowgun_does_not_poison_when_kill_occurs);
        c.test("test_blowgun_poisons_only_when_it_hits", &TestCombatRangedAttack::test_blowgun_poisons_only_when_it_hits);
        c.test(
            "test_elven_bow_pierces_terrain_obstacle_other_weapons_are_blocked_by",
            &TestCombatRangedAttack::test_elven_bow_pierces_terrain_obstacle_other_weapons_are_blocked_by);
        c.test("test_normal_bow_is_blocked_by_terrain_obstacle", &TestCombatRangedAttack::test_normal_bow_is_blocked_by_terrain_obstacle);
        c.test("test_ranged_kill_credits_experience_like_melee", &TestCombatRangedAttack::test_ranged_kill_credits_experience_like_melee);
        c.test(
            "test_ranged_attack_consumed_action_advances_round_like_melee",
            &TestCombatRangedAttack::test_ranged_attack_consumed_action_advances_round_like_melee);
        c.test("test_the_magic_axe_flies_back_to_the_thrower", &TestCombatRangedAttack::test_the_magic_axe_flies_back_to_the_thrower);
        c.test("test_a_missed_axe_returns_from_the_edge", &TestCombatRangedAttack::test_a_missed_axe_returns_from_the_edge);
        c.test("test_the_axe_stays_away_after_the_last_enemy", &TestCombatRangedAttack::test_the_axe_stays_away_after_the_last_enemy);
    });

}  // namespace ddd
