// Uebersetzt aus scripts/core/display_mode_toggle.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Schaltet zwischen Fenster und Vollbild um -- F11 oder Alt+Return, in
// jeder Szene. Eine reine Port-Funktion, das Original kennt kein Fenster.
//
// Vollbild ist `WINDOW_MODE_FULLSCREEN`, also randlos in der Aufloesung des
// Windows-Desktops (kein Moduswechsel des Bildschirms). Das Bild selbst
// bleibt 320x200 und wird ueber `display/window/stretch` vergroessert --
// in ganzzahligen Schritten (`scale_mode = integer`), damit jeder
// C64-Bildpunkt gleich breit bleibt; der Rest des Schirms wird schwarz.
//
// Die Taste wird in `_input()` verbraucht, BEVOR ein Spielcontroller sie in
// `_unhandled_input()` sieht: Alt+Return darf nicht als RETURN ankommen.
class DisplayModeToggle : public Node {
    DDD_CLASS(DisplayModeToggle, Node)
public:
    static constexpr Int TOGGLE_KEY = KEY_F11;

    void _input(Ref<InputEvent> event) override;
    static bool is_toggle_event(Ref<InputEvent> event);
    static Int next_mode(Int current);
    void toggle();
};

}  // namespace ddd
