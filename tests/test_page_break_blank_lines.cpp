// Uebersetzt aus tests/test_page_break_blank_lines.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/dialogue/location_dialogue_step.h"
#include "game/locations/skull_keep_credits.h"
#include "game/locations/skull_keep_crystal_conversation.h"
#include "game/quests/npc_keyword_conversation.h"
#include "game/quests/npc_keyword_conversation_state.h"

namespace ddd {

// Abweichung Nr. 270: die Leerzeile HINTER dem Seitenumbruch.
//
// Der Seitenumbruch des Originals ist `GOSUB960`:
//
//     960 SYS5681:PRINTSPC(15)"{05}{C7}{9D}{99}";:POKE198,0:WAIT198,1:PRINT" {13}":SYS5681:RETURN
//
// Er bricht um, setzt die Wartemarke, wartet, loescht sie und bricht
// **einmal** um. Die Wartezeile bleibt als eine Leerzeile stehen -- der
// Cursor steht danach schon auf einer frischen Zeile. Ob eine ZWEITE folgt,
// entscheidet allein die fortsetzende Zeile: nur wenn die mit einem eigenen
// `SYS5681` anfaengt.
//
// Gemessen ueber alle zwoelf Ortstreiber beider Auflagen
// (`tools/audit_page_break_blank_lines.py`): **12 von 146 Stellen**. Sieben
// davon sind derselbe Warenkatalog (`twnd`-`twnj` Z. 2051), zwei stehen in
// `twno` (Z. 2042 und Z. 2212) -- geprueft in
// `test_merchant_conversation.gd` bzw. `test_fire_castle_conversation.gd`.
//
// Die uebrigen drei stehen in `data/quests/dialogue_rules.json` und werden
// hier geprueft:
//
//   twnc Z. 1061   Kartograf Burg Corollus      eine Leerzeile
//   twnh Z. 1140   Ruestungsquiz Damraskan      ZWEI Leerzeilen
//   twnk Z. 2842   Garthim, der Name des Boesen eine Leerzeile
//
// Bis zum 2026-09-07 setzte der Port die Leerzeile bedingungslos im
// Tastendruck (`_handle_page_key_input()` in sechs Controllern) -- an 134
// von 146 Stellen eine Zeile zu viel. Sie gehoert an die Schrittliste des
// Gespraechs, weil sie eine Eigenschaft der fortsetzenden Originalzeile ist
// und nicht des Wartepunkts.
//
// **Die Zuordnung Regel -> Originalzeile rechnet
// `tools/city_dialogue/apply_page_break_blank_lines.py`** aus der
// `source_reference` jeder Regel; von Hand getippt ist hier nichts.
class TestPageBreakBlankLines : public McpTestSuite {
    DDD_CLASS(TestPageBreakBlankLines, McpTestSuite)
public:
    String suite_name() override;
    Ref<GameStateData> _state(Int gold = 1000);
    TypedArray<Ref<LocationDialogueStep>> _type_keyword(Ref<NpcKeywordConversation> conversation, String keyword);
    TypedArray<String> _texts(TypedArray<Ref<LocationDialogueStep>> steps);
    Int _blanks_after_wait(TypedArray<Ref<LocationDialogueStep>> steps, Int occurrence);
    Int _wait_count(TypedArray<Ref<LocationDialogueStep>> steps);
    void test_the_cartographer_first_page_break_has_a_blank_line_and_the_second_none();
    void test_the_cartographer_second_page_break_is_followed_by_its_line();
    void test_the_armour_quiz_lead_in_has_two_blank_lines();
    void test_only_the_fourth_page_break_of_the_evil_name_has_a_blank_line();
    void test_the_blank_line_sits_behind_the_word_rueckwaerts();
    void test_an_ordinary_page_break_carries_no_blank_line();
    void test_exactly_two_rules_carry_blank_lines_after_a_page_break();
    void _collect_blank_line_fields(Variant node, String rule_id, TypedArray<String> found);
    void test_no_controller_pushes_a_blank_line_at_the_page_key();
    void test_the_skull_keep_credits_wait_in_the_corner();
    void test_the_crystal_conversation_waits_in_the_corner();
};

String TestPageBreakBlankLines::suite_name() {
    return "page_break_blank_lines"_s;
}

Ref<GameStateData> TestPageBreakBlankLines::_state(Int gold) {
    Ref<GameStateData> state = make<GameStateData>();
    state->begin_new_game();
    state->character->character_name = "TESTHELD"_s;
    state->character->gold = gold;
    return state;
}

TypedArray<Ref<LocationDialogueStep>> TestPageBreakBlankLines::_type_keyword(Ref<NpcKeywordConversation> conversation, String keyword) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    for (String letter : keyword) {
        steps = conversation->handle_letter(letter);
    }
    return steps;
}

TypedArray<String> TestPageBreakBlankLines::_texts(TypedArray<Ref<LocationDialogueStep>> steps) {
    TypedArray<String> out;
    for (Ref<LocationDialogueStep> step : steps) {
        if (step->kind == LocationDialogueStep::Kind::LINE) {
            out.append(step->text);
        }
    }
    return out;
}

// Wie viele `BLANK` unmittelbar hinter dem `index`-ten `WAIT` stehen.
// Gibt -1 zurueck, wenn es so viele Wartepunkte gar nicht gibt -- ein Test,
// der auf einer fehlenden Stelle misst, soll scheitern und nicht 0 melden.
Int TestPageBreakBlankLines::_blanks_after_wait(TypedArray<Ref<LocationDialogueStep>> steps, Int occurrence) {
    Int seen = 0;
    for (Int index = 0, index_end = steps.size(); index < index_end; ++index) {
        if (steps[index]->kind != LocationDialogueStep::Kind::WAIT) {
            continue;
        }
        if (seen != occurrence) {
            seen += 1;
            continue;
        }
        Int blanks = 0;
        Int cursor = index + 1;
        while (cursor < steps.size() && steps[cursor]->kind == LocationDialogueStep::Kind::BLANK) {
            blanks += 1;
            cursor += 1;
        }
        return blanks;
    }
    return -1;
}

Int TestPageBreakBlankLines::_wait_count(TypedArray<Ref<LocationDialogueStep>> steps) {
    Int count = 0;
    for (Ref<LocationDialogueStep> step : steps) {
        if (step->kind == LocationDialogueStep::Kind::WAIT) {
            count += 1;
        }
    }
    return count;
}

// --- twnc Z. 1061: der Kartograf von Burg Corollus ---

// Die Werbeadresse des Autors. Zwei Seitenumbrueche, und nur der erste
// traegt eine Leerzeile:
//
//     1061 SYS5681:PRINT"AN DEN AUTOR:{13}":GOSUB960:SYS5681:PRINT"{05}GERMAN DESIGN{13}
//     1065 GOSUB960:PRINT"DU BEKOMMST DANN{13}":…
//
// Z. 1061 setzt hinter den Umbruch ein eigenes `SYS5681`, Z. 1065 druckt
// sofort. Ein Bau, der die Leerzeile pauschal setzt, ist an einer der
// beiden Stellen falsch -- egal wie er sich entscheidet.
void TestPageBreakBlankLines::test_the_cartographer_first_page_break_has_a_blank_line_and_the_second_none() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation =
        make<NpcKeywordConversation>("castle_cartographer_01"_s, "castle"_s, "Zeichner"_s, state->character, state);
    conversation->start();
    _type_keyword(conversation, "KART"_s);
    // Z. 1053 (`KAUFEN?`) und Z. 1058 (`TROTZDEM WELCHE / KAUFEN?`) sind zwei
    // J/N-Gates; die Werbeadresse steht erst dahinter (Z. 1060-1066).
    conversation->handle_yes_no(true);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_yes_no(true);
    assert_eq(_wait_count(steps), 2, "Z. 1061 und Z. 1065: %s"_s % array({_texts(steps)}));
    assert_eq(_blanks_after_wait(steps, 0), 1, "Z. 1061 setzt hinter GOSUB960 ein eigenes SYS5681"_s);
    assert_eq(_blanks_after_wait(steps, 1), 0, "Z. 1065 druckt sofort weiter -- hier gehoert KEINE Leerzeile hin"_s);
}

// Und die Zeile dahinter steht wirklich da: ohne diese Probe waere der Test
// oben auch dann gruen, wenn hinter dem zweiten Umbruch gar nichts mehr
// kaeme.
void TestPageBreakBlankLines::test_the_cartographer_second_page_break_is_followed_by_its_line() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation =
        make<NpcKeywordConversation>("castle_cartographer_01"_s, "castle"_s, "Zeichner"_s, state->character, state);
    conversation->start();
    _type_keyword(conversation, "KART"_s);
    conversation->handle_yes_no(true);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_yes_no(true);
    Int seen = 0;
    for (Int index = 0, index_end = steps.size(); index < index_end; ++index) {
        if (steps[index]->kind != LocationDialogueStep::Kind::WAIT) {
            continue;
        }
        seen += 1;
        if (seen < 2) {
            continue;
        }
        assert_eq(steps[index + 1]->kind, LocationDialogueStep::Kind::LINE);
        assert_eq(steps[index + 1]->text, "DU BEKOMMST DANN"_s, "Z. 1065"_s);
        return;
    }
    assert_true(false, "der zweite Seitenumbruch fehlt"_s);
}

// --- twnh Z. 1140: das Ruestungsquiz von Damraskan ---

// Zwei Leerzeilen -- aber sie gehoeren NICHT dem Umbruch:
//
//     1140 SYS5681:PRINT"KÄMPFER BIST.{13}":GOSUB960:FORI=0TO2:SYS5681:SYS5681
//     1142 PRINT"{99}WIEVIELE ERFAH-{13}":…
//     1160 IFJ=12+6*ITHENNEXT:GOTO1170
//
// Die beiden `SYS5681` stehen hinter dem SCHLEIFENKOPF. `NEXT` springt
// hinter das `FOR` zurueck, also laufen sie vor JEDER der drei Fragen,
// waehrend `GOSUB960` nur einmal kommt.
// `NpcKeywordConversation._current_quiz_prompt()` baut sie deshalb seit
// Abweichung Nr. 214.4 dort nach, wo sie hingehoeren -- und `twnh` Z. 1140
// steht in der Ausnahmeliste von
// `tools/city_dialogue/apply_page_break_blank_lines.py`.
//
// Damit ist die Stelle die schaerfste Probe auf Nr. 270: bis zum
// 2026-09-07 standen hier DREI Leerzeilen (zwei richtige plus die pauschale
// des Ortscontrollers), und ein Eintrag am Umbruch haette vier daraus
// gemacht. Beide Fehler faengt dieses Pruefmass.
void TestPageBreakBlankLines::test_the_armour_quiz_lead_in_has_two_blank_lines() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation =
        make<NpcKeywordConversation>("damraskan_armorer_01"_s, "damraskan"_s, "Ruestungsmacher"_s, state->character, state);
    conversation->start();
    _type_keyword(conversation, "HELD"_s);
    assert_eq(conversation->state->mode, NpcKeywordConversationState::Mode::QUIZ_CONFIRM);
    TypedArray<Ref<LocationDialogueStep>> steps = conversation->handle_yes_no(true);
    assert_eq(_wait_count(steps), 1, "Z. 1140: genau ein GOSUB960"_s);
    assert_eq(_blanks_after_wait(steps, 0), 2, "Z. 1140: genau zwei Leerzeilen -- aus dem Schleifenrumpf, nicht aus dem Umbruch"_s);
    // Und dahinter faengt der Vorspann an, nicht noch eine Leerzeile.
    TypedArray<Int> kinds;
    for (Ref<LocationDialogueStep> step : steps) {
        kinds.append(step->kind);
    }
    Int wait = kinds.find(LocationDialogueStep::Kind::WAIT);
    assert_eq(steps[wait + 3]->kind, LocationDialogueStep::Kind::LINE);
    assert_eq(steps[wait + 3]->text, "WIEVIELE ERFAH-"_s, "Z. 1142"_s);
}

// --- twnk Z. 2842: Garthim und der Name des Boesen ---

// Sechs Seitenumbrueche in einer Regel, und nur der vierte traegt eine
// Leerzeile:
//
//     2840 …:PRINT"KRISTALL HEILST.{13}":GOSUB960:PRINT"ABER RUFE IHN{13}
//     2842 SYS5681:PRINT"{05}RÜCKWÄRTS{99}!{13}":GOSUB960
//     2844 SYS5681:PRINT"DIES HEILT DEN{13}":…
//
// Z. 2840 druckt sofort weiter, Z. 2842 endet auf dem Umbruch und laesst
// Z. 2844 mit einem eigenen `SYS5681` anfangen. Dieselbe Zeile traegt auch
// die einzige Farbumschaltung mitten im Text (`messages_emphasis`).
void TestPageBreakBlankLines::test_only_the_fourth_page_break_of_the_evil_name_has_a_blank_line() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation =
        make<NpcKeywordConversation>("white_circle_garthim"_s, "white_circle"_s, "Garthim"_s, state->character, state);
    conversation->start();
    TypedArray<Ref<LocationDialogueStep>> steps = _type_keyword(conversation, "BOES"_s);
    assert_eq(_wait_count(steps), 6, "Z. 2826/2832/2840/2842/2852/2856"_s);
    for (Int occurrence = 0; occurrence < 6; ++occurrence) {
        Int expected = occurrence == 3 ? 1 : 0;
        assert_eq(
            _blanks_after_wait(steps, occurrence), expected, "Umbruch %d: %d Leerzeile(n) erwartet"_s % array({occurrence + 1, expected}));
    }
}

// Die Zuordnung haengt daran, dass der vierte Umbruch wirklich der aus
// Z. 2842 ist -- der mit "RÜCKWÄRTS". Verschiebt sich der Text, verschiebt
// sich sonst unbemerkt auch die Leerzeile.
void TestPageBreakBlankLines::test_the_blank_line_sits_behind_the_word_rueckwaerts() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation =
        make<NpcKeywordConversation>("white_circle_garthim"_s, "white_circle"_s, "Garthim"_s, state->character, state);
    conversation->start();
    TypedArray<Ref<LocationDialogueStep>> steps = _type_keyword(conversation, "BOES"_s);
    for (Int index = 0, index_end = steps.size(); index < index_end; ++index) {
        if (steps[index]->kind != LocationDialogueStep::Kind::LINE) {
            continue;
        }
        if (!steps[index]->text.contains("RÜCKWÄRTS"_s)) {
            continue;
        }
        assert_eq(steps[index + 1]->kind, LocationDialogueStep::Kind::WAIT, "Z. 2842 endet auf GOSUB960"_s);
        assert_eq(steps[index + 2]->kind, LocationDialogueStep::Kind::BLANK, "Z. 2844 beginnt mit SYS5681"_s);
        assert_eq(steps[index + 3]->kind, LocationDialogueStep::Kind::LINE);
        assert_eq(steps[index + 3]->text, "DIES HEILT DEN"_s, "Z. 2844"_s);
        return;
    }
    assert_true(false, "die Zeile mit RÜCKWÄRTS fehlt: %s"_s % array({_texts(steps)}));
}

// --- Die Gegenprobe: der Normalfall ist KEINE Leerzeile ---

// 134 der 146 Umbrueche tragen keine. Ohne diese Probe waere jeder Test
// oben auch dann gruen, wenn der Port die Leerzeile wieder pauschal setzte
// -- das war der Zustand bis zum 2026-09-07, und kein einziges Pruefmass
// des Baumes hat ihn gesehen.
void TestPageBreakBlankLines::test_an_ordinary_page_break_carries_no_blank_line() {
    Ref<GameStateData> state = _state();
    Ref<NpcKeywordConversation> conversation =
        make<NpcKeywordConversation>("white_circle_garthim"_s, "white_circle"_s, "Garthim"_s, state->character, state);
    conversation->start();
    TypedArray<Ref<LocationDialogueStep>> steps = _type_keyword(conversation, "BOES"_s);
    Int without = 0;
    for (Int occurrence = 0, occurrence_end = _wait_count(steps); occurrence < occurrence_end; ++occurrence) {
        if (_blanks_after_wait(steps, occurrence) == 0) {
            without += 1;
        }
    }
    assert_eq(without, 5, "fuenf der sechs Umbrueche dieser Regel haben keine Leerzeile"_s);
}

// Und der Bestand: genau ZWEI Regeln der ganzen Datei tragen ueberhaupt
// Leerzeilen -- die dritte Stelle (`twnh` Z. 1140) gehoert dem
// Schleifenrumpf und steht in der Ausnahmeliste des Werkzeugs. Waechst die
// Zahl, ohne dass jemand sie am Original gemessen hat, faellt das hier auf.
void TestPageBreakBlankLines::test_exactly_two_rules_carry_blank_lines_after_a_page_break() {
    String raw = FileAccess::get_file_as_string("res://data/quests/dialogue_rules.json"_s);
    assert_false(raw.is_empty(), "dialogue_rules.json ist lesbar"_s);
    Variant parsed = JSON::parse_string(raw);
    assert_true(is<Dictionary>(parsed), "dialogue_rules.json ist gueltiges JSON"_s);
    TypedArray<String> found;
    _collect_blank_line_fields(parsed.to<Dictionary>().get("dialogue_rules"_s, Array()), ""_s, found);
    found.sort();
    assert_eq(
        found, array({"castle_cartographer_01_kart_dann_schick_doch"_s, "white_circle_garthim_boes_der_name_des"_s}),
        "gemessen mit tools/audit_page_break_blank_lines.py: 12 von 146 Stellen, zwei davon hier"_s);
}

void TestPageBreakBlankLines::_collect_blank_line_fields(Variant node, String rule_id, TypedArray<String> found) {
    if (is<Dictionary>(node)) {
        Dictionary mapping = node.to<Dictionary>();
        String current = to_string(mapping.get("dialogue_rule_id"_s, rule_id));
        for (Variant key : mapping.keys()) {
            if (to_string(key).ends_with("_page_break_blank_lines"_s)) {
                if (!found.has(current)) {
                    found.append(current);
                }
            } else {
                _collect_blank_line_fields(mapping[key], current, found);
            }
        }
    } else if (is<Array>(node)) {
        for (Variant item : node.to<Array>()) {
            _collect_blank_line_fields(item, rule_id, found);
        }
    }
}

// --- Die Stelle, an der die Leerzeile NICHT mehr steht ---

// Bis zum 2026-09-07 setzten sechs Controller die Leerzeile im Tastendruck
// selbst: vier `_handle_page_key_input()` (Stadt, Druidenhuette,
// Magierorden, Burg Fulgar) und zwei Zweige des SkullKeepControllers. Damit
// stand sie an ALLEN 146 Umbruechen -- an 134 eine zu viel.
//
// Kein einziges Pruefmass des Baumes hat das je gesehen: die Schrittlisten
// der Gespraechsklassen kennen den Controller nicht, und ihre Tests wurden
// deshalb von der Rueckkehr der pauschalen Zeile nicht rot. Genau diese
// Luecke schliesst dieses Pruefmass -- es liest die Quelle, weil es um eine
// Stelle geht, die es nicht mehr geben darf.
//
// `CityController` traegt `class_name` und wird vom MCP-Ersatzlaeufer
// zeitweise als Placeholder gehalten; die Quelle zu lesen ist im Baum die
// uebliche Antwort darauf (siehe `test_peep_show.gd`).
void TestPageBreakBlankLines::test_no_controller_pushes_a_blank_line_at_the_page_key() {
    Dictionary places = dict(
        {{"res://scripts/cities/city_controller.gd"_s, array({"func _handle_page_key_input("_s})},
         {"res://scripts/locations/druid_cottage_controller.gd"_s, array({"func _handle_page_key_input("_s})},
         {"res://scripts/magic_orders/magic_order_controller.gd"_s, array({"func _handle_page_key_input("_s})},
         {"res://scripts/fire_castle/fire_castle_controller.gd"_s, array({"func _handle_page_key_input("_s})},
         {"res://scripts/locations/skull_keep_controller.gd"_s,
          array({"func _handle_crystal_input("_s, "func _handle_credits_input("_s})}});
    for (Variant path : places.keys()) {
        Ref<FileAccess> file = FileAccess::open(to_string(path), FileAccess::READ);
        assert_true(file != nullptr, "%s ist lesbar"_s % path);
        if (file == nullptr) {
            continue;
        }
        String source = file->get_as_text();
        file->close();
        for (Variant signature : places[path].to<Array>()) {
            Int start = source.find(to_string(signature));
            assert_true(start >= 0, "%s: %s fehlt"_s % array({path, signature}));
            if (start < 0) {
                continue;
            }
            Int next = source.find("\nfunc "_s, start + 1);
            String body = source.substr(start, next > start ? next - start : -1);
            assert_false(
                body.contains("push_blank_line()"_s),
                ("%s / %s setzt wieder eine pauschale Leerzeile am Wartepunkt. "_s
                 + "Sie gehoert an die Schrittliste (Abweichung Nr. 270): das "_s + "Original hat sie an 12 von 146 Stellen."_s)
                    % array({path, signature}));
        }
    }
}

// --- Abweichung Nr. 277: die Schaedelfeste wartet gar nicht mit GOSUB960 ---

// `twnq` kennt keine Zeile 960. Sie wartet mit `GOSUB990`:
//
//   990 POKE56295,1:POKE2023,71:POKE198,0:WAIT198,1:POKE2023,32:POKE198,0
//
// Das ist die weisse Wartemarke in Zelle 2023 (Zeile 24, Spalte 39), die
// danach wieder geloescht wird -- kein `SYS5681`, also weder ein
// Zeilenvorschub noch eine eingerueckte Cursorzeile. Zeichengleich mit
// `twnj` Z. 4405/4505 (dem Kartenspiel in Mubrak), wofuer der Port
// `wait_in_corner` schon seit Abweichung Nr. 214.8 hat.
//
// Aufgefallen ist das beim Bau von Nr. 270: die zwei Wartezweige des
// `SkullKeepController` setzten dieselbe pauschale Leerzeile wie die vier
// Ortscontroller -- nur dass hier gar kein Seitenumbruch dahintersteckt.
// In beiden Auflagen stehen 22 `GOSUB990`, keine einzige Zeile 960.
void TestPageBreakBlankLines::test_the_skull_keep_credits_wait_in_the_corner() {
    Ref<SkullKeepCredits> credits = make<SkullKeepCredits>();
    assert_true(credits->is_loaded(), "der Abspann ist geladen"_s);
    Int waits = 0;
    for (Ref<LocationDialogueStep> step : credits->build_steps()) {
        if (step->kind != LocationDialogueStep::Kind::WAIT) {
            continue;
        }
        waits += 1;
        assert_true(step->wait_in_corner, "twnq Z. 990 setzt die Eckmarke, keine eingerueckte Cursorzeile"_s);
    }
    // Dreizehn aus der Datei (Z. 5016 bis 5246) plus der eine, den der Port
    // ans Ende haengt, weil Z. 5256 im Original eine Endlosschleife ist.
    assert_eq(waits, 14, "dreizehn GOSUB990 des Abspanns plus der Schlusshalt"_s);
}

// Und der Kristall, die zweite Stelle: Z. 2138, 2306, 2320, 2332, 2339 und
// die Fluchkette ab Z. 2440.
void TestPageBreakBlankLines::test_the_crystal_conversation_waits_in_the_corner() {
    Ref<SkullKeepCrystalConversation> conversation =
        make<SkullKeepCrystalConversation>(SkullKeepCrystalConversation::CRYSTAL_POSITION, true);
    conversation->start();
    TypedArray<Ref<LocationDialogueStep>> steps;
    for (String letter : "KRIS"_s) {
        steps = conversation->handle_letter(letter);
    }
    Int waits = 0;
    for (Ref<LocationDialogueStep> step : steps) {
        if (step->kind != LocationDialogueStep::Kind::WAIT) {
            continue;
        }
        waits += 1;
        assert_true(step->wait_in_corner, "Z. 2138 ist GOSUB990, kein GOSUB960"_s);
    }
    assert_eq(waits, 1, "Z. 2138: ein Wartepunkt vor der Frage"_s);
    // Der Fluch: Z. 2400-2454, zwei weitere Wartepunkte.
    for (String letter : "TROFNIH"_s) {
        conversation->handle_shout_letter(letter);
    }
    TypedArray<Ref<LocationDialogueStep>> doom = conversation->handle_shout_enter();
    Int doom_waits = 0;
    for (Ref<LocationDialogueStep> step : doom) {
        if (step->kind != LocationDialogueStep::Kind::WAIT) {
            continue;
        }
        doom_waits += 1;
        assert_true(step->wait_in_corner, "auch die Fluchkette wartet in der Ecke"_s);
    }
    assert_true(doom_waits >= 2, "Z. 2306/2320 und die Fluchkette: %d"_s % doom_waits);
}

static const ClassBinder<TestPageBreakBlankLines> binder_TestPageBreakBlankLines(
    "TestPageBreakBlankLines", "res://tests/test_page_break_blank_lines.gd", [](ClassInfo& c) {
        c.test(
            "test_the_cartographer_first_page_break_has_a_blank_line_and_the_second_none",
            &TestPageBreakBlankLines::test_the_cartographer_first_page_break_has_a_blank_line_and_the_second_none);
        c.test(
            "test_the_cartographer_second_page_break_is_followed_by_its_line",
            &TestPageBreakBlankLines::test_the_cartographer_second_page_break_is_followed_by_its_line);
        c.test(
            "test_the_armour_quiz_lead_in_has_two_blank_lines", &TestPageBreakBlankLines::test_the_armour_quiz_lead_in_has_two_blank_lines);
        c.test(
            "test_only_the_fourth_page_break_of_the_evil_name_has_a_blank_line",
            &TestPageBreakBlankLines::test_only_the_fourth_page_break_of_the_evil_name_has_a_blank_line);
        c.test(
            "test_the_blank_line_sits_behind_the_word_rueckwaerts",
            &TestPageBreakBlankLines::test_the_blank_line_sits_behind_the_word_rueckwaerts);
        c.test(
            "test_an_ordinary_page_break_carries_no_blank_line",
            &TestPageBreakBlankLines::test_an_ordinary_page_break_carries_no_blank_line);
        c.test(
            "test_exactly_two_rules_carry_blank_lines_after_a_page_break",
            &TestPageBreakBlankLines::test_exactly_two_rules_carry_blank_lines_after_a_page_break);
        c.test(
            "test_no_controller_pushes_a_blank_line_at_the_page_key",
            &TestPageBreakBlankLines::test_no_controller_pushes_a_blank_line_at_the_page_key);
        c.test("test_the_skull_keep_credits_wait_in_the_corner", &TestPageBreakBlankLines::test_the_skull_keep_credits_wait_in_the_corner);
        c.test(
            "test_the_crystal_conversation_waits_in_the_corner",
            &TestPageBreakBlankLines::test_the_crystal_conversation_waits_in_the_corner);
    });

}  // namespace ddd
