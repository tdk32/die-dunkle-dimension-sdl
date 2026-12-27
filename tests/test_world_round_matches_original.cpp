// Uebersetzt aus tests/test_world_round_matches_original.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/death/death_cause_data.h"
#include "game/death/death_result.h"
#include "game/death/death_scene_controller.h"
#include "game/map/map_data.h"
#include "game/ui/ddd_bitmap_label.h"
#include "game/ui/ingame_screen.h"
#include "game/world/world_monster_service.h"
#include "game/world/world_monster_slot.h"
#include "game/world/world_monster_state.h"

namespace ddd {

// Dauerabgleich Port gegen Original (tools/original_core), Weltkarte:
// Abweichungen Nr. 420-424. Jede Pruefung stammt aus einem Lauf, in dem
// Original und Port aus derselben Lage verschieden weitergingen.
class TestWorldRoundMatchesOriginal : public McpTestSuite {
    DDD_CLASS(TestWorldRoundMatchesOriginal, McpTestSuite)
public:
    static constexpr Int GRASSLAND = 3;
    static constexpr Int WATER = 0;
    static constexpr Int MOUNTAIN = 9;
    static constexpr Int AIR = 2;

    String suite_name() override;
    Ref<MapData> _map(Int tile_id, Int size = 60);
    Ref<RandomNumberGenerator> _rng(Int seed_value);
    void _place(Ref<WorldMonsterState> state, Int index, Vector2i offset, Int movement_type);
    Ref<IngameScreen> _screen();
    void test_a_spawn_attempt_reports_the_movement_type_even_without_a_slot();
    void test_no_attempt_leaves_the_terrain_alone();
    void test_the_higher_slot_moves_first();
    void test_beside_the_window_the_neighbouring_buffer_row_decides();
    void test_a_parked_mount_does_not_stop_a_water_monster();
    void test_a_wandering_monster_announces_itself_below_an_empty_line_in_green();
    void test_an_ambush_takes_the_cursor_line_in_red();
    void test_the_combat_window_continues_the_world_window();
    double _box_top(Int cause);
    void test_the_death_box_hangs_from_the_bottom_line();
};

String TestWorldRoundMatchesOriginal::suite_name() {
    return "world_round_matches_original"_s;
}

Ref<MapData> TestWorldRoundMatchesOriginal::_map(Int tile_id, Int size) {
    TypedArray<PackedInt32Array> tiles;
    for (Int _y = 0, y_end = size; _y < y_end; ++_y) {
        PackedInt32Array row;
        row.resize(size);
        row.fill(tile_id);
        tiles.append(row);
    }
    return make<MapData>(size, size, tiles);
}

Ref<RandomNumberGenerator> TestWorldRoundMatchesOriginal::_rng(Int seed_value) {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(seed_value);
    return rng;
}

void TestWorldRoundMatchesOriginal::_place(Ref<WorldMonsterState> state, Int index, Vector2i offset, Int movement_type) {
    state->slots[index]->enemy_index = 7;
    state->slots[index]->movement_type = movement_type;
    state->slots[index]->offset = offset;
}

Ref<IngameScreen> TestWorldRoundMatchesOriginal::_screen() {
    Ref<IngameScreen> screen = cast<IngameScreen>(cast<PackedScene>(load("res://scenes/ui/ingame_screen.tscn"_s))->instantiate());
    cast<SceneTree>(Engine::get_main_loop())->root->add_child(screen);
    if (!screen->is_node_ready()) {
        screen->propagate_notification(Node::NOTIFICATION_READY);
    }
    return screen;
}

// --- Nr. 422: der Erscheinversuch ueberschreibt `$02` ---

// `$16BD LDA $C6FA,X : STA $02` steht vor der Platzsuche -- auch ein
// Versuch, der keinen Platz findet, verdeckt das Gelaende.
void TestWorldRoundMatchesOriginal::test_a_spawn_attempt_reports_the_movement_type_even_without_a_slot() {
    Ref<WorldMonsterState> state = make<WorldMonsterState>();
    state->spawn_chance_denominator = 1;
    for (Int index = 0, index_end = state->slots.size(); index < index_end; ++index) {
        _place(state, index, Vector2i(10, index), WorldMonsterService::MOVEMENT_LAND);
    }
    Ref<CharacterData> character = make<CharacterData>();
    character->level = 20;
    Int attempts = 0;
    for (Int seed_value = 0; seed_value < 64; ++seed_value) {
        Ref<WorldMonsterService::TurnResult> result = [&] {
            const Ref<WorldMonsterState> part1 = state;
            const Ref<MapData> part2 = _map(GRASSLAND);
            const Vector2i part3 = Vector2i(30, 30);
            const Ref<CharacterData> part4 = character;
            const Ref<RandomNumberGenerator> part5 = _rng(seed_value);
            return WorldMonsterService::advance(part1, part2, part3, part4, part5);
        }();
        assert_true(result->spawned_slot == nullptr, "alle zehn Plaetze sind belegt"_s);
        if (result->spawn_attempt_movement_type >= 0) {
            attempts += 1;
        }
    }
    // 38 von 64 Wuerfen sind Gegnernummern, alle duerfen auf Stufe 20.
    assert_true(attempts > 20 && attempts < 60, "%d Versuche in 64 Zuegen"_s % attempts);
}

void TestWorldRoundMatchesOriginal::test_no_attempt_leaves_the_terrain_alone() {
    Ref<WorldMonsterState> state = make<WorldMonsterState>();
    state->spawn_chance_denominator = Int(1) << 30;
    Ref<WorldMonsterService::TurnResult> result = [&] {
        const Ref<WorldMonsterState> part1 = state;
        const Ref<MapData> part2 = _map(GRASSLAND);
        const Vector2i part3 = Vector2i(30, 30);
        const Ref<CharacterData> part4 = make<CharacterData>();
        const Ref<RandomNumberGenerator> part5 = _rng(1);
        return WorldMonsterService::advance(part1, part2, part3, part4, part5);
    }();
    assert_eq(result->spawn_attempt_movement_type, -1);
}

// --- Nr. 422b: Reihenfolge und Puffer ---

// Gemessen: Plaetze 1 (4|0) und 3 (5|-1). `$14C3 LDX #$0A ... DEX` zieht
// Platz 3 zuerst, sein Schraegfeld (4|0) ist noch besetzt -> (4|-1).
void TestWorldRoundMatchesOriginal::test_the_higher_slot_moves_first() {
    Ref<WorldMonsterState> state = make<WorldMonsterState>();
    state->spawn_chance_denominator = Int(1) << 30;
    _place(state, 0, Vector2i(4, 0), AIR);
    _place(state, 2, Vector2i(5, -1), AIR);
    [&] {
        const Ref<WorldMonsterState> part1 = state;
        const Ref<MapData> part2 = _map(GRASSLAND);
        const Vector2i part3 = Vector2i(30, 30);
        const Ref<CharacterData> part4 = make<CharacterData>();
        const Ref<RandomNumberGenerator> part5 = _rng(1);
        return WorldMonsterService::advance(part1, part2, part3, part4, part5);
    }();
    assert_eq(state->slots[2]->offset, Vector2i(4, -1));
    assert_eq(state->slots[0]->offset, Vector2i(3, 0));
}

// Abstand 6 liegt ausserhalb des 11x11-Puffers: ein Feld rechts daneben ist
// im Speicher das erste der naechsten Zeile.
void TestWorldRoundMatchesOriginal::test_beside_the_window_the_neighbouring_buffer_row_decides() {
    Ref<MapData> map = _map(WATER);
    // Schraeg (5|-4) und waagrecht (5|-5) sind Wasser. (6|-4) ist auch
    // Wasser -- aber gelesen wird (-5|-3), und dort ist Gras.
    map->tiles[27].set(25, GRASSLAND);
    Ref<WorldMonsterState> state = make<WorldMonsterState>();
    state->spawn_chance_denominator = Int(1) << 30;
    _place(state, 0, Vector2i(6, -5), WorldMonsterService::MOVEMENT_LAND);
    [&] {
        const Ref<WorldMonsterState> part1 = state;
        const Ref<MapData> part2 = map;
        const Vector2i part3 = Vector2i(30, 30);
        const Ref<CharacterData> part4 = make<CharacterData>();
        const Ref<RandomNumberGenerator> part5 = _rng(1);
        return WorldMonsterService::advance(part1, part2, part3, part4, part5);
    }();
    assert_eq(state->slots[0]->offset, Vector2i(6, -4));
}

void TestWorldRoundMatchesOriginal::test_a_parked_mount_does_not_stop_a_water_monster() {
    Ref<WorldMonsterState> state = make<WorldMonsterState>();
    state->spawn_chance_denominator = Int(1) << 30;
    _place(state, 0, Vector2i(2, 0), WorldMonsterService::MOVEMENT_WATER);
    TypedArray<Vector2i> parked = array_of<Vector2i>({Vector2i(31, 30)});
    [&] {
        const Ref<WorldMonsterState> part1 = state;
        const Ref<MapData> part2 = _map(GRASSLAND);
        const Vector2i part3 = Vector2i(30, 30);
        const Ref<CharacterData> part4 = make<CharacterData>();
        const Ref<RandomNumberGenerator> part5 = _rng(1);
        const TypedArray<Vector2i> part6 = parked;
        return WorldMonsterService::advance(part1, part2, part3, part4, part5, part6);
    }();
    assert_eq(state->slots[0]->offset, Vector2i(1, 0));
}

// --- Nr. 423: die Ansage und das weiterlaufende Fenster ---

// Z. 57: das Dreieck verschwindet, die Zeile bleibt leer, der Name beginnt
// eine neue -- beides hellgruen.
void TestWorldRoundMatchesOriginal::test_a_wandering_monster_announces_itself_below_an_empty_line_in_green() {
    Ref<IngameScreen> screen = _screen();
    screen->append_movement_result("WARTEN..."_s);
    screen->show_attack_announcement(PackedStringArray::of({"HÖHLENSPINNE"_s, "GREIFT AN!"_s}), false);
    assert_eq(screen->_message_lines.slice(-5), array({"▶WARTEN..."_s, ""_s, "HÖHLENSPINNE"_s, "GREIFT AN!"_s, ""_s}));
    assert_eq(screen->_message_line_colors[-3], IngameScreen::LIGHT_GREEN_MESSAGE_COLOR());
    assert_eq(screen->_message_line_colors[-2], IngameScreen::LIGHT_GREEN_MESSAGE_COLOR());
    screen->free();
}

// Z. 490: der Name ueberschreibt das Dreieck, hellrot.
void TestWorldRoundMatchesOriginal::test_an_ambush_takes_the_cursor_line_in_red() {
    Ref<IngameScreen> screen = _screen();
    screen->append_movement_result("WARTEN..."_s);
    screen->show_attack_announcement(PackedStringArray::of({"WALDSCHRATE"_s, "ÜBERFALLEN DICH!"_s}), true);
    assert_eq(screen->_message_lines.slice(-4), array({"▶WARTEN..."_s, "WALDSCHRATE"_s, "ÜBERFALLEN DICH!"_s, ""_s}));
    assert_eq(screen->_message_line_colors[-3], IngameScreen::BLOCKED_MESSAGE_COLOR());
    screen->free();
}

// Der Kampf beginnt im selben Fenster; ein Farbwechsel mitten in der Zeile
// ueberlebt den Szenenwechsel.
void TestWorldRoundMatchesOriginal::test_the_combat_window_continues_the_world_window() {
    Ref<IngameScreen> before = _screen();
    before->append_movement_result("KATAPULT"_s);
    before->show_input_prompt("-RICHTUNG? "_s, IngameScreen::PROMPT_COLOR());
    before->append_movement_result("WEST"_s);
    before->show_attack_announcement(PackedStringArray::of({"WALDSCHRATE"_s, "ÜBERFALLEN DICH!"_s}), true);
    Ref<IngameScreen> after = _screen();
    after->restore_message_lines(before->snapshot_message_lines());
    after->show_combat_encounter_start(TypedArray<String>(), array_of<String>({"DU BENUTZT"_s}));
    assert_eq(
        after->_message_lines.slice(-8),
        array({"-RICHTUNG? WEST"_s, "WALDSCHRATE"_s, "ÜBERFALLEN DICH!"_s, ""_s, "--- KONFLIKT ---"_s, ""_s, "DU BENUTZT"_s, ""_s}));
    assert_eq(after->_message_line_colors[-8], IngameScreen::PROMPT_COLOR());
    assert_eq(after->_message_line_color_splits[-8], 11, "WEST bleibt weiss"_s);
    before->free();
    after->free();
}

// --- Nr. 424: die Todestafel ---

double TestWorldRoundMatchesOriginal::_box_top(Int cause) {
    Ref<DeathSceneController> scene =
        cast<DeathSceneController>(cast<PackedScene>(load("res://scenes/death/death_scene.tscn"_s))->instantiate());
    cast<SceneTree>(Engine::get_main_loop())->root->add_child(scene);
    if (!scene->is_node_ready()) {
        scene->propagate_notification(Node::NOTIFICATION_READY);
    }
    scene->death_result = make<DeathResult>();
    scene->death_result->cause = cause;
    scene->death_result->source_id = "GOBLIN"_s;
    scene->_render();
    double top = scene->_box_label->position.y;
    scene->free();
    return top;
}

// Eine Ursachenzeile weniger schiebt den ganzen Block um eine Zeile nach
// unten -- er waechst von der untersten Fensterzeile her.
void TestWorldRoundMatchesOriginal::test_the_death_box_hangs_from_the_bottom_line() {
    assert_eq(_box_top(DeathCauseData::Cause::MONSTER), 8.0, "zwei Ursachenzeilen fuellen das Fenster"_s);
    assert_eq(_box_top(DeathCauseData::Cause::POISON), 16.0, "GIFT"_s);
    assert_eq(_box_top(DeathCauseData::Cause::STARVATION), 16.0, "VERHUNGERT"_s);
}

static const ClassBinder<TestWorldRoundMatchesOriginal> binder_TestWorldRoundMatchesOriginal(
    "TestWorldRoundMatchesOriginal", "res://tests/test_world_round_matches_original.gd", [](ClassInfo& c) {
        c.test(
            "test_a_spawn_attempt_reports_the_movement_type_even_without_a_slot",
            &TestWorldRoundMatchesOriginal::test_a_spawn_attempt_reports_the_movement_type_even_without_a_slot);
        c.test("test_no_attempt_leaves_the_terrain_alone", &TestWorldRoundMatchesOriginal::test_no_attempt_leaves_the_terrain_alone);
        c.test("test_the_higher_slot_moves_first", &TestWorldRoundMatchesOriginal::test_the_higher_slot_moves_first);
        c.test(
            "test_beside_the_window_the_neighbouring_buffer_row_decides",
            &TestWorldRoundMatchesOriginal::test_beside_the_window_the_neighbouring_buffer_row_decides);
        c.test(
            "test_a_parked_mount_does_not_stop_a_water_monster",
            &TestWorldRoundMatchesOriginal::test_a_parked_mount_does_not_stop_a_water_monster);
        c.test(
            "test_a_wandering_monster_announces_itself_below_an_empty_line_in_green",
            &TestWorldRoundMatchesOriginal::test_a_wandering_monster_announces_itself_below_an_empty_line_in_green);
        c.test("test_an_ambush_takes_the_cursor_line_in_red", &TestWorldRoundMatchesOriginal::test_an_ambush_takes_the_cursor_line_in_red);
        c.test(
            "test_the_combat_window_continues_the_world_window",
            &TestWorldRoundMatchesOriginal::test_the_combat_window_continues_the_world_window);
        c.test(
            "test_the_death_box_hangs_from_the_bottom_line", &TestWorldRoundMatchesOriginal::test_the_death_box_hangs_from_the_bottom_line);
    });

}  // namespace ddd
