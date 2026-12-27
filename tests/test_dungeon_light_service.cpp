// Uebersetzt aus tests/test_dungeon_light_service.gd
#include "tests/suite.h"

#include "game/dungeon3d/dungeon_light_service.h"
#include "game/dungeon3d/dungeon_runtime_state.h"

namespace ddd {

// Stufe 16: Tests fuer DungeonLightService (siehe
// docs/dungeon3d_light_and_visibility.md).
class TestDungeonLightService : public McpTestSuite {
    DDD_CLASS(TestDungeonLightService, McpTestSuite)
public:
    String suite_name() override;
    void test_ignite_torch_sets_source_and_step_count();
    void test_ignite_lamp_sets_unlimited_sentinel();
    void test_is_lit_false_without_any_light();
    void test_is_lit_true_with_active_torch();
    void test_is_lit_true_with_lamp_regardless_of_remaining();
    void test_magic_light_sets_the_same_counter_as_the_torch();
    void test_magic_light_shortens_the_lamp();
    void test_magic_light_refreshes_a_burning_torch();
    void test_magic_light_counts_down_per_step_like_a_torch();
    void test_consume_step_decrements_torch_and_reports_extinguish_only_on_last_step();
    void test_consume_step_does_not_affect_lamp();
    void test_consume_step_on_no_light_source_is_noop();
};

String TestDungeonLightService::suite_name() {
    return "dungeon_light_service"_s;
}

void TestDungeonLightService::test_ignite_torch_sets_source_and_step_count() {
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    DungeonLightService::ignite_torch(state);
    assert_eq(state->light_source, DungeonRuntimeState::LightSource::TORCH);
    assert_eq(state->light_remaining, DungeonRuntimeState::TORCH_STEPS);
}

void TestDungeonLightService::test_ignite_lamp_sets_unlimited_sentinel() {
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    DungeonLightService::ignite_lamp(state);
    assert_eq(state->light_source, DungeonRuntimeState::LightSource::LAMP);
    assert_eq(state->light_remaining, -1);
}

void TestDungeonLightService::test_is_lit_false_without_any_light() {
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    assert_false(DungeonLightService::is_lit(state));
}

void TestDungeonLightService::test_is_lit_true_with_active_torch() {
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    DungeonLightService::ignite_torch(state);
    assert_true(DungeonLightService::is_lit(state));
}

void TestDungeonLightService::test_is_lit_true_with_lamp_regardless_of_remaining() {
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    DungeonLightService::ignite_lamp(state);
    assert_true(DungeonLightService::is_lit(state));
}

// Original twnm/twnp Z. 4126: MAG. LICHT setzt DENSELBEN Zaehler wie die
// Fackel auf 100 -- es gibt keinen zweiten Lichtzustand.
void TestDungeonLightService::test_magic_light_sets_the_same_counter_as_the_torch() {
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    DungeonLightService::apply_magic_light(state);
    assert_true(DungeonLightService::is_lit(state));
    assert_eq(state->light_source, DungeonRuntimeState::LightSource::TORCH);
    assert_eq(state->light_remaining, 100);
    assert_eq(state->light_remaining, DungeonRuntimeState::TORCH_STEPS);
}

// Original-Eigenheit aus der einen Variablen F: mit brennender Lampe
// (F=1E38) VERKUERZT MAG. LICHT das Licht auf 100 Schritte.
void TestDungeonLightService::test_magic_light_shortens_the_lamp() {
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    DungeonLightService::ignite_lamp(state);
    DungeonLightService::apply_magic_light(state);
    assert_eq(state->light_source, DungeonRuntimeState::LightSource::TORCH);
    assert_eq(state->light_remaining, 100);
}

// Es gibt keine "ist doch schon hell"-Sperre: der Zauber setzt den Zaehler
// auch dann neu, wenn noch Restlicht vorhanden ist (Z. 4126 kennt keine
// Vorpruefung; die WOZU?-Pruefung in Z. 801 gehoert zum Fackel-Befehl).
void TestDungeonLightService::test_magic_light_refreshes_a_burning_torch() {
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    DungeonLightService::ignite_torch(state);
    state->light_remaining = 7;
    DungeonLightService::apply_magic_light(state);
    assert_eq(state->light_remaining, 100);
}

void TestDungeonLightService::test_magic_light_counts_down_per_step_like_a_torch() {
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    DungeonLightService::apply_magic_light(state);
    DungeonLightService::consume_step(state);
    assert_eq(state->light_remaining, 99);
}

void TestDungeonLightService::test_consume_step_decrements_torch_and_reports_extinguish_only_on_last_step() {
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    DungeonLightService::ignite_torch(state);
    state->light_remaining = 2;
    String first_message = DungeonLightService::consume_step(state);
    assert_eq(first_message, ""_s);
    assert_eq(state->light_remaining, 1);
    String second_message = DungeonLightService::consume_step(state);
    assert_eq(second_message, DungeonLightService::MSG_LIGHT_CONSUMED);
    assert_eq(state->light_remaining, 0);
}

void TestDungeonLightService::test_consume_step_does_not_affect_lamp() {
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    DungeonLightService::ignite_lamp(state);
    String message = DungeonLightService::consume_step(state);
    assert_eq(message, ""_s);
    assert_eq(state->light_remaining, -1);
}

void TestDungeonLightService::test_consume_step_on_no_light_source_is_noop() {
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    String message = DungeonLightService::consume_step(state);
    assert_eq(message, ""_s);
    assert_eq(state->light_source, DungeonRuntimeState::LightSource::NONE);
}

static const ClassBinder<TestDungeonLightService> binder_TestDungeonLightService(
    "TestDungeonLightService", "res://tests/test_dungeon_light_service.gd", [](ClassInfo& c) {
        c.test("test_ignite_torch_sets_source_and_step_count", &TestDungeonLightService::test_ignite_torch_sets_source_and_step_count);
        c.test("test_ignite_lamp_sets_unlimited_sentinel", &TestDungeonLightService::test_ignite_lamp_sets_unlimited_sentinel);
        c.test("test_is_lit_false_without_any_light", &TestDungeonLightService::test_is_lit_false_without_any_light);
        c.test("test_is_lit_true_with_active_torch", &TestDungeonLightService::test_is_lit_true_with_active_torch);
        c.test(
            "test_is_lit_true_with_lamp_regardless_of_remaining",
            &TestDungeonLightService::test_is_lit_true_with_lamp_regardless_of_remaining);
        c.test(
            "test_magic_light_sets_the_same_counter_as_the_torch",
            &TestDungeonLightService::test_magic_light_sets_the_same_counter_as_the_torch);
        c.test("test_magic_light_shortens_the_lamp", &TestDungeonLightService::test_magic_light_shortens_the_lamp);
        c.test("test_magic_light_refreshes_a_burning_torch", &TestDungeonLightService::test_magic_light_refreshes_a_burning_torch);
        c.test(
            "test_magic_light_counts_down_per_step_like_a_torch",
            &TestDungeonLightService::test_magic_light_counts_down_per_step_like_a_torch);
        c.test(
            "test_consume_step_decrements_torch_and_reports_extinguish_only_on_last_step",
            &TestDungeonLightService::test_consume_step_decrements_torch_and_reports_extinguish_only_on_last_step);
        c.test("test_consume_step_does_not_affect_lamp", &TestDungeonLightService::test_consume_step_does_not_affect_lamp);
        c.test("test_consume_step_on_no_light_source_is_noop", &TestDungeonLightService::test_consume_step_on_no_light_source_is_noop);
    });

}  // namespace ddd
