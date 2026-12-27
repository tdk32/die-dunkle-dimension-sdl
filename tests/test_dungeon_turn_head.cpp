// Uebersetzt aus tests/test_dungeon_turn_head.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/dungeon3d/dungeon_cell_data.h"
#include "game/dungeon3d/dungeon_level_data.h"
#include "game/dungeon3d/dungeon_map_data.h"
#include "game/dungeon3d/dungeon_runtime_state.h"
#include "game/dungeon3d/dungeon_turn_processor.h"
#include "game/dungeon3d/dungeon_turn_result.h"
#include "game/world/world_turn_result.h"

namespace ddd {

// Der Rundenkopf der beiden 3D-Dungeontreiber (`ddd.twnm.prg` = Schatzhoehle
// des Riesenlindwurms, `ddd.twnp.prg` = Burg Kroloc, Z. 100-104/3250-3304).
//
// Belegzeilen (detokenisiert aus den PRG, `DDD-Quellcode.bas` enthaelt diese
// Treiber nicht):
//
//   100  SYS5440:…:IFPEEK(49245)THENIFFNR(3)=1ANDU$="@"THENGOSUB3250
//   102  GOSUB3300:IFPEEK(49244)=.THENGOSUB3280
//   104  IF(PEEK(49208)AND31)=.THENIFPEEK(49244)THENPOKE49244,PEEK(49244)-1:GOSUB10000
//   3252 PRINT"{99}DAS GIFT WIRKT!":HP=HP-FNR(PEEK(49245)):K=1
//   3282 PRINT"{9F}DU HUNGERST!":K=2:GOTO3260          (twnm, OHNE HP-Abzug)
//   3282 PRINT"{9F}DU HUNGERST!":HP=HP-1:K=2:GOTO3260  (twnp, MIT HP-Abzug)
//   3300 IFFNR(2)>1ORAS=>AMTHENRETURN
//
// Drei belegte Unterschiede zur Weltkarte (twna Z. 4-8): die Giftbedingung
// `U$="@"`, der fehlende Hungerschaden in twnm und der Astralnenner 2 statt 3.
class TestDungeonTurnHead : public McpTestSuite {
    DDD_CLASS(TestDungeonTurnHead, McpTestSuite)
public:
    String suite_name() override;
    Ref<DungeonLevelData> _flat_level(Int width = 3, Int height = 3);
    Ref<DungeonMapData> _map(String dungeon_id);
    Ref<DungeonRuntimeState> _state();
    Ref<CharacterData> _character();
    Ref<RandomNumberGenerator> _rng(Int seed_value = 7);
    void test_poison_message_is_reported_as_a_turn_head_message();
    void test_hunger_message_is_reported_as_a_turn_head_message();
    void test_hunger_costs_a_hit_point_in_kroloc_castle();
    void test_hunger_costs_no_hit_point_in_the_treasure_cave();
    void test_astral_regenerates_with_the_dungeon_denominator();
    void test_idle_turn_ticks_hunger_but_never_poison();
    void test_idle_turns_consume_food_like_any_other_turn();
    Ref<DungeonMapData> _two_level_ladder_map(String dungeon_id);
    void test_a_level_change_runs_the_turn_head();
    void test_a_failed_climb_changes_no_level_but_still_costs_a_turn();
};

String TestDungeonTurnHead::suite_name() {
    return "dungeon_turn_head"_s;
}

Ref<DungeonLevelData> TestDungeonTurnHead::_flat_level(Int width, Int height) {
    Ref<DungeonLevelData> level = make<DungeonLevelData>(0, 1, width, height);
    TypedArray<Ref<DungeonCellData>> cells;
    for (Int row = 0, row_end = height; row < row_end; ++row) {
        for (Int col = 0, col_end = width; col < col_end; ++col) {
            cells.append(make<DungeonCellData>(DungeonCellData::FREE, row, col));
        }
    }
    level->cells = cells;
    return level;
}

Ref<DungeonMapData> TestDungeonTurnHead::_map(String dungeon_id) {
    Ref<DungeonMapData> map_data = make<DungeonMapData>();
    map_data->id = dungeon_id;
    map_data->levels = array_of<Ref<DungeonLevelData>>({_flat_level()});
    map_data->exit_level_index = -1;
    return map_data;
}

Ref<DungeonRuntimeState> TestDungeonTurnHead::_state() {
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    state->row = 1;
    state->col = 1;
    return state;
}

Ref<CharacterData> TestDungeonTurnHead::_character() {
    Ref<CharacterData> character = make<CharacterData>();
    character->vitality = 100;
    character->vitality_max = 100;
    character->dexterity = 10;
    character->food = 99;
    return character;
}

Ref<RandomNumberGenerator> TestDungeonTurnHead::_rng(Int seed_value) {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(seed_value);
    return rng;
}

// Z. 3252/3282: beide Meldungen gehen ueber `turn_head_messages`, damit
// Dungeon3DController sie mit ihrer eigenen Farbe anzeigen kann.
void TestDungeonTurnHead::test_poison_message_is_reported_as_a_turn_head_message() {
    Ref<DungeonMapData> map_data = _map("schatzhoehle"_s);
    Ref<CharacterData> character = _character();
    character->poison_level = 5;
    Ref<RandomNumberGenerator> rng = _rng();
    Ref<DungeonTurnProcessor> processor = make<DungeonTurnProcessor>();
    bool found = false;
    for (Int i = 0; i < 300; ++i) {
        character->vitality = 100;
        Ref<DungeonTurnResult> result =
            processor->process_action(map_data, _state(), character, DungeonTurnProcessor::Action::MOVE_FORWARD, rng);
        if (result->poison_damage_applied) {
            assert_true(result->turn_head_messages.has(WorldTurnResult::POISON_DAMAGE_MESSAGE));
            assert_false(
                result->messages.has(WorldTurnResult::POISON_DAMAGE_MESSAGE),
                "die Rundenkopfmeldung gehoert nicht in die einfarbige messages-Liste"_s);
            found = true;
            break;
        }
    }
    assert_true(found, "Giftschaden sollte innerhalb von 300 Schritten auftreten"_s);
}

void TestDungeonTurnHead::test_hunger_message_is_reported_as_a_turn_head_message() {
    Ref<DungeonMapData> map_data = _map("kroloc_castle"_s);
    Ref<CharacterData> character = _character();
    character->food = 0;
    Ref<RandomNumberGenerator> rng = _rng();
    Ref<DungeonTurnProcessor> processor = make<DungeonTurnProcessor>();
    bool found = false;
    for (Int i = 0; i < 300; ++i) {
        character->vitality = 100;
        Ref<DungeonTurnResult> result = processor->process_action(map_data, _state(), character, DungeonTurnProcessor::Action::WAIT, rng);
        if (result->hunger_damage_applied) {
            assert_true(result->turn_head_messages.has(WorldTurnResult::HUNGER_DAMAGE_MESSAGE));
            found = true;
            break;
        }
    }
    assert_true(found, "Hunger sollte bei Nahrung=0 innerhalb von 300 Zuegen auftreten"_s);
}

// Z. 3282: `twnp` zieht einen Trefferpunkt ab.
void TestDungeonTurnHead::test_hunger_costs_a_hit_point_in_kroloc_castle() {
    Ref<DungeonMapData> map_data = _map("kroloc_castle"_s);
    Ref<CharacterData> character = _character();
    character->food = 0;
    Ref<RandomNumberGenerator> rng = _rng();
    Ref<DungeonTurnProcessor> processor = make<DungeonTurnProcessor>();
    bool found = false;
    for (Int i = 0; i < 300; ++i) {
        character->vitality = 100;
        Ref<DungeonTurnResult> result = processor->process_action(map_data, _state(), character, DungeonTurnProcessor::Action::WAIT, rng);
        if (result->hunger_damage_applied) {
            assert_eq(character->vitality, 99);
            found = true;
            break;
        }
    }
    assert_true(found);
}

// Z. 3282 in `twnm` hat kein `HP=HP-1` -- die Meldung erscheint, der
// Trefferpunkt bleibt. Kein Symmetrie-Schluss von der Weltkarte, sondern der
// tatsaechliche Unterschied zwischen den beiden Treibern.
void TestDungeonTurnHead::test_hunger_costs_no_hit_point_in_the_treasure_cave() {
    Ref<DungeonMapData> map_data = _map("schatzhoehle"_s);
    Ref<CharacterData> character = _character();
    character->food = 0;
    Ref<RandomNumberGenerator> rng = _rng();
    Ref<DungeonTurnProcessor> processor = make<DungeonTurnProcessor>();
    bool found = false;
    for (Int i = 0; i < 300; ++i) {
        character->vitality = 100;
        Ref<DungeonTurnResult> result = processor->process_action(map_data, _state(), character, DungeonTurnProcessor::Action::WAIT, rng);
        if (result->hunger_damage_applied) {
            assert_eq(character->vitality, 100, "twnm Z. 3282 zieht keinen Trefferpunkt ab"_s);
            found = true;
            break;
        }
    }
    assert_true(found, "die MELDUNG erscheint auch in der Schatzhoehle"_s);
}

// Z. 3300 `FNR(2)` gegen Z. 268 `FNR(3)`: der Dungeon regeneriert haeufiger.
// Statistischer Nachweis wie bei den uebrigen FNR-Tests dieses Projekts --
// 400 Zuege liegen mit 50 % weit ueber dem, was 33 % erreichen koennten.
void TestDungeonTurnHead::test_astral_regenerates_with_the_dungeon_denominator() {
    Ref<DungeonMapData> map_data = _map("schatzhoehle"_s);
    Ref<CharacterData> character = _character();
    character->astral_energy_max = 1000;
    character->astral_energy = 0;
    Ref<RandomNumberGenerator> rng = _rng(11);
    Ref<DungeonTurnProcessor> processor = make<DungeonTurnProcessor>();
    for (Int i = 0; i < 400; ++i) {
        processor->process_action(map_data, _state(), character, DungeonTurnProcessor::Action::WAIT, rng);
    }
    assert_true(
        character->astral_energy > 160,
        "bei FNR(2) sind rund 200 von 400 Zuegen zu erwarten, bei FNR(3) nur rund 133 (gemessen: %d)"_s % character->astral_energy);
}

// Z. 137/140/142/199: die Menuetasten und die unbekannte Taste kehren mit
// `GOTO100` zurueck und ziehen damit ebenfalls eine Runde -- ohne Giftwurf,
// weil `U$` nicht "@" ist.
void TestDungeonTurnHead::test_idle_turn_ticks_hunger_but_never_poison() {
    Ref<DungeonMapData> map_data = _map("kroloc_castle"_s);
    Ref<CharacterData> character = _character();
    character->food = 0;
    character->poison_level = 9;
    Ref<DungeonTurnProcessor> rng_free_processor = make<DungeonTurnProcessor>();
    bool hunger_seen = false;
    for (Int i = 0; i < 300; ++i) {
        character->vitality = 100;
        Ref<DungeonTurnResult> result = rng_free_processor->process_idle_turn(map_data, character);
        assert_false(result->poison_damage_applied, "eine Menuetaste ist kein Vorwaertsschritt"_s);
        if (result->hunger_damage_applied) {
            hunger_seen = true;
        }
    }
    assert_true(hunger_seen, "der Hungerwurf laeuft auch bei einer Menuetaste"_s);
}

// Z. 104: der Nahrungsverbrauch haengt am Zugzaehler, nicht an der Taste --
// also verbraucht auch ein reiner Menuezug Nahrung, sobald 32 Zuege voll sind.
void TestDungeonTurnHead::test_idle_turns_consume_food_like_any_other_turn() {
    Ref<DungeonMapData> map_data = _map("schatzhoehle"_s);
    Ref<CharacterData> character = _character();
    character->food = 5;
    Ref<DungeonTurnProcessor> processor = make<DungeonTurnProcessor>();
    for (Int i = 0; i < 32; ++i) {
        processor->process_idle_turn(map_data, character);
    }
    assert_eq(character->food, 4);
}

// --- Der Ebenenwechsel ist ein Zug (Z. 940) -----------------------------
//
// `940 IFJTHENGOSUB300:GOTO100` -- die Leiter kehrt an dieselbe
// Schleifenspitze zurueck wie jeder andere Befehl. Kein `LOAD`, kein
// `RUN`: der ganze Dungeon liegt in EINEM Puffer, `P` springt nur um eine
// Ebenenlaenge (twnm 144 Bytes = 12x12, twnp 400 = 20x20, Z. 920). Ein
// Treiberneustart findet dabei nicht statt.

Ref<DungeonMapData> TestDungeonTurnHead::_two_level_ladder_map(String dungeon_id) {
    Ref<DungeonMapData> map_data = make<DungeonMapData>();
    map_data->id = dungeon_id;
    Ref<DungeonLevelData> top = make<DungeonLevelData>(0, 1, 3, 3);
    Ref<DungeonLevelData> bottom = make<DungeonLevelData>(1, 2, 3, 3);
    TypedArray<Ref<DungeonCellData>> top_cells;
    TypedArray<Ref<DungeonCellData>> bottom_cells;
    for (Int row = 0; row < 3; ++row) {
        for (Int col = 0; col < 3; ++col) {
            top_cells.append(make<DungeonCellData>(DungeonCellData::LADDER_DOWN, row, col));
            bottom_cells.append(make<DungeonCellData>(DungeonCellData::FREE, row, col));
        }
    }
    top->cells = top_cells;
    bottom->cells = bottom_cells;
    map_data->levels = array_of<Ref<DungeonLevelData>>({top, bottom});
    map_data->exit_level_index = -1;
    return map_data;
}

void TestDungeonTurnHead::test_a_level_change_runs_the_turn_head() {
    Ref<DungeonMapData> map_data = _two_level_ladder_map("kroloc_castle"_s);
    Ref<CharacterData> character = _character();
    character->food = 0;
    Ref<RandomNumberGenerator> rng = _rng();
    Ref<DungeonTurnProcessor> processor = make<DungeonTurnProcessor>();
    bool found = false;
    for (Int i = 0; i < 300; ++i) {
        character->vitality = 100;
        Ref<DungeonRuntimeState> state = _state();
        Ref<DungeonTurnResult> result = processor->process_action(map_data, state, character, DungeonTurnProcessor::Action::CLIMB, rng);
        assert_true(result->moved, "die Leiter muss den Wechsel melden"_s);
        assert_eq(state->level_index, 1, "und die Ebene wirklich wechseln"_s);
        if (result->hunger_damage_applied) {
            assert_true(result->turn_head_messages.has(WorldTurnResult::HUNGER_DAMAGE_MESSAGE));
            found = true;
            break;
        }
    }
    assert_true(found, "der Hungerwurf laeuft auch beim Ebenenwechsel"_s);
}

// Das Gegenstueck, damit der Test sich bewegen kann: eine Leiter, die
// keine ist, wechselt keine Ebene -- laeuft aber trotzdem durch den
// Rundenkopf, weil Z. 900 mit `GOTO100` abbricht.
void TestDungeonTurnHead::test_a_failed_climb_changes_no_level_but_still_costs_a_turn() {
    Ref<DungeonMapData> map_data = _map("kroloc_castle"_s);
    Ref<CharacterData> character = _character();
    character->food = 5;
    Ref<DungeonTurnProcessor> processor = make<DungeonTurnProcessor>();
    Ref<RandomNumberGenerator> rng = _rng();
    Ref<DungeonRuntimeState> state = _state();
    for (Int i = 0; i < 32; ++i) {
        Ref<DungeonTurnResult> result = processor->process_action(map_data, state, character, DungeonTurnProcessor::Action::CLIMB, rng);
        assert_false(result->moved);
    }
    assert_eq(state->level_index, 0);
    assert_eq(character->food, 4, "auch ein 'NICHT HIER!' verbraucht Nahrung"_s);
}

static const ClassBinder<TestDungeonTurnHead> binder_TestDungeonTurnHead(
    "TestDungeonTurnHead", "res://tests/test_dungeon_turn_head.gd", [](ClassInfo& c) {
        c.test(
            "test_poison_message_is_reported_as_a_turn_head_message",
            &TestDungeonTurnHead::test_poison_message_is_reported_as_a_turn_head_message);
        c.test(
            "test_hunger_message_is_reported_as_a_turn_head_message",
            &TestDungeonTurnHead::test_hunger_message_is_reported_as_a_turn_head_message);
        c.test("test_hunger_costs_a_hit_point_in_kroloc_castle", &TestDungeonTurnHead::test_hunger_costs_a_hit_point_in_kroloc_castle);
        c.test(
            "test_hunger_costs_no_hit_point_in_the_treasure_cave",
            &TestDungeonTurnHead::test_hunger_costs_no_hit_point_in_the_treasure_cave);
        c.test(
            "test_astral_regenerates_with_the_dungeon_denominator",
            &TestDungeonTurnHead::test_astral_regenerates_with_the_dungeon_denominator);
        c.test("test_idle_turn_ticks_hunger_but_never_poison", &TestDungeonTurnHead::test_idle_turn_ticks_hunger_but_never_poison);
        c.test("test_idle_turns_consume_food_like_any_other_turn", &TestDungeonTurnHead::test_idle_turns_consume_food_like_any_other_turn);
        c.test("test_a_level_change_runs_the_turn_head", &TestDungeonTurnHead::test_a_level_change_runs_the_turn_head);
        c.test(
            "test_a_failed_climb_changes_no_level_but_still_costs_a_turn",
            &TestDungeonTurnHead::test_a_failed_climb_changes_no_level_but_still_costs_a_turn);
    });

}  // namespace ddd
