#include "game/core/keyboard_layout.h"

namespace ddd {

// Trifft `key_event` die Befehlstaste `expected`?
//
// Fuer Buchstabenbefehle (`A` Attacke, `Z` Zauber, `W` Waffe, ...): es zaehlt
// der Buchstabe, den der Spieler auf seiner Tastatur sieht.
bool KeyboardLayout::matches(Ref<InputEventKey> key_event, Int expected) {
    if (key_event == nullptr) {
        return false;
    }
    if (key_event->keycode != KEY_NONE) {
        return key_event->keycode == expected;
    }
    return key_event->physical_keycode == expected;
}

// Der getippte Grossbuchstabe (`"A"`..`"Z"`) oder `""`.
//
// Reihenfolge: das tatsaechlich erzeugte Zeichen, dann der logische
// Keycode, dann die physische Position als Rueckfall.
String KeyboardLayout::letter_from(Ref<InputEventKey> key_event) {
    if (key_event == nullptr) {
        return ""_s;
    }
    if (key_event->unicode > 0) {
        String typed = chr(key_event->unicode).to_upper();
        if (typed >= "A"_s && typed <= "Z"_s) {
            return typed;
        }
    }
    if (key_event->keycode >= KEY_A && key_event->keycode <= KEY_Z) {
        return chr(key_event->keycode);
    }
    if (key_event->physical_keycode >= KEY_A && key_event->physical_keycode <= KEY_Z) {
        return chr(key_event->physical_keycode);
    }
    return ""_s;
}

// Die Befehlstaste dieses Ereignisses, auf ihre `KEY_*`-Kennung gebracht --
// fuer die `match`-Bloecke, die ihre Tastenverteilung behalten sollen
// (Dungeon, Drachenlager), und fuer die Buchstabenmenues der Gespraeche.
//
// **Das erzeugte Zeichen hat Vorrang**, denn fuer den ASCII-Bereich sind die
// `KEY_*`-Konstanten mit ihren Zeichencodes identisch (`KEY_A` = 65,
// `KEY_SLASH` = 47). Damit trifft auch ein Satzzeichen, das auf dem
// deutschen Layout hinter der Umschalttaste liegt: `/` ist dort Shift+7 und
// meldet `keycode = KEY_7`, `unicode = 47` -- die Original-Taste `/` (Z. 5624
// der Gruftschleife) waere ueber den Keycode also nicht erreichbar.
//
// Danach der logische Keycode, zuletzt die Position (fuer Ereignisse der
// Prueflaeufe, die nur `physical_keycode` setzen).
Int KeyboardLayout::command_keycode(Ref<InputEventKey> key_event) {
    if (key_event == nullptr) {
        return KEY_NONE;
    }
    // Nur **druckbare** Zeichen: `KEY_ENTER`, `KEY_ESCAPE` und
    // `KEY_BACKSPACE` liegen weit ausserhalb des ASCII-Bereichs (4194309 …),
    // tragen aber teils die Steuerzeichen 13/27/8 als `unicode` -- die
    // duerfen die Position nicht ueberschreiben.
    if (key_event->unicode >= 32 && key_event->unicode < 128) {
        String typed = chr(key_event->unicode).to_upper();
        return typed.unicode_at(0);
    }
    if (key_event->keycode != KEY_NONE) {
        return key_event->keycode;
    }
    return key_event->physical_keycode;
}

static const ClassBinder<KeyboardLayout> binder_KeyboardLayout("KeyboardLayout", "res://scripts/core/keyboard_layout.gd", [](ClassInfo&) {

});

}  // namespace ddd
