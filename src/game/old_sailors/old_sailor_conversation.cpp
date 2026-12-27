#include "game/old_sailors/old_sailor_conversation.h"

#include "game/core/game_state.h"
#include "game/dialogue/city_insult_filter.h"
#include "game/dialogue/location_dialogue_step.h"
#include "game/old_sailors/old_sailor_catalog.h"
#include "game/quests/generic_npc_reply_catalog.h"

namespace ddd {

OldSailorConversation::OldSailorConversation() {
    _rng = make<RandomNumberGenerator>();
}

const Dictionary& OldSailorConversation::ECHOES() {
    static const Dictionary value =
        dict({{"SEEM"_s, "ANN"_s}, {"NAME"_s, "?"_s}, {"BERU"_s, "F?"_s}, {"WIED"_s, "ERSEHEN."_s}, {"GESU"_s, "NDHEIT?"_s}});
    return value;
}

const TypedArray<String>& OldSailorConversation::GREETING_LINES() {
    static const TypedArray<String> value = array_of<String>({"DU SPRICHST"_s, "EINEN ALTEN"_s, "SEEBÄREN AN."_s});
    return value;
}

const TypedArray<String>& OldSailorConversation::SPEAKER_HEADER_LINES() {
    static const TypedArray<String> value = array_of<String>({"DER SEEMANN"_s, "SAGT:"_s});
    return value;
}

const TypedArray<String>& OldSailorConversation::CLOSING_LINES() {
    static const TypedArray<String> value = array_of<String>({"ER WENDET SICH"_s, "AB."_s});
    return value;
}

const TypedArray<String>& OldSailorConversation::NAME_LINES() {
    static const TypedArray<String> value = array_of<String>({"ICH BIN "_s, "KÄPT'N HOOK"_s});
    return value;
}

const TypedArray<String>& OldSailorConversation::PROFESSION_LINES() {
    static const TypedArray<String> value = array_of<String>({"ICH BIN EIN"_s, "SEEMANN"_s});
    return value;
}

const TypedArray<String>& OldSailorConversation::HEALTH_LINES() {
    static const TypedArray<String> value = array_of<String>({"ICH BIN ETWAS"_s, "ANGETRUNKEN"_s});
    return value;
}

const TypedArray<String>& OldSailorConversation::FAREWELL_LINES() {
    static const TypedArray<String> value = array_of<String>({"GUTE REISE"_s});
    return value;
}

const TypedArray<String>& OldSailorConversation::GOLD_LINES() {
    static const TypedArray<String> value = GenericNpcReplyCatalog::GOLD_LINES();
    return value;
}

const TypedArray<String>& OldSailorConversation::DEFAULT_LINES() {
    static const TypedArray<String> value = array_of<String>({"DAZU KANN"_s, "ICH DIR NICHTS"_s, "SAGEN."_s});
    return value;
}

const TypedArray<String>& OldSailorConversation::MSG_INTRO() {
    static const TypedArray<String> value =
        array_of<String>({"FRÜHER WAR ICH"_s, "EIN BERÜHMTER"_s, "SEEFAHRER, DOCH"_s, "ICH HABE MICH"_s, "ZUR RUHE"_s, "GESETZT."_s});
    return value;
}

const TypedArray<String>& OldSailorConversation::MSG_ASK_SEA_TRAVEL() {
    static const TypedArray<String> value = array_of<String>({"WILLST DU"_s, "AUCH ZUR SEE"_s, "FAHREN?"_s});
    return value;
}

const TypedArray<String>& OldSailorConversation::MSG_DECLINE_SEA_TRAVEL() {
    static const TypedArray<String> value = array_of<String>({"EIN SCHIFF IST"_s, "DAS BESTE"_s, "ZU HAUSE."_s});
    return value;
}

const TypedArray<String>& OldSailorConversation::MSG_ASK_NAVIGATION() {
    static const TypedArray<String> value = array_of<String>({"FINDEST DU DICH"_s, "DENN AUF SEE"_s, "ZURECHT? "_s});
    return value;
}

const TypedArray<String>& OldSailorConversation::MSG_KNOWS_THE_SEA() {
    static const TypedArray<String> value = array_of<String>({"DANN IST ES"_s, "JA GUT."_s});
    return value;
}

const TypedArray<String>& OldSailorConversation::MSG_ASK_BEER() {
    static const TypedArray<String> value = array_of<String>({"NAJA, ALS"_s, "ANFÄNGER..."_s, "GIBST DU MIR"_s, "'N BIER AUS?"_s});
    return value;
}

const TypedArray<String>& OldSailorConversation::MSG_DECLINE_BEER() {
    static const TypedArray<String> value = array_of<String>({"GEIZHALS!"_s});
    return value;
}

const TypedArray<String>& OldSailorConversation::MSG_THANKS_FOR_BEER() {
    static const TypedArray<String> value = array_of<String>({"DANKE, DAS TUT"_s, "GUT."_s});
    return value;
}

const TypedArray<String>& OldSailorConversation::MSG_THANKS_FOR_BEER_CONTINUED() {
    static const TypedArray<String> value = array_of<String>({"DANKE, DAS TUT"_s, "GUT. ICH HÄTTE"_s});
    return value;
}

const TypedArray<String>& OldSailorConversation::MSG_SEXTANT_OFFER() {
    static const TypedArray<String> value = array_of<String>(
        {"DA VIELLEICHT"_s, "ETWAS FÜR DICH."_s, "ICH HABE NOCH"_s, "MEINEN ALTEN"_s, "SEXTANTEN ZUR"_s, "POSITIONSBESTIM-"_s,
         "MUNG. ICH WÜRDE"_s, "IHN DIR GERN"_s, "VERKAUFEN. HAST"_s, "DU INTERESSE? "_s});
    return value;
}

const TypedArray<String>& OldSailorConversation::MSG_DECLINE_SEXTANT() {
    static const TypedArray<String> value = array_of<String>({"DANN NICHT."_s});
    return value;
}

const TypedArray<String>& OldSailorConversation::MSG_SEXTANT_HANDOVER() {
    static const TypedArray<String> value = array_of<String>({"DANKE SEHR. "_s, "HIER HAST DU"_s, "IHN."_s});
    return value;
}

const TypedArray<String>& OldSailorConversation::MSG_COST_PROMPT_TAIL() {
    static const TypedArray<String> value = array_of<String>({"STÜCKE. WILLST"_s, "DU BEZAHLEN?"_s});
    return value;
}

const TypedArray<String>& OldSailorConversation::MSG_COST_DECLINE() {
    static const TypedArray<String> value = array_of<String>({"NA, DANN NICHT."_s});
    return value;
}

const TypedArray<String>& OldSailorConversation::MSG_NOT_ENOUGH_GOLD() {
    static const TypedArray<String> value = array_of<String>({"DU HAST NICHT"_s, "GENUG GOLD!"_s});
    return value;
}

// Z. 280-297 + GOSUB900.
TypedArray<Ref<LocationDialogueStep>> OldSailorConversation::start(Ref<OldSailorData> p_old_sailor) {
    old_sailor = p_old_sailor;
    last_result = nullptr;
    input_buffer = ""_s;
    TypedArray<Ref<LocationDialogueStep>> steps;
    if (old_sailor == nullptr) {
        mode = Mode::CLOSED;
        steps.append(LocationDialogueStep::line(NO_ANSWER_LINE, LocationDialogueStep::Role::ALERT));
        steps.append(LocationDialogueStep::blank());
        steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::END));
        return steps;
    }
    mode = Mode::KEYWORD_INPUT;
    for (String line : GREETING_LINES()) {
        steps.append(LocationDialogueStep::line(line, LocationDialogueStep::Role::GREETING));
    }
    // Z. 298/299: `IFH=13ORRND(TI)<.5GOTO400` -- sonst `GOTO820`, der NPC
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

bool OldSailorConversation::is_active() {
    return mode != Mode::CLOSED;
}

TypedArray<Ref<LocationDialogueStep>> OldSailorConversation::handle_letter(String letter) {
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

void OldSailorConversation::handle_backspace() {
    if (mode != Mode::KEYWORD_INPUT) {
        return;
    }
    if (input_buffer.length() > 0) {
        input_buffer = input_buffer.substr(0, input_buffer.length() - 1);
    }
}

// Z. 910: Enter mit leerem Puffer sendet "WIED".
TypedArray<Ref<LocationDialogueStep>> OldSailorConversation::handle_enter() {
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
bool OldSailorConversation::can_say_farewell() {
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
TypedArray<Ref<LocationDialogueStep>> OldSailorConversation::abort_farewell() {
    TypedArray<Ref<LocationDialogueStep>> steps;
    if (!can_say_farewell()) {
        return steps;
    }
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::APPEND, FAREWELL_KEYWORD));
    steps.append_array(abort());
    return steps;
}

// Z. 400: der 5 %-Abbruch verwirft das eingegebene Wort und verabschiedet.
TypedArray<Ref<LocationDialogueStep>> OldSailorConversation::abort() {
    TypedArray<Ref<LocationDialogueStep>> steps;
    if (mode == Mode::CLOSED) {
        return steps;
    }
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::APPEND, DEFAULT_ECHO));
    steps.append_array(_farewell_steps());
    return steps;
}

// Sechs J/N-Gates teilen sich diese Methode; welches gerade beantwortet
// wird, sagt `mode`.
TypedArray<Ref<LocationDialogueStep>> OldSailorConversation::handle_yes_no(bool is_yes) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    if (mode == Mode::KEYWORD_INPUT || mode == Mode::CLOSED) {
        return steps;
    }
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::APPEND, is_yes ? "J"_s : "N"_s));
    switch (mode) {
        case Mode::SEA_TRAVEL_CONFIRM: {
            steps.append_array(_answer_sea_travel(is_yes));
            break;
        }
        case Mode::NAVIGATION_CONFIRM: {
            steps.append_array(_answer_navigation(is_yes));
            break;
        }
        case Mode::BEER_CONFIRM: {
            steps.append_array(_answer_beer(is_yes));
            break;
        }
        case Mode::BEER_PAYMENT_CONFIRM: {
            steps.append_array(_answer_beer_payment(is_yes));
            break;
        }
        case Mode::SEXTANT_INTEREST_CONFIRM: {
            steps.append_array(_answer_sextant_interest(is_yes));
            break;
        }
        case Mode::SEXTANT_PAYMENT_CONFIRM: {
            steps.append_array(_answer_sextant_payment(is_yes));
            break;
        }
    }
    return steps;
}

// Der aktuell gueltige Sextantenpreis (Z. 1131), fuer Anzeige und Tests.
Int OldSailorConversation::sextant_price() {
    return SextantPurchaseService::sextant_price(_character());
}

TypedArray<Ref<LocationDialogueStep>> OldSailorConversation::_process_keyword(String keyword) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::APPEND, to_string(ECHOES().get(keyword, DEFAULT_ECHO))));
    // Z. 415/449: der Beleidigungsfilter des gemeinsamen Rahmens gilt fuer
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
    if (keyword == KEYWORD) {
        steps.append_array(_open_sextant_branch());
        return steps;
    }
    steps.append_array(_speech_steps(_flavor_lines(keyword)));
    steps.append_array(_prompt_steps());
    return steps;
}

// Z. 1100-1113: Vorstellung, Seitenumbruch, erstes Gate.
TypedArray<Ref<LocationDialogueStep>> OldSailorConversation::_open_sextant_branch() {
    mode = Mode::SEA_TRAVEL_CONFIRM;
    TypedArray<Ref<LocationDialogueStep>> steps = _speech_steps(MSG_INTRO(), false);
    // Z. 1112 `GOSUB960`: Seitenumbruch, wartet auf eine beliebige Taste.
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::WAIT));
    steps.append_array(_continuation_lines(MSG_ASK_SEA_TRAVEL(), false, false));
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::ASK, LocationDialogueStep::ASK_YES_NO));
    return steps;
}

// Z. 1114-1117.
TypedArray<Ref<LocationDialogueStep>> OldSailorConversation::_answer_sea_travel(bool is_yes) {
    if (!is_yes) {
        mode = Mode::KEYWORD_INPUT;
        // Z. 1115 schliesst das Anfuehrungszeichen im Original NICHT (einer
        // der Blöcke aus Abweichung Nr. 59/146). Der Port glaettet das --
        // entschieden am 2026-08-14, bestaetigt am 2026-09-03: hier stand
        // bis dahin `false`, waehrend dieselben Originalzeilen ueber
        // `twne` Z. 1174 (`IFU$="N"GOTO1114`) als drei
        // `worthal_carpenter_*`-Regeln laufen und dort geschlossen wurden.
        // Zwei Umsetzungen einer Originalzeile, zwei Ergebnisse -- deshalb
        // jetzt `true` (Abweichung Nr. 214.8.4).
        TypedArray<Ref<LocationDialogueStep>> steps = _continuation_lines(MSG_DECLINE_SEA_TRAVEL(), true, true);
        steps.append_array(_prompt_steps());
        return steps;
    }
    mode = Mode::NAVIGATION_CONFIRM;
    return _ask_steps(MSG_ASK_NAVIGATION());
}

// Z. 1118-1120 -- das invertierte Gate: "J" beendet den Zweig.
TypedArray<Ref<LocationDialogueStep>> OldSailorConversation::_answer_navigation(bool is_yes) {
    if (is_yes) {
        mode = Mode::KEYWORD_INPUT;
        TypedArray<Ref<LocationDialogueStep>> steps = _continuation_lines(MSG_KNOWS_THE_SEA(), true, true);
        steps.append_array(_prompt_steps());
        return steps;
    }
    mode = Mode::BEER_CONFIRM;
    return _ask_steps(MSG_ASK_BEER());
}

// Z. 1121-1123.
TypedArray<Ref<LocationDialogueStep>> OldSailorConversation::_answer_beer(bool is_yes) {
    if (!is_yes) {
        mode = Mode::KEYWORD_INPUT;
        TypedArray<Ref<LocationDialogueStep>> steps = _continuation_lines(MSG_DECLINE_BEER(), true, true);
        steps.append_array(_prompt_steps());
        return steps;
    }
    mode = Mode::BEER_PAYMENT_CONFIRM;
    return _ask_steps(_cost_prompt_lines(OldSailorCatalog::beer_price_gold()));
}

// Z. 9001-9004 fuer die 2 Gold, danach Z. 1123-1130.
TypedArray<Ref<LocationDialogueStep>> OldSailorConversation::_answer_beer_payment(bool is_yes) {
    if (!is_yes) {
        return _finish_with(MSG_COST_DECLINE());
    }
    Ref<SextantPurchaseService::Result> result = [&] {
        const Ref<CharacterData> part1 = _character();
        const Ref<GameFlagState> part2 = _flag_state();
        return SextantPurchaseService::buy_beer(part1, part2);
    }();
    last_result = result;
    if (!result->success) {
        return _finish_with(
            result->blocked_reason == SextantPurchaseService::BLOCKED_NOT_ENOUGH_GOLD ? MSG_NOT_ENOUGH_GOLD() : DEFAULT_LINES());
    }
    // Z. 1124: wer den Sextanten schon hat, hat das Bier trotzdem bezahlt.
    if (result->already_owns_sextant) {
        mode = Mode::KEYWORD_INPUT;
        TypedArray<Ref<LocationDialogueStep>> steps = _after_payment_blank();
        steps.append_array(_continuation_lines(MSG_THANKS_FOR_BEER(), true, true));
        steps.append_array(_prompt_steps());
        return steps;
    }
    mode = Mode::SEXTANT_INTEREST_CONFIRM;
    TypedArray<Ref<LocationDialogueStep>> offer = _after_payment_blank();
    offer.append_array(_continuation_lines(MSG_THANKS_FOR_BEER_CONTINUED(), true, false));
    offer.append_array(_continuation_lines(MSG_SEXTANT_OFFER(), false, false));
    offer.append(LocationDialogueStep::make(LocationDialogueStep::Kind::ASK, LocationDialogueStep::ASK_YES_NO));
    return offer;
}

// Z. 1130-1131.
TypedArray<Ref<LocationDialogueStep>> OldSailorConversation::_answer_sextant_interest(bool is_yes) {
    if (!is_yes) {
        return _finish_with(MSG_DECLINE_SEXTANT());
    }
    mode = Mode::SEXTANT_PAYMENT_CONFIRM;
    return _ask_steps(_cost_prompt_lines(sextant_price()));
}

// Z. 9001-9004 fuer 420-CHR*10, danach Z. 1131-1132.
TypedArray<Ref<LocationDialogueStep>> OldSailorConversation::_answer_sextant_payment(bool is_yes) {
    if (!is_yes) {
        return _finish_with(MSG_COST_DECLINE());
    }
    Ref<SextantPurchaseService::Result> result = [&] {
        const Ref<CharacterData> part1 = _character();
        const Ref<GameFlagState> part2 = _flag_state();
        return SextantPurchaseService::buy_sextant(part1, part2);
    }();
    last_result = result;
    if (!result->success) {
        return _finish_with(
            result->blocked_reason == SextantPurchaseService::BLOCKED_NOT_ENOUGH_GOLD ? MSG_NOT_ENOUGH_GOLD() : DEFAULT_LINES());
    }
    mode = Mode::KEYWORD_INPUT;
    TypedArray<Ref<LocationDialogueStep>> steps = _after_payment_blank();
    steps.append_array(_continuation_lines(MSG_SEXTANT_HANDOVER(), true, true));
    steps.append_array(_prompt_steps());
    return steps;
}

// Z. 9000: `PRINT"ABER"Z"GOLD-"` -- BASIC setzt vor und hinter die Zahl je
// ein Leerzeichen.
Array OldSailorConversation::_cost_prompt_lines(Int price) {
    Array lines = array({MSG_COST_PROMPT_HEAD, "ABER %d GOLD-"_s % price});
    lines.append_array(MSG_COST_PROMPT_TAIL());
    return lines;
}

// Ein Zweigende nach einer J/N-Antwort: Leerzeile (Z. 999), Antwort, Rede schliessen,
// zurueck zum Schluesselwort-Prompt (GOTO400).
TypedArray<Ref<LocationDialogueStep>> OldSailorConversation::_finish_with(Array lines) {
    mode = Mode::KEYWORD_INPUT;
    TypedArray<Ref<LocationDialogueStep>> steps = _continuation_lines(lines, true, true);
    steps.append_array(_prompt_steps());
    return steps;
}

// Eine Rueckfrage mitten im laufenden Zitat: kein Sprecherkopf,
// danach die J/N-Abfrage (GOSUB970). Die Leerzeile davor stammt aus der
// vorigen Antwort: Z. 971 kehrt ueber Z. 999 zurueck (Nr. 364).
TypedArray<Ref<LocationDialogueStep>> OldSailorConversation::_ask_steps(Array lines) {
    TypedArray<Ref<LocationDialogueStep>> steps = _continuation_lines(lines, true, false);
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::ASK, LocationDialogueStep::ASK_YES_NO));
    return steps;
}

Array OldSailorConversation::_flavor_lines(String keyword) {
    if (keyword == "NAME"_s) {
        return NAME_LINES();
    } else if (keyword == "BERU"_s) {
        return PROFESSION_LINES();
    } else if (keyword == "GESU"_s) {
        return HEALTH_LINES();
    } else if (keyword == "GOLD"_s) {
        return GOLD_LINES();
    }
    return DEFAULT_LINES();
}

TypedArray<Ref<LocationDialogueStep>> OldSailorConversation::_farewell_steps() {
    mode = Mode::CLOSED;
    TypedArray<Ref<LocationDialogueStep>> steps = _speech_steps(FAREWELL_LINES());
    steps.append(LocationDialogueStep::blank());
    for (String line : CLOSING_LINES()) {
        steps.append(LocationDialogueStep::line(line, LocationDialogueStep::Role::NARRATOR));
    }
    steps.append(LocationDialogueStep::blank());
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::END));
    return steps;
}

// GOSUB800: Leerzeile, gelbe Sprecherkopfzeile, dann die Rede in Hellgruen
// mit oeffnendem Anfuehrungszeichen (Z. 819).
TypedArray<Ref<LocationDialogueStep>> OldSailorConversation::_speech_steps(Array lines, bool closes_quote) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    steps.append(LocationDialogueStep::blank());
    for (String header : SPEAKER_HEADER_LINES()) {
        steps.append(LocationDialogueStep::line(header, LocationDialogueStep::Role::HEADER));
    }
    steps.append_array(_quoted_lines(lines, true, closes_quote));
    return steps;
}

// Fortsetzung eines bereits offenen Zitats. `leading_blank` ist die
// Leerzeile, mit der jede J/N-Antwort zurueckkehrt (Z. 971 -> Z. 999,
// Nr. 364); nach einem geglueckten Kauf kommt eine zweite dazu.
// Nr. 313: `twne` Z. 1123 `Z=2:GOSUB9000:SYS5681:PRINT"DANKE, DAS TUT"` und
// Z. 1131 `…:GOSUB9000:SYS5681:PRINT"DANKE SEHR. "` -- nach der Bezahlung
// steht ein `SYS5681` OHNE Ausgabe, eine zweite Leerzeile neben der aus
// Z. 999. Dieselbe Bauform wie beim Heiler (am G64-Original gemessen) und
// beim Schiffskauf derselben Stadt (Z. 1175, im Port schon mit zwei).
TypedArray<Ref<LocationDialogueStep>> OldSailorConversation::_after_payment_blank() {
    return array_of<Ref<LocationDialogueStep>>({LocationDialogueStep::blank()});
}

TypedArray<Ref<LocationDialogueStep>> OldSailorConversation::_continuation_lines(Array lines, bool leading_blank, bool closes_quote) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    if (leading_blank) {
        steps.append(LocationDialogueStep::blank());
    }
    steps.append_array(_quoted_lines(lines, false, closes_quote));
    return steps;
}

TypedArray<Ref<LocationDialogueStep>> OldSailorConversation::_quoted_lines(Array lines, bool opens_quote, bool closes_quote) {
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

// GOTO400: zurueck zur Schluesselwortabfrage.
TypedArray<Ref<LocationDialogueStep>> OldSailorConversation::_prompt_steps() {
    TypedArray<Ref<LocationDialogueStep>> steps;
    steps.append(LocationDialogueStep::blank());
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::PROMPT));
    return steps;
}

Ref<CharacterData> OldSailorConversation::_character() {
    if (character_override != nullptr) {
        return character_override;
    }
    Ref<GameStateData> game_state = _game_state();
    return game_state != nullptr ? game_state->character : Ref<CharacterData>(nullptr);
}

Ref<GameFlagState> OldSailorConversation::_flag_state() {
    if (flag_state_override != nullptr) {
        return flag_state_override;
    }
    Ref<GameStateData> game_state = _game_state();
    return game_state != nullptr ? game_state->game_flag_state : Ref<GameFlagState>(nullptr);
}

Ref<GameStateData> OldSailorConversation::_game_state() {
    Ref<SceneTree> tree = cast<SceneTree>(Engine::get_main_loop());
    if (tree == nullptr) {
        return nullptr;
    }
    return cast<GameStateData>(tree->root->get_node_or_null("GameState"_s));
}

static const ClassBinder<OldSailorConversation> binder_OldSailorConversation(
    "OldSailorConversation", "res://scripts/old_sailors/old_sailor_conversation.gd", [](ClassInfo& c) {
        c.constant("MSG_INTRO", [] { return Variant(OldSailorConversation::MSG_INTRO()); });
        c.constant("MSG_ASK_SEA_TRAVEL", [] { return Variant(OldSailorConversation::MSG_ASK_SEA_TRAVEL()); });
        c.constant("MSG_DECLINE_SEA_TRAVEL", [] { return Variant(OldSailorConversation::MSG_DECLINE_SEA_TRAVEL()); });
        c.constant("MSG_ASK_NAVIGATION", [] { return Variant(OldSailorConversation::MSG_ASK_NAVIGATION()); });
        c.constant("MSG_KNOWS_THE_SEA", [] { return Variant(OldSailorConversation::MSG_KNOWS_THE_SEA()); });
        c.constant("MSG_ASK_BEER", [] { return Variant(OldSailorConversation::MSG_ASK_BEER()); });
        c.constant("MSG_DECLINE_BEER", [] { return Variant(OldSailorConversation::MSG_DECLINE_BEER()); });
        c.constant("MSG_THANKS_FOR_BEER", [] { return Variant(OldSailorConversation::MSG_THANKS_FOR_BEER()); });
        c.constant("MSG_THANKS_FOR_BEER_CONTINUED", [] { return Variant(OldSailorConversation::MSG_THANKS_FOR_BEER_CONTINUED()); });
        c.constant("MSG_SEXTANT_OFFER", [] { return Variant(OldSailorConversation::MSG_SEXTANT_OFFER()); });
        c.constant("MSG_DECLINE_SEXTANT", [] { return Variant(OldSailorConversation::MSG_DECLINE_SEXTANT()); });
        c.constant("MSG_SEXTANT_HANDOVER", [] { return Variant(OldSailorConversation::MSG_SEXTANT_HANDOVER()); });
        c.constant("MSG_COST_PROMPT_HEAD", [] { return Variant(OldSailorConversation::MSG_COST_PROMPT_HEAD); });
        c.constant("MSG_COST_PROMPT_TAIL", [] { return Variant(OldSailorConversation::MSG_COST_PROMPT_TAIL()); });
        c.constant("MSG_COST_DECLINE", [] { return Variant(OldSailorConversation::MSG_COST_DECLINE()); });
        c.constant("MSG_NOT_ENOUGH_GOLD", [] { return Variant(OldSailorConversation::MSG_NOT_ENOUGH_GOLD()); });
        c.field("mode", &OldSailorConversation::mode);
        c.field("input_buffer", &OldSailorConversation::input_buffer);
        c.field("last_result", &OldSailorConversation::last_result);
        c.field("_rng", &OldSailorConversation::_rng);
        c.method("start", &OldSailorConversation::start);
        c.method("is_active", &OldSailorConversation::is_active);
        c.method("handle_letter", &OldSailorConversation::handle_letter);
        c.method("handle_enter", &OldSailorConversation::handle_enter);
        c.method("can_say_farewell", &OldSailorConversation::can_say_farewell);
        c.method("abort_farewell", &OldSailorConversation::abort_farewell);
        c.method("abort", &OldSailorConversation::abort);
    });

}  // namespace ddd
