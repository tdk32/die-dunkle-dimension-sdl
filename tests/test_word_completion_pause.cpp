// Uebersetzt aus tests/test_word_completion_pause.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/cities/city_map_data.h"
#include "game/cities/city_map_loader.h"
#include "game/core/game_state.h"
#include "game/dialogue/location_dialogue_renderer.h"
#include "game/dialogue/location_dialogue_step.h"
#include "game/quests/npc_keyword_conversation.h"
#include "game/ui/ingame_screen.h"

namespace ddd {

// Abweichung Nr. 294 — **hinter der Wortergänzung steht eine Pause.**
//
// Am Gerät gemeldet (2026-09-09): *„die vervollständigung meiner eingabe
// der 4 zeichen … da sollte zwischen anzeige des vollen texts eine kurze
// pause sein."* Nr. 293 hat daraufhin den zeichenweisen Aufbau gebaut —
// und der reicht an dieser Stelle **nicht**:
//
// | | |
// |---|---|
// | ein Zeichen | 0,507 ms (`OriginalTiming.TEXT_OUTPUT_SECONDS_PER_CHARACTER`) |
// | neun Zeichen Ergänzung | 4,6 ms bei `speed_factor 1.0`, 2,3 ms bei `2.0` |
// | ein Frame | 16,7 ms |
//
// `_process()` gibt in einer `while`-Schleife alles frei, was ins
// Frame-Delta passt — die ganze Ergänzung erscheint also in **einem**
// Frame, bei jedem Tempo. Ein Zeilenwechsel kostet mit 29,4 ms das
// 57-fache; nur deshalb ist ein ganzer Textblock überhaupt sichtbar im
// Aufbau. Ein Anhang an die stehende Zeile bekommt keinen.
//
// **Diese Pause hat im Original keinen Beleg** — auf Z. 2810
// `PRINT"{9D}ÜLER{13}"` folgt unmittelbar `GOSUB800`. Das Original braucht
// sie nicht: seine Ausgabe läuft über CHROUT, der Spieler sieht die
// Ergänzung entstehen. Sie ist eine **Auftraggeberentscheidung vom
// 2026-09-09**, getroffen gegen die Alternative `speed_factor 2.0 → 1.0` —
// die hätte allen Text halbiert und an genau dieser Stelle nichts geändert
// (4,6 ms statt 2,3 ms, weiterhin ein Frame).
//
// Gemessen wird hier deshalb der **Zeitablauf**: wann die Antwort
// freigegeben wird, nicht wie der Aufruf geschrieben ist.
class TestWordCompletionPause : public McpTestSuite {
    DDD_CLASS(TestWordCompletionPause, McpTestSuite)
public:
    String suite_name() override;
    Ref<IngameScreen> _load_screen();
    void _await_keyword_input(Ref<LocationDialogueRenderer> renderer, Ref<IngameScreen> screen);
    void test_the_completion_carries_the_pause();
    void test_a_key_echo_does_not_carry_the_pause();
    void test_only_the_first_append_after_the_input_pauses();
    void test_the_answer_appears_after_the_pause();
    void test_without_the_pause_the_answer_is_there_at_once();
    void test_the_pause_does_not_scale_with_the_speed_factor();
    void test_a_disabled_reveal_has_no_pause();
    void test_the_completion_builds_up_visibly();
    void test_a_key_echo_stays_at_the_original_speed();
    void test_the_pause_contributes_no_character();
    void test_a_correcting_completion_keeps_its_pause();
    void test_a_cursor_keeping_append_has_no_pause();
    void test_a_blank_completion_has_no_pause();
    void test_a_real_city_conversation_pauses_on_its_completion();
    void test_a_pause_can_carry_its_own_length();
    void test_a_zero_pause_queues_nothing();
    void test_two_pauses_keep_their_own_lengths_across_a_cleanup();
};

String TestWordCompletionPause::suite_name() {
    return "word_completion_pause"_s;
}

Ref<IngameScreen> TestWordCompletionPause::_load_screen() {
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
    // Unabhängig von der Projekteinstellung messen.
    screen->set_text_output_speed_factor(2.0);
    return screen;
}

// Bringt den Renderer in den Zustand „wartet auf eine Vierzeicheneingabe"
// und leert die Aufbauwarteschlange, damit die Messung danach nur noch die
// Ergänzung enthält.
void TestWordCompletionPause::_await_keyword_input(Ref<LocationDialogueRenderer> renderer, Ref<IngameScreen> screen) {
    TypedArray<Ref<LocationDialogueStep>> steps =
        array_of<Ref<LocationDialogueStep>>({LocationDialogueStep::make(LocationDialogueStep::Kind::PROMPT)});
    Int result = renderer->render(screen, steps);
    assert_eq(result, LocationDialogueRenderer::Pause::KEYWORD, "der PROMPT-Schritt wartet auf die Vierzeicheneingabe"_s);
    screen->finish_text_reveal();
}

// Der Kern: die Ergänzung trägt die Pause.
void TestWordCompletionPause::test_the_completion_carries_the_pause() {
    Ref<IngameScreen> screen = _load_screen();
    if (screen == nullptr) {
        return;
    }
    Ref<LocationDialogueRenderer> renderer = make<LocationDialogueRenderer>();
    _await_keyword_input(renderer, screen);
    screen->set_input_line("WAFF"_s);
    TypedArray<Ref<LocationDialogueStep>> steps =
        array_of<Ref<LocationDialogueStep>>({LocationDialogueStep::make(LocationDialogueStep::Kind::APPEND, "ENSCHMIED"_s)});
    renderer->render(screen, steps);
    [&] {
        const bool part1 = screen->get_pending_reveal_seconds() >= IngameScreen::KEYWORD_COMPLETION_PAUSE_SECONDS;
        const String part2 = "hinter der Ergaenzung steht die Pause (%.4f s)"_s % screen->get_pending_reveal_seconds();
        return assert_true(part1, part2);
    }();
    screen->queue_free();
}

// Und ein **Tastenecho** bekommt sie nicht. Beide sind `Kind.APPEND`; der
// Unterschied steckt allein darin, worauf gewartet wurde.
void TestWordCompletionPause::test_a_key_echo_does_not_carry_the_pause() {
    Ref<IngameScreen> screen = _load_screen();
    if (screen == nullptr) {
        return;
    }
    Ref<LocationDialogueRenderer> renderer = make<LocationDialogueRenderer>();
    TypedArray<Ref<LocationDialogueStep>> ask =
        array_of<Ref<LocationDialogueStep>>({LocationDialogueStep::make(LocationDialogueStep::Kind::ASK)});
    Int result = renderer->render(screen, ask);
    assert_eq(result, LocationDialogueRenderer::Pause::SINGLE_KEY, "der ASK-Schritt wartet auf EINE Taste"_s);
    screen->finish_text_reveal();
    TypedArray<Ref<LocationDialogueStep>> steps =
        array_of<Ref<LocationDialogueStep>>({LocationDialogueStep::make(LocationDialogueStep::Kind::APPEND, "J"_s)});
    renderer->render(screen, steps);
    [&] {
        const bool part1 = screen->get_pending_reveal_seconds() < 0.01;
        const String part2 = "ein Tastenecho laeuft ohne Pause durch (%.4f s)"_s % screen->get_pending_reveal_seconds();
        return assert_true(part1, part2);
    }();
    screen->queue_free();
}

// Nur der ERSTE Schritt nach der Eingabe ist die Ergänzung. Ein zweites
// `APPEND` im selben Durchlauf ist Antworttext.
void TestWordCompletionPause::test_only_the_first_append_after_the_input_pauses() {
    Ref<IngameScreen> screen = _load_screen();
    if (screen == nullptr) {
        return;
    }
    Ref<LocationDialogueRenderer> renderer = make<LocationDialogueRenderer>();
    _await_keyword_input(renderer, screen);
    TypedArray<Ref<LocationDialogueStep>> steps = array_of<Ref<LocationDialogueStep>>(
        {LocationDialogueStep::make(LocationDialogueStep::Kind::APPEND, "ENSCHMIED"_s),
         LocationDialogueStep::make(LocationDialogueStep::Kind::APPEND, "X"_s)});
    renderer->render(screen, steps);
    double total = screen->get_pending_reveal_seconds();
    // Neun Ergaenzungszeichen plus EINE Pause; eine zweite laege um eine
    // ganze Pause darueber. (Seit Nr. 349 ist die Pause kuerzer als die
    // Ergaenzung -- der fruehere Vergleich mit 2 x Pause traegt nicht mehr.)
    double completion = 9.0 * IngameScreen::WORD_COMPLETION_SECONDS_PER_CHARACTER;
    assert_true(
        total < completion + 1.5 * IngameScreen::KEYWORD_COMPLETION_PAUSE_SECONDS,
        "nur EINE Pause, nicht eine je Anhang (%.4f s)"_s % total);
    screen->queue_free();
}

// Das eigentliche Versprechen: der Antworttext erscheint **nach** der
// Pause, nicht mit ihr. Gemessen am Zeitablauf.
void TestWordCompletionPause::test_the_answer_appears_after_the_pause() {
    Ref<IngameScreen> screen = _load_screen();
    if (screen == nullptr) {
        return;
    }
    Ref<LocationDialogueRenderer> renderer = make<LocationDialogueRenderer>();
    _await_keyword_input(renderer, screen);
    screen->set_input_line("WAFF"_s);
    TypedArray<Ref<LocationDialogueStep>> steps = array_of<Ref<LocationDialogueStep>>(
        {LocationDialogueStep::make(LocationDialogueStep::Kind::APPEND, "ENSCHMIED"_s), LocationDialogueStep::line("ICH BIETE AN:"_s)});
    renderer->render(screen, steps);
    Int answer_length = "ICH BIETE AN:"_s.length();
    // 0,3 s: die neun Zeichen der Ergänzung kosten jetzt 9 x 30 ms = 0,27 s
    // und sind damit gerade durch — die Pause (0,1 s, Nr. 349) aber noch nicht.
    screen->_process(0.3);
    assert_eq(screen->get_hidden_character_count(), answer_length, "die Ergaenzung steht, die Antwort wartet noch hinter der Pause"_s);
    // Weitere 0,5 s: zusammen 0,8 s, die Pause ist vorbei.
    screen->_process(0.5);
    assert_eq(screen->get_hidden_character_count(), 0, "nach der Pause laeuft die Antwort durch"_s);
    screen->queue_free();
}

// Ohne die Pause wäre das obige Prüfmaß wertlos: **ohne** sie steht die
// Antwort schon nach 0,3 s. Der Gegenbeweis am selben Fenster.
void TestWordCompletionPause::test_without_the_pause_the_answer_is_there_at_once() {
    Ref<IngameScreen> screen = _load_screen();
    if (screen == nullptr) {
        return;
    }
    screen->show_input_prompt(""_s);
    screen->set_input_line("WAFF"_s);
    // Derselbe Inhalt, nur ohne den Pausenschalter.
    screen->append_movement_result("ENSCHMIED"_s, IngameScreen::DEFAULT_MESSAGE_COLOR, true, false);
    screen->append_new_lines(array_of<String>({"ICH BIETE AN:"_s}));
    screen->_process(0.3);
    assert_eq(
        screen->get_hidden_character_count(), 0, "ohne Pause ist nach 0,3 s alles da -- das Pruefmass misst die Pause, nicht das Tempo"_s);
    screen->queue_free();
}

// Die Pause ist **keine gemessene Originaldauer** und skaliert deshalb
// nicht mit dem Tempo. Bei `speed_factor 4.0` wäre sie sonst 0,1 s — wieder
// unsichtbar, also genau das, wogegen sie gebaut wurde.
void TestWordCompletionPause::test_the_pause_does_not_scale_with_the_speed_factor() {
    Ref<IngameScreen> screen = _load_screen();
    if (screen == nullptr) {
        return;
    }
    Ref<LocationDialogueRenderer> renderer = make<LocationDialogueRenderer>();
    screen->set_text_output_speed_factor(4.0);
    _await_keyword_input(renderer, screen);
    TypedArray<Ref<LocationDialogueStep>> steps =
        array_of<Ref<LocationDialogueStep>>({LocationDialogueStep::make(LocationDialogueStep::Kind::APPEND, "ENSCHMIED"_s)});
    renderer->render(screen, steps);
    [&] {
        const bool part1 = screen->get_pending_reveal_seconds() >= IngameScreen::KEYWORD_COMPLETION_PAUSE_SECONDS;
        const String part2 = "die Pause bleibt ungeteilt (%.4f s)"_s % screen->get_pending_reveal_seconds();
        return assert_true(part1, part2);
    }();
    screen->queue_free();
}

// Wer den Aufbau ganz abschaltet, bekommt auch die Pause nicht — sonst
// hinge ein sofort sichtbares Fenster 0,1 s lang an nichts.
void TestWordCompletionPause::test_a_disabled_reveal_has_no_pause() {
    Ref<IngameScreen> screen = _load_screen();
    if (screen == nullptr) {
        return;
    }
    Ref<LocationDialogueRenderer> renderer = make<LocationDialogueRenderer>();
    screen->set_text_output_speed_factor(0.0);
    _await_keyword_input(renderer, screen);
    TypedArray<Ref<LocationDialogueStep>> steps =
        array_of<Ref<LocationDialogueStep>>({LocationDialogueStep::make(LocationDialogueStep::Kind::APPEND, "ENSCHMIED"_s)});
    renderer->render(screen, steps);
    assert_eq(screen->get_pending_reveal_seconds(), 0.0, "ohne Aufbau keine Pause"_s);
    assert_false(screen->is_text_revealing());
    screen->queue_free();
}

// **Nr. 294, zweiter Teil:** die Ergänzung baut sich SICHTBAR auf.
//
// Am Gerät gemeldet, nachdem der erste Wurf nur die Pause dahinter setzte:
// *„dort wird nach den 4 worten eine pause eingelegt. aber ich hätte die
// pause gerne nach vervollständigung des worts gehabt."* Gemessen war die
// Pause bereits richtig platziert — die Ergänzung stand nach 50 ms, dann
// kam der Halt. Nur ist das von „sofort" nicht zu unterscheiden.
//
// Neun Zeichen zu 30 ms sind 0,27 s: lange genug, um das Wort wachsen zu
// sehen.
void TestWordCompletionPause::test_the_completion_builds_up_visibly() {
    Ref<IngameScreen> screen = _load_screen();
    if (screen == nullptr) {
        return;
    }
    Ref<LocationDialogueRenderer> renderer = make<LocationDialogueRenderer>();
    _await_keyword_input(renderer, screen);
    screen->set_input_line("WAFF"_s);
    TypedArray<Ref<LocationDialogueStep>> steps =
        array_of<Ref<LocationDialogueStep>>({LocationDialogueStep::make(LocationDialogueStep::Kind::APPEND, "ENSCHMIED"_s)});
    renderer->render(screen, steps);
    // Nach 0,1 s ist erst ein Teil da -- das ist der ganze Punkt.
    screen->_process(0.1);
    Int offen = screen->get_hidden_character_count();
    assert_true(offen > 0 && offen < 9, "nach 0,1 s steht die Ergaenzung TEILWEISE (offen: %d von 9)"_s % offen);
    // Nach insgesamt 0,3 s ist sie vollstaendig.
    screen->_process(0.2);
    assert_eq(screen->get_hidden_character_count(), 0, "nach 0,3 s steht sie ganz"_s);
}

// Ein Tastenecho baut sich NICHT langsam auf — es ist ein Zeichen, und das
// Original druckt es im gewöhnlichen Tempo.
void TestWordCompletionPause::test_a_key_echo_stays_at_the_original_speed() {
    Ref<IngameScreen> screen = _load_screen();
    if (screen == nullptr) {
        return;
    }
    Ref<LocationDialogueRenderer> renderer = make<LocationDialogueRenderer>();
    TypedArray<Ref<LocationDialogueStep>> ask =
        array_of<Ref<LocationDialogueStep>>({LocationDialogueStep::make(LocationDialogueStep::Kind::ASK)});
    renderer->render(screen, ask);
    screen->finish_text_reveal();
    TypedArray<Ref<LocationDialogueStep>> steps =
        array_of<Ref<LocationDialogueStep>>({LocationDialogueStep::make(LocationDialogueStep::Kind::APPEND, "JA"_s)});
    renderer->render(screen, steps);
    [&] {
        const bool part1 = screen->get_pending_reveal_seconds() < 0.01;
        const String part2 = "ein Tastenecho laeuft im Originaltempo durch (%.4f s)"_s % screen->get_pending_reveal_seconds();
        return assert_true(part1, part2);
    }();
}

// Die Pause trägt kein Zeichen bei — sie darf die Zeichenzahl nicht
// verfälschen, an der die übrigen Prüfmaße hängen.
void TestWordCompletionPause::test_the_pause_contributes_no_character() {
    Ref<IngameScreen> screen = _load_screen();
    if (screen == nullptr) {
        return;
    }
    Ref<LocationDialogueRenderer> renderer = make<LocationDialogueRenderer>();
    _await_keyword_input(renderer, screen);
    screen->set_input_line("WAFF"_s);
    TypedArray<Ref<LocationDialogueStep>> steps =
        array_of<Ref<LocationDialogueStep>>({LocationDialogueStep::make(LocationDialogueStep::Kind::APPEND, "ENSCHMIED"_s)});
    renderer->render(screen, steps);
    assert_eq(screen->get_hidden_character_count(), "ENSCHMIED"_s.length(), "die Pause zaehlt nicht als Zeichen"_s);
    screen->queue_free();
}

// Die ECHTE Form der Originalergänzung: `{9D}` nimmt bereits gedruckte
// Zeichen zurück (`correcting_append`, Z. 2810 macht aus `SCHU` ein
// `SCHÜLER`). Der Renderer ruft dafür erst `backspace_message_line()` —
// und **die leert die Aufbauwarteschlange** (`finish_text_reveal()`).
// Stünde die Pause vorher darin, wäre sie damit weg.
void TestWordCompletionPause::test_a_correcting_completion_keeps_its_pause() {
    Ref<IngameScreen> screen = _load_screen();
    if (screen == nullptr) {
        return;
    }
    Ref<LocationDialogueRenderer> renderer = make<LocationDialogueRenderer>();
    _await_keyword_input(renderer, screen);
    screen->set_input_line("SCHU"_s);
    TypedArray<Ref<LocationDialogueStep>> steps =
        array_of<Ref<LocationDialogueStep>>({LocationDialogueStep::correcting_append("ÜLER"_s, 1)});
    renderer->render(screen, steps);
    assert_eq(screen->_message_lines[screen->_message_lines.size() - 1], "SCHÜLER"_s, "aus SCHU wird SCHUELER"_s);
    [&] {
        const bool part1 = screen->get_pending_reveal_seconds() >= IngameScreen::KEYWORD_COMPLETION_PAUSE_SECONDS;
        const String part2 = "der Rueckschritt darf die Pause nicht mitloeschen (%.4f s)"_s % screen->get_pending_reveal_seconds();
        return assert_true(part1, part2);
    }();
    screen->queue_free();
}

// `twng` Z. 1120 (`PRINT"{11}{13}"`) druckt an der Cursorstelle GAR NICHTS
// — weder Ergänzung noch Leerzeichen (Nr. 214.8.2). Wo nichts erscheint,
// gibt es auch nichts abzuwarten.
void TestWordCompletionPause::test_a_cursor_keeping_append_has_no_pause() {
    Ref<IngameScreen> screen = _load_screen();
    if (screen == nullptr) {
        return;
    }
    Ref<LocationDialogueRenderer> renderer = make<LocationDialogueRenderer>();
    _await_keyword_input(renderer, screen);
    TypedArray<Ref<LocationDialogueStep>> steps = array_of<Ref<LocationDialogueStep>>({LocationDialogueStep::cursor_keeping_append()});
    renderer->render(screen, steps);
    assert_eq(screen->get_pending_reveal_seconds(), 0.0, "ohne Ergaenzung keine Pause"_s);
    screen->queue_free();
}

// Ein Schlüsselwort **ohne** Ergänzung druckt in Z. 440 nur ein
// Leerzeichen. Dahinter hätte die Pause keinen erkennbaren Anlass — der
// Spieler sähe einen Hänger, kein Wort.
void TestWordCompletionPause::test_a_blank_completion_has_no_pause() {
    Ref<IngameScreen> screen = _load_screen();
    if (screen == nullptr) {
        return;
    }
    Ref<LocationDialogueRenderer> renderer = make<LocationDialogueRenderer>();
    _await_keyword_input(renderer, screen);
    TypedArray<Ref<LocationDialogueStep>> steps =
        array_of<Ref<LocationDialogueStep>>({LocationDialogueStep::make(LocationDialogueStep::Kind::APPEND, " "_s)});
    renderer->render(screen, steps);
    [&] {
        const bool part1 = screen->get_pending_reveal_seconds() < 0.01;
        const String part2 = "ein blosses Leerzeichen ist keine Ergaenzung (%.4f s)"_s % screen->get_pending_reveal_seconds();
        return assert_true(part1, part2);
    }();
    screen->queue_free();
}

// **Der echte Weg**, nicht nur die Bausteine: eine wirkliche
// `NpcKeywordConversation` aus den Stadtdaten, vier getippte Buchstaben,
// und die entstandenen Schritte durch denselben Renderer.
//
// Die übrigen Prüfmaße dieser Suite bauen ihre `Kind.APPEND`-Schritte
// selbst. Damit belegen sie, dass Renderer und Fenster zusammenspielen —
// aber nicht, dass eine echte Konversation nach dem `Kind.PROMPT` auch
// wirklich eine Wortergänzung als **ersten** Schritt liefert. Genau daran
// hängt die ganze Unterscheidung.
void TestWordCompletionPause::test_a_real_city_conversation_pauses_on_its_completion() {
    Ref<IngameScreen> screen = _load_screen();
    if (screen == nullptr) {
        return;
    }
    Ref<GameStateData> state = make<GameStateData>();
    state->begin_new_game();
    state->character->character_name = "TESTHELD"_s;
    state->character->gold = 1000;
    // Derselbe Fall wie in `test_npc_keyword_conversation`: der
    // Ruestungsmacher von Damraskan und sein Schluesselwort MAGI.
    Ref<CityMapData> data = make<CityMapLoader>()->load_city("damraskan"_s);
    Dictionary npc;
    for (Dictionary spawn : data->get_npc_spawns()) {
        if (to_string(spawn.get("npc_id"_s, ""_s)) == "damraskan_armorer_01"_s) {
            npc = spawn;
            break;
        }
    }
    assert_false(npc.is_empty(), "der Ruestungsmacher steht in Damraskan"_s);
    if (npc.is_empty()) {
        screen->queue_free();
        return;
    }
    TypedArray<String> header;
    for (Variant line : each<Variant>(npc.get("speaker_header"_s, Array()))) {
        header.append(to_string(line));
    }
    Ref<NpcKeywordConversation> conversation = make<NpcKeywordConversation>(
        "damraskan_armorer_01"_s, "damraskan"_s, to_string(npc.get("display_name"_s, ""_s)), state->character, state, header,
        truthy(npc.get("speaker_is_female"_s, false)));
    conversation->start();
    Ref<LocationDialogueRenderer> renderer = make<LocationDialogueRenderer>();
    _await_keyword_input(renderer, screen);
    // Vier Buchstaben tippen -- erst der vierte loest die Auswertung aus.
    TypedArray<Ref<LocationDialogueStep>> steps;
    for (String letter : "MAGI"_s) {
        steps = conversation->handle_letter(letter);
    }
    assert_false(steps.is_empty(), "die Vierzeicheneingabe liefert Schritte"_s);
    if (steps.is_empty()) {
        screen->queue_free();
        return;
    }
    assert_eq(steps[0]->kind, LocationDialogueStep::Kind::APPEND, "der ERSTE Schritt nach der Eingabe ist die Wortergaenzung"_s);
    // `MAGI` wird hier zu `MAGISCHE RUEST.` ergaenzt -- zehn sichtbare
    // Zeichen. **Das wird ausdruecklich zugesichert**, sonst koennte der
    // Test unbemerkt in den Leerzeichenfall rutschen und waere gruen, ohne
    // die Pause je gemessen zu haben.
    String completion = steps[0]->text;
    assert_false(completion.strip_edges().is_empty(), "MAGI hat beim Ruestungsmacher eine sichtbare Ergaenzung (ist '%s')"_s % completion);
    renderer->render(screen, steps);
    double pending = screen->get_pending_reveal_seconds();
    assert_true(
        pending >= IngameScreen::KEYWORD_COMPLETION_PAUSE_SECONDS,
        "die Ergaenzung '%s' traegt die Pause (%.4f s)"_s % array({completion, pending}));
    screen->queue_free();
}

// **Abweichung Nr. 288, Restpunkt:** eine Pause mit EIGENER Länge.
//
// Die Wortergänzungspause aus Nr. 294 ist fest (0,1 s seit Nr. 349). Die Trennung
// zwischen Trefferansage und Gegnermeldungen im Kampf ist es nicht — sie
// muss so lang sein wie die Bahn, die dazwischen fliegt, und die hängt an
// der Feldzahl. `queue_reveal_pause(seconds)` trägt die Dauer deshalb
// neben der Warteschlange, die nur Bytes führt.
void TestWordCompletionPause::test_a_pause_can_carry_its_own_length() {
    Ref<IngameScreen> screen = _load_screen();
    if (screen == nullptr) {
        return;
    }
    screen->show_input_prompt(""_s);
    screen->append_new_lines(array_of<String>({"ERSTE ZEILE"_s}));
    screen->finish_text_reveal();
    screen->queue_reveal_pause(1.5);
    screen->append_new_lines(array_of<String>({"ZWEITE ZEILE"_s}));
    double offen = screen->get_pending_reveal_seconds();
    assert_true(offen >= 1.5, "die Pause traegt ihre eigenen 1,5 s, nicht die festen 0,1 (%.3f s)"_s % offen);
    // Nach 1,0 s steht die zweite Zeile noch aus, nach 2,0 s ist sie da.
    screen->_process(1.0);
    assert_true(screen->get_hidden_character_count() > 0, "nach 1,0 s wartet die zweite Zeile noch"_s);
    screen->_process(1.0);
    assert_eq(screen->get_hidden_character_count(), 0, "nach 2,0 s ist sie durch"_s);
    screen->queue_free();
}

// Eine Dauer von 0 reiht nichts ein — ein Zug ohne Bahn braucht keine
// Pause, und eine Pause von null Sekunden wäre ein Schritt ohne Wirkung.
void TestWordCompletionPause::test_a_zero_pause_queues_nothing() {
    Ref<IngameScreen> screen = _load_screen();
    if (screen == nullptr) {
        return;
    }
    screen->show_input_prompt(""_s);
    screen->finish_text_reveal();
    screen->queue_reveal_pause(0.0);
    assert_eq(screen->get_pending_reveal_seconds(), 0.0, "null Sekunden sind keine Pause"_s);
    assert_false(screen->is_text_revealing());
    screen->queue_free();
}

// Zwei Pausen verschiedener Länge dürfen sich nicht vertauschen.
//
// Ihre Dauern hängen am **Schrittindex**, und `_drop_finished_reveal_steps()`
// schiebt die Warteschlange nach vorn. Ohne das Mitwandern der Schlüssel
// zeigt der Eintrag der ZWEITEN Pause danach auf einen fremden Schritt —
// sie fiele auf die feste Vorgabe von 0,1 s zurück.
//
// Der Fall muss konstruiert werden: **beide** Pausen noch in der Schlange,
// die erste abgearbeitet, und dann ein Einreihen, das aufräumt. Ein
// einfacheres Nacheinander fängt den Fehler nicht — dort überschreibt der
// neue Eintrag den alten zufällig richtig (am 2026-09-11 gegengeprüft).
void TestWordCompletionPause::test_two_pauses_keep_their_own_lengths_across_a_cleanup() {
    Ref<IngameScreen> screen = _load_screen();
    if (screen == nullptr) {
        return;
    }
    screen->show_input_prompt(""_s);
    screen->finish_text_reveal();
    // Beide Pausen liegen gleichzeitig in der Schlange.
    screen->queue_reveal_pause(0.3);
    screen->append_new_lines(array_of<String>({"A"_s}));
    screen->queue_reveal_pause(2.0);
    screen->append_new_lines(array_of<String>({"B"_s}));
    // Nur die erste Pause abarbeiten -- der Rest bleibt offen.
    screen->_process(0.32);
    // Dieses Einreihen raeumt auf und verschiebt die Schluessel.
    screen->queue_reveal_pause(0.1);
    screen->append_new_lines(array_of<String>({"C"_s}));
    // Die zweite Pause muss ihre 2,0 s behalten haben.
    double offen = screen->get_pending_reveal_seconds();
    assert_true(offen >= 2.0, "die zweite Pause behaelt ihre 2,0 s ueber das Aufraeumen (%.3f s offen)"_s % offen);
    screen->queue_free();
}

static const ClassBinder<TestWordCompletionPause> binder_TestWordCompletionPause(
    "TestWordCompletionPause", "res://tests/test_word_completion_pause.gd", [](ClassInfo& c) {
        c.test("test_the_completion_carries_the_pause", &TestWordCompletionPause::test_the_completion_carries_the_pause);
        c.test("test_a_key_echo_does_not_carry_the_pause", &TestWordCompletionPause::test_a_key_echo_does_not_carry_the_pause);
        c.test(
            "test_only_the_first_append_after_the_input_pauses",
            &TestWordCompletionPause::test_only_the_first_append_after_the_input_pauses);
        c.test("test_the_answer_appears_after_the_pause", &TestWordCompletionPause::test_the_answer_appears_after_the_pause);
        c.test(
            "test_without_the_pause_the_answer_is_there_at_once",
            &TestWordCompletionPause::test_without_the_pause_the_answer_is_there_at_once);
        c.test(
            "test_the_pause_does_not_scale_with_the_speed_factor",
            &TestWordCompletionPause::test_the_pause_does_not_scale_with_the_speed_factor);
        c.test("test_a_disabled_reveal_has_no_pause", &TestWordCompletionPause::test_a_disabled_reveal_has_no_pause);
        c.test("test_the_completion_builds_up_visibly", &TestWordCompletionPause::test_the_completion_builds_up_visibly);
        c.test("test_a_key_echo_stays_at_the_original_speed", &TestWordCompletionPause::test_a_key_echo_stays_at_the_original_speed);
        c.test("test_the_pause_contributes_no_character", &TestWordCompletionPause::test_the_pause_contributes_no_character);
        c.test("test_a_correcting_completion_keeps_its_pause", &TestWordCompletionPause::test_a_correcting_completion_keeps_its_pause);
        c.test("test_a_cursor_keeping_append_has_no_pause", &TestWordCompletionPause::test_a_cursor_keeping_append_has_no_pause);
        c.test("test_a_blank_completion_has_no_pause", &TestWordCompletionPause::test_a_blank_completion_has_no_pause);
        c.test(
            "test_a_real_city_conversation_pauses_on_its_completion",
            &TestWordCompletionPause::test_a_real_city_conversation_pauses_on_its_completion);
        c.test("test_a_pause_can_carry_its_own_length", &TestWordCompletionPause::test_a_pause_can_carry_its_own_length);
        c.test("test_a_zero_pause_queues_nothing", &TestWordCompletionPause::test_a_zero_pause_queues_nothing);
        c.test(
            "test_two_pauses_keep_their_own_lengths_across_a_cleanup",
            &TestWordCompletionPause::test_two_pauses_keep_their_own_lengths_across_a_cleanup);
    });

}  // namespace ddd
