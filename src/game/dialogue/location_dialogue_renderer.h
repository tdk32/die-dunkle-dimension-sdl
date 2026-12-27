// Uebersetzt aus scripts/dialogue/location_dialogue_renderer.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class IngameScreen;
class LocationDialogueStep;

// Stellt eine Folge von LocationDialogueStep im 16 Zeichen breiten
// Textfenster (IngameScreen) dar -- bis ein Schritt auf eine Eingabe wartet
// oder das Gespraech endet, genau wie die Original-BASIC-Zeilen zwischen
// zwei `GET`-Schleifen am Stueck ausgegeben werden.
//
// Gemeinsam fuer alle Ortscontroller, damit die Abbildung Schritt -> Farbe
// und Schritt -> Wartezustand nur an einer Stelle steht. Der Controller
// behaelt seinen eigenen `InputMode`-Enum: `render()` liefert nur, WORAUF
// gewartet wird; das Umschalten bleibt beim Aufrufer.
class LocationDialogueRenderer : public RefCounted {
    DDD_CLASS(LocationDialogueRenderer, RefCounted)
public:
    // Worauf nach dem Rendern gewartet wird.
    // `NONE`      -- alle Schritte abgearbeitet, ohne Wartepunkt (sollte nur bei
    //                leerer Eingabe vorkommen).
    // `PAGE_KEY`  -- `GOSUB960`: beliebige Taste.
    // `SINGLE_KEY`-- `GOSUB970`/`GOSUB980`: eine der Tasten aus `allowed_keys`.
    // `KEYWORD`   -- `GOSUB900`: Schluesselworteingabe.
    // `ENDED`     -- `GOTO100`: zurueck in die Bewegungsschleife.
    // `TEXT_INPUT`-- freie Texteingabe (Schaedelfeste Z. 2200-2260).
    // `DELAY`     -- eine gemessene Warteschleife: der Aufrufer wartet
    //                `delay_seconds` ab und rendert danach weiter, ohne dass
    //                der Spieler etwas tun muss.
    //
    // ACHTUNG: neue Werte gehoeren ans ENDE, siehe LocationDialogueStep.
    // ACHTUNG: neue Werte gehoeren ans ENDE -- ein Wert in der Mitte verschiebt
    // alle folgenden.
    //
    // `EXTERNAL` heisst: ein Effekt hat die Ausgabe UEBERNOMMEN. Der Renderer
    // haelt an, und der Aufrufer faehrt weiter, sobald er fertig ist. Einzige
    // Stelle: der Sturz ins Nichts der Schaedelfeste (`twnq` Z. 5220-5232),
    // der als eigener Zustand laeuft, weil Z. 5222 wirbelt, BIS eine Taste
    // kommt -- eine Schrittfolge kann keine unbestimmte Schrittzahl haben
    // (Abweichung Nr. 248).
    struct Pause {
        static constexpr Int NONE = 0;
        static constexpr Int PAGE_KEY = 1;
        static constexpr Int SINGLE_KEY = 2;
        static constexpr Int KEYWORD = 3;
        static constexpr Int ENDED = 4;
        static constexpr Int TEXT_INPUT = 5;
        static constexpr Int DELAY = 6;
        static constexpr Int EXTERNAL = 7;
    };
    // Wartezeile eines Seitenumbruchs (`GOSUB960`:
    // `PRINTSPC(15)"{05}{C7}{9D}{99}"`) -- eine leere Zeile, deren blinkender
    // Cursor ganz rechts im Textfenster steht.
    inline static const String PAGE_WAIT_INDENT = "               "_s;
    // Standardaufforderung von `GOSUB900`.
    inline static const String DEFAULT_KEYWORD_PROMPT = "DEIN BEGEHR?"_s;
    // Abweichung Nr. 291 -- die Schablone der freien Texteingabe.
    //
    //   2200 A$="":K=0:SYS5681:SYS5681:PRINT"{9E}@@@{05}";
    //   2210 PRINT"{C7}{9D}";
    //
    // `@` ist **Bildschirmcode 0**, und Zeichen 0 des Ortszeichensatzes ist das
    // Eingabedreieck (dasselbe wie in `twna` Z. 105 `PRINT"{05}@{C7}{9D}";`,
    // siehe IngameScreen.MOVEMENT_CURSOR). Es sind also **drei** Dreiecke, in
    // Gelb, und erst `{05}` schaltet fuer den Cursor auf Weiss, den Z. 2210
    // setzt. Die getippten Zeichen wachsen dahinter (Z. 2250 `PRINTU$;`), die
    // drei Marken bleiben stehen.
    static const String& TEXT_INPUT_MARK();
    // `{9E}` -- die Marke ist gelb, die Eingabe dahinter weiss.
    static constexpr Int TEXT_INPUT_MARK_COLOR_CODE = 0x9E;
    // Tasten, die im Original gar nicht im Tastaturpuffer landen und deshalb
    // kein `GETU$` beenden. Alles andere tut es: `GETU$:IFU$=""GOTO...` prueft
    // nur auf einen LEEREN Puffer, nicht auf einen Buchstaben -- eine Ziffer,
    // RETURN oder DEL beenden die Warteschleife genauso wie ein `A`. Wer eine
    // solche Abfrage nachbaut, darf deshalb nicht schon an der Tastenpruefung
    // filtern, sondern muss die Taste bis zur Bereichspruefung durchreichen
    // (Z. 2003/2024/2043/2055/2107 der Staedte).
    static const TypedArray<Int>& NON_TYPING_KEYCODES();

    // Worauf zuletzt gewartet wurde.
    Int pause = Pause::NONE;
    // Die zugelassenen Tasten, wenn `pause == Pause.SINGLE_KEY`.
    String allowed_keys;
    // Die maximale Zeichenzahl, wenn `pause == Pause.TEXT_INPUT`.
    Int text_input_length = 0;
    // Die abzuwartende Dauer in Sekunden, wenn `pause == Pause.DELAY`.
    double delay_seconds = 0.0;
    // Wird fuer `Kind.NPC_TURN` aufgerufen (ein NPC-Zyklus des Ortes).
    Callable npc_turn_handler;
    // Wird fuer `Kind.EFFECT` mit der Effekt-ID aufgerufen.
    Callable effect_handler;
    // Liefert die Restdauer der laufenden Klangschleife fuer einen Schritt aus
    // `LocationDialogueStep.wait_for_sound_loop()`.
    Callable sound_loop_seconds;
    // Wird fuer `Kind.PICTURE` mit der Bild-ID aufgerufen.
    Callable picture_handler;
    // Wird mit dem Text eines `SCREEN_COLOR`-Schritts gerufen
    // (`"<ziel>:<c64index>"`). Wie `effect_handler` und `picture_handler` weiss
    // der Renderer nicht, was ein Ziel bedeutet -- das ist Ortswissen
    // (Abweichung Nr. 240.7).
    Callable screen_color_handler;
    // Worauf der VORIGE Aufruf zuletzt gewartet hat. Der Renderer lebt beim
    // Controller und ueberdauert die Eingabe -- damit weiss er beim naechsten
    // Aufruf, ob der erste Schritt die Antwort auf eine Vierzeicheneingabe ist
    // (Nr. 294). Das ist der einzige Weg, eine **Wortergaenzung** von einem
    // **Tastenecho** zu unterscheiden: beide sind `Kind.APPEND`, und kein Feld
    // am Schritt sagt, welches von beidem gemeint war -- der Unterschied steckt
    // allein darin, worauf gewartet wurde (`Pause.KEYWORD` gegen
    // `Pause.SINGLE_KEY`).
    Int _previous_pause = Pause::NONE;

    LocationDialogueRenderer();
    Int render(Ref<IngameScreen> screen, TypedArray<Ref<LocationDialogueStep>> steps);
    Int _render_pending(Ref<IngameScreen> screen, TypedArray<Ref<LocationDialogueStep>> steps, Int resumed_from);
    static Color color_for_step(Ref<LocationDialogueStep> step);
    static Color color_for_role(Int role);
    String accepted_letter(Int keycode);
    static bool is_typed_key(Int keycode);
};

}  // namespace ddd
