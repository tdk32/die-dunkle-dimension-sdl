// Uebersetzt aus tests/test_dungeon_door_service.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/cities/city_controller.h"
#include "game/dungeon3d/dungeon_cell_data.h"
#include "game/dungeon3d/dungeon_door_service.h"
#include "game/dungeon3d/dungeon_level_data.h"
#include "game/dungeon3d/dungeon_runtime_state.h"
#include "game/ui/ingame_screen.h"

namespace ddd {

// Stufe 16: Tests fuer DungeonDoorService (SUCHEN-Befehl, Original Zeile
// 6000-6090, siehe docs/original_3d_dungeon_movement_and_turn_order.md
// Abschnitt 6). Wichtig: das Original-T-Flag ist ein EINMALIGER
// Passierschein, kein dauerhafter Tuerzustand (siehe
// docs/dungeon3d_architecture.md Abschnitt 5).
class TestDungeonDoorService : public McpTestSuite {
    DDD_CLASS(TestDungeonDoorService, McpTestSuite)
public:
    String suite_name() override;
    Ref<DungeonLevelData> _make_level_with_target(Int target_tile);
    Ref<DungeonRuntimeState> _facing_east_state();
    void test_search_finds_secret_door_and_sets_pass_flag();
    void test_search_finds_magic_door_without_light_finds_nothing();
    void test_search_finds_magic_door_with_light_and_no_armor_sets_pass_flag();
    void test_search_finds_magic_door_with_magic_armor_shows_keyhole_flavor_text();
    void test_search_finds_nothing_on_free_cell();
    void test_search_finds_nothing_on_wall();
    void test_search_always_prints_searching_first();
    void test_every_door_message_fits_the_message_window();
    void test_the_breaks_sit_where_the_original_prints_them();
    void test_du_findest_shares_the_line_except_when_nothing_is_found();
    void test_the_search_text_carries_no_dots_of_its_own();
    void test_the_dungeon_dot_delay_is_measured_not_scaled_from_the_city();
};

String TestDungeonDoorService::suite_name() {
    return "dungeon_door_service"_s;
}

Ref<DungeonLevelData> TestDungeonDoorService::_make_level_with_target(Int target_tile) {
    Ref<DungeonLevelData> level = make<DungeonLevelData>(0, 1, 3, 1);
    level->cells = array_of<Ref<DungeonCellData>>(
        {make<DungeonCellData>(DungeonCellData::FREE, 0, 0), make<DungeonCellData>(target_tile, 0, 1),
         make<DungeonCellData>(DungeonCellData::WALL, 0, 2)});
    return level;
}

Ref<DungeonRuntimeState> TestDungeonDoorService::_facing_east_state() {
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    state->row = 0;
    state->col = 0;
    state->facing = DungeonRuntimeState::Facing::EAST;
    return state;
}

void TestDungeonDoorService::test_search_finds_secret_door_and_sets_pass_flag() {
    Ref<DungeonLevelData> level = _make_level_with_target(DungeonCellData::DOOR);
    Ref<DungeonRuntimeState> state = _facing_east_state();
    TypedArray<String> messages = DungeonDoorService::search(level, state, nullptr, true);
    assert_true(messages.has(DungeonDoorService::MSG_FOUND_SECRET_LINES()[1]));
    assert_true(state->door_pass_flag);
}

void TestDungeonDoorService::test_search_finds_magic_door_without_light_finds_nothing() {
    Ref<DungeonLevelData> level = _make_level_with_target(DungeonCellData::LOCKED);
    Ref<DungeonRuntimeState> state = _facing_east_state();
    TypedArray<String> messages = DungeonDoorService::search(level, state, nullptr, false);
    assert_true(messages.has(DungeonDoorService::MSG_NOTHING));
    assert_false(messages.has(DungeonDoorService::MSG_FOUND_MAGIC_DOOR_LINES()[1]));
    assert_false(state->door_pass_flag);
}

// Korrektur (per direkter ddd.twnm.prg-Quelltextanalyse, Zeile 6204):
// OHNE die magische Ruestung setzt SUCHEN an der magischen Tuer sehr wohl
// den Passierschein -- T=1 wird beim Zeichnen des Torbogens gesetzt und
// NIE zurueckgesetzt, wenn die Ruestungs-Flavourtext-Sequenz (Zeile
// 6207-6220) nicht durchlaeuft. Siehe dungeon_door_service.gd fuer die
// vollstaendige Herleitung.
void TestDungeonDoorService::test_search_finds_magic_door_with_light_and_no_armor_sets_pass_flag() {
    Ref<DungeonLevelData> level = _make_level_with_target(DungeonCellData::LOCKED);
    Ref<DungeonRuntimeState> state = _facing_east_state();
    TypedArray<String> messages = DungeonDoorService::search(level, state, nullptr, true);
    assert_true(messages.has(DungeonDoorService::MSG_FOUND_MAGIC_DOOR_LINES()[1]));
    assert_true(state->door_pass_flag);
}

// Original-Eigenheit (vermutlich unbeabsichtigt, aber originalgetreu
// uebernommen): TRAEGT der Spieler die magische Ruestung, laeuft
// zusaetzlich die Flavourtext-Sequenz bis Zeile 6220, die dort explizit
// T=0 setzt -- die Ruestung DEAKTIVIERT den Passierschein wieder, statt
// ihn zu gewaehren.
void TestDungeonDoorService::test_search_finds_magic_door_with_magic_armor_shows_keyhole_flavor_text() {
    Ref<DungeonLevelData> level = _make_level_with_target(DungeonCellData::LOCKED);
    Ref<DungeonRuntimeState> state = _facing_east_state();
    Ref<CharacterData> character = make<CharacterData>();
    character->equipped_armor_id = DungeonDoorService::MAGIC_ARMOR_ID;
    state->door_pass_flag = true;  // aus einem frueheren SUCHEN ohne die Ruestung
    TypedArray<String> messages = DungeonDoorService::search(level, state, character, true);
    assert_true(messages.has(DungeonDoorService::MSG_FOUND_MAGIC_DOOR_LINES()[1]));
    assert_true(messages.has(DungeonDoorService::MSG_MAGIC_ARMOR_REACTION_1_LINES()[0]));
    assert_true(messages.has(DungeonDoorService::MSG_MAGIC_ARMOR_REACTION_2_LINES()[0]));
    assert_false(state->door_pass_flag);  // Ruestung deaktiviert den Passierschein (Original-Eigenheit)
}

void TestDungeonDoorService::test_search_finds_nothing_on_free_cell() {
    Ref<DungeonLevelData> level = _make_level_with_target(DungeonCellData::FREE);
    Ref<DungeonRuntimeState> state = _facing_east_state();
    TypedArray<String> messages = DungeonDoorService::search(level, state, nullptr, true);
    assert_true(messages.has(DungeonDoorService::MSG_NOTHING));
    assert_false(state->door_pass_flag);
}

void TestDungeonDoorService::test_search_finds_nothing_on_wall() {
    Ref<DungeonLevelData> level = _make_level_with_target(DungeonCellData::WALL);
    Ref<DungeonRuntimeState> state = _facing_east_state();
    TypedArray<String> messages = DungeonDoorService::search(level, state, nullptr, true);
    assert_true(messages.has(DungeonDoorService::MSG_NOTHING));
}

void TestDungeonDoorService::test_search_always_prints_searching_first() {
    Ref<DungeonLevelData> level = _make_level_with_target(DungeonCellData::DOOR);
    Ref<DungeonRuntimeState> state = _facing_east_state();
    TypedArray<String> messages = DungeonDoorService::search(level, state, nullptr, true);
    assert_eq(messages[0], DungeonDoorService::MSG_SEARCHING);
}

// --- Die Zeilenbreite (Abweichung Nr. 118) ---

// Das Meldungsfenster ist 16 Zeichen breit und bricht ZEICHENbasiert um.
// Bis 2026-08-21 standen die Tuertexte als lange Saetze im Code
// ("DU TRÄGST DIE MAG. RÜSTUNG AUS DRACHENSCHUPPEN. DIE TÜR REAGIERT AUF
// DIE ANGEBLICHE ANNÄHERUNG DES RIESENLINDWURMS." -- 115 Zeichen) und
// zerfielen darin mitten im Wort.
void TestDungeonDoorService::test_every_door_message_fits_the_message_window() {
    Array blocks = array(
        {DungeonDoorService::MSG_FOUND_SECRET_LINES(), DungeonDoorService::MSG_FOUND_MAGIC_DOOR_LINES(),
         DungeonDoorService::MSG_MAGIC_ARMOR_REACTION_1_LINES(), DungeonDoorService::MSG_MAGIC_ARMOR_REACTION_2_LINES(),
         DungeonDoorService::MSG_FOUND_HEAVY_DOOR_LINES(), DungeonDoorService::MSG_KROLOC_ARMOR_REACTION_1_LINES(),
         DungeonDoorService::MSG_KROLOC_ARMOR_REACTION_2_LINES(), DungeonDoorService::MSG_NOTHING_LINES()});
    Int lines = 0;
    for (Variant block : blocks) {
        for (Variant line : each<Variant>(block)) {
            assert_true(
                to_string(line).length() <= IngameScreen::MESSAGE_LOG_LINE_WIDTH,
                "'%s' ist %d Zeichen"_s % array({line, to_string(line).length()}));
            lines += 1;
        }
    }
    assert_eq(lines, 27, "acht Bloecke mit zusammen 27 Original-PRINT-Zeilen"_s);
}

// Bewegliches Pruefmass: die Umbrueche stehen dort, wo das Original sie
// setzt -- nicht dort, wo ein Wort zufaellig endet. Z. 6208 bricht mitten
// im Wort ("AUS DRACHEN-" / "SCHUPPEN."), Z. 6211 ebenso
// ("EIN SCHLÜSSEL-" / "LOCH IN FORM").
void TestDungeonDoorService::test_the_breaks_sit_where_the_original_prints_them() {
    assert_contains(DungeonDoorService::MSG_MAGIC_ARMOR_REACTION_1_LINES(), "AUS DRACHEN-"_s);
    assert_contains(DungeonDoorService::MSG_MAGIC_ARMOR_REACTION_1_LINES(), "SCHUPPEN. DIE"_s);
    assert_contains(DungeonDoorService::MSG_MAGIC_ARMOR_REACTION_2_LINES(), "EIN SCHLÜSSEL-"_s);
    assert_contains(DungeonDoorService::MSG_KROLOC_ARMOR_REACTION_1_LINES(), "OB SIE WOHL VER-"_s);
}

// Z. 6000 `PRINT"{9E}DU FINDEST";` endet mit Semikolon -- Z. 6020/6030
// haengen " EINEN"/" EINE" an DIESELBE Zeile an. "DU FINDEST" ist deshalb
// kein eigener Satz, ausser im Nichts-Fall (Z. 6090 hat ein SYS5681 davor).
void TestDungeonDoorService::test_du_findest_shares_the_line_except_when_nothing_is_found() {
    assert_eq(DungeonDoorService::MSG_FOUND_SECRET_LINES()[0], "DU FINDEST EINEN"_s);
    assert_eq(DungeonDoorService::MSG_FOUND_MAGIC_DOOR_LINES()[0], "DU FINDEST EINE"_s);
    assert_eq(DungeonDoorService::MSG_FOUND_HEAVY_DOOR_LINES()[0], "DU FINDEST EINE"_s);
    assert_eq(DungeonDoorService::MSG_NOTHING_LINES()[0], "DU FINDEST"_s);
    assert_eq(DungeonDoorService::MSG_NOTHING_LINES()[1], "NICHTS."_s);
}

// Abweichung Nr. 239: `twnm`/`twnp` Z. 6000 druckt `PRINT"SUCHEN";` und
// haengt danach mit `FORI=0TO4` **fuenf** Punkte einzeln an. Der Text traegt
// deshalb nur das Wort -- die Punkte malt der Controller, wie in der Stadt.
// Bis 2026-08-30 stand hier "SUCHEN..." mit drei fest eingebauten Punkten
// und ohne jede Wartezeit.
void TestDungeonDoorService::test_the_search_text_carries_no_dots_of_its_own() {
    assert_eq(DungeonDoorService::MSG_SEARCHING, "SUCHEN"_s);
    assert_false(DungeonDoorService::MSG_SEARCHING.contains("."_s));
    assert_eq(DungeonDoorService::SEARCH_DOT_COUNT, 5);
}

// Die Wartezeit je Punkt ist im laufenden `twnp` gemessen (18,02 Jiffies),
// nicht aus dem Stadtwert abgeleitet: dort kostet ein Punkt 56,28 Jiffies
// bei doppelter Schleifenlaenge UND `J` an Position 26 statt 2.
//
// Bewegliches Pruefmass: der Test haelt fest, dass die beiden Werte
// NICHT im Verhaeltnis der Schleifenlaengen stehen -- genau die
// Hochrechnung, die 56 % danebenlaege.
void TestDungeonDoorService::test_the_dungeon_dot_delay_is_measured_not_scaled_from_the_city() {
    assert_true(
        absf(DungeonDoorService::SEARCH_DOT_MEASURED_JIFFIES - 18.02) < 0.01, "war %f"_s % DungeonDoorService::SEARCH_DOT_MEASURED_JIFFIES);
    assert_true(
        absf(DungeonDoorService::SEARCH_DOT_DELAY_SECONDS - 0.3003) < 0.001, "war %f"_s % DungeonDoorService::SEARCH_DOT_DELAY_SECONDS);
    double halved_city_value = CityController::SEARCH_DOT_MEASURED_JIFFIES_TOTAL / 5.0 / 2.0;
    assert_true(
        absf(halved_city_value - DungeonDoorService::SEARCH_DOT_MEASURED_JIFFIES) > 5.0,
        "Der Dungeonwert darf nicht die Haelfte des Stadtwerts sein (%f gegen %f)"_s
            % array({halved_city_value, DungeonDoorService::SEARCH_DOT_MEASURED_JIFFIES}));
}

static const ClassBinder<TestDungeonDoorService> binder_TestDungeonDoorService(
    "TestDungeonDoorService", "res://tests/test_dungeon_door_service.gd", [](ClassInfo& c) {
        c.test(
            "test_search_finds_secret_door_and_sets_pass_flag", &TestDungeonDoorService::test_search_finds_secret_door_and_sets_pass_flag);
        c.test(
            "test_search_finds_magic_door_without_light_finds_nothing",
            &TestDungeonDoorService::test_search_finds_magic_door_without_light_finds_nothing);
        c.test(
            "test_search_finds_magic_door_with_light_and_no_armor_sets_pass_flag",
            &TestDungeonDoorService::test_search_finds_magic_door_with_light_and_no_armor_sets_pass_flag);
        c.test(
            "test_search_finds_magic_door_with_magic_armor_shows_keyhole_flavor_text",
            &TestDungeonDoorService::test_search_finds_magic_door_with_magic_armor_shows_keyhole_flavor_text);
        c.test("test_search_finds_nothing_on_free_cell", &TestDungeonDoorService::test_search_finds_nothing_on_free_cell);
        c.test("test_search_finds_nothing_on_wall", &TestDungeonDoorService::test_search_finds_nothing_on_wall);
        c.test("test_search_always_prints_searching_first", &TestDungeonDoorService::test_search_always_prints_searching_first);
        c.test("test_every_door_message_fits_the_message_window", &TestDungeonDoorService::test_every_door_message_fits_the_message_window);
        c.test(
            "test_the_breaks_sit_where_the_original_prints_them",
            &TestDungeonDoorService::test_the_breaks_sit_where_the_original_prints_them);
        c.test(
            "test_du_findest_shares_the_line_except_when_nothing_is_found",
            &TestDungeonDoorService::test_du_findest_shares_the_line_except_when_nothing_is_found);
        c.test("test_the_search_text_carries_no_dots_of_its_own", &TestDungeonDoorService::test_the_search_text_carries_no_dots_of_its_own);
        c.test(
            "test_the_dungeon_dot_delay_is_measured_not_scaled_from_the_city",
            &TestDungeonDoorService::test_the_dungeon_dot_delay_is_measured_not_scaled_from_the_city);
    });

}  // namespace ddd
