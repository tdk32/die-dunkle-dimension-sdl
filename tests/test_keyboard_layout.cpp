// Uebersetzt aus tests/test_keyboard_layout.gd
#include "tests/suite.h"

#include "game/core/keyboard_layout.h"

namespace ddd {

// Abweichung Nr. 264 (Auftraggeberentscheidung 2026-09-06: "wir sollten auf
// deutsches Layout umstellen").
//
// `physical_keycode` nennt die Position auf einer US-QWERTY-Tastatur. Auf
// dem deutschen Layout sind dadurch `Y` und `Z` vertauscht, und die
// Satzzeichen sitzen ganz woanders -- live im laufenden Port ueber
// `DisplayServer.keyboard_get_keycode_from_physical()` abgefragt:
//
//     physisch Z -> logisch Y      physisch Y -> logisch Z
//
// Die Auswertung folgt jetzt dem **Zeichen auf der Taste**; die Position
// bleibt Rueckfall fuer Ereignisse ohne logischen Keycode (so bauen die
// Prueflaeufe ihre `InputEventKey`).
class TestKeyboardLayout : public McpTestSuite {
    DDD_CLASS(TestKeyboardLayout, McpTestSuite)
public:
    String suite_name() override;
    Ref<InputEventKey> _german(Int physical, Int logical, Int unicode_value);
    Ref<InputEventKey> _physical_only(Int physical);
    void test_the_german_z_key_is_the_spell_key();
    void test_the_german_y_key_is_not_the_spell_key();
    void test_the_unshifted_letters_are_untouched();
    void test_position_only_events_still_work();
    void test_a_null_event_matches_nothing();
    void test_the_typed_character_wins();
    void test_uppercase_and_lowercase_both_arrive_as_uppercase();
    void test_the_keycode_carries_when_no_character_is_produced();
    void test_position_only_events_still_yield_their_letter();
    void test_non_letters_yield_nothing();
    void test_umlauts_are_not_letters_here();
    void test_command_keycode_prefers_the_layout();
    void test_every_letter_reader_uses_the_shared_helper();
    void test_a_shifted_slash_still_reaches_the_crypt_exit();
    void test_control_keys_keep_their_position();
    void test_the_arrow_keys_keep_their_position();
    void test_space_survives_the_unicode_shortcut();
    void test_digits_survive_the_unicode_shortcut();
};

String TestKeyboardLayout::suite_name() {
    return "keyboard_layout"_s;
}

// Ein Ereignis, wie es eine **deutsche** Tastatur liefert: die Position ist
// die des US-Nachbarn, `keycode` und `unicode` tragen das gedruckte Zeichen.
Ref<InputEventKey> TestKeyboardLayout::_german(Int physical, Int logical, Int unicode_value) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->physical_keycode = physical;
    event->keycode = logical;
    event->unicode = unicode_value;
    event->pressed = true;
    return event;
}

// Ein Ereignis, wie es die Prueflaeufe bauen: nur die Position.
Ref<InputEventKey> TestKeyboardLayout::_physical_only(Int physical) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->physical_keycode = physical;
    event->pressed = true;
    return event;
}

// --- matches(): Befehlstasten ---

void TestKeyboardLayout::test_the_german_z_key_is_the_spell_key() {
    // Die `Z`-Taste einer deutschen Tastatur sitzt an der US-Position `Y`.
    Ref<InputEventKey> pressed_z = _german(KEY_Y, KEY_Z, 122);
    assert_true(KeyboardLayout::matches(pressed_z, KEY_Z), "Z zaubert nicht"_s);
    assert_true(!KeyboardLayout::matches(pressed_z, KEY_Y), "Z gilt zusaetzlich als Y"_s);
}

void TestKeyboardLayout::test_the_german_y_key_is_not_the_spell_key() {
    Ref<InputEventKey> pressed_y = _german(KEY_Z, KEY_Y, 121);
    assert_true(!KeyboardLayout::matches(pressed_y, KEY_Z), "Y zaubert weiterhin"_s);
    assert_true(KeyboardLayout::matches(pressed_y, KEY_Y));
}

void TestKeyboardLayout::test_the_unshifted_letters_are_untouched() {
    // 24 der 26 Buchstaben liegen auf QWERTZ und QWERTY gleich.
    for (Int keycode : array_of<Int>({KEY_A, KEY_W, KEY_I, KEY_K, KEY_S, KEY_B, KEY_R, KEY_J, KEY_N})) {
        assert_true(
            KeyboardLayout::matches(_german(keycode, keycode, 0), keycode),
            "Taste %s trifft nicht mehr"_s % OS::get_keycode_string(keycode));
    }
}

void TestKeyboardLayout::test_position_only_events_still_work() {
    // Rueckfall: die Prueflaeufe setzen meist nur `physical_keycode`.
    assert_true(KeyboardLayout::matches(_physical_only(KEY_Z), KEY_Z));
    assert_true(KeyboardLayout::matches(_physical_only(KEY_A), KEY_A));
    assert_true(!KeyboardLayout::matches(_physical_only(KEY_A), KEY_B));
}

void TestKeyboardLayout::test_a_null_event_matches_nothing() {
    assert_true(!KeyboardLayout::matches(nullptr, KEY_A));
}

// --- letter_from(): Texteingabe ---

void TestKeyboardLayout::test_the_typed_character_wins() {
    // Namenseingabe: wer `Z` tippt, bekommt ein `Z` -- bis zum 2026-09-06
    // stand hier ein `Y` im Namen.
    assert_eq(KeyboardLayout::letter_from(_german(KEY_Y, KEY_Z, 122)), "Z"_s);
    assert_eq(KeyboardLayout::letter_from(_german(KEY_Z, KEY_Y, 121)), "Y"_s);
}

void TestKeyboardLayout::test_uppercase_and_lowercase_both_arrive_as_uppercase() {
    assert_eq(KeyboardLayout::letter_from(_german(KEY_A, KEY_A, 97)), "A"_s);
    assert_eq(KeyboardLayout::letter_from(_german(KEY_A, KEY_A, 65)), "A"_s);
}

void TestKeyboardLayout::test_the_keycode_carries_when_no_character_is_produced() {
    Ref<InputEventKey> event = _german(KEY_Y, KEY_Z, 0);
    assert_eq(KeyboardLayout::letter_from(event), "Z"_s);
}

void TestKeyboardLayout::test_position_only_events_still_yield_their_letter() {
    assert_eq(KeyboardLayout::letter_from(_physical_only(KEY_K)), "K"_s);
}

void TestKeyboardLayout::test_non_letters_yield_nothing() {
    assert_eq(KeyboardLayout::letter_from(_german(KEY_1, KEY_1, 49)), ""_s);
    assert_eq(KeyboardLayout::letter_from(_german(KEY_SPACE, KEY_SPACE, 32)), ""_s);
    assert_eq(KeyboardLayout::letter_from(nullptr), ""_s);
}

// Umlaute gehoeren nicht hierher -- die Namenseingabe hat dafuer ihren
// eigenen `unicode`-Zweig (Original Z. 1140/1142 erlaubt Ä Ö Ü).
void TestKeyboardLayout::test_umlauts_are_not_letters_here() {
    // Die `ö`-Taste sitzt an der US-Position von `;`; Godot kennt fuer sie
    // keine eigene KEY_*-Konstante, `unicode` traegt 246.
    assert_eq(KeyboardLayout::letter_from(_german(KEY_SEMICOLON, KEY_SEMICOLON, 246)), ""_s);
}

// --- command_keycode(): Buchstabenmenues ---

void TestKeyboardLayout::test_command_keycode_prefers_the_layout() {
    assert_eq(KeyboardLayout::command_keycode(_german(KEY_Y, KEY_Z, 122)), KEY_Z);
    assert_eq(KeyboardLayout::command_keycode(_physical_only(KEY_Z)), KEY_Z);
    assert_eq(KeyboardLayout::command_keycode(nullptr), KEY_NONE);
}

// --- Die Aufrufstellen fragen die gemeinsame Stelle ---

void TestKeyboardLayout::test_every_letter_reader_uses_the_shared_helper() {
    for (String path : array_of<String>(
             {"res://scripts/cities/city_controller.gd"_s, "res://scripts/magic_orders/magic_order_controller.gd"_s,
              "res://scripts/fire_castle/fire_castle_controller.gd"_s, "res://scripts/locations/druid_cottage_controller.gd"_s,
              "res://scripts/character/character_creation_controller.gd"_s})) {
        String source = FileAccess::get_file_as_string(path);
        assert_true(source.contains("KeyboardLayout.letter_from"_s), "%s liest Buchstaben noch selbst"_s % path);
        // Nur echter Code zaehlt -- die Kommentare nennen die alte Fassung
        // absichtlich, und die Ziffernlesung darf bei der Position bleiben
        // (die Zahlenreihe liegt auf beiden Layouts gleich).
        for (String line : source.replace("\r\n"_s, "\n"_s).split("\n"_s)) {
            String code = line.strip_edges();
            if (code.begins_with("#"_s)) {
                continue;
            }
            assert_true(
                !code.contains("physical_keycode >= KEY_A"_s),
                "%s wertet Buchstaben noch nach ihrer Position aus: %s"_s % array({path, code}));
        }
    }
}

// --- Satzzeichen und Sondertasten (Nachtrag zum Unicode-Vorrang) ---

void TestKeyboardLayout::test_a_shifted_slash_still_reaches_the_crypt_exit() {
    // `/` ist auf dem deutschen Layout Shift+7: `keycode` meldet KEY_7,
    // erst das erzeugte Zeichen trifft die Original-Taste (twnp Z. 5624).
    assert_eq(KeyboardLayout::command_keycode(_german(KEY_7, KEY_7, 47)), KEY_SLASH);
}

void TestKeyboardLayout::test_control_keys_keep_their_position() {
    // ENTER/ESCAPE/BACKSPACE liegen weit ausserhalb des ASCII-Bereichs,
    // tragen aber teils die Steuerzeichen 13/27/8 als `unicode`. Die duerfen
    // die Tastenkennung nicht ueberschreiben.
    for (TypedArray<Int> pair :
         array_of<TypedArray<Int>>({array_of<Int>({KEY_ENTER, 13}), array_of<Int>({KEY_ESCAPE, 27}), array_of<Int>({KEY_BACKSPACE, 8})})) {
        Ref<InputEventKey> event = _german(pair[0], pair[0], pair[1]);
        assert_eq(
            KeyboardLayout::command_keycode(event), pair[0],
            "Sondertaste %s wurde auf ihr Steuerzeichen verkuerzt"_s % OS::get_keycode_string(pair[0]));
    }
}

void TestKeyboardLayout::test_the_arrow_keys_keep_their_position() {
    // Pfeiltasten erzeugen kein Zeichen -- sie fallen auf die Position
    // zurueck und bleiben damit unveraendert.
    for (Int keycode : array_of<Int>({KEY_UP, KEY_DOWN, KEY_LEFT, KEY_RIGHT})) {
        assert_eq(KeyboardLayout::command_keycode(_german(keycode, keycode, 0)), keycode);
    }
}

void TestKeyboardLayout::test_space_survives_the_unicode_shortcut() {
    // KEY_SPACE ist 32 -- genau das Zeichen, das die Leertaste erzeugt.
    assert_eq(KeyboardLayout::command_keycode(_german(KEY_SPACE, KEY_SPACE, 32)), KEY_SPACE);
}

void TestKeyboardLayout::test_digits_survive_the_unicode_shortcut() {
    assert_eq(KeyboardLayout::command_keycode(_german(KEY_3, KEY_3, 51)), KEY_3);
}

static const ClassBinder<TestKeyboardLayout> binder_TestKeyboardLayout(
    "TestKeyboardLayout", "res://tests/test_keyboard_layout.gd", [](ClassInfo& c) {
        c.test("test_the_german_z_key_is_the_spell_key", &TestKeyboardLayout::test_the_german_z_key_is_the_spell_key);
        c.test("test_the_german_y_key_is_not_the_spell_key", &TestKeyboardLayout::test_the_german_y_key_is_not_the_spell_key);
        c.test("test_the_unshifted_letters_are_untouched", &TestKeyboardLayout::test_the_unshifted_letters_are_untouched);
        c.test("test_position_only_events_still_work", &TestKeyboardLayout::test_position_only_events_still_work);
        c.test("test_a_null_event_matches_nothing", &TestKeyboardLayout::test_a_null_event_matches_nothing);
        c.test("test_the_typed_character_wins", &TestKeyboardLayout::test_the_typed_character_wins);
        c.test(
            "test_uppercase_and_lowercase_both_arrive_as_uppercase",
            &TestKeyboardLayout::test_uppercase_and_lowercase_both_arrive_as_uppercase);
        c.test(
            "test_the_keycode_carries_when_no_character_is_produced",
            &TestKeyboardLayout::test_the_keycode_carries_when_no_character_is_produced);
        c.test(
            "test_position_only_events_still_yield_their_letter", &TestKeyboardLayout::test_position_only_events_still_yield_their_letter);
        c.test("test_non_letters_yield_nothing", &TestKeyboardLayout::test_non_letters_yield_nothing);
        c.test("test_umlauts_are_not_letters_here", &TestKeyboardLayout::test_umlauts_are_not_letters_here);
        c.test("test_command_keycode_prefers_the_layout", &TestKeyboardLayout::test_command_keycode_prefers_the_layout);
        c.test("test_every_letter_reader_uses_the_shared_helper", &TestKeyboardLayout::test_every_letter_reader_uses_the_shared_helper);
        c.test("test_a_shifted_slash_still_reaches_the_crypt_exit", &TestKeyboardLayout::test_a_shifted_slash_still_reaches_the_crypt_exit);
        c.test("test_control_keys_keep_their_position", &TestKeyboardLayout::test_control_keys_keep_their_position);
        c.test("test_the_arrow_keys_keep_their_position", &TestKeyboardLayout::test_the_arrow_keys_keep_their_position);
        c.test("test_space_survives_the_unicode_shortcut", &TestKeyboardLayout::test_space_survives_the_unicode_shortcut);
        c.test("test_digits_survive_the_unicode_shortcut", &TestKeyboardLayout::test_digits_survive_the_unicode_shortcut);
    });

}  // namespace ddd
