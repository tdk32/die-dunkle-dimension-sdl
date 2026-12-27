// Uebersetzt aus tests/test_generic_npc_keywords.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/dialogue/location_dialogue_step.h"
#include "game/quests/game_flag_state.h"
#include "game/quests/generic_npc_reply_catalog.h"
#include "game/quests/npc_keyword_conversation.h"

namespace ddd {

// Die vier generischen Schluesselwoerter und die Abschiedsfloskel des
// gemeinsamen Ortsrahmens (`ddd.twnc.prg`-`ddd.twnj.prg`):
//
//     Z. 403  GOLD -> Z. 1016      fuer JEDE Rolle derselbe Satz
//     Z. 413  NAME -> Z. 820-838   je Rollennummer H verschieden
//     Z. 414  BERU -> Z. 860-878   je Rollennummer H verschieden
//     Z. 421  GESU -> Z. 840-858   je Rollennummer H verschieden
//     Z. 420  WIED -> Z. 880-896   Abschiedsfloskel, dann Z. 897-898
//
// Die Rollentabelle steht in data/quests/generic_npc_replies.json und wurde
// maschinell aus den detokenisierten Treibern erzeugt
// (tools/city_dialogue/apply_generic_keywords.py). Gegengeprueft wurde sie
// an den von Hand geschriebenen Tabellen der Dienstleisterklassen.
class TestGenericNpcKeywords : public McpTestSuite {
    DDD_CLASS(TestGenericNpcKeywords, McpTestSuite)
public:
    static const TypedArray<String>& CITIES();
    inline static const String DRAGON_CLAW_FLAG = "original_49358_dragon_claw_obtained_from_princess"_s;

    String suite_name() override;
    Ref<GameStateData> _state(Int gold = 1000);
    Ref<NpcKeywordConversation> _conversation(
        String city, String npc_id, String header = "DER TEST"_s, bool female = false, Ref<GameStateData> state = nullptr);
    TypedArray<Ref<LocationDialogueStep>> _say(Ref<NpcKeywordConversation> conversation, String word);
    TypedArray<String> _texts(TypedArray<Ref<LocationDialogueStep>> steps);
    String _joined(TypedArray<Ref<LocationDialogueStep>> steps);
    String _echo(TypedArray<Ref<LocationDialogueStep>> steps);
    void test_gold_answers_the_same_line_for_every_role();
    void test_gold_has_no_word_completion();
    void test_the_three_role_answers_follow_the_original_block();
    void test_the_same_port_role_answers_differently_in_another_city();
    void test_word_completions_match_the_jump_lines();
    void test_guard_beruf_falls_back_to_the_name_answer();
    void test_short_names_stay_on_the_same_line();
    void test_executioner_profession_pulls_in_the_subroutine();
    void test_mubrak_gambler_gets_two_health_lines_at_once();
    void test_farewell_flourish_precedes_the_narration();
    void test_the_drunkard_says_goodbye_with_three_dots();
    void test_farewell_flourish_is_role_dependent();
    void test_empty_input_and_abort_use_the_same_farewell();
    void test_abort_prints_only_a_space_where_wied_completes_the_word();
    TypedArray<String> _appends(TypedArray<Ref<LocationDialogueStep>> steps);
    void test_female_role_turns_away_as_sie();
    void test_goto897_paths_keep_the_flourish_out();
    void test_a_declined_gate_that_ends_the_talk_keeps_the_flourish_out();
    void test_queen_answers_differently_after_the_dragon_claw();
    void test_self_introduction_repeats_the_name_answer();
    void test_role_thirteen_never_introduces_itself();
    void test_every_npc_with_a_speaker_header_has_a_reply_set();
    void test_no_reply_set_is_empty();
    Array _npcs(String city);
    Array _lines(Variant value);
    void test_the_name_intro_keeps_the_trailing_space_of_line_820();
    void test_the_black_tower_line_820_has_no_trailing_space();
    void test_mubrak_answers_with_a_second_blank_line();
    void test_a_full_first_line_loses_its_last_character_to_the_quote();
    Int _blanks_before_text(TypedArray<Ref<LocationDialogueStep>> steps);
    void test_the_magic_orders_do_not_know_gold();
};

String TestGenericNpcKeywords::suite_name() {
    return "generic_npc_keywords"_s;
}

const TypedArray<String>& TestGenericNpcKeywords::CITIES() {
    static const TypedArray<String> value =
        array_of<String>({"castle"_s, "trisdic"_s, "worthal"_s, "gaht"_s, "ackbah"_s, "damraskan"_s, "muspel"_s, "mubrak"_s});
    return value;
}

Ref<GameStateData> TestGenericNpcKeywords::_state(Int gold) {
    Ref<GameStateData> state = make<GameStateData>();
    state->begin_new_game();
    state->character->character_name = "TESTHELD"_s;
    state->character->gold = gold;
    // Fuer den Reittierkauf (Z. 1208 `IFGE<9`, Z. 1220 `Z=320-CH*10`).
    state->character->dexterity = 12;
    state->character->charisma = 12;
    return state;
}

Ref<NpcKeywordConversation> TestGenericNpcKeywords::_conversation(
    String city, String npc_id, String header, bool female, Ref<GameStateData> state) {
    Ref<GameStateData> game_state = state != nullptr ? state : _state();
    TypedArray<String> headers = array_of<String>({header});
    Ref<NpcKeywordConversation> conversation =
        make<NpcKeywordConversation>(npc_id, city, "TEST"_s, game_state->character, game_state, headers, female);
    // Ohne festen Wurf waere jeder Test ein Muenzwurf (Z. 298).
    conversation->self_introduction_chance = 0.0;
    return conversation;
}

TypedArray<Ref<LocationDialogueStep>> TestGenericNpcKeywords::_say(Ref<NpcKeywordConversation> conversation, String word) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    for (Int i = 0; i < 4; ++i) {
        steps = conversation->handle_letter(word.substr(i, 1));
    }
    return steps;
}

TypedArray<String> TestGenericNpcKeywords::_texts(TypedArray<Ref<LocationDialogueStep>> steps) {
    TypedArray<String> out;
    for (Ref<LocationDialogueStep> step : steps) {
        if (step->kind == LocationDialogueStep::Kind::LINE) {
            out.append(step->text);
        }
    }
    return out;
}

String TestGenericNpcKeywords::_joined(TypedArray<Ref<LocationDialogueStep>> steps) {
    return " "_s.join(PackedStringArray(_texts(steps)));
}

String TestGenericNpcKeywords::_echo(TypedArray<Ref<LocationDialogueStep>> steps) {
    for (Ref<LocationDialogueStep> step : steps) {
        if (step->kind == LocationDialogueStep::Kind::APPEND) {
            return step->text;
        }
    }
    return ""_s;
}

// --- GOLD: eine Antwort fuer alle ---

void TestGenericNpcKeywords::test_gold_answers_the_same_line_for_every_role() {
    // Z. 1016 kennt keine Rollenunterscheidung.
    Dictionary samples = dict(
        {{"castle"_s, "castle_jester_01"_s},
         {"trisdic"_s, "trisdic_woman_01"_s},
         {"gaht"_s, "gaht_young_elf_01"_s},
         {"mubrak"_s, "mubrak_beggar_01"_s}});
    for (Variant city : samples.keys()) {
        Ref<NpcKeywordConversation> conversation = _conversation(to_string(city), to_string(samples[city]));
        conversation->start();
        String body = _joined(_say(conversation, "GOLD"_s));
        assert_contains(body, "JA, GOLD HÄTTE"_s);
        assert_contains(body, "ICH AUCH GERN!"_s);
    }
}

void TestGenericNpcKeywords::test_gold_has_no_word_completion() {
    // Z. 1016 beginnt mit `PRINT" {13}"` -- ein Leerzeichen, das den
    // Eingabecursor ueberdruckt, keine Wortergaenzung.
    Ref<NpcKeywordConversation> conversation = _conversation("trisdic"_s, "trisdic_woman_01"_s);
    conversation->start();
    assert_eq(_echo(_say(conversation, "GOLD"_s)), " "_s);
}

// --- NAME/BERU/GESU: je Rolle eine eigene Antwort ---

void TestGenericNpcKeywords::test_the_three_role_answers_follow_the_original_block() {
    // `ddd.twnd.prg` Z. 836 / 855 / 875 (H=15, HELENA).
    Ref<NpcKeywordConversation> conversation = _conversation("trisdic"_s, "trisdic_woman_01"_s);
    conversation->start();
    // Nr. 180: das Leerzeichen gehoert zur Originalzeile -- Z. 820
    // `PRINT"ICH BIN ";` druckt es VOR dem `SYS5681` der Z. 836.
    assert_eq(_texts(_say(conversation, "NAME"_s)).slice(2, 4), array_of<String>({"\"ICH BIN "_s, "HELENA.\""_s}));
    assert_eq(_texts(_say(conversation, "GESU"_s)).slice(2, 3), array_of<String>({"\"ICH BIN SAUER.\""_s}));
    assert_eq(_texts(_say(conversation, "BERU"_s)).slice(2, 4), array_of<String>({"\"ICH SUCHE"_s, "MEINEN MANN.\""_s}));
}

void TestGenericNpcKeywords::test_the_same_port_role_answers_differently_in_another_city() {
    // Dieselbe Portrolle `old_man`, zwei Treiber: Trisdic H=9 ist der
    // Saeufer ZACHARION (`twnd` Z. 848), Muspel H=8 der Denker JIOVAN
    // (`twni` Z. 849). Die Antwort haengt am Treiber, nicht an der Rolle.
    Ref<NpcKeywordConversation> trisdic = _conversation("trisdic"_s, "trisdic_old_man_01"_s);
    trisdic->start();
    assert_contains(_joined(_say(trisdic, "GESU"_s)), "BESCHOFFEN"_s);
    Ref<NpcKeywordConversation> muspel = _conversation("muspel"_s, "muspel_old_man_01"_s);
    muspel->start();
    assert_contains(_joined(_say(muspel, "GESU"_s)), "MIR GUT"_s);
}

void TestGenericNpcKeywords::test_word_completions_match_the_jump_lines() {
    // Z. 413 `PRINT"?"`, Z. 414 + 860 `PRINT"F?"`, Z. 421 `PRINT"NDHEIT?"`.
    Ref<NpcKeywordConversation> conversation = _conversation("trisdic"_s, "trisdic_woman_01"_s);
    conversation->start();
    assert_eq(_echo(_say(conversation, "NAME"_s)), "?"_s);
    assert_eq(_echo(_say(conversation, "BERU"_s)), "F?"_s);
    assert_eq(_echo(_say(conversation, "GESU"_s)), "NDHEIT?"_s);
}

void TestGenericNpcKeywords::test_guard_beruf_falls_back_to_the_name_answer() {
    // Z. 860 `IFH=1GOTO820`: die Wache hat keinen eigenen Berufssatz, sie
    // wiederholt ihre Vorstellung.
    Ref<NpcKeywordConversation> conversation = _conversation("trisdic"_s, "trisdic_guard_01"_s);
    conversation->start();
    TypedArray<String> name_lines = _texts(_say(conversation, "NAME"_s));
    TypedArray<String> beruf_lines = _texts(_say(conversation, "BERU"_s));
    assert_eq(beruf_lines, name_lines);
    assert_contains(" "_s.join(PackedStringArray(name_lines)), "WÄCHTER"_s);
}

void TestGenericNpcKeywords::test_short_names_stay_on_the_same_line() {
    // `ddd.twne.prg` Z. 821 druckt "OLOF" OHNE vorangehendes SYS5681 -- der
    // Name bleibt in derselben Fensterzeile wie "ICH BIN ".
    Ref<NpcKeywordConversation> conversation = _conversation("worthal"_s, "worthal_armorer_01"_s);
    conversation->start();
    assert_eq(_texts(_say(conversation, "NAME"_s)).slice(2), array_of<String>({"\"ICH BIN OLOF.\""_s}));
}

void TestGenericNpcKeywords::test_executioner_profession_pulls_in_the_subroutine() {
    // `ddd.twnc.prg` Z. 867 endet auf `GOSUB899` -- die Pointe steht hinter
    // dem Blockabschluss und faellt ohne Verfolgung weg.
    Ref<NpcKeywordConversation> conversation = _conversation("castle"_s, "castle_executioner_01"_s);
    conversation->start();
    assert_contains(_joined(_say(conversation, "BERU"_s)), "ICH HENKER BIN"_s);
}

void TestGenericNpcKeywords::test_mubrak_gambler_gets_two_health_lines_at_once() {
    // `ddd.twnj.prg` Z. 840 UND Z. 845 treffen beide auf H=8.2 zu, und
    // Z. 840 endet auf `;`. Das Original haengt deshalb "GEHT SO" ohne
    // Umbruch an "DANKE" an -- ein Originalfehler, kein Portfehler.
    Ref<NpcKeywordConversation> conversation = _conversation("mubrak"_s, "mubrak_player_04"_s);
    conversation->start();
    assert_contains(_joined(_say(conversation, "GESU"_s)), "DANKEGEHT SO"_s);
}

// --- Abschiedsfloskel (Z. 880-896) ---

void TestGenericNpcKeywords::test_farewell_flourish_precedes_the_narration() {
    // Z. 420 springt auf 880, nicht auf 897: erst die Floskel, dann
    // "ER WENDET SICH AB.".
    Ref<NpcKeywordConversation> conversation = _conversation("trisdic"_s, "trisdic_druid_01"_s);
    conversation->start();
    TypedArray<String> lines = _texts(_say(conversation, "WIED"_s));
    assert_contains(" "_s.join(PackedStringArray(lines)), "GUTE REISE"_s);
    assert_true(
        lines.find("\"GUTE REISE.\""_s) < lines.find("ER WENDET SICH"_s),
        "Die Floskel gehoert VOR den Erzaehlertext: %s"_s % array({lines}));
    assert_false(conversation->is_active);
}

// Nr. 365: `twnh` Z. 896 `BLAU..`, dazu der Punkt aus Z. 897.
void TestGenericNpcKeywords::test_the_drunkard_says_goodbye_with_three_dots() {
    Ref<NpcKeywordConversation> conversation = _conversation("damraskan"_s, "damraskan_drunkard_01"_s);
    conversation->start();
    assert_contains(_texts(_say(conversation, "WIED"_s)), "BLAU...\""_s);
}

void TestGenericNpcKeywords::test_farewell_flourish_is_role_dependent() {
    // Z. 881/883/889: drei Rollen, drei Floskeln.
    Dictionary expectations =
        dict({{"trisdic_armorer"_s, "BEEHRE MICH"_s}, {"trisdic_cook_01"_s, "TRINK 'N BIER"_s}, {"trisdic_old_man_01"_s, "ISCH MUSCH"_s}});
    for (Variant npc_id : expectations.keys()) {
        Ref<NpcKeywordConversation> conversation = _conversation("trisdic"_s, to_string(npc_id));
        conversation->start();
        assert_contains(_joined(_say(conversation, "WIED"_s)), to_string(expectations[npc_id]));
    }
}

void TestGenericNpcKeywords::test_empty_input_and_abort_use_the_same_farewell() {
    // Z. 910 (leere Eingabe = WIED) und Z. 400 (5 %-Abbruch) landen beide
    // auf demselben `GOTO880`.
    Ref<NpcKeywordConversation> enter = _conversation("trisdic"_s, "trisdic_druid_01"_s);
    enter->start();
    assert_contains(_joined(enter->handle_enter()), "GUTE REISE"_s);
    Ref<NpcKeywordConversation> abort = _conversation("trisdic"_s, "trisdic_druid_01"_s);
    abort->start();
    assert_contains(_joined(abort->abort()), "GUTE REISE"_s);
}

// Der Weg dorthin ist aber NICHT derselbe. Z. 910 setzt `N$="WIED"` und
// laeuft ueber Z. 420, das die Wortergaenzung "ERSEHEN." druckt. Z. 400
// springt direkt auf Z. 880 und druckt nur `" "` -- das Leerzeichen, das
// den Cursorblock ueberschreibt. Bis 2026-08-14 hat der Port den Abbruch
// ueber denselben WIED-Pfad geschickt und deshalb "ERSEHEN." mitgedruckt.
void TestGenericNpcKeywords::test_abort_prints_only_a_space_where_wied_completes_the_word() {
    Ref<NpcKeywordConversation> enter = _conversation("trisdic"_s, "trisdic_druid_01"_s);
    enter->start();
    assert_eq(_appends(enter->handle_enter()), array_of<String>({"WIED"_s, "ERSEHEN."_s}));
    Ref<NpcKeywordConversation> abort = _conversation("trisdic"_s, "trisdic_druid_01"_s);
    abort->start();
    assert_eq(_appends(abort->abort()), array_of<String>({" "_s}));
}

TypedArray<String> TestGenericNpcKeywords::_appends(TypedArray<Ref<LocationDialogueStep>> steps) {
    TypedArray<String> out;
    for (Ref<LocationDialogueStep> step : steps) {
        if (step->kind == LocationDialogueStep::Kind::APPEND) {
            out.append(step->text);
        }
    }
    return out;
}

void TestGenericNpcKeywords::test_female_role_turns_away_as_sie() {
    // Z. 897 `IFH>13THENPRINT"{LEFT}{LEFT}SIE"`.
    Ref<NpcKeywordConversation> conversation = _conversation("castle"_s, "castle_queen_01"_s, "DIE KÖNIGIN"_s, true);
    conversation->start();
    TypedArray<String> lines = _texts(_say(conversation, "WIED"_s));
    assert_true(lines.has("SIE WENDET SICH"_s), "%s"_s % array({lines}));
    assert_false(lines.has("ER WENDET SICH"_s));
}

void TestGenericNpcKeywords::test_goto897_paths_keep_the_flourish_out() {
    // Z. 1222 (Reittierkauf) springt direkt auf 897. Der Stallbursche in
    // Ackbah verabschiedet sich sonst mit "GUTE REISE" (Z. 889) -- nach dem
    // Kauf darf davon nichts stehen.
    Ref<GameStateData> state = _state(1000);
    Ref<NpcKeywordConversation> conversation = _conversation("ackbah"_s, "ackbah_stablehand_01"_s, "DER BURSCHE"_s, false, state);
    conversation->start();
    _say(conversation, "PFER"_s);
    // Zwei Gates: Z. 1206 (Angebot) und Z. 1220 (Preis).
    conversation->handle_yes_no(true);
    TypedArray<String> lines = _texts(conversation->handle_yes_no(true));
    assert_true(lines.has("ER WENDET SICH"_s), "%s"_s % array({lines}));
    assert_false(" "_s.join(PackedStringArray(lines)).contains("GUTE REISE"_s));
}

void TestGenericNpcKeywords::test_a_declined_gate_that_ends_the_talk_keeps_the_flourish_out() {
    // `ddd.twnj.prg` Z. 1055: das Nein endet auf `GOTO897`. Das Maedchen
    // verabschiedet sich sonst mit "ADIEU, CHERIE" (Z. 890).
    Ref<NpcKeywordConversation> conversation = _conversation("mubrak"_s, "mubrak_girl_01"_s, "DAS MÄDCHEN"_s, true);
    conversation->start();
    _say(conversation, "KOER"_s);
    TypedArray<String> lines = _texts(conversation->handle_yes_no(false));
    assert_true(lines.has("SIE WENDET SICH"_s), "%s"_s % array({lines}));
    assert_false(" "_s.join(PackedStringArray(lines)).contains("ADIEU"_s));
}

// --- Weltzustand: die Koenigin ---

void TestGenericNpcKeywords::test_queen_answers_differently_after_the_dragon_claw() {
    // `ddd.twnc.prg` Z. 852/892 `IFH=14ANDPEEK(49358)=.`: solange die
    // Drachenkralle fehlt, ist die Koenigin verzweifelt.
    Ref<GameStateData> before = _state();
    Ref<NpcKeywordConversation> worried = _conversation("castle"_s, "castle_queen_01"_s, "DIE KÖNIGIN"_s, true, before);
    worried->start();
    assert_contains(_joined(_say(worried, "GESU"_s)), "ZWEIFELT"_s);
    assert_contains(_joined(_say(worried, "WIED"_s)), "RETTE UNSERE"_s);
    Ref<GameStateData> after = _state();
    after->game_flag_state->set_flag(DRAGON_CLAW_FLAG, true);
    Ref<NpcKeywordConversation> relieved = _conversation("castle"_s, "castle_queen_01"_s, "DIE KÖNIGIN"_s, true, after);
    relieved->start();
    assert_contains(_joined(_say(relieved, "GESU"_s)), "GUT, DANKE"_s);
    assert_contains(_joined(_say(relieved, "WIED"_s)), "LEBE WOHL"_s);
}

// --- Ungefragte Vorstellung (Z. 298/299) ---

void TestGenericNpcKeywords::test_self_introduction_repeats_the_name_answer() {
    Ref<NpcKeywordConversation> conversation = _conversation("trisdic"_s, "trisdic_woman_01"_s);
    conversation->self_introduction_chance = 1.0;
    TypedArray<String> lines = _texts(conversation->start());
    assert_true(lines.has("HELENA.\""_s), "%s"_s % array({lines}));
    Ref<NpcKeywordConversation> silent = _conversation("trisdic"_s, "trisdic_woman_01"_s);
    assert_false(" "_s.join(PackedStringArray(_texts(silent->start()))).contains("HELENA"_s));
}

void TestGenericNpcKeywords::test_role_thirteen_never_introduces_itself() {
    // Z. 298 `IFH=13OR...GOTO400` -- die einzige feste Ausnahme.
    Ref<NpcKeywordConversation> conversation = _conversation("mubrak"_s, "mubrak_girl_01"_s, "DAS MÄDCHEN"_s, true);
    conversation->self_introduction_chance = 1.0;
    assert_false(" "_s.join(PackedStringArray(_texts(conversation->start()))).contains("JEANETTE"_s));
}

// --- Vollstaendigkeit der Rollentabelle ---

void TestGenericNpcKeywords::test_every_npc_with_a_speaker_header_has_a_reply_set() {
    // Ohne Eintrag faellt der NPC auf "DAZU KANN ICH DIR NICHTS SAGEN."
    // zurueck -- das waere fuer NAME/BERU/GESU eine stille Luecke.
    TypedArray<String> missing;
    for (String city : CITIES()) {
        for (Variant npc : _npcs(city)) {
            if (_lines(invoke(npc, "get"_s, "speaker_header"_s, Array())).is_empty()) {
                continue;
            }
            if (!GenericNpcReplyCatalog::has_entry(city, to_string(invoke(npc, "get"_s, "npc_id"_s, ""_s)))) {
                missing.append("%s/%s"_s % array({city, invoke(npc, "get"_s, "npc_id"_s, ""_s)}));
            }
        }
    }
    assert_eq(missing, TypedArray<String>(), "NPCs ohne Rollenantworten: %s"_s % array({missing}));
}

void TestGenericNpcKeywords::test_no_reply_set_is_empty() {
    TypedArray<String> empty;
    for (Variant entry : each<Variant>(GenericNpcReplyCatalog::load_data().get("replies"_s, Array()))) {
        for (String field : array_of<String>({"name_lines"_s, "health_lines"_s, "profession_lines"_s, "farewell_lines"_s})) {
            if (_lines(invoke(entry, "get"_s, field, Array())).is_empty()) {
                empty.append(
                    "%s/%s %s"_s % array({invoke(entry, "get"_s, "location_id"_s, ""_s), invoke(entry, "get"_s, "npc_id"_s, ""_s), field}));
            }
        }
    }
    assert_eq(empty, TypedArray<String>(), "Leere Antwortfelder: %s"_s % array({empty}));
}

Array TestGenericNpcKeywords::_npcs(String city) {
    String path = "res://data/cities/%s.json"_s % city;
    Ref<FileAccess> file = FileAccess::open(path, FileAccess::READ);
    if (file == nullptr) {
        return Array();
    }
    Variant parsed = JSON::parse_string(file->get_as_text());
    file->close();
    if (!is<Dictionary>(parsed)) {
        return Array();
    }
    return parsed.to<Dictionary>().get("npc_spawns"_s, Array()).to<Array>();
}

Array TestGenericNpcKeywords::_lines(Variant value) {
    return is<Array>(value) ? value.to<Array>() : Array();
}

// --- Nr. 180: das Leerzeichen der Zeile 820 ---

// `PRINT"ICH BIN ";` steht in ZEHN Treibern (twnc-twnj, twnk, twno) mit
// Leerzeichen, und das Leerzeichen wird noch VOR dem `SYS5681` gedruckt --
// die erste Fensterzeile endet also darauf. Genau zwei Quellen im Spiel
// drucken denselben Satz OHNE:
//
//   twnl Z. 820 (Schwarzer Turm)  PRINT"ICH BIN{13}":SYS5681:...
//   twnb Z. 454 (Cerfax)          PRINT"ICH BIN{13}":SYS5681:PRINT"CERFAX.%{13}"
//
// Bis zum 2026-08-24 schnitt der Erzeuger das Leerzeichen ueberall weg
// (`Sink.newline()` mit `rstrip()`), waehrend fuenf Gespraechsklassen des
// Ports es ausdruecklich als `NAME_INTRO_LINE := "ICH BIN "` fuehrten --
// zwei Umsetzungen derselben Originalzeile.
void TestGenericNpcKeywords::test_the_name_intro_keeps_the_trailing_space_of_line_820() {
    Dictionary data = GenericNpcReplyCatalog::load_data();
    Array replies = data.get("replies"_s, Array()).to<Array>();
    assert_true(replies.size() > 100, "die Datendatei muss geladen sein, gefunden %d"_s % replies.size());
    Int with_space = 0;
    TypedArray<String> wrong;
    for (Variant entry : replies) {
        Array lines = invoke(entry, "get"_s, "name_lines"_s, Array()).to<Array>();
        if (lines.is_empty()) {
            continue;
        }
        String first = to_string(lines[0]);
        if (first != "ICH BIN"_s && first != "ICH BIN "_s) {
            // "ICH BIN EIN" (H=1, Z. 820 druckt `EIN{13}` dahinter) und die
            // einzeiligen Faelle ("ICH BIN OLOF") gehoeren nicht hierher.
            continue;
        }
        bool is_black_tower = to_string(invoke(entry, "get"_s, "location_id"_s, ""_s)) == "black_tower"_s;
        String expected = is_black_tower ? "ICH BIN"_s : "ICH BIN "_s;
        if (first != expected) {
            wrong.append(
                "%s/%s: %s statt %s"_s
                % array({invoke(entry, "get"_s, "location_id"_s), invoke(entry, "get"_s, "npc_id"_s), first, expected}));
        } else if (!is_black_tower) {
            with_space += 1;
        }
    }
    assert_eq(Array(wrong), Array(), "Z. 820 -- falsches Zeilenende"_s);
    // Bewegliches Pruefmass: ohne diese Zahl waere der Test auch dann gruen,
    // wenn die Schleife gar nichts gefunden haette.
    assert_true(with_space >= 100, "mindestens hundert Namenszeilen tragen das Leerzeichen, gezaehlt %d"_s % with_space);
}

// Gegenprobe: der Schwarze Turm darf es NICHT bekommen -- `twnl` Z. 820
// bricht die Zeile mit `{13}` ab, bevor ein Leerzeichen gedruckt wuerde.
void TestGenericNpcKeywords::test_the_black_tower_line_820_has_no_trailing_space() {
    Dictionary data = GenericNpcReplyCatalog::load_data();
    Int found = 0;
    for (Variant entry : each<Variant>(data.get("replies"_s, Array()))) {
        if (to_string(invoke(entry, "get"_s, "location_id"_s, ""_s)) != "black_tower"_s) {
            continue;
        }
        Array lines = invoke(entry, "get"_s, "name_lines"_s, Array()).to<Array>();
        if (lines.is_empty()) {
            continue;
        }
        assert_eq(to_string(lines[0]), "ICH BIN"_s, "twnl Z. 820 druckt `ICH BIN{13}`"_s);
        found += 1;
    }
    assert_true(found >= 8, "der Schwarze Turm hat acht Sprecher, gefunden %d"_s % found);
}

// Nr. 367: `twnj` Z. 1056, 1224 und 1228 beginnen hinter dem `GOSUB970` mit
// einem eigenen `SYS5681` -- zwei Leerzeilen statt einer.
void TestGenericNpcKeywords::test_mubrak_answers_with_a_second_blank_line() {
    Ref<NpcKeywordConversation> girl = _conversation("mubrak"_s, "mubrak_girl_01"_s);
    girl->start();
    _say(girl, "KOER"_s);
    assert_eq(_blanks_before_text(girl->handle_yes_no(true)), 2, "Z. 1056"_s);
    Ref<NpcKeywordConversation> devil = _conversation("mubrak"_s, "mubrak_fire_devil_01"_s);
    devil->start();
    _say(devil, "FULG"_s);
    assert_eq(_blanks_before_text(devil->handle_yes_no(true)), 2, "Z. 1224"_s);
    assert_eq(_blanks_before_text(devil->handle_yes_no(true)), 2, "Z. 1228"_s);
}

void TestGenericNpcKeywords::test_a_full_first_line_loses_its_last_character_to_the_quote() {
    assert_eq(LocationDialogueStep::opening_speech("UNSERE SPEZIALI-"_s), "\"UNSERE SPEZIALI"_s);
    assert_eq(LocationDialogueStep::opening_speech("ICH BIN ALI."_s), "\"ICH BIN ALI."_s);
}

Int TestGenericNpcKeywords::_blanks_before_text(TypedArray<Ref<LocationDialogueStep>> steps) {
    Int blanks = 0;
    for (Ref<LocationDialogueStep> step : steps) {
        if (step->kind == LocationDialogueStep::Kind::LINE) {
            break;
        }
        if (step->kind == LocationDialogueStep::Kind::BLANK) {
            blanks += 1;
        }
    }
    return blanks;
}

// Nr. 441: der Verteiler der beiden Orden kennt `GOLD` nicht.
void TestGenericNpcKeywords::test_the_magic_orders_do_not_know_gold() {
    for (Array place : array_of<Array>(
             {array_of<String>({"white_circle"_s, "white_circle_ralph"_s}), array_of<String>({"black_tower"_s, "black_tower_ortwin"_s})})) {
        Ref<NpcKeywordConversation> conversation = _conversation(place[0].to<String>(), place[1].to<String>());
        conversation->start();
        String answer = _joined(_say(conversation, "GOLD"_s));
        assert_true(answer.contains("DAZU KANN"_s), answer);
    }
}

static const ClassBinder<TestGenericNpcKeywords> binder_TestGenericNpcKeywords(
    "TestGenericNpcKeywords", "res://tests/test_generic_npc_keywords.gd", [](ClassInfo& c) {
        c.test("test_gold_answers_the_same_line_for_every_role", &TestGenericNpcKeywords::test_gold_answers_the_same_line_for_every_role);
        c.test("test_gold_has_no_word_completion", &TestGenericNpcKeywords::test_gold_has_no_word_completion);
        c.test(
            "test_the_three_role_answers_follow_the_original_block",
            &TestGenericNpcKeywords::test_the_three_role_answers_follow_the_original_block);
        c.test(
            "test_the_same_port_role_answers_differently_in_another_city",
            &TestGenericNpcKeywords::test_the_same_port_role_answers_differently_in_another_city);
        c.test("test_word_completions_match_the_jump_lines", &TestGenericNpcKeywords::test_word_completions_match_the_jump_lines);
        c.test("test_guard_beruf_falls_back_to_the_name_answer", &TestGenericNpcKeywords::test_guard_beruf_falls_back_to_the_name_answer);
        c.test("test_short_names_stay_on_the_same_line", &TestGenericNpcKeywords::test_short_names_stay_on_the_same_line);
        c.test(
            "test_executioner_profession_pulls_in_the_subroutine",
            &TestGenericNpcKeywords::test_executioner_profession_pulls_in_the_subroutine);
        c.test(
            "test_mubrak_gambler_gets_two_health_lines_at_once",
            &TestGenericNpcKeywords::test_mubrak_gambler_gets_two_health_lines_at_once);
        c.test("test_farewell_flourish_precedes_the_narration", &TestGenericNpcKeywords::test_farewell_flourish_precedes_the_narration);
        c.test("test_the_drunkard_says_goodbye_with_three_dots", &TestGenericNpcKeywords::test_the_drunkard_says_goodbye_with_three_dots);
        c.test("test_farewell_flourish_is_role_dependent", &TestGenericNpcKeywords::test_farewell_flourish_is_role_dependent);
        c.test(
            "test_empty_input_and_abort_use_the_same_farewell", &TestGenericNpcKeywords::test_empty_input_and_abort_use_the_same_farewell);
        c.test(
            "test_abort_prints_only_a_space_where_wied_completes_the_word",
            &TestGenericNpcKeywords::test_abort_prints_only_a_space_where_wied_completes_the_word);
        c.test("test_female_role_turns_away_as_sie", &TestGenericNpcKeywords::test_female_role_turns_away_as_sie);
        c.test("test_goto897_paths_keep_the_flourish_out", &TestGenericNpcKeywords::test_goto897_paths_keep_the_flourish_out);
        c.test(
            "test_a_declined_gate_that_ends_the_talk_keeps_the_flourish_out",
            &TestGenericNpcKeywords::test_a_declined_gate_that_ends_the_talk_keeps_the_flourish_out);
        c.test(
            "test_queen_answers_differently_after_the_dragon_claw",
            &TestGenericNpcKeywords::test_queen_answers_differently_after_the_dragon_claw);
        c.test("test_self_introduction_repeats_the_name_answer", &TestGenericNpcKeywords::test_self_introduction_repeats_the_name_answer);
        c.test("test_role_thirteen_never_introduces_itself", &TestGenericNpcKeywords::test_role_thirteen_never_introduces_itself);
        c.test(
            "test_every_npc_with_a_speaker_header_has_a_reply_set",
            &TestGenericNpcKeywords::test_every_npc_with_a_speaker_header_has_a_reply_set);
        c.test("test_no_reply_set_is_empty", &TestGenericNpcKeywords::test_no_reply_set_is_empty);
        c.test(
            "test_the_name_intro_keeps_the_trailing_space_of_line_820",
            &TestGenericNpcKeywords::test_the_name_intro_keeps_the_trailing_space_of_line_820);
        c.test(
            "test_the_black_tower_line_820_has_no_trailing_space",
            &TestGenericNpcKeywords::test_the_black_tower_line_820_has_no_trailing_space);
        c.test("test_mubrak_answers_with_a_second_blank_line", &TestGenericNpcKeywords::test_mubrak_answers_with_a_second_blank_line);
        c.test(
            "test_a_full_first_line_loses_its_last_character_to_the_quote",
            &TestGenericNpcKeywords::test_a_full_first_line_loses_its_last_character_to_the_quote);
        c.test("test_the_magic_orders_do_not_know_gold", &TestGenericNpcKeywords::test_the_magic_orders_do_not_know_gold);
    });

}  // namespace ddd
