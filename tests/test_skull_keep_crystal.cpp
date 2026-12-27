// Uebersetzt aus tests/test_skull_keep_crystal.gd
#include "tests/suite.h"

#include "game/dialogue/location_dialogue_renderer.h"
#include "game/dialogue/location_dialogue_step.h"
#include "game/locations/skull_keep_crystal_conversation.h"

namespace ddd {

// Prueft die Kristall-Raetselsequenz der Schaedelfeste gegen
// ddd.twnq.prg Z. 2000-2454 (docs/skull_keep_analysis.md Abschnitt 5).
//
// Der Kern: drei harte Vorbedingungen, danach eine FREIE Texteingabe mit
// genau drei Ausgaengen. "HINFORT" gewinnt, "TROFNIH" -- dasselbe Wort
// rueckwaerts, der Name des Boesen -- beendet das Spiel, alles andere ist
// folgenlos und beliebig wiederholbar.
class TestSkullKeepCrystal : public McpTestSuite {
    DDD_CLASS(TestSkullKeepCrystal, McpTestSuite)
public:
    static constexpr Vector2i CRYSTAL = Vector2i(18, 4);

    String suite_name() override;
    TypedArray<String> _texts(TypedArray<Ref<LocationDialogueStep>> steps);
    Array _kinds(TypedArray<Ref<LocationDialogueStep>> steps);
    Ref<SkullKeepCrystalConversation> _conversation(Vector2i position, bool has_shard = true);
    TypedArray<Ref<LocationDialogueStep>> _use(Ref<SkullKeepCrystalConversation> conversation, String keyword);
    TypedArray<Ref<LocationDialogueStep>> _shout(Ref<SkullKeepCrystalConversation> conversation, String word);
    void test_both_item_keywords_open_the_sequence();
    void test_unknown_item_is_rejected();
    void test_without_the_shard_the_sequence_stops();
    void test_far_away_reports_distance();
    void test_near_but_wrong_cell_reports_the_scar();
    void test_only_the_exact_cell_starts_the_question();
    void test_input_is_capped_at_twelve_characters();
    void test_backspace_corrects_the_input();
    void test_empty_input_is_ignored();
    void test_hinfort_wins();
    void test_trofnih_ends_the_game();
    void test_the_doom_text_has_a_blank_line_after_the_question();
    void test_any_other_word_is_harmless_and_repeatable();
    void test_lower_case_input_is_normalized();
    void test_new_enum_values_were_appended_not_inserted();
    void test_text_input_step_defaults_to_twelve_characters();
    TypedArray<String> _after_waits(TypedArray<Ref<LocationDialogueStep>> steps);
    void test_a_wait_point_scrolls_the_window_twice();
    void test_the_failure_and_the_doom_end_on_a_wait_point();
};

String TestSkullKeepCrystal::suite_name() {
    return "skull_keep_crystal"_s;
}

TypedArray<String> TestSkullKeepCrystal::_texts(TypedArray<Ref<LocationDialogueStep>> steps) {
    TypedArray<String> out;
    for (Ref<LocationDialogueStep> step : steps) {
        if (step->kind == LocationDialogueStep::Kind::LINE) {
            out.append(step->text);
        }
    }
    return out;
}

Array TestSkullKeepCrystal::_kinds(TypedArray<Ref<LocationDialogueStep>> steps) {
    Array out;
    for (Ref<LocationDialogueStep> step : steps) {
        out.append(step->kind);
    }
    return out;
}

Ref<SkullKeepCrystalConversation> TestSkullKeepCrystal::_conversation(Vector2i position, bool has_shard) {
    Ref<SkullKeepCrystalConversation> conversation = make<SkullKeepCrystalConversation>(position, has_shard);
    conversation->start();
    return conversation;
}

TypedArray<Ref<LocationDialogueStep>> TestSkullKeepCrystal::_use(Ref<SkullKeepCrystalConversation> conversation, String keyword) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    for (String letter : keyword) {
        steps = conversation->handle_letter(letter);
    }
    return steps;
}

TypedArray<Ref<LocationDialogueStep>> TestSkullKeepCrystal::_shout(Ref<SkullKeepCrystalConversation> conversation, String word) {
    for (String letter : word) {
        conversation->handle_shout_letter(letter);
    }
    return conversation->handle_shout_enter();
}

// --- Auslöser (Z. 2000-2060) ---

void TestSkullKeepCrystal::test_both_item_keywords_open_the_sequence() {
    for (String keyword : array_of<String>({"KRIS"_s, "SPLI"_s})) {
        Ref<SkullKeepCrystalConversation> conversation = _conversation(CRYSTAL);
        TypedArray<Ref<LocationDialogueStep>> steps = _use(conversation, keyword);
        assert_eq(conversation->mode, SkullKeepCrystalConversation::Mode::AWAITING_SHOUT, "%s muss das Raetsel oeffnen"_s % keyword);
        assert_true(_kinds(steps).has(LocationDialogueStep::Kind::TEXT_INPUT));
    }
}

void TestSkullKeepCrystal::test_unknown_item_is_rejected() {
    Ref<SkullKeepCrystalConversation> conversation = _conversation(CRYSTAL);
    TypedArray<Ref<LocationDialogueStep>> steps = _use(conversation, "GOLD"_s);
    assert_true(" "_s.join(PackedStringArray(_texts(steps))).contains("KEINEN SINN!"_s));
    assert_false(conversation->is_active);
}

// --- Die drei Vorbedingungen (Z. 2100/2110/2120) ---

void TestSkullKeepCrystal::test_without_the_shard_the_sequence_stops() {
    Ref<SkullKeepCrystalConversation> conversation = _conversation(CRYSTAL, false);
    TypedArray<Ref<LocationDialogueStep>> steps = _use(conversation, "KRIS"_s);
    assert_true(" "_s.join(PackedStringArray(_texts(steps))).contains("SPLITTER NICHT!"_s));
    assert_false(conversation->is_active);
}

void TestSkullKeepCrystal::test_far_away_reports_distance() {
    Ref<SkullKeepCrystalConversation> conversation = _conversation(Vector2i(5, 20));
    assert_true(" "_s.join(PackedStringArray(_texts(_use(conversation, "KRIS"_s)))).contains("ZU WEIT"_s));
}

// Z. 2110 laesst 14<X<19 und Y<7 durch, Z. 2120 verlangt danach das
// exakte Feld -- ein Feld daneben liefert deshalb den ZWEITEN Text.
void TestSkullKeepCrystal::test_near_but_wrong_cell_reports_the_scar() {
    Ref<SkullKeepCrystalConversation> conversation = _conversation(Vector2i(16, 4));
    String joined = " "_s.join(PackedStringArray(_texts(_use(conversation, "KRIS"_s))));
    assert_true(joined.contains("SCHARTE IM"_s));
    assert_false(joined.contains("ZU WEIT"_s));
}

void TestSkullKeepCrystal::test_only_the_exact_cell_starts_the_question() {
    Ref<SkullKeepCrystalConversation> conversation = _conversation(CRYSTAL);
    assert_true(" "_s.join(PackedStringArray(_texts(_use(conversation, "KRIS"_s)))).contains("KRISTALL HEILST?"_s));
}

// --- Die freie Eingabe (Z. 2200-2260) ---

void TestSkullKeepCrystal::test_input_is_capped_at_twelve_characters() {
    Ref<SkullKeepCrystalConversation> conversation = _conversation(CRYSTAL);
    _use(conversation, "KRIS"_s);
    for (String letter : "ABCDEFGHIJKLMNOP"_s) {
        conversation->handle_shout_letter(letter);
    }
    assert_eq(conversation->shout_buffer.length(), 12);
}

void TestSkullKeepCrystal::test_backspace_corrects_the_input() {
    Ref<SkullKeepCrystalConversation> conversation = _conversation(CRYSTAL);
    _use(conversation, "KRIS"_s);
    for (String letter : "HINF"_s) {
        conversation->handle_shout_letter(letter);
    }
    conversation->handle_shout_backspace();
    assert_eq(conversation->shout_buffer, "HIN"_s);
}

// Z. 2220: `IFU$=CHR$(13)ANDK>.` -- leere Eingabe wird ignoriert.
void TestSkullKeepCrystal::test_empty_input_is_ignored() {
    Ref<SkullKeepCrystalConversation> conversation = _conversation(CRYSTAL);
    _use(conversation, "KRIS"_s);
    assert_true(conversation->handle_shout_enter().is_empty());
    assert_eq(conversation->mode, SkullKeepCrystalConversation::Mode::AWAITING_SHOUT);
}

// --- Die drei Ausgaenge (Z. 2320-2339) ---

void TestSkullKeepCrystal::test_hinfort_wins() {
    Ref<SkullKeepCrystalConversation> conversation = _conversation(CRYSTAL);
    _use(conversation, "KRIS"_s);
    TypedArray<Ref<LocationDialogueStep>> steps = _shout(conversation, "HINFORT"_s);
    assert_eq(conversation->outcome, SkullKeepCrystalConversation::Outcome::VICTORY);
    assert_true(_kinds(steps).has(LocationDialogueStep::Kind::END));
    // Der eigene Ruf wird zwischen den Textbloecken wiederholt.
    assert_true(_texts(steps).has("\"HINFORT!\""_s));
}

// "TROFNIH" ist "HINFORT" rueckwaerts -- der Name des Boesen.
void TestSkullKeepCrystal::test_trofnih_ends_the_game() {
    Ref<SkullKeepCrystalConversation> conversation = _conversation(CRYSTAL);
    _use(conversation, "KRIS"_s);
    String joined = " "_s.join(PackedStringArray(_texts(_shout(conversation, "TROFNIH"_s))));
    assert_eq(conversation->outcome, SkullKeepCrystalConversation::Outcome::DOOM);
    assert_true(joined.contains("WAS HAST DU"_s));
    assert_true(joined.contains("HOFFNUNG FÜR"_s));
}

// Abweichung Nr. 331: Z. 2430 `GOSUB999` -- "GETAN?" / leer / "DER NAME DES".
void TestSkullKeepCrystal::test_the_doom_text_has_a_blank_line_after_the_question() {
    Ref<SkullKeepCrystalConversation> conversation = _conversation(CRYSTAL);
    _use(conversation, "KRIS"_s);
    TypedArray<Ref<LocationDialogueStep>> steps = _shout(conversation, "TROFNIH"_s);
    Int at = -1;
    for (Int index = 0, index_end = steps.size(); index < index_end; ++index) {
        if (steps[index]->text == "GETAN?"_s) {
            at = index;
        }
    }
    assert_true(at >= 0, "GETAN? fehlt"_s);
    assert_eq(steps[at + 1]->kind, LocationDialogueStep::Kind::BLANK, "Leerzeile aus GOSUB999"_s);
    assert_eq(steps[at + 2]->text, "DER NAME DES"_s);
}

void TestSkullKeepCrystal::test_any_other_word_is_harmless_and_repeatable() {
    Ref<SkullKeepCrystalConversation> conversation = _conversation(CRYSTAL);
    _use(conversation, "KRIS"_s);
    String joined = " "_s.join(PackedStringArray(_texts(_shout(conversation, "IRGENDWAS"_s))));
    assert_eq(conversation->outcome, SkullKeepCrystalConversation::Outcome::NONE);
    assert_true(joined.contains("SONST PASSIERT"_s));
    // Kein Versuchszaehler: ein zweiter Anlauf ist sofort wieder moeglich.
    Ref<SkullKeepCrystalConversation> again = _conversation(CRYSTAL);
    _use(again, "SPLI"_s);
    assert_eq(again->mode, SkullKeepCrystalConversation::Mode::AWAITING_SHOUT);
}

void TestSkullKeepCrystal::test_lower_case_input_is_normalized() {
    Ref<SkullKeepCrystalConversation> conversation = _conversation(CRYSTAL);
    _use(conversation, "KRIS"_s);
    _shout(conversation, "hinfort"_s);
    assert_eq(conversation->outcome, SkullKeepCrystalConversation::Outcome::VICTORY);
}

// --- Die Erweiterung der gemeinsamen Dialogschicht ---

// Neue Enum-Werte muessen ANS ENDE, sonst verschieben sich die bestehenden
// und ein im Cache haengender Ortstreiber trifft den falschen match-Zweig.
void TestSkullKeepCrystal::test_new_enum_values_were_appended_not_inserted() {
    assert_eq(LocationDialogueStep::Kind::LINE, 0);
    assert_eq(LocationDialogueStep::Kind::END, 8);
    assert_eq(LocationDialogueStep::Kind::TEXT_INPUT, 9);
    assert_eq(LocationDialogueRenderer::Pause::NONE, 0);
    assert_eq(LocationDialogueRenderer::Pause::ENDED, 4);
    assert_eq(LocationDialogueRenderer::Pause::TEXT_INPUT, 5);
}

void TestSkullKeepCrystal::test_text_input_step_defaults_to_twelve_characters() {
    Ref<LocationDialogueStep> step = LocationDialogueStep::make(LocationDialogueStep::Kind::TEXT_INPUT);
    assert_eq(step->text_input_length(), 12);
    Ref<LocationDialogueStep> shorter = LocationDialogueStep::make(LocationDialogueStep::Kind::TEXT_INPUT, "4"_s);
    assert_eq(shorter->text_input_length(), 4);
}

// --- Die Wartepunkte schieben zweimal (Abweichung Nr. 332) ---

// Was um jeden Wartepunkt herum steht: die Zeile davor, die Zahl der
// Leerzeilen dahinter und was danach kommt ("END" oder der Text).
TypedArray<String> TestSkullKeepCrystal::_after_waits(TypedArray<Ref<LocationDialogueStep>> steps) {
    TypedArray<String> out;
    for (Int index = 0, index_end = steps.size(); index < index_end; ++index) {
        if (steps[index]->kind != LocationDialogueStep::Kind::WAIT) {
            continue;
        }
        String before = index > 0 ? steps[index - 1]->text : ""_s;
        Int blanks = 0;
        Int next = index + 1;
        while (next < steps.size() && steps[next]->kind == LocationDialogueStep::Kind::BLANK) {
            blanks += 1;
            next += 1;
        }
        String after = next >= steps.size() || steps[next]->kind == LocationDialogueStep::Kind::END ? "END"_s : steps[next]->text;
        out.append("%s|%d|%s"_s % array({before, blanks, after}));
    }
    return out;
}

// `twnq` Z. 990 endet ohne `RETURN` und faellt in Z. 999
// (`SYS5681:SYS5681`) durch -- am Original gemessen: nach der Taste traf der
// Haltepunkt auf den Cursor in Z. 999. `GOSUB990:PRINT` ist damit eine
// Leerzeile, der Wechsel in den Abspann (Z. 5010 `SYS5681:PRINT`) zwei.
void TestSkullKeepCrystal::test_a_wait_point_scrolls_the_window_twice() {
    Ref<SkullKeepCrystalConversation> conversation = _conversation(CRYSTAL);
    TypedArray<Ref<LocationDialogueStep>> question = _use(conversation, "KRIS"_s);
    assert_eq(_after_waits(question), array_of<String>({"ERFÜLLEN.|1|WAS RUFST DU,"_s}), "Z. 2138"_s);
    assert_eq(
        _after_waits(_shout(conversation, "HINFORT"_s)), array_of<String>({
                                                             "ZU SUMMEN.|1|DU BLICKST DEM"_s,  // Z. 2306

                                                             "HERABSAUSEN...|2|END"_s  // Z. 2320 -> 5010
                                                         }));
}

// Die beiden Wartepunkte, die der Port nicht hatte: Z. 2339 vor `GOTO100`
// und Z. 2453 vor dem Tod. Hinter beiden geht es mit `SYS5681` weiter
// (Z. 105 bzw. Z. 13002) -- beide geschobenen Zeilen bleiben leer.
void TestSkullKeepCrystal::test_the_failure_and_the_doom_end_on_a_wait_point() {
    Ref<SkullKeepCrystalConversation> failure = _conversation(CRYSTAL);
    _use(failure, "KRIS"_s);
    assert_eq(
        _after_waits(_shout(failure, "IRGENDWAS"_s)), array_of<String>({
                                                          "ZU SUMMEN.|1|DU BLICKST DEM"_s,  // Z. 2306

                                                          "HERABSAUSEN...|1|DER SPLITTER"_s,  // Z. 2320 -> 2322

                                                          "NICHTS.|1|DER SPLITTER"_s,  // Z. 2332

                                                          "DES ERZDÄMONS...|2|END"_s  // Z. 2339 -> 100
                                                      }));
    Ref<SkullKeepCrystalConversation> doom = _conversation(CRYSTAL);
    _use(doom, "KRIS"_s);
    TypedArray<Ref<LocationDialogueStep>> steps = _shout(doom, "TROFNIH"_s);
    TypedArray<String> waits = _after_waits(steps);
    // Z. 2320: die erste geschobene Zeile kommt VOR dem Fluchklang, der
    // gleich hinter dem Wartepunkt steht -- `_after_waits` sieht hier den
    // Effekt und keine Textzeile.
    assert_eq(waits[0], "ZU SUMMEN.|1|DU BLICKST DEM"_s, "Z. 2306"_s);
    assert_eq(
        waits.slice(2), array_of<String>({
                            "VERLOREN!|1|ABER DU HAST"_s,  // Z. 2440

                            "ZU BEREUEN.|1|DAS LETZTE, WAS"_s,  // Z. 2446

                            "FETZEN...|2|END"_s  // Z. 2453 -> 13000
                        }));
    assert_eq(waits[1], "HERABSAUSEN...|1|%s"_s % SkullKeepCrystalConversation::EFFECT_CURSE_KILLS, "Z. 2320"_s);
}

static const ClassBinder<TestSkullKeepCrystal> binder_TestSkullKeepCrystal(
    "TestSkullKeepCrystal", "res://tests/test_skull_keep_crystal.gd", [](ClassInfo& c) {
        c.test("test_both_item_keywords_open_the_sequence", &TestSkullKeepCrystal::test_both_item_keywords_open_the_sequence);
        c.test("test_unknown_item_is_rejected", &TestSkullKeepCrystal::test_unknown_item_is_rejected);
        c.test("test_without_the_shard_the_sequence_stops", &TestSkullKeepCrystal::test_without_the_shard_the_sequence_stops);
        c.test("test_far_away_reports_distance", &TestSkullKeepCrystal::test_far_away_reports_distance);
        c.test("test_near_but_wrong_cell_reports_the_scar", &TestSkullKeepCrystal::test_near_but_wrong_cell_reports_the_scar);
        c.test("test_only_the_exact_cell_starts_the_question", &TestSkullKeepCrystal::test_only_the_exact_cell_starts_the_question);
        c.test("test_input_is_capped_at_twelve_characters", &TestSkullKeepCrystal::test_input_is_capped_at_twelve_characters);
        c.test("test_backspace_corrects_the_input", &TestSkullKeepCrystal::test_backspace_corrects_the_input);
        c.test("test_empty_input_is_ignored", &TestSkullKeepCrystal::test_empty_input_is_ignored);
        c.test("test_hinfort_wins", &TestSkullKeepCrystal::test_hinfort_wins);
        c.test("test_trofnih_ends_the_game", &TestSkullKeepCrystal::test_trofnih_ends_the_game);
        c.test(
            "test_the_doom_text_has_a_blank_line_after_the_question",
            &TestSkullKeepCrystal::test_the_doom_text_has_a_blank_line_after_the_question);
        c.test("test_any_other_word_is_harmless_and_repeatable", &TestSkullKeepCrystal::test_any_other_word_is_harmless_and_repeatable);
        c.test("test_lower_case_input_is_normalized", &TestSkullKeepCrystal::test_lower_case_input_is_normalized);
        c.test("test_new_enum_values_were_appended_not_inserted", &TestSkullKeepCrystal::test_new_enum_values_were_appended_not_inserted);
        c.test(
            "test_text_input_step_defaults_to_twelve_characters",
            &TestSkullKeepCrystal::test_text_input_step_defaults_to_twelve_characters);
        c.test("test_a_wait_point_scrolls_the_window_twice", &TestSkullKeepCrystal::test_a_wait_point_scrolls_the_window_twice);
        c.test(
            "test_the_failure_and_the_doom_end_on_a_wait_point", &TestSkullKeepCrystal::test_the_failure_and_the_doom_end_on_a_wait_point);
    });

}  // namespace ddd
