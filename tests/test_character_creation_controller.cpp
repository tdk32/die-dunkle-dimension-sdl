// Uebersetzt aus tests/test_character_creation_controller.gd
#include "tests/suite.h"

#include "game/boot/start_menu_cursor.h"
#include "game/character/attribute_values_view.h"
#include "game/character/character_creation_controller.h"
#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/ui/ddd_bitmap_label.h"

namespace ddd {

// Prueft die szenenbasierte Charaktererstellung Ende-zu-Ende, inkl.
// Originaltasten (J/N, S/G/K/C, L/M/S, A/V) und dem originalgetreuen
// Vollneustart bei Ablehnung (siehe
// docs/character_creation_analysis.md Abschnitt 2.8).
class TestCharacterCreationController : public McpTestSuite {
    DDD_CLASS(TestCharacterCreationController, McpTestSuite)
public:
    // --- Die Einrueckung der Klassenbescheinigung (Abweichung Nr. 184) ---
    //
    // Original Zeile 1270 endet auf 204 Leerzeichen (51 x vier), der Cursor
    // steht danach auf Spalte 4; Zeile 1300 setzt mit einem CRSR RIGHT eine
    // weiter. Die ERSTE Zeile beginnt also auf Spalte 5. Zeile 1310 haengt
    // `SPC(7)` unmittelbar an den bereits gedruckten Text an -- der laeuft ueber
    // das Zeilenende, und deshalb haengt die Startspalte der ZWEITEN Zeile an
    // der Laenge der ersten, also am Geschlecht.
    //
    // Beide Faelle sind am laufenden Original gemessen (Referenzauflage,
    // 2026-08-25, `vice_memory_read($0400, 1000)` am Bescheinigungsschirm):
    //
    //   maennlich (KARLOS)  Zeile 15 ab Spalte 5, Zeile 16 ab Spalte 4
    //   weiblich  (KARLA)   Zeile 15 ab Spalte 5, Zeile 16 ab Spalte 2
    //
    // Der Port hatte "  " und "" fest im Formatstring -- Spalte 2 und 0, in
    // beiden Faellen gleich.
    inline static const String VERDICT_RAM_MALE = "res://docs/assets/character_creation/chosen_stat_verdict_ram_male.json"_s;
    inline static const String VERDICT_RAM_FEMALE = "res://docs/assets/character_creation/chosen_stat_verdict_ram_female.json"_s;
    // Die beiden Bildschirmzeilen der Bescheinigung im Abzug.
    static const TypedArray<Int>& VERDICT_ROWS();

    Ref<GameStateData> _created_game_state;

    String suite_name() override;
    Ref<SceneTree> _scene_tree();
    Ref<GameStateData> _game_state();
    Ref<GameStateData> _reset_state();
    void _cleanup_created_state();
    Ref<CharacterCreationController> _load_scene();
    void _press_key(Ref<CharacterCreationController> scene, Int keycode);
    void _finish_bonus_reveal(Ref<CharacterCreationController> scene);
    void _drive_to_final_confirm(Ref<CharacterCreationController> scene, String name = "GARION"_s);
    void test_starts_in_name_input_step();
    void test_invalid_name_stays_on_name_input_and_sets_error();
    void test_valid_name_advances_to_gender_confirm();
    void test_gender_guess_confirmed_keeps_guessed_gender();
    void test_gender_rejection_flips_gender_and_bonus();
    void test_primary_stat_choice_via_key();
    void test_difficulty_choice_via_key_adds_bonus_points();
    void test_combat_focus_choice_via_key();
    void test_final_confirm_accept_finalizes_start_state_and_applies_to_game_state();
    void test_final_confirm_reject_restarts_entire_creation();
    void test_creation_finished_signal_emits_once_on_accept();
    void test_out_of_step_calls_are_ignored();
    void test_verdict_matches_the_original_screen_male();
    void test_verdict_matches_the_original_screen_female();
    void test_the_second_line_indent_follows_the_first_line_length();
    void _assert_verdict_matches(String ram_path, String character_name);
    Array _verdict_lines(String character_name);
    Int _indent(String line);
    String _rstrip(String value);
    Array _screen_rows(String path);
    String _screen_char(Int code);
    void test_no_two_text_layers_overlap_while_the_gender_answer_stands();
    void test_the_attribute_prompt_appears_once_the_answer_is_gone();
    Array _visible_label_rects(Ref<CharacterCreationController> scene);
    void test_the_combat_question_waits_for_the_last_bonus_point();
    void test_the_bonus_reveal_finishes_on_its_own();
    void test_the_view_shows_the_combat_values_only_once_they_are_set();
    void test_restart_creation_clears_the_combat_values_instead_of_zeroing_them();
    void test_the_gender_answer_leaves_the_question_alone();
    void test_the_apology_to_a_boy_has_no_blank_line();
    void test_spaces_around_the_name_stay();
};

String TestCharacterCreationController::suite_name() {
    return "character_creation_controller"_s;
}

Ref<SceneTree> TestCharacterCreationController::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<GameStateData> TestCharacterCreationController::_game_state() {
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

Ref<GameStateData> TestCharacterCreationController::_reset_state() {
    Ref<GameStateData> state = _game_state();
    assert_true(state != nullptr, "GameState ist nicht verfuegbar"_s);
    state->reset_for_tests();
    return state;
}

void TestCharacterCreationController::_cleanup_created_state() {
    if (_created_game_state != nullptr) {
        _created_game_state->queue_free();
        _created_game_state = nullptr;
    }
}

Ref<CharacterCreationController> TestCharacterCreationController::_load_scene() {
    // CACHE_MODE_IGNORE_DEEP, nicht `load()`: der Editor haelt das Skript
    // einer einmal instanzierten Szene sonst ueber die ganze Sitzung fest
    // und die Suite misst die Vorgaengerfassung (2026-08-22).
    Ref<PackedScene> packed_scene = cast<PackedScene>(
        ResourceLoader::load("res://scenes/character/character_creation.tscn"_s, ""_s, ResourceLoader::CACHE_MODE_IGNORE_DEEP));
    assert_true(packed_scene != nullptr, "character_creation.tscn konnte nicht geladen werden"_s);
    Ref<CharacterCreationController> scene = cast<CharacterCreationController>(packed_scene->instantiate());
    assert_true(scene != nullptr, "character_creation.tscn hat kein CharacterCreationController-Skript"_s);
    scene->change_scene_on_finish = false;
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(7);
    scene->rng = rng;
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

void TestCharacterCreationController::_press_key(Ref<CharacterCreationController> scene, Int keycode) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->keycode = keycode;
    event->physical_keycode = keycode;
    event->pressed = true;
    event->echo = false;
    scene->_unhandled_input(event);
}

// Abweichung Nr. 274: nach der Schwierigkeitswahl verteilt das Original
// erst alle Bonuspunkte (Z. 1370-1374, `FORJ=0TO250:NEXT` je Punkt) und
// druckt die A/V-Frage erst danach (Z. 1380). Solange die Vergabe laeuft,
// nimmt der Port keine Taste an -- ein Test, der sofort weiterdrueckt,
// bliebe stehen. `advance_bonus_reveal()` zieht die Vergabe ohne Echtzeit
// durch (das Testframework kennt kein `await`).
void TestCharacterCreationController::_finish_bonus_reveal(Ref<CharacterCreationController> scene) {
    Variant view = scene->_attribute_values_view;
    if (view == nullptr) {
        return;
    }
    while (truthy(invoke(view, "advance_bonus_reveal"_s))) {
    }
    scene->_update_display();
}

void TestCharacterCreationController::_drive_to_final_confirm(Ref<CharacterCreationController> scene, String name) {
    scene->submit_name(name);
    _press_key(scene, KEY_J);
    _press_key(scene, KEY_S);
    _press_key(scene, KEY_M);
    _finish_bonus_reveal(scene);
    _press_key(scene, KEY_A);
}

void TestCharacterCreationController::test_starts_in_name_input_step() {
    Ref<CharacterCreationController> scene = _load_scene();
    assert_eq(scene->get_step(), CharacterCreationController::Step::NAME_INPUT);
    scene->queue_free();
}

void TestCharacterCreationController::test_invalid_name_stays_on_name_input_and_sets_error() {
    Ref<CharacterCreationController> scene = _load_scene();
    bool accepted = scene->submit_name("AB"_s);
    assert_false(accepted);
    assert_eq(scene->get_step(), CharacterCreationController::Step::NAME_INPUT);
    assert_true(scene->last_error != ""_s);
    scene->queue_free();
}

void TestCharacterCreationController::test_valid_name_advances_to_gender_confirm() {
    Ref<CharacterCreationController> scene = _load_scene();
    bool accepted = scene->submit_name("garion"_s);
    assert_true(accepted);
    assert_eq(scene->get_step(), CharacterCreationController::Step::GENDER_CONFIRM);
    assert_eq(scene->get_character()->character_name, "GARION"_s);
    scene->queue_free();
}

void TestCharacterCreationController::test_gender_guess_confirmed_keeps_guessed_gender() {
    Ref<CharacterCreationController> scene = _load_scene();
    scene->submit_name("KONRAD"_s);
    assert_eq(scene->get_character()->gender, CharacterData::Gender::MALE);
    _press_key(scene, KEY_J);
    assert_eq(scene->get_step(), CharacterCreationController::Step::PRIMARY_STAT_CHOICE);
    assert_eq(scene->get_character()->gender, CharacterData::Gender::MALE);
    assert_eq(scene->get_character()->strength, 6);
    scene->queue_free();
}

void TestCharacterCreationController::test_gender_rejection_flips_gender_and_bonus() {
    Ref<CharacterCreationController> scene = _load_scene();
    scene->submit_name("KONRAD"_s);
    assert_eq(scene->get_character()->gender, CharacterData::Gender::MALE);
    _press_key(scene, KEY_N);
    assert_eq(scene->get_step(), CharacterCreationController::Step::PRIMARY_STAT_CHOICE);
    assert_eq(scene->get_character()->gender, CharacterData::Gender::FEMALE);
    assert_eq(scene->get_character()->charisma, 6);
    assert_eq(scene->get_character()->strength, 5);
    scene->queue_free();
}

void TestCharacterCreationController::test_primary_stat_choice_via_key() {
    Ref<CharacterCreationController> scene = _load_scene();
    scene->submit_name("GARION"_s);
    _press_key(scene, KEY_J);
    _press_key(scene, KEY_K);
    assert_eq(scene->get_step(), CharacterCreationController::Step::DIFFICULTY_CHOICE);
    assert_eq(scene->get_character()->intelligence, 7);
    scene->queue_free();
}

void TestCharacterCreationController::test_difficulty_choice_via_key_adds_bonus_points() {
    Ref<CharacterCreationController> scene = _load_scene();
    scene->submit_name("GARION"_s);
    _press_key(scene, KEY_J);
    _press_key(scene, KEY_S);
    Int total_before = [&] {
        const Int part1 = [&] {
            const Int part_1 = [&] {
                const Int part__1 = scene->get_character()->strength;
                const Int part__2 = scene->get_character()->dexterity;
                return part__1 + part__2;
            }();
            const Int part_2 = scene->get_character()->intelligence;
            return part_1 + part_2;
        }();
        const Int part2 = scene->get_character()->charisma;
        return part1 + part2;
    }();
    _press_key(scene, KEY_L);
    assert_eq(scene->get_step(), CharacterCreationController::Step::COMBAT_FOCUS_CHOICE);
    Int total_after = [&] {
        const Int part1 = [&] {
            const Int part_1 = [&] {
                const Int part__1 = scene->get_character()->strength;
                const Int part__2 = scene->get_character()->dexterity;
                return part__1 + part__2;
            }();
            const Int part_2 = scene->get_character()->intelligence;
            return part_1 + part_2;
        }();
        const Int part2 = scene->get_character()->charisma;
        return part1 + part2;
    }();
    assert_eq(total_after - total_before, 9);
    scene->queue_free();
}

void TestCharacterCreationController::test_combat_focus_choice_via_key() {
    Ref<CharacterCreationController> scene = _load_scene();
    scene->submit_name("GARION"_s);
    _press_key(scene, KEY_J);
    _press_key(scene, KEY_S);
    _press_key(scene, KEY_M);
    _finish_bonus_reveal(scene);
    _press_key(scene, KEY_A);
    assert_eq(scene->get_step(), CharacterCreationController::Step::FINAL_CONFIRM);
    assert_eq(scene->get_character()->attack, 9);
    // G64 Z. 1220 `A(5)=7` (Abweichung Nr. 172) -- der Angriffsfokus
    // laesst die Verteidigung auf ihrem Startwert.
    assert_eq(scene->get_character()->defense, 7);
    scene->queue_free();
}

void TestCharacterCreationController::test_final_confirm_accept_finalizes_start_state_and_applies_to_game_state() {
    Ref<GameStateData> state = _reset_state();
    Ref<CharacterCreationController> scene = _load_scene();
    _drive_to_final_confirm(scene);
    _press_key(scene, KEY_J);
    assert_eq(scene->get_step(), CharacterCreationController::Step::DONE);
    assert_eq(scene->get_character()->vitality, 99);
    assert_eq(scene->get_character()->vitality_max, 99);
    assert_eq(scene->get_character()->level, 1);
    assert_eq(scene->get_character()->food, 50);
    assert_true(state->has_valid_character());
    assert_eq(state->character, scene->get_character());
    assert_eq(scene->finish_count, 1);
    scene->queue_free();
    _cleanup_created_state();
}

void TestCharacterCreationController::test_final_confirm_reject_restarts_entire_creation() {
    Ref<CharacterCreationController> scene = _load_scene();
    _drive_to_final_confirm(scene);
    assert_eq(scene->get_step(), CharacterCreationController::Step::FINAL_CONFIRM);
    // Nr. 495: Z. 1402 `RUN` fuehrt ins Startmenue, nicht zur Namenseingabe.
    Array asked = array({0});
    scene->start_menu_requested.connect(lambda(this, [=, this]() mutable -> void { asked.set(0, asked[0] + 1); }));
    assert_eq(CharacterCreationController::START_MENU_SCENE, "res://scenes/boot/boot.tscn"_s);
    _press_key(scene, KEY_N);
    assert_eq(asked[0], 1, "zurueck ins Startmenue"_s);
    assert_eq(scene->get_step(), CharacterCreationController::Step::NAME_INPUT);
    assert_true(scene->get_character() == nullptr);
    assert_eq(scene->finish_count, 0);
    scene->queue_free();
}

void TestCharacterCreationController::test_creation_finished_signal_emits_once_on_accept() {
    Ref<CharacterCreationController> scene = _load_scene();
    Array received;
    scene->creation_finished.connect(lambda(this, [=, this](Ref<CharacterData> character) mutable -> void { received.append(character); }));
    _drive_to_final_confirm(scene);
    _press_key(scene, KEY_J);
    assert_eq(received.size(), 1);
    scene->queue_free();
}

void TestCharacterCreationController::test_out_of_step_calls_are_ignored() {
    Ref<CharacterCreationController> scene = _load_scene();
    // Waehrend NAME_INPUT sollten Gender-/Stat-/Schwierigkeits-/Kampf-Tasten
    // wirkungslos sein.
    _press_key(scene, KEY_J);
    _press_key(scene, KEY_S);
    _press_key(scene, KEY_L);
    _press_key(scene, KEY_A);
    assert_eq(scene->get_step(), CharacterCreationController::Step::NAME_INPUT);
    scene->queue_free();
}

const TypedArray<Int>& TestCharacterCreationController::VERDICT_ROWS() {
    static const TypedArray<Int> value = array_of<Int>({15, 16});
    return value;
}

void TestCharacterCreationController::test_verdict_matches_the_original_screen_male() {
    _assert_verdict_matches(VERDICT_RAM_MALE, "KARLOS"_s);
}

void TestCharacterCreationController::test_verdict_matches_the_original_screen_female() {
    _assert_verdict_matches(VERDICT_RAM_FEMALE, "KARLA"_s);
}

// Und das bewegliche Pruefmass: die zweite Zeile steht NICHT fest, sie
// haengt an der Laenge der ersten. Ein Test, der nur vier Leerzeichen
// festschreibt, waere fuer die weibliche Figur gruen und trotzdem falsch.
void TestCharacterCreationController::test_the_second_line_indent_follows_the_first_line_length() {
    Array male = _verdict_lines("KARLOS"_s);
    Array female = _verdict_lines("KARLA"_s);
    if (male.is_empty() || female.is_empty()) {
        return;
    }
    assert_eq(
        _indent(male[0].to<String>()), _indent(female[0].to<String>()), "die erste Zeile beginnt in beiden Faellen auf derselben Spalte"_s);
    // Die maennliche erste Zeile ist zwei Zeichen laenger (EINEN/GUTEN statt
    // EINE/GUTE) -- SPC(7) landet dadurch zwei Spalten weiter rechts.
    assert_eq(
        _indent(male[1].to<String>()) - _indent(female[1].to<String>()), 2,
        "zwei Zeichen mehr in Zeile 1 verschieben Zeile 2 um zwei Spalten"_s);
}

void TestCharacterCreationController::_assert_verdict_matches(String ram_path, String character_name) {
    Array rows = _screen_rows(ram_path);
    if (rows.is_empty()) {
        return;
    }
    Array lines = _verdict_lines(character_name);
    if (lines.is_empty()) {
        return;
    }
    for (Int index = 0, index_end = VERDICT_ROWS().size(); index < index_end; ++index) {
        String expected = to_string(rows[VERDICT_ROWS()[index]]);
        String actual = to_string(lines[index]);
        assert_eq(_rstrip(actual), _rstrip(expected), "Bescheinigungszeile %d weicht ab"_s % index);
    }
}

// Faehrt die Erstellung bis zur Bescheinigung und liefert deren Zeilen.
Array TestCharacterCreationController::_verdict_lines(String character_name) {
    Ref<CharacterCreationController> scene = _load_scene();
    if (scene == nullptr) {
        return Array();
    }
    scene->submit_name(character_name);
    _press_key(scene, KEY_J);
    _press_key(scene, KEY_S);
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(scene->get_node_or_null("ChosenStatResultLabel"_s));
    assert_true(label != nullptr, "ChosenStatResultLabel fehlt"_s);
    if (label == nullptr) {
        scene->queue_free();
        return Array();
    }
    PackedStringArray lines = label->text.split("\n"_s);
    scene->queue_free();
    return Array(lines);
}

Int TestCharacterCreationController::_indent(String line) {
    Int index = 0;
    while (index < line.length() && line[index] == " "_s) {
        index += 1;
    }
    return index;
}

String TestCharacterCreationController::_rstrip(String value) {
    Int end = value.length();
    while (end > 0 && value[end - 1] == " "_s) {
        end -= 1;
    }
    return value.substr(0, end);
}

// Die 25 Bildschirmzeilen eines `vice_memory_read`-Abzugs als Text.
Array TestCharacterCreationController::_screen_rows(String path) {
    Ref<FileAccess> file = FileAccess::open(path, FileAccess::READ);
    assert_true(file != nullptr, "Bildschirmabzug fehlt: %s"_s % path);
    if (file == nullptr) {
        return Array();
    }
    Variant parsed = JSON::parse_string(file->get_as_text());
    file->close();
    if (!is<Dictionary>(parsed)) {
        return Array();
    }
    String hex = to_string(invoke(parsed.to<Dictionary>().get("result"_s, Dictionary()), "get"_s, "data_hex"_s, ""_s));
    if (hex.is_empty()) {
        return Array();
    }
    Array rows;
    for (Int row_index = 0; row_index < 25; ++row_index) {
        String line = ""_s;
        for (Int column = 0; column < 40; ++column) {
            Int offset = (row_index * 40 + column) * 2;
            if (offset + 2 > hex.length()) {
                break;
            }
            line += _screen_char(hex.substr(offset, 2).hex_to_int());
        }
        rows.append(line);
    }
    return rows;
}

// Bildschirmcodes, nicht PETSCII. Der Ortszeichensatz legt Ä/Ö/Ü auf
// 27/28/29, dieselben Plaetze wie der Standardsatz.
String TestCharacterCreationController::_screen_char(Int code) {
    if (code >= 1 && code <= 26) {
        return chr(64 + code);
    }
    if (code >= 48 && code <= 57) {
        return chr(code);
    }
    switch (code) {
        case 32: {
            return " "_s;
        }
        case 27: {
            return "Ä"_s;
        }
        case 28: {
            return "Ö"_s;
        }
        case 29: {
            return "Ü"_s;
        }
        case 44: {
            return ","_s;
        }
        case 46: {
            return "."_s;
        }
        case 58: {
            return ":"_s;
        }
    }
    return "?"_s;
}

// --- Abweichung Nr. 271: zwei Textebenen uebereinander ---

// Nach der Geschlechtsbestaetigung steht die Antwort noch am Bildschirm
// (`_showing_gender_result`), waehrend `step` bereits auf
// `PRIMARY_STAT_CHOICE` gesprungen ist. Die Abfragen des
// Attributbildschirms hingen bis zum 2026-09-06 am SCHRITT allein und
// wurden dadurch schon eingeblendet, waehrend der Namensbildschirm noch
// stand -- die Geschlechtsfrage (y=128-144) und die Attributabfrage
// (y=120-144) ueberlappten sich sichtbar. Am Geraet gemeldet.
void TestCharacterCreationController::test_no_two_text_layers_overlap_while_the_gender_answer_stands() {
    Ref<CharacterCreationController> scene = _load_scene();
    scene->submit_name("ZYKLOP"_s);
    _press_key(scene, KEY_J);
    assert_eq(
        scene->get_step(), CharacterCreationController::Step::PRIMARY_STAT_CHOICE,
        "nach J ist der Schritt bereits weitergesprungen -- genau darum geht es"_s);
    // Die Antwort steht im Spiel eine gemessene Wartezeit lang
    // (`_start_gender_result_timer()`, Z. 1200). Der Zustand wird hier
    // GESETZT statt abgewartet: der headless-Ersatzlaeufer hat keinen
    // SceneTree fuer den Timer, und gemessen wird ohnehin die
    // Sichtbarkeitsregel, nicht die Dauer.
    scene->_showing_gender_result = true;
    scene->_update_display();
    // Jede sichtbare Beschriftung gegen jede andere: kein Rechteck darf ein
    // anderes schneiden.
    Array sichtbare = _visible_label_rects(scene);
    // Der headless-Ersatzlaeufer baut die Beschriftungen der Szene nicht auf
    // -- dort ist nichts zu vergleichen. Abmelden statt scheitern: ein
    // strukturell nicht messbarer Lauf ist kein Befund.
    if (sichtbare.size() < 2) {
        scene->queue_free();
        skip("nur %d sichtbare Beschriftung(en) -- diese Messung braucht den Editor"_s % sichtbare.size());
        return;
    }
    for (Variant a : sichtbare) {
        for (Variant b : sichtbare) {
            if (a[0] == b[0]) {
                continue;
            }
            Rect2 ra = a[1].to<Rect2>();
            Rect2 rb = b[1].to<Rect2>();
            assert_false(ra.intersects(rb), "%s %s und %s %s ueberlappen sich"_s % array({a[0], ra, b[0], rb}));
        }
    }
    scene->queue_free();
}

// Bewegliches Gegenstueck: sobald die Antwort abgelaufen ist, MUSS die
// Attributabfrage sichtbar werden. Ohne das waere der Test oben auch dann
// gruen, wenn schlicht nichts mehr angezeigt wuerde.
void TestCharacterCreationController::test_the_attribute_prompt_appears_once_the_answer_is_gone() {
    Ref<CharacterCreationController> scene = _load_scene();
    scene->submit_name("ZYKLOP"_s);
    _press_key(scene, KEY_J);
    scene->_showing_gender_result = true;
    scene->_update_display();
    assert_false(scene->_primary_stat_prompt_label->visible, "waehrend der Antwort bleibt die Attributabfrage aus"_s);
    // Z. 1200: der Ablauf haengt an einer Wartezeit, nicht an einer Taste.
    scene->_on_gender_result_timeout();
    assert_false(scene->_showing_gender_result);
    assert_true(scene->_primary_stat_prompt_label->visible, "danach steht die Attributabfrage"_s);
    assert_false(scene->_gender_question_label->visible, "und die Geschlechtsfrage ist weg"_s);
    scene->queue_free();
}

// Alle sichtbaren Beschriftungen als [Name, Rect2]. Unsichtbare und
// fehlende Knoten fallen heraus.
Array TestCharacterCreationController::_visible_label_rects(Ref<CharacterCreationController> scene) {
    Array namen = array(
        {"_header"_s, "_paragraph_label"_s, "_name_field_view"_s, "_gender_question_label"_s, "_gender_result_label"_s,
         "_attribute_intro_label"_s, "_attribute_values_header_label"_s, "_attribute_values_view"_s, "_primary_stat_prompt_label"_s,
         "_chosen_stat_result_label"_s, "_difficulty_prompt_label"_s, "_combat_focus_prompt_label"_s, "_final_text_label"_s,
         "_final_confirm_label"_s});
    Array out;
    for (Variant n : namen) {
        Variant l = scene->get(n.to<String>());
        if (l == nullptr || !is_instance_valid(l)) {
            continue;
        }
        if (!truthy(prop(l, "visible"_s))) {
            continue;
        }
        out.append(array({n, invoke(l, "get_rect"_s).to<Rect2>()}));
    }
    return out;
}

// --- Abweichung Nr. 274: erst die Punkte, dann die naechste Frage ---

// `ddd.prep` Z. 1370-1400: in der Punkteschleife steht KEIN `GET`. Das
// Original verteilt erst alle Bonuspunkte und druckt danach ueberhaupt
// erst die A/V-Frage (Z. 1380); die Zufriedenheitsfrage folgt noch spaeter
// (Z. 1396). Der Port liess die Enthuellung parallel laufen und nahm sofort
// Tasten an -- am Geraet gemeldet (2026-09-06).
void TestCharacterCreationController::test_the_combat_question_waits_for_the_last_bonus_point() {
    Ref<CharacterCreationController> scene = _load_scene();
    scene->submit_name("GARION"_s);
    _press_key(scene, KEY_J);
    // Z. 1200: die Geschlechtsantwort steht eine gemessene Wartezeit lang.
    // Ohne den SceneTree des Editors laeuft ihr Timer im Test nicht ab --
    // und solange sie steht, ist der Attributbildschirm ausgeblendet
    // (Abweichung Nr. 271).
    scene->_on_gender_result_timeout();
    _press_key(scene, KEY_S);
    _press_key(scene, KEY_M);
    // Der headless-Ersatzlaeufer baut `AttributeValuesView` nicht auf --
    // ohne sie gibt es keine Punktevergabe zu messen.
    if (scene->_attribute_values_view == nullptr) {
        scene->queue_free();
        skip("ohne AttributeValuesView ist nichts zu messen -- braucht den Editor"_s);
        return;
    }
    assert_true(scene->_bonus_reveal_running(), "nach der Schwierigkeitswahl laeuft die Punktevergabe"_s);
    assert_false(scene->_combat_focus_prompt_label->visible, "Z. 1380 druckt die A/V-Frage erst nach der Schleife"_s);
    // Waehrend der Vergabe wirkt keine Taste (Auftraggeberentscheidung:
    // der Tastenpuffer des Originals wird nicht nachgebaut).
    _press_key(scene, KEY_A);
    assert_eq(
        scene->get_step(), CharacterCreationController::Step::COMBAT_FOCUS_CHOICE,
        "die Taste waehrend der Vergabe darf nicht durchschlagen"_s);
    assert_false(scene->_prompt_cursor->visible, "waehrend die Werte hochzaehlen, steht kein Cursor (am Geraet gemeldet 2026-12-24)"_s);
    _finish_bonus_reveal(scene);
    assert_true(scene->_combat_focus_prompt_label->visible, "danach steht die A/V-Frage"_s);
    assert_true(scene->_prompt_cursor->visible, "und mit ihr der Cursor"_s);
    _press_key(scene, KEY_A);
    assert_eq(scene->get_step(), CharacterCreationController::Step::FINAL_CONFIRM, "und jetzt wirkt sie"_s);
    scene->queue_free();
}

// Bewegliches Gegenstueck: die Vergabe muss von selbst enden. Ohne das
// waere der Test oben auch dann gruen, wenn die Enthuellung nie fertig
// wuerde und die Frage nie erschiene.
void TestCharacterCreationController::test_the_bonus_reveal_finishes_on_its_own() {
    Ref<CharacterCreationController> scene = _load_scene();
    scene->submit_name("GARION"_s);
    _press_key(scene, KEY_J);
    _press_key(scene, KEY_S);
    _press_key(scene, KEY_M);
    if (scene->_attribute_values_view == nullptr) {
        scene->queue_free();
        skip("ohne AttributeValuesView ist nichts zu messen -- braucht den Editor"_s);
        return;
    }
    Int schritte = 0;
    while (scene->_bonus_reveal_running() && schritte < 64) {
        scene->_attribute_values_view->advance_bonus_reveal();
        schritte += 1;
    }
    assert_false(scene->_bonus_reveal_running(), "die Vergabe endet nach endlich vielen Punkten"_s);
    assert_true(schritte > 0, "und sie hat ueberhaupt Punkte verteilt"_s);
    scene->queue_free();
}

// --- Abweichung Nr. 278: ATTACKE/PARADE erscheinen erst nach der A/V-Wahl ---

// Das Original druckt die beiden Kampfwerte in Z. 1392 -- also NACH der
// Frage aus Z. 1380 ("KANNST DU BESSER ANGREIFEN ODER DICH BESSER
// VERTEIDIGEN?"). Davor ist die Zeile leer, und zwar belegt: die drei
// gemessenen Bildschirmabzuege in `docs/assets/character_creation/` zeigen
// Zeile 14 im Haupteigenschafts- und im Schwierigkeitsschritt leer, und
// erst `attribute_screen_final.json` traegt dort "ATTACKE: 9  PARADE: 6".
//
// **Gemessen wird an der View, nicht ueber den Controller.** Unter dem
// headless-Ersatzlaeufer bleibt `_attribute_values_view` null -- die
// `@onready`-Umwandlung `as AttributeValuesView` greift dort nicht, obwohl
// der Knoten da und vom richtigen Typ ist (nachgestellt am 2026-09-07).
// Genau daran hing auch Abweichung Nr. 278.1. Ein Pruefmass ueber den
// Controller waere hier gruen, ohne je ein Label gesehen zu haben.
void TestCharacterCreationController::test_the_view_shows_the_combat_values_only_once_they_are_set() {
    Ref<PackedScene> packed = cast<PackedScene>(
        ResourceLoader::load("res://scenes/character/character_creation.tscn"_s, ""_s, ResourceLoader::CACHE_MODE_IGNORE_DEEP));
    Ref<Node> scene = packed->instantiate();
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
    Ref<Node> view = scene->get_node("AttributeValuesView"_s);
    Ref<Node> attack = view->get_node("AttackLabel"_s);
    Ref<Node> defense = view->get_node("DefenseLabel"_s);
    // Unter dem headless-Ersatzlaeufer bleiben AUCH die `@onready`-Felder
    // der View null (`view._attack_label == null`), obwohl der Knoten da
    // und `label is DddBitmapLabel` wahr ist -- am 2026-09-07 gemessen.
    // `set_combat_values()` schreibt dann in niemanden, und der Test waere
    // gruen, ohne je ein Label gesehen zu haben. Ein strukturell nicht
    // messbarer Lauf ist kein Befund: er meldet sich ab. Im Editor laeuft
    // er durch, und das Gegenstueck auf die Quelle (unten) greift immer.
    if (prop(view, "_attack_label"_s) == nullptr) {
        scene->queue_free();
        skip("die @onready-Labels der View loesen unter dem Ersatzlaeufer nicht auf"_s);
        return;
    }
    // Die Szene startet leer -- so wie das Original vor Z. 1392.
    assert_eq(to_string(prop(attack, "text"_s)), ""_s, "die Szene startet ohne ATTACKE-Zeile"_s);
    assert_eq(to_string(prop(defense, "text"_s)), ""_s);
    invoke(view, "set_combat_values"_s, 9, 6);
    assert_eq(to_string(prop(attack, "text"_s)), "ATTACKE: 9"_s, "Z. 1392"_s);
    assert_eq(to_string(prop(defense, "text"_s)), "PARADE: 6"_s);
    // Abweichung Nr. 278: der Neustart aus Z. 1402 (`IFU$="N"THENRUN`)
    // LEERT die Zeile. Bis zum 2026-09-07 setzte er sie auf null, und
    // daraus wurde "ATTACKE: 0" -- im zweiten Anlauf sichtbar auf Zeile 14
    // (am laufenden Port nachgestellt).
    invoke(view, "clear_combat_values"_s);
    assert_eq(to_string(prop(attack, "text"_s)), ""_s, "nach dem Neustart ist die Zeile leer, nicht null"_s);
    assert_eq(to_string(prop(defense, "text"_s)), ""_s);
    assert_ne(to_string(prop(attack, "text"_s)), "ATTACKE: 0"_s);
    scene->queue_free();
}

// Und die Gegenprobe auf die Quelle: `restart_creation()` darf die
// Kampfwerte nicht mehr auf null SETZEN. Ohne dieses Pruefmass waere der
// Test oben auch dann gruen, wenn der Controller weiterhin
// `set_combat_values(0, 0)` riefe -- er misst die View, nicht den Aufrufer,
// und unter dem headless-Laeufer erreicht der Aufrufer die View ohnehin
// nicht.
void TestCharacterCreationController::test_restart_creation_clears_the_combat_values_instead_of_zeroing_them() {
    Ref<FileAccess> file = FileAccess::open("res://scripts/character/character_creation_controller.gd"_s, FileAccess::READ);
    assert_true(file != nullptr);
    if (file == nullptr) {
        return;
    }
    String source = file->get_as_text();
    file->close();
    Int start = source.find("func restart_creation("_s);
    assert_true(start >= 0, "restart_creation() gibt es"_s);
    if (start < 0) {
        return;
    }
    Int next = source.find("\nfunc "_s, start + 1);
    String body = source.substr(start, next > start ? next - start : -1);
    assert_true(
        body.contains("clear_combat_values()"_s), "Z. 1402 startet neu -- die Kampfwertzeile gehoert GELEERT (Abweichung Nr. 278)"_s);
    assert_false(body.contains("set_combat_values(0, 0)"_s), "auf null gesetzt ergibt \"ATTACKE: 0\", und das zeigt das Original nie"_s);
}

// Nr. 496: solange die Antwort auf die Geschlechtsfrage steht (Z. 1168-1200),
// bleibt die Frage, wie sie gedruckt wurde, und kein Eingabezeichen blinkt.
void TestCharacterCreationController::test_the_gender_answer_leaves_the_question_alone() {
    Ref<CharacterCreationController> scene = _load_scene();
    scene->submit_name("KARLOS"_s);
    _press_key(scene, KEY_N);
    assert_true(scene->_showing_gender_result);
    assert_contains(scene->_gender_question_label->text, "BIST MÄNNLICH"_s);
    assert_false(scene->_prompt_cursor->visible, "Z. 1200 wartet ohne Eingabezeichen"_s);
    scene->_on_gender_result_timeout();
    assert_true(scene->_prompt_cursor->visible);
    scene->queue_free();
}

// Nr. 497: nur "MEIN MÄDCHEN, DA" fuellt die 40 Spalten und bricht zweimal um.
void TestCharacterCreationController::test_the_apology_to_a_boy_has_no_blank_line() {
    Ref<CharacterCreationController> scene = _load_scene();
    scene->submit_name("KARIN"_s);
    _press_key(scene, KEY_N);
    assert_eq(scene->gender_result_message, "OH, ENTSCHULDIGE BITTE, MEIN JUNGE, DA\nHABE ICH MICH WOHL GEIRRT..."_s);
    scene->queue_free();
}

// Nr. 498: das Original schneidet nichts ab -- auch die Vermutung ueber das
// Geschlecht (Z. 1160 `RIGHT$(N$,1)`) sieht das Leerzeichen.
void TestCharacterCreationController::test_spaces_around_the_name_stay() {
    Ref<CharacterCreationController> scene = _load_scene();
    assert_true(scene->submit_name("EVA "_s));
    assert_eq(scene->get_character()->character_name, "EVA "_s);
    assert_eq(scene->get_character()->gender, CharacterData::Gender::MALE);
    scene->queue_free();
    scene = _load_scene();
    assert_true(scene->submit_name(" EE"_s), "drei Zeichen genuegen (Z. 1120)"_s);
    scene->queue_free();
}

static const ClassBinder<TestCharacterCreationController> binder_TestCharacterCreationController(
    "TestCharacterCreationController", "res://tests/test_character_creation_controller.gd", [](ClassInfo& c) {
        c.test("test_starts_in_name_input_step", &TestCharacterCreationController::test_starts_in_name_input_step);
        c.test(
            "test_invalid_name_stays_on_name_input_and_sets_error",
            &TestCharacterCreationController::test_invalid_name_stays_on_name_input_and_sets_error);
        c.test("test_valid_name_advances_to_gender_confirm", &TestCharacterCreationController::test_valid_name_advances_to_gender_confirm);
        c.test(
            "test_gender_guess_confirmed_keeps_guessed_gender",
            &TestCharacterCreationController::test_gender_guess_confirmed_keeps_guessed_gender);
        c.test(
            "test_gender_rejection_flips_gender_and_bonus", &TestCharacterCreationController::test_gender_rejection_flips_gender_and_bonus);
        c.test("test_primary_stat_choice_via_key", &TestCharacterCreationController::test_primary_stat_choice_via_key);
        c.test(
            "test_difficulty_choice_via_key_adds_bonus_points",
            &TestCharacterCreationController::test_difficulty_choice_via_key_adds_bonus_points);
        c.test("test_combat_focus_choice_via_key", &TestCharacterCreationController::test_combat_focus_choice_via_key);
        c.test(
            "test_final_confirm_accept_finalizes_start_state_and_applies_to_game_state",
            &TestCharacterCreationController::test_final_confirm_accept_finalizes_start_state_and_applies_to_game_state);
        c.test(
            "test_final_confirm_reject_restarts_entire_creation",
            &TestCharacterCreationController::test_final_confirm_reject_restarts_entire_creation);
        c.test(
            "test_creation_finished_signal_emits_once_on_accept",
            &TestCharacterCreationController::test_creation_finished_signal_emits_once_on_accept);
        c.test("test_out_of_step_calls_are_ignored", &TestCharacterCreationController::test_out_of_step_calls_are_ignored);
        c.test(
            "test_verdict_matches_the_original_screen_male",
            &TestCharacterCreationController::test_verdict_matches_the_original_screen_male);
        c.test(
            "test_verdict_matches_the_original_screen_female",
            &TestCharacterCreationController::test_verdict_matches_the_original_screen_female);
        c.test(
            "test_the_second_line_indent_follows_the_first_line_length",
            &TestCharacterCreationController::test_the_second_line_indent_follows_the_first_line_length);
        c.test(
            "test_no_two_text_layers_overlap_while_the_gender_answer_stands",
            &TestCharacterCreationController::test_no_two_text_layers_overlap_while_the_gender_answer_stands);
        c.test(
            "test_the_attribute_prompt_appears_once_the_answer_is_gone",
            &TestCharacterCreationController::test_the_attribute_prompt_appears_once_the_answer_is_gone);
        c.test(
            "test_the_combat_question_waits_for_the_last_bonus_point",
            &TestCharacterCreationController::test_the_combat_question_waits_for_the_last_bonus_point);
        c.test("test_the_bonus_reveal_finishes_on_its_own", &TestCharacterCreationController::test_the_bonus_reveal_finishes_on_its_own);
        c.test(
            "test_the_view_shows_the_combat_values_only_once_they_are_set",
            &TestCharacterCreationController::test_the_view_shows_the_combat_values_only_once_they_are_set);
        c.test(
            "test_restart_creation_clears_the_combat_values_instead_of_zeroing_them",
            &TestCharacterCreationController::test_restart_creation_clears_the_combat_values_instead_of_zeroing_them);
        c.test(
            "test_the_gender_answer_leaves_the_question_alone",
            &TestCharacterCreationController::test_the_gender_answer_leaves_the_question_alone);
        c.test(
            "test_the_apology_to_a_boy_has_no_blank_line", &TestCharacterCreationController::test_the_apology_to_a_boy_has_no_blank_line);
        c.test("test_spaces_around_the_name_stay", &TestCharacterCreationController::test_spaces_around_the_name_stay);
    });

}  // namespace ddd
