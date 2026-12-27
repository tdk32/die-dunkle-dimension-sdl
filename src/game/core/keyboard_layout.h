// Uebersetzt aus scripts/core/keyboard_layout.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Tastenauswertung nach dem **Zeichen auf der Taste**, nicht nach ihrer
// Position (Abweichung Nr. 264, Auftraggeberentscheidung 2026-09-06:
// "wir sollten auf deutsches Layout umstellen").
//
// `InputEventKey.physical_keycode` nennt die Position auf einer
// **US-QWERTY**-Tastatur. Auf dem deutschen Layout heisst das (im laufenden
// Port ueber `DisplayServer.keyboard_get_keycode_from_physical()` abgefragt):
//
//     physisch Z     -> logisch Y (89)
//     physisch Y     -> logisch Z (90)
//     physisch Minus -> logisch BracketLeft (91)   <- die ss-Taste
//     physisch Slash -> logisch Minus (45)         <- die Taste mit - und _
//
// Die 24 uebrigen Buchstaben liegen auf QWERTZ und QWERTY gleich; betroffen
// waren also die Zaubertaste `Z` (Original `twna` Z. 25/83 `IFU$="Z"`) und
// **jede Texteingabe**, die `char(physical_keycode)` bildete: wer `Z`
// tippte, bekam ein `Y` in den Namen.
//
// **Der Rueckfall auf die Position bleibt**, wenn ein Ereignis gar keinen
// logischen Keycode traegt. Die Prueflaeufe bauen ihre `InputEventKey`
// haeufig nur mit `physical_keycode` (siehe die Suiten unter `tests/`), und
// die sollen unveraendert messen, was sie vorher gemessen haben.
class KeyboardLayout : public RefCounted {
    DDD_CLASS(KeyboardLayout, RefCounted)
public:
    static bool matches(Ref<InputEventKey> key_event, Int expected);
    static String letter_from(Ref<InputEventKey> key_event);
    static Int command_keycode(Ref<InputEventKey> key_event);
};

}  // namespace ddd
