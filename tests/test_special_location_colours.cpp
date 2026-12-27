// Uebersetzt aus tests/test_special_location_colours.gd
#include "tests/suite.h"

#include "game/dialogue/location_dialogue_renderer.h"
#include "game/dialogue/location_dialogue_step.h"
#include "game/locations/skull_keep_crystal_conversation.h"
#include "game/ui/c64_palette.h"
#include "game/ui/ingame_screen.h"

namespace ddd {

// Abweichung Nr. 283 — die Sonderorte färben den **Abschnitt**, nicht die
// Sprecherrolle.
//
// Die Rollenfarben des Ports (`GREETING` cyan, `SPEECH` hellgrün, `ALERT`
// hellrot) sind an den **Städten** gemessen und dort richtig. `twnq` fährt
// sechs Zeilenfarben, und der Kristallblock ordnet sie nicht dem Sprecher
// zu, sondern dem Abschnitt — vier davon in vier aufeinanderfolgenden
// Meldungen desselben Erzählers:
//
// ```
// 2102 SYS5681:PRINT"{9C}DU HAST DEN{13}"       violett
// 2112 SYS5681:PRINT"{96}DU BIST ZU WEIT{13}"   hellrot
// 2122 SYS5681:PRINT"{9A}DU STEHST NICHT{13}"   hellblau
// 2130 SYS5681:PRINT"{9F}DU HEBST DEN{13}"      cyan
// ```
//
// Und sie gilt bis zur nächsten: Z. 2132-2140 tragen kein Byte mehr und
// sind trotzdem cyan.
//
// Der Bau schreibt deshalb das **Steuerbyte** in den Schritt
// (`LocationDialogueStep.color_index`), nicht eine Farbe und nicht eine
// Rolle — so ist die Portzeile gegen die `.prg`-Zeile lesbar. Die Rolle
// bleibt der Rückfall für alles, was noch nicht gegen das Original gelesen
// ist.
class TestSpecialLocationColours : public McpTestSuite {
    DDD_CLASS(TestSpecialLocationColours, McpTestSuite)
public:
    String suite_name() override;
    void test_the_petscii_colour_table_matches_the_measured_entries();
    void test_a_non_colour_byte_is_reported_as_such();
    void test_the_control_byte_beats_the_role();
    void test_a_block_carries_one_byte_for_all_its_lines();
    void test_three_refusals_in_three_colours();
    void test_raising_the_shard_speaks_in_cyan();
    void test_the_shout_is_yellow_inside_a_cyan_block();
    void test_the_wrong_word_stays_light_green();
    void test_the_doom_block_stays_yellow_across_both_waits();
    Ref<LocationDialogueStep> _first_line_step(Array steps, String text);
    void test_the_free_text_input_shows_its_three_yellow_marks();
    void test_the_typed_shout_grows_behind_the_marks();
    Ref<IngameScreen> _load_ingame_screen();
};

String TestSpecialLocationColours::suite_name() {
    return "special_location_colours"_s;
}

// Die Tabelle selbst. Vier Einträge sind im Projekt live gemessen (siehe
// die Farbkonstanten von IngameScreen) und verankern die übrigen.
void TestSpecialLocationColours::test_the_petscii_colour_table_matches_the_measured_entries() {
    assert_eq(C64Palette::petscii(0x96), IngameScreen::BLOCKED_MESSAGE_COLOR(), "{96} hellrot (Nr. 286)"_s);
    assert_eq(C64Palette::petscii(0x99), IngameScreen::LIGHT_GREEN_MESSAGE_COLOR(), "{99} hellgruen"_s);
    assert_eq(C64Palette::petscii(0x9F), IngameScreen::CYAN_MESSAGE_COLOR(), "{9F} cyan"_s);
    assert_eq(C64Palette::petscii(0x9E), IngameScreen::YELLOW_MESSAGE_COLOR(), "{9E} gelb"_s);
    assert_eq(C64Palette::petscii(0x9C), IngameScreen::PURPLE_MESSAGE_COLOR(), "{9C} violett"_s);
    assert_eq(C64Palette::petscii(0x9A), IngameScreen::LIGHT_BLUE_MESSAGE_COLOR(), "{9A} hellblau"_s);
    assert_eq(C64Palette::petscii(0x05), IngameScreen::DEFAULT_MESSAGE_COLOR, "{05} weiss"_s);
    assert_eq(C64Palette::petscii(0x81), IngameScreen::ORANGE_MESSAGE_COLOR(), "{81} orange"_s);
}

// Ein Byte, das gar keine Farbe ist, darf nicht stillschweigend zu Schwarz
// werden -- der Aufrufer soll seinen Fehler sehen.
void TestSpecialLocationColours::test_a_non_colour_byte_is_reported_as_such() {
    assert_eq(C64Palette::color_index_for_petscii(0x13), -1, "{13} ist HOME, keine Farbe"_s);
    assert_eq(C64Palette::color_index_for_petscii(0x9D), -1, "{9D} ist CRSR LINKS"_s);
    assert_eq(C64Palette::petscii(0x13), IngameScreen::DEFAULT_MESSAGE_COLOR, "und liefert Weiss, nicht Schwarz"_s);
}

// Das Steuerbyte schlägt die Rolle — aber nur, wo eines steht.
void TestSpecialLocationColours::test_the_control_byte_beats_the_role() {
    Ref<LocationDialogueStep> with_byte = LocationDialogueStep::coloured_line("DU HEBST DEN"_s, 0x9F);
    with_byte->role = LocationDialogueStep::Role::SPEECH;
    assert_eq(
        LocationDialogueRenderer::color_for_step(with_byte), IngameScreen::CYAN_MESSAGE_COLOR(),
        "Z. 2130 sagt {9F} -- die Rolle SPEECH darf das nicht ueberschreiben"_s);
    Ref<LocationDialogueStep> without_byte = LocationDialogueStep::line("EGAL"_s, LocationDialogueStep::Role::SPEECH);
    assert_eq(without_byte->color_index, -1, "ohne Byte bleibt der Rueckfall"_s);
    assert_eq(
        LocationDialogueRenderer::color_for_step(without_byte),
        LocationDialogueRenderer::color_for_role(LocationDialogueStep::Role::SPEECH), "und liefert unveraendert die Rollenfarbe"_s);
    assert_eq(LocationDialogueRenderer::color_for_step(nullptr), IngameScreen::DEFAULT_MESSAGE_COLOR);
}

// Ein Abschnitt trägt EIN Byte, und alle seine Zeilen bekommen es — genau
// wie im Original, wo nur die erste Zeile eines Blocks das Byte führt.
void TestSpecialLocationColours::test_a_block_carries_one_byte_for_all_its_lines() {
    TypedArray<Ref<LocationDialogueStep>> steps = LocationDialogueStep::coloured_lines(array({"A"_s, "B"_s, "C"_s}), 0x9A);
    assert_eq(steps.size(), 3);
    for (Ref<LocationDialogueStep> step : steps) {
        assert_eq(step->kind, LocationDialogueStep::Kind::LINE);
        assert_eq(LocationDialogueRenderer::color_for_step(step), IngameScreen::LIGHT_BLUE_MESSAGE_COLOR());
    }
}

// Der Kern des Befunds: drei Absagen desselben Erzählers, drei Farben.
// Vor dem 2026-09-08 waren alle drei hellrot (`Role.ALERT`).
void TestSpecialLocationColours::test_three_refusals_in_three_colours() {
    assert_eq(SkullKeepCrystalConversation::NO_SHARD_COLOR, 0x9C, "Z. 2102 violett"_s);
    assert_eq(SkullKeepCrystalConversation::TOO_FAR_COLOR, 0x96, "Z. 2112 hellrot"_s);
    assert_eq(SkullKeepCrystalConversation::WRONG_CELL_COLOR, 0x9A, "Z. 2122 hellblau"_s);
    Array colours = array(
        {C64Palette::petscii(SkullKeepCrystalConversation::NO_SHARD_COLOR),
         C64Palette::petscii(SkullKeepCrystalConversation::TOO_FAR_COLOR),
         C64Palette::petscii(SkullKeepCrystalConversation::WRONG_CELL_COLOR)});
    assert_eq(colours[0], IngameScreen::PURPLE_MESSAGE_COLOR());
    assert_eq(colours[1], IngameScreen::BLOCKED_MESSAGE_COLOR());
    assert_eq(colours[2], IngameScreen::LIGHT_BLUE_MESSAGE_COLOR());
    assert_true(
        colours[0] != colours[1] && colours[1] != colours[2] && colours[0] != colours[2],
        "drei verschiedene Farben -- eine Rolle kann das nicht abbilden"_s);
}

// Die gemessene Stelle des Befunds: Z. 2130 ist cyan, nicht hellgrün. Über
// den echten Gesprächsablauf, nicht über die Konstante.
void TestSpecialLocationColours::test_raising_the_shard_speaks_in_cyan() {
    Ref<SkullKeepCrystalConversation> talk = make<SkullKeepCrystalConversation>(SkullKeepCrystalConversation::CRYSTAL_POSITION, true);
    talk->start();
    TypedArray<Ref<LocationDialogueStep>> steps;
    for (String letter : array_of<String>({"K"_s, "R"_s, "I"_s, "S"_s})) {
        steps.append_array(talk->handle_letter(letter));
    }
    Ref<LocationDialogueStep> found = _first_line_step(steps, "DU HEBST DEN"_s);
    assert_true(found != nullptr, "Z. 2130 fehlt im Ablauf"_s);
    if (found == nullptr) {
        return;
    }
    assert_eq(
        LocationDialogueRenderer::color_for_step(found), IngameScreen::CYAN_MESSAGE_COLOR(),
        "Z. 2130 {9F} -- der Port lieferte Hellgruen"_s);
    // Z. 2132-2140 tragen kein eigenes Byte und erben cyan, die Frage
    // hinter dem Wartepunkt eingeschlossen.
    for (String text : array_of<String>({"ERFÜLLEN."_s, "WAS RUFST DU,"_s, "KRISTALL HEILST?"_s})) {
        Ref<LocationDialogueStep> step = _first_line_step(steps, text);
        assert_true(step != nullptr, "\"%s\" fehlt"_s % text);
        if (step != nullptr) {
            assert_eq(
                LocationDialogueRenderer::color_for_step(step), IngameScreen::CYAN_MESSAGE_COLOR(),
                "\"%s\" erbt die Farbe von Z. 2130"_s % text);
        }
    }
}

// Der Ausruf des Spielers unterbricht die cyanfarbene Spanne mit Gelb und
// gibt sie danach zurück — beides in derselben Originalzeile (Z. 2314).
void TestSpecialLocationColours::test_the_shout_is_yellow_inside_a_cyan_block() {
    Ref<SkullKeepCrystalConversation> talk = make<SkullKeepCrystalConversation>(SkullKeepCrystalConversation::CRYSTAL_POSITION, true);
    talk->start();
    for (String letter : array_of<String>({"K"_s, "R"_s, "I"_s, "S"_s})) {
        talk->handle_letter(letter);
    }
    for (String letter : array_of<String>({"W"_s, "O"_s, "R"_s, "T"_s})) {
        talk->handle_shout_letter(letter);
    }
    TypedArray<Ref<LocationDialogueStep>> steps = talk->handle_shout_enter();
    Ref<LocationDialogueStep> before = _first_line_step(steps, "DU BLICKST DEM"_s);
    Ref<LocationDialogueStep> echo = _first_line_step(steps, "\"WORT!\""_s);
    Ref<LocationDialogueStep> after = _first_line_step(steps, "DANN LÄSST DU"_s);
    assert_true(before != nullptr && echo != nullptr && after != nullptr, "der Block ist unvollstaendig"_s);
    if (before == nullptr || echo == nullptr || after == nullptr) {
        return;
    }
    assert_eq(LocationDialogueRenderer::color_for_step(before), IngameScreen::CYAN_MESSAGE_COLOR());
    assert_eq(
        LocationDialogueRenderer::color_for_step(echo), IngameScreen::YELLOW_MESSAGE_COLOR(), "Z. 2314 {9E} -- der eigene Ruf ist gelb"_s);
    assert_eq(
        LocationDialogueRenderer::color_for_step(after), IngameScreen::CYAN_MESSAGE_COLOR(), "dieselbe Zeile schaltet mit {9F} zurueck"_s);
}

// Das falsche Wort bleibt hellgrün (Z. 2322) — hier war der Port schon
// richtig, und der Umbau darf das nicht kippen.
void TestSpecialLocationColours::test_the_wrong_word_stays_light_green() {
    Ref<SkullKeepCrystalConversation> talk = make<SkullKeepCrystalConversation>(SkullKeepCrystalConversation::CRYSTAL_POSITION, true);
    talk->start();
    for (String letter : array_of<String>({"K"_s, "R"_s, "I"_s, "S"_s})) {
        talk->handle_letter(letter);
    }
    for (String letter : array_of<String>({"F"_s, "A"_s, "L"_s, "S"_s})) {
        talk->handle_shout_letter(letter);
    }
    TypedArray<Ref<LocationDialogueStep>> steps = talk->handle_shout_enter();
    for (String text : array_of<String>({"SCHLÄGT MIT"_s, "NICHTS."_s, "DES ERZDÄMONS..."_s})) {
        Ref<LocationDialogueStep> step = _first_line_step(steps, text);
        assert_true(step != nullptr, "\"%s\" fehlt"_s % text);
        if (step != nullptr) {
            assert_eq(LocationDialogueRenderer::color_for_step(step), IngameScreen::LIGHT_GREEN_MESSAGE_COLOR(), "Z. 2322 {99}"_s);
        }
    }
}

// Der Fluch bleibt gelb (Z. 2428), über beide Wartepunkte hinweg.
void TestSpecialLocationColours::test_the_doom_block_stays_yellow_across_both_waits() {
    Ref<SkullKeepCrystalConversation> talk = make<SkullKeepCrystalConversation>(SkullKeepCrystalConversation::CRYSTAL_POSITION, true);
    talk->start();
    for (String letter : array_of<String>({"K"_s, "R"_s, "I"_s, "S"_s})) {
        talk->handle_letter(letter);
    }
    for (String letter : SkullKeepCrystalConversation::DOOM_WORD.split()) {
        talk->handle_shout_letter(letter);
    }
    TypedArray<Ref<LocationDialogueStep>> steps = talk->handle_shout_enter();
    assert_eq(talk->outcome, SkullKeepCrystalConversation::Outcome::DOOM, "TROFNIH muss den Fluch ausloesen"_s);
    for (String text : array_of<String>({"WAS HAST DU"_s, "ABER DU HAST"_s, "FETZEN..."_s})) {
        Ref<LocationDialogueStep> step = _first_line_step(steps, text);
        assert_true(step != nullptr, "\"%s\" fehlt"_s % text);
        if (step != nullptr) {
            assert_eq(
                LocationDialogueRenderer::color_for_step(step), IngameScreen::YELLOW_MESSAGE_COLOR(), "Z. 2428 {9E}, geerbt bis Z. 2453"_s);
        }
    }
}

Ref<LocationDialogueStep> TestSpecialLocationColours::_first_line_step(Array steps, String text) {
    for (Variant step : steps) {
        Ref<LocationDialogueStep> typed = cast<LocationDialogueStep>(step);
        if (typed != nullptr && typed->kind == LocationDialogueStep::Kind::LINE && typed->text == text) {
            return typed;
        }
    }
    return nullptr;
}

// Abweichung Nr. 291 — die freie Texteingabe hat ihre Schablone.
//
// ```
// 2200 A$="":K=0:SYS5681:SYS5681:PRINT"{9E}@@@{05}";
// 2210 PRINT"{C7}{9D}";
// ```
//
// `@` ist Bildschirmcode 0 = das Eingabedreieck, also **drei** Marken in
// Gelb, danach der weisse Cursor. `Kind.TEXT_INPUT` war bis zum 2026-09-09
// der einzige Schritt-Typ ohne `match`-Zweig im Renderer: der Schritt fiel
// durch, und vom Bildschirm kam nichts.
void TestSpecialLocationColours::test_the_free_text_input_shows_its_three_yellow_marks() {
    Ref<IngameScreen> screen = _load_ingame_screen();
    if (screen == nullptr) {
        return;
    }
    Ref<LocationDialogueRenderer> renderer = make<LocationDialogueRenderer>();
    TypedArray<Ref<LocationDialogueStep>> steps = array_of<Ref<LocationDialogueStep>>(
        {LocationDialogueStep::coloured_line("KRISTALL HEILST?"_s, 0x9F),
         LocationDialogueStep::make(LocationDialogueStep::Kind::TEXT_INPUT)});
    Int pause = renderer->render(screen, steps);
    assert_eq(pause, LocationDialogueRenderer::Pause::TEXT_INPUT, "der Schritt muss anhalten, nicht durchfallen"_s);
    assert_eq(LocationDialogueRenderer::TEXT_INPUT_MARK(), "▶▶▶"_s, "Z. 2200 druckt DREI @, nicht eines"_s);
    TypedArray<String> lines = screen->_message_lines;
    assert_true(lines.size() >= 3, "Frage, Leerzeile, Markenzeile"_s);
    if (lines.size() < 3) {
        screen->queue_free();
        return;
    }
    assert_eq(lines[lines.size() - 1], LocationDialogueRenderer::TEXT_INPUT_MARK(), "die unterste Zeile traegt die Schablone"_s);
    assert_eq(lines[lines.size() - 2], ""_s, "SYS5681:SYS5681 -- eine Leerzeile bleibt stehen"_s);
    assert_eq(lines[lines.size() - 3], "KRISTALL HEILST?"_s, "und die Frage darueber bleibt unberuehrt"_s);
    assert_eq(screen->_message_line_colors[lines.size() - 1], IngameScreen::YELLOW_MESSAGE_COLOR(), "{9E} -- die Marken sind gelb"_s);
    screen->queue_free();
}

// Beim Tippen bleiben die drei Marken stehen (Z. 2250 hängt nur an), und
// die Eingabe dahinter ist weiss (`{05}` in Z. 2200).
void TestSpecialLocationColours::test_the_typed_shout_grows_behind_the_marks() {
    Ref<IngameScreen> screen = _load_ingame_screen();
    if (screen == nullptr) {
        return;
    }
    Ref<LocationDialogueRenderer> renderer = make<LocationDialogueRenderer>();
    TypedArray<Ref<LocationDialogueStep>> steps =
        array_of<Ref<LocationDialogueStep>>({LocationDialogueStep::make(LocationDialogueStep::Kind::TEXT_INPUT)});
    renderer->render(screen, steps);
    Int line_count = screen->_message_lines.size();
    screen->update_input_prompt(
        LocationDialogueRenderer::TEXT_INPUT_MARK(), "HINFORT"_s,
        C64Palette::petscii(LocationDialogueRenderer::TEXT_INPUT_MARK_COLOR_CODE));
    assert_eq(screen->_message_lines.size(), line_count, "Z. 2250 haengt an, es faengt keine neue Zeile an"_s);
    assert_eq(screen->_message_lines[screen->_message_lines.size() - 1], "▶▶▶HINFORT"_s);
    assert_eq(
        screen->_message_line_colors[screen->_message_lines.size() - 1], IngameScreen::YELLOW_MESSAGE_COLOR(),
        "die Marken bleiben gelb, das Getippte dahinter ist weiss"_s);
    screen->queue_free();
}

Ref<IngameScreen> TestSpecialLocationColours::_load_ingame_screen() {
    Ref<PackedScene> packed = cast<PackedScene>(load("res://scenes/ui/ingame_screen.tscn"_s));
    assert_true(packed != nullptr, "ingame_screen.tscn konnte nicht geladen werden"_s);
    if (packed == nullptr) {
        return nullptr;
    }
    Ref<IngameScreen> screen = cast<IngameScreen>(packed->instantiate());
    assert_true(screen != nullptr, "ingame_screen.tscn hat kein IngameScreen-Skript"_s);
    cast<SceneTree>(Engine::get_main_loop())->root->add_child(screen);
    if (!screen->is_node_ready()) {
        screen->propagate_notification(Node::NOTIFICATION_READY);
    }
    return screen;
}

static const ClassBinder<TestSpecialLocationColours> binder_TestSpecialLocationColours(
    "TestSpecialLocationColours", "res://tests/test_special_location_colours.gd", [](ClassInfo& c) {
        c.test(
            "test_the_petscii_colour_table_matches_the_measured_entries",
            &TestSpecialLocationColours::test_the_petscii_colour_table_matches_the_measured_entries);
        c.test("test_a_non_colour_byte_is_reported_as_such", &TestSpecialLocationColours::test_a_non_colour_byte_is_reported_as_such);
        c.test("test_the_control_byte_beats_the_role", &TestSpecialLocationColours::test_the_control_byte_beats_the_role);
        c.test(
            "test_a_block_carries_one_byte_for_all_its_lines",
            &TestSpecialLocationColours::test_a_block_carries_one_byte_for_all_its_lines);
        c.test("test_three_refusals_in_three_colours", &TestSpecialLocationColours::test_three_refusals_in_three_colours);
        c.test("test_raising_the_shard_speaks_in_cyan", &TestSpecialLocationColours::test_raising_the_shard_speaks_in_cyan);
        c.test("test_the_shout_is_yellow_inside_a_cyan_block", &TestSpecialLocationColours::test_the_shout_is_yellow_inside_a_cyan_block);
        c.test("test_the_wrong_word_stays_light_green", &TestSpecialLocationColours::test_the_wrong_word_stays_light_green);
        c.test(
            "test_the_doom_block_stays_yellow_across_both_waits",
            &TestSpecialLocationColours::test_the_doom_block_stays_yellow_across_both_waits);
        c.test(
            "test_the_free_text_input_shows_its_three_yellow_marks",
            &TestSpecialLocationColours::test_the_free_text_input_shows_its_three_yellow_marks);
        c.test("test_the_typed_shout_grows_behind_the_marks", &TestSpecialLocationColours::test_the_typed_shout_grows_behind_the_marks);
    });

}  // namespace ddd
