// Uebersetzt aus tests/test_word_completion_is_revealed.gd
#include "tests/suite.h"

#include "game/dialogue/location_dialogue_renderer.h"
#include "game/dialogue/location_dialogue_step.h"
#include "game/ui/ingame_screen.h"

namespace ddd {

// Abweichung Nr. 293 — **die Wortergänzung ist eine Ausgabe, kein
// Tastenecho.**
//
// Am Gerät gemeldet (2026-09-09): *„was mir auch noch zu schnell war, ist
// die anzeige des texts bzw. die vervollständigung meiner eingabe der 4
// zeichen. ich finde da sollte zwischen anzeige des vollen texts eine kurze
// pause sein."*
//
// Das Meldungsfenster trägt zwei verschiedene Dinge in dieselbe Zeile:
//
// ```
// 930  PRINTU$"{C7}{9D}";     das Echo einer Taste -- EIN Zeichen
// 2810 PRINT"{9D}ÜLER{13}"    die Wortergänzung: SCHU wird SCHÜLER
// ```
//
// Im Original gehen **beide** durch CHROUT und erscheinen zeichenweise
// (siehe `OriginalTiming.TEXT_OUTPUT_SECONDS_PER_CHARACTER`, am Original
// gemessen). Beim Echo fällt das nicht auf — es ist ein Zeichen. Bei der
// Ergänzung schon: `WAFF` wird zu `WAFFENSCHMIED`, und im Port stand das
// Wort schlagartig da.
//
// **Und daran hängt die Pause**, die in der Meldung gemeint ist: die
// Aufbauwarteschlange ist seriell. Solange die Ergänzung ihre Zeichen noch
// abarbeitet, wartet der Antworttext dahinter — ganz von selbst.
class TestWordCompletionIsRevealed : public McpTestSuite {
    DDD_CLASS(TestWordCompletionIsRevealed, McpTestSuite)
public:
    String suite_name() override;
    Ref<IngameScreen> _load_screen();
    void test_an_appended_completion_is_revealed_character_by_character();
    void test_without_the_flag_nothing_is_hidden();
    void test_the_answer_waits_for_the_completion();
    void test_the_dialogue_renderer_reveals_the_completion();
    void test_an_empty_append_costs_nothing();
};

String TestWordCompletionIsRevealed::suite_name() {
    return "word_completion_is_revealed"_s;
}

Ref<IngameScreen> TestWordCompletionIsRevealed::_load_screen() {
    Ref<PackedScene> packed = cast<PackedScene>(load("res://scenes/ui/ingame_screen.tscn"_s));
    assert_true(packed != nullptr, "ingame_screen.tscn konnte nicht geladen werden"_s);
    if (packed == nullptr) {
        return nullptr;
    }
    Ref<IngameScreen> screen = cast<IngameScreen>(packed->instantiate());
    cast<SceneTree>(Engine::get_main_loop())->root->add_child(screen);
    if (!screen->is_node_ready()) {
        screen->propagate_notification(Node::NOTIFICATION_READY);
    }
    return screen;
}

// Der Kern: mit `reveal` versteckt das Fenster den angehängten Teil, bis er
// seine gemessene Zeit bekommen hat.
void TestWordCompletionIsRevealed::test_an_appended_completion_is_revealed_character_by_character() {
    Ref<IngameScreen> screen = _load_screen();
    if (screen == nullptr) {
        return;
    }
    screen->show_input_prompt(""_s);
    screen->set_input_line("WAFF"_s);
    assert_eq(screen->get_hidden_character_count(), 0, "das Getippte steht sofort"_s);
    screen->append_movement_result("ENSCHMIED"_s, IngameScreen::DEFAULT_MESSAGE_COLOR, true);
    assert_eq(screen->get_hidden_character_count(), "ENSCHMIED"_s.length(), "die Ergaenzung baut sich zeichenweise auf"_s);
    assert_true(screen->is_text_revealing());
    assert_eq(
        screen->_message_lines[screen->_message_lines.size() - 1], "WAFFENSCHMIED"_s,
        "im Puffer steht das ganze Wort -- versteckt wird nur die Anzeige"_s);
    screen->queue_free();
}

// Ohne den Schalter bleibt alles wie bisher — das Tastenecho erscheint
// sofort.
void TestWordCompletionIsRevealed::test_without_the_flag_nothing_is_hidden() {
    Ref<IngameScreen> screen = _load_screen();
    if (screen == nullptr) {
        return;
    }
    screen->show_input_prompt(""_s);
    screen->append_movement_result("X"_s);
    assert_eq(screen->get_hidden_character_count(), 0, "ein Tastenecho ist kein Aufbau"_s);
    screen->queue_free();
}

// Und daran hängt die Pause: der Antworttext wartet, bis die Ergänzung
// steht. Die Warteschlange ist seriell.
void TestWordCompletionIsRevealed::test_the_answer_waits_for_the_completion() {
    Ref<IngameScreen> screen = _load_screen();
    if (screen == nullptr) {
        return;
    }
    screen->show_input_prompt(""_s);
    screen->set_input_line("WAFF"_s);
    screen->append_movement_result("ENSCHMIED"_s, IngameScreen::DEFAULT_MESSAGE_COLOR, true);
    Int after_completion = screen->get_hidden_character_count();
    screen->append_new_lines(array_of<String>({"ICH BIETE AN:"_s}));
    assert_true(
        screen->get_hidden_character_count() > after_completion, "der Antworttext reiht sich HINTER die Ergaenzung ein, nicht davor"_s);
    screen->queue_free();
}

// Der Dialogrenderer muss den Schalter auch benutzen — sonst bliebe der Bau
// im Fenster stecken und käme nie bei einem Gespräch an.
//
// **Gemessen wird die Wirkung, nicht die Zeile.** Bis zum 2026-09-09 stand
// hier ein Vergleich auf den Quelltext des Renderers
// (`source.contains("…append_movement_result(step.text, …, true)")`). Der
// hat beim ersten Zeilenumbruch in genau diesem Aufruf angeschlagen, ohne
// dass sich am Verhalten irgendetwas geändert hätte — ein Prüfmaß, das die
// Schreibweise bewacht statt der Sache.
void TestWordCompletionIsRevealed::test_the_dialogue_renderer_reveals_the_completion() {
    Ref<IngameScreen> screen = _load_screen();
    if (screen == nullptr) {
        return;
    }
    Ref<LocationDialogueRenderer> renderer = make<LocationDialogueRenderer>();
    TypedArray<Ref<LocationDialogueStep>> steps =
        array_of<Ref<LocationDialogueStep>>({LocationDialogueStep::make(LocationDialogueStep::Kind::APPEND, "ENSCHMIED"_s)});
    screen->show_input_prompt(""_s);
    screen->set_input_line("WAFF"_s);
    renderer->render(screen, steps);
    assert_eq(screen->get_hidden_character_count(), "ENSCHMIED"_s.length(), "Kind.APPEND muss die Ergaenzung aufbauen lassen"_s);
    screen->queue_free();
}

// Ein leerer Anhang kostet nichts — sonst bliebe das Fenster an einer
// Sprungzeile ohne Ergänzung hängen (`twng` Z. 1120 druckt gar nichts).
void TestWordCompletionIsRevealed::test_an_empty_append_costs_nothing() {
    Ref<IngameScreen> screen = _load_screen();
    if (screen == nullptr) {
        return;
    }
    screen->show_input_prompt(""_s);
    // Die Cursorzeile selbst baut sich schon auf -- gemessen wird deshalb,
    // was der leere Anhang DAZU beitraegt, nicht der Gesamtzustand.
    Int before = screen->get_hidden_character_count();
    screen->append_movement_result(""_s, IngameScreen::DEFAULT_MESSAGE_COLOR, true);
    assert_eq(screen->get_hidden_character_count(), before, "ein leerer Anhang kostet nichts"_s);
    screen->queue_free();
}

static const ClassBinder<TestWordCompletionIsRevealed> binder_TestWordCompletionIsRevealed(
    "TestWordCompletionIsRevealed", "res://tests/test_word_completion_is_revealed.gd", [](ClassInfo& c) {
        c.test(
            "test_an_appended_completion_is_revealed_character_by_character",
            &TestWordCompletionIsRevealed::test_an_appended_completion_is_revealed_character_by_character);
        c.test("test_without_the_flag_nothing_is_hidden", &TestWordCompletionIsRevealed::test_without_the_flag_nothing_is_hidden);
        c.test("test_the_answer_waits_for_the_completion", &TestWordCompletionIsRevealed::test_the_answer_waits_for_the_completion);
        c.test(
            "test_the_dialogue_renderer_reveals_the_completion",
            &TestWordCompletionIsRevealed::test_the_dialogue_renderer_reveals_the_completion);
        c.test("test_an_empty_append_costs_nothing", &TestWordCompletionIsRevealed::test_an_empty_append_costs_nothing);
    });

}  // namespace ddd
