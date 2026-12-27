#include "game/dialogue/location_dialogue_renderer.h"

#include "game/dialogue/location_dialogue_step.h"
#include "game/ui/c64_palette.h"
#include "game/ui/ingame_screen.h"

namespace ddd {

LocationDialogueRenderer::LocationDialogueRenderer() {
    text_input_length = LocationDialogueStep::TEXT_INPUT_DEFAULT_LENGTH;
}

const String& LocationDialogueRenderer::TEXT_INPUT_MARK() {
    static const String value =
        "%s%s%s"_s % array_of<String>({IngameScreen::MOVEMENT_CURSOR, IngameScreen::MOVEMENT_CURSOR, IngameScreen::MOVEMENT_CURSOR});
    return value;
}

// Arbeitet `steps` von vorn ab und entfernt dabei die dargestellten
// Schritte. Der Rest bleibt fuer den naechsten Aufruf liegen.
Int LocationDialogueRenderer::render(Ref<IngameScreen> screen, TypedArray<Ref<LocationDialogueStep>> steps) {
    Int resumed_from = _previous_pause;
    // **Ein Aufruf OHNE Schritte stellt nichts dar** -- er darf den
    // Wartezustand nicht vergessen (Abweichung Nr. 299, am Geraet gemessen).
    //
    // Jeder Controller ruft `render()` bei JEDEM Buchstaben der
    // Vierzeicheneingabe: `handle_letter()` liefert fuer die ersten drei
    // Buchstaben eine leere Schrittfolge, und die lief bis 2026-09-12
    // trotzdem hier durch und schrieb `Pause.NONE` in `_previous_pause`.
    // Beim vierten Buchstaben wusste der Renderer deshalb nicht mehr, dass
    // auf ein Schluesselwort gewartet wurde -- `follows_keyword_input` war
    // immer falsch, und damit war Nr. 294 in JEDEM Stadtgespraech
    // wirkungslos: die Wortergaenzung lief im Originaltempo (vier
    // Millisekunden) und ohne die Pause dahinter.
    bool nothing_to_render = steps.is_empty();
    Int result = _render_pending(screen, steps, resumed_from);
    if (!nothing_to_render) {
        _previous_pause = result;
    }
    return result;
}

Int LocationDialogueRenderer::_render_pending(Ref<IngameScreen> screen, TypedArray<Ref<LocationDialogueStep>> steps, Int resumed_from) {
    pause = Pause::NONE;
    allowed_keys = ""_s;
    if (screen == nullptr) {
        steps.clear();
        return pause;
    }
    // `POKE2023,32` aus Z. 4405/4505: die Marke verschwindet, sobald es
    // weitergeht.
    screen->clear_corner_wait_marker();
    while (!steps.is_empty()) {
        Ref<LocationDialogueStep> step = steps.pop_front();
        // Nur der ALLERERSTE Schritt nach der Eingabe kann die Ergaenzung
        // sein; alles danach ist Antworttext oder ein neuer Wartepunkt.
        bool follows_keyword_input = resumed_from == Pause::KEYWORD;
        resumed_from = Pause::NONE;
        switch (step->kind) {
            case LocationDialogueStep::Kind::LINE: {
                screen->append_message_line(step->text, color_for_step(step), step->emphasis_length);
                break;
            }
            case LocationDialogueStep::Kind::APPEND: {
                // `{9D}` am Anfang einer Wortergaenzung ueberschreibt bereits
                // Gedrucktes (Z. 2810 `PRINT"{9D}ÜLER"` -> SCHU wird SCHÜLER).
                if (step->backspace_count > 0) {
                    screen->backspace_message_line(step->backspace_count);
                }
                // Die Rolle faerbt NUR den angehaengten Teil -- der bereits
                // stehende Praefix behaelt seine Farbe. Das Original
                // schaltet mitten in der Zeile um (Schaedelfeste Z. 2000
                // `PRINT"BENUTZE {9E}- WAS?"`, Abweichung Nr. 183); die
                // Vorgabe `Role.INPUT` bleibt weiss wie bisher.
                //
                // `twng` Z. 1120 der G64 (`PRINT"{11}{13}"`) druckt an der
                // Cursorstelle GAR NICHTS -- dort bleibt der Eingabecursor
                // stehen, statt von einem Leerzeichen geloescht zu werden
                // (Abweichung Nr. 214.8.2, in VICE gemessen).
                if (step->keeps_cursor) {
                    screen->keep_inline_cursor(color_for_step(step));
                } else {
                    // Abweichung Nr. 293: die Wortergaenzung ist eine
                    // AUSGABE, kein Tastenecho -- sie baut sich zeichenweise
                    // auf wie jedes andere `PRINT` des Originals, und der
                    // Antworttext dahinter wartet, bis sie steht.
                    //
                    // Abweichung Nr. 294: die Ergaenzung einer
                    // Vierzeicheneingabe baut sich SICHTBAR auf (30 ms je
                    // Zeichen), und dahinter haelt das Fenster kurz an,
                    // bevor der Antworttext folgt. Im Originaltempo kosten
                    // acht Zeichen 4 ms -- `_process()` gibt sie ALLE im
                    // selben Frame frei, und dann trennt auch die Pause
                    // nichts, weil man das Wort nie wachsen sieht (zweiter
                    // Teil, am Geraet gemeldet). Ein Tastenecho (J/N,
                    // Richtung) folgt auf `Pause.SINGLE_KEY` und bekommt
                    // beides nicht.
                    screen->append_movement_result(step->text, color_for_step(step), true, follows_keyword_input);
                }
                break;
            }
            case LocationDialogueStep::Kind::MASK: {
                screen->show_input_mask(step->text, step->filled_columns, step->cursor_column, color_for_step(step), step->opens_line);
                break;
            }
            case LocationDialogueStep::Kind::BLANK: {
                screen->push_blank_line();
                break;
            }
            case LocationDialogueStep::Kind::NPC_TURN: {
                if (npc_turn_handler.is_valid()) {
                    npc_turn_handler.call();
                }
                break;
            }
            case LocationDialogueStep::Kind::EFFECT: {
                if (effect_handler.is_valid()) {
                    // Gibt der Handler `true` zurueck, hat er die Ausgabe
                    // uebernommen: der Renderer haelt hier an, und der
                    // Aufrufer setzt fort, sobald der Effekt durch ist.
                    // Handler ohne Rueckgabewert liefern `null` und laufen
                    // unveraendert weiter.
                    if (effect_handler.call(step->text) == true) {
                        pause = Pause::EXTERNAL;
                        return pause;
                    }
                }
                break;
            }
            case LocationDialogueStep::Kind::PICTURE: {
                if (picture_handler.is_valid()) {
                    picture_handler.call(step->text);
                }
                break;
            }
            case LocationDialogueStep::Kind::SCREEN_COLOR: {
                // `twnq` Z. 5030-5050: die Farbe steht im Original zwischen
                // zwei Warteschleifen und traegt weder Text noch Klang.
                if (screen_color_handler.is_valid()) {
                    screen_color_handler.call(step->text);
                }
                break;
            }
            case LocationDialogueStep::Kind::WAIT: {
                // Zwei verschiedene Wartepunkte des Originals: `GOSUB960`
                // faengt eine eingerueckte Zeile an, `twnj` Z. 4405/4505
                // setzt nur die Marke in die rechte untere Ecke.
                if (step->wait_in_corner) {
                    screen->show_corner_wait_marker();
                } else {
                    screen->show_input_prompt(PAGE_WAIT_INDENT);
                }
                pause = Pause::PAGE_KEY;
                return pause;
            }
            case LocationDialogueStep::Kind::ASK: {
                // `GOSUB970`: ein Leerzeichen hinter der Frage, dahinter der
                // weisse Cursor -- die Fragezeile behaelt ihre Farbe.
                //
                // Steht der Cursor im Original INLINE im PRINT-Literal
                // (Abweichung Nr. 244), traegt die Zeile ihr Leerzeichen
                // schon: dann nur den Cursor setzen.
                if (!step->digit_placeholder.is_empty()) {
                    // Nr. 253: hier steht keine Cursorzelle, sondern die blaue
                    // Ziffernschablone, ueber die getippt wird.
                    screen->begin_digit_placeholder(step->digit_placeholder);
                } else {
                    screen->begin_inline_input(IngameScreen::DEFAULT_MESSAGE_COLOR, !step->cursor_inline);
                }
                allowed_keys = step->allowed_keys();
                pause = Pause::SINGLE_KEY;
                return pause;
            }
            case LocationDialogueStep::Kind::PROMPT: {
                String prompt = !step->text.is_empty() ? step->text : DEFAULT_KEYWORD_PROMPT;
                screen->append_message_line(prompt, IngameScreen::PROMPT_COLOR());
                screen->show_idle_cursor();
                pause = Pause::KEYWORD;
                return pause;
            }
            case LocationDialogueStep::Kind::TEXT_INPUT: {
                // Z. 2200/2210 (Abweichung Nr. 291). Bis zum 2026-09-09 hatte
                // dieser Schritt als EINZIGER keinen Zweig hier: er fiel
                // durch die Schleife, `pause` blieb `NONE`, und vom
                // Bildschirm bekam der Spieler weder die Leerzeile noch die
                // drei gelben Marken noch den Cursor zu sehen -- die Eingabe
                // begann unsichtbar auf der Zeile der letzten Frage.
                //
                // `SYS5681:SYS5681` sind zwei Zeilenvorschuebe: eine
                // Leerzeile bleibt stehen, die zweite ist die Schreibzeile.
                screen->push_blank_line();
                screen->show_input_prompt(TEXT_INPUT_MARK(), C64Palette::petscii(TEXT_INPUT_MARK_COLOR_CODE));
                text_input_length = step->text_input_length();
                pause = Pause::TEXT_INPUT;
                return pause;
            }
            case LocationDialogueStep::Kind::CURSOR: {
                // Z. 2010 `PRINT"{C7}{9D}";` -- nur der Cursor auf einer
                // frischen Zeile. `show_input_prompt("")` schiebt genau die
                // Zeile nach und laesst sie eingabebereit stehen.
                screen->show_input_prompt(""_s);
                pause = Pause::KEYWORD;
                return pause;
            }
            case LocationDialogueStep::Kind::DELAY: {
                // Nur anhalten, wenn wirklich eine Dauer dransteht -- eine
                // Pause von null Sekunden ist keine.
                delay_seconds = step->delay_seconds();
                if (step->text == LocationDialogueStep::UNTIL_LOOP_ENDS && sound_loop_seconds.is_valid()) {
                    delay_seconds = to_float(sound_loop_seconds.call());
                }
                if (delay_seconds <= 0.0) {
                    continue;
                }
                pause = Pause::DELAY;
                return pause;
            }
            case LocationDialogueStep::Kind::END: {
                pause = Pause::ENDED;
                return pause;
            }
        }
    }
    return pause;
}

// Die Farbe eines Schritts. **Das Steuerbyte der Originalzeile schlaegt die
// Rolle** (Abweichung Nr. 283): wo ein Schritt sein `color_index` traegt,
// gilt es -- die Rolle ist der Rueckfall fuer alles, was noch nicht gegen
// die `.prg` gelesen ist.
//
// Warum in dieser Reihenfolge: die Rollenfarben sind an den Staedten
// gemessen und dort richtig; die Sonderorte fahren mehr Farben, als es
// Rollen gibt, und binden sie an den **Abschnitt** statt an den Sprecher.
// Ein umgestellter Ort traegt seine Bytes, ein noch nicht umgestellter
// bleibt unveraendert -- kein Bruch in der Mitte.
Color LocationDialogueRenderer::color_for_step(Ref<LocationDialogueStep> step) {
    if (step == nullptr) {
        return IngameScreen::DEFAULT_MESSAGE_COLOR;
    }
    if (step->color_index >= 0) {
        return C64Palette::color(step->color_index);
    }
    return color_for_role(step->role);
}

// Original-Farbsteuerbytes: `{9F}` cyan, `{9E}` gelb, `{99}` hellgruen,
// `{96}` hellrot. Farbwerte per Live-VICE-Pixelabtastung, siehe IngameScreen.
Color LocationDialogueRenderer::color_for_role(Int role) {
    switch (role) {
        case LocationDialogueStep::Role::GREETING: {
            return IngameScreen::CYAN_MESSAGE_COLOR();
        }
        case LocationDialogueStep::Role::HEADER:
        case LocationDialogueStep::Role::NARRATOR: {
            return IngameScreen::PROMPT_COLOR();
        }
        case LocationDialogueStep::Role::SPEECH: {
            return IngameScreen::LIGHT_GREEN_MESSAGE_COLOR();
        }
        case LocationDialogueStep::Role::ALERT: {
            return IngameScreen::BLOCKED_MESSAGE_COLOR();
        }
    }
    return IngameScreen::DEFAULT_MESSAGE_COLOR;
}

// Buchstabe einer gedrueckten Taste, sofern sie zugelassen ist -- sonst "".
String LocationDialogueRenderer::accepted_letter(Int keycode) {
    if (keycode < KEY_A || keycode > KEY_Z) {
        return ""_s;
    }
    String letter = chr(keycode);
    return allowed_keys.contains(letter) ? letter : ""_s;
}

const TypedArray<Int>& LocationDialogueRenderer::NON_TYPING_KEYCODES() {
    static const TypedArray<Int> value = array_of<Int>({KEY_SHIFT, KEY_CTRL, KEY_ALT, KEY_META, KEY_CAPSLOCK, KEY_NUMLOCK, KEY_SCROLLLOCK});
    return value;
}

bool LocationDialogueRenderer::is_typed_key(Int keycode) {
    return !NON_TYPING_KEYCODES().has(keycode);
}

static const ClassBinder<LocationDialogueRenderer> binder_LocationDialogueRenderer(
    "LocationDialogueRenderer", "res://scripts/dialogue/location_dialogue_renderer.gd",
    [](ClassInfo& c) { c.field("_previous_pause", &LocationDialogueRenderer::_previous_pause); });

}  // namespace ddd
