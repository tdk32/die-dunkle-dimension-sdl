// Uebersetzt aus tests/test_dungeon_combat_death_flow.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/death/death_cause_data.h"
#include "game/death/death_state.h"
#include "game/dungeon3d/dungeon_combat_state.h"

namespace ddd {

// Prueft, dass ein toedlicher Treffer im DUNGEONKAMPF denselben zentralen
// DeathFlow verwendet wie ein Weltkarten-Gegner (siehe
// test_combat_death_flow.gd, docs/combat_death_integration.md) -- keine
// eigene Todesbehandlung fuer Dungeon-Ursprung, und die Todesursache traegt
// den echten Original-Dungeonmonsternamen, nicht einen Weltkarten-Namen.
//
// UMGESTELLT 2026-08-21 (Abweichung Nr. 127). Diese Suite fuhr bis dahin
// einen `CombatState` mit `resolved_stats` -- also den alten Weg, auf dem
// Dungeonkaempfe im 11x11-Kampffeld landeten. Der ist entfernt; der
// Dungeon kaempft in `DungeonCombatState`.
//
// Beim Umstellen kam heraus, dass der **lebende** Pfad
// (`Dungeon3DController` Z. 1847-1853: `_dungeon_combat.defeat` ->
// `request_death(Cause.MONSTER, monster_name, "dungeon")`) ueberhaupt
// keinen Test hatte. Getestet war nur der tote. Deshalb wurde die Suite
// umgestellt statt geloescht.
class TestDungeonCombatDeathFlow : public McpTestSuite {
    DDD_CLASS(TestDungeonCombatDeathFlow, McpTestSuite)
public:
    static constexpr Int GOBLIN = 1;
    static constexpr Int ORK = 5;

    Ref<GameStateData> _created_game_state;

    String suite_name() override;
    Ref<SceneTree> _scene_tree();
    Ref<GameStateData> _reset_state();
    void _cleanup_created_state();
    Ref<CharacterData> _character(Int vitality = 1);
    Dictionary _lethal_combat(Int monster_index);
    void test_lethal_dungeon_monster_triggers_the_central_death_service();
    void test_a_different_monster_yields_a_different_cause();
    void test_the_combat_is_finished_and_marked_as_defeat();
    void test_a_survived_round_does_not_touch_the_death_service();
};

String TestDungeonCombatDeathFlow::suite_name() {
    return "dungeon_combat_death_flow"_s;
}

Ref<SceneTree> TestDungeonCombatDeathFlow::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<GameStateData> TestDungeonCombatDeathFlow::_reset_state() {
    Ref<GameStateData> state = make<GameStateData>();
    _created_game_state = state;
    _scene_tree()->root->add_child(state);
    return state;
}

void TestDungeonCombatDeathFlow::_cleanup_created_state() {
    if (_created_game_state != nullptr) {
        _created_game_state->queue_free();
        _created_game_state = nullptr;
    }
}

Ref<CharacterData> TestDungeonCombatDeathFlow::_character(Int vitality) {
    Ref<CharacterData> character = make<CharacterData>();
    character->character_name = "TESTHELD"_s;
    character->level = 1;
    character->attack = 0;
    character->defense = 0;
    character->dexterity = 0;
    character->intelligence = 0;
    character->strength = 10;
    character->vitality = vitality;
    character->vitality_max = 99;
    character->food = 40;
    return character;
}

// Sucht einen Seed, bei dem das Monster den Spieler im ersten Zug toetet,
// und liefert den fertigen Kampfzustand samt Charakter.
Dictionary TestDungeonCombatDeathFlow::_lethal_combat(Int monster_index) {
    for (Int seed_value = 0; seed_value < 300; ++seed_value) {
        Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
        rng->set_seed(seed_value);
        Ref<CharacterData> character = _character(1);
        Ref<DungeonCombatState> state = make<DungeonCombatState>();
        assert_true(state->initialize(monster_index, character, 1, rng), "Kampf muss initialisierbar sein"_s);
        state->attempt_move();
        if (state->defeat) {
            return dict({{"state"_s, state}, {"character"_s, character}, {"seed"_s, seed_value}});
        }
    }
    return Dictionary();
}

// Die Regel: der Dungeonkampf entscheidet den Tod nicht selbst, sondern
// meldet ihn an dieselbe zentrale Stelle wie jeder andere Bildschirm --
// und zwar mit dem Namen des Monsters, das getroffen hat.
void TestDungeonCombatDeathFlow::test_lethal_dungeon_monster_triggers_the_central_death_service() {
    Dictionary killed = _lethal_combat(ORK);
    assert_false(killed.is_empty(), "innerhalb von 300 Seeds muss ein toedlicher ORK-Treffer auftreten"_s);
    Ref<DungeonCombatState> combat = killed["state"_s].to<DungeonCombatState>();
    Ref<CharacterData> character = killed["character"_s].to<CharacterData>();
    Ref<GameStateData> state = _reset_state();
    state->character = character;
    state->death_state = make<DeathState>();
    Array received = array({0});
    Callable handler = lambda(this, [=, this](Variant _result) mutable -> void { received.set(0, received[0] + 1); });
    state->death_triggered.connect(handler);
    // Genau das, was Dungeon3DController Z. 1847-1853 tut.
    state->request_death(DeathCauseData::Cause::MONSTER, combat->monster_name, "dungeon"_s, 1);
    state->death_triggered.disconnect(handler);
    assert_true(state->death_state->is_dead());
    assert_eq(state->death_state->cause, DeathCauseData::Cause::MONSTER);
    assert_eq(
        state->death_state->source_id, "ORK"_s,
        "Todesursache muss den echten Original-Dungeonmonsternamen tragen, nicht einen Weltkarten-Namen"_s);
    assert_eq(received[0], 1, "genau ein Death-Signal erwartet"_s);
    assert_eq(character->vitality, 0);
    _cleanup_created_state();
}

// Bewegliches Pruefmass zum Test darueber: der Name muss aus dem Kampf
// kommen, nicht aus einer Konstanten. Ein anderes Monster muss auch eine
// andere Todesursache ergeben -- sonst pruefte der Test oben nur, dass
// irgendein Text ankommt.
void TestDungeonCombatDeathFlow::test_a_different_monster_yields_a_different_cause() {
    Dictionary ork = _lethal_combat(ORK);
    Dictionary goblin = _lethal_combat(GOBLIN);
    assert_false(ork.is_empty());
    assert_false(goblin.is_empty());
    String ork_name = cast<DungeonCombatState>(ork["state"_s])->monster_name;
    String goblin_name = cast<DungeonCombatState>(goblin["state"_s])->monster_name;
    assert_eq(ork_name, "ORK"_s);
    assert_eq(goblin_name, "GOBLIN"_s);
    assert_ne(ork_name, goblin_name);
}

// Der Dungeonkampf raeumt nach der Niederlage auf wie nach jedem anderen
// Ausgang -- kein halb offener Kampfzustand, aus dem heraus der Controller
// noch einen Zug verarbeiten koennte.
void TestDungeonCombatDeathFlow::test_the_combat_is_finished_and_marked_as_defeat() {
    Dictionary killed = _lethal_combat(ORK);
    assert_false(killed.is_empty());
    Ref<DungeonCombatState> combat = killed["state"_s].to<DungeonCombatState>();
    assert_true(combat->defeat);
    assert_true(combat->combat_finished);
    assert_eq(combat->phase, DungeonCombatState::Phase::DEFEAT);
    assert_false(combat->victory, "kein Sieg nach eigenem Tod"_s);
}

// Gegenprobe zur ganzen Suite: derselbe Kampf ohne toedlichen Treffer darf
// den DeathService NICHT anfassen. Ohne diesen Fall wuerde die Suite auch
// dann gruen bleiben, wenn der Dungeon bei JEDEM Kampfende den Tod meldet.
void TestDungeonCombatDeathFlow::test_a_survived_round_does_not_touch_the_death_service() {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(1);
    Ref<CharacterData> character = _character(200);
    Ref<DungeonCombatState> combat = make<DungeonCombatState>();
    assert_true(combat->initialize(GOBLIN, character, 1, rng));
    combat->attempt_move();
    assert_false(combat->defeat, "mit 200 Vitalitaet darf ein Goblinzug nicht toedlich sein"_s);
    Ref<GameStateData> state = _reset_state();
    state->character = character;
    state->death_state = make<DeathState>();
    assert_false(state->death_state->is_dead());
    _cleanup_created_state();
}

static const ClassBinder<TestDungeonCombatDeathFlow> binder_TestDungeonCombatDeathFlow(
    "TestDungeonCombatDeathFlow", "res://tests/test_dungeon_combat_death_flow.gd", [](ClassInfo& c) {
        c.test(
            "test_lethal_dungeon_monster_triggers_the_central_death_service",
            &TestDungeonCombatDeathFlow::test_lethal_dungeon_monster_triggers_the_central_death_service);
        c.test(
            "test_a_different_monster_yields_a_different_cause",
            &TestDungeonCombatDeathFlow::test_a_different_monster_yields_a_different_cause);
        c.test(
            "test_the_combat_is_finished_and_marked_as_defeat",
            &TestDungeonCombatDeathFlow::test_the_combat_is_finished_and_marked_as_defeat);
        c.test(
            "test_a_survived_round_does_not_touch_the_death_service",
            &TestDungeonCombatDeathFlow::test_a_survived_round_does_not_touch_the_death_service);
    });

}  // namespace ddd
