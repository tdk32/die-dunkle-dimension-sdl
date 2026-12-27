// Uebersetzt aus tests/test_kroloc_castle_transitions.gd
#include "tests/suite.h"

#include "game/dungeon3d/dungeon_catalog.h"
#include "game/dungeon3d/dungeon_cell_data.h"
#include "game/dungeon3d/dungeon_level_data.h"
#include "game/dungeon3d/dungeon_map_data.h"
#include "game/dungeon3d/dungeon_runtime_state.h"
#include "game/dungeon3d/dungeon_transition_service.h"

namespace ddd {

// Leiter-/Ebenenwechseltests fuer Burg Kroloc.
//
// Die Rohwert-Polaritaet von `ddd.twnp.prg` ist zur Schatzhoehle
// INVERTIERT: Z. 920 rechnet dort `P=P-400` und korrigiert bei Kachel 3
// auf `P+400`, wo `twnm` `P=P+144` rechnet und auf `P-144` korrigiert. In
// beiden ist Ebene 0 der Ausgang (Z. 940/950) -- also fuehrt in der
// Schatzhoehle Kachel 3 ins Freie, in Burg Kroloc Kachel 4. Eine Hoehle
// liegt unter der Erde, eine Burg darueber.
//
// **Geschichte dieser Suite, zweimal richtiggestellt:**
//
// 1. Urspruenglich normalisierte `extract_kroloc_castle_maps.py` die
//    Rohwerte 3<->4, damit `LADDER_UP` portweit "Richtung Ausgang" hiess.
//    Hier stand dazu: "DungeonTransitionService braucht dadurch KEINE
//    Kroloc-spezifische Anpassung -- diese Tests belegen genau das."
// 2. **Nr. 204** widerlegte das fuer den TEXT: der Wortlaut drehte sich
//    mit der Normalisierung mit, der Port druckte "LEITER HINAUF", wo das
//    Original "LEITER HINAB" schreibt. Behoben ueber `exit_is_upward`.
// 3. **Nr. 235** widerlegte die Normalisierung selbst: der Kacheltyp
//    entscheidet im Original noch etwas Drittes, naemlich WELCHE
//    LEITERGRAFIK gezeichnet wird (Z. 340-390). Dort war sie nicht
//    kompensiert, und der Port malte in der ganzen Burg die vertauschte
//    Grafik. Die Extraktion uebernimmt seitdem die **Originalwerte**; die
//    Topologie steht nur noch in `exit_is_upward`, und Wortlaut wie Grafik
//    haengen direkt am Kacheltyp.
//
// Die Lehre, die diese Suite traegt: eine Normalisierung, die an einer
// Stelle kompensiert werden muss, muss es meist an mehreren -- und man
// findet die zweite erst, wenn die erste laengst als geloest gilt.
class TestKrolocCastleTransitions : public McpTestSuite {
    DDD_CLASS(TestKrolocCastleTransitions, McpTestSuite)
public:
    // --- Nr. 204: der Wortlaut haengt an der Karte, nicht am Kacheltyp ----------

    inline static const String SCHATZHOEHLE_ID = "schatzhoehle"_s;

    String suite_name() override;
    Ref<DungeonLevelData> _flat_level(Int level_index, Int tile_code, Int width = 3, Int height = 3);
    Ref<DungeonMapData> _make_map(TypedArray<Ref<DungeonLevelData>> levels, Int exit_level_index = -1);
    void test_ladder_up_leads_to_the_exit_when_the_exit_is_upward();
    void test_ladder_down_leads_deeper_when_the_exit_is_upward();
    void test_real_start_cell_climbs_to_exit();
    void test_climbing_toward_the_exit_says_hinab_in_the_castle();
    void test_climbing_deeper_says_hinauf_in_the_castle();
    void test_leaving_the_castle_says_hinab();
    void test_the_real_castle_data_carries_the_downward_exit();
    void test_the_treasure_cave_still_climbs_upward_to_the_exit();
};

String TestKrolocCastleTransitions::suite_name() {
    return "kroloc_castle_transitions"_s;
}

Ref<DungeonLevelData> TestKrolocCastleTransitions::_flat_level(Int level_index, Int tile_code, Int width, Int height) {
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

Ref<DungeonMapData> TestKrolocCastleTransitions::_make_map(TypedArray<Ref<DungeonLevelData>> levels, Int exit_level_index) {
    Ref<DungeonMapData> map_data = make<DungeonMapData>();
    map_data->id = "kroloc_castle"_s;
    map_data->levels = levels;
    map_data->exit_level_index = exit_level_index;
    return map_data;
}

// `exit_is_upward` bleibt hier auf der Vorgabe `true` (Schatzhoehlen-
// Konvention): dort fuehrt Kachel 3 ins Freie.
void TestKrolocCastleTransitions::test_ladder_up_leads_to_the_exit_when_the_exit_is_upward() {
    Ref<DungeonLevelData> level0 = _flat_level(0, DungeonCellData::LADDER_UP);
    Ref<DungeonMapData> map_data = _make_map(array_of<Ref<DungeonLevelData>>({level0}), -1);
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    state->level_index = 0;
    state->row = 0;
    state->col = 0;
    state->is_active = true;
    Ref<DungeonTransitionService> service = make<DungeonTransitionService>();
    String outcome = service->try_climb(map_data, state);
    assert_eq(outcome, DungeonTransitionService::RESULT_EXITED);
    assert_false(state->is_active);
}

// Gegenstueck zum Test darueber, weiterhin mit `exit_is_upward = true`.
void TestKrolocCastleTransitions::test_ladder_down_leads_deeper_when_the_exit_is_upward() {
    Ref<DungeonLevelData> level0 = _flat_level(0, DungeonCellData::LADDER_DOWN);
    Ref<DungeonLevelData> level1 = _flat_level(1, DungeonCellData::FREE);
    Ref<DungeonMapData> map_data = _make_map(array_of<Ref<DungeonLevelData>>({level0, level1}));
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    state->level_index = 0;
    state->row = 1;
    state->col = 1;
    Ref<DungeonTransitionService> service = make<DungeonTransitionService>();
    String outcome = service->try_climb(map_data, state);
    assert_eq(outcome, DungeonTransitionService::RESULT_MOVED);
    assert_eq(state->level_index, 1);
}

// Realdaten-Gegenprobe: die tatsaechlich extrahierte Startzelle (siehe
// test_kroloc_castle_catalog.gd) fuehrt beim Klettern direkt zum Ausgang,
// exakt wie bei der Schatzhoehle.
void TestKrolocCastleTransitions::test_real_start_cell_climbs_to_exit() {
    Ref<DungeonCatalog> catalog = make<DungeonCatalog>();
    Ref<DungeonMapData> map_data = catalog->load_by_id("kroloc_castle"_s);
    assert_true(map_data != nullptr, catalog->last_error);
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    state->level_index = map_data->start_level_index;
    state->row = map_data->start_row;
    state->col = map_data->start_col;
    state->is_active = true;
    Ref<DungeonTransitionService> service = make<DungeonTransitionService>();
    String outcome = service->try_climb(map_data, state);
    assert_eq(outcome, DungeonTransitionService::RESULT_EXITED);
}

// In Burg Kroloc fuehrt der Weg zum Ausgang nach UNTEN -- Z. 920 zieht die
// Schrittweite ab. Seit Nr. 235 traegt die Kachel den Originalwert 4
// (`LADDER_DOWN`), und der Wortlaut "HINAB" folgt ihr direkt.
void TestKrolocCastleTransitions::test_climbing_toward_the_exit_says_hinab_in_the_castle() {
    Ref<DungeonLevelData> level0 = _flat_level(0, DungeonCellData::LADDER_DOWN);
    Ref<DungeonLevelData> level1 = _flat_level(1, DungeonCellData::FREE);
    Ref<DungeonMapData> map_data = _make_map(array_of<Ref<DungeonLevelData>>({level0, level1}));
    map_data->exit_is_upward = false;
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    state->level_index = 1;
    state->row = 1;
    state->col = 1;
    // Die Leiter steht auf Ebene 1 und fuehrt nach Ebene 0.
    map_data->levels.set(1, _flat_level(1, DungeonCellData::LADDER_DOWN));
    Ref<DungeonTransitionService> service = make<DungeonTransitionService>();
    String outcome = service->try_climb(map_data, state);
    assert_eq(outcome, DungeonTransitionService::RESULT_MOVED);
    assert_eq(state->level_index, 0);
    assert_eq(service->last_messages[2], "LEITER HINAB"_s, "twnp Z. 920 zieht die Schrittweite ab -- Richtung Ausgang geht es HINAB"_s);
}

// Und umgekehrt: tiefer in die Burg hinein heisst dort "HINAUF", auf der
// Originalkachel 3 (`LADDER_UP`).
void TestKrolocCastleTransitions::test_climbing_deeper_says_hinauf_in_the_castle() {
    Ref<DungeonLevelData> level0 = _flat_level(0, DungeonCellData::LADDER_UP);
    Ref<DungeonLevelData> level1 = _flat_level(1, DungeonCellData::FREE);
    Ref<DungeonMapData> map_data = _make_map(array_of<Ref<DungeonLevelData>>({level0, level1}));
    map_data->exit_is_upward = false;
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    state->level_index = 0;
    state->row = 1;
    state->col = 1;
    Ref<DungeonTransitionService> service = make<DungeonTransitionService>();
    assert_eq(service->try_climb(map_data, state), DungeonTransitionService::RESULT_MOVED);
    assert_eq(state->level_index, 1);
    assert_eq(service->last_messages[2], "LEITER HINAUF"_s);
}

// Auch der Ausgangstext traegt den Wortlaut der Burg -- live bestaetigt
// am 2026-08-28: "DU KLETTERST DIE LEITER HINAB / NACH DRAUSSEN."
void TestKrolocCastleTransitions::test_leaving_the_castle_says_hinab() {
    Ref<DungeonLevelData> level0 = _flat_level(0, DungeonCellData::LADDER_DOWN);
    Ref<DungeonMapData> map_data = _make_map(array_of<Ref<DungeonLevelData>>({level0}), -1);
    map_data->exit_is_upward = false;
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    state->level_index = 0;
    state->row = 0;
    state->col = 0;
    state->is_active = true;
    Ref<DungeonTransitionService> service = make<DungeonTransitionService>();
    assert_eq(service->try_climb(map_data, state), DungeonTransitionService::RESULT_EXITED);
    assert_eq(service->last_messages[2], "LEITER HINAB"_s);
    assert_true(service->last_messages.has("NACH DRAUSSEN."_s));
}

// Gegenprobe an der ECHTEN Datendatei -- ohne sie prueft der Test oben nur
// ein von Hand gesetztes Feld.
void TestKrolocCastleTransitions::test_the_real_castle_data_carries_the_downward_exit() {
    Ref<DungeonCatalog> catalog = make<DungeonCatalog>();
    Ref<DungeonMapData> map_data = catalog->load_by_id("kroloc_castle"_s);
    assert_true(map_data != nullptr, catalog->last_error);
    assert_false(map_data->exit_is_upward, "kroloc_castle.json muss exit_is_upward=false fuehren"_s);
}

// Und die zweite Gegenprobe: die Schatzhoehle bleibt, wie sie war. Ohne
// diesen Test waere auch ein Port gruen, der ueberall "HINAB" druckt.
void TestKrolocCastleTransitions::test_the_treasure_cave_still_climbs_upward_to_the_exit() {
    Ref<DungeonCatalog> catalog = make<DungeonCatalog>();
    Ref<DungeonMapData> map_data = catalog->load_by_id(SCHATZHOEHLE_ID);
    assert_true(map_data != nullptr, catalog->last_error);
    assert_true(map_data->exit_is_upward, "twnm Z. 920 addiert die Schrittweite -- dort geht es HINAUF ins Freie"_s);
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    state->level_index = map_data->start_level_index;
    state->row = map_data->start_row;
    state->col = map_data->start_col;
    state->is_active = true;
    Ref<DungeonTransitionService> service = make<DungeonTransitionService>();
    service->try_climb(map_data, state);
    assert_eq(service->last_messages[2], "LEITER HINAUF"_s);
}

static const ClassBinder<TestKrolocCastleTransitions> binder_TestKrolocCastleTransitions(
    "TestKrolocCastleTransitions", "res://tests/test_kroloc_castle_transitions.gd", [](ClassInfo& c) {
        c.test(
            "test_ladder_up_leads_to_the_exit_when_the_exit_is_upward",
            &TestKrolocCastleTransitions::test_ladder_up_leads_to_the_exit_when_the_exit_is_upward);
        c.test(
            "test_ladder_down_leads_deeper_when_the_exit_is_upward",
            &TestKrolocCastleTransitions::test_ladder_down_leads_deeper_when_the_exit_is_upward);
        c.test("test_real_start_cell_climbs_to_exit", &TestKrolocCastleTransitions::test_real_start_cell_climbs_to_exit);
        c.test(
            "test_climbing_toward_the_exit_says_hinab_in_the_castle",
            &TestKrolocCastleTransitions::test_climbing_toward_the_exit_says_hinab_in_the_castle);
        c.test(
            "test_climbing_deeper_says_hinauf_in_the_castle", &TestKrolocCastleTransitions::test_climbing_deeper_says_hinauf_in_the_castle);
        c.test("test_leaving_the_castle_says_hinab", &TestKrolocCastleTransitions::test_leaving_the_castle_says_hinab);
        c.test(
            "test_the_real_castle_data_carries_the_downward_exit",
            &TestKrolocCastleTransitions::test_the_real_castle_data_carries_the_downward_exit);
        c.test(
            "test_the_treasure_cave_still_climbs_upward_to_the_exit",
            &TestKrolocCastleTransitions::test_the_treasure_cave_still_climbs_upward_to_the_exit);
    });

}  // namespace ddd
