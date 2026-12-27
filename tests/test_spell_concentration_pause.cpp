// Uebersetzt aus tests/test_spell_concentration_pause.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/combat/combat_action.h"
#include "game/combat/combat_action_result.h"
#include "game/combat/combat_field_controller.h"
#include "game/core/game_state.h"
#include "game/magic/concentration_pause.h"
#include "game/magic/spell_casting_service.h"
#include "game/map/world_map_view.h"
#include "game/map/world_tile_types.h"
#include "game/ui/ingame_screen.h"
#include "game/world/world_encounter_data.h"
#include "game/world/world_encounter_roller.h"

namespace ddd {

// Abweichung Nr. 558: eine halbe Sekunde zwischen `DU KONZENTRIERST DICH...`
// und der Wirkung, an jedem Ort, an dem gezaubert wird.
class TestSpellConcentrationPause : public McpTestSuite {
    DDD_CLASS(TestSpellConcentrationPause, McpTestSuite)
public:
    static constexpr double TARGET_SECONDS = 0.5;
    static constexpr Int GIFT_NEUTRAL = 2;
    static constexpr Int WUNDERHEILUNG = 4;
    static constexpr Int DONNERKEIL = 9;

    class NoEncounterRoller : public WorldEncounterRoller {
        DDD_CLASS(TestSpellConcentrationPause::NoEncounterRoller, WorldEncounterRoller)
    public:
        Ref<WorldEncounterData> roll(Vector2i _world_position, Int _terrain_id, Ref<CharacterData> _character, Int _travel_mode) override;
    };

    Ref<GameStateData> _created_game_state;

    String suite_name() override;
    void teardown() override;
    Ref<Window> _root();
    Ref<GameStateData> _caster_state(Int charisma = 20);
    Ref<Node> _open(String path);
    void _press(Ref<Node> scene, Int keycode);
    Int _spell_key(Int spell_id);
    String _text(Ref<IngameScreen> screen);
    void test_the_pause_lasts_half_a_second();
    void test_only_the_concentration_line_holds_the_text();
    void _assert_place_waits(Ref<Node> scene, Ref<IngameScreen> screen);
    void test_the_world_map_waits();
    void test_the_city_waits();
    void test_the_dungeon_waits();
    void test_without_a_pause_everything_happens_at_once();
    Ref<CombatFieldController> _fight(Int charisma = 20);
    Ref<CombatActionResult> _result(TypedArray<String> messages, String cast_sound = ""_s);
    void test_sound_and_flight_start_after_the_pause();
    void test_the_heal_amount_in_combat_keeps_the_pause();
};

String TestSpellConcentrationPause::suite_name() {
    return "spell_concentration_pause"_s;
}

void TestSpellConcentrationPause::teardown() {
    if (_created_game_state != nullptr) {
        _created_game_state->queue_free();
        _created_game_state = nullptr;
    }
}

Ref<Window> TestSpellConcentrationPause::_root() {
    return cast<Window>(cast<SceneTree>(Engine::get_main_loop())->root);
}

Ref<GameStateData> TestSpellConcentrationPause::_caster_state(Int charisma) {
    Ref<GameStateData> state = cast<GameStateData>(_root()->get_node_or_null("GameState"_s));
    if (state == nullptr) {
        state = make<GameStateData>();
        state->name = "GameState"_s;
        _root()->add_child(state);
        _created_game_state = state;
    }
    state->reset_for_tests();
    state->begin_new_game();
    Ref<CharacterData> character = state->character;
    character->charisma = charisma;
    character->food = 40;
    character->vitality_max = 900;
    character->vitality = 500;
    for (Int spell_id : array_of<Int>({GIFT_NEUTRAL, WUNDERHEILUNG, DONNERKEIL})) {
        state->debug_grant_spell(spell_id);
    }
    for (Int ingredient_id = 0; ingredient_id < 8; ++ingredient_id) {
        character->set_ingredient_quantity(ingredient_id, 9);
    }
    state->debug_set_astral_energy(200, 200);
    return state;
}

Ref<Node> TestSpellConcentrationPause::_open(String path) {
    Ref<Node> scene = cast<PackedScene>(load(path))->instantiate();
    if (is<WorldMapView>(scene)) {
        cast<WorldMapView>(scene)->set_encounter_roller(make<TestSpellConcentrationPause::NoEncounterRoller>());
    }
    _root()->add_child(scene);
    if (!scene->is_node_ready()) {
        scene->propagate_notification(Node::NOTIFICATION_READY);
    }
    return scene;
}

void TestSpellConcentrationPause::_press(Ref<Node> scene, Int keycode) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->keycode = keycode;
    event->physical_keycode = keycode;
    event->pressed = true;
    scene->_unhandled_input(event);
}

Int TestSpellConcentrationPause::_spell_key(Int spell_id) {
    return KEY_A + spell_id - 1;
}

String TestSpellConcentrationPause::_text(Ref<IngameScreen> screen) {
    return "\n"_s.join(PackedStringArray(screen->_message_lines));
}

void TestSpellConcentrationPause::test_the_pause_lasts_half_a_second() {
    assert_eq(IngameScreen::SPELL_CONCENTRATION_SECONDS, TARGET_SECONDS);
    assert_eq(
        SpellCastingService::CONCENTRATION_MESSAGES().back(), IngameScreen::SPELL_CONCENTRATION_LAST_LINE,
        "die Pause haengt an der letzten Zeile der Konzentrationsmeldung"_s);
}

// Der Zaubername und die Absagen davor warten nicht.
void TestSpellConcentrationPause::test_only_the_concentration_line_holds_the_text() {
    _caster_state();
    Ref<Node> scene = _open("res://scenes/map/world_map.tscn"_s);
    Ref<IngameScreen> screen = invoke(scene, "get_ingame_screen"_s).to<IngameScreen>();
    screen->finish_text_reveal();
    screen->append_new_lines(array_of<String>({"WOZU JETZT?"_s}));
    assert_true(screen->get_pending_reveal_seconds() < TARGET_SECONDS);
    screen->append_new_lines(array_of<String>({"DU KONZENTRIERST"_s, "DICH..."_s, ""_s, "ES GELINGT!"_s}));
    assert_true(screen->get_pending_reveal_seconds() >= TARGET_SECONDS);
    assert_eq(ConcentrationPause::seconds_in(array_of<String>({"WOZU JETZT?"_s}), screen), 0.0);
    scene->queue_free();
}

void TestSpellConcentrationPause::_assert_place_waits(Ref<Node> scene, Ref<IngameScreen> screen) {
    _press(scene, KEY_Z);
    screen->finish_text_reveal();
    _press(scene, _spell_key(GIFT_NEUTRAL));
    assert_true(_text(screen).ends_with("ES GELINGT!"_s), "der Rundenkopf wartet: "_s + _text(screen));
    assert_true(prop(scene, "_is_concentrating"_s).to<bool>());
    assert_true(screen->get_pending_reveal_seconds() >= TARGET_SECONDS);
    _press(scene, KEY_I);
    assert_eq(invoke(prop(scene, "_typed_keys"_s), "size"_s), 1, "die Taste gilt nach der Pause"_s);
    scene->queue_free();
}

void TestSpellConcentrationPause::test_the_world_map_waits() {
    _caster_state();
    Ref<Node> scene = _open("res://scenes/map/world_map.tscn"_s);
    _assert_place_waits(scene, invoke(scene, "get_ingame_screen"_s).to<IngameScreen>());
}

void TestSpellConcentrationPause::test_the_city_waits() {
    _caster_state();
    Ref<Node> scene = _open("res://scenes/cities/trisdic.tscn"_s);
    _assert_place_waits(scene, prop(scene, "_ingame_screen"_s).to<IngameScreen>());
}

void TestSpellConcentrationPause::test_the_dungeon_waits() {
    _caster_state();
    Ref<Node> scene = _open("res://scenes/dungeon3d/schatzhoehle.tscn"_s);
    cast<SceneTree>(Engine::get_main_loop())->current_scene = scene;
    invoke(scene, "_load_and_start"_s);
    _assert_place_waits(scene, prop(scene, "_ingame_screen"_s).to<IngameScreen>());
}

void TestSpellConcentrationPause::test_without_a_pause_everything_happens_at_once() {
    _caster_state();
    Ref<Node> scene = _open("res://scenes/map/world_map.tscn"_s);
    Ref<IngameScreen> screen = invoke(scene, "get_ingame_screen"_s).to<IngameScreen>();
    screen->spell_concentration_seconds = 0.0;
    _press(scene, KEY_Z);
    _press(scene, _spell_key(GIFT_NEUTRAL));
    assert_false(prop(scene, "_is_concentrating"_s).to<bool>());
    assert_true(screen->is_idle_cursor_showing());
    scene->queue_free();
}

// --- Weltkampf ---------------------------------------------------------------

Ref<CombatFieldController> TestSpellConcentrationPause::_fight(Int charisma) {
    Ref<GameStateData> state = _caster_state(charisma);
    state->player_map_position = Vector2i(58, 84);
    Ref<WorldEncounterData> encounter = make<WorldEncounterData>("test_encounter"_s);
    encounter->enemy_name = "Brueckentrolle"_s;
    encounter->enemy_count = 1;
    encounter->terrain_id = WorldTileTypes::Id::TERRAIN_BRIDGE;
    encounter->world_position = state->player_map_position;
    encounter->player_level = 1;
    encounter->is_special_encounter = true;
    encounter->special_encounter_type = "BRUECKENTROLLE"_s;
    encounter->return_scene = "res://scenes/combat/combat_field.tscn"_s;
    state->begin_encounter(encounter);
    return cast<CombatFieldController>(_open("res://scenes/combat/combat_field.tscn"_s));
}

Ref<CombatActionResult> TestSpellConcentrationPause::_result(TypedArray<String> messages, String cast_sound) {
    Ref<CombatActionResult> result = make<CombatActionResult>();
    result->messages = messages;
    result->cast_sound_event_id = cast_sound;
    return result;
}

// Klang und Bahn ruecken gemeinsam um die Pause nach hinten.
void TestSpellConcentrationPause::test_sound_and_flight_start_after_the_pause() {
    Ref<CombatFieldController> scene = _fight();
    Ref<CombatAction> action = make<CombatAction>();
    action->action_type = CombatAction::Type::CAST_SPELL;
    Ref<CombatActionResult> held = _result(array_of<String>({"DU KONZENTRIERST"_s, "DICH..."_s, ""_s, "ES GELINGT!"_s}));
    Ref<CombatActionResult> plain = _result(array_of<String>({"ES GELINGT!"_s}));
    assert_eq(scene->_player_sound_delay_seconds(action, held), TARGET_SECONDS);
    assert_eq(scene->_player_animation_seconds(action, held), TARGET_SECONDS);
    assert_eq(scene->_player_sound_delay_seconds(action, plain), 0.0);
    scene->queue_free();
}

// Die Heilmenge darf schon waehrend der Pause getippt werden, und die
// Abfrage selbst beendet die Pause nicht.
void TestSpellConcentrationPause::test_the_heal_amount_in_combat_keeps_the_pause() {
    Ref<CombatFieldController> scene = _fight();
    Ref<IngameScreen> screen = scene->get_ingame_screen();
    scene->_attack_animation_running = false;
    _press(scene, KEY_Z);
    screen->finish_text_reveal();
    _press(scene, _spell_key(WUNDERHEILUNG));
    assert_true(scene->_awaiting_heal_amount);
    assert_true(_text(screen).ends_with("-WIEVIEL? 000"_s), _text(screen));
    assert_true(screen->get_pending_reveal_seconds() >= TARGET_SECONDS);
    assert_true(scene->_attack_animation_running);
    for (Int key : array_of<Int>({KEY_0, KEY_5})) {
        _press(scene, key);
    }
    assert_eq(scene->_heal_amount_buffer, ""_s);
    scene->_attack_animation_running = false;
    scene->_replay_typed_answer();
    assert_eq(scene->_heal_amount_buffer, "05"_s);
    scene->queue_free();
}

static const ClassBinder<TestSpellConcentrationPause> binder_TestSpellConcentrationPause(
    "TestSpellConcentrationPause", "res://tests/test_spell_concentration_pause.gd", [](ClassInfo& c) {
        c.test("test_the_pause_lasts_half_a_second", &TestSpellConcentrationPause::test_the_pause_lasts_half_a_second);
        c.test(
            "test_only_the_concentration_line_holds_the_text",
            &TestSpellConcentrationPause::test_only_the_concentration_line_holds_the_text);
        c.test("test_the_world_map_waits", &TestSpellConcentrationPause::test_the_world_map_waits);
        c.test("test_the_city_waits", &TestSpellConcentrationPause::test_the_city_waits);
        c.test("test_the_dungeon_waits", &TestSpellConcentrationPause::test_the_dungeon_waits);
        c.test(
            "test_without_a_pause_everything_happens_at_once",
            &TestSpellConcentrationPause::test_without_a_pause_everything_happens_at_once);
        c.test("test_sound_and_flight_start_after_the_pause", &TestSpellConcentrationPause::test_sound_and_flight_start_after_the_pause);
        c.test(
            "test_the_heal_amount_in_combat_keeps_the_pause", &TestSpellConcentrationPause::test_the_heal_amount_in_combat_keeps_the_pause);
    });

Ref<WorldEncounterData> TestSpellConcentrationPause::NoEncounterRoller::roll(
    Vector2i _world_position, Int _terrain_id, Ref<CharacterData> _character, Int _travel_mode) {
    return nullptr;
}

static const ClassBinder<TestSpellConcentrationPause::NoEncounterRoller> binder_TestSpellConcentrationPause_NoEncounterRoller(
    "TestSpellConcentrationPause::NoEncounterRoller", "", [](ClassInfo&) {

    });

}  // namespace ddd
