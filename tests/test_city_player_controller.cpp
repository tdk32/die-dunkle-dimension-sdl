// Uebersetzt aus tests/test_city_player_controller.gd
#include "tests/suite.h"

#include "game/cities/city_map_data.h"
#include "game/cities/city_map_loader.h"
#include "game/cities/city_player_controller.h"

namespace ddd {

class TestCityPlayerController : public McpTestSuite {
    DDD_CLASS(TestCityPlayerController, McpTestSuite)
public:
    String suite_name() override;
    Ref<CityMapData> _load_trisdic();
    void test_walkable_field_updates_position();
    void test_blocked_field_does_not_move();
    void test_tile_four_is_walkable();
    void test_npc_field_blocks_movement();
    void test_exit_field_requests_confirmation();
    void test_step_back_from_exit_restores_previous_position();
};

String TestCityPlayerController::suite_name() {
    return "city_player_controller"_s;
}

Ref<CityMapData> TestCityPlayerController::_load_trisdic() {
    Ref<CityMapData> data = make<CityMapLoader>()->load_city("trisdic"_s);
    assert_true(data != nullptr);
    return data;
}

void TestCityPlayerController::test_walkable_field_updates_position() {
    Ref<CityMapData> data = _load_trisdic();
    Ref<CityPlayerController> player = make<CityPlayerController>();
    player->configure(data, Vector2i(17, 36));
    String result = player->try_move(Vector2i::UP);
    assert_eq(result, CityPlayerController::RESULT_MOVED);
    assert_eq(player->map_position, Vector2i(17, 35));
}

// (26|34) ist Tile 8 (begehbar), rechts davon liegt Tile 9. Die 9 nimmt
// ddd.twnd.prg Z. 210/220/230/234 ausdruecklich aus (`ORJ=9`), obwohl sie
// mitten im sonst erlaubten Bereich 3-11 liegt -- deshalb dieses Feldpaar
// und nicht irgendeine Mauer.
//
// Vorher stand hier (23|35) -> (24|35); beide sind Tile 4 und nach der
// Originalregel begehbar. Der Test schlug erst an, als die zu engen
// walkable-Listen berichtigt wurden (siehe
// docs/tablet_quest_analysis.md Abschnitt 8).
void TestCityPlayerController::test_blocked_field_does_not_move() {
    Ref<CityMapData> data = _load_trisdic();
    Ref<CityPlayerController> player = make<CityPlayerController>();
    player->configure(data, Vector2i(26, 34));
    String result = player->try_move(Vector2i::RIGHT);
    assert_eq(result, CityPlayerController::RESULT_BLOCKED);
    assert_eq(player->map_position, Vector2i(26, 34));
}

// Gegenprobe zur Berichtigung: Tile 4 und Tile 6 sind begehbar, obwohl der
// Port sie frueher sperrte. (23|35) und (24|35) sind beide Tile 4; am
// Original live nachgelaufen, siehe docs/tablet_quest_analysis.md 8b.
void TestCityPlayerController::test_tile_four_is_walkable() {
    Ref<CityMapData> data = _load_trisdic();
    assert_eq(data->get_tile(Vector2i(24, 35)), 4);
    Ref<CityPlayerController> player = make<CityPlayerController>();
    player->configure(data, Vector2i(23, 35));
    assert_eq(player->try_move(Vector2i::RIGHT), CityPlayerController::RESULT_MOVED);
    assert_eq(player->map_position, Vector2i(24, 35));
}

void TestCityPlayerController::test_npc_field_blocks_movement() {
    Ref<CityMapData> data = _load_trisdic();
    Ref<CityPlayerController> player = make<CityPlayerController>();
    player->configure(data, Vector2i(13, 25));
    String result = player->try_move(Vector2i::UP);
    assert_eq(result, CityPlayerController::RESULT_BLOCKED);
    assert_eq(player->map_position, Vector2i(13, 25));
}

void TestCityPlayerController::test_exit_field_requests_confirmation() {
    Ref<CityMapData> data = _load_trisdic();
    Ref<CityPlayerController> player = make<CityPlayerController>();
    player->configure(data, Vector2i(17, 36));
    String result = player->try_move(Vector2i::DOWN);
    assert_eq(result, CityPlayerController::RESULT_EXIT_REACHED);
    assert_eq(player->map_position, Vector2i(17, 37));
}

void TestCityPlayerController::test_step_back_from_exit_restores_previous_position() {
    Ref<CityMapData> data = _load_trisdic();
    Ref<CityPlayerController> player = make<CityPlayerController>();
    player->configure(data, Vector2i(17, 36));
    player->try_move(Vector2i::DOWN);
    player->step_back_from_exit();
    assert_eq(player->map_position, Vector2i(17, 36));
}

static const ClassBinder<TestCityPlayerController> binder_TestCityPlayerController(
    "TestCityPlayerController", "res://tests/test_city_player_controller.gd", [](ClassInfo& c) {
        c.test("test_walkable_field_updates_position", &TestCityPlayerController::test_walkable_field_updates_position);
        c.test("test_blocked_field_does_not_move", &TestCityPlayerController::test_blocked_field_does_not_move);
        c.test("test_tile_four_is_walkable", &TestCityPlayerController::test_tile_four_is_walkable);
        c.test("test_npc_field_blocks_movement", &TestCityPlayerController::test_npc_field_blocks_movement);
        c.test("test_exit_field_requests_confirmation", &TestCityPlayerController::test_exit_field_requests_confirmation);
        c.test(
            "test_step_back_from_exit_restores_previous_position",
            &TestCityPlayerController::test_step_back_from_exit_restores_previous_position);
    });

}  // namespace ddd
