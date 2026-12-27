// Uebersetzt aus tests/test_combat_magic.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/combat/combat_action.h"
#include "game/combat/combat_action_result.h"
#include "game/combat/combat_actor_state.h"
#include "game/combat/combat_map_data.h"
#include "game/combat/combat_state.h"
#include "game/combat/combat_status_effect_service.h"
#include "game/map/world_tile_types.h"
#include "game/world/world_encounter_data.h"

namespace ddd {

// Prueft die Zauberintegration in CombatState (Aufgabenstufe 3, siehe
// docs/combat_magic_analysis.md). Verwendet dasselbe manuell gebaute,
// vollstaendig begehbare 11x11-Testfeld wie tests/test_combat_ranged_attack.gd.
class TestCombatMagic : public McpTestSuite {
    DDD_CLASS(TestCombatMagic, McpTestSuite)
public:
    static constexpr Int DONNERKEIL = 9;
    static constexpr Int GIFT_UND_GALLE = 10;
    static constexpr Int FEUERBALL = 11;
    static constexpr Int FLAMMENSPUR = 12;
    static constexpr Int FURCHTFLUCH = 13;
    static constexpr Int ZEIT_GEFRIER = 14;
    static constexpr Int TODESBLITZ = 15;
    static constexpr Int MAG_BOMBE = 16;
    static constexpr Int GIFT_NEUTRAL = 2;
    static constexpr Int SCHUTZSCHILD = 3;
    static constexpr Int WUNDERHEILUNG = 4;
    static constexpr Int LICHTSCHILD = 6;
    static constexpr Int GEWANDTHEIT = 7;
    static constexpr Int TOTENBANN = 8;
    static constexpr Int MAG_LICHT = 1;

    String suite_name() override;
    Ref<RandomNumberGenerator> _rng(Int seed_value);
    Ref<WorldEncounterData> _bridge_encounter(Int enemy_count = 1);
    Ref<CombatMapData> _open_map();
    Ref<CharacterData> _character(TypedArray<Int> spell_ids, Int charisma = 20, Int astral = 100, Int astral_max = 100);
    void _grant_all_ingredients(Ref<CharacterData> character);
    Ref<CombatState> _combat(TypedArray<Int> spell_ids, Int seed_value = 1, Int enemy_count = 1, Int charisma = 20);
    Ref<CombatAction> _cast_action(Ref<CombatState> combat, Int spell_id, Vector2i direction = Vector2i::ZERO, Int variable_amount = -1);
    bool _messages_contain(TypedArray<String> messages, String keyword);
    void test_unknown_spell_shows_kannst_du_nicht();
    void test_invalid_selection_shows_keiner();
    void test_non_combat_spell_shows_wozu_jetzt();
    void test_insufficient_astral_shows_message_and_does_not_deduct();
    void test_failed_success_roll_still_consumes_astral();
    void test_cast_spell_consumes_action_and_advances_round();
    void test_donnerkeil_deals_fixed_13_damage();
    void test_feuerball_deals_fixed_21_damage();
    void test_todesblitz_deals_fixed_36_damage();
    void test_todesblitz_leaves_an_enemy_two_fields_away_untouched();
    void test_spell_damage_ignores_parry();
    void test_spell_damage_reduced_by_armor();
    void test_flammenspur_hits_all_enemies_in_line();
    void test_spell_kill_credits_experience_exactly_once();
    void test_gift_und_galle_poisons_with_strength_two();
    void test_totenbann_instantly_kills_matching_undead_type();
    void test_totenbann_marks_each_of_its_victims();
    void test_totenbann_does_not_affect_non_undead_type();
    void test_furchtflucht_reduces_matching_type_to_one_vitality_without_killing();
    void test_mag_bombe_requires_minimum_vitality();
    void test_mag_bombe_damages_all_enemies_and_self();
    void test_mag_bombe_sounds_once_per_hit_enemy();
    void test_gift_neutral_removes_poison_at_net_cost_of_two_per_point();
    void test_gift_neutral_does_nothing_without_poison();
    void test_wunderheilung_heals_entered_amount_at_one_to_one_net_ratio();
    void test_wunderheilung_never_exceeds_maximum_vitality();
    void test_schutzschild_activates_status_effect();
    void test_schutzschild_and_lichtschild_are_mutually_exclusive();
    void test_gewandtheit_activates_with_correct_duration();
    void test_stunned_player_cannot_act_but_turn_is_consumed();
    void test_enemy_poison_tick_deals_damage_before_enemy_acts();
    void test_poison_death_grants_exactly_half_experience();
    void test_stun_of_one_expires_before_causing_a_skip();
    void test_wunderheilung_waits_for_the_amount_before_the_enemy_turn();
    void test_the_amount_heals_and_only_then_the_enemy_moves();
    void test_completing_without_a_pending_spell_is_rejected();
    void test_a_known_amount_finishes_the_turn_in_one_step();
    void test_a_flying_spell_fills_the_projectile_fields();
    void test_the_todesblitz_flies_with_its_own_marker();
    void test_a_self_spell_leaves_the_projectile_fields_empty();
    void test_the_magic_bomb_marks_every_enemy_and_the_player();
};

String TestCombatMagic::suite_name() {
    return "combat_magic"_s;
}

Ref<RandomNumberGenerator> TestCombatMagic::_rng(Int seed_value) {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(seed_value);
    return rng;
}

Ref<WorldEncounterData> TestCombatMagic::_bridge_encounter(Int enemy_count) {
    Ref<WorldEncounterData> encounter = make<WorldEncounterData>("magic_test"_s);
    encounter->enemy_name = "Brueckentrolle"_s;
    encounter->enemy_count = enemy_count;
    encounter->terrain_id = WorldTileTypes::Id::TERRAIN_BRIDGE;
    encounter->world_position = Vector2i(70, 70);
    encounter->player_level = 1;
    encounter->travel_mode = WorldTileTypes::TravelMode::FOOT;
    return encounter;
}

Ref<CombatMapData> TestCombatMagic::_open_map() {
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

Ref<CharacterData> TestCombatMagic::_character(TypedArray<Int> spell_ids, Int charisma, Int astral, Int astral_max) {
    Ref<CharacterData> character = make<CharacterData>();
    character->character_name = "TESTHELD"_s;
    character->level = 1;
    character->experience = 0;
    character->attack = 20;
    character->defense = 10;
    character->intelligence = 5;
    character->charisma = charisma;
    character->strength = 10;
    character->vitality = 99;
    character->vitality_max = 99;
    character->astral_energy = astral;
    character->astral_energy_max = astral_max;
    character->known_spell_ids = spell_ids;
    _grant_all_ingredients(character);
    return character;
}

void TestCombatMagic::_grant_all_ingredients(Ref<CharacterData> character) {
    for (Int ingredient_id = 0; ingredient_id < 8; ++ingredient_id) {
        character->set_ingredient_quantity(ingredient_id, 9);
    }
}

Ref<CombatState> TestCombatMagic::_combat(TypedArray<Int> spell_ids, Int seed_value, Int enemy_count, Int charisma) {
    Ref<CombatState> combat = make<CombatState>();
    [&] {
        const Ref<WorldEncounterData> part1 = _bridge_encounter(enemy_count);
        const Ref<RandomNumberGenerator> part2 = _rng(seed_value);
        return combat->initialize_from_encounter(part1, part2);
    }();
    assert_true(combat->is_ready(), "Kampf muss erfolgreich initialisiert sein"_s);
    combat->map_data = _open_map();
    combat->character = _character(spell_ids, charisma);
    combat->player_actor->position = Vector2i(5, 5);
    for (Int i = 0, i_end = combat->enemy_actors.size(); i < i_end; ++i) {
        combat->enemy_actors[i]->position = Vector2i(-1, -1);
        combat->enemy_actors[i]->metadata.set("parry_stat"_s, 0);
        combat->enemy_actors[i]->metadata.set("armor"_s, 0);
        combat->enemy_actors[i]->vitality_max = 999;
        combat->enemy_actors[i]->current_vitality = 999;
    }
    return combat;
}

Ref<CombatAction> TestCombatMagic::_cast_action(Ref<CombatState> combat, Int spell_id, Vector2i direction, Int variable_amount) {
    Ref<CombatAction> action = make<CombatAction>();
    action->actor_instance_id = combat->player_actor->actor_instance_id;
    action->action_type = CombatAction::Type::CAST_SPELL;
    action->spell_id = spell_id;
    action->spell_variable_amount = variable_amount;
    action->direction = direction;
    action->source_position = combat->player_actor->position;
    return action;
}

bool TestCombatMagic::_messages_contain(TypedArray<String> messages, String keyword) {
    for (String message : messages) {
        if (message.contains(keyword)) {
            return true;
        }
    }
    return false;
}

// --- Grundlegender Ablauf (Astral, Gelingenswurf, Aktionsverbrauch) ---

void TestCombatMagic::test_unknown_spell_shows_kannst_du_nicht() {
    Ref<CombatState> combat = _combat(TypedArray<Int>());
    Ref<CombatActionResult> result = combat->apply_player_action(_cast_action(combat, DONNERKEIL));
    assert_true(result->valid);
    assert_true(result->action_consumed);
    assert_true(_messages_contain(result->messages, "KANNST DU NICHT"_s));
}

void TestCombatMagic::test_invalid_selection_shows_keiner() {
    Ref<CombatState> combat = _combat(TypedArray<Int>());
    Ref<CombatActionResult> result = combat->apply_player_action(_cast_action(combat, -1));
    assert_true(_messages_contain(result->messages, "KEINER"_s));
}

void TestCombatMagic::test_non_combat_spell_shows_wozu_jetzt() {
    Ref<CombatState> combat = _combat(array_of<Int>({MAG_LICHT}));
    Ref<CombatActionResult> result = combat->apply_player_action(_cast_action(combat, MAG_LICHT));
    assert_true(_messages_contain(result->messages, "WOZU JETZT"_s));
}

void TestCombatMagic::test_insufficient_astral_shows_message_and_does_not_deduct() {
    Ref<CombatState> combat = _combat(array_of<Int>({DONNERKEIL}));
    combat->character->astral_energy = 2;
    Ref<CombatActionResult> result = combat->apply_player_action(_cast_action(combat, DONNERKEIL, Vector2i::RIGHT));
    assert_true(_messages_contain(result->messages, "NICHT GENUG"_s));
    assert_eq(combat->character->astral_energy, 2, "kein Abzug bei unzureichendem Guthaben"_s);
}

// Analyse Abschnitt 3.1: Astral wird immer abgezogen, auch bei Fehlschlag.
void TestCombatMagic::test_failed_success_roll_still_consumes_astral() {
    Ref<CombatState> combat = _combat(
        array_of<Int>({
            DONNERKEIL  // Charisma 0 -> Wurf schlaegt immer fehl
        }),
        1, 1, 0);
    Int astral_before = combat->character->astral_energy;
    Ref<CombatActionResult> result = combat->apply_player_action(_cast_action(combat, DONNERKEIL, Vector2i::RIGHT));
    assert_true(_messages_contain(result->messages, "GELINGT NICHT"_s));
    assert_eq(combat->character->astral_energy, astral_before - 5, "Astral bleibt trotz Fehlschlag verbraucht"_s);
}

void TestCombatMagic::test_cast_spell_consumes_action_and_advances_round() {
    Ref<CombatState> combat = _combat(array_of<Int>({DONNERKEIL}));
    combat->enemy_actors[0]->position = Vector2i(9, 9);  // ausserhalb der Linie
    Int round_before = combat->round_number;
    combat->apply_player_action(_cast_action(combat, DONNERKEIL, Vector2i::RIGHT));
    assert_eq(combat->round_number, round_before + 1);
}

// --- Schadenszauber (Analyse Abschnitt 6) ---

void TestCombatMagic::test_donnerkeil_deals_fixed_13_damage() {
    Ref<CombatState> combat = _combat(array_of<Int>({DONNERKEIL}));
    combat->enemy_actors[0]->position = Vector2i(8, 5);
    combat->apply_player_action(_cast_action(combat, DONNERKEIL, Vector2i::RIGHT));
    assert_eq(combat->enemy_actors[0]->current_vitality, 999 - 13);
    assert_eq(combat->character->astral_energy, 100 - 5);
}

void TestCombatMagic::test_feuerball_deals_fixed_21_damage() {
    Ref<CombatState> combat = _combat(array_of<Int>({FEUERBALL}));
    combat->enemy_actors[0]->position = Vector2i(8, 5);
    combat->apply_player_action(_cast_action(combat, FEUERBALL, Vector2i::RIGHT));
    assert_eq(combat->enemy_actors[0]->current_vitality, 999 - 21);
}

// **Der Gegner steht direkt daneben, nicht auf (8,5) wie bei den anderen
// Zaubern.** Der TODESBLITZ reicht genau ein Feld (`twna` Z. 115
// `IFZZ=5THENZ=0`, Abweichung Nr. 259); bis zum 2026-09-05 traf er auch
// drei Felder weit, und dieser Test hat davon gelebt, ohne es zu pruefen.
void TestCombatMagic::test_todesblitz_deals_fixed_36_damage() {
    Ref<CombatState> combat = _combat(array_of<Int>({TODESBLITZ}));
    combat->enemy_actors[0]->position = Vector2i(6, 5);
    combat->apply_player_action(_cast_action(combat, TODESBLITZ, Vector2i::RIGHT));
    assert_eq(combat->enemy_actors[0]->current_vitality, 999 - 36);
}

// Und die Reichweite selbst, auf der Ebene des Kampfablaufs: derselbe
// Zauber auf denselben Gegner, nur ein Feld weiter -- er bleibt unversehrt.
void TestCombatMagic::test_todesblitz_leaves_an_enemy_two_fields_away_untouched() {
    Ref<CombatState> combat = _combat(array_of<Int>({TODESBLITZ}));
    combat->enemy_actors[0]->position = Vector2i(7, 5);
    combat->apply_player_action(_cast_action(combat, TODESBLITZ, Vector2i::RIGHT));
    assert_eq(combat->enemy_actors[0]->current_vitality, 999, "twna Z. 115 -- die Bahn endet nach einem Feld, Z. 121 meldet DANEBEN!"_s);
}

void TestCombatMagic::test_spell_damage_ignores_parry() {
    Ref<CombatState> combat = _combat(array_of<Int>({DONNERKEIL}));
    combat->enemy_actors[0]->position = Vector2i(8, 5);
    combat->enemy_actors[0]->metadata.set("parry_stat"_s, 20);  // maximale Parade
    combat->apply_player_action(_cast_action(combat, DONNERKEIL, Vector2i::RIGHT));
    assert_eq(combat->enemy_actors[0]->current_vitality, 999 - 13, "Zauber koennen nicht pariert werden"_s);
}

void TestCombatMagic::test_spell_damage_reduced_by_armor() {
    Ref<CombatState> combat = _combat(array_of<Int>({DONNERKEIL}));
    combat->enemy_actors[0]->position = Vector2i(8, 5);
    combat->enemy_actors[0]->metadata.set("armor"_s, 5);
    combat->apply_player_action(_cast_action(combat, DONNERKEIL, Vector2i::RIGHT));
    assert_eq(combat->enemy_actors[0]->current_vitality, 999 - (13 - 5));
}

void TestCombatMagic::test_flammenspur_hits_all_enemies_in_line() {
    Ref<CombatState> combat = _combat(array_of<Int>({FLAMMENSPUR}), 1, 2);
    combat->enemy_actors[0]->position = Vector2i(7, 5);
    combat->enemy_actors[1]->position = Vector2i(9, 5);
    combat->apply_player_action(_cast_action(combat, FLAMMENSPUR, Vector2i::RIGHT));
    assert_eq(combat->enemy_actors[0]->current_vitality, 999 - 13);
    assert_eq(combat->enemy_actors[1]->current_vitality, 999 - 13);
}

void TestCombatMagic::test_spell_kill_credits_experience_exactly_once() {
    Ref<CombatState> combat = _combat(array_of<Int>({DONNERKEIL}));
    combat->enemy_actors[0]->position = Vector2i(8, 5);
    combat->enemy_actors[0]->current_vitality = 5;
    combat->enemy_actors[0]->metadata.set("experience_reward"_s, 12);
    combat->apply_player_action(_cast_action(combat, DONNERKEIL, Vector2i::RIGHT));
    assert_true(combat->enemy_actors.is_empty());
    assert_eq(combat->defeated_enemy_ids.size(), 1);
    assert_eq(combat->total_experience_awarded, 12);
}

// --- GIFT U. GALLE (Statuszauber, Analyse Abschnitt 6) ---

// GIFT U. GALLE selbst verursacht keinen Direktschaden -- der Gegner erhaelt
// aber, da er nun poison_factor>0 hat, noch IM SELBEN Kampfzyklus seinen
// eigenen Gift-Tick (Analyse Abschnitt 8, Z. 159-161, vor Bewegung/Angriff),
// daher wird hier nur der Giftfaktor selbst und die Meldung geprueft, nicht
// eine unveraenderte Vitalitaet.
void TestCombatMagic::test_gift_und_galle_poisons_with_strength_two() {
    Ref<CombatState> combat = _combat(array_of<Int>({GIFT_UND_GALLE}));
    combat->enemy_actors[0]->position = Vector2i(8, 5);
    Ref<CombatActionResult> result = combat->apply_player_action(_cast_action(combat, GIFT_UND_GALLE, Vector2i::RIGHT));
    assert_eq(combat->enemy_actors[0]->poison_factor, 2, "GIFT U. GALLE vergiftet mit Staerke 2"_s);
    assert_true(_messages_contain(result->messages, "VERGIFTET"_s));
    assert_false(_messages_contain(result->messages, "VERFEHLT"_s), "der Zauber selbst trifft immer"_s);
}

// --- TOTENBANN (Analyse Abschnitt 6.1/8/12) ---

void TestCombatMagic::test_totenbann_instantly_kills_matching_undead_type() {
    Ref<CombatState> combat = _combat(array_of<Int>({TOTENBANN}));
    combat->enemy_actors[0]->original_enemy_id = 28;  // ZOMBIE
    combat->enemy_actors[0]->position = Vector2i(3, 3);
    combat->enemy_actors[0]->metadata.set("experience_reward"_s, 3);
    combat->apply_player_action(_cast_action(combat, TOTENBANN));
    assert_true(combat->enemy_actors.is_empty());
    assert_eq(combat->total_experience_awarded, 3);
}

// `twna` Z. 333 `POKE51223,7:POKEH,23` steht vor `GOSUB535`: jeder
// Vernichtete traegt den gelben Doppelkreis (Nr. 528).
void TestCombatMagic::test_totenbann_marks_each_of_its_victims() {
    Ref<CombatState> combat = _combat(array_of<Int>({TOTENBANN}), 1, 3);
    TypedArray<Vector2i> cells = array_of<Vector2i>({Vector2i(3, 3), Vector2i(8, 5), Vector2i(3, 7)});
    for (Int index = 0, index_end = cells.size(); index < index_end; ++index) {
        combat->enemy_actors[index]->position = cells[index];
        combat->enemy_actors[index]->original_enemy_id = index != 1 ? 28 : 19;
    }
    Ref<CombatActionResult> result = combat->apply_player_action(_cast_action(combat, TOTENBANN));
    assert_true(result->area_strikes);
    assert_eq(result->projectile_tile_id, 23);
    assert_eq(result->projectile_color_index, 7);
    assert_eq(result->projectile_path, array_of<Vector2i>({Vector2i(3, 3), Vector2i(3, 7)}), "nur die beiden Untoten, nicht der Goblin"_s);
    assert_eq(result->sound_event_ids.size(), result->projectile_path.size(), "je Zeichen ein Klang"_s);
}

void TestCombatMagic::test_totenbann_does_not_affect_non_undead_type() {
    Ref<CombatState> combat = _combat(array_of<Int>({TOTENBANN}));
    combat->enemy_actors[0]->original_enemy_id = 19;  // GOBLIN
    combat->enemy_actors[0]->position = Vector2i(3, 3);
    combat->apply_player_action(_cast_action(combat, TOTENBANN));
    assert_false(combat->enemy_actors.is_empty(), "GOBLIN ist kein TOTENBANN-Ziel"_s);
}

// --- FURCHTFLUCH (Analyse Abschnitt 6.1/8/12) ---

void TestCombatMagic::test_furchtflucht_reduces_matching_type_to_one_vitality_without_killing() {
    Ref<CombatState> combat = _combat(array_of<Int>({FURCHTFLUCH}));
    combat->enemy_actors[0]->original_enemy_id = 12;  // EINHORN
    combat->enemy_actors[0]->position = Vector2i(3, 3);
    combat->apply_player_action(_cast_action(combat, FURCHTFLUCH));
    assert_false(combat->enemy_actors.is_empty(), "FURCHTFLUCH toetet nicht"_s);
    assert_eq(combat->enemy_actors[0]->current_vitality, 1);
}

// --- MAG. BOMBE (Analyse Abschnitt 6.1/12) ---

void TestCombatMagic::test_mag_bombe_requires_minimum_vitality() {
    Ref<CombatState> combat = _combat(array_of<Int>({MAG_BOMBE}));
    combat->character->vitality = 20;  // < 21
    Int astral_before = combat->character->astral_energy;
    Ref<CombatActionResult> result = combat->apply_player_action(_cast_action(combat, MAG_BOMBE));
    assert_true(_messages_contain(result->messages, "WOZU JETZT"_s));
    assert_eq(combat->character->astral_energy, astral_before, "kein Astralverbrauch bei blockierter Vorbedingung"_s);
}

void TestCombatMagic::test_mag_bombe_damages_all_enemies_and_self() {
    Ref<CombatState> combat = _combat(array_of<Int>({MAG_BOMBE}), 1, 2);
    combat->character->vitality = 99;
    // Maximale Parade: der auf den Zauber folgende Gegnerzug kann seit dem
    // Distanzangriff (siehe docs/combat_message_flow_analysis.md Abschnitt 10)
    // auch aus der Entfernung treffen und wuerde den geprueften Selbstschaden
    // sonst verfaelschen. Bei Paradewert 20 pariert der Spieler jeden Wurf
    // (1..20) -- deterministisch schadensfrei.
    combat->character->defense = 20;
    combat->enemy_actors[0]->position = Vector2i(3, 3);
    combat->enemy_actors[1]->position = Vector2i(4, 4);
    combat->apply_player_action(_cast_action(combat, MAG_BOMBE));
    assert_eq(combat->enemy_actors[0]->current_vitality, 999 - 20);
    assert_eq(combat->enemy_actors[1]->current_vitality, 999 - 20);
    assert_eq(combat->character->vitality, 99 - 20);
}

// Z. 382 klingt INNERHALB der Gegnerschleife, die Z. 381 mit `FORI=0TOMZ`
// oeffnet: jeder getroffene Gegner bekommt seinen eigenen Einschlag, der
// Zaubernde am Ende genau einen (Z. 386, andere Huellkurve). Die
// Wiederholungszahl ist damit keine Eigenschaft des Klangs, sondern der
// Gruppengroesse -- sie gehoert hierher und nicht in den Klangkatalog
// (siehe docs/sound_loop_repetition_analysis.md Abschnitt 13).
void TestCombatMagic::test_mag_bombe_sounds_once_per_hit_enemy() {
    TypedArray<Int> counted;
    for (Int requested : array_of<Int>({1, 3})) {
        Ref<CombatState> combat = _combat(array_of<Int>({MAG_BOMBE}), 1, requested);
        combat->character->vitality = 99;
        // Wie oben: maximale Parade haelt den folgenden Gegnerzug aus der
        // Messung heraus.
        combat->character->defense = 20;
        for (Int i = 0, i_end = combat->enemy_actors.size(); i < i_end; ++i) {
            combat->enemy_actors[i]->position = Vector2i(3 + i, 3);
        }
        Int group_size = combat->enemy_actors.size();
        counted.append(group_size);
        Ref<CombatActionResult> result = combat->apply_player_action(_cast_action(combat, MAG_BOMBE));
        Int hits = 0;
        for (String event_id : result->sound_event_ids) {
            if (event_id == "world_combat_enemy_hit_by_spell"_s) {
                hits += 1;
            }
        }
        assert_eq(hits, group_size, "ein Einschlag je Gegner (Gruppe: %d)"_s % group_size);
        assert_eq(result->sound_event_ids.count("world_combat_player_hit_by_own_spell"_s), 1, "der eigene Treffer klingt genau einmal"_s);
        assert_eq(
            result->sound_event_ids[result->sound_event_ids.size() - 1], "world_combat_player_hit_by_own_spell"_s,
            "Z. 386 steht HINTER der Schleife -- der eigene Treffer klingt zuletzt"_s);
    }
    // Das Pruefmass muss sich bewegen koennen: waeren beide Gruppen gleich
    // gross, bestaetigte der Test nur eine feste Zahl.
    assert_true(counted[0] != counted[1], "die beiden Laeufe muessen verschieden grosse Gruppen haben, sonst misst der Test nichts"_s);
}

// --- GIFT NEUTRAL. / WUNDERHEILUNG (Analyse Abschnitt 3.2/7/8) ---

void TestCombatMagic::test_gift_neutral_removes_poison_at_net_cost_of_two_per_point() {
    Ref<CombatState> combat = _combat(array_of<Int>({GIFT_NEUTRAL}));
    combat->character->poison_level = 3;
    combat->character->astral_energy = 100;
    combat->apply_player_action(_cast_action(combat, GIFT_NEUTRAL));
    assert_eq(combat->character->poison_level, 0);
    assert_eq(combat->character->astral_energy, 100 - 5 - 6, "5 AS Gelingensversuch + 3x2 AS netto Heilung"_s);
}

void TestCombatMagic::test_gift_neutral_does_nothing_without_poison() {
    Ref<CombatState> combat = _combat(array_of<Int>({GIFT_NEUTRAL}));
    combat->character->poison_level = 0;
    combat->character->astral_energy = 100;
    combat->apply_player_action(_cast_action(combat, GIFT_NEUTRAL));
    assert_eq(combat->character->astral_energy, 100 - 5, "nur die Gelingenskosten, keine Giftentfernung noetig"_s);
}

void TestCombatMagic::test_wunderheilung_heals_entered_amount_at_one_to_one_net_ratio() {
    Ref<CombatState> combat = _combat(array_of<Int>({WUNDERHEILUNG}));
    combat->character->vitality = 50;
    combat->character->vitality_max = 99;
    combat->character->astral_energy = 100;
    combat->apply_player_action(_cast_action(combat, WUNDERHEILUNG, Vector2i::ZERO, 12));
    assert_eq(combat->character->vitality, 62);
    assert_eq(combat->character->astral_energy, 100 - 10 - 12, "10 AS Gelingensversuch + netto 1:1 fuer eingegebene 12 Punkte"_s);
}

void TestCombatMagic::test_wunderheilung_never_exceeds_maximum_vitality() {
    Ref<CombatState> combat = _combat(array_of<Int>({WUNDERHEILUNG}));
    combat->character->vitality = 99;
    combat->character->vitality_max = 99;
    combat->apply_player_action(_cast_action(combat, WUNDERHEILUNG, Vector2i::ZERO, 999));
    assert_eq(combat->character->vitality, 99);
}

// --- Statuszauber (SCHUTZSCHILD/LICHTSCHILD/GEWANDTHEIT, Analyse Abschnitt 8) ---

void TestCombatMagic::test_schutzschild_activates_status_effect() {
    Ref<CombatState> combat = _combat(array_of<Int>({SCHUTZSCHILD}));
    combat->apply_player_action(_cast_action(combat, SCHUTZSCHILD));
    assert_true(combat->character->active_effects.has("S"_s));
    assert_eq(combat->character->active_effect_turns["S"_s], 13);
}

void TestCombatMagic::test_schutzschild_and_lichtschild_are_mutually_exclusive() {
    Ref<CombatState> combat = _combat(array_of<Int>({SCHUTZSCHILD, LICHTSCHILD}));
    combat->apply_player_action(_cast_action(combat, SCHUTZSCHILD));
    Ref<CombatActionResult> result = combat->apply_player_action(_cast_action(combat, LICHTSCHILD));
    assert_true(_messages_contain(result->messages, "GELINGT NICHT"_s));
    assert_false(combat->character->active_effects.has("L"_s));
}

void TestCombatMagic::test_gewandtheit_activates_with_correct_duration() {
    Ref<CombatState> combat = _combat(array_of<Int>({GEWANDTHEIT}));
    combat->apply_player_action(_cast_action(combat, GEWANDTHEIT));
    assert_eq(combat->character->active_effect_turns["G"_s], 23);
}

// --- Betaeubung sperrt den Zug (Analyse Abschnitt 9) ---

void TestCombatMagic::test_stunned_player_cannot_act_but_turn_is_consumed() {
    Ref<CombatState> combat = _combat(array_of<Int>({DONNERKEIL}));
    CombatStatusEffectService::apply_player_stun(combat->character, 3);
    Vector2i position_before = combat->player_actor->position;
    Ref<CombatActionResult> result = combat->apply_player_action(_cast_action(combat, DONNERKEIL, Vector2i::RIGHT));
    assert_true(_messages_contain(result->messages, "BETÄUBT"_s));
    assert_eq(combat->player_actor->position, position_before);
    assert_eq(combat->character->astral_energy, 100, "keine Wirkung, kein Astralverbrauch waehrend Betaeubung"_s);
}

// --- Gift-Tick vor jedem Gegnerzug, halbe Erfahrung bei Gifttod (Analyse
// Abschnitt 8, docs/combat_turn_system_analysis.md Abschnitt 4.2) ---

void TestCombatMagic::test_enemy_poison_tick_deals_damage_before_enemy_acts() {
    Ref<CombatState> combat = _combat(TypedArray<Int>());
    combat->enemy_actors[0]->position = Vector2i(9, 9);
    combat->enemy_actors[0]->poison_factor = 5;
    combat->enemy_actors[0]->current_vitality = 999;
    Ref<CombatAction> wait_action = make<CombatAction>();
    wait_action->actor_instance_id = combat->player_actor->actor_instance_id;
    wait_action->action_type = CombatAction::Type::WAIT;
    combat->apply_player_action(wait_action);
    assert_true(combat->enemy_actors[0]->current_vitality < 999, "Gift-Tick muss vor dem Gegnerzug Schaden verursachen"_s);
    // Nr. 521: Z. 160 klingt und zeigt sein Zeichen auch, wenn der Gegner
    // weiterlebt -- auf dem Feld, von dem aus er dann zieht.
    assert_eq(combat->last_enemy_turn_sound_events[0], "world_combat_enemy_poison_damage"_s);
    Dictionary marker = combat->last_enemy_attack_animations[0];
    assert_eq(marker["position"_s], Vector2i(9, 9));
    assert_eq(array({marker["tile_id"_s], marker["color_index"_s], marker["hit"_s]}), array({22, 13, false}));
    assert_eq(combat->last_enemy_turn_sound_events.count("world_combat_enemy_poison_damage"_s), 1);
}

void TestCombatMagic::test_poison_death_grants_exactly_half_experience() {
    Ref<CombatState> combat = _combat(TypedArray<Int>());
    combat->enemy_actors[0]->position = Vector2i(9, 9);
    combat->enemy_actors[0]->poison_factor = 9;
    combat->enemy_actors[0]->current_vitality = 1;
    combat->enemy_actors[0]->metadata.set("experience_reward"_s, 13);
    Ref<CombatAction> wait_action = make<CombatAction>();
    wait_action->actor_instance_id = combat->player_actor->actor_instance_id;
    wait_action->action_type = CombatAction::Type::WAIT;
    Ref<CombatActionResult> result = combat->apply_player_action(wait_action);
    assert_true(combat->enemy_actors.is_empty(), "9 Giftfaktor muss 1 Vitalitaetspunkt sicher toeten"_s);
    assert_eq(combat->total_experience_awarded, 6, "INT((13+.5)/2) = 6, halbe Erfahrung bei Gifttod"_s);
    assert_true(_messages_contain(combat->last_enemy_turn_messages, "WURDE DURCH GIFT"_s));
    assert_eq(combat->defeated_enemy_ids.size(), 1, "Erfahrung wird genau einmal vergeben"_s);
}

void TestCombatMagic::test_stun_of_one_expires_before_causing_a_skip() {
    // Analyse Abschnitt 9: Dekrement erfolgt VOR der Sperrpruefung -- ein
    // Betaeubungswert von 1 verursacht deshalb keinen weiteren Zugverlust.
    Ref<CombatState> combat = _combat(TypedArray<Int>());
    CombatStatusEffectService::apply_player_stun(combat->character, 1);
    CombatStatusEffectService::advance_stun(combat->character);
    assert_false(combat->character->stunned);
}

// --- WUNDERHEILUNG im Kampf (Z. 291 ist EINE Routine fuer beide) ---

// `twna` Z. 291 wird von der Weltkarte (Z. 25, `H=0`) UND vom Kampf (Z. 83,
// `H=1`) gerufen -- die `-WIEVIEL?`-Abfrage aus Z. 314-318 gilt also auch
// hier. Vorher blieb `spell_variable_amount` auf -1 und der Zauber heilte
// null Punkte, kostete aber die 10 Astral.
void TestCombatMagic::test_wunderheilung_waits_for_the_amount_before_the_enemy_turn() {
    Ref<CombatState> combat = _combat(array_of<Int>({WUNDERHEILUNG}));
    combat->character->vitality = 50;
    Int vitality_before = combat->character->vitality;
    Ref<CombatActionResult> result = combat->apply_player_action(_cast_action(combat, WUNDERHEILUNG));
    assert_true(result->awaiting_variable_amount, "der Zug muss auf die Menge warten"_s);
    assert_true(combat->is_awaiting_variable_amount());
    assert_eq(combat->character->astral_energy, 90, "die 10 Basispunkte sind schon weg"_s);
    assert_eq(combat->character->vitality, vitality_before, "geheilt wird erst danach"_s);
    assert_eq(combat->round_number, 0, "der Gegnerzug darf noch nicht gelaufen sein"_s);
}

void TestCombatMagic::test_the_amount_heals_and_only_then_the_enemy_moves() {
    Ref<CombatState> combat = _combat(array_of<Int>({WUNDERHEILUNG}));
    combat->character->vitality = 50;
    combat->apply_player_action(_cast_action(combat, WUNDERHEILUNG));
    Ref<CombatActionResult> result = combat->complete_variable_heal(12);
    assert_true(result->valid);
    assert_false(combat->is_awaiting_variable_amount());
    assert_eq(combat->character->vitality, 62);
    assert_eq(combat->character->astral_energy, 78, "10 Grundkosten plus 12 Punkte"_s);
    assert_eq(combat->round_number, 1, "jetzt ist der Gegnerzug gelaufen"_s);
}

// Eine Menge ohne wartenden Zauber ist ein Aufruferfehler, kein stiller
// Heilzauber.
void TestCombatMagic::test_completing_without_a_pending_spell_is_rejected() {
    Ref<CombatState> combat = _combat(array_of<Int>({WUNDERHEILUNG}));
    Ref<CombatActionResult> result = combat->complete_variable_heal(50);
    assert_false(result->valid);
    assert_eq(result->blocked_reason, "no_pending_variable_amount"_s);
}

// Gegenprobe: eine bereits bekannte Menge (z.B. aus einem Test oder einer
// kuenftigen Automatik) haelt den Zug NICHT an.
void TestCombatMagic::test_a_known_amount_finishes_the_turn_in_one_step() {
    Ref<CombatState> combat = _combat(array_of<Int>({WUNDERHEILUNG}));
    combat->character->vitality = 50;
    Ref<CombatActionResult> result = combat->apply_player_action(_cast_action(combat, WUNDERHEILUNG, Vector2i::ZERO, 7));
    assert_false(result->awaiting_variable_amount);
    assert_eq(combat->character->vitality, 57);
    assert_eq(combat->round_number, 1);
}

// --- Die Geschossbahn im Kampfablauf (Abweichung Nr. 260) ---------------
//
// Die Ebene, auf der es zaehlt: die Zielsuche kennt die Bahn seit
// Nr. 260, aber ob `apply_player_action()` sie in das Ergebnis legt --
// und damit die Animation ausloest --, sieht sie nicht.

void TestCombatMagic::test_a_flying_spell_fills_the_projectile_fields() {
    Ref<CombatState> combat = _combat(array_of<Int>({DONNERKEIL}));
    combat->enemy_actors[0]->position = Vector2i(8, 5);
    Ref<CombatActionResult> result = combat->apply_player_action(_cast_action(combat, DONNERKEIL, Vector2i::RIGHT));
    assert_eq(result->projectile_tile_id, 22, "twna Z. 114 `HH=22`"_s);
    assert_eq(result->projectile_color_index, 14, "twna Z. 114 `POKE51222,14`"_s);
    assert_eq(result->projectile_path, array_of<Vector2i>({Vector2i(6, 5), Vector2i(7, 5)}));
    assert_eq(result->projectile_end_position, Vector2i(8, 5));
}

// Der TODESBLITZ fliegt mit einer ANDEREN Kachel und Farbe -- ohne diesen
// Test waere der obige auch fuer einen Bau gruen, der allen Zaubern
// dasselbe Zeichen gibt.
void TestCombatMagic::test_the_todesblitz_flies_with_its_own_marker() {
    Ref<CombatState> combat = _combat(array_of<Int>({TODESBLITZ}));
    combat->enemy_actors[0]->position = Vector2i(6, 5);
    Ref<CombatActionResult> result = combat->apply_player_action(_cast_action(combat, TODESBLITZ, Vector2i::RIGHT));
    assert_eq(result->projectile_tile_id, 23, "twna Z. 115 `HH=23`"_s);
    assert_eq(result->projectile_color_index, 1, "twna Z. 115 `POKE51223,1`"_s);
    assert_eq(result->projectile_path.size(), 0, "ein Feld weit, kein Zwischenfeld"_s);
    assert_eq(result->projectile_end_position, Vector2i(6, 5));
}

// Ein Selbstzauber bekommt keine Bahn.
void TestCombatMagic::test_a_self_spell_leaves_the_projectile_fields_empty() {
    Ref<CombatState> combat = _combat(array_of<Int>({SCHUTZSCHILD}));
    Ref<CombatActionResult> result = combat->apply_player_action(_cast_action(combat, SCHUTZSCHILD, Vector2i::ZERO));
    assert_eq(result->projectile_tile_id, -1);
    assert_eq(result->projectile_path.size(), 0);
    assert_eq(result->projectile_end_position, Vector2i(-1, -1));
}

// `twna` Z. 382/386: die MAG. BOMBE fliegt NICHT. Sie setzt den
// Treffermarker auf jedes Gegnerfeld und danach auf das des Spielers.
void TestCombatMagic::test_the_magic_bomb_marks_every_enemy_and_the_player() {
    Ref<CombatState> combat = _combat(array_of<Int>({MAG_BOMBE}), 1, 2);
    combat->enemy_actors[0]->position = Vector2i(8, 5);
    combat->enemy_actors[1]->position = Vector2i(3, 7);
    Ref<CombatActionResult> result = combat->apply_player_action(_cast_action(combat, MAG_BOMBE, Vector2i::ZERO));
    assert_eq(result->projectile_tile_id, 23, "Kachel 23"_s);
    assert_eq(result->projectile_color_index, 7, "twna Z. 382 `POKE51223,7`"_s);
    assert_true(result->projectile_path.has(Vector2i(8, 5)), "der erste Gegner"_s);
    assert_true(result->projectile_path.has(Vector2i(3, 7)), "der zweite Gegner"_s);
    assert_eq(
        result->projectile_path[result->projectile_path.size() - 1], combat->player_actor->position,
        "Z. 386 setzt den Marker zuletzt auf den Spieler"_s);
    assert_true(result->area_strikes);
    assert_eq(result->sound_event_ids.size(), result->projectile_path.size(), "je Zeichen ein Klang"_s);
    assert_eq(result->projectile_end_position, Vector2i(-1, -1), "kein Endpunkt -- die Bombe hat keine Trefferfolge an einem Zielfeld"_s);
}

static const ClassBinder<TestCombatMagic> binder_TestCombatMagic("TestCombatMagic", "res://tests/test_combat_magic.gd", [](ClassInfo& c) {
    c.test("test_unknown_spell_shows_kannst_du_nicht", &TestCombatMagic::test_unknown_spell_shows_kannst_du_nicht);
    c.test("test_invalid_selection_shows_keiner", &TestCombatMagic::test_invalid_selection_shows_keiner);
    c.test("test_non_combat_spell_shows_wozu_jetzt", &TestCombatMagic::test_non_combat_spell_shows_wozu_jetzt);
    c.test(
        "test_insufficient_astral_shows_message_and_does_not_deduct",
        &TestCombatMagic::test_insufficient_astral_shows_message_and_does_not_deduct);
    c.test("test_failed_success_roll_still_consumes_astral", &TestCombatMagic::test_failed_success_roll_still_consumes_astral);
    c.test("test_cast_spell_consumes_action_and_advances_round", &TestCombatMagic::test_cast_spell_consumes_action_and_advances_round);
    c.test("test_donnerkeil_deals_fixed_13_damage", &TestCombatMagic::test_donnerkeil_deals_fixed_13_damage);
    c.test("test_feuerball_deals_fixed_21_damage", &TestCombatMagic::test_feuerball_deals_fixed_21_damage);
    c.test("test_todesblitz_deals_fixed_36_damage", &TestCombatMagic::test_todesblitz_deals_fixed_36_damage);
    c.test(
        "test_todesblitz_leaves_an_enemy_two_fields_away_untouched",
        &TestCombatMagic::test_todesblitz_leaves_an_enemy_two_fields_away_untouched);
    c.test("test_spell_damage_ignores_parry", &TestCombatMagic::test_spell_damage_ignores_parry);
    c.test("test_spell_damage_reduced_by_armor", &TestCombatMagic::test_spell_damage_reduced_by_armor);
    c.test("test_flammenspur_hits_all_enemies_in_line", &TestCombatMagic::test_flammenspur_hits_all_enemies_in_line);
    c.test("test_spell_kill_credits_experience_exactly_once", &TestCombatMagic::test_spell_kill_credits_experience_exactly_once);
    c.test("test_gift_und_galle_poisons_with_strength_two", &TestCombatMagic::test_gift_und_galle_poisons_with_strength_two);
    c.test("test_totenbann_instantly_kills_matching_undead_type", &TestCombatMagic::test_totenbann_instantly_kills_matching_undead_type);
    c.test("test_totenbann_marks_each_of_its_victims", &TestCombatMagic::test_totenbann_marks_each_of_its_victims);
    c.test("test_totenbann_does_not_affect_non_undead_type", &TestCombatMagic::test_totenbann_does_not_affect_non_undead_type);
    c.test(
        "test_furchtflucht_reduces_matching_type_to_one_vitality_without_killing",
        &TestCombatMagic::test_furchtflucht_reduces_matching_type_to_one_vitality_without_killing);
    c.test("test_mag_bombe_requires_minimum_vitality", &TestCombatMagic::test_mag_bombe_requires_minimum_vitality);
    c.test("test_mag_bombe_damages_all_enemies_and_self", &TestCombatMagic::test_mag_bombe_damages_all_enemies_and_self);
    c.test("test_mag_bombe_sounds_once_per_hit_enemy", &TestCombatMagic::test_mag_bombe_sounds_once_per_hit_enemy);
    c.test(
        "test_gift_neutral_removes_poison_at_net_cost_of_two_per_point",
        &TestCombatMagic::test_gift_neutral_removes_poison_at_net_cost_of_two_per_point);
    c.test("test_gift_neutral_does_nothing_without_poison", &TestCombatMagic::test_gift_neutral_does_nothing_without_poison);
    c.test(
        "test_wunderheilung_heals_entered_amount_at_one_to_one_net_ratio",
        &TestCombatMagic::test_wunderheilung_heals_entered_amount_at_one_to_one_net_ratio);
    c.test("test_wunderheilung_never_exceeds_maximum_vitality", &TestCombatMagic::test_wunderheilung_never_exceeds_maximum_vitality);
    c.test("test_schutzschild_activates_status_effect", &TestCombatMagic::test_schutzschild_activates_status_effect);
    c.test(
        "test_schutzschild_and_lichtschild_are_mutually_exclusive",
        &TestCombatMagic::test_schutzschild_and_lichtschild_are_mutually_exclusive);
    c.test("test_gewandtheit_activates_with_correct_duration", &TestCombatMagic::test_gewandtheit_activates_with_correct_duration);
    c.test("test_stunned_player_cannot_act_but_turn_is_consumed", &TestCombatMagic::test_stunned_player_cannot_act_but_turn_is_consumed);
    c.test(
        "test_enemy_poison_tick_deals_damage_before_enemy_acts", &TestCombatMagic::test_enemy_poison_tick_deals_damage_before_enemy_acts);
    c.test("test_poison_death_grants_exactly_half_experience", &TestCombatMagic::test_poison_death_grants_exactly_half_experience);
    c.test("test_stun_of_one_expires_before_causing_a_skip", &TestCombatMagic::test_stun_of_one_expires_before_causing_a_skip);
    c.test(
        "test_wunderheilung_waits_for_the_amount_before_the_enemy_turn",
        &TestCombatMagic::test_wunderheilung_waits_for_the_amount_before_the_enemy_turn);
    c.test("test_the_amount_heals_and_only_then_the_enemy_moves", &TestCombatMagic::test_the_amount_heals_and_only_then_the_enemy_moves);
    c.test("test_completing_without_a_pending_spell_is_rejected", &TestCombatMagic::test_completing_without_a_pending_spell_is_rejected);
    c.test("test_a_known_amount_finishes_the_turn_in_one_step", &TestCombatMagic::test_a_known_amount_finishes_the_turn_in_one_step);
    c.test("test_a_flying_spell_fills_the_projectile_fields", &TestCombatMagic::test_a_flying_spell_fills_the_projectile_fields);
    c.test("test_the_todesblitz_flies_with_its_own_marker", &TestCombatMagic::test_the_todesblitz_flies_with_its_own_marker);
    c.test("test_a_self_spell_leaves_the_projectile_fields_empty", &TestCombatMagic::test_a_self_spell_leaves_the_projectile_fields_empty);
    c.test("test_the_magic_bomb_marks_every_enemy_and_the_player", &TestCombatMagic::test_the_magic_bomb_marks_every_enemy_and_the_player);
});

}  // namespace ddd
