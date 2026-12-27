// Uebersetzt aus tests/test_dungeon_3d_turn_processor.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/death/death_cause_data.h"
#include "game/dungeon3d/dungeon_cell_data.h"
#include "game/dungeon3d/dungeon_door_service.h"
#include "game/dungeon3d/dungeon_encounter_service.h"
#include "game/dungeon3d/dungeon_item_use_service.h"
#include "game/dungeon3d/dungeon_level_data.h"
#include "game/dungeon3d/dungeon_map_data.h"
#include "game/dungeon3d/dungeon_movement_service.h"
#include "game/dungeon3d/dungeon_runtime_state.h"
#include "game/dungeon3d/dungeon_transition_service.h"
#include "game/dungeon3d/dungeon_trap_data.h"
#include "game/dungeon3d/dungeon_turn_processor.h"
#include "game/dungeon3d/dungeon_turn_result.h"
#include "game/loot/gold_service.h"
#include "game/quests/game_flag_state.h"
#include "game/quests/quest_item_state.h"
#include "game/quests/world_flag_catalog.h"
#include "game/world/world_turn_result.h"

namespace ddd {

// Stufe 16: Tests fuer DungeonTurnProcessor (Turn-Reihenfolge, siehe
// docs/original_3d_dungeon_movement_and_turn_order.md Abschnitt 2 und
// docs/dungeon3d_architecture.md Abschnitt 4).
class TestDungeon3dTurnProcessor : public McpTestSuite {
    DDD_CLASS(TestDungeon3dTurnProcessor, McpTestSuite)
public:
    // Misst die tatsaechliche Ausloeserate beider Wuerfe bei gegebenem
    // Nenner. Fester Seed, also deterministisch -- kein Flakiness-Risiko und
    // trotzdem 20 000 Ziehungen.
    static constexpr Int _PROBABILITY_TRIALS = 20000;

    String suite_name() override;
    Ref<DungeonLevelData> _flat_level(Int level_index, Int tile_code, Int width = 3, Int height = 3);
    Ref<DungeonMapData> _make_map(TypedArray<Ref<DungeonLevelData>> levels, Int exit_level_index = -1);
    Ref<CharacterData> _character();
    Ref<RandomNumberGenerator> _zero_chance_rng();
    void test_blocked_forward_move_reports_blocked_and_does_not_advance();
    void test_wait_action_produces_no_move_no_turn_no_side_effects();
    void test_unknown_action_reports_wie_bitte();
    void test_climb_delegates_to_transition_service_and_reports_exit();
    void test_the_climb_lines_are_yellow_after_the_action_word();
    void test_search_delegates_to_door_service();
    void test_last_result_is_tracked_on_the_processor();
    void test_hunger_damage_can_occur_during_any_dungeon_turn_when_food_is_zero();
    void test_poison_damage_can_occur_after_a_forward_step_when_poisoned();
    void test_poison_damage_never_occurs_without_a_forward_step();
    void test_no_poison_or_hunger_damage_when_character_is_healthy_and_fed();
    void test_hunger_death_is_reported_after_the_action_of_the_same_turn();
    Vector2 _measured_rates(Int trap_denominator, Int encounter_denominator);
    void test_the_treasure_cave_uses_its_own_denominators();
    void test_castle_kroloc_uses_its_own_denominators();
    void test_castle_kroloc_triggers_strictly_less_often_than_the_treasure_cave();
    void test_the_default_denominators_are_the_treasure_cave_ones();
    Ref<DungeonLevelData> _level_with_locked_cell();
    Ref<QuestItemState> _quest_item_state();
    Ref<GameFlagState> _flag_state();
    void test_entering_locked_cell_shows_room_text_and_grants_gold_once();
    void test_entering_locked_cell_after_shard_taken_shows_no_text();
    void test_turn_about_on_locked_cell_leaves_room_instead_of_turning();
    void test_turn_about_elsewhere_still_turns_normally();
    void test_process_use_item_drac_opens_door_and_ticks_world_turn();
    void test_process_use_item_floe_reports_granted_crystal_shard();
    Ref<DungeonLevelData> _wall_level_for_174();
    void test_every_movement_key_names_its_action();
    void test_the_action_word_stands_above_the_collision_message();
    void test_on_the_door_cell_three_of_the_four_keys_are_refused();
    void test_the_about_turn_still_leaves_the_room();
    void test_searching_without_the_armour_no_longer_opens_the_treasure_door();
    void test_the_claw_still_opens_it();
    void test_the_kroloc_crypt_keeps_its_search_only_door();
    void test_the_treasure_room_gold_is_capped();
    void test_an_encounter_skips_the_turn_head();
};

String TestDungeon3dTurnProcessor::suite_name() {
    return "dungeon_3d_turn_processor"_s;
}

Ref<DungeonLevelData> TestDungeon3dTurnProcessor::_flat_level(Int level_index, Int tile_code, Int width, Int height) {
    Ref<DungeonLevelData> level = make<DungeonLevelData>(level_index, level_index + 1, width, height);
    TypedArray<Ref<DungeonCellData>> cells;
    for (Int row = 0, row_end = height; row < row_end; ++row) {
        for (Int col = 0, col_end = width; col < col_end; ++col) {
            cells.append(make<DungeonCellData>(tile_code, row, col));
        }
    }
    level->cells = cells;
    return level;
}

Ref<DungeonMapData> TestDungeon3dTurnProcessor::_make_map(TypedArray<Ref<DungeonLevelData>> levels, Int exit_level_index) {
    Ref<DungeonMapData> map_data = make<DungeonMapData>();
    map_data->id = "test_dungeon"_s;
    map_data->levels = levels;
    map_data->exit_level_index = exit_level_index;
    return map_data;
}

Ref<CharacterData> TestDungeon3dTurnProcessor::_character() {
    Ref<CharacterData> character = make<CharacterData>();
    character->vitality = 100;
    character->dexterity = 10;
    character->gold = 0;
    character->level = 1;
    // Nahrung > 0 und Giftfaktor 0 (Standardwerte), damit der nach JEDER
    // Aktion mitlaufende Rundenkopf (siehe dungeon_turn_processor.gd) in den
    // uebrigen, davon unabhaengigen Tests dieser Datei keine ungewollten
    // Seiteneffekte (Vitalitaetsverlust) erzeugt -- reale Nahrungsknappheit
    // wird gezielt in den dedizierten Gift-/Hunger-Tests unten simuliert.
    character->food = 99;
    return character;
}

Ref<RandomNumberGenerator> TestDungeon3dTurnProcessor::_zero_chance_rng() {
    // FNR-Nachbildung ist `randi_range(1,N)==1` -- ein Wert > N Moeglichkeiten
    // kann per Definition nie 1 sein, wenn wir stattdessen direkt pruefen,
    // dass ein Wurf mit garantiert hohem Ergebnis fehlschlaegt, ist das
    // RNG-implementierungsabhaengig. Stattdessen: seedbasierte RNG fuer
    // reproduzierbare Einzeltests, kombiniert mit Wiederholung dort, wo
    // Determinismus nicht praktikabel ist (siehe test_trap_and_encounter_
    // probabilities_are_approximately_correct unten).
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(1);
    return rng;
}

void TestDungeon3dTurnProcessor::test_blocked_forward_move_reports_blocked_and_does_not_advance() {
    Ref<DungeonLevelData> level = _flat_level(0, DungeonCellData::WALL, 1, 1);
    Ref<DungeonMapData> map_data = _make_map(array_of<Ref<DungeonLevelData>>({level}));
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    state->level_index = 0;
    state->row = 0;
    state->col = 0;
    Ref<DungeonTurnProcessor> processor = make<DungeonTurnProcessor>();
    Ref<DungeonTurnResult> result = [&] {
        const Ref<DungeonMapData> part1 = map_data;
        const Ref<DungeonRuntimeState> part2 = state;
        const Ref<CharacterData> part3 = _character();
        const Int part4 = DungeonTurnProcessor::Action::MOVE_FORWARD;
        const Ref<RandomNumberGenerator> part5 = _zero_chance_rng();
        return processor->process_action(part1, part2, part3, part4, part5);
    }();
    assert_true(result->blocked);
    assert_false(result->moved);
    assert_true(result->messages.has(DungeonMovementService::MSG_WALL));
}

void TestDungeon3dTurnProcessor::test_wait_action_produces_no_move_no_turn_no_side_effects() {
    Ref<DungeonLevelData> level = _flat_level(0, DungeonCellData::FREE, 1, 1);
    Ref<DungeonMapData> map_data = _make_map(array_of<Ref<DungeonLevelData>>({level}));
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    Ref<DungeonTurnProcessor> processor = make<DungeonTurnProcessor>();
    Ref<DungeonTurnResult> result = [&] {
        const Ref<DungeonMapData> part1 = map_data;
        const Ref<DungeonRuntimeState> part2 = state;
        const Ref<CharacterData> part3 = _character();
        const Int part4 = DungeonTurnProcessor::Action::WAIT;
        const Ref<RandomNumberGenerator> part5 = _zero_chance_rng();
        return processor->process_action(part1, part2, part3, part4, part5);
    }();
    assert_false(result->moved);
    assert_false(result->turned);
    assert_true(result->trap_result == nullptr);
    assert_true(result->encounter == nullptr);
    assert_true(result->messages.has(DungeonTurnProcessor::MSG_WAIT));
}

void TestDungeon3dTurnProcessor::test_unknown_action_reports_wie_bitte() {
    Ref<DungeonLevelData> level = _flat_level(0, DungeonCellData::FREE, 1, 1);
    Ref<DungeonMapData> map_data = _make_map(array_of<Ref<DungeonLevelData>>({level}));
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    Ref<DungeonTurnProcessor> processor = make<DungeonTurnProcessor>();
    Ref<DungeonTurnResult> result = [&] {
        const Ref<DungeonMapData> part1 = map_data;
        const Ref<DungeonRuntimeState> part2 = state;
        const Ref<CharacterData> part3 = _character();
        const Ref<RandomNumberGenerator> part5 = _zero_chance_rng();
        return processor->process_action(part1, part2, part3, 9999, part5);
    }();
    assert_true(result->messages.has(DungeonTurnProcessor::MSG_UNKNOWN_COMMAND));
}

void TestDungeon3dTurnProcessor::test_climb_delegates_to_transition_service_and_reports_exit() {
    Ref<DungeonLevelData> level = _flat_level(0, DungeonCellData::LADDER_UP, 1, 1);
    Ref<DungeonMapData> map_data = _make_map(array_of<Ref<DungeonLevelData>>({level}), -1);
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    state->level_index = 0;
    state->row = 0;
    state->col = 0;
    state->is_active = true;
    Ref<DungeonTurnProcessor> processor = make<DungeonTurnProcessor>();
    Ref<DungeonTurnResult> result = [&] {
        const Ref<DungeonMapData> part1 = map_data;
        const Ref<DungeonRuntimeState> part2 = state;
        const Ref<CharacterData> part3 = _character();
        const Int part4 = DungeonTurnProcessor::Action::CLIMB;
        const Ref<RandomNumberGenerator> part5 = _zero_chance_rng();
        return processor->process_action(part1, part2, part3, part4, part5);
    }();
    assert_true(result->exited_to_overworld);
    assert_false(state->is_active);
}

// Z. 910 `{9E}` gilt bis zum `{05}` in Z. 930: nur KLETTERN bleibt weiss
// (Nr. 375).
void TestDungeon3dTurnProcessor::test_the_climb_lines_are_yellow_after_the_action_word() {
    Ref<DungeonMapData> map_data = _make_map(array_of<Ref<DungeonLevelData>>({_flat_level(0, DungeonCellData::LADDER_UP, 1, 1)}), -1);
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    state->is_active = true;
    Ref<DungeonTurnResult> result = [&] {
        const Ref<DungeonMapData> part1 = map_data;
        const Ref<DungeonRuntimeState> part2 = state;
        const Ref<CharacterData> part3 = _character();
        const Int part4 = DungeonTurnProcessor::Action::CLIMB;
        const Ref<RandomNumberGenerator> part5 = _zero_chance_rng();
        return make<DungeonTurnProcessor>()->process_action(part1, part2, part3, part4, part5);
    }();
    Int first = result->messages.find(DungeonTransitionService::MSG_CLIMB_ACTION);
    assert_true(first >= 0, "KLETTERN fehlt"_s);
    assert_false(result->message_color_indices.has(first), "das Aktionswort ist weiss"_s);
    for (Int index = first + 1, index_end = first + 4; index < index_end; ++index) {
        assert_eq(result->message_color_indices.get(index), DungeonTurnResult::COLOR_YELLOW, result->messages[index]);
    }
}

void TestDungeon3dTurnProcessor::test_search_delegates_to_door_service() {
    Ref<DungeonLevelData> level = make<DungeonLevelData>(0, 1, 2, 1);
    level->cells = array_of<Ref<DungeonCellData>>(
        {make<DungeonCellData>(DungeonCellData::FREE, 0, 0), make<DungeonCellData>(DungeonCellData::DOOR, 0, 1)});
    Ref<DungeonMapData> map_data = _make_map(array_of<Ref<DungeonLevelData>>({level}));
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    state->row = 0;
    state->col = 0;
    state->facing = DungeonRuntimeState::Facing::EAST;
    Ref<DungeonTurnProcessor> processor = make<DungeonTurnProcessor>();
    Ref<DungeonTurnResult> result = [&] {
        const Ref<DungeonMapData> part1 = map_data;
        const Ref<DungeonRuntimeState> part2 = state;
        const Ref<CharacterData> part3 = _character();
        const Int part4 = DungeonTurnProcessor::Action::SEARCH;
        const Ref<RandomNumberGenerator> part5 = _zero_chance_rng();
        return processor->process_action(part1, part2, part3, part4, part5);
    }();
    assert_true(result->messages.has(DungeonDoorService::MSG_FOUND_SECRET_LINES()[1]));
    assert_true(state->door_pass_flag);
}

void TestDungeon3dTurnProcessor::test_last_result_is_tracked_on_the_processor() {
    Ref<DungeonLevelData> level = _flat_level(0, DungeonCellData::FREE, 1, 1);
    Ref<DungeonMapData> map_data = _make_map(array_of<Ref<DungeonLevelData>>({level}));
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    Ref<DungeonTurnProcessor> processor = make<DungeonTurnProcessor>();
    Ref<DungeonTurnResult> result = [&] {
        const Ref<DungeonMapData> part1 = map_data;
        const Ref<DungeonRuntimeState> part2 = state;
        const Ref<CharacterData> part3 = _character();
        const Int part4 = DungeonTurnProcessor::Action::WAIT;
        const Ref<RandomNumberGenerator> part5 = _zero_chance_rng();
        return processor->process_action(part1, part2, part3, part4, part5);
    }();
    assert_eq(processor->last_result, result);
}

// Stufe 18 (DeathFlow im Dungeon): Gift und Hunger wirken auch in der
// Schatzhoehle, nicht nur auf der Weltkarte (siehe dungeon_turn_processor.gd,
// wiederverwendet WorldTurnProcessor). Statistischer Nachweis ueber mehrere
// Versuche, da die zugrunde liegende 1-zu-3-Chance nicht ohne Kenntnis eines
// passenden Seeds in einem einzigen Aufruf erzwingbar ist (siehe
// docs/original_3d_dungeon_movement_and_turn_order.md Abschnitt 3).
void TestDungeon3dTurnProcessor::test_hunger_damage_can_occur_during_any_dungeon_turn_when_food_is_zero() {
    Ref<DungeonLevelData> level = _flat_level(0, DungeonCellData::FREE, 1, 1);
    Ref<DungeonMapData> map_data = _make_map(array_of<Ref<DungeonLevelData>>({level}));
    Ref<CharacterData> character = _character();
    character->food = 0;
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(7);
    Ref<DungeonTurnProcessor> processor = make<DungeonTurnProcessor>();
    bool any_hit = false;
    for (Int i = 0; i < 300; ++i) {
        Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
        character->vitality = 100;
        Ref<DungeonTurnResult> result = processor->process_action(map_data, state, character, DungeonTurnProcessor::Action::WAIT, rng);
        if (result->hunger_damage_applied) {
            any_hit = true;
            break;
        }
    }
    assert_true(any_hit, "Hungerschaden muesste bei Nahrung=0 ueber mehrere Zuege irgendwann auftreten"_s);
}

// twnm/twnp Z. 100: `IFPEEK(49245)THENIFFNR(3)=1ANDU$="@"THENGOSUB3250` --
// der Giftwurf haengt an der Vorwaertstaste. Ein 3x3-Feld ohne Waende, damit
// der Schritt gelingt.
void TestDungeon3dTurnProcessor::test_poison_damage_can_occur_after_a_forward_step_when_poisoned() {
    Ref<DungeonLevelData> level = _flat_level(0, DungeonCellData::FREE, 3, 3);
    Ref<DungeonMapData> map_data = _make_map(array_of<Ref<DungeonLevelData>>({level}));
    Ref<CharacterData> character = _character();
    character->poison_level = 5;
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(7);
    Ref<DungeonTurnProcessor> processor = make<DungeonTurnProcessor>();
    bool any_hit = false;
    for (Int i = 0; i < 300; ++i) {
        Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
        state->row = 1;
        state->col = 1;
        character->vitality = 100;
        Ref<DungeonTurnResult> result =
            processor->process_action(map_data, state, character, DungeonTurnProcessor::Action::MOVE_FORWARD, rng);
        if (result->poison_damage_applied) {
            any_hit = true;
            break;
        }
    }
    assert_true(any_hit, "Giftschaden muesste nach Vorwaertsschritten irgendwann auftreten"_s);
}

// KORREKTUR 2026-08-11: hier stand vorher das Gegenteil ("kann bei JEDER
// Aktion auftreten"), begruendet mit einer "dokumentierten Vereinfachung".
// Z. 100 fragt `U$="@"` ab -- Drehen, Warten, Klettern, Suchen und die
// Menuetasten wuerfeln kein Gift. 300 Zuege ohne einen einzigen Treffer sind
// bei einer 1-zu-3-Chance ein hinreichender Nachweis.
void TestDungeon3dTurnProcessor::test_poison_damage_never_occurs_without_a_forward_step() {
    Ref<DungeonLevelData> level = _flat_level(0, DungeonCellData::FREE, 3, 3);
    Ref<DungeonMapData> map_data = _make_map(array_of<Ref<DungeonLevelData>>({level}));
    Ref<CharacterData> character = _character();
    character->poison_level = 9;
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(7);
    Ref<DungeonTurnProcessor> processor = make<DungeonTurnProcessor>();
    Array actions = array(
        {DungeonTurnProcessor::Action::WAIT, DungeonTurnProcessor::Action::TURN_LEFT, DungeonTurnProcessor::Action::TURN_RIGHT,
         DungeonTurnProcessor::Action::TURN_ABOUT, DungeonTurnProcessor::Action::SEARCH});
    for (Int i = 0; i < 300; ++i) {
        Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
        state->row = 1;
        state->col = 1;
        character->vitality = 100;
        Int action = actions[imod(i, actions.size())].to<Int>();
        Ref<DungeonTurnResult> result = processor->process_action(map_data, state, character, action, rng);
        assert_false(result->poison_damage_applied, "Gift darf ohne Vorwaertstaste nicht wuerfeln"_s);
        assert_eq(character->vitality, 100);
    }
}

void TestDungeon3dTurnProcessor::test_no_poison_or_hunger_damage_when_character_is_healthy_and_fed() {
    Ref<DungeonLevelData> level = _flat_level(0, DungeonCellData::FREE, 1, 1);
    Ref<DungeonMapData> map_data = _make_map(array_of<Ref<DungeonLevelData>>({level}));
    Ref<CharacterData> character = _character();  // food=99, poison_level=0 (Standard)
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(7);
    Ref<DungeonTurnProcessor> processor = make<DungeonTurnProcessor>();
    for (Int i = 0; i < 50; ++i) {
        Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
        Ref<DungeonTurnResult> result = processor->process_action(map_data, state, character, DungeonTurnProcessor::Action::WAIT, rng);
        assert_false(result->poison_damage_applied);
        assert_false(result->hunger_damage_applied);
    }
}

// Stufe 18: der Hungertod wird gemeldet. Die Aktion dieses Zuges ist dabei
// bereits ausgefuehrt -- der Rundenkopf wird ueber das `GOTO100` am ENDE der
// Aktion erreicht (Z. 250), er kann sie also nicht mehr verhindern. Dass
// danach keine weitere Eingabe mehr angenommen wird, sperrt der Controller
// (`_is_transitioning`, siehe Dungeon3DController._handle_turn_death()).
//
// KORREKTUR 2026-08-11: der Test hiess
// "..._prevents_further_action_processing_in_the_same_turn" und erwartete
// `moved == false`. Das war eine Folge der frueheren Umsetzung (Tick VOR der
// Aktion), nicht des Originals.
void TestDungeon3dTurnProcessor::test_hunger_death_is_reported_after_the_action_of_the_same_turn() {
    Ref<DungeonLevelData> level = _flat_level(0, DungeonCellData::FREE, 3, 3);
    Ref<DungeonMapData> map_data = _make_map(array_of<Ref<DungeonLevelData>>({level}));
    Ref<CharacterData> character = _character();
    character->food = 0;
    character->vitality = 1;
    Ref<DungeonTurnProcessor> processor = make<DungeonTurnProcessor>();
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    Ref<DungeonTurnResult> death_result;
    for (Int i = 0; i < 300; ++i) {
        rng->set_seed(i + 1);
        Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
        state->row = 1;
        state->col = 1;
        character->vitality = 1;
        Ref<DungeonTurnResult> result =
            processor->process_action(map_data, state, character, DungeonTurnProcessor::Action::MOVE_FORWARD, rng);
        if (result->is_dead) {
            death_result = result;
            break;
        }
    }
    assert_true(death_result != nullptr, "ein Todesfall durch Hunger sollte innerhalb von 300 Versuchen auftreten"_s);
    assert_eq(death_result->death_cause, DeathCauseData::Cause::STARVATION);
    assert_true(death_result->moved, "der Rundenkopf folgt der Aktion, er verhindert sie nicht"_s);
    assert_true(
        death_result->turn_head_messages.has(WorldTurnResult::HUNGER_DAMAGE_MESSAGE),
        "der toedliche Zug nennt erst seine Ursache (Z. 3282 druckt vor Z. 3260)"_s);
}

Vector2 TestDungeon3dTurnProcessor::_measured_rates(Int trap_denominator, Int encounter_denominator) {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(42);
    Int trap_hits = 0;
    Int encounter_hits = 0;
    for (Int i = 0; i < _PROBABILITY_TRIALS; ++i) {
        if (DungeonTrapData::should_trigger(rng, trap_denominator)) {
            trap_hits += 1;
        }
        if (DungeonEncounterService::should_trigger(rng, encounter_denominator)) {
            encounter_hits += 1;
        }
    }
    return Vector2(double(trap_hits) / _PROBABILITY_TRIALS, double(encounter_hits) / _PROBABILITY_TRIALS);
}

// Die beiden 3D-Dungeons haben **verschiedene** Nenner:
//
//   twnm Z. 230 `IFFNR(6)=1GOTO5200`   Z. 240 `IFFNR(4)=1THEN...`
//   twnp Z. 230 `IFFNR(7)=1GOTO5200`   Z. 240 `IFFNR(5)=1THEN...`
//
// Bis zum 2026-08-22 stand hier ein Fenster von 0,10 bis 0,24 fuer die
// Falle und 0,17 bis 0,33 fuer die Begegnung (Abweichung Nr. 157). Durch
// das erste passen 1/5, 1/7, 1/8 und 1/9, durch das zweite 1/5 und 1/3 --
// **beide Kroloc-Nenner kamen also durch das Schatzhoehlen-Fenster**. Der
// Test konnte die zwei Treiber nicht auseinanderhalten, obwohl genau das
// ihr dokumentierter Unterschied ist. Die Fenster sind jetzt eng genug,
// dass sie sich nicht mehr ueberlappen.
void TestDungeon3dTurnProcessor::test_the_treasure_cave_uses_its_own_denominators() {
    Vector2 rates = _measured_rates(6, 4);
    assert_true(rates.x > 0.160 && rates.x < 0.174, "Fallenrate 1/6, gemessen %f"_s % rates.x);
    assert_true(rates.y > 0.243 && rates.y < 0.258, "Begegnungsrate 1/4, gemessen %f"_s % rates.y);
}

void TestDungeon3dTurnProcessor::test_castle_kroloc_uses_its_own_denominators() {
    Vector2 rates = _measured_rates(7, 5);
    assert_true(rates.x > 0.135 && rates.x < 0.149, "Fallenrate 1/7, gemessen %f"_s % rates.x);
    assert_true(rates.y > 0.194 && rates.y < 0.208, "Begegnungsrate 1/5, gemessen %f"_s % rates.y);
}

// Bewegliches Pruefmass zu den beiden Tests darueber: die Fenster sind
// nur dann eine Aussage, wenn sie sich nicht ueberschneiden. Der Test
// verlangt deshalb ausdruecklich, dass Burg Kroloc **seltener** ausloest
// als die Schatzhoehle -- und dass keines der vier Fenster den Wert des
// jeweils anderen Treibers enthaelt.
void TestDungeon3dTurnProcessor::test_castle_kroloc_triggers_strictly_less_often_than_the_treasure_cave() {
    Vector2 cave = _measured_rates(6, 4);
    Vector2 castle = _measured_rates(7, 5);
    assert_true(castle.x < cave.x, "Falle: %f muss unter %f liegen"_s % array({castle.x, cave.x}));
    assert_true(castle.y < cave.y, "Begegnung: %f muss unter %f liegen"_s % array({castle.y, cave.y}));
    assert_false(castle.x > 0.160 && castle.x < 0.174, "das Schatzhoehlen-Fenster darf die Kroloc-Fallenrate nicht enthalten"_s);
    assert_false(castle.y > 0.243 && castle.y < 0.258, "das Schatzhoehlen-Fenster darf die Kroloc-Begegnungsrate nicht enthalten"_s);
}

// Und die Vorgabe selbst: der Standardnenner ist der der Schatzhoehle.
// Ohne diesen Test koennte der Standard auf 7 wandern, ohne dass die
// beiden Messtests es merken -- sie geben ihren Nenner ja mit.
void TestDungeon3dTurnProcessor::test_the_default_denominators_are_the_treasure_cave_ones() {
    assert_eq(DungeonTrapData::TRAP_CHANCE_DENOMINATOR, 6, "twnm Z. 230 FNR(6)"_s);
    assert_eq(DungeonEncounterService::ENCOUNTER_CHANCE_DENOMINATOR, 4, "twnm Z. 240 FNR(4)"_s);
}

// Stufe (Kristallsplitter-Bonusraum, siehe
// docs/crystal_shard_bonus_room_original_analysis.md Abschnitt 2.3):
// Tests fuer den Schatzlager-Raumeintritt (Tile 5) und die BENUTZE-
// Integration ueber DungeonTurnProcessor.

Ref<DungeonLevelData> TestDungeon3dTurnProcessor::_level_with_locked_cell() {
    Ref<DungeonLevelData> level = make<DungeonLevelData>(0, 1, 3, 1);
    level->cells = array_of<Ref<DungeonCellData>>(
        {make<DungeonCellData>(DungeonCellData::FREE, 0, 0), make<DungeonCellData>(DungeonCellData::LOCKED, 0, 1),
         make<DungeonCellData>(DungeonCellData::WALL, 0, 2)});
    return level;
}

Ref<QuestItemState> TestDungeon3dTurnProcessor::_quest_item_state() {
    Ref<QuestItemState> quest_item_state = make<QuestItemState>();
    quest_item_state->load_default();
    return quest_item_state;
}

Ref<GameFlagState> TestDungeon3dTurnProcessor::_flag_state() {
    Ref<WorldFlagCatalog> catalog = make<WorldFlagCatalog>();
    catalog->load_default();
    Ref<GameFlagState> flag_state = make<GameFlagState>();
    flag_state->configure(catalog);
    return flag_state;
}

void TestDungeon3dTurnProcessor::test_entering_locked_cell_shows_room_text_and_grants_gold_once() {
    Ref<DungeonLevelData> level = _level_with_locked_cell();
    Ref<DungeonMapData> map_data = _make_map(array_of<Ref<DungeonLevelData>>({level}));
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    state->row = 0;
    state->col = 0;
    state->facing = DungeonRuntimeState::Facing::EAST;
    state->door_pass_flag = true;  // Tuer wurde zuvor per BENUTZE DRAC geoeffnet
    // G64 Z. 5420 `JJ=1` (Abweichung Nr. 175): nur der Schein AUS DER
    // KLAUE laesst durch -- der aus dem SUCHEN nicht.
    state->door_pass_from_claw = true;
    Ref<CharacterData> character = _character();
    Ref<QuestItemState> quest_item_state = _quest_item_state();
    Ref<GameFlagState> flag_state = _flag_state();
    Ref<DungeonTurnProcessor> processor = make<DungeonTurnProcessor>();
    Ref<DungeonTurnResult> result = processor->process_action(
        map_data, state, character, DungeonTurnProcessor::Action::MOVE_FORWARD, _zero_chance_rng(), quest_item_state, flag_state);
    assert_true(result->moved);
    assert_true(result->messages.has(DungeonTurnProcessor::MSG_TREASURE_ROOM_ENTER));
    assert_true(result->messages.has(DungeonTurnProcessor::MSG_TREASURE_ROOM_GOLD));
    assert_eq(result->gold_found, 500);
    assert_eq(character->gold, 500);
    assert_true(flag_state->has_flag(DungeonTurnProcessor::TREASURE_ROOM_GOLD_FLAG));
    // kein Fallen-/Begegnungscheck fuer diesen Schritt (Original Zeile 225 GOTO5600)
    assert_true(result->trap_result == nullptr);
    assert_true(result->encounter == nullptr);
    // Zweites Betreten: Gold nicht erneut, Splitterhinweis bleibt (Splitter noch nicht genommen).
    state->row = 0;
    state->col = 0;
    state->door_pass_flag = true;
    state->door_pass_from_claw = true;
    Ref<DungeonTurnResult> second = processor->process_action(
        map_data, state, character, DungeonTurnProcessor::Action::MOVE_FORWARD, _zero_chance_rng(), quest_item_state, flag_state);
    assert_true(second->messages.has(DungeonTurnProcessor::MSG_TREASURE_ROOM_ENTER));
    assert_false(second->messages.has(DungeonTurnProcessor::MSG_TREASURE_ROOM_GOLD));
    assert_true(second->messages.has(DungeonTurnProcessor::MSG_TREASURE_ROOM_SHARD_HINT_2));
    assert_eq(character->gold, 500);
    // Abweichung Nr. 242: Z. 5621 zeichnet den Splitter an der Decke, BEVOR
    // sie "ES IST DER KRISTALLSPLITTER" druckt. Text und Bild gehoeren
    // zusammen -- geprueft wird deshalb die Kopplung, nicht nur das Flag.
    assert_true(second->crystal_shard_on_ceiling, "der Hinweistext steht, das Bild dazu fehlt"_s);
    assert_eq(
        second->crystal_shard_on_ceiling, second->messages.has(DungeonTurnProcessor::MSG_TREASURE_ROOM_SHARD_HINT_2),
        "Bild und Text kommen gemeinsam oder gar nicht"_s);
}

void TestDungeon3dTurnProcessor::test_entering_locked_cell_after_shard_taken_shows_no_text() {
    Ref<DungeonLevelData> level = _level_with_locked_cell();
    Ref<DungeonMapData> map_data = _make_map(array_of<Ref<DungeonLevelData>>({level}));
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    state->row = 0;
    state->col = 0;
    state->facing = DungeonRuntimeState::Facing::EAST;
    state->door_pass_flag = true;
    state->door_pass_from_claw = true;
    Ref<CharacterData> character = _character();
    Ref<QuestItemState> quest_item_state = _quest_item_state();
    quest_item_state->grant_quest_item("crystal_shard"_s);
    Ref<GameFlagState> flag_state = _flag_state();
    Ref<DungeonTurnProcessor> processor = make<DungeonTurnProcessor>();
    Ref<DungeonTurnResult> result = processor->process_action(
        map_data, state, character, DungeonTurnProcessor::Action::MOVE_FORWARD, _zero_chance_rng(), quest_item_state, flag_state);
    assert_true(result->moved);
    // Z. 5612 `IFPEEK(49351)GOTO100` steht hinter dem Eintrittssatz: der
    // bleibt, Gold und Splitterhinweis entfallen (Nr. 376).
    assert_eq(result->messages, array_of<String>({DungeonTurnProcessor::MSG_FORWARD, DungeonTurnProcessor::MSG_TREASURE_ROOM_ENTER}));
    assert_true(result->entered_special_room);
    assert_false(flag_state->has_flag(DungeonTurnProcessor::TREASURE_ROOM_GOLD_FLAG));
    // Und das Deckenbild aus Z. 5621 entfaellt mit dem Text -- der Splitter
    // haengt nicht mehr dort, er liegt im Gepaeck (Nr. 242).
    assert_false(result->crystal_shard_on_ceiling);
}

void TestDungeon3dTurnProcessor::test_turn_about_on_locked_cell_leaves_room_instead_of_turning() {
    Ref<DungeonLevelData> level = _level_with_locked_cell();
    Ref<DungeonMapData> map_data = _make_map(array_of<Ref<DungeonLevelData>>({level}));
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    state->row = 0;
    state->col = 1;
    state->facing = DungeonRuntimeState::Facing::EAST;
    Ref<DungeonTurnProcessor> processor = make<DungeonTurnProcessor>();
    Ref<DungeonTurnResult> result = [&] {
        const Ref<DungeonMapData> part1 = map_data;
        const Ref<DungeonRuntimeState> part2 = state;
        const Ref<CharacterData> part3 = _character();
        const Int part4 = DungeonTurnProcessor::Action::TURN_ABOUT;
        const Ref<RandomNumberGenerator> part5 = _zero_chance_rng();
        return processor->process_action(part1, part2, part3, part4, part5);
    }();
    assert_true(result->moved);
    assert_false(result->turned);
    assert_eq(state->col, 0);
    assert_eq(state->facing, DungeonRuntimeState::Facing::EAST);  // Blickrichtung bleibt unveraendert
    // twnm Z. 5700 druckt den Satz auf ZWEI Zeilen -- beide muessen als
    // eigene Meldungszeilen ankommen, sonst uebernimmt der zeichenbasierte
    // Umbruch des Labels die Aufteilung.
    for (String line : DungeonTurnProcessor::MSG_LEAVE_ROOM_LINES()) {
        assert_true(result->messages.has(line), "Zeile fehlt: %s"_s % line);
    }
}

void TestDungeon3dTurnProcessor::test_turn_about_elsewhere_still_turns_normally() {
    Ref<DungeonLevelData> level = _flat_level(0, DungeonCellData::FREE, 3, 3);
    Ref<DungeonMapData> map_data = _make_map(array_of<Ref<DungeonLevelData>>({level}));
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    state->row = 1;
    state->col = 1;
    state->facing = DungeonRuntimeState::Facing::NORTH;
    Ref<DungeonTurnProcessor> processor = make<DungeonTurnProcessor>();
    Ref<DungeonTurnResult> result = [&] {
        const Ref<DungeonMapData> part1 = map_data;
        const Ref<DungeonRuntimeState> part2 = state;
        const Ref<CharacterData> part3 = _character();
        const Int part4 = DungeonTurnProcessor::Action::TURN_ABOUT;
        const Ref<RandomNumberGenerator> part5 = _zero_chance_rng();
        return processor->process_action(part1, part2, part3, part4, part5);
    }();
    assert_true(result->turned);
    assert_false(result->moved);
    assert_eq(state->facing, DungeonRuntimeState::Facing::SOUTH);
}

void TestDungeon3dTurnProcessor::test_process_use_item_drac_opens_door_and_ticks_world_turn() {
    Ref<DungeonLevelData> level = _level_with_locked_cell();
    Ref<DungeonMapData> map_data = _make_map(array_of<Ref<DungeonLevelData>>({level}));
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    state->row = 0;
    state->col = 0;
    state->facing = DungeonRuntimeState::Facing::EAST;
    Ref<CharacterData> character = _character();
    // G64 twnm Z. 5405 `IFRS<6OR...`: ohne MAG. RUESTUNG bleibt die Tuer zu
    // (Abweichung Nr. 173). Der Testcharakter traegt sie deshalb.
    character->equipped_armor_id = 6;
    Ref<QuestItemState> quest_item_state = _quest_item_state();
    quest_item_state->grant_quest_item("dragon_claw"_s);
    Ref<DungeonTurnProcessor> processor = make<DungeonTurnProcessor>();
    Ref<DungeonTurnResult> result = processor->process_use_item(map_data, state, character, quest_item_state, "DRAC"_s, _zero_chance_rng());
    assert_true(result->messages.has(DungeonItemUseService::MSG_DOOR_OPENS_LINES()[0]));
    assert_true(state->door_pass_flag);
    assert_eq(result->item_granted, ""_s);
}

void TestDungeon3dTurnProcessor::test_process_use_item_floe_reports_granted_crystal_shard() {
    Ref<DungeonLevelData> level = _level_with_locked_cell();
    Ref<DungeonMapData> map_data = _make_map(array_of<Ref<DungeonLevelData>>({level}));
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    state->row = 0;
    state->col = 1;
    state->facing = DungeonRuntimeState::Facing::EAST;
    Ref<CharacterData> character = _character();
    Ref<QuestItemState> quest_item_state = _quest_item_state();
    quest_item_state->grant_quest_item("glass_flute"_s);
    Ref<DungeonTurnProcessor> processor = make<DungeonTurnProcessor>();
    Ref<DungeonTurnResult> result = processor->process_use_item(map_data, state, character, quest_item_state, "FLOE"_s, _zero_chance_rng());
    assert_eq(result->item_granted, "crystal_shard"_s);
    assert_true(quest_item_state->has_quest_item("crystal_shard"_s));
}

// Eine Ebene mit einer Wand oestlich des Startfelds (Nr. 174).
Ref<DungeonLevelData> TestDungeon3dTurnProcessor::_wall_level_for_174() {
    Ref<DungeonLevelData> level = make<DungeonLevelData>(0, 1, 2, 1);
    level->cells = array_of<Ref<DungeonCellData>>(
        {make<DungeonCellData>(DungeonCellData::FREE, 0, 0), make<DungeonCellData>(DungeonCellData::WALL, 0, 1)});
    return level;
}

// --- Abweichung Nr. 174: die vier Aktionswoerter ---
//
// Jede Bewegungstaste der 3D-Dungeons meldet sich im Textfenster, BEVOR
// irgendetwas geprueft wird:
//
//   122 IFU$="/"THENPRINT"UMDREHEN{13}":…
//   124 IFU$=";"ANDPEEK(P)<>5THENPRINT"RECHTS DREHEN{13}":…
//   126 IFU$=":"ANDPEEK(P)<>5THENT=.:PRINT"LINKS DREHEN{13}":…
//   210 PRINT"VORWÄRTS{13}":J=P+A(A)
//
// Der Port hat keines der vier gedruckt. Die Zeilen liegen INNERHALB von
// twnm Z. 10-250, das der Pruefstand seit dem 2026-08-20 als geprueft
// fuehrt -- der damalige Durchgang hat die Bewegungsregeln gelesen, nicht
// die gedruckten Woerter.
void TestDungeon3dTurnProcessor::test_every_movement_key_names_its_action() {
    Ref<DungeonLevelData> level = _flat_level(0, DungeonCellData::FREE);
    Ref<DungeonMapData> map_data = _make_map(array_of<Ref<DungeonLevelData>>({level}));
    Ref<DungeonTurnProcessor> processor = make<DungeonTurnProcessor>();
    Dictionary cases = dict(
        {{DungeonTurnProcessor::Action::MOVE_FORWARD, DungeonTurnProcessor::MSG_FORWARD},
         {DungeonTurnProcessor::Action::TURN_LEFT, DungeonTurnProcessor::MSG_TURN_LEFT},
         {DungeonTurnProcessor::Action::TURN_RIGHT, DungeonTurnProcessor::MSG_TURN_RIGHT},
         {DungeonTurnProcessor::Action::TURN_ABOUT, DungeonTurnProcessor::MSG_TURN_ABOUT}});
    for (Variant action : cases.keys()) {
        Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
        state->row = 0;
        state->col = 0;
        state->facing = DungeonRuntimeState::Facing::EAST;
        Ref<DungeonTurnResult> result = [&] {
            const Ref<DungeonMapData> part1 = map_data;
            const Ref<DungeonRuntimeState> part2 = state;
            const Ref<CharacterData> part3 = _character();
            const Variant part4 = action;
            const Ref<RandomNumberGenerator> part5 = _zero_chance_rng();
            return processor->process_action(part1, part2, part3, part4.to<Int>(), part5);
        }();
        assert_eq(result->messages[0], to_string(cases[action]), "Aktion %d meldet sich zuerst mit ihrem Wort"_s % action);
    }
}

// Und "VORWÄRTS" steht VOR der Kollisionspruefung -- dieselbe Reihenfolge
// wie in den Ortstreibern (Abweichung Nr. 165). "RUMMS!" (Z. 212) kommt
// DARUNTER, nicht statt dessen.
//
// Das ist zugleich das bewegliche Pruefmass: ein Test nur auf "das Wort
// kommt" waere auch dann gruen, wenn es die Kollisionsmeldung verdraengte.
void TestDungeon3dTurnProcessor::test_the_action_word_stands_above_the_collision_message() {
    Ref<DungeonLevelData> level = _wall_level_for_174();
    Ref<DungeonMapData> map_data = _make_map(array_of<Ref<DungeonLevelData>>({level}));
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    state->row = 0;
    state->col = 0;
    state->facing = DungeonRuntimeState::Facing::EAST;
    Ref<DungeonTurnProcessor> processor = make<DungeonTurnProcessor>();
    Ref<DungeonTurnResult> result = [&] {
        const Ref<DungeonMapData> part1 = map_data;
        const Ref<DungeonRuntimeState> part2 = state;
        const Ref<CharacterData> part3 = _character();
        const Int part4 = DungeonTurnProcessor::Action::MOVE_FORWARD;
        const Ref<RandomNumberGenerator> part5 = _zero_chance_rng();
        return processor->process_action(part1, part2, part3, part4, part5);
    }();
    assert_eq(result->messages[0], DungeonTurnProcessor::MSG_FORWARD, "Z. 210"_s);
    assert_eq(result->messages[1], DungeonMovementService::MSG_WALL, "Z. 212 darunter"_s);
    assert_true(result->blocked);
}

// Z. 120/124/126 haengen alle drei an `PEEK(P)<>5`: auf der Tuerkachel
// springt keine von ihnen, und keine spaetere Zeile faengt die Tasten ab --
// sie fallen bis Z. 199 "WIE BITTE..?" durch.
void TestDungeon3dTurnProcessor::test_on_the_door_cell_three_of_the_four_keys_are_refused() {
    Ref<DungeonMapData> map_data = _make_map(array_of<Ref<DungeonLevelData>>({_level_with_locked_cell()}));
    Ref<DungeonTurnProcessor> processor = make<DungeonTurnProcessor>();
    for (Int action : array_of<Int>(
             {DungeonTurnProcessor::Action::MOVE_FORWARD, DungeonTurnProcessor::Action::TURN_LEFT,
              DungeonTurnProcessor::Action::TURN_RIGHT})) {
        Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
        state->row = 0;
        state->col = 1;
        state->facing = DungeonRuntimeState::Facing::EAST;
        Ref<DungeonTurnResult> result = [&] {
            const Ref<DungeonMapData> part1 = map_data;
            const Ref<DungeonRuntimeState> part2 = state;
            const Ref<CharacterData> part3 = _character();
            const Int part4 = action;
            const Ref<RandomNumberGenerator> part5 = _zero_chance_rng();
            return processor->process_action(part1, part2, part3, part4, part5);
        }();
        assert_eq(
            result->messages, array_of<String>({DungeonTurnProcessor::MSG_UNKNOWN_COMMAND}), "Aktion %d auf der Tuerkachel"_s % action);
        assert_eq(state->col, 1, "und der Spieler bleibt stehen"_s);
        assert_eq(state->facing, DungeonRuntimeState::Facing::EAST, "und dreht sich nicht"_s);
    }
}

// Der Gegenfall dazu: die Kehrtwendetaste hat dort eine eigene Bedeutung
// (Z. 121 `IFU$="/"ANDPEEK(P)=5GOTO5700`, den Raum verlassen) und meldet
// deshalb NICHT "UMDREHEN". Ohne ihn waere der Test darueber auch dann
// gruen, wenn die Tuerkachel schlicht jede Taste sperrte.
void TestDungeon3dTurnProcessor::test_the_about_turn_still_leaves_the_room() {
    Ref<DungeonMapData> map_data = _make_map(array_of<Ref<DungeonLevelData>>({_level_with_locked_cell()}));
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    state->row = 0;
    state->col = 1;
    state->facing = DungeonRuntimeState::Facing::EAST;
    Ref<DungeonTurnProcessor> processor = make<DungeonTurnProcessor>();
    Ref<DungeonTurnResult> result = [&] {
        const Ref<DungeonMapData> part1 = map_data;
        const Ref<DungeonRuntimeState> part2 = state;
        const Ref<CharacterData> part3 = _character();
        const Int part4 = DungeonTurnProcessor::Action::TURN_ABOUT;
        const Ref<RandomNumberGenerator> part5 = _zero_chance_rng();
        return processor->process_action(part1, part2, part3, part4, part5);
    }();
    assert_eq(result->messages, DungeonTurnProcessor::MSG_LEAVE_ROOM_LINES());
    assert_false(result->messages.has(DungeonTurnProcessor::MSG_TURN_ABOUT));
    assert_true(result->moved);
}

// --- Abweichung Nr. 175: nur die Drachenklaue oeffnet die Schatzkammer ---
//
// Die G64 fuehrt in `twnm` die Variable `JJ` ein. Gesetzt wird sie an genau
// EINER Stelle -- Z. 5420, der Drachenklaue -- und Z. 210 laesst den
// Schritt durch die Tuer nur zu, wenn sie 1 ist:
//
//   210 PRINT"VORWÄRTS":J=P+A(A):IFP=7488ANDJJ=.ANDA=3THENSYS5681:GOTO199
//
// Der Passierschein `T` dagegen entsteht an DREI Stellen, und eine davon
// ist das SUCHEN vor der magischen Tuer (Z. 6204). Z. 6206 bricht dort mit
// `IFRS<6GOTO100` ab -- BEVOR Z. 6220 den Schein wieder loeschen kann. In
// der Referenzauflage kommt also, wer OHNE magische Ruestung sucht, mit dem
// naechsten Schritt in die Schatzkammer: ganz ohne Drachenklaue, an der
// halben Questkette vorbei.
void TestDungeon3dTurnProcessor::test_searching_without_the_armour_no_longer_opens_the_treasure_door() {
    Ref<DungeonLevelData> level = _level_with_locked_cell();
    Ref<DungeonMapData> map_data = _make_map(array_of<Ref<DungeonLevelData>>({level}));
    map_data->id = "schatzhoehle"_s;
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    state->row = 0;
    state->col = 0;
    state->facing = DungeonRuntimeState::Facing::EAST;
    // Z. 6012 `IFPEEK(P+A(A))=5ANDF>.THENH=2` -- die magische Tuer wird nur
    // MIT Licht gefunden.
    state->light_source = DungeonRuntimeState::LightSource::LAMP;
    Ref<CharacterData> character = _character();
    character->equipped_armor_id = 0;
    Ref<DungeonTurnProcessor> processor = make<DungeonTurnProcessor>();
    // Z. 6204: das Suchen vergibt den Schein weiterhin -- daran aendert die
    // G64 nichts.
    processor->process_action(map_data, state, character, DungeonTurnProcessor::Action::SEARCH, _zero_chance_rng());
    assert_true(state->door_pass_flag, "Z. 6204 setzt T weiterhin"_s);
    assert_false(state->door_pass_from_claw, "aber nicht JJ"_s);
    Ref<DungeonTurnResult> result =
        processor->process_action(map_data, state, character, DungeonTurnProcessor::Action::MOVE_FORWARD, _zero_chance_rng());
    assert_eq(
        result->messages, array_of<String>({DungeonTurnProcessor::MSG_FORWARD, DungeonTurnProcessor::MSG_UNKNOWN_COMMAND}),
        "Z. 210 -> Z. 199"_s);
    assert_eq(state->col, 0, "und der Spieler steht noch davor"_s);
}

// Das bewegliche Pruefmass: mit der Klaue geht dieselbe Tuer auf. Ohne
// diesen Gegenfall waere der Test darueber auch dann gruen, wenn die Tuer
// gar nicht mehr aufginge.
void TestDungeon3dTurnProcessor::test_the_claw_still_opens_it() {
    Ref<DungeonLevelData> level = _level_with_locked_cell();
    Ref<DungeonMapData> map_data = _make_map(array_of<Ref<DungeonLevelData>>({level}));
    map_data->id = "schatzhoehle"_s;
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    state->row = 0;
    state->col = 0;
    state->facing = DungeonRuntimeState::Facing::EAST;
    Ref<CharacterData> character = _character();
    character->equipped_armor_id = 6;
    Ref<QuestItemState> quest_item_state = _quest_item_state();
    quest_item_state->grant_quest_item("dragon_claw"_s);
    Ref<DungeonTurnProcessor> processor = make<DungeonTurnProcessor>();
    processor->process_use_item(map_data, state, character, quest_item_state, "DRAC"_s, _zero_chance_rng());
    assert_true(state->door_pass_from_claw, "Z. 5420 setzt JJ"_s);
    Ref<DungeonTurnResult> result =
        processor->process_action(map_data, state, character, DungeonTurnProcessor::Action::MOVE_FORWARD, _zero_chance_rng());
    assert_false(result->messages.has(DungeonTurnProcessor::MSG_UNKNOWN_COMMAND));
    assert_eq(state->col, 1, "der Schritt geht durch"_s);
}

// Und die Gruft des Grafen Kroloc bleibt, wie sie war: `twnp` kennt weder
// Z. 5420 noch die Pruefung in Z. 210 -- dort oeffnet das Suchen die Tuer
// weiterhin selbst.
void TestDungeon3dTurnProcessor::test_the_kroloc_crypt_keeps_its_search_only_door() {
    Ref<DungeonLevelData> level = _level_with_locked_cell();
    Ref<DungeonMapData> map_data = _make_map(array_of<Ref<DungeonLevelData>>({level}));
    map_data->id = "kroloc_castle"_s;
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    state->row = 0;
    state->col = 0;
    state->facing = DungeonRuntimeState::Facing::EAST;
    state->door_pass_flag = true;
    Ref<DungeonTurnProcessor> processor = make<DungeonTurnProcessor>();
    Ref<DungeonTurnResult> result = [&] {
        const Ref<DungeonMapData> part1 = map_data;
        const Ref<DungeonRuntimeState> part2 = state;
        const Ref<CharacterData> part3 = _character();
        const Int part4 = DungeonTurnProcessor::Action::MOVE_FORWARD;
        const Ref<RandomNumberGenerator> part5 = _zero_chance_rng();
        return processor->process_action(part1, part2, part3, part4, part5);
    }();
    assert_false(result->messages.has(DungeonTurnProcessor::MSG_UNKNOWN_COMMAND));
    assert_eq(state->col, 1);
}

// Z. 5616 `IFGP>5E4THENGP=5E4` (Nr. 376).
void TestDungeon3dTurnProcessor::test_the_treasure_room_gold_is_capped() {
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    state->facing = DungeonRuntimeState::Facing::EAST;
    state->door_pass_flag = true;
    state->door_pass_from_claw = true;
    Ref<CharacterData> character = _character();
    character->gold = GoldService::get_gold_cap() - 100;
    [&] {
        const Ref<DungeonMapData> part1 = _make_map(array_of<Ref<DungeonLevelData>>({_level_with_locked_cell()}));
        const Ref<DungeonRuntimeState> part2 = state;
        const Ref<CharacterData> part3 = character;
        const Int part4 = DungeonTurnProcessor::Action::MOVE_FORWARD;
        const Ref<RandomNumberGenerator> part5 = _zero_chance_rng();
        const Ref<QuestItemState> part6 = _quest_item_state();
        const Ref<GameFlagState> part7 = _flag_state();
        return make<DungeonTurnProcessor>()->process_action(part1, part2, part3, part4, part5, part6, part7);
    }();
    assert_eq(character->gold, GoldService::get_gold_cap());
}

// Z. 240 `GOTO1000` (Nr. 456): eine Begegnung geht am Rundenkopf vorbei --
// der laeuft erst hinter dem Kampf ueber Z. 99.
void TestDungeon3dTurnProcessor::test_an_encounter_skips_the_turn_head() {
    Ref<DungeonLevelData> level = _flat_level(0, DungeonCellData::FREE, 1, 1);
    Ref<DungeonMapData> map_data = _make_map(array_of<Ref<DungeonLevelData>>({level}));
    map_data->encounter_chance_denominator = 1;
    Int encounters = 0;
    for (Int seed_value = 0; seed_value < 200; ++seed_value) {
        Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
        rng->set_seed(seed_value);
        Ref<CharacterData> character = _character();
        character->food = 0;
        Ref<DungeonTurnProcessor> processor = make<DungeonTurnProcessor>();
        Ref<DungeonTurnResult> result =
            processor->process_action(map_data, make<DungeonRuntimeState>(), character, DungeonTurnProcessor::Action::TURN_LEFT, rng);
        if (result->encounter == nullptr) {
            continue;
        }
        encounters += 1;
        assert_true(result->turn_head_messages.is_empty());
        assert_eq(processor->turn_count(), 0);
    }
    assert_true(encounters > 0, "eine Begegnung muss vorkommen"_s);
}

static const ClassBinder<TestDungeon3dTurnProcessor> binder_TestDungeon3dTurnProcessor(
    "TestDungeon3dTurnProcessor", "res://tests/test_dungeon_3d_turn_processor.gd", [](ClassInfo& c) {
        c.test(
            "test_blocked_forward_move_reports_blocked_and_does_not_advance",
            &TestDungeon3dTurnProcessor::test_blocked_forward_move_reports_blocked_and_does_not_advance);
        c.test(
            "test_wait_action_produces_no_move_no_turn_no_side_effects",
            &TestDungeon3dTurnProcessor::test_wait_action_produces_no_move_no_turn_no_side_effects);
        c.test("test_unknown_action_reports_wie_bitte", &TestDungeon3dTurnProcessor::test_unknown_action_reports_wie_bitte);
        c.test(
            "test_climb_delegates_to_transition_service_and_reports_exit",
            &TestDungeon3dTurnProcessor::test_climb_delegates_to_transition_service_and_reports_exit);
        c.test(
            "test_the_climb_lines_are_yellow_after_the_action_word",
            &TestDungeon3dTurnProcessor::test_the_climb_lines_are_yellow_after_the_action_word);
        c.test("test_search_delegates_to_door_service", &TestDungeon3dTurnProcessor::test_search_delegates_to_door_service);
        c.test("test_last_result_is_tracked_on_the_processor", &TestDungeon3dTurnProcessor::test_last_result_is_tracked_on_the_processor);
        c.test(
            "test_hunger_damage_can_occur_during_any_dungeon_turn_when_food_is_zero",
            &TestDungeon3dTurnProcessor::test_hunger_damage_can_occur_during_any_dungeon_turn_when_food_is_zero);
        c.test(
            "test_poison_damage_can_occur_after_a_forward_step_when_poisoned",
            &TestDungeon3dTurnProcessor::test_poison_damage_can_occur_after_a_forward_step_when_poisoned);
        c.test(
            "test_poison_damage_never_occurs_without_a_forward_step",
            &TestDungeon3dTurnProcessor::test_poison_damage_never_occurs_without_a_forward_step);
        c.test(
            "test_no_poison_or_hunger_damage_when_character_is_healthy_and_fed",
            &TestDungeon3dTurnProcessor::test_no_poison_or_hunger_damage_when_character_is_healthy_and_fed);
        c.test(
            "test_hunger_death_is_reported_after_the_action_of_the_same_turn",
            &TestDungeon3dTurnProcessor::test_hunger_death_is_reported_after_the_action_of_the_same_turn);
        c.test(
            "test_the_treasure_cave_uses_its_own_denominators",
            &TestDungeon3dTurnProcessor::test_the_treasure_cave_uses_its_own_denominators);
        c.test("test_castle_kroloc_uses_its_own_denominators", &TestDungeon3dTurnProcessor::test_castle_kroloc_uses_its_own_denominators);
        c.test(
            "test_castle_kroloc_triggers_strictly_less_often_than_the_treasure_cave",
            &TestDungeon3dTurnProcessor::test_castle_kroloc_triggers_strictly_less_often_than_the_treasure_cave);
        c.test(
            "test_the_default_denominators_are_the_treasure_cave_ones",
            &TestDungeon3dTurnProcessor::test_the_default_denominators_are_the_treasure_cave_ones);
        c.test(
            "test_entering_locked_cell_shows_room_text_and_grants_gold_once",
            &TestDungeon3dTurnProcessor::test_entering_locked_cell_shows_room_text_and_grants_gold_once);
        c.test(
            "test_entering_locked_cell_after_shard_taken_shows_no_text",
            &TestDungeon3dTurnProcessor::test_entering_locked_cell_after_shard_taken_shows_no_text);
        c.test(
            "test_turn_about_on_locked_cell_leaves_room_instead_of_turning",
            &TestDungeon3dTurnProcessor::test_turn_about_on_locked_cell_leaves_room_instead_of_turning);
        c.test(
            "test_turn_about_elsewhere_still_turns_normally", &TestDungeon3dTurnProcessor::test_turn_about_elsewhere_still_turns_normally);
        c.test(
            "test_process_use_item_drac_opens_door_and_ticks_world_turn",
            &TestDungeon3dTurnProcessor::test_process_use_item_drac_opens_door_and_ticks_world_turn);
        c.test(
            "test_process_use_item_floe_reports_granted_crystal_shard",
            &TestDungeon3dTurnProcessor::test_process_use_item_floe_reports_granted_crystal_shard);
        c.test("test_every_movement_key_names_its_action", &TestDungeon3dTurnProcessor::test_every_movement_key_names_its_action);
        c.test(
            "test_the_action_word_stands_above_the_collision_message",
            &TestDungeon3dTurnProcessor::test_the_action_word_stands_above_the_collision_message);
        c.test(
            "test_on_the_door_cell_three_of_the_four_keys_are_refused",
            &TestDungeon3dTurnProcessor::test_on_the_door_cell_three_of_the_four_keys_are_refused);
        c.test("test_the_about_turn_still_leaves_the_room", &TestDungeon3dTurnProcessor::test_the_about_turn_still_leaves_the_room);
        c.test(
            "test_searching_without_the_armour_no_longer_opens_the_treasure_door",
            &TestDungeon3dTurnProcessor::test_searching_without_the_armour_no_longer_opens_the_treasure_door);
        c.test("test_the_claw_still_opens_it", &TestDungeon3dTurnProcessor::test_the_claw_still_opens_it);
        c.test(
            "test_the_kroloc_crypt_keeps_its_search_only_door",
            &TestDungeon3dTurnProcessor::test_the_kroloc_crypt_keeps_its_search_only_door);
        c.test("test_the_treasure_room_gold_is_capped", &TestDungeon3dTurnProcessor::test_the_treasure_room_gold_is_capped);
        c.test("test_an_encounter_skips_the_turn_head", &TestDungeon3dTurnProcessor::test_an_encounter_skips_the_turn_head);
    });

}  // namespace ddd
