#include "game/cities/city_gate_conversation.h"

#include "game/cities/city_gate_data.h"
#include "game/cities/city_gate_service.h"
#include "game/core/game_state.h"
#include "game/dialogue/city_insult_filter.h"
#include "game/dialogue/location_dialogue_step.h"
#include "game/loot/gold_result.h"
#include "game/loot/gold_service.h"
#include "game/quests/generic_npc_reply_catalog.h"

namespace ddd {

CityGateConversation::CityGateConversation() {
    _rng = make<RandomNumberGenerator>();
}

const Dictionary& CityGateConversation::ECHOES() {
    static const Dictionary value = dict(
        {{"STAD"_s, "T"_s},
         {"WAEC"_s, "HTER"_s},
         {"NAME"_s, "?"_s},
         {"BERU"_s, "F?"_s},
         {"WIED"_s, "ERSEHEN."_s},
         {"GESU"_s, "NDHEIT?"_s}});
    return value;
}

const TypedArray<String>& CityGateConversation::GREETING_LINES() {
    static const TypedArray<String> value = array_of<String>({"DU SPRICHST"_s, "EINE WACHE AN."_s});
    return value;
}

const TypedArray<String>& CityGateConversation::SPEAKER_HEADER_LINES() {
    static const TypedArray<String> value = array_of<String>({"DER WÄCHTER"_s, "SAGT:"_s});
    return value;
}

const TypedArray<String>& CityGateConversation::CLOSING_LINES() {
    static const TypedArray<String> value = array_of<String>({"ER WENDET SICH"_s, "AB."_s});
    return value;
}

const TypedArray<String>& CityGateConversation::NAME_LINES() {
    static const TypedArray<String> value = array_of<String>({"ICH BIN EIN"_s, "WÄCHTER"_s});
    return value;
}

const TypedArray<String>& CityGateConversation::HEALTH_LINES() {
    static const TypedArray<String> value = array_of<String>({"AUSGEZEICHNET,"_s, "DANKE"_s});
    return value;
}

const TypedArray<String>& CityGateConversation::DUTY_LINES() {
    static const TypedArray<String> value = array_of<String>({"ICH BEWACHE DIE"_s, "STADT."_s});
    return value;
}

const TypedArray<String>& CityGateConversation::FAREWELL_LINES() {
    static const TypedArray<String> value = array_of<String>({"ICH MUSS WEITER"_s, "WACHE SCHIEBEN"_s});
    return value;
}

const TypedArray<String>& CityGateConversation::GOLD_LINES() {
    static const TypedArray<String> value = GenericNpcReplyCatalog::GOLD_LINES();
    return value;
}

const TypedArray<String>& CityGateConversation::DEFAULT_LINES() {
    static const TypedArray<String> value = array_of<String>({"DAZU KANN"_s, "ICH DIR NICHTS"_s, "SAGEN."_s});
    return value;
}

const TypedArray<String>& CityGateConversation::MSG_CITY_INTRO() {
    static const TypedArray<String> value = array_of<String>({"DAS HIER IST"_s, "MUBRAK, DIE"_s, "UNABHÄNGIGE"_s, "STADT."_s});
    return value;
}

const TypedArray<String>& CityGateConversation::MSG_ASK_ENTER() {
    static const TypedArray<String> value = array_of<String>({"STADT. WILLST DU"_s, "HINEIN?"_s});
    return value;
}

const TypedArray<String>& CityGateConversation::MSG_STAY_OUTSIDE() {
    static const TypedArray<String> value = array_of<String>({"DANN BLEIBST DU"_s, "EBEN DRAUSSEN"_s});
    return value;
}

const TypedArray<String>& CityGateConversation::MSG_ASK_TAX() {
    static const TypedArray<String> value = array_of<String>(
        {"WER HIER HEREIN"_s, "WILL, MUSS ABER"_s, "STEUERN ZAHLEN,"_s, "DIE WIR FÜR DIE"_s, "INSTANDHALTUNG"_s, "DER STADT BENÖ-"_s,
         "TIGEN. SIEHST DU"_s, "DAS EIN?"_s});
    return value;
}

const TypedArray<String>& CityGateConversation::MSG_WAY_IS_FREE() {
    static const TypedArray<String> value = array_of<String>({"DANKE, DEIN"_s, "WEG IST FREI"_s});
    return value;
}

const TypedArray<String>& CityGateConversation::MSG_COST_PROMPT_TAIL() {
    static const TypedArray<String> value = array_of<String>({"STÜCKE. WILLST"_s, "DU BEZAHLEN?"_s});
    return value;
}

const TypedArray<String>& CityGateConversation::MSG_COST_DECLINE() {
    static const TypedArray<String> value = array_of<String>({"NA, DANN NICHT."_s});
    return value;
}

const TypedArray<String>& CityGateConversation::MSG_NOT_ENOUGH_GOLD() {
    static const TypedArray<String> value = array_of<String>({"DU HAST NICHT"_s, "GENUG GOLD!"_s});
    return value;
}

// Z. 280-298 + GOSUB900.
TypedArray<Ref<LocationDialogueStep>> CityGateConversation::start(Ref<CityGateData> p_gate) {
    gate = p_gate;
    mode = Mode::KEYWORD_INPUT;
    gate_opened = false;
    last_gold_result = nullptr;
    input_buffer = ""_s;
    TypedArray<Ref<LocationDialogueStep>> steps;
    for (String line : GREETING_LINES()) {
        steps.append(LocationDialogueStep::line(line, LocationDialogueStep::Role::GREETING));
    }
    // Z. 298: `IFH=13ORRND(TI)<.5GOTO400` -- sonst `GOTO820`, die Wache
    // stellt sich also mit 50 % ungefragt vor.
    if (_rng->randf() < 0.5) {
        steps.append_array(_speech_steps(NAME_LINES()));
    }
    // Z. 297 -> 400 -> 900 `GOSUB999` (= `SYS5681:SYS5681`): zwischen der
    // Anrede und "DEIN BEGEHR?" steht eine Leerzeile, genauso wie hinter
    // jeder Antwort. Am Original in VICE gemessen, siehe
    // docs/city_dialogue_greeting_blank_line_analysis.md.
    steps.append(LocationDialogueStep::blank());
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::PROMPT));
    return steps;
}

bool CityGateConversation::is_active() {
    return mode != Mode::CLOSED;
}

TypedArray<Ref<LocationDialogueStep>> CityGateConversation::handle_letter(String letter) {
    TypedArray<Ref<LocationDialogueStep>> empty;
    if (mode != Mode::KEYWORD_INPUT) {
        return empty;
    }
    if (input_buffer.length() >= 4) {
        return empty;
    }
    input_buffer += letter;
    if (input_buffer.length() < 4) {
        return empty;
    }
    String keyword = input_buffer;
    input_buffer = ""_s;
    return _process_keyword(keyword);
}

void CityGateConversation::handle_backspace() {
    if (mode != Mode::KEYWORD_INPUT) {
        return;
    }
    if (input_buffer.length() > 0) {
        input_buffer = input_buffer.substr(0, input_buffer.length() - 1);
    }
}

// Z. 910: Enter mit leerem Puffer sendet "WIED".
TypedArray<Ref<LocationDialogueStep>> CityGateConversation::handle_enter() {
    TypedArray<Ref<LocationDialogueStep>> steps;
    if (mode != Mode::KEYWORD_INPUT || input_buffer.length() != 0) {
        return steps;
    }
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::APPEND, FAREWELL_KEYWORD));
    steps.append_array(_process_keyword(FAREWELL_KEYWORD));
    return steps;
}

// Z. 910 `IFU$=CHR$(13)ANDZ=0`: nur ein RETURN auf leerer Zeile kehrt aus
// `GOSUB900` zurueck -- und nur dann kommt Z. 400 mit seinem Wurf dran
// (`CityKeywordAbort.should_abort_on_farewell()`). Ein RETURN mit halb
// getipptem Wort faellt im Original auf Z. 920 durch und landet wieder in
// der Warteschleife, ohne je zu wuerfeln.
bool CityGateConversation::can_say_farewell() {
    return mode == Mode::KEYWORD_INPUT && input_buffer.is_empty();
}

// Z. 910 und Z. 400 zusammen: der Abbruchwurf nach einem Leer-RETURN.
//
// Z. 910 hat `WIED` schon gedruckt (`PRINTN$;`), Z. 400 haengt sein
// Leerzeichen an, und die Wortergaenzung `ERSEHEN.` aus Z. 420 wird
// uebersprungen -- auf dem Schirm bleibt `WIED ` stehen. Deshalb steht hier
// der Schluesselwortname VOR den Schritten aus abort(), anders als beim
// Buchstabenpfad, wo der Renderer die vier Buchstaben schon gedruckt hat
// (Abweichung Nr. 214.8.5).
TypedArray<Ref<LocationDialogueStep>> CityGateConversation::abort_farewell() {
    TypedArray<Ref<LocationDialogueStep>> steps;
    if (!can_say_farewell()) {
        return steps;
    }
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::APPEND, FAREWELL_KEYWORD));
    steps.append_array(abort());
    return steps;
}

// Z. 400: der 5 %-Abbruch verwirft das eingegebene Wort und verabschiedet.
TypedArray<Ref<LocationDialogueStep>> CityGateConversation::abort() {
    TypedArray<Ref<LocationDialogueStep>> steps;
    if (mode == Mode::CLOSED) {
        return steps;
    }
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::APPEND, DEFAULT_ECHO));
    steps.append_array(_farewell_steps());
    return steps;
}

// Drei J/N-Gates teilen sich diese Methode; welches gerade beantwortet
// wird, sagt `mode`.
TypedArray<Ref<LocationDialogueStep>> CityGateConversation::handle_yes_no(bool is_yes) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    if (mode == Mode::KEYWORD_INPUT || mode == Mode::CLOSED) {
        return steps;
    }
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::APPEND, is_yes ? "J"_s : "N"_s));
    switch (mode) {
        case Mode::ENTER_CONFIRM: {
            steps.append_array(_answer_enter(is_yes));
            break;
        }
        case Mode::TAX_CONFIRM: {
            steps.append_array(_answer_tax(is_yes));
            break;
        }
        case Mode::PAYMENT_CONFIRM: {
            steps.append_array(_answer_payment(is_yes));
            break;
        }
    }
    return steps;
}

// Meldet einmalig, dass Z. 1010 fällig ist.
bool CityGateConversation::consume_gate_grant() {
    bool granted = gate_opened;
    gate_opened = false;
    return granted;
}

Int CityGateConversation::toll_price() {
    return gate != nullptr ? gate->price : 0;
}

TypedArray<Ref<LocationDialogueStep>> CityGateConversation::_process_keyword(String keyword) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::APPEND, to_string(ECHOES().get(keyword, DEFAULT_ECHO))));
    // Z. 415/449: der Beleidigungsfilter des gemeinsamen Rahmens gilt für
    // jeden NPC.
    if (CityInsultFilter::is_insult(keyword)) {
        steps.append_array(_speech_steps(CityInsultFilter::LINES()));
        steps.append_array(_prompt_steps());
        return steps;
    }
    if (keyword == FAREWELL_KEYWORD) {
        steps.append_array(_farewell_steps());
        return steps;
    }
    if (gate != nullptr && keyword == gate->keyword) {
        steps.append_array(_open_toll_branch());
        return steps;
    }
    steps.append_array(_speech_steps(_flavor_lines(keyword)));
    steps.append_array(_prompt_steps());
    return steps;
}

// Z. 1001-1003.
TypedArray<Ref<LocationDialogueStep>> CityGateConversation::_open_toll_branch() {
    // Z. 1002: `IFPEEK(7385)<>21GOTO400` -- steht der Weg schon offen,
    // bleibt es beim Spruch. Das Original schließt hier das
    // Anführungszeichen NICHT, weil `PRINT"STADT.";` ohne Zeilenumbruch
    // endet und der Sprung dazwischenkommt.
    if (CityGateService::is_open(gate, map_data)) {
        TypedArray<Ref<LocationDialogueStep>> steps = _speech_steps(MSG_CITY_INTRO(), false);
        steps.append_array(_prompt_steps());
        return steps;
    }
    mode = Mode::ENTER_CONFIRM;
    TypedArray<Ref<LocationDialogueStep>> opening = _speech_steps(MSG_CITY_INTRO().slice(0, MSG_CITY_INTRO().size() - 1), false);
    opening.append_array(_ask_steps(MSG_ASK_ENTER()));
    return opening;
}

// Z. 1004: die Ablehnung beendet das Gespräch (`GOTO897`), sie kehrt nicht
// zum Schlüsselwort-Prompt zurück.
TypedArray<Ref<LocationDialogueStep>> CityGateConversation::_answer_enter(bool is_yes) {
    if (!is_yes) {
        return _refuse_entry_steps();
    }
    mode = Mode::TAX_CONFIRM;
    // Nr. 198: Z. 1005 folgt auf `GOSUB970` in Z. 1003.
    return _ask_steps(MSG_ASK_TAX(), true);
}

// Z. 1008: `IFU$="N"GOTO1004` -- beide Ablehnungspfade sind derselbe.
TypedArray<Ref<LocationDialogueStep>> CityGateConversation::_answer_tax(bool is_yes) {
    if (!is_yes) {
        return _refuse_entry_steps();
    }
    mode = Mode::PAYMENT_CONFIRM;
    return _cost_prompt_steps();
}

// Z. 9001-9004 + 1009-1011.
TypedArray<Ref<LocationDialogueStep>> CityGateConversation::_answer_payment(bool is_yes) {
    if (!is_yes) {
        // Z. 9002: zurück zum Prompt, keine Zustandsänderung.
        // Nr. 198: folgt auf `GOSUB970` in Z. 9001.
        return _finish_with(MSG_COST_DECLINE(), true);
    }
    Ref<CharacterData> character = _character();
    last_gold_result = GoldService::remove_gold(character, toll_price());
    if (last_gold_result == nullptr || !last_gold_result->applied) {
        // Z. 9003: dieselbe Rückkehr zum Prompt.
        // Nr. 198: folgt ebenfalls auf `GOSUB970` in Z. 9001.
        return _finish_with(MSG_NOT_ENOUGH_GOLD(), true);
    }
    mode = Mode::CLOSED;
    gate_opened = true;
    // Z. 1009-1011: Dank, dann die vier POKEs und der Abschied.
    //
    // Nr. 198: ZWEI Leerzeilen. Eine aus `GOSUB999` (Z. 9001 endet über
    // `GOSUB970` dort), die zweite aus dem eigenen `SYS5681`, das in
    // Z. 1009 unmittelbar hinter `GOSUB9000` und vor `PRINT"{99}DANKE..."`
    // steht. Der einzige Zweig des Gesprächs mit zweien.
    TypedArray<Ref<LocationDialogueStep>> steps = array_of<Ref<LocationDialogueStep>>({LocationDialogueStep::blank()});
    steps.append_array(_continuation_lines(MSG_WAY_IS_FREE(), true, true));
    // Z. 1011, unmittelbar hinter den vier Tor-POKEs von Z. 1010: derselbe
    // kurze Rauschklick wie beim Schritt, hier als Quittung fuers Bezahlen.
    // Als eigener Schritt, weil das Original ihn NACH der Textausgabe spielt.
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::EFFECT, EFFECT_TOLL_PAID));
    steps.append_array(_closing_steps());
    return steps;
}

// Z. 1004 + GOTO897.
TypedArray<Ref<LocationDialogueStep>> CityGateConversation::_refuse_entry_steps() {
    mode = Mode::CLOSED;
    // Nr. 198: Z. 1004 folgt auf `GOSUB970` (aus Z. 1003 oder Z. 1008) und
    // trägt damit die Leerzeile aus Z. 999.
    TypedArray<Ref<LocationDialogueStep>> steps = _continuation_lines(MSG_STAY_OUTSIDE(), true, true);
    steps.append_array(_closing_steps());
    return steps;
}

// Z. 9000-9001: `PRINT"ABER"Z"GOLD-"` -- BASIC setzt vor und hinter die
// Zahl je ein Leerzeichen.
TypedArray<Ref<LocationDialogueStep>> CityGateConversation::_cost_prompt_steps() {
    Array lines = array({MSG_COST_PROMPT_HEAD, "ABER %d GOLD-"_s % toll_price()});
    lines.append_array(MSG_COST_PROMPT_TAIL());
    // Nr. 198: `GOSUB9000` wird aus Z. 1009 hinter dem `GOSUB970` von
    // Z. 1008 aufgerufen -- die Leerzeile aus Z. 999 steht davor.
    return _ask_steps(lines, true);
}

// `leading_blank` siehe _ask_steps() -- Abweichung Nr. 198.
TypedArray<Ref<LocationDialogueStep>> CityGateConversation::_finish_with(Array lines, bool leading_blank) {
    mode = Mode::KEYWORD_INPUT;
    TypedArray<Ref<LocationDialogueStep>> steps = _continuation_lines(lines, leading_blank, true);
    steps.append_array(_prompt_steps());
    return steps;
}

Array CityGateConversation::_flavor_lines(String keyword) {
    if (keyword == "WAEC"_s) {
        return DUTY_LINES();
    } else if (keyword == "NAME"_s || keyword == "BERU"_s) {
        return NAME_LINES();
    } else if (keyword == "GESU"_s) {
        return HEALTH_LINES();
    } else if (keyword == "GOLD"_s) {
        return GOLD_LINES();
    }
    return DEFAULT_LINES();
}

// Z. 420 -> 880 -> 897: erst der Abschiedsspruch der Rolle, dann die
// Erzählerzeilen.
TypedArray<Ref<LocationDialogueStep>> CityGateConversation::_farewell_steps() {
    mode = Mode::CLOSED;
    TypedArray<Ref<LocationDialogueStep>> steps = _speech_steps(FAREWELL_LINES());
    steps.append_array(_narration_steps());
    return steps;
}

// Z. 897-898 allein -- der Ausgang, den Z. 1004 und Z. 1011 direkt
// anspringen, ohne vorher Z. 880 zu durchlaufen.
TypedArray<Ref<LocationDialogueStep>> CityGateConversation::_closing_steps() {
    return _narration_steps();
}

TypedArray<Ref<LocationDialogueStep>> CityGateConversation::_narration_steps() {
    TypedArray<Ref<LocationDialogueStep>> steps;
    steps.append(LocationDialogueStep::blank());
    for (String line : CLOSING_LINES()) {
        steps.append(LocationDialogueStep::line(line, LocationDialogueStep::Role::NARRATOR));
    }
    steps.append(LocationDialogueStep::blank());
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::END));
    return steps;
}

// GOSUB800: Leerzeile, gelbe Sprecherkopfzeile, dann die Rede in Hellgrün
// mit öffnendem Anführungszeichen (Z. 819).
TypedArray<Ref<LocationDialogueStep>> CityGateConversation::_speech_steps(Array lines, bool closes_quote) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    steps.append(LocationDialogueStep::blank());
    for (String header : SPEAKER_HEADER_LINES()) {
        steps.append(LocationDialogueStep::line(header, LocationDialogueStep::Role::HEADER));
    }
    steps.append_array(_quoted_lines(lines, true, closes_quote));
    return steps;
}

// Fortsetzung eines bereits offenen Zitats. `leading_blank` bildet ein
// zusätzliches `SYS5681` ab -- das gibt es nach der geglückten Zahlung
// (Z. 1009).
TypedArray<Ref<LocationDialogueStep>> CityGateConversation::_continuation_lines(Array lines, bool leading_blank, bool closes_quote) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    if (leading_blank) {
        steps.append(LocationDialogueStep::blank());
    }
    steps.append_array(_quoted_lines(lines, false, closes_quote));
    return steps;
}

// Eine Rückfrage mitten im laufenden Zitat: kein Sprecherkopf, danach die
// J/N-Abfrage (GOSUB970).
//
// `leading_blank` (Abweichung Nr. 198): steht die Rückfrage HINTER einer
// beantworteten J/N-Frage, trägt sie die Leerzeile aus `GOSUB999`
// (Z. 999 `SYS5681:SYS5681:RETURN`). Die erste Frage des Gesprächs
// (Z. 1003, direkt aus der Rede heraus) trägt sie nicht.
TypedArray<Ref<LocationDialogueStep>> CityGateConversation::_ask_steps(Array lines, bool leading_blank) {
    TypedArray<Ref<LocationDialogueStep>> steps = _continuation_lines(lines, leading_blank, false);
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::ASK, LocationDialogueStep::ASK_YES_NO));
    return steps;
}

TypedArray<Ref<LocationDialogueStep>> CityGateConversation::_quoted_lines(Array lines, bool opens_quote, bool closes_quote) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    for (Int index = 0, index_end = lines.size(); index < index_end; ++index) {
        String text = to_string(lines[index]);
        if (index == 0 && opens_quote) {
            text = LocationDialogueStep::opening_speech(text);
        }
        if (index == lines.size() - 1 && closes_quote) {
            text = LocationDialogueStep::closing_speech(text);
        }
        steps.append(LocationDialogueStep::line(text, LocationDialogueStep::Role::SPEECH));
    }
    return steps;
}

// GOTO400: zurück zur Schlüsselwortabfrage.
TypedArray<Ref<LocationDialogueStep>> CityGateConversation::_prompt_steps() {
    TypedArray<Ref<LocationDialogueStep>> steps;
    steps.append(LocationDialogueStep::blank());
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::PROMPT));
    return steps;
}

Ref<CharacterData> CityGateConversation::_character() {
    if (character_override != nullptr) {
        return character_override;
    }
    Ref<GameStateData> game_state = _game_state();
    return game_state != nullptr ? game_state->character : Ref<CharacterData>(nullptr);
}

Ref<GameStateData> CityGateConversation::_game_state() {
    Ref<SceneTree> tree = cast<SceneTree>(Engine::get_main_loop());
    if (tree == nullptr) {
        return nullptr;
    }
    return cast<GameStateData>(tree->root->get_node_or_null("GameState"_s));
}

static const ClassBinder<CityGateConversation> binder_CityGateConversation(
    "CityGateConversation", "res://scripts/cities/city_gate_conversation.gd", [](ClassInfo& c) {
        c.constant("MSG_CITY_INTRO", [] { return Variant(CityGateConversation::MSG_CITY_INTRO()); });
        c.constant("MSG_ASK_ENTER", [] { return Variant(CityGateConversation::MSG_ASK_ENTER()); });
        c.constant("MSG_STAY_OUTSIDE", [] { return Variant(CityGateConversation::MSG_STAY_OUTSIDE()); });
        c.constant("MSG_ASK_TAX", [] { return Variant(CityGateConversation::MSG_ASK_TAX()); });
        c.constant("MSG_WAY_IS_FREE", [] { return Variant(CityGateConversation::MSG_WAY_IS_FREE()); });
        c.constant("MSG_COST_PROMPT_HEAD", [] { return Variant(CityGateConversation::MSG_COST_PROMPT_HEAD); });
        c.constant("MSG_COST_PROMPT_TAIL", [] { return Variant(CityGateConversation::MSG_COST_PROMPT_TAIL()); });
        c.constant("MSG_COST_DECLINE", [] { return Variant(CityGateConversation::MSG_COST_DECLINE()); });
        c.constant("MSG_NOT_ENOUGH_GOLD", [] { return Variant(CityGateConversation::MSG_NOT_ENOUGH_GOLD()); });
        c.field("mode", &CityGateConversation::mode);
        c.field("input_buffer", &CityGateConversation::input_buffer);
        c.field("gate", &CityGateConversation::gate);
        c.field("map_data", &CityGateConversation::map_data);
        c.field("_rng", &CityGateConversation::_rng);
        c.method("start", &CityGateConversation::start);
        c.method("is_active", &CityGateConversation::is_active);
        c.method("handle_letter", &CityGateConversation::handle_letter);
        c.method("handle_enter", &CityGateConversation::handle_enter);
        c.method("can_say_farewell", &CityGateConversation::can_say_farewell);
        c.method("abort_farewell", &CityGateConversation::abort_farewell);
        c.method("abort", &CityGateConversation::abort);
    });

}  // namespace ddd
