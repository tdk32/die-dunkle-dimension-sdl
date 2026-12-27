// Uebersetzt aus tests/test_combat_completion.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/combat/combat_action.h"
#include "game/combat/combat_action_result.h"
#include "game/combat/combat_actor_state.h"
#include "game/combat/combat_completion_result.h"
#include "game/combat/combat_completion_service.h"
#include "game/combat/combat_field_controller.h"
#include "game/combat/combat_state.h"
#include "game/core/game_state.h"
#include "game/map/world_tile_types.h"
#include "game/progression/experience_result.h"
#include "game/ui/ingame_screen.h"
#include "game/world/world_encounter_data.h"

namespace ddd {

// Prueft CombatCompletionService und den regulaeren Kampfabschluss/Rueckkehr
// im CombatFieldController (Aufgabenstufe 3, siehe
// docs/combat_completion_analysis.md, docs/combat_escape_analysis.md fuer
// den Fluchtausgang).
class TestCombatCompletion : public McpTestSuite {
    DDD_CLASS(TestCombatCompletion, McpTestSuite)
public:
    static constexpr Int TROLL_ESCAPE_PENALTY = 12;  // data/enemies/combat_enemy_stats.json Index TROLL

    Ref<GameStateData> _created_game_state;

    String suite_name() override;
    Ref<SceneTree> _scene_tree();
    Ref<GameStateData> _game_state();
    Ref<GameStateData> _reset_state();
    void _cleanup_created_state();
    Ref<WorldEncounterData> _bridge_encounter();
    Ref<CombatState> _finished_combat(Int seed_value, bool victory);
    Ref<CombatState> _escaped_combat(Int seed_value);
    Ref<CombatAction> _escape_move_action(Ref<CombatState> combat);
    void test_complete_reports_escaped_outcome_without_victory_or_defeat();
    void test_complete_reports_no_victory_or_defeat_banner_after_escape();
    void test_complete_reports_negative_net_experience_after_escape();
    void test_complete_twice_after_escape_does_not_reprocess();
    void test_complete_rejects_unfinished_combat();
    void test_complete_reports_victory_with_credited_experience();
    void test_complete_reports_defeat_without_reviving_character();
    void test_victory_still_carries_its_banner_at_exactly_the_window_width();
    void test_complete_twice_does_not_reprocess();
    void test_complete_reports_level_up_available_without_applying_it();
    Ref<CombatFieldController> _load_combat_field(Int rng_seed);
    void _attack_right(Ref<CombatFieldController> scene);
    bool _messages_contain(TypedArray<String> messages, String keyword);
    Ref<CombatFieldController> _victorious_scene(Ref<GameStateData> state);
    void test_victory_returns_without_a_keypress();
    void test_the_victory_lines_are_handed_to_the_next_scene();
    void test_debug_return_during_active_combat_grants_no_experience();
    void _escape_left(Ref<CombatFieldController> scene);
    Ref<CombatFieldController> _escaped_scene(Ref<GameStateData> state, Int seed_value = 1);
    void test_escape_returns_without_a_keypress();
    void test_escape_returns_to_origin_and_preserves_experience_penalty();
    void test_confirming_escape_leaves_vitality_and_equipment_untouched();
};

String TestCombatCompletion::suite_name() {
    return "combat_completion"_s;
}

Ref<SceneTree> TestCombatCompletion::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<GameStateData> TestCombatCompletion::_game_state() {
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

Ref<GameStateData> TestCombatCompletion::_reset_state() {
    Ref<GameStateData> state = _game_state();
    assert_true(state != nullptr, "GameState ist nicht verfuegbar"_s);
    state->reset_for_tests();
    return state;
}

void TestCombatCompletion::_cleanup_created_state() {
    if (_created_game_state != nullptr) {
        _created_game_state->queue_free();
        _created_game_state = nullptr;
    }
}

Ref<WorldEncounterData> TestCombatCompletion::_bridge_encounter() {
    Ref<WorldEncounterData> encounter = make<WorldEncounterData>("completion_test"_s);
    encounter->enemy_name = "Brueckentrolle"_s;
    encounter->enemy_count = 1;
    encounter->terrain_id = WorldTileTypes::Id::TERRAIN_BRIDGE;
    encounter->world_position = Vector2i(58, 84);
    encounter->player_level = 1;
    encounter->travel_mode = WorldTileTypes::TravelMode::FOOT;
    return encounter;
}

// --- CombatCompletionService (isolierte CombatState-Manipulation, keine Szene) ---

Ref<CombatState> TestCombatCompletion::_finished_combat(Int seed_value, bool victory) {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(seed_value);
    Ref<CombatState> combat = make<CombatState>();
    combat->initialize_from_encounter(_bridge_encounter(), rng);
    Ref<CharacterData> character = make<CharacterData>();
    character->character_name = "TESTHELD"_s;
    character->level = 1;
    character->vitality = 99;
    character->vitality_max = 99;
    combat->character = character;
    combat->return_world_position = Vector2i(58, 84);
    if (victory) {
        combat->enemy_actors = TypedArray<Ref<CombatActorState>>();
        combat->combat_finished = true;
        combat->victory = true;
        combat->defeated_enemy_ids = array_of<String>({"enemy_0"_s});
        combat->total_experience_awarded = 12;
        character->experience = 12;
    } else {
        character->vitality = 0;
        combat->combat_finished = true;
        combat->defeat = true;
        combat->defeat_cause = "MONSTER"_s;
    }
    return combat;
}

// --- Flucht (Aufgabenstufe 3, siehe docs/combat_escape_analysis.md) ---

Ref<CombatState> TestCombatCompletion::_escaped_combat(Int seed_value) {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(seed_value);
    Ref<CombatState> combat = make<CombatState>();
    combat->initialize_from_encounter(_bridge_encounter(), rng);
    Ref<CharacterData> character = make<CharacterData>();
    character->character_name = "TESTHELD"_s;
    character->level = 1;
    character->experience = 0;
    character->vitality = 99;
    character->vitality_max = 99;
    combat->character = character;
    combat->return_world_position = Vector2i(58, 84);
    combat->player_actor->position = Vector2i(0, 5);
    Ref<CombatActionResult> result = combat->apply_player_action(_escape_move_action(combat));
    assert_true(combat->escaped, "Testvoraussetzung: Flucht muss ausgeloest worden sein"_s);
    assert_true(result->action_consumed);
    return combat;
}

Ref<CombatAction> TestCombatCompletion::_escape_move_action(Ref<CombatState> combat) {
    Ref<CombatAction> action = make<CombatAction>();
    action->actor_instance_id = combat->player_actor->actor_instance_id;
    action->action_type = CombatAction::Type::MOVE;
    action->direction = Vector2i::LEFT;
    action->source_position = combat->player_actor->position;
    action->target_position = combat->player_actor->position + Vector2i::LEFT;
    return action;
}

void TestCombatCompletion::test_complete_reports_escaped_outcome_without_victory_or_defeat() {
    Ref<CombatState> combat = _escaped_combat(1);
    Ref<CombatCompletionResult> result = CombatCompletionService::complete(combat);
    assert_eq(result->outcome, CombatCompletionResult::Outcome::ESCAPED);
    assert_true(result->escaped);
    assert_false(result->victory);
    assert_false(result->defeat);
    assert_true(result->return_allowed, "regulaere Rueckkehr bleibt nach Flucht moeglich"_s);
    assert_true(result->character_alive);
    assert_eq(result->world_position, Vector2i(58, 84));
}

void TestCombatCompletion::test_complete_reports_no_victory_or_defeat_banner_after_escape() {
    Ref<CombatState> combat = _escaped_combat(1);
    Ref<CombatCompletionResult> result = CombatCompletionService::complete(combat);
    assert_false(_messages_contain(result->messages, "SIEG"_s));
    assert_false(_messages_contain(result->messages, "NIEDERLAGE"_s));
}

void TestCombatCompletion::test_complete_reports_negative_net_experience_after_escape() {
    Ref<CombatState> combat = _escaped_combat(1);
    Ref<CombatCompletionResult> result = CombatCompletionService::complete(combat);
    assert_eq(
        result->experience_result->experience_gained, -TROLL_ESCAPE_PENALTY,
        "Nettoeffekt ist die negative Fluchtstrafe (kein Gegner zuvor getoetet)"_s);
    assert_eq(result->experience_result->experience_after, 0, "Untergrenze 0 -- Erfahrung kann durch Flucht nicht negativ werden"_s);
    assert_eq(combat->character->level, result->experience_result->level_after, "kein Stufenaufstieg/-abstieg durch Flucht"_s);
}

void TestCombatCompletion::test_complete_twice_after_escape_does_not_reprocess() {
    Ref<CombatState> combat = _escaped_combat(1);
    Ref<CombatCompletionResult> first = CombatCompletionService::complete(combat);
    assert_true(first->progression_processed);
    Ref<CombatCompletionResult> second = CombatCompletionService::complete(combat);
    assert_false(second->progression_processed);
    assert_true(second->escaped);
    assert_true(second->return_allowed);
}

void TestCombatCompletion::test_complete_rejects_unfinished_combat() {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(1);
    Ref<CombatState> combat = make<CombatState>();
    combat->initialize_from_encounter(_bridge_encounter(), rng);
    Ref<CombatCompletionResult> result = CombatCompletionService::complete(combat);
    assert_false(result->errors.is_empty());
    assert_false(result->return_allowed);
}

void TestCombatCompletion::test_complete_reports_victory_with_credited_experience() {
    Ref<CombatState> combat = _finished_combat(1, true);
    Ref<CombatCompletionResult> result = CombatCompletionService::complete(combat);
    assert_eq(result->outcome, CombatCompletionResult::Outcome::VICTORY);
    assert_true(result->victory);
    assert_true(result->return_allowed);
    assert_true(result->character_alive);
    assert_eq(result->defeated_enemy_count, 1);
    assert_eq(result->world_position, Vector2i(58, 84));
    assert_true(_messages_contain(result->messages, "SIEG"_s));
    assert_true(result->experience_result != nullptr);
    assert_eq(result->experience_result->experience_gained, 12);
}

void TestCombatCompletion::test_complete_reports_defeat_without_reviving_character() {
    Ref<CombatState> combat = _finished_combat(1, false);
    Ref<CombatCompletionResult> result = CombatCompletionService::complete(combat);
    assert_eq(result->outcome, CombatCompletionResult::Outcome::DEFEAT);
    assert_true(result->defeat);
    assert_false(result->character_alive, "keine erfundene Wiederbelebung"_s);
    assert_eq(combat->character->vitality, 0);
    assert_true(result->return_allowed, "regulaere Rueckkehr bleibt nach Niederlage moeglich"_s);
    // Abweichung Nr. 136: KEIN Niederlagenbanner. Das Original kennt die
    // Niederlage nicht als Kampfausgang -- HP unter 1 springt nach `twna`
    // Z. 530 in den Todesbildschirm. Bis zum 2026-08-21 forderte dieser Test
    // ein erfundenes "----- NIEDERLAGE -----" ein, das ausserdem nie
    // angezeigt wurde (CombatFieldController Z. 1247 kehrt vorher zurueck).
    assert_false(_messages_contain(result->messages, "NIEDERLAGE"_s));
}

// Bewegliches Pruefmass zum Test darueber: der Sieg hat sehr wohl ein
// Banner, und zwar mit exakt der Fensterbreite. Ohne diesen Gegenfall waere
// "kein Banner" auch dann erfuellt, wenn `_build_messages()` gar nichts mehr
// erzeugte.
void TestCombatCompletion::test_victory_still_carries_its_banner_at_exactly_the_window_width() {
    Ref<CombatState> combat = _finished_combat(1, true);
    Ref<CombatCompletionResult> result = CombatCompletionService::complete(combat);
    assert_true(_messages_contain(result->messages, "SIEG"_s), "%s"_s % array({result->messages}));
    for (String message : result->messages) {
        for (String line : message.split("\n"_s)) {
            assert_true(
                line.length() <= IngameScreen::MESSAGE_LOG_LINE_WIDTH, "'%s' ist %d Zeichen breit"_s % array({line, line.length()}));
        }
    }
}

void TestCombatCompletion::test_complete_twice_does_not_reprocess() {
    Ref<CombatState> combat = _finished_combat(1, true);
    Ref<CombatCompletionResult> first = CombatCompletionService::complete(combat);
    assert_true(first->progression_processed);
    Ref<CombatCompletionResult> second = CombatCompletionService::complete(combat);
    assert_false(second->progression_processed, "zweite Verarbeitung darf nicht erneut stattfinden"_s);
    assert_true(second->return_allowed, "Rueckkehr bleibt trotzdem erlaubt"_s);
    assert_true(second->messages.is_empty(), "keine doppelte Meldungsausgabe"_s);
}

// Ueberschreiten einer Schwelle beim Abschluss macht einen Aufstieg nur
// erkennbar (siehe docs/progression_system_analysis.md Abschnitt 3) -- die
// Stufe bleibt unveraendert, keine Stufenaufstiegsmeldung wird erfunden.
void TestCombatCompletion::test_complete_reports_level_up_available_without_applying_it() {
    Ref<CombatState> combat = _finished_combat(1, true);
    combat->character->experience = 100;
    combat->character->level = 1;
    combat->total_experience_awarded = 100;
    Ref<CombatCompletionResult> result = CombatCompletionService::complete(combat);
    assert_eq(result->experience_result->level_before, 1);
    assert_eq(result->experience_result->level_after, 1, "kein automatischer Aufstieg beim Kampfabschluss"_s);
    assert_true(result->experience_result->level_up_available);
    assert_eq(result->experience_result->available_level_ups, 1);
    assert_eq(combat->character->level, 1);
    assert_false(_messages_contain(result->messages, "STUFE"_s), "keine erfundene Stufenaufstiegsmeldung"_s);
}

// --- CombatFieldController-Verdrahtung (volle Szene) ---

Ref<CombatFieldController> TestCombatCompletion::_load_combat_field(Int rng_seed) {
    Ref<PackedScene> packed_scene = cast<PackedScene>(load("res://scenes/combat/combat_field.tscn"_s));
    Ref<CombatFieldController> scene = cast<CombatFieldController>(packed_scene->instantiate());
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(rng_seed);
    scene->set_rng(rng);
    _scene_tree()->root->add_child(scene);
    // NOTIFICATION_READY von Hand: `add_child()` stellt sie nicht selbst zu.
    // Godot tut das im naechsten Frame, und der headless-Ersatzlaeufer
    // arbeitet alle Suiten in `_initialize()` ab, ohne einen einzigen
    // Frame -- jedes `@onready`-Feld der Szene bliebe null (2026-09-07
    // gemessen). Im EDITOR stellt `add_child()` READY dagegen SOFORT zu --
    // dort liefe `_ready()` sonst ein zweites Mal (am 2026-09-07 gemessen:
    // `is_node_ready()` ist direkt hinter `add_child()` schon wahr). Daher
    // die Abfrage davor.
    if (!scene->is_node_ready()) {
        scene->propagate_notification(Node::NOTIFICATION_READY);
    }
    return scene;
}

void TestCombatCompletion::_attack_right(Ref<CombatFieldController> scene) {
    Ref<InputEventKey> attack_event = make<InputEventKey>();
    attack_event->physical_keycode = KEY_A;
    attack_event->pressed = true;
    scene->_unhandled_input(attack_event);
    Ref<InputEventKey> direction_event = make<InputEventKey>();
    direction_event->keycode = KEY_RIGHT;
    direction_event->physical_keycode = KEY_RIGHT;
    direction_event->pressed = true;
    scene->_unhandled_input(direction_event);
}

bool TestCombatCompletion::_messages_contain(TypedArray<String> messages, String keyword) {
    for (String message : messages) {
        if (message.contains(keyword)) {
            return true;
        }
    }
    return false;
}

// Toetet den einzigen Gegner ueber die volle Eingabekette (Angriffstaste +
// Richtung) und liefert die Szene NACH dem Abschluss, oder null falls
// innerhalb der Seed-Grenze kein toedlicher Treffer auftrat.
//
// Seit Nr. 262 kehrt der Kampf ohne Tastendruck zurueck -- erkennbar am
// Uebergang, nicht mehr an einem Wartezustand.
Ref<CombatFieldController> TestCombatCompletion::_victorious_scene(Ref<GameStateData> state) {
    for (Int seed_value = 0; seed_value < 300; ++seed_value) {
        state->reset_for_tests();
        state->begin_new_game();
        state->character->attack = 20;
        state->character->defense = 0;
        state->player_map_position = Vector2i(58, 84);
        state->begin_encounter(_bridge_encounter());
        Ref<CombatFieldController> scene = _load_combat_field(seed_value);
        Ref<CombatState> combat = state->active_combat;
        combat->enemy_actors[0]->position = combat->player_actor->position + Vector2i::RIGHT;
        combat->enemy_actors[0]->current_vitality = 1;
        _attack_right(scene);
        if (scene->is_transitioning_to_overworld()) {
            return scene;
        }
        scene->queue_free();
    }
    return nullptr;
}

// Abweichung Nr. 262: `twna` Z. 258 endet auf `GOSUB466:GOTO3` -- kein
// `WAIT198,1`, kein `GETU$`. Der Sieg kehrt ohne Tastendruck zurueck.
void TestCombatCompletion::test_victory_returns_without_a_keypress() {
    Ref<GameStateData> state = _reset_state();
    Ref<CombatFieldController> scene = _victorious_scene(state);
    assert_true(scene != nullptr, "innerhalb von 300 Seeds muss ein toedlicher Treffer auftreten"_s);
    assert_true(scene->is_transitioning_to_overworld(), "der Sieg wartet noch auf eine Taste"_s);
    assert_false(state->has_active_combat(), "der Kampfzustand haengt noch"_s);
    assert_false(state->has_pending_encounter());
    assert_eq(state->player_map_position, Vector2i(58, 84));
    assert_eq(state->character->experience, 12, "Erfahrung beim Todesstoss gutgeschrieben (Aufgabenstufe 2)"_s);
    scene->queue_free();
    _cleanup_created_state();
}

// Nr. 262: die Abschlusszeilen ueberleben den Szenenwechsel -- im Original
// bleiben sie schlicht im Fenster stehen, weil dort kein Bildschirm wechselt.
void TestCombatCompletion::test_the_victory_lines_are_handed_to_the_next_scene() {
    Ref<GameStateData> state = _reset_state();
    Ref<CombatFieldController> scene = _victorious_scene(state);
    assert_true(scene != nullptr, "innerhalb von 300 Seeds muss ein toedlicher Treffer auftreten"_s);
    Array carried = state->take_carried_screen_messages();
    assert_true(!carried.is_empty(), "kein Fensterinhalt fuer die Rueckkehrszene abgelegt"_s);
    TypedArray<String> all_lines;
    for (Variant entry : carried) {
        all_lines.append(to_string(invoke(entry, "get"_s, "text"_s, ""_s)));
    }
    assert_true(_messages_contain(all_lines, "SIEG"_s), "die Siegzeile fehlt: %s"_s % str(all_lines));
    // Das GANZE Fenster wandert mit -- im Original steht die Trefferkette
    // nach dem Sieg ebenfalls noch da.
    assert_true(_messages_contain(all_lines, "GETÖTET!"_s), "die Trefferkette fehlt: %s"_s % str(all_lines));
    scene->queue_free();
    _cleanup_created_state();
}

void TestCombatCompletion::test_debug_return_during_active_combat_grants_no_experience() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->player_map_position = Vector2i(58, 84);
    state->begin_encounter(_bridge_encounter());
    Ref<CombatFieldController> scene = _load_combat_field(1);
    scene->perform_debug_return();
    assert_eq(state->character->experience, 0, "Debug-Ruecksprung waehrend laufendem Kampf vergibt keine Erfahrung"_s);
    assert_true(scene->is_transitioning_to_overworld());
    scene->queue_free();
    _cleanup_created_state();
}

// --- Flucht ueber die volle Eingabekette (Aufgabenstufe 3) ---

// Bewegt den Spieler direkt auf ein Randfeld (die Bruecken-Fahrbahn erreicht
// den Feldrand selbst nicht, siehe CombatMapLoader.BRIDGE_DECK_ROW_MIN/MAX --
// dieselbe direkte Positionierung wie in tests/test_combat_movement.gd
// test_out_of_bounds_movement_triggers_escape_instead_of_blocking()) und
// loest den letzten Fluchtschritt ueber die echte Eingabekette
// (_unhandled_input) aus.
void TestCombatCompletion::_escape_left(Ref<CombatFieldController> scene) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->keycode = KEY_LEFT;
    event->physical_keycode = KEY_LEFT;
    event->pressed = true;
    scene->_unhandled_input(event);
}

Ref<CombatFieldController> TestCombatCompletion::_escaped_scene(Ref<GameStateData> state, Int seed_value) {
    state->reset_for_tests();
    state->begin_new_game();
    state->player_map_position = Vector2i(58, 84);
    state->begin_encounter(_bridge_encounter());
    Ref<CombatFieldController> scene = _load_combat_field(seed_value);
    Ref<CombatState> combat = state->active_combat;
    combat->player_actor->position = Vector2i(0, 5);
    _escape_left(scene);
    return scene;
}

// Nr. 262: auch die Flucht kehrt ohne Tastendruck zurueck (`twna` Z. 151
// endet auf `GOSUB537:GOTO3`).
void TestCombatCompletion::test_escape_returns_without_a_keypress() {
    Ref<GameStateData> state = _reset_state();
    Ref<CombatFieldController> scene = _escaped_scene(state);
    assert_true(scene->is_transitioning_to_overworld(), "die Flucht wartet noch auf eine Taste"_s);
    Ref<CombatCompletionResult> pending = scene->get_pending_completion_result();
    assert_eq(pending->outcome, CombatCompletionResult::Outcome::ESCAPED);
    assert_true(pending->escaped);
    assert_false(_messages_contain(pending->messages, "SIEG"_s));
    assert_false(_messages_contain(pending->messages, "NIEDERLAGE"_s));
    scene->queue_free();
    _cleanup_created_state();
}

void TestCombatCompletion::test_escape_returns_to_origin_and_preserves_experience_penalty() {
    Ref<GameStateData> state = _reset_state();
    Ref<CombatFieldController> scene = _escaped_scene(state);
    Int experience_after_escape = state->character->experience;
    assert_eq(experience_after_escape, 0, "Fluchtstrafe beim Fluchtschritt angewendet (Aufgabenstufe 2)"_s);
    assert_true(scene->is_transitioning_to_overworld());
    assert_false(state->has_active_combat());
    assert_false(state->has_pending_encounter());
    assert_eq(
        state->player_map_position, Vector2i(58, 84), "Rueckkehr auf das urspruengliche Weltfeld, unabhaengig von der Fluchtrichtung"_s);
    assert_eq(state->character->experience, experience_after_escape, "Bestaetigung selbst veraendert die Erfahrung nicht erneut"_s);
}

void TestCombatCompletion::test_confirming_escape_leaves_vitality_and_equipment_untouched() {
    Ref<GameStateData> state = _reset_state();
    state->reset_for_tests();
    state->begin_new_game();
    state->character->vitality = 55;
    Int weapon_before = state->character->equipped_weapon_id;
    Int armor_before = state->character->equipped_armor_id;
    state->player_map_position = Vector2i(58, 84);
    state->begin_encounter(_bridge_encounter());
    Ref<CombatFieldController> scene = _load_combat_field(1);
    state->active_combat->player_actor->position = Vector2i(0, 5);
    _escape_left(scene);
    assert_eq(state->character->vitality, 55, "Vitalitaet bleibt bei Flucht unveraendert"_s);
    assert_eq(state->character->equipped_weapon_id, weapon_before);
    assert_eq(state->character->equipped_armor_id, armor_before);
    scene->queue_free();
    _cleanup_created_state();
}

static const ClassBinder<TestCombatCompletion> binder_TestCombatCompletion(
    "TestCombatCompletion", "res://tests/test_combat_completion.gd", [](ClassInfo& c) {
        c.test(
            "test_complete_reports_escaped_outcome_without_victory_or_defeat",
            &TestCombatCompletion::test_complete_reports_escaped_outcome_without_victory_or_defeat);
        c.test(
            "test_complete_reports_no_victory_or_defeat_banner_after_escape",
            &TestCombatCompletion::test_complete_reports_no_victory_or_defeat_banner_after_escape);
        c.test(
            "test_complete_reports_negative_net_experience_after_escape",
            &TestCombatCompletion::test_complete_reports_negative_net_experience_after_escape);
        c.test(
            "test_complete_twice_after_escape_does_not_reprocess",
            &TestCombatCompletion::test_complete_twice_after_escape_does_not_reprocess);
        c.test("test_complete_rejects_unfinished_combat", &TestCombatCompletion::test_complete_rejects_unfinished_combat);
        c.test(
            "test_complete_reports_victory_with_credited_experience",
            &TestCombatCompletion::test_complete_reports_victory_with_credited_experience);
        c.test(
            "test_complete_reports_defeat_without_reviving_character",
            &TestCombatCompletion::test_complete_reports_defeat_without_reviving_character);
        c.test(
            "test_victory_still_carries_its_banner_at_exactly_the_window_width",
            &TestCombatCompletion::test_victory_still_carries_its_banner_at_exactly_the_window_width);
        c.test("test_complete_twice_does_not_reprocess", &TestCombatCompletion::test_complete_twice_does_not_reprocess);
        c.test(
            "test_complete_reports_level_up_available_without_applying_it",
            &TestCombatCompletion::test_complete_reports_level_up_available_without_applying_it);
        c.test("test_victory_returns_without_a_keypress", &TestCombatCompletion::test_victory_returns_without_a_keypress);
        c.test(
            "test_the_victory_lines_are_handed_to_the_next_scene",
            &TestCombatCompletion::test_the_victory_lines_are_handed_to_the_next_scene);
        c.test(
            "test_debug_return_during_active_combat_grants_no_experience",
            &TestCombatCompletion::test_debug_return_during_active_combat_grants_no_experience);
        c.test("test_escape_returns_without_a_keypress", &TestCombatCompletion::test_escape_returns_without_a_keypress);
        c.test(
            "test_escape_returns_to_origin_and_preserves_experience_penalty",
            &TestCombatCompletion::test_escape_returns_to_origin_and_preserves_experience_penalty);
        c.test(
            "test_confirming_escape_leaves_vitality_and_equipment_untouched",
            &TestCombatCompletion::test_confirming_escape_leaves_vitality_and_equipment_untouched);
    });

}  // namespace ddd
