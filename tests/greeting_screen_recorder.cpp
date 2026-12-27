// Uebersetzt aus tests/greeting_screen_recorder.gd
#include "tests/suite.h"

#include "game/ui/ingame_screen.h"

namespace ddd {

// Ein IngameScreen, der die REIHENFOLGE seiner Textfensteraufrufe mitschreibt
// und sie sonst unveraendert ausfuehrt.
//
// Warum das noetig ist: das Textfenster ist zwoelf Zeilen hoch
// (`MESSAGE_LOG_LINE_COUNT`), genau wie im Original. Eine vollstaendige
// Anrede mit Sprecherkopf und Selbstvorstellung ist laenger als das --
// die Richtungszeile ("` - RICHT.? NORD`") scrollt dabei oben heraus, und
// ein Pruefmass, das ihren Abstand zur Anrede am Fensterinhalt misst,
// kann sie danach gar nicht mehr sehen. Die Aufrufreihenfolge bleibt
// dagegen vollstaendig.
//
// Das entspricht dem Original genauer als der Fensterinhalt: dort ist die
// Leerzeile ebenfalls kein Zeicheninhalt, sondern der ZWEITE `SYS5681`
// zwischen Z. 260 und Z. 280 (Abweichung Nr. 267).
//
// Benutzt von tests/test_location_greeting_blank_line.gd. Das Skript wird
// der Szeneninstanz VOR `add_child()` untergeschoben, damit `_ready()`
// bereits damit laeuft.
class GreetingScreenRecorder : public IngameScreen {
    DDD_CLASS(GreetingScreenRecorder, IngameScreen)
public:
    // Ein Eintrag je Aufruf, in Aufrufreihenfolge:
    //   "append:<text>"  -- an die laufende Zeile angehaengt (Z. 254-257)
    //   "blank"          -- eine Leerzeile geschoben (ein `SYS5681` zuviel)
    //   "line:<text>"    -- eine neue Zeile begonnen
    //   "prompt:<text>"  -- eine Eingabeaufforderung als neue Zeile
    //   "cursor"         -- der Zugkopf-Cursor (Z. 105)
    TypedArray<String> calls;

    void reset_calls();
    Int index_of_call(String prefix, Int from = 0);
    void append_movement_result(
        String text, Color color = DEFAULT_MESSAGE_COLOR, bool reveal = false, bool is_word_completion = false) override;
    void push_blank_line() override;
    void append_message_line(String text, Color color = DEFAULT_MESSAGE_COLOR, Int emphasis_length = 0) override;
    void show_input_prompt(String text, Color color = DEFAULT_MESSAGE_COLOR) override;
    void show_idle_cursor() override;
};

void GreetingScreenRecorder::reset_calls() {
    calls.clear();
}

// Erster Eintrag ab `from`, der mit `prefix` beginnt -- sonst -1.
Int GreetingScreenRecorder::index_of_call(String prefix, Int from) {
    for (Int index = maxi(0, from), index_end = calls.size(); index < index_end; ++index) {
        if (calls[index].begins_with(prefix)) {
            return index;
        }
    }
    return -1;
}

// Die Signatur muss der des Elternteils **vollstaendig** entsprechen, sonst
// laedt dieses Skript gar nicht -- und ohne es findet der Ortscontroller
// seinen IngameScreen nicht. `reveal`/`is_word_completion` kamen mit
// Nr. 294 (87. Sitzung) dazu; dass die Suite trotzdem gruen blieb, lag an
// einem Editor, der `ingame_screen.gd` seit dem 2026-09-06 nicht mehr neu
// geparst hatte.
void GreetingScreenRecorder::append_movement_result(String text, Color color, bool reveal, bool is_word_completion) {
    calls.append("append:%s"_s % text);
    IngameScreen::append_movement_result(text, color, reveal, is_word_completion);
}

void GreetingScreenRecorder::push_blank_line() {
    calls.append("blank"_s);
    IngameScreen::push_blank_line();
}

void GreetingScreenRecorder::append_message_line(String text, Color color, Int emphasis_length) {
    calls.append("line:%s"_s % text);
    IngameScreen::append_message_line(text, color, emphasis_length);
}

void GreetingScreenRecorder::show_input_prompt(String text, Color color) {
    calls.append("prompt:%s"_s % text);
    IngameScreen::show_input_prompt(text, color);
}

void GreetingScreenRecorder::show_idle_cursor() {
    calls.append("cursor"_s);
    IngameScreen::show_idle_cursor();
}

static const ClassBinder<GreetingScreenRecorder> binder_GreetingScreenRecorder(
    "GreetingScreenRecorder", "res://tests/greeting_screen_recorder.gd", [](ClassInfo& c) {
        c.field("calls", &GreetingScreenRecorder::calls);
        c.method("reset_calls", &GreetingScreenRecorder::reset_calls);
        c.method("index_of_call", &GreetingScreenRecorder::index_of_call, [] { return array({0}); });
        c.method("append_movement_result", &GreetingScreenRecorder::append_movement_result, [] {
            return array({IngameScreen::DEFAULT_MESSAGE_COLOR, false, false});
        });
        c.method("append_message_line", &GreetingScreenRecorder::append_message_line, [] {
            return array({IngameScreen::DEFAULT_MESSAGE_COLOR, 0});
        });
        c.method("show_idle_cursor", &GreetingScreenRecorder::show_idle_cursor);
    });

}  // namespace ddd
