// Uebersetzt aus tests/test_inline_input_cursor.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/dialogue/location_dialogue_renderer.h"
#include "game/dialogue/location_dialogue_step.h"
#include "game/herbalist/herbalist_catalog.h"
#include "game/herbalist/herbalist_conversation.h"
#include "game/merchant/merchant_catalog.h"
#include "game/merchant/merchant_data.h"
#include "game/quests/npc_keyword_conversation.h"
#include "game/ui/ddd_bitmap_label.h"
#include "game/ui/ingame_screen.h"

namespace ddd {

// Abweichung Nr. 244: der Eingabecursor steht im Original an ZWEI Stellen,
// und der Port hat lange nur eine nachgebildet.
//
//     GOSUB970   `PRINT"KAUFEN? ";:GOSUB970`            (`twne` Z. 1003)
//                Z. 970 druckt `PRINT" {05}{C7}{9D}";` -- ein Leerzeichen
//                im PRINT der Frage, ein ZWEITES aus dem Unterprogramm.
//     inline     `PRINT"KAUFEN? (B-I) {05}{C7}{9D}";`   (`twnd` Z. 2022)
//                kein GOSUB970 -- NUR das eine Leerzeichen im Literal.
//
// **Warum diese Suite auf der Renderer-Ebene prueft und nicht auf der
// Schrittebene.** Die Gespraechssuiten pruefen `LocationDialogueStep`, und
// dort sieht eine Zeile mit einem Leerzeichen gleich aus, egal welche der
// beiden Formen dahintersteht: das zweite entsteht erst in
// `IngameScreen.begin_inline_input()`. Bis zum 2026-09-02 hat **kein
// einziger Test im Projekt** diese Funktion aufgerufen -- deshalb konnte
// weder die Doppelung hier noch die Kompensation aus Nr. 214.3 auffallen.
class TestInlineInputCursor : public McpTestSuite {
    DDD_CLASS(TestInlineInputCursor, McpTestSuite)
public:
    String suite_name() override;
    Ref<IngameScreen> _screen();
    String _last_line(Ref<IngameScreen> screen);
    Ref<IngameScreen> _render(TypedArray<Ref<LocationDialogueStep>> steps);
    void test_a_gosub970_question_gets_a_second_space();
    void test_an_inline_cursor_question_keeps_its_single_space();
    void test_the_two_forms_differ_by_exactly_one_space();
    Ref<NpcKeywordConversation> _merchant_talk(String merchant_id);
    TypedArray<Ref<LocationDialogueStep>> _type(Ref<NpcKeywordConversation> conversation, String word);
    void test_the_buy_or_sell_question_keeps_one_space();
    void test_the_offer_question_keeps_one_space();
    void test_the_sell_question_keeps_one_space();
    void test_the_price_confirmation_gets_its_space_from_the_renderer();
    void test_the_herbalist_offer_question_keeps_one_space();
};

String TestInlineInputCursor::suite_name() {
    return "inline_input_cursor"_s;
}

Ref<IngameScreen> TestInlineInputCursor::_screen() {
    Ref<PackedScene> packed = cast<PackedScene>(load("res://scenes/ui/ingame_screen.tscn"_s));
    assert_true(packed != nullptr, "ingame_screen.tscn konnte nicht geladen werden"_s);
    Ref<IngameScreen> scene = cast<IngameScreen>(packed->instantiate());
    assert_true(scene != nullptr, "ingame_screen.tscn hat kein IngameScreen-Skript"_s);
    cast<SceneTree>(Engine::get_main_loop())->root->add_child(scene);
    // NOTIFICATION_READY von Hand: `add_child()` stellt sie nicht selbst zu.
    // Godot tut das im naechsten Frame, und der headless-Ersatzlaeufer
    // arbeitet alle Suiten in `_initialize()` ab, ohne einen einzigen
    // Frame -- jedes `@onready`-Feld der Szene bliebe null (2026-09-07
    // gemessen). Im EDITOR stellt `add_child()` READY dagegen SOFORT zu --
    // dort liefe `_ready()` sonst ein zweites Mal (am 2026-09-07 gemessen:
    // `is_node_ready()` ist direkt hinter `add_child()` schon wahr). Daher
    // die Abfrage davor.
    if (!scene->is_node_ready()) {
        scene->propagate_notification(Node::NOTIFICATION_READY);
    }
    return scene;
}

// Die unterste beschriebene Zeile des Textfensters -- das, was der Spieler
// vor dem Eingabecursor sieht.
String TestInlineInputCursor::_last_line(Ref<IngameScreen> screen) {
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(screen->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    assert_true(label != nullptr, "MessageLabel fehlt"_s);
    // `IngameScreen` haengt beim Zeichnen `CURSOR_FOLLOWUP_GLYPH` an die
    // Wartezeile (das blinkende Zeichen aus `{C7}`). Es gehoert nicht zum
    // Text und wird hier abgeschnitten -- geprueft wird das Leerzeichen
    // DAVOR.
    // Wachposten. Im headless-Ersatzlaeufer bleibt das Label leer -- ohne
    // diese Zusicherung saehe eine kaputte Zusicherung genauso aus wie
    // eine fehlende Zeichenumgebung.
    assert_true(
        !label->text.strip_edges().is_empty(),
        "MessageLabel ist leer -- der IngameScreen zeichnet hier nicht "_s + "(headless-Ersatzlaeufer). Diese Suite braucht den Editor."_s);
    PackedStringArray lines = label->text.split("\n"_s);
    for (Int index = lines.size() - 1; index > -1; --index) {
        String line = lines[index];
        if (line.strip_edges().is_empty()) {
            continue;
        }
        if (line.ends_with(IngameScreen::CURSOR_FOLLOWUP_GLYPH)) {
            line = line.substr(0, line.length() - 1);
        }
        return line;
    }
    return ""_s;
}

Ref<IngameScreen> TestInlineInputCursor::_render(TypedArray<Ref<LocationDialogueStep>> steps) {
    Ref<IngameScreen> screen = _screen();
    Ref<LocationDialogueRenderer> renderer = make<LocationDialogueRenderer>();
    renderer->render(screen, steps);
    return screen;
}

// ----- Die beiden Formen -----

// `twne` Z. 1003: die Frage traegt ihr eigenes Leerzeichen, Z. 970 schiebt
// ein zweites nach. Auf dem Schirm stehen zwei.
void TestInlineInputCursor::test_a_gosub970_question_gets_a_second_space() {
    TypedArray<Ref<LocationDialogueStep>> steps = array_of<Ref<LocationDialogueStep>>(
        {LocationDialogueStep::line("KAUFEN? "_s),
         LocationDialogueStep::make(LocationDialogueStep::Kind::ASK, LocationDialogueStep::ASK_YES_NO)});
    assert_eq(_last_line(_render(steps)), "KAUFEN?  "_s);
}

// `twnd` Z. 2022: der Cursor steht inline, es gibt kein `GOSUB970`. Auf
// dem Schirm steht genau EIN Leerzeichen.
void TestInlineInputCursor::test_an_inline_cursor_question_keeps_its_single_space() {
    TypedArray<Ref<LocationDialogueStep>> steps = array_of<Ref<LocationDialogueStep>>(
        {LocationDialogueStep::line("KAUFEN? (B-I) "_s), LocationDialogueStep::ask_inline("BCDEFHI"_s)});
    assert_eq(_last_line(_render(steps)), "KAUFEN? (B-I) "_s);
}

// Bewegliches Pruefmass: derselbe Text, beide Formen, ein Zeichen
// Unterschied. Ohne diesen Vergleich koennte jede der beiden Zusicherungen
// auch mit einer falschen Umsetzung gruen sein.
void TestInlineInputCursor::test_the_two_forms_differ_by_exactly_one_space() {
    TypedArray<Ref<LocationDialogueStep>> mit_gosub = array_of<Ref<LocationDialogueStep>>(
        {LocationDialogueStep::line("WAS WILLST DU? "_s), LocationDialogueStep::make(LocationDialogueStep::Kind::ASK, "ABCD"_s)});
    TypedArray<Ref<LocationDialogueStep>> inline_ =
        array_of<Ref<LocationDialogueStep>>({LocationDialogueStep::line("WAS WILLST DU? "_s), LocationDialogueStep::ask_inline("ABCD"_s)});
    String a = _last_line(_render(mit_gosub));
    String b = _last_line(_render(inline_));
    assert_eq(a.length() - b.length(), 1, "'%s' gegen '%s'"_s % array({a, b}));
    assert_eq(a, b + " "_s);
}

// ----- Die vier Stellen, die im Original inline stehen -----
// Z. 980 (12 Treiber), 2001/2041, 2022/2053 und 2105 (8 Treiber) drucken
// den Cursor selbst. Geprueft wird am gerenderten Bild, nicht am Quelltext:
// jede der vier Fragen darf nach dem Rendern GENAU EIN Leerzeichen hinter
// ihrem Fragezeichen tragen.

// Baut das Haendlergespraech wie CityController._begin_npc_keyword_conversation().
Ref<NpcKeywordConversation> TestInlineInputCursor::_merchant_talk(String merchant_id) {
    Ref<GameStateData> state = make<GameStateData>();
    state->begin_new_game();
    state->character->character_name = "TESTHELD"_s;
    state->character->charisma = 12;
    state->character->gold = 1000;
    Ref<MerchantData> merchant = MerchantCatalog::get_merchant(merchant_id);
    assert_true(merchant != nullptr, "Haendler %s fehlt im Katalog"_s % merchant_id);
    Ref<NpcKeywordConversation> conversation = make<NpcKeywordConversation>(
        merchant_id, merchant->location_id, merchant->display_name, state->character, state,
        array_of<String>({"DER WAFFEN-"_s, "SCHMIED"_s}), false, array_of<String>({"DU SPRICHST"_s, "DEN WAFFEN-"_s, "SCHMIED AN."_s}));
    // Ohne festen Wurf waere jeder Test ein Muenzwurf (Z. 298).
    conversation->self_introduction_chance = 0.0;
    conversation->attach_merchant(merchant);
    return conversation;
}

TypedArray<Ref<LocationDialogueStep>> TestInlineInputCursor::_type(Ref<NpcKeywordConversation> conversation, String word) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    for (Int index = 0, index_end = word.length(); index < index_end; ++index) {
        steps = conversation->handle_letter(word.substr(index, 1));
    }
    return steps;
}

// Z. 980 `PRINT"VERKAUFEN? {05}{C7}{9D}";` -- kein GOSUB980-Leerzeichen
// davor, weil Z. 980 den Cursor selbst druckt.
void TestInlineInputCursor::test_the_buy_or_sell_question_keeps_one_space() {
    Ref<NpcKeywordConversation> conversation = _merchant_talk("trisdic_weaponsmith"_s);
    conversation->start();
    assert_eq(_last_line(_render(_type(conversation, "WAFF"_s))), "VERKAUFEN? "_s);
}

// Z. 2022 `PRINT"KAUFEN? (B-I) {05}{C7}{9D}";`. Der Ruestungsmacher
// (B-I) hat keine `GOSUB960`-Umbrueche in seiner Liste -- beim
// Waffenschmied (B-P) haelt das Rendern zweimal an, was hier nur den
// Aufbau verlaengern wuerde.
void TestInlineInputCursor::test_the_offer_question_keeps_one_space() {
    Ref<NpcKeywordConversation> conversation = _merchant_talk("trisdic_armorer"_s);
    conversation->start();
    _type(conversation, "RUES"_s);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_merchant_buy_or_sell(true);
    assert_eq(_last_line(_render(steps)), "KAUFEN? (B-I) "_s);
}

// Z. 2001 `PRINT"UND WAS? (B-I) {05}{C7}{9D}";` -- der Verkauf zeigt keine
// Liste, die Frage steht allein.
void TestInlineInputCursor::test_the_sell_question_keeps_one_space() {
    Ref<NpcKeywordConversation> conversation = _merchant_talk("trisdic_armorer"_s);
    conversation->start();
    _type(conversation, "RUES"_s);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_merchant_buy_or_sell(false);
    assert_eq(_last_line(_render(steps)), "UND WAS? (B-I) "_s);
}

// **Die Gegenprobe im selben Gespraech.** Z. 2011
// `PRINT"STÜCKE, OK?";:GOSUB970` hat KEINEN inline-Cursor -- dort muss das
// Leerzeichen vom Renderer kommen, und es ist genau eines. Ohne diesen
// Fall bewiese die Suite nur, dass irgendwo ein Leerzeichen fehlt.
void TestInlineInputCursor::test_the_price_confirmation_gets_its_space_from_the_renderer() {
    Ref<NpcKeywordConversation> conversation = _merchant_talk("trisdic_armorer"_s);
    conversation->start();
    _type(conversation, "RUES"_s);
    conversation->handle_merchant_buy_or_sell(true);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_merchant_item_letter("C"_s);
    assert_eq(_last_line(_render(steps)), "ES DIR, OK? "_s);
}

// Z. 2105 `PRINT"WAS WILLST DU? {05}{C7}{9D}";` -- die vierte Stelle, im
// Kraeuterhaendler statt im Haendler.
void TestInlineInputCursor::test_the_herbalist_offer_question_keeps_one_space() {
    Ref<CharacterData> character = make<CharacterData>();
    character->character_name = "TESTHELD"_s;
    character->gold = 1000;
    Ref<HerbalistConversation> conversation = make<HerbalistConversation>();
    conversation->character_override = character;
    conversation->start(HerbalistCatalog::get_for_city("trisdic"_s));
    assert_eq(_last_line(_render(conversation->offer_steps())), "WAS WILLST DU? "_s);
}

static const ClassBinder<TestInlineInputCursor> binder_TestInlineInputCursor(
    "TestInlineInputCursor", "res://tests/test_inline_input_cursor.gd", [](ClassInfo& c) {
        c.test("test_a_gosub970_question_gets_a_second_space", &TestInlineInputCursor::test_a_gosub970_question_gets_a_second_space);
        c.test(
            "test_an_inline_cursor_question_keeps_its_single_space",
            &TestInlineInputCursor::test_an_inline_cursor_question_keeps_its_single_space);
        c.test("test_the_two_forms_differ_by_exactly_one_space", &TestInlineInputCursor::test_the_two_forms_differ_by_exactly_one_space);
        c.test("test_the_buy_or_sell_question_keeps_one_space", &TestInlineInputCursor::test_the_buy_or_sell_question_keeps_one_space);
        c.test("test_the_offer_question_keeps_one_space", &TestInlineInputCursor::test_the_offer_question_keeps_one_space);
        c.test("test_the_sell_question_keeps_one_space", &TestInlineInputCursor::test_the_sell_question_keeps_one_space);
        c.test(
            "test_the_price_confirmation_gets_its_space_from_the_renderer",
            &TestInlineInputCursor::test_the_price_confirmation_gets_its_space_from_the_renderer);
        c.test(
            "test_the_herbalist_offer_question_keeps_one_space", &TestInlineInputCursor::test_the_herbalist_offer_question_keeps_one_space);
    });

}  // namespace ddd
