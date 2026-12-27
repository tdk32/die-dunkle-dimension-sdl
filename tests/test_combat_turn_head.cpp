// Uebersetzt aus tests/test_combat_turn_head.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/combat/combat_action.h"
#include "game/combat/combat_actor_state.h"
#include "game/combat/combat_ammunition_service.h"
#include "game/combat/combat_map_data.h"
#include "game/combat/combat_state.h"
#include "game/combat/combat_status_effect_service.h"
#include "game/dungeon3d/dungeon_combat_state.h"
#include "game/items/equipment_service.h"
#include "game/magic/astral_service.h"
#include "game/map/world_tile_types.h"
#include "game/world/world_encounter_data.h"

namespace ddd {

// Der Rundenkopf beider Kampfsysteme (siehe
// docs/combat_turn_head_analysis.md): wo der Statuszaehlerabbau liegt, was
// den Gegnerzug ausfallen laesst, die Astralregeneration mit ihrem eigenen
// Nenner, das Nachladen im Dungeon und das Abraeumen aller Zaehler am
// Kampfende.
//
// Bewusst EINE Suite fuer beide Kampfsysteme: die Originalzeilen sind
// paarweise gleich (Z. 71/1100, Z. 153-155/2000-2005, Z. 3/99), und genau
// dieser Vergleich ist der Gegenstand der Pruefung.
class TestCombatTurnHead : public McpTestSuite {
    DDD_CLASS(TestCombatTurnHead, McpTestSuite)
public:
    static constexpr Int GOBLIN = 1;
    static constexpr Int SCHUTZSCHILD = 3;
    static constexpr Int GEWANDTHEIT = 7;
    static constexpr Int ZEIT_GEFRIER = 14;
    // Waffenindizes: 12 = KURZBOGEN (Fernwaffe mit Nachladen, Z. 1300-Bereich
    // 11-15), 16 = MAGISCHE AXT (Fernwaffe OHNE Nachladen), 1 = DOLCH (Nahkampf).
    static constexpr Int KURZBOGEN = 12;
    static constexpr Int MAGISCHE_AXT = 16;
    static constexpr Int DOLCH = 1;

    String suite_name() override;
    Ref<RandomNumberGenerator> _rng(Int seed_value);
    Ref<CharacterData> _character(Int attack = 20, Int defense = 0);
    Ref<DungeonCombatState> _dungeon_combat(Int seed_value, Ref<CharacterData> character = nullptr);
    Ref<WorldEncounterData> _bridge_encounter();
    Ref<CombatMapData> _open_map();
    Ref<CombatState> _field_combat(Int seed_value = 1, Ref<CharacterData> character = nullptr);
    Ref<CombatAction> _wait_action(Ref<CombatState> combat);
    Ref<CombatAction> _pass_action(Ref<CombatState> combat);
    bool _contains(TypedArray<String> messages, String keyword);
    void test_dungeon_buff_ticks_exactly_once_per_round();
    void test_dungeon_stun_ticks_exactly_once_per_blocked_turn();
    void test_dungeon_stun_is_already_reduced_when_the_player_first_sees_it();
    void test_dungeon_freeze_time_skips_the_monster_turn_and_still_ticks();
    void test_in_combat_astral_denominator_is_seven();
    void test_in_combat_regeneration_respects_the_maximum();
    void test_dungeon_monster_turn_regenerates_astral_eventually();
    void test_frozen_monster_turn_never_regenerates_astral();
    void test_dungeon_ranged_weapon_fires_only_every_second_round();
    void test_dungeon_melee_weapon_never_reloads();
    void test_dungeon_magic_axe_is_ranged_without_reloading();
    void test_dungeon_reload_round_still_gives_the_monster_its_turn();
    void test_field_freeze_time_skips_the_whole_enemy_turn();
    void test_field_agility_skips_every_second_enemy_turn();
    void test_field_shield_reduces_incoming_damage();
    void test_field_schutzschild_doubles_the_armor_reduction();
    void test_field_victory_clears_every_counter();
    void test_dungeon_escape_clears_every_counter();
    void test_dungeon_victory_clears_every_counter();
    void test_dungeon_space_waits_instead_of_answering_wie_bitte();
};

String TestCombatTurnHead::suite_name() {
    return "combat_turn_head"_s;
}

Ref<RandomNumberGenerator> TestCombatTurnHead::_rng(Int seed_value) {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(seed_value);
    return rng;
}

Ref<CharacterData> TestCombatTurnHead::_character(Int attack, Int defense) {
    Ref<CharacterData> character = make<CharacterData>();
    character->character_name = "TESTHELD"_s;
    character->level = 3;
    character->attack = attack;
    character->defense = defense;
    character->dexterity = 20;
    character->intelligence = 0;
    character->charisma = 20;
    character->strength = 10;
    character->vitality = 400;
    character->vitality_max = 400;
    character->astral_energy = 10;
    character->astral_energy_max = 100;
    character->food = 40;
    return character;
}

Ref<DungeonCombatState> TestCombatTurnHead::_dungeon_combat(Int seed_value, Ref<CharacterData> character) {
    Ref<DungeonCombatState> state = make<DungeonCombatState>();
    bool ok = [&] {
        const Ref<CharacterData> part2 = character != nullptr ? character : _character();
        const Ref<RandomNumberGenerator> part4 = _rng(seed_value);
        return state->initialize(GOBLIN, part2, 3, part4);
    }();
    assert_true(ok, "Dungeonkampf muss initialisierbar sein"_s);
    return state;
}

Ref<WorldEncounterData> TestCombatTurnHead::_bridge_encounter() {
    Ref<WorldEncounterData> encounter = make<WorldEncounterData>("turn_head_test"_s);
    encounter->enemy_name = "Brueckentrolle"_s;
    encounter->enemy_count = 1;
    encounter->terrain_id = WorldTileTypes::Id::TERRAIN_BRIDGE;
    encounter->world_position = Vector2i(70, 70);
    encounter->player_level = 1;
    encounter->travel_mode = WorldTileTypes::TravelMode::FOOT;
    return encounter;
}

Ref<CombatMapData> TestCombatTurnHead::_open_map() {
    Ref<CombatMapData> map_data = make<CombatMapData>();
    TypedArray<PackedInt32Array> tiles;
    for (Int _y = 0, y_end = map_data->height; _y < y_end; ++_y) {
        PackedInt32Array row;
        for (Int _x = 0, x_end = map_data->width; _x < x_end; ++_x) {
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

// Ein Taktikkampf mit genau einem Gegner, der neben dem Spieler steht und
// deshalb in jedem Gegnerzug angreift.
Ref<CombatState> TestCombatTurnHead::_field_combat(Int seed_value, Ref<CharacterData> character) {
    Ref<CombatState> combat = make<CombatState>();
    [&] {
        const Ref<WorldEncounterData> part1 = _bridge_encounter();
        const Ref<RandomNumberGenerator> part2 = _rng(seed_value);
        return combat->initialize_from_encounter(part1, part2);
    }();
    assert_true(combat->is_ready(), "Taktikkampf muss initialisierbar sein"_s);
    combat->map_data = _open_map();
    combat->character = character != nullptr ? character : _character();
    combat->player_actor->position = Vector2i(5, 5);
    for (Ref<CombatActorState> enemy : combat->enemy_actors) {
        enemy->position = Vector2i(5, 6);
        enemy->metadata.set("is_supported"_s, true);
        enemy->vitality_max = 9999;
        enemy->current_vitality = 9999;
    }
    return combat;
}

Ref<CombatAction> TestCombatTurnHead::_wait_action(Ref<CombatState> combat) {
    Ref<CombatAction> action = make<CombatAction>();
    action->actor_instance_id = combat->player_actor->actor_instance_id;
    action->action_type = CombatAction::Type::WAIT;
    action->source_position = combat->player_actor->position;
    return action;
}

Ref<CombatAction> TestCombatTurnHead::_pass_action(Ref<CombatState> combat) {
    Ref<CombatAction> action = make<CombatAction>();
    action->actor_instance_id = combat->player_actor->actor_instance_id;
    action->action_type = CombatAction::Type::PASS;
    action->source_position = combat->player_actor->position;
    return action;
}

bool TestCombatTurnHead::_contains(TypedArray<String> messages, String keyword) {
    for (String message : messages) {
        if (message.contains(keyword)) {
            return true;
        }
    }
    return false;
}

// --- Wo der Abbau liegt (Z. 1100 statt Gegnerzuganfang) ---

// Prueft nur die HAEUFIGKEIT (ein Abbau je Runde), nicht die Reihenfolge --
// die belegt test_dungeon_stun_is_already_reduced_when_the_player_first_sees_it().
void TestCombatTurnHead::test_dungeon_buff_ticks_exactly_once_per_round() {
    Ref<DungeonCombatState> state = _dungeon_combat(7);
    CombatStatusEffectService::apply_buff(state->character, CombatStatusEffectService::EFFECT_SHIELD);
    assert_eq(state->character->active_effect_turns[CombatStatusEffectService::EFFECT_SHIELD], 13);
    state->attempt_unknown_command();
    assert_eq(
        state->character->active_effect_turns[CombatStatusEffectService::EFFECT_SHIELD], 12,
        "genau EIN Abbau je Runde -- am Anfang des naechsten Spielerzugs (Z. 1100)"_s);
}

void TestCombatTurnHead::test_dungeon_stun_ticks_exactly_once_per_blocked_turn() {
    Ref<DungeonCombatState> state = _dungeon_combat(11);
    CombatStatusEffectService::apply_player_stun(state->character, 3);
    state->skip_stunned_turn();
    assert_eq(state->character->stun_turns_remaining, 2, "genau ein Abbau je Runde"_s);
    state->skip_stunned_turn();
    assert_eq(state->character->stun_turns_remaining, 1);
    state->skip_stunned_turn();
    assert_false(state->is_player_stunned(), "danach gehoert der Zug wieder dem Spieler"_s);
}

void TestCombatTurnHead::test_dungeon_stun_is_already_reduced_when_the_player_first_sees_it() {
    // Z. 2410 wuerfelt `FNR(6)+1`, also 2..7. Z. 2490 kehrt nach Z. 1100
    // zurueck und baut sofort ab -- der Spieler sieht deshalb nie eine 7.
    // Genau das belegt, dass der Abbau am Anfang des SPIELERzugs steht: laege
    // er am Anfang des Gegnerzugs, bliebe der frisch gesetzte Wert stehen.
    // Ein einzelner Wurf beweist nichts (eine 3 bleibt auch ohne Abbau unter
    // 7). Erst das MAXIMUM ueber viele Betaeubungen trennt die beiden
    // Reihenfolgen: ohne den Abbau am Spielerzuganfang taucht irgendwann eine
    // 7 auf, mit ihm nie mehr als eine 6.
    Int highest = 0;
    Int samples = 0;
    for (Int seed_value = 0; seed_value < 40; ++seed_value) {
        Ref<CharacterData> character = _character(20, 0);
        character->dexterity = 0;  // Z. 2360: ein Geschicklichkeitswurf wehrt den Effekt sonst ab
        Ref<DungeonCombatState> state = make<DungeonCombatState>();
        // Index 26 = POLYPENPFLANZE, special_ability_id 2 (Betaeubung), Parade 0.
        assert_true(state->initialize(26, character, 3, _rng(seed_value + 1)));
        for (Int _i = 0; _i < 40; ++_i) {
            if (state->combat_finished) {
                break;
            }
            TypedArray<String> lines = state->attempt_unknown_command();
            if (_contains(lines, "BETÄUBT!"_s)) {
                samples += 1;
                highest = maxi(highest, character->stun_turns_remaining);
                break;
            }
        }
    }
    assert_true(samples >= 20, "zu wenige Betaeubungen fuer eine Aussage: %d"_s % samples);
    assert_eq(
        highest, DungeonCombatState::STUN_TURNS_MAX - 1, "der Wurf 2..7 ist beim ersten Blick des Spielers bereits um eins abgebaut"_s);
}

void TestCombatTurnHead::test_dungeon_freeze_time_skips_the_monster_turn_and_still_ticks() {
    // Z. 2002 springt zurueck auf Z. 1100 -- der Gegner handelt nicht, der
    // Zaehler laeuft trotzdem weiter.
    Ref<DungeonCombatState> state = _dungeon_combat(3);
    CombatStatusEffectService::apply_buff(state->character, CombatStatusEffectService::EFFECT_FREEZE_TIME);
    Int vitality_before = state->character->vitality;
    for (Int _i = 0; _i < 5; ++_i) {
        state->attempt_unknown_command();
    }
    assert_eq(state->character->vitality, vitality_before, "ZEIT GEFRIER. laesst den Gegnerzug ausfallen"_s);
    assert_eq(state->character->active_effect_turns[CombatStatusEffectService::EFFECT_FREEZE_TIME], 8);
}

// --- Astralregeneration mit eigenem Nenner (Z. 155/2005) ---

void TestCombatTurnHead::test_in_combat_astral_denominator_is_seven() {
    assert_eq(AstralService::IN_COMBAT_DENOMINATOR, 7, "Z. 155/2005 wuerfeln FNR(7)=7"_s);
    assert_eq(AstralService::OUTSIDE_COMBAT_DENOMINATOR, 3, "Z. 268 wuerfelt FNR(3)"_s);
}

void TestCombatTurnHead::test_in_combat_regeneration_respects_the_maximum() {
    Ref<CharacterData> character = _character();
    character->astral_energy = character->astral_energy_max;
    Ref<RandomNumberGenerator> rng = _rng(1);
    for (Int _i = 0; _i < 50; ++_i) {
        assert_false(AstralService::regenerate_in_combat(character, rng), "am Maximum darf nie regeneriert werden"_s);
    }
}

void TestCombatTurnHead::test_dungeon_monster_turn_regenerates_astral_eventually() {
    Ref<DungeonCombatState> state = _dungeon_combat(5);
    Int before = state->character->astral_energy;
    for (Int _i = 0; _i < 60; ++_i) {
        if (state->combat_finished) {
            break;
        }
        state->attempt_unknown_command();
    }
    assert_true(state->character->astral_energy > before, "ueber 60 Gegnerzuege muss die 1/7-Regeneration mindestens einmal greifen"_s);
}

void TestCombatTurnHead::test_frozen_monster_turn_never_regenerates_astral() {
    // Z. 2005 steht HINTER dem Absprung aus Z. 2002.
    Ref<DungeonCombatState> state = _dungeon_combat(5);
    CombatStatusEffectService::apply_buff(state->character, CombatStatusEffectService::EFFECT_FREEZE_TIME);
    Int before = state->character->astral_energy;
    for (Int _i = 0; _i < 12; ++_i) {
        state->attempt_unknown_command();
    }
    assert_eq(state->character->astral_energy, before, "uebersprungener Gegnerzug regeneriert nicht"_s);
}

// --- Nachladen im Dungeon (Z. 1300/1900/2000) ---

void TestCombatTurnHead::test_dungeon_ranged_weapon_fires_only_every_second_round() {
    Ref<CharacterData> character = _character();
    character->owned_weapon_ids = array_of<Int>({0, KURZBOGEN});
    character->equipped_weapon_id = KURZBOGEN;
    Ref<DungeonCombatState> state = _dungeon_combat(2, character);
    assert_eq(state->ranged_load_state, CombatAmmunitionService::LOADED, "Z. 1070 LD=2"_s);
    TypedArray<String> first = state->attack();
    assert_true(_contains(first, "ATTACKE MIT"_s), "die erste Runde darf schiessen"_s);
    TypedArray<String> second = state->attack();
    assert_true(_contains(second, "LADEN..."_s), "Z. 1300 -> 1900: die zweite Runde laedt nach"_s);
    assert_false(_contains(second, "ATTACKE MIT"_s), "die Nachladerunde meldet keinen Angriff"_s);
    TypedArray<String> third = state->attack();
    assert_true(_contains(third, "ATTACKE MIT"_s), "die dritte Runde darf wieder schiessen"_s);
}

void TestCombatTurnHead::test_dungeon_melee_weapon_never_reloads() {
    Ref<CharacterData> character = _character();
    character->owned_weapon_ids = array_of<Int>({0, DOLCH});
    character->equipped_weapon_id = DOLCH;
    Ref<DungeonCombatState> state = _dungeon_combat(2, character);
    for (Int i = 0; i < 4; ++i) {
        if (state->combat_finished) {
            break;
        }
        TypedArray<String> lines = state->attack();
        assert_false(_contains(lines, "LADEN..."_s), "Nahkampf kennt keine Nachladerunde (Durchgang %d)"_s % i);
    }
}

void TestCombatTurnHead::test_dungeon_magic_axe_is_ranged_without_reloading() {
    // Index 16 liegt ausserhalb des Bereichs aus Z. 1300 (11-15 und 17).
    Ref<CharacterData> character = _character();
    character->owned_weapon_ids = array_of<Int>({0, MAGISCHE_AXT});
    character->equipped_weapon_id = MAGISCHE_AXT;
    Ref<DungeonCombatState> state = _dungeon_combat(2, character);
    for (Int i = 0; i < 3; ++i) {
        if (state->combat_finished) {
            break;
        }
        assert_false(_contains(state->attack(), "LADEN..."_s), "MAGISCHE AXT laedt nie nach (Durchgang %d)"_s % i);
    }
}

void TestCombatTurnHead::test_dungeon_reload_round_still_gives_the_monster_its_turn() {
    // Z. 1900 faellt auf Z. 2000 durch -- die Nachladerunde ist eine volle Runde.
    Ref<CharacterData> character = _character();
    character->owned_weapon_ids = array_of<Int>({0, KURZBOGEN});
    character->equipped_weapon_id = KURZBOGEN;
    Ref<DungeonCombatState> state = _dungeon_combat(2, character);
    state->attack();
    Dictionary poison_before = state->character->active_effect_turns.duplicate();
    CombatStatusEffectService::apply_buff(state->character, CombatStatusEffectService::EFFECT_SHIELD);
    state->attack();
    assert_true(true);
    assert_eq(
        state->character->active_effect_turns[CombatStatusEffectService::EFFECT_SHIELD], 12,
        "auch die Nachladerunde durchlaeuft Gegnerzug und Zugkopf"_s);
}

// --- Der Taktikkampf kennt die beiden Abspruenge (Z. 153/154) ---

void TestCombatTurnHead::test_field_freeze_time_skips_the_whole_enemy_turn() {
    Ref<CombatState> combat = _field_combat(4);
    CombatStatusEffectService::apply_buff(combat->character, CombatStatusEffectService::EFFECT_FREEZE_TIME);
    Int vitality_before = combat->character->vitality;
    for (Int _i = 0; _i < 6; ++_i) {
        combat->apply_player_action(_wait_action(combat));
    }
    assert_eq(combat->character->vitality, vitality_before, "Z. 153: der Gegnerzug faellt komplett aus"_s);
    assert_true(combat->last_enemy_turn_messages.is_empty(), "ein ausgefallener Gegnerzug meldet nichts"_s);
}

void TestCombatTurnHead::test_field_agility_skips_every_second_enemy_turn() {
    // Z. 154: `IFJ/2>INT(J/2)` -- ungerader Restzaehler ueberspringt.
    Ref<CombatState> combat = _field_combat(4);
    CombatStatusEffectService::apply_buff(combat->character, CombatStatusEffectService::EFFECT_AGILITY);
    Int skipped = 0;
    for (Int _i = 0; _i < 10; ++_i) {
        combat->apply_player_action(_wait_action(combat));
        if (combat->last_enemy_turn_messages.is_empty() && combat->last_enemy_turn_sound_events.is_empty()) {
            skipped += 1;
        }
    }
    assert_true(skipped >= 4, "etwa jeder zweite Gegnerzug faellt aus, gezaehlt: %d"_s % skipped);
}

// --- Schild und Schutzschild im Taktikkampf (Z. 187/188) ---

void TestCombatTurnHead::test_field_shield_reduces_incoming_damage() {
    // Z. 188 `+SH*(PEEK(49279)=0)`: eine wahre Vergleichsoperation ist in
    // CBM-BASIC -1, der Schildwert wird also ABGEZOGEN.
    Ref<CharacterData> with_shield = _character(20, 0);
    with_shield->owned_weapon_ids = array_of<Int>({0, DOLCH});
    with_shield->equipped_weapon_id = DOLCH;
    with_shield->owned_shield_ids = array_of<Int>({1});
    EquipmentService::equip_shield(with_shield, 1);
    Ref<CombatState> shielded = _field_combat(9, with_shield);
    Ref<CharacterData> bare = _character(20, 0);
    bare->owned_weapon_ids = array_of<Int>({0, DOLCH});
    bare->equipped_weapon_id = DOLCH;
    Ref<CombatState> unshielded = _field_combat(9, bare);
    // Gleicher Seed, gleiche Wuerfe -- der einzige Unterschied ist der Schild.
    shielded->apply_player_action(_wait_action(shielded));
    unshielded->apply_player_action(_wait_action(unshielded));
    assert_true(unshielded->last_final_damage > 0, "ohne Schild muss Schaden entstanden sein"_s);
    assert_true(
        shielded->last_final_damage < unshielded->last_final_damage,
        "der Schild senkt den Schaden (%d mit, %d ohne)"_s % array({shielded->last_final_damage, unshielded->last_final_damage}));
}

void TestCombatTurnHead::test_field_schutzschild_doubles_the_armor_reduction() {
    // Z. 187 `ZZ=RS:IFPEEK(49284)THENZZ=ZZ+ZZ`.
    Ref<CharacterData> buffed = _character(20, 0);
    buffed->owned_armor_ids = array_of<Int>({0, 3});
    EquipmentService::equip_armor(buffed, 3);
    Ref<CombatState> with_buff = _field_combat(9, buffed);
    CombatStatusEffectService::apply_buff(with_buff->character, CombatStatusEffectService::EFFECT_SHIELD);
    Ref<CharacterData> plain = _character(20, 0);
    plain->owned_armor_ids = array_of<Int>({0, 3});
    EquipmentService::equip_armor(plain, 3);
    Ref<CombatState> without_buff = _field_combat(9, plain);
    with_buff->apply_player_action(_wait_action(with_buff));
    without_buff->apply_player_action(_wait_action(without_buff));
    assert_eq(with_buff->last_damage_reduction, without_buff->last_damage_reduction * 2, "SCHUTZSCHILD verdoppelt den Ruestungsabzug"_s);
}

// --- Kampfende raeumt alle sieben Zaehler ab (Z. 3/99) ---

void TestCombatTurnHead::test_field_victory_clears_every_counter() {
    Ref<CombatState> combat = _field_combat(6);
    CombatStatusEffectService::apply_buff(combat->character, CombatStatusEffectService::EFFECT_SHIELD);
    CombatStatusEffectService::apply_player_stun(combat->character, 5);
    for (Ref<CombatActorState> enemy : combat->enemy_actors) {
        enemy->current_vitality = 0;
    }
    combat->enemy_actors.clear();
    combat->apply_player_action(_pass_action(combat));
    assert_true(combat->victory, "Vorbedingung: der Kampf muss als Sieg enden"_s);
    assert_true(combat->character->active_effect_turns.is_empty(), "Z. 3 leert die vier Zauberzaehler"_s);
    assert_false(combat->character->stunned, "Z. 3 leert auch die Betaeubung"_s);
}

void TestCombatTurnHead::test_dungeon_escape_clears_every_counter() {
    Ref<DungeonCombatState> state = _dungeon_combat(8);
    CombatStatusEffectService::apply_buff(state->character, CombatStatusEffectService::EFFECT_AGILITY);
    CombatStatusEffectService::apply_player_stun(state->character, 4);
    state->flee();
    assert_true(state->escaped, "Vorbedingung: die Flucht muss gelingen"_s);
    assert_true(state->character->active_effect_turns.is_empty(), "Z. 1830 -> 99 leert die Zauberzaehler"_s);
    assert_false(state->character->stunned, "Z. 1830 -> 99 leert auch die Betaeubung"_s);
}

void TestCombatTurnHead::test_dungeon_victory_clears_every_counter() {
    Ref<DungeonCombatState> state = _dungeon_combat(8);
    CombatStatusEffectService::apply_buff(state->character, CombatStatusEffectService::EFFECT_SHIELD);
    state->monster_vitality = 1;
    for (Int _i = 0; _i < 12; ++_i) {
        if (state->combat_finished) {
            break;
        }
        state->attack();
    }
    assert_true(state->victory, "Vorbedingung: der Gegner muss fallen"_s);
    assert_true(state->character->active_effect_turns.is_empty(), "Z. 3200/3230 -> 99 leert die Zauberzaehler"_s);
}

// --- Die Leertaste im Dungeonkampf (Z. 1134) ---

void TestCombatTurnHead::test_dungeon_space_waits_instead_of_answering_wie_bitte() {
    Ref<DungeonCombatState> state = _dungeon_combat(10);
    TypedArray<String> lines = state->wait_turn();
    assert_eq(lines[0], "WARTEN..."_s, "Z. 1134 faellt in Z. 1110, nicht in Z. 1190"_s);
    assert_false(_contains(lines, "WIE BITTE"_s));
}

static const ClassBinder<TestCombatTurnHead> binder_TestCombatTurnHead(
    "TestCombatTurnHead", "res://tests/test_combat_turn_head.gd", [](ClassInfo& c) {
        c.test("test_dungeon_buff_ticks_exactly_once_per_round", &TestCombatTurnHead::test_dungeon_buff_ticks_exactly_once_per_round);
        c.test(
            "test_dungeon_stun_ticks_exactly_once_per_blocked_turn",
            &TestCombatTurnHead::test_dungeon_stun_ticks_exactly_once_per_blocked_turn);
        c.test(
            "test_dungeon_stun_is_already_reduced_when_the_player_first_sees_it",
            &TestCombatTurnHead::test_dungeon_stun_is_already_reduced_when_the_player_first_sees_it);
        c.test(
            "test_dungeon_freeze_time_skips_the_monster_turn_and_still_ticks",
            &TestCombatTurnHead::test_dungeon_freeze_time_skips_the_monster_turn_and_still_ticks);
        c.test("test_in_combat_astral_denominator_is_seven", &TestCombatTurnHead::test_in_combat_astral_denominator_is_seven);
        c.test("test_in_combat_regeneration_respects_the_maximum", &TestCombatTurnHead::test_in_combat_regeneration_respects_the_maximum);
        c.test(
            "test_dungeon_monster_turn_regenerates_astral_eventually",
            &TestCombatTurnHead::test_dungeon_monster_turn_regenerates_astral_eventually);
        c.test("test_frozen_monster_turn_never_regenerates_astral", &TestCombatTurnHead::test_frozen_monster_turn_never_regenerates_astral);
        c.test(
            "test_dungeon_ranged_weapon_fires_only_every_second_round",
            &TestCombatTurnHead::test_dungeon_ranged_weapon_fires_only_every_second_round);
        c.test("test_dungeon_melee_weapon_never_reloads", &TestCombatTurnHead::test_dungeon_melee_weapon_never_reloads);
        c.test(
            "test_dungeon_magic_axe_is_ranged_without_reloading", &TestCombatTurnHead::test_dungeon_magic_axe_is_ranged_without_reloading);
        c.test(
            "test_dungeon_reload_round_still_gives_the_monster_its_turn",
            &TestCombatTurnHead::test_dungeon_reload_round_still_gives_the_monster_its_turn);
        c.test("test_field_freeze_time_skips_the_whole_enemy_turn", &TestCombatTurnHead::test_field_freeze_time_skips_the_whole_enemy_turn);
        c.test("test_field_agility_skips_every_second_enemy_turn", &TestCombatTurnHead::test_field_agility_skips_every_second_enemy_turn);
        c.test("test_field_shield_reduces_incoming_damage", &TestCombatTurnHead::test_field_shield_reduces_incoming_damage);
        c.test(
            "test_field_schutzschild_doubles_the_armor_reduction",
            &TestCombatTurnHead::test_field_schutzschild_doubles_the_armor_reduction);
        c.test("test_field_victory_clears_every_counter", &TestCombatTurnHead::test_field_victory_clears_every_counter);
        c.test("test_dungeon_escape_clears_every_counter", &TestCombatTurnHead::test_dungeon_escape_clears_every_counter);
        c.test("test_dungeon_victory_clears_every_counter", &TestCombatTurnHead::test_dungeon_victory_clears_every_counter);
        c.test(
            "test_dungeon_space_waits_instead_of_answering_wie_bitte",
            &TestCombatTurnHead::test_dungeon_space_waits_instead_of_answering_wie_bitte);
    });

}  // namespace ddd
