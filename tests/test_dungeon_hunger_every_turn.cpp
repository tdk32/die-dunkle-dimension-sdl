// Uebersetzt aus tests/test_dungeon_hunger_every_turn.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/dungeon3d/dungeon_turn_processor.h"
#include "game/world/world_turn_processor.h"
#include "game/world/world_turn_result.h"

namespace ddd {

// Abweichung Nr. 105: der Hunger schlaegt im 3D-Dungeon in JEDEM Zug zu,
// auf der Weltkarte nur in jedem dritten.
//
//   twna   5 GOSUB268:IFPEEK(49244)=.THENGOSUB262
//        262 IFFNR(3)>1THENRETURN
//        263 …PRINT"{9F}DU HUNGERST!":HP=HP-1…
//   twnm 102 GOSUB3300:IFPEEK(49244)=.THENGOSUB3280
//       3280 GOSUB30054:SYS5681
//       3282 PRINT"{9F}DU HUNGERST!":K=2:GOTO3260
//
// Der Dungeon hat kein Gegenstueck zu Z. 262 -- der Sprung auf den
// Hungerblock ist an keinen Wurf gebunden. Der Port lieh sich den
// Weltkartenwurf mit, weil beide dieselbe WorldTurnProcessor-Formel
// benutzen.
//
// Geprueft wird die REGEL ("im Dungeon jeder Zug, auf der Weltkarte nicht"),
// nicht eine Trefferzahl. Bewegliches Pruefmass ist
// `test_the_world_map_still_rolls()`: dort MUESSEN Zuege ohne Hunger
// vorkommen. Ohne diesen Gegenfall waere ein pauschales "Hunger immer" gruen.
class TestDungeonHungerEveryTurn : public McpTestSuite {
    DDD_CLASS(TestDungeonHungerEveryTurn, McpTestSuite)
public:
    static constexpr Int TURNS = 30;
    static constexpr Int NEUTRAL_TERRAIN = -1;

    String suite_name() override;
    Ref<CharacterData> _starving_character();
    Int _count_hunger_turns(Ref<WorldTurnProcessor> processor, Ref<CharacterData> character);
    void test_the_dungeon_starves_on_every_single_turn();
    void test_the_world_map_still_rolls();
    void test_the_default_is_the_world_map_rule();
    void test_the_treasure_cave_prints_every_turn_but_does_not_kill();
};

String TestDungeonHungerEveryTurn::suite_name() {
    return "dungeon_hunger_every_turn"_s;
}

Ref<CharacterData> TestDungeonHungerEveryTurn::_starving_character() {
    Ref<CharacterData> character = make<CharacterData>();
    character->food = 0;
    character->vitality = 5000;
    character->vitality_max = 5000;
    character->poison_level = 0;
    return character;
}

Int TestDungeonHungerEveryTurn::_count_hunger_turns(Ref<WorldTurnProcessor> processor, Ref<CharacterData> character) {
    Int hits = 0;
    for (Int _i = 0; _i < TURNS; ++_i) {
        if (processor->process_turn(character, NEUTRAL_TERRAIN)->hunger_damage_applied) {
            hits += 1;
        }
    }
    return hits;
}

void TestDungeonHungerEveryTurn::test_the_dungeon_starves_on_every_single_turn() {
    Ref<WorldTurnProcessor> processor = make<WorldTurnProcessor>();
    processor->rng->set_seed(20260820);
    processor->hunger_chance_denominator = DungeonTurnProcessor::HUNGER_CHANCE_DENOMINATOR;
    assert_eq(
        _count_hunger_turns(processor, _starving_character()), TURNS,
        "twnm/twnp Z. 102 springt ohne Wurf auf den Hungerblock -- jeder Zug muss zaehlen"_s);
}

// Bewegliches Pruefmass: auf der Weltkarte darf es NICHT jeder Zug sein.
void TestDungeonHungerEveryTurn::test_the_world_map_still_rolls() {
    Ref<WorldTurnProcessor> processor = make<WorldTurnProcessor>();
    processor->rng->set_seed(20260820);
    Int hits = _count_hunger_turns(processor, _starving_character());
    assert_true(hits > 0, "Bei %d Zuegen ohne einen einzigen Treffer misst der Test nichts"_s % TURNS);
    assert_true(hits < TURNS, "Die Weltkarte wuerfelt in Z. 262 -- sie darf nicht in jedem Zug hungern"_s);
}

// Und die Vorgabe ist die Weltkarte: wer den Nenner nicht setzt, bekommt
// den Wurf. Sonst haetten kuenftige Aufrufer stillschweigend die
// Dungeonregel.
void TestDungeonHungerEveryTurn::test_the_default_is_the_world_map_rule() {
    assert_eq(make<WorldTurnProcessor>()->hunger_chance_denominator, WorldTurnProcessor::HUNGER_CHANCE_DENOMINATOR);
    assert_eq(WorldTurnProcessor::HUNGER_CHANCE_DENOMINATOR, 3, "twna Z. 262 wuerfelt FNR(3)"_s);
    assert_eq(DungeonTurnProcessor::HUNGER_CHANCE_DENOMINATOR, 1, "twnm/twnp Z. 102 wuerfelt gar nicht"_s);
}

// Die Schatzhoehle druckt die Meldung, zieht aber keinen Trefferpunkt ab
// (`twnm` Z. 3282 ohne `HP=HP-1`). Zusammen mit der Regel oben heisst das:
// dort erscheint "DU HUNGERST!" in jedem Zug, ohne dass der Charakter
// stirbt -- der Gegenfall zu Burg Kroloc, wo genau das toedlich ist.
void TestDungeonHungerEveryTurn::test_the_treasure_cave_prints_every_turn_but_does_not_kill() {
    Ref<WorldTurnProcessor> processor = make<WorldTurnProcessor>();
    processor->rng->set_seed(20260820);
    processor->hunger_chance_denominator = DungeonTurnProcessor::HUNGER_CHANCE_DENOMINATOR;
    processor->hunger_damage_points = DungeonTurnProcessor::HUNGER_DAMAGE_BY_DUNGEON()["schatzhoehle"_s].to<Int>();
    Ref<CharacterData> character = _starving_character();
    Int before = character->vitality;
    assert_eq(_count_hunger_turns(processor, character), TURNS, "Die Meldung muss trotzdem jeden Zug kommen"_s);
    assert_eq(character->vitality, before, "twnm Z. 3282 zieht keinen Trefferpunkt ab"_s);
    Ref<WorldTurnProcessor> deadly = make<WorldTurnProcessor>();
    deadly->rng->set_seed(20260820);
    deadly->hunger_chance_denominator = DungeonTurnProcessor::HUNGER_CHANCE_DENOMINATOR;
    deadly->hunger_damage_points = DungeonTurnProcessor::HUNGER_DAMAGE_BY_DUNGEON()["kroloc_castle"_s].to<Int>();
    Ref<CharacterData> victim = _starving_character();
    Int victim_before = victim->vitality;
    _count_hunger_turns(deadly, victim);
    assert_eq(victim->vitality, victim_before - TURNS, "twnp Z. 3282 zieht in JEDEM Zug einen Trefferpunkt ab"_s);
}

static const ClassBinder<TestDungeonHungerEveryTurn> binder_TestDungeonHungerEveryTurn(
    "TestDungeonHungerEveryTurn", "res://tests/test_dungeon_hunger_every_turn.gd", [](ClassInfo& c) {
        c.test("test_the_dungeon_starves_on_every_single_turn", &TestDungeonHungerEveryTurn::test_the_dungeon_starves_on_every_single_turn);
        c.test("test_the_world_map_still_rolls", &TestDungeonHungerEveryTurn::test_the_world_map_still_rolls);
        c.test("test_the_default_is_the_world_map_rule", &TestDungeonHungerEveryTurn::test_the_default_is_the_world_map_rule);
        c.test(
            "test_the_treasure_cave_prints_every_turn_but_does_not_kill",
            &TestDungeonHungerEveryTurn::test_the_treasure_cave_prints_every_turn_but_does_not_kill);
    });

}  // namespace ddd
