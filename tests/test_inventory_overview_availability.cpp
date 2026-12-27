// Uebersetzt aus tests/test_inventory_overview_availability.gd
#include "tests/suite.h"

#include "game/cities/city_controller.h"
#include "game/locations/druid_cottage_controller.h"

namespace ddd {

// Wo die Inventur (Taste `I`) ueberhaupt erreichbar ist. Ueber alle 18
// Ortstreiber gegrept -- ein Negativbefund hat immer eine Ebene
// ([[feedback_negative_findings_have_a_scope]]):
//
// | Treiber | Taste `I` |
// |---|---|
// | `twna` Z. 26 (Weltkarte) und Z. 84 (Taktikkampf) | `GOSUB540`, volle Anzeige |
// | `twnm`/`twnp` Z. 142/1140/5628 (Ego-3D-Dungeon) | `GOSUB14000`, volle Anzeige |
// | `twnc`-`twnl`, `twno`, `twnq` Z. 131 | `GOTO191` -- "MACH DAS DRAUSSEN!" |
// | `twnb` (Druidenhuette) | kennt die Taste gar nicht -> Z. 190 "WIE BITTE..?" |
// | `twnn`, `twnr` | keine Tastenschleife mit `I` |
//
// Der Port bot sie bis 2026-08-12 auch in Staedten und in der
// Druidenhuette an. Belege und Bewertung: docs/port_vs_original_deviations.md
// Nr. 46.
//
// CityController traegt `class_name` und wird von MCP zeitweise als
// Placeholder gehalten (siehe Kopf von test_city_tablets.gd) -- dafuer wird
// deshalb die Quelle geprueft, so wie in test_city_gate_toll.gd und
// test_peep_show.gd. Das tatsaechliche Bildschirmverhalten der
// Druidenhuette prueft test_inventory_integration.gd an der echten Szene.
//
// Trisdic stand hier bis 2026-08-13 als eigener Eintrag: es hatte einen
// zweiten, laengst unerreichbaren Controller. Der ist geloescht, die Stadt
// laeuft wie die uebrigen sieben ueber CityController (Nr. 52.4).
class TestInventoryOverviewAvailability : public McpTestSuite {
    DDD_CLASS(TestInventoryOverviewAvailability, McpTestSuite)
public:
    inline static const String CITY_CONTROLLER_PATH = "res://scripts/cities/city_controller.gd"_s;
    inline static const String DRUID_CONTROLLER_PATH = "res://scripts/locations/druid_cottage_controller.gd"_s;
    inline static const String WORLD_MAP_PATH = "res://scripts/map/world_map_view.gd"_s;
    inline static const String COMBAT_PATH = "res://scripts/combat/combat_field_controller.gd"_s;
    inline static const String DUNGEON_PATH = "res://scripts/dungeon3d/dungeon_3d_controller.gd"_s;
    // Z. 191, wortgleich in allen zwoelf Ortstreibern mit Ortsschleife.
    static const TypedArray<String>& OUTSIDE_ONLY_LINES();
    // `twnb` Z. 190.
    inline static const String UNKNOWN_KEY_TEXT = "WIE BITTE..?"_s;

    String suite_name() override;
    String _source(String path);
    void test_cities_answer_the_original_refusal_instead_of_showing_the_inventory();
    void test_druid_cottage_answers_the_unknown_key_text_not_the_city_refusal();
    void test_druid_cottage_has_no_interactive_inventory_menu_anymore();
    void test_druid_cottage_has_no_wasd_movement_anymore();
    void test_blocked_locations_keep_no_overview_menu_instance();
    void test_world_map_and_tactical_combat_use_the_world_variant();
    void test_dungeon_uses_the_dungeon_variant();
    void test_showing_locations_pass_the_state_for_the_misc_page();
};

const TypedArray<String>& TestInventoryOverviewAvailability::OUTSIDE_ONLY_LINES() {
    static const TypedArray<String> value = array_of<String>({"MACH DAS"_s, "DRAUSSEN!"_s});
    return value;
}

String TestInventoryOverviewAvailability::suite_name() {
    return "inventory_overview_availability"_s;
}

String TestInventoryOverviewAvailability::_source(String path) {
    Ref<FileAccess> file = FileAccess::open(path, FileAccess::READ);
    assert_true(file != nullptr, "Quelle nicht lesbar: %s"_s % path);
    if (file == nullptr) {
        return ""_s;
    }
    String text = file->get_as_text();
    file->close();
    return text;
}

// --- Wer sie sperrt ----------------------------------------------------

void TestInventoryOverviewAvailability::test_cities_answer_the_original_refusal_instead_of_showing_the_inventory() {
    String source = _source(CITY_CONTROLLER_PATH);
    assert_true(source.contains("_reject_inventory_overview()"_s), "die Taste I muss in die Absage laufen"_s);
    assert_false(source.contains("_open_inventory_overview("_s), "kein Stadttreiber kennt die Inventuranzeige"_s);
    assert_eq(CityController::OUTSIDE_ONLY_LINES(), OUTSIDE_ONLY_LINES());
}

// Trisdic laeuft ueber denselben CityController wie die uebrigen sieben --
// der Test darauf steckt deshalb in
// test_cities_answer_the_original_refusal_instead_of_showing_the_inventory().
// Die Druidenhuette lehnt anders ab als die Staedte: `twnb` kennt die Taste
// `I` ueberhaupt nicht, sie faellt in den allgemeinen Unbekannt-Zweig.
void TestInventoryOverviewAvailability::test_druid_cottage_answers_the_unknown_key_text_not_the_city_refusal() {
    String source = _source(DRUID_CONTROLLER_PATH);
    // Seit 2026-08-16 heisst die Absage dort _answer_unknown_key(): `twnb`
    // kennt weder `I` noch `W` noch `R`, alle drei fallen in Z. 190.
    assert_true(source.contains("_answer_unknown_key()"_s));
    assert_eq(DruidCottageController::UNKNOWN_KEY_TEXT, UNKNOWN_KEY_TEXT);
    assert_false(
        source.contains("const OUTSIDE_ONLY_LINES"_s), "twnb hat die Staedte-Absage nicht -- dort gibt es die Taste gar nicht erst"_s);
}

// Der Menuepfad der Druidenhuette war ausschliesslich ueber `W` und `R`
// erreichbar -- zwei Tasten, die `twnb` nicht kennt (Z. 122-128 endet bei
// `K`). Mit ihnen ist am 2026-08-16 auch das Menue selbst entfallen, nicht
// nur seine Verdrahtung: ein abgeklemmtes Menue wird beim naechsten Umbau
// wieder angeschlossen.
void TestInventoryOverviewAvailability::test_druid_cottage_has_no_interactive_inventory_menu_anymore() {
    String source = _source(DRUID_CONTROLLER_PATH);
    for (String symbol : array_of<String>(
             {"_open_inventory_menu"_s, "_on_inventory_menu_closed"_s, "_inventory_menu"_s, "_is_equip_weapon_input"_s,
              "_is_equip_armor_input"_s, "INVENTORY_MENU_SCENE_PATH"_s})) {
        assert_false(source.contains(symbol), "toter Menuerest: %s"_s % symbol);
    }
    assert_true(source.contains("_answer_unknown_key()"_s));
}

// Und keine WASD-Zweitbelegung: keine der vier Tasten steht in Z. 122-128,
// sie muessen also in Z. 190 fallen.
void TestInventoryOverviewAvailability::test_druid_cottage_has_no_wasd_movement_anymore() {
    String source = _source(DRUID_CONTROLLER_PATH);
    for (String symbol : array_of<String>({"KEY_W:"_s, "KEY_A:"_s, "KEY_S:"_s, "KEY_D:"_s})) {
        assert_false(source.contains(symbol), "WASD-Rest: %s"_s % symbol);
    }
}

// Kein gesperrter Ort darf noch eine Menueinstanz halten: eine tote
// Instanz waere genau die Art Rest, die beim naechsten Umbau wieder
// angeschlossen wird.
void TestInventoryOverviewAvailability::test_blocked_locations_keep_no_overview_menu_instance() {
    for (String path : array_of<String>({CITY_CONTROLLER_PATH, DRUID_CONTROLLER_PATH})) {
        assert_false(_source(path).contains("_inventory_overview_menu"_s), "%s haelt noch eine Menueinstanz"_s % path);
    }
}

// --- Wer sie zeigt -----------------------------------------------------

// Weltkarte und Taktikkampf laufen im selben Treiber (`twna`) und benutzen
// deshalb dieselbe Fassung des Unterprogramms.
void TestInventoryOverviewAvailability::test_world_map_and_tactical_combat_use_the_world_variant() {
    for (String path : array_of<String>({WORLD_MAP_PATH, COMBAT_PATH})) {
        String source = _source(path);
        assert_true(source.contains("_inventory_overview_menu.open("_s), "%s muss die Anzeige oeffnen"_s % path);
        assert_true(source.contains("InventoryOverviewService.VARIANT_WORLD"_s), "%s muss die twna-Fassung waehlen"_s % path);
    }
}

// twnm/twnp fuehren eine eigene Kopie mit zwei abweichenden Texten.
void TestInventoryOverviewAvailability::test_dungeon_uses_the_dungeon_variant() {
    String source = _source(DUNGEON_PATH);
    assert_true(source.contains("_inventory_overview_menu.open("_s));
    assert_true(source.contains("InventoryOverviewService.VARIANT_DUNGEON"_s));
}

// Die anzeigenden Orte muessen den Flaggen- und Questzustand mitgeben --
// sonst bliebe die Seite SONSTIGES dauerhaft leer, ohne dass ein Test der
// Serviceklasse das merken wuerde.
void TestInventoryOverviewAvailability::test_showing_locations_pass_the_state_for_the_misc_page() {
    for (String path : array_of<String>({WORLD_MAP_PATH, COMBAT_PATH, DUNGEON_PATH})) {
        String source = _source(path);
        assert_true(source.contains("game_state.game_flag_state"_s), "%s gibt die Weltflaggen nicht weiter"_s % path);
        assert_true(source.contains("game_state.quest_item_state"_s), "%s gibt die Questgegenstaende nicht weiter"_s % path);
    }
}

static const ClassBinder<TestInventoryOverviewAvailability> binder_TestInventoryOverviewAvailability(
    "TestInventoryOverviewAvailability", "res://tests/test_inventory_overview_availability.gd", [](ClassInfo& c) {
        c.test(
            "test_cities_answer_the_original_refusal_instead_of_showing_the_inventory",
            &TestInventoryOverviewAvailability::test_cities_answer_the_original_refusal_instead_of_showing_the_inventory);
        c.test(
            "test_druid_cottage_answers_the_unknown_key_text_not_the_city_refusal",
            &TestInventoryOverviewAvailability::test_druid_cottage_answers_the_unknown_key_text_not_the_city_refusal);
        c.test(
            "test_druid_cottage_has_no_interactive_inventory_menu_anymore",
            &TestInventoryOverviewAvailability::test_druid_cottage_has_no_interactive_inventory_menu_anymore);
        c.test(
            "test_druid_cottage_has_no_wasd_movement_anymore",
            &TestInventoryOverviewAvailability::test_druid_cottage_has_no_wasd_movement_anymore);
        c.test(
            "test_blocked_locations_keep_no_overview_menu_instance",
            &TestInventoryOverviewAvailability::test_blocked_locations_keep_no_overview_menu_instance);
        c.test(
            "test_world_map_and_tactical_combat_use_the_world_variant",
            &TestInventoryOverviewAvailability::test_world_map_and_tactical_combat_use_the_world_variant);
        c.test("test_dungeon_uses_the_dungeon_variant", &TestInventoryOverviewAvailability::test_dungeon_uses_the_dungeon_variant);
        c.test(
            "test_showing_locations_pass_the_state_for_the_misc_page",
            &TestInventoryOverviewAvailability::test_showing_locations_pass_the_state_for_the_misc_page);
    });

}  // namespace ddd
