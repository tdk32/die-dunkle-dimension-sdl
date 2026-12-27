#include "game/healing/healing_conversation.h"

#include "game/character/character_data.h"
#include "game/dialogue/city_insult_filter.h"
#include "game/dialogue/location_dialogue_step.h"
#include "game/dialogue/status_panel_hold.h"
#include "game/healing/healer_catalog.h"
#include "game/healing/healer_data.h"
#include "game/healing/healing_conversation_state.h"
#include "game/healing/healing_quote.h"
#include "game/healing/healing_request.h"
#include "game/healing/healing_result.h"
#include "game/healing/healing_service.h"
#include "game/healing/treatment_rule_data.h"
#include "game/healing/treatment_type.h"
#include "game/quests/generic_npc_reply_catalog.h"
#include "game/quests/service_keyword_fallback.h"

namespace ddd {

HealingConversation::HealingConversation() {
    state = make<HealingConversationState>();
}

const Dictionary& HealingConversation::ECHOES() {
    static const Dictionary value = dict(
        {{"NAME"_s, "?"_s},
         {"BERU"_s, "F?"_s},
         {"WIED"_s, "ERSEHEN."_s},
         {"GESU"_s, "NDHEIT?"_s},
         {"HEIL"_s, "EN"_s},
         {"ENTG"_s, "IFTEN"_s},
         {"REGE"_s, "NERIEREN"_s}});
    return value;
}

const TypedArray<String>& HealingConversation::SPEAKER_HEADER_LINES() {
    static const TypedArray<String> value = array_of<String>({"DER HEILER"_s, "SAGT:"_s});
    return value;
}

const TypedArray<String>& HealingConversation::GREETING_LINES() {
    static const TypedArray<String> value = array_of<String>({"DU SPRICHST"_s, "EINEN HEILER"_s, "AN."_s});
    return value;
}

const TypedArray<String>& HealingConversation::MENU_LINES() {
    static const TypedArray<String> value =
        array_of<String>({"ICH KANN DICH"_s, "ENTGIFTEN ODER"_s, "REGENERIEREN."_s, "WAS MÖCHTEST"_s, "DU?"_s});
    return value;
}

const TypedArray<String>& HealingConversation::PRICE_LINES() {
    static const TypedArray<String> value =
        array_of<String>({"DAS KOSTET DICH"_s, "ABER {cost} GOLD-"_s, "STÜCKE. WILLST"_s, "DU BEZAHLEN?"_s});
    return value;
}

const TypedArray<String>& HealingConversation::DECLINE_LINES() {
    static const TypedArray<String> value = array_of<String>({"NA, DANN NICHT."_s});
    return value;
}

const TypedArray<String>& HealingConversation::NO_GOLD_LINES() {
    static const TypedArray<String> value = array_of<String>({"DU HAST NICHT"_s, "GENUG GOLD!"_s});
    return value;
}

const TypedArray<String>& HealingConversation::SUCCESS_LINES() {
    static const TypedArray<String> value = array_of<String>({"NUN BIST DU"_s, "GEHEILT."_s});
    return value;
}

const TypedArray<String>& HealingConversation::DEFAULT_LINES() {
    static const TypedArray<String> value = array_of<String>({"DAZU KANN"_s, "ICH DIR NICHTS"_s, "SAGEN."_s});
    return value;
}

const TypedArray<String>& HealingConversation::HEALTH_LINES() {
    static const TypedArray<String> value = array_of<String>({"ICH FÜHLE MICH"_s, "NATÜRLICH WOHL"_s});
    return value;
}

const TypedArray<String>& HealingConversation::FAREWELL_LINES() {
    static const TypedArray<String> value = array_of<String>({"HALTE DICH"_s, "IMMER GESUND"_s});
    return value;
}

const TypedArray<String>& HealingConversation::CLOSING_LINES() {
    static const TypedArray<String> value = array_of<String>({"ER WENDET SICH"_s, "AB."_s});
    return value;
}

const Dictionary& HealingConversation::PROFESSION_LINES_BY_HEALER() {
    static const Dictionary value = dict(
        {{"hypochondrius"_s, array_of<String>({"HEILEN IST MEIN"_s, "BERUF"_s})},
         {"appendicus"_s, array_of<String>({"ICH BIN DER"_s, "HEILER DIESER"_s, "STADT"_s})}});
    return value;
}

const TypedArray<String>& HealingConversation::PROFESSION_LINES_DEFAULT() {
    static const TypedArray<String> value = array_of<String>({"ICH BIN EIN"_s, "HEILER"_s});
    return value;
}

void HealingConversation::_init(Ref<HealerData> healer, Ref<CharacterData> character, Ref<RandomNumberGenerator> rng) {
    _healer = healer;
    _character = character;
    _rng = rng != nullptr ? rng : make<RandomNumberGenerator>();
    state->healer_id = healer != nullptr ? healer->id : ""_s;
    state->npc_id = healer != nullptr ? healer->npc_id : ""_s;
    if (healer != nullptr) {
        state->available_rules = HealerCatalog::get_treatment_rules(healer->id);
    }
}

// Z. 280-297 + GOSUB900: Anrede in Cyan, danach die Schluesselwortabfrage.
TypedArray<Ref<LocationDialogueStep>> HealingConversation::start() {
    is_active = true;
    input_buffer = ""_s;
    state->interaction_locked = true;
    TypedArray<Ref<LocationDialogueStep>> steps;
    if (_healer == nullptr || _character == nullptr) {
        is_active = false;
        state->mode = HealingConversationState::Mode::CLOSED;
        steps.append(LocationDialogueStep::line(NO_ANSWER_LINE, LocationDialogueStep::Role::ALERT));
        steps.append(LocationDialogueStep::blank());
        steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::END));
        return steps;
    }
    state->mode = HealingConversationState::Mode::KEYWORD_INPUT;
    for (String line : GREETING_LINES()) {
        steps.append(LocationDialogueStep::line(line, LocationDialogueStep::Role::GREETING));
    }
    // Z. 298/299: `IFH=13ORRND(TI)<.5GOTO400` -- sonst `GOTO820`. Mit 50 %
    // Wahrscheinlichkeit stellt sich der NPC ungefragt vor, bevor die
    // Schluesselwortabfrage kommt.
    if (_rng->randf() < 0.5) {
        steps.append_array(_speech_steps(_flavor_lines("NAME"_s)));
    }
    // Z. 297 -> 400 -> 900 `GOSUB999` (= `SYS5681:SYS5681`): zwischen der
    // Anrede und "DEIN BEGEHR?" steht eine Leerzeile, genauso wie hinter
    // jeder Antwort. Am Original in VICE gemessen, siehe
    // docs/city_dialogue_greeting_blank_line_analysis.md.
    steps.append_array(_closing_steps());
    return steps;
}

TypedArray<Ref<LocationDialogueStep>> HealingConversation::handle_letter(String letter) {
    TypedArray<Ref<LocationDialogueStep>> empty;
    if (!is_active || state->mode != HealingConversationState::Mode::KEYWORD_INPUT) {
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

void HealingConversation::handle_backspace() {
    if (!is_active || state->mode != HealingConversationState::Mode::KEYWORD_INPUT) {
        return;
    }
    if (input_buffer.length() > 0) {
        input_buffer = input_buffer.substr(0, input_buffer.length() - 1);
    }
}

// Z. 910: Enter mit leerem Puffer sendet "WIED".
TypedArray<Ref<LocationDialogueStep>> HealingConversation::handle_enter() {
    TypedArray<Ref<LocationDialogueStep>> steps;
    if (!is_active || state->mode != HealingConversationState::Mode::KEYWORD_INPUT) {
        return steps;
    }
    if (input_buffer.length() != 0) {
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
bool HealingConversation::can_say_farewell() {
    return is_active && state->mode == HealingConversationState::Mode::KEYWORD_INPUT && input_buffer.is_empty();
}

// Z. 910 und Z. 400 zusammen: der Abbruchwurf nach einem Leer-RETURN.
//
// Z. 910 hat `WIED` schon gedruckt (`PRINTN$;`), Z. 400 haengt sein
// Leerzeichen an, und die Wortergaenzung `ERSEHEN.` aus Z. 420 wird
// uebersprungen -- auf dem Schirm bleibt `WIED ` stehen. Deshalb steht hier
// der Schluesselwortname VOR den Schritten aus abort(), anders als beim
// Buchstabenpfad, wo der Renderer die vier Buchstaben schon gedruckt hat
// (Abweichung Nr. 214.8.5).
TypedArray<Ref<LocationDialogueStep>> HealingConversation::abort_farewell() {
    TypedArray<Ref<LocationDialogueStep>> steps;
    if (!can_say_farewell()) {
        return steps;
    }
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::APPEND, FAREWELL_KEYWORD));
    steps.append_array(abort());
    return steps;
}

// Z. 400: der 5 %-Abbruch verwirft das eingegebene Wort und verabschiedet
// (CityKeywordAbort entscheidet, der Controller ruft das hier auf).
TypedArray<Ref<LocationDialogueStep>> HealingConversation::abort() {
    TypedArray<Ref<LocationDialogueStep>> steps;
    if (!is_active) {
        return steps;
    }
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::APPEND, DEFAULT_ECHO));
    steps.append_array(_farewell_steps());
    return steps;
}

// J/N-Antwort auf die Preisfrage (GOSUB9001). Beide Behandlungen verlangen
// immer eine Bestaetigung -- es gibt keinen unbestaetigten Pfad wie bei
// ATOR im Trainingssystem.
TypedArray<Ref<LocationDialogueStep>> HealingConversation::handle_yes_no(bool answer) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    if (!is_active || state->mode != HealingConversationState::Mode::CONFIRM) {
        return steps;
    }
    state->mode = HealingConversationState::Mode::KEYWORD_INPUT;
    state->pending_confirmation = false;
    Ref<TreatmentRuleData> rule = _pending_rule;
    _pending_rule = nullptr;
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::APPEND, answer ? "J"_s : "N"_s));
    if (!answer) {
        state->selected_rule_id = ""_s;
        steps.append_array(_answer_steps(DECLINE_LINES()));
        steps.append_array(_closing_steps());
        return steps;
    }
    steps.append_array(_apply_rule(rule));
    return steps;
}

TypedArray<Ref<LocationDialogueStep>> HealingConversation::_process_keyword(String keyword) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    // Die Wortergaenzung kann auch aus einer Verteilerregel kommen
    // (Abweichung Nr. 149). In der Referenzauflage ergaenzte `RAST` zu
    // `ULLAH`; seit Nr. 171 heisst das Wort OPEC und ergaenzt nichts.
    // Reihenfolge und Sonderfall (stehender Cursor, Z. 1120 der G64) stehen
    // in ServiceKeywordFallback.echo_step() -- eine Stelle fuer alle fuenf
    // Dienstleisterklassen (Nr. 214.8.2).
    steps.append(
        ServiceKeywordFallback::echo_step(
            _fallback_location_id(), _fallback_npc_id(), keyword, to_string(ECHOES().get(keyword, ""_s)), DEFAULT_ECHO));
    // Z. 415/449: der Beleidigungsfilter des gemeinsamen Rahmens gilt
    // fuer jeden NPC.
    if (CityInsultFilter::is_insult(keyword)) {
        steps.append_array(_speech_steps(CityInsultFilter::LINES()));
        steps.append_array(_closing_steps());
        return steps;
    }
    if (keyword == FAREWELL_KEYWORD) {
        steps.append_array(_farewell_steps());
        return steps;
    }
    if (_healer == nullptr) {
        steps.append_array(_speech_steps(DEFAULT_LINES()));
        steps.append_array(_closing_steps());
        return steps;
    }
    Ref<TreatmentRuleData> direct_rule = HealerCatalog::get_rule_for_selection_keyword(_healer->id, keyword);
    if (direct_rule != nullptr) {
        steps.append_array(_handle_rule_selected(direct_rule));
        return steps;
    }
    if (keyword == MENU_KEYWORD) {
        // Z. 1030-1031: reines Infomenue ohne Wirkung und ohne Kosten.
        steps.append_array(_speech_steps(MENU_LINES()));
        steps.append_array(_closing_steps());
        return steps;
    }
    steps.append_array(_speech_steps(_flavor_lines(keyword)));
    steps.append_array(_closing_steps());
    return steps;
}

TypedArray<Ref<LocationDialogueStep>> HealingConversation::_handle_rule_selected(Ref<TreatmentRuleData> rule) {
    Ref<HealingQuote> quote = HealingService::quote_treatment(_healer->id, rule->rule_id, _character);
    state->selected_rule_id = rule->rule_id;
    state->last_quote = quote;
    _pending_rule = rule;
    state->mode = HealingConversationState::Mode::CONFIRM;
    state->pending_confirmation = true;
    TypedArray<String> lines;
    for (String line : PRICE_LINES()) {
        lines.append(line.replace("{cost}"_s, str(quote->calculated_cost)));
    }
    // Z. 9001 endet mit `PRINT"DU BEZAHLEN?";` OHNE `%` -- die Rede bleibt
    // offen, weil die J/N-Antwort direkt dahinter erscheint.
    TypedArray<Ref<LocationDialogueStep>> steps = _speech_steps(lines, false);
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::ASK, LocationDialogueStep::ASK_YES_NO));
    return steps;
}

TypedArray<Ref<LocationDialogueStep>> HealingConversation::_apply_rule(Ref<TreatmentRuleData> rule) {
    Ref<HealingRequest> request = make<HealingRequest>();
    request->healer_id = _healer->id;
    request->city_id = _healer->city_id;
    request->npc_id = _healer->npc_id;
    request->rule_id = rule->rule_id;
    request->treatment_type = rule->treatment_type;
    request->gold = _character->gold;
    request->confirmed = true;
    request->interaction_id = "%s:%s"_s % array({_healer->city_id, _healer->npc_id});
    Ref<HealingResult> result = HealingService::apply_treatment(request, _character);
    state->last_result = result;
    state->mode = HealingConversationState::Mode::KEYWORD_INPUT;
    state->selected_rule_id = ""_s;
    TypedArray<String> lines = DEFAULT_LINES();
    if (result->success) {
        lines = SUCCESS_LINES();
    } else if (result->blocked_reason == HealingService::NO_GOLD_REASON) {
        lines = NO_GOLD_LINES();
    }
    TypedArray<Ref<LocationDialogueStep>> steps;
    if (result->success) {
        // Z. 1034-1036 stehen VOR dem "NUN BIST DU GEHEILT" von Z. 1037 --
        // erst klingt und blitzt es, dann kommt der Satz. In der
        // Druidenhuette ist es umgekehrt (Z. 504 "LASS MICH DICH HEILEN...",
        // danach Z. 510-514); beide Reihenfolgen sind am Treiber nachgesehen,
        // nicht von der einen auf die andere geschlossen.
        //
        // Nur bei Erfolg: ohne Gold springt Z. 9000 zurueck, bevor Z. 1034
        // ueberhaupt erreicht wird.
        String effect_id = EFFECT_TREATMENT_VITALITY;
        if (rule->treatment_type == TreatmentType::Type::POISON) {
            effect_id = EFFECT_TREATMENT_POISON;
        }
        steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::EFFECT, effect_id));
        steps.append(LocationDialogueStep::wait_for_sound_loop());
        // Nr. 313: Z. 1036 endet nach dem Blitz auf `SYS5681` -- eine zweite
        // Leerzeile neben der aus Z. 999, die _answer_steps() setzt. Am
        // G64-Original in Trisdic gemessen: `DU BEZAHLEN? J` / leer / leer /
        // `NUN BIST DU` / `GEHEILT.%`. Zeichengleich in allen acht Treibern.
        steps.append(LocationDialogueStep::blank());
    }
    steps.append_array(_answer_steps(lines));
    if (result->success) {
        steps.append(StatusPanelHold::show_values_step());  // Z. 1037, hinter dem Satz
    }
    steps.append_array(_closing_steps());
    return steps;
}

// --- Originaltexte je Heiler (siehe docs/healing_system_analysis.md) ---

Array HealingConversation::_flavor_lines(String keyword) {
    if (keyword == "GOLD"_s) {
        // Z. 403/1016: `GOLD` beantwortet JEDE Rolle mit demselben Satz.
        return GenericNpcReplyCatalog::GOLD_LINES();
    } else if (keyword == "BERU"_s) {
        return PROFESSION_LINES_BY_HEALER().get(_healer->id, PROFESSION_LINES_DEFAULT()).to<Array>();
    } else if (keyword == "NAME"_s) {
        return array({NAME_INTRO_LINE, _healer->display_name.to_upper()});
    } else if (keyword == "GESU"_s) {
        return HEALTH_LINES();
    }
    // Kein eigenes Wort -- erst den Verteiler fragen (Abweichung Nr. 149).
    TypedArray<String> from_rules = _fallback_lines(keyword);
    if (!from_rules.is_empty()) {
        return from_rules;
    }
    return DEFAULT_LINES();
}

// Z. 882/897-898: Abschiedssatz, dann der gelbe Erzaehlertext.
TypedArray<Ref<LocationDialogueStep>> HealingConversation::_farewell_steps() {
    is_active = false;
    state->mode = HealingConversationState::Mode::CLOSED;
    state->completed = true;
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
// -- die erste Zeile beginnt mit dem Anfuehrungszeichen, die letzte endet
// mit Punkt und schliessendem Anfuehrungszeichen (Z. 839/897 `PRINT".%"`).
TypedArray<Ref<LocationDialogueStep>> HealingConversation::_speech_steps(Array lines, bool closes_quote) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    steps.append(LocationDialogueStep::blank());
    for (String header : SPEAKER_HEADER_LINES()) {
        steps.append(LocationDialogueStep::line(header, LocationDialogueStep::Role::HEADER));
    }
    steps.append_array(_quoted_lines(lines, true, closes_quote));
    return steps;
}

// Antwort direkt nach einer J/N-Frage: eine Leerzeile, dann der Text ohne
// erneute Kopfzeile und ohne oeffnendes Anfuehrungszeichen (Z. 971/999).
TypedArray<Ref<LocationDialogueStep>> HealingConversation::_answer_steps(Array lines) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    steps.append(LocationDialogueStep::blank());
    steps.append_array(_quoted_lines(lines, false, true));
    return steps;
}

// Setzt das oeffnende Anfuehrungszeichen und schliesst die letzte Zeile ab.
// Zeilen, die bereits mit einem Satzzeichen enden, bekommen keinen zweiten
// Punkt -- das Original schreibt ihn nur dort, wo `PRINT".%"` folgt.
TypedArray<Ref<LocationDialogueStep>> HealingConversation::_quoted_lines(Array lines, bool opens_quote, bool closes_quote) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    for (Int index = 0, index_end = lines.size(); index < index_end; ++index) {
        String text = to_string(lines[index]);
        if (index == 0 && opens_quote) {
            text = LocationDialogueStep::opening_speech(text);
        }
        if (index == lines.size() - 1 && closes_quote) {
            // Z. 839/897 setzen den Schlusspunkt selbst (`PRINT".%"`); Zeilen,
            // die schon ein Satzzeichen tragen, bekommen keinen zweiten.
            text = LocationDialogueStep::closing_speech(text);
        }
        steps.append(LocationDialogueStep::line(text, LocationDialogueStep::Role::SPEECH));
    }
    return steps;
}

// Nach jeder Antwort folgt eine Leerzeile und die naechste
// Schluesselwortabfrage (Z. 442 `GOTO400`).
TypedArray<Ref<LocationDialogueStep>> HealingConversation::_closing_steps() {
    TypedArray<Ref<LocationDialogueStep>> steps;
    steps.append(LocationDialogueStep::blank());
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::PROMPT));
    return steps;
}

// --- Rueckfallweg in den Schluesselwortverteiler (Abweichung Nr. 149) ---
//
// Das Original hat pro NPC EINEN Verteiler (Z. 400-449); das
// Heilergespraech ist darin nur ein Zweig. Diese Klasse ersetzt den
// Verteiler, weil `CityController` sie vor ihm abfaengt -- deshalb fragt
// sie ihn hier fuer jedes Wort, das sie selbst nicht kennt, bevor sie mit
// "DAZU KANN ICH DIR NICHTS SAGEN." antwortet.
//
// Belegfall: `twng` Z. 412 `IFN$="OPEC"GOTO1120` -- der einzige
// Verteilerzweig aller acht Stadttreiber OHNE `IFH=`-Bedingung. Er gilt
// damit auch fuer diese Rolle. Siehe ServiceKeywordFallback.
String HealingConversation::_fallback_location_id() {
    return _healer != nullptr ? _healer->city_id : ""_s;
}

String HealingConversation::_fallback_npc_id() {
    return _healer != nullptr ? _healer->npc_id : ""_s;
}

TypedArray<String> HealingConversation::_fallback_lines(String keyword) {
    return ServiceKeywordFallback::lines_for(_fallback_location_id(), _fallback_npc_id(), keyword);
}

String HealingConversation::_fallback_echo(String keyword) {
    return ServiceKeywordFallback::echo_for(_fallback_location_id(), _fallback_npc_id(), keyword);
}

static const ClassBinder<HealingConversation> binder_HealingConversation(
    "HealingConversation", "res://scripts/healing/healing_conversation.gd", [](ClassInfo& c) {
        c.field("is_active", &HealingConversation::is_active);
        c.field("input_buffer", &HealingConversation::input_buffer);
        c.field("state", &HealingConversation::state);
        c.field("_rng", &HealingConversation::_rng);
        c.method("start", &HealingConversation::start);
        c.method("handle_letter", &HealingConversation::handle_letter);
        c.method("handle_enter", &HealingConversation::handle_enter);
        c.method("can_say_farewell", &HealingConversation::can_say_farewell);
        c.method("abort_farewell", &HealingConversation::abort_farewell);
        c.method("abort", &HealingConversation::abort);
    });

}  // namespace ddd
