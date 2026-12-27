// Uebersetzt aus tests/test_death_end_to_end.gd
#include "tests/suite.h"

#include "game/boot/start_menu_state.h"
#include "game/character/character_data.h"
#include "game/combat/combat_action.h"
#include "game/combat/combat_actor_state.h"
#include "game/combat/combat_state.h"
#include "game/core/boot.h"
#include "game/core/game_state.h"
#include "game/death/death_cause_data.h"
#include "game/death/death_flow_controller.h"
#include "game/death/death_result.h"
#include "game/death/death_state.h"
#include "game/map/world_tile_types.h"
#include "game/world/world_encounter_data.h"

namespace ddd {

// Durchlaeuft die vollstaendige Kette Kampftod -> DeathFlowController ->
// Startmenue -> Neues Spiel bzw. Laden in einem einzigen Testlauf (siehe
// docs/death_and_game_over_validation.md). Nutzt change_scene_on_death=false,
// damit die Kette ohne echten SceneTree-Szenenwechsel pruefbar ist -- der
// echte Szenenwechsel/Tastatureingaben werden per Live-MCP-Lauf validiert
// (siehe Abschlussbericht).
class TestDeathEndToEnd : public McpTestSuite {
    DDD_CLASS(TestDeathEndToEnd, McpTestSuite)
public:
    Ref<GameStateData> _created_game_state;

    String suite_name() override;
    Ref<SceneTree> _scene_tree();
    Ref<GameStateData> _game_state();
    Ref<GameStateData> _reset_state();
    void _cleanup_created_state();
    Ref<WorldEncounterData> _bridge_encounter();
    Ref<CombatAction> _wait_action(Ref<CombatState> combat);
    void test_combat_death_end_to_end_then_new_game();
    void test_death_inside_location_reaches_title_menu_via_same_flow();
};

String TestDeathEndToEnd::suite_name() {
    return "death_end_to_end"_s;
}

Ref<SceneTree> TestDeathEndToEnd::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<GameStateData> TestDeathEndToEnd::_game_state() {
    Ref<SceneTree> tree = _scene_tree();
    if (tree == nullptr) {
        return nullptr;
    }
    Ref<GameStateData> existing = cast<GameStateData>(tree->root->get_node_or_null("GameState"_s));
    if (existing != nullptr) {
        return existing;
    }
    _created_game_state = make<GameStateData>();
    _created_game_state->name = "GameState"_s;
    tree->root->add_child(_created_game_state);
    return _created_game_state;
}

Ref<GameStateData> TestDeathEndToEnd::_reset_state() {
    Ref<GameStateData> state = _game_state();
    assert_true(state != nullptr, "GameState ist nicht verfuegbar"_s);
    state->reset_for_tests();
    return state;
}

void TestDeathEndToEnd::_cleanup_created_state() {
    if (_created_game_state != nullptr) {
        _created_game_state->queue_free();
        _created_game_state = nullptr;
    }
}

Ref<WorldEncounterData> TestDeathEndToEnd::_bridge_encounter() {
    Ref<WorldEncounterData> encounter = make<WorldEncounterData>("e2e_test"_s);
    encounter->enemy_name = "Brueckentrolle"_s;
    encounter->enemy_count = 1;
    encounter->terrain_id = WorldTileTypes::Id::TERRAIN_BRIDGE;
    encounter->world_position = Vector2i(70, 70);
    encounter->player_level = 1;
    encounter->travel_mode = WorldTileTypes::TravelMode::FOOT;
    return encounter;
}

Ref<CombatAction> TestDeathEndToEnd::_wait_action(Ref<CombatState> combat) {
    Ref<CombatAction> action = make<CombatAction>();
    action->actor_instance_id = combat->player_actor->actor_instance_id;
    action->action_type = CombatAction::Type::WAIT;
    return action;
}

void TestDeathEndToEnd::test_combat_death_end_to_end_then_new_game() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->character->character_name = "ALTHELD"_s;
    state->character->attack = 0;
    state->character->defense = 0;
    bool found = false;
    for (Int seed_value = 0; seed_value < 300; ++seed_value) {
        Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
        rng->set_seed(seed_value);
        Ref<CombatState> combat = make<CombatState>();
        combat->initialize_from_encounter(_bridge_encounter(), rng);
        combat->character = state->character;
        combat->game_state = state;
        state->character->vitality = 1;
        state->character->vitality_max = 99;
        combat->enemy_actors[0]->position = combat->player_actor->position + Vector2i::RIGHT;
        combat->apply_player_action(_wait_action(combat));
        if (state->character->vitality <= 0) {
            found = true;
            break;
        }
    }
    assert_true(found, "kein toedlicher Seed innerhalb von 300 Versuchen gefunden"_s);
    assert_true(state->death_state->is_dead());
    assert_eq(state->death_state->cause, DeathCauseData::Cause::MONSTER);
    // Schritt 2: DeathFlowController baut die (hier simulierte) Szene ab und
    // startet die Todesszene.
    Ref<DeathFlowController> flow = make<DeathFlowController>();
    flow->change_scene_on_death = false;
    _scene_tree()->root->add_child(flow);
    flow->begin_death_flow();
    assert_true(state->death_state->death_scene_active);
    // Schritt 3: Todesszene beendet -- Runtime wird verworfen, Startmenue
    // wird wieder angeboten.
    flow->finish_death_and_return_to_title();
    assert_true(state->death_state->is_alive());
    assert_eq(state->character, Variant());
    assert_false(state->has_active_combat());
    // Schritt 4: "N" erzeugt einen vollstaendig frischen Zustand.
    // Originalgetreue Reihenfolge (siehe docs/boot_state_order_correction.md):
    // das Intro lief bereits beim allerersten Programmstart -- ein
    // Rueckkehr-zum-Startmenue nach Tod zeigt es nicht erneut.
    state->has_shown_boot_intro = true;
    Ref<PackedScene> packed =
        cast<PackedScene>(ResourceLoader::load("res://scenes/boot/boot.tscn"_s, ""_s, ResourceLoader::CACHE_MODE_IGNORE_DEEP));
    Ref<BootController> boot = cast<BootController>(packed->instantiate());
    boot->change_scene_on_start = false;
    _scene_tree()->root->add_child(boot);
    assert_eq(boot->boot_state, BootController::BootState::START_MENU, "Startmenue muss N/L wieder anbieten"_s);
    boot->_on_start_action_selected(StartMenuState::Action::NEW_GAME);
    assert_eq(boot->requested_target_scene_path, BootController::CHARACTER_CREATION_SCENE_PATH);
    assert_eq(state->player_map_position, GameStateData::NEW_GAME_START_POSITION);
    assert_true(state->death_state->is_alive());
    assert_eq(state->death_state->cause, DeathCauseData::Cause::NONE);
    boot->queue_free();
    flow->queue_free();
    _cleanup_created_state();
}

// Belegt zusaetzlich, dass ein Tod ausserhalb des Kampfes (z.B. waehrend
// sich der Spieler in einem Ort/Dialog befindet) strukturell denselben Weg
// nimmt: DeathFlowController kennt keine Sonderfaelle je Ausloeser, jeder
// Tod fuehrt ueber denselben Rueckbaupfad zurueck zum Startmenue.
void TestDeathEndToEnd::test_death_inside_location_reaches_title_menu_via_same_flow() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->is_inside_location = true;
    state->character->vitality = 0;
    Ref<DeathResult> result = state->request_death(DeathCauseData::Cause::POISON, ""_s, "world_turn"_s);
    assert_true(result->triggered);
    assert_true(state->death_state->conversation_aborted);
    Ref<DeathFlowController> flow = make<DeathFlowController>();
    flow->change_scene_on_death = false;
    _scene_tree()->root->add_child(flow);
    flow->begin_death_flow();
    flow->finish_death_and_return_to_title();
    assert_true(state->death_state->is_alive());
    assert_false(state->is_inside_location, "kein alter Ortszustand nach Rueckkehr"_s);
    flow->queue_free();
    _cleanup_created_state();
}

static const ClassBinder<TestDeathEndToEnd> binder_TestDeathEndToEnd(
    "TestDeathEndToEnd", "res://tests/test_death_end_to_end.gd", [](ClassInfo& c) {
        c.test("test_combat_death_end_to_end_then_new_game", &TestDeathEndToEnd::test_combat_death_end_to_end_then_new_game);
        c.test(
            "test_death_inside_location_reaches_title_menu_via_same_flow",
            &TestDeathEndToEnd::test_death_inside_location_reaches_title_menu_via_same_flow);
    });

}  // namespace ddd
