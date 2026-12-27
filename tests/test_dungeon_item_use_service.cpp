// Uebersetzt aus tests/test_dungeon_item_use_service.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/dragon_lair/sheila_rescue_sequence.h"
#include "game/dungeon3d/dungeon_cell_data.h"
#include "game/dungeon3d/dungeon_item_use_service.h"
#include "game/dungeon3d/dungeon_level_data.h"
#include "game/dungeon3d/dungeon_runtime_state.h"
#include "game/dungeon3d/kroloc_crypt_combat_service.h"
#include "game/quests/quest_item_state.h"

namespace ddd {

// Deckt DungeonItemUseService ab (BENUTZE-Befehl der Schatzhoehle,
// Original Zeile 5300-5420/5500-5552, siehe
// docs/crystal_shard_bonus_room_original_analysis.md Abschnitt 2.3).
class TestDungeonItemUseService : public McpTestSuite {
    DDD_CLASS(TestDungeonItemUseService, McpTestSuite)
public:
    String suite_name() override;
    Ref<DungeonLevelData> _make_level_with_locked_at(Int row, Int col);
    Ref<DungeonRuntimeState> _facing_east_state(Int row = 0, Int col = 0);
    Ref<QuestItemState> _quest_item_state();
    void test_drac_without_dragon_claw_reports_missing_item();
    void test_drac_with_claw_but_not_facing_locked_tile_reports_not_now();
    void test_drac_with_claw_facing_locked_tile_opens_door();
    void test_kral_is_an_accepted_synonym_for_drac();
    void test_floe_without_glass_flute_reports_missing_item();
    void test_floe_outside_treasure_room_reports_not_now();
    void test_floe_in_treasure_room_grants_crystal_shard();
    void test_glas_is_an_accepted_synonym_for_floe();
    void test_floe_repeat_after_shard_already_taken_reports_not_now();
    void test_unknown_word_reports_not_now();
    void test_only_letters_are_accepted();
    void test_backspace_is_not_accepted();
    void test_digits_punctuation_and_enter_are_not_accepted();
    void test_the_dungeon_controller_ignores_backspace_in_the_use_prompt();
    void _send_use_key(Ref<Node> ctrl, Int keycode);
    void test_the_fallback_line_has_no_full_stop_and_reads_the_same_in_both_places();
    void test_the_neighbouring_line_keeps_its_exclamation_mark();
    void test_the_door_stays_shut_without_the_magic_armour();
    void test_the_magic_armour_opens_it();
    void test_without_a_character_the_condition_does_not_apply();
    void test_the_shard_descent_tick_is_measured();
    void test_the_shard_tick_is_not_scaled_from_the_sheila_tick();
};

String TestDungeonItemUseService::suite_name() {
    return "dungeon_item_use_service"_s;
}

Ref<DungeonLevelData> TestDungeonItemUseService::_make_level_with_locked_at(Int row, Int col) {
    Ref<DungeonLevelData> level = make<DungeonLevelData>(0, 1, 3, 1);
    level->cells = array_of<Ref<DungeonCellData>>(
        {make<DungeonCellData>(DungeonCellData::FREE, 0, 0),
         make<DungeonCellData>(col == 1 ? DungeonCellData::LOCKED : DungeonCellData::FREE, 0, 1),
         make<DungeonCellData>(DungeonCellData::WALL, 0, 2)});
    return level;
}

Ref<DungeonRuntimeState> TestDungeonItemUseService::_facing_east_state(Int row, Int col) {
    Ref<DungeonRuntimeState> state = make<DungeonRuntimeState>();
    state->row = row;
    state->col = col;
    state->facing = DungeonRuntimeState::Facing::EAST;
    return state;
}

Ref<QuestItemState> TestDungeonItemUseService::_quest_item_state() {
    Ref<QuestItemState> quest_item_state = make<QuestItemState>();
    quest_item_state->load_default();
    return quest_item_state;
}

void TestDungeonItemUseService::test_drac_without_dragon_claw_reports_missing_item() {
    Ref<DungeonLevelData> level = _make_level_with_locked_at(0, 1);
    Ref<DungeonRuntimeState> state = _facing_east_state(0, 0);
    Ref<QuestItemState> quest_item_state = _quest_item_state();
    TypedArray<String> messages = DungeonItemUseService::use_word(level, state, quest_item_state, "DRAC"_s);
    assert_true(messages.has(DungeonItemUseService::MSG_DONT_HAVE));
    assert_false(state->door_pass_flag);
}

void TestDungeonItemUseService::test_drac_with_claw_but_not_facing_locked_tile_reports_not_now() {
    Ref<DungeonLevelData> level = _make_level_with_locked_at(0, 1);
    Ref<DungeonRuntimeState> state = _facing_east_state(0, 1);  // steht bereits auf der Zelle, blickt auf Wand
    Ref<QuestItemState> quest_item_state = _quest_item_state();
    quest_item_state->grant_quest_item("dragon_claw"_s);
    TypedArray<String> messages = DungeonItemUseService::use_word(level, state, quest_item_state, "DRAC"_s);
    assert_true(messages.has(DungeonItemUseService::MSG_NOT_NOW));
    assert_false(state->door_pass_flag);
}

void TestDungeonItemUseService::test_drac_with_claw_facing_locked_tile_opens_door() {
    Ref<DungeonLevelData> level = _make_level_with_locked_at(0, 1);
    Ref<DungeonRuntimeState> state = _facing_east_state(0, 0);
    Ref<QuestItemState> quest_item_state = _quest_item_state();
    quest_item_state->grant_quest_item("dragon_claw"_s);
    TypedArray<String> messages = DungeonItemUseService::use_word(level, state, quest_item_state, "DRAC"_s);
    assert_true(messages.has(DungeonItemUseService::MSG_DOOR_OPENS_LINES()[0]));
    assert_true(state->door_pass_flag);
}

void TestDungeonItemUseService::test_kral_is_an_accepted_synonym_for_drac() {
    Ref<DungeonLevelData> level = _make_level_with_locked_at(0, 1);
    Ref<DungeonRuntimeState> state = _facing_east_state(0, 0);
    Ref<QuestItemState> quest_item_state = _quest_item_state();
    quest_item_state->grant_quest_item("dragon_claw"_s);
    TypedArray<String> messages = DungeonItemUseService::use_word(level, state, quest_item_state, "KRAL"_s);
    assert_true(messages.has(DungeonItemUseService::MSG_DOOR_OPENS_LINES()[0]));
}

void TestDungeonItemUseService::test_floe_without_glass_flute_reports_missing_item() {
    Ref<DungeonLevelData> level = _make_level_with_locked_at(0, 1);
    Ref<DungeonRuntimeState> state = _facing_east_state(0, 1);
    Ref<QuestItemState> quest_item_state = _quest_item_state();
    TypedArray<String> messages = DungeonItemUseService::use_word(level, state, quest_item_state, "FLOE"_s);
    assert_true(messages.has(DungeonItemUseService::MSG_DONT_HAVE));
    assert_false(quest_item_state->has_quest_item("crystal_shard"_s));
}

void TestDungeonItemUseService::test_floe_outside_treasure_room_reports_not_now() {
    Ref<DungeonLevelData> level = _make_level_with_locked_at(0, 1);
    Ref<DungeonRuntimeState> state = _facing_east_state(0, 0);  // nicht auf der Tile-5-Zelle
    Ref<QuestItemState> quest_item_state = _quest_item_state();
    quest_item_state->grant_quest_item("glass_flute"_s);
    TypedArray<String> messages = DungeonItemUseService::use_word(level, state, quest_item_state, "FLOE"_s);
    assert_true(messages.has(DungeonItemUseService::MSG_NOT_NOW));
    assert_false(quest_item_state->has_quest_item("crystal_shard"_s));
}

void TestDungeonItemUseService::test_floe_in_treasure_room_grants_crystal_shard() {
    Ref<DungeonLevelData> level = _make_level_with_locked_at(0, 1);
    Ref<DungeonRuntimeState> state = _facing_east_state(0, 1);
    Ref<QuestItemState> quest_item_state = _quest_item_state();
    quest_item_state->grant_quest_item("glass_flute"_s);
    TypedArray<String> messages = DungeonItemUseService::use_word(level, state, quest_item_state, "FLOE"_s);
    assert_true(messages.has(DungeonItemUseService::MSG_SHARD_TAKEN_LINES()[0]));
    assert_true(quest_item_state->has_quest_item("crystal_shard"_s));
}

void TestDungeonItemUseService::test_glas_is_an_accepted_synonym_for_floe() {
    Ref<DungeonLevelData> level = _make_level_with_locked_at(0, 1);
    Ref<DungeonRuntimeState> state = _facing_east_state(0, 1);
    Ref<QuestItemState> quest_item_state = _quest_item_state();
    quest_item_state->grant_quest_item("glass_flute"_s);
    TypedArray<String> messages = DungeonItemUseService::use_word(level, state, quest_item_state, "GLAS"_s);
    assert_true(messages.has(DungeonItemUseService::MSG_SHARD_TAKEN_LINES()[0]));
}

void TestDungeonItemUseService::test_floe_repeat_after_shard_already_taken_reports_not_now() {
    Ref<DungeonLevelData> level = _make_level_with_locked_at(0, 1);
    Ref<DungeonRuntimeState> state = _facing_east_state(0, 1);
    Ref<QuestItemState> quest_item_state = _quest_item_state();
    quest_item_state->grant_quest_item("glass_flute"_s);
    DungeonItemUseService::use_word(level, state, quest_item_state, "FLOE"_s);
    TypedArray<String> messages = DungeonItemUseService::use_word(level, state, quest_item_state, "FLOE"_s);
    assert_true(messages.has(DungeonItemUseService::MSG_NOT_NOW));
    assert_eq(quest_item_state->get_quest_item_amount("crystal_shard"_s), 1);
}

void TestDungeonItemUseService::test_unknown_word_reports_not_now() {
    Ref<DungeonLevelData> level = _make_level_with_locked_at(0, 1);
    Ref<DungeonRuntimeState> state = _facing_east_state(0, 0);
    Ref<QuestItemState> quest_item_state = _quest_item_state();
    TypedArray<String> messages = DungeonItemUseService::use_word(level, state, quest_item_state, "WIED"_s);
    assert_true(messages.has(DungeonItemUseService::MSG_NOT_NOW));
}

// --- Eingabefilter des Prompts (Original Zeile 5320) ---

// `GETU$:IFU$<"A"ORU$>"Z"GOTO5320`: nur Buchstaben zaehlen, alles andere
// faellt kommentarlos durch -- `CHR$(20)` (Ruecktaste) eingeschlossen. Die
// Stadtabfrage `GOSUB900` hat dafuer eine eigene Zeile (Z. 912) und ist
// editierbar; hier ist sie es nicht.
void TestDungeonItemUseService::test_only_letters_are_accepted() {
    assert_true(DungeonItemUseService::accepts_letter_key(KEY_A));
    assert_true(DungeonItemUseService::accepts_letter_key(KEY_D));
    assert_true(DungeonItemUseService::accepts_letter_key(KEY_Z));
}

void TestDungeonItemUseService::test_backspace_is_not_accepted() {
    assert_false(DungeonItemUseService::accepts_letter_key(KEY_BACKSPACE));
}

void TestDungeonItemUseService::test_digits_punctuation_and_enter_are_not_accepted() {
    assert_false(DungeonItemUseService::accepts_letter_key(KEY_5));
    assert_false(DungeonItemUseService::accepts_letter_key(KEY_SPACE));
    assert_false(DungeonItemUseService::accepts_letter_key(KEY_ENTER));
    assert_false(DungeonItemUseService::accepts_letter_key(KEY_ESCAPE));
}

// --- Verdrahtung im Controller (Original Zeile 5300-5330) ---

// Nachweis, dass Dungeon3DController die Regel oben auch benutzt.
// CACHE_MODE_IGNORE_DEEP laedt Szene UND Skript frisch -- der Editor haelt
// das Skript einer instanzierten Szene sonst ueber die ganze Sitzung fest
// und der Test misst die Vorgaengerfassung.
void TestDungeonItemUseService::test_the_dungeon_controller_ignores_backspace_in_the_use_prompt() {
    Ref<PackedScene> packed =
        cast<PackedScene>(ResourceLoader::load("res://scenes/dungeon3d/schatzhoehle.tscn"_s, ""_s, ResourceLoader::CACHE_MODE_IGNORE_DEEP));
    assert_true(packed != nullptr, "schatzhoehle.tscn konnte nicht geladen werden"_s);
    Ref<Node> ctrl = packed->instantiate();
    cast<SceneTree>(Engine::get_main_loop())->root->add_child(ctrl);
    set_prop(ctrl, "_is_awaiting_use_word"_s, true);
    set_prop(ctrl, "_use_word_buffer"_s, ""_s);
    _send_use_key(ctrl, KEY_D);
    _send_use_key(ctrl, KEY_R);
    assert_eq(prop(ctrl, "_use_word_buffer"_s), "DR"_s);
    _send_use_key(ctrl, KEY_BACKSPACE);
    assert_eq(prop(ctrl, "_use_word_buffer"_s), "DR"_s, "Z. 5320 verwirft CHR$(20) wie jedes andere Nicht-Zeichen"_s);
    _send_use_key(ctrl, KEY_5);
    assert_eq(prop(ctrl, "_use_word_buffer"_s), "DR"_s);
    ctrl->queue_free();
}

void TestDungeonItemUseService::_send_use_key(Ref<Node> ctrl, Int keycode) {
    Ref<InputEventKey> ev = make<InputEventKey>();
    ev->physical_keycode = keycode;
    ev->pressed = true;
    invoke(ctrl, "_handle_use_word_input"_s, ev);
}

// `NICHT JETZT` steht im ganzen Original genau zweimal -- `twnm` Z. 5360
// und `twnp` Z. 5360 -- und beide Male **ohne** Punkt (Abweichung Nr. 158):
//
//   5360 SYS5681:PRINT"{96}NICHT JETZT{13}":GOTO100
//
// Dieselbe Originalzeile ist im Port zweimal umgesetzt. Bis zum
// 2026-08-22 trug die eine Fassung einen erfundenen Punkt, die andere
// nicht. Der Text ist fuer den Spieler sichtbar: er kommt bei jedem
// unbekannten BENUTZE-Wort.
void TestDungeonItemUseService::test_the_fallback_line_has_no_full_stop_and_reads_the_same_in_both_places() {
    assert_eq(DungeonItemUseService::MSG_NOT_NOW, "NICHT JETZT"_s, "Z. 5360 druckt keinen Punkt"_s);
    assert_eq(
        KrolocCryptCombatService::MSG_USE_NOT_RECOGNIZED, DungeonItemUseService::MSG_NOT_NOW,
        "zwei Umsetzungen derselben Originalzeile duerfen nicht auseinandergehen"_s);
}

// Bewegliches Pruefmass daneben: die Regel ist NICHT "das Original setzt
// keine Satzzeichen". Zwei Zeilen weiter steht `HAST DU NICHT!` mit
// Ausrufezeichen (`twnm`/`twnp` Z. 5370) -- und in den Staedten dieselbe
// Wendung mit Punkt (`twnd`-`twnj` Z. 2007). Wer den Punkt oben aus einer
// Faustregel entfernt statt aus der Zeile, macht diesen Test rot.
void TestDungeonItemUseService::test_the_neighbouring_line_keeps_its_exclamation_mark() {
    assert_eq(DungeonItemUseService::MSG_DONT_HAVE, "HAST DU NICHT!"_s, "Z. 5370 druckt sehr wohl ein Zeichen"_s);
    assert_ne(
        DungeonItemUseService::MSG_DONT_HAVE, "HAST DU NICHT."_s, "der Punkt gehoert der Stadtfassung (Z. 2007), nicht dem Dungeon"_s);
}

// Abweichung Nr. 173. `twnm` Z. 5405 der G64 stellt der Tuer eine zweite
// Bedingung voran:
//
//   GD   5405 IFPEEK(P+A(A))<>5GOTO5360
//   G64  5405 IFRS<6ORPEEK(P+A(A))<>5GOTO5360
//
// `RS` ist der Index der angelegten Ruestung, 6 die MAG. RUESTUNG -- die
// einzige, die laut ihrem eigenen Text dem Feuer eines Riesenlindwurms
// standhaelt. Hinter der Tuer liegt genau der.
void TestDungeonItemUseService::test_the_door_stays_shut_without_the_magic_armour() {
    Ref<DungeonLevelData> level = _make_level_with_locked_at(0, 1);
    Ref<DungeonRuntimeState> state = _facing_east_state(0, 0);
    Ref<QuestItemState> quest_item_state = _quest_item_state();
    quest_item_state->grant_quest_item("dragon_claw"_s);
    Ref<CharacterData> character = make<CharacterData>();
    character->equipped_armor_id = 5;
    TypedArray<String> messages =
        DungeonItemUseService::use_word(level, state, quest_item_state, "DRAC"_s, TypedArray<String>(), character);
    assert_eq(messages, array_of<String>({"NICHT JETZT"_s}), "Z. 5360"_s);
    assert_false(state->door_pass_flag, "kein Passierschein ohne MAG. RUESTUNG"_s);
}

// Das bewegliche Pruefmass: mit der Ruestung geht dieselbe Tuer auf. Ohne
// diesen Gegenfall waere der Test darueber auch dann gruen, wenn die Tuer
// gar nicht mehr aufginge.
void TestDungeonItemUseService::test_the_magic_armour_opens_it() {
    Ref<DungeonLevelData> level = _make_level_with_locked_at(0, 1);
    Ref<DungeonRuntimeState> state = _facing_east_state(0, 0);
    Ref<QuestItemState> quest_item_state = _quest_item_state();
    quest_item_state->grant_quest_item("dragon_claw"_s);
    Ref<CharacterData> character = make<CharacterData>();
    character->equipped_armor_id = 6;
    TypedArray<String> messages =
        DungeonItemUseService::use_word(level, state, quest_item_state, "DRAC"_s, TypedArray<String>(), character);
    assert_eq(messages, array_of<String>({"DIE TÜR ÖFFNET"_s, "SICH!"_s}), "Z. 5420"_s);
    assert_true(state->door_pass_flag);
}

// Ohne Charakter entfaellt die Bedingung -- so bleiben die bestehenden
// Aufrufer (und die Tests darueber) gueltig, die keinen mitgeben.
void TestDungeonItemUseService::test_without_a_character_the_condition_does_not_apply() {
    Ref<DungeonLevelData> level = _make_level_with_locked_at(0, 1);
    Ref<DungeonRuntimeState> state = _facing_east_state(0, 0);
    Ref<QuestItemState> quest_item_state = _quest_item_state();
    quest_item_state->grant_quest_item("dragon_claw"_s);
    TypedArray<String> messages = DungeonItemUseService::use_word(level, state, quest_item_state, "DRAC"_s);
    assert_eq(messages, array_of<String>({"DIE TÜR ÖFFNET"_s, "SICH!"_s}));
}

// Abweichung Nr. 241: der Takt der Splitter-Fallanimation (`twnm` Z. 5542,
// `FORJ=0TO444:NEXTJ,I`) ist im laufenden Treiber gemessen -- 37,30 Jiffies
// je Schritt, elf Schritte, also 6,84 s fuer die ganze Bewegung.
void TestDungeonItemUseService::test_the_shard_descent_tick_is_measured() {
    assert_eq(DungeonItemUseService::SHARD_DESCENT_STEPS, 11);
    assert_true(
        absf(DungeonItemUseService::SHARD_DESCENT_MEASURED_JIFFIES - 37.30) < 0.01,
        "war %f"_s % DungeonItemUseService::SHARD_DESCENT_MEASURED_JIFFIES);
    assert_true(
        absf(DungeonItemUseService::SHARD_DESCENT_STEP_SECONDS - 0.6217) < 0.001,
        "war %f"_s % DungeonItemUseService::SHARD_DESCENT_STEP_SECONDS);
}

// Bewegliches Pruefmass gegen die Hochrechnung: der Splitter-Takt hat 445
// Iterationen, der Sheila-Takt 301 -- wer den einen aus dem anderen
// skalierte, laege deutlich daneben, weil der Splitter zusaetzlich eine
// BENANNTE Schleife ist (`NEXTJ,I`, siehe Nr. 238).
void TestDungeonItemUseService::test_the_shard_tick_is_not_scaled_from_the_sheila_tick() {
    double scaled = SheilaRescueSequence::ANIMATION_STEP_DELAY_SECONDS * 445.0 / 301.0;
    assert_true(
        absf(scaled - DungeonItemUseService::SHARD_DESCENT_STEP_SECONDS) > 0.05,
        "Hochrechnung %f gegen Messung %f -- zu nah beieinander, das Pruefmass traegt nicht"_s
            % array({scaled, DungeonItemUseService::SHARD_DESCENT_STEP_SECONDS}));
}

static const ClassBinder<TestDungeonItemUseService> binder_TestDungeonItemUseService(
    "TestDungeonItemUseService", "res://tests/test_dungeon_item_use_service.gd", [](ClassInfo& c) {
        c.test(
            "test_drac_without_dragon_claw_reports_missing_item",
            &TestDungeonItemUseService::test_drac_without_dragon_claw_reports_missing_item);
        c.test(
            "test_drac_with_claw_but_not_facing_locked_tile_reports_not_now",
            &TestDungeonItemUseService::test_drac_with_claw_but_not_facing_locked_tile_reports_not_now);
        c.test(
            "test_drac_with_claw_facing_locked_tile_opens_door",
            &TestDungeonItemUseService::test_drac_with_claw_facing_locked_tile_opens_door);
        c.test("test_kral_is_an_accepted_synonym_for_drac", &TestDungeonItemUseService::test_kral_is_an_accepted_synonym_for_drac);
        c.test(
            "test_floe_without_glass_flute_reports_missing_item",
            &TestDungeonItemUseService::test_floe_without_glass_flute_reports_missing_item);
        c.test(
            "test_floe_outside_treasure_room_reports_not_now", &TestDungeonItemUseService::test_floe_outside_treasure_room_reports_not_now);
        c.test(
            "test_floe_in_treasure_room_grants_crystal_shard", &TestDungeonItemUseService::test_floe_in_treasure_room_grants_crystal_shard);
        c.test("test_glas_is_an_accepted_synonym_for_floe", &TestDungeonItemUseService::test_glas_is_an_accepted_synonym_for_floe);
        c.test(
            "test_floe_repeat_after_shard_already_taken_reports_not_now",
            &TestDungeonItemUseService::test_floe_repeat_after_shard_already_taken_reports_not_now);
        c.test("test_unknown_word_reports_not_now", &TestDungeonItemUseService::test_unknown_word_reports_not_now);
        c.test("test_only_letters_are_accepted", &TestDungeonItemUseService::test_only_letters_are_accepted);
        c.test("test_backspace_is_not_accepted", &TestDungeonItemUseService::test_backspace_is_not_accepted);
        c.test(
            "test_digits_punctuation_and_enter_are_not_accepted",
            &TestDungeonItemUseService::test_digits_punctuation_and_enter_are_not_accepted);
        c.test(
            "test_the_dungeon_controller_ignores_backspace_in_the_use_prompt",
            &TestDungeonItemUseService::test_the_dungeon_controller_ignores_backspace_in_the_use_prompt);
        c.test(
            "test_the_fallback_line_has_no_full_stop_and_reads_the_same_in_both_places",
            &TestDungeonItemUseService::test_the_fallback_line_has_no_full_stop_and_reads_the_same_in_both_places);
        c.test(
            "test_the_neighbouring_line_keeps_its_exclamation_mark",
            &TestDungeonItemUseService::test_the_neighbouring_line_keeps_its_exclamation_mark);
        c.test(
            "test_the_door_stays_shut_without_the_magic_armour",
            &TestDungeonItemUseService::test_the_door_stays_shut_without_the_magic_armour);
        c.test("test_the_magic_armour_opens_it", &TestDungeonItemUseService::test_the_magic_armour_opens_it);
        c.test(
            "test_without_a_character_the_condition_does_not_apply",
            &TestDungeonItemUseService::test_without_a_character_the_condition_does_not_apply);
        c.test("test_the_shard_descent_tick_is_measured", &TestDungeonItemUseService::test_the_shard_descent_tick_is_measured);
        c.test(
            "test_the_shard_tick_is_not_scaled_from_the_sheila_tick",
            &TestDungeonItemUseService::test_the_shard_tick_is_not_scaled_from_the_sheila_tick);
    });

}  // namespace ddd
