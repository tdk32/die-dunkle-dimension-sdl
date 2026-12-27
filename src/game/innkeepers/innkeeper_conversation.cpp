#include "game/innkeepers/innkeeper_conversation.h"

#include "game/character/character_data.h"
#include "game/dialogue/city_insult_filter.h"
#include "game/dialogue/location_dialogue_step.h"
#include "game/innkeepers/innkeeper_catalog.h"
#include "game/innkeepers/innkeeper_conversation_state.h"
#include "game/innkeepers/innkeeper_data.h"
#include "game/innkeepers/innkeeper_quote.h"
#include "game/innkeepers/innkeeper_request.h"
#include "game/innkeepers/innkeeper_result.h"
#include "game/innkeepers/innkeeper_rule_data.h"
#include "game/innkeepers/innkeeper_service.h"
#include "game/quests/generic_npc_reply_catalog.h"
#include "game/quests/service_keyword_fallback.h"

namespace ddd {

InnkeeperConversation::InnkeeperConversation() {
    state = make<InnkeeperConversationState>();
}

const Dictionary& InnkeeperConversation::ECHOES() {
    static const Dictionary value = dict({{"NAME"_s, "?"_s}, {"BERU"_s, "F?"_s}, {"WIED"_s, "ERSEHEN."_s}, {"GESU"_s, "NDHEIT?"_s}});
    return value;
}

const Dictionary& InnkeeperConversation::GREETING_LINES_BY_INNKEEPER() {
    static const Dictionary value = dict(
        {{"castle_corollus"_s, array_of<String>({"DU SPRICHST"_s, "EINEN KOCH AN."_s})},
         {"trisdic_quorus"_s, array_of<String>({"DU SPRICHST"_s, "DEN GASTWIRT"_s, "AN."_s})},
         {"worthal_kulinarus"_s, array_of<String>({"DU SPRICHST"_s, "EINEN KOCH"_s, "AN."_s})},
         {"worthal_dolph"_s, array_of<String>({"DU SPRICHST"_s, "EINEN GASTWIRT"_s, "AN."_s})},
         {"gaht_elrond"_s, array_of<String>({"DU SPRICHST"_s, "DEN GASTWIRT"_s, "AN."_s})},
         {"ackbah_ali"_s, array_of<String>({"DU SPRICHST"_s, "DEN GASTWIRT"_s, "AN."_s})},
         {"damraskan_talenc"_s, array_of<String>({"DU SPRICHST"_s, "EINEN KOCH"_s, "AN."_s})},
         {"damraskan_selver"_s, array_of<String>({"DU SPRICHST"_s, "DEN GASTWIRT"_s, "AN."_s})},
         {"muspel_osmond"_s, array_of<String>({"DU SPRICHST"_s, "EINEN KOCH"_s, "AN."_s})},
         {"mubrak_raskell"_s, array_of<String>({"DU SPRICHST"_s, "EINEN KOCH"_s, "AN."_s})}});
    return value;
}

const Dictionary& InnkeeperConversation::NAME_LINES_BY_INNKEEPER() {
    static const Dictionary value = dict({{"ackbah_ali"_s, array_of<String>({"ICH BIN ALI"_s})}});
    return value;
}

const Dictionary& InnkeeperConversation::HEALTH_LINES_BY_INNKEEPER() {
    static const Dictionary value = dict(
        {{"castle_corollus"_s, array_of<String>({"BISSCHEN HEISS"_s, "IST'S HIER"_s})},
         {"trisdic_quorus"_s, array_of<String>({"ICH HAB' LEICHT"_s, "EINEN IM KAHN"_s})},
         {"worthal_kulinarus"_s, array_of<String>({"GEHT SO, DANKE"_s, "DER NACHFRAGE"_s})},
         {"worthal_dolph"_s, array_of<String>({"AUSGEZEICHNET"_s})},
         {"gaht_elrond"_s, array_of<String>({"ICH BIN GANZ"_s, "ZUFRIEDEN"_s})},
         {"ackbah_ali"_s, array_of<String>({"MIR GEHEN GUT"_s})},
         {"damraskan_talenc"_s, array_of<String>({"ALLES KLAR"_s})},
         {"damraskan_selver"_s, array_of<String>({"AUSGEZEICHNET,"_s, "DANKE"_s})},
         {"muspel_osmond"_s, array_of<String>({"ES MUSS JA"_s})},
         {"mubrak_raskell"_s, array_of<String>({"MIR IST HEISS"_s})}});
    return value;
}

const Dictionary& InnkeeperConversation::PROFESSION_LINES_BY_INNKEEPER() {
    static const Dictionary value = dict(
        {{"castle_corollus"_s, array_of<String>({"ICH MACHE HIER"_s, "DAS ESSEN"_s})},
         {"trisdic_quorus"_s, array_of<String>({"ICH BEDIENE UND"_s, "MACH'S ESSEN"_s})},
         {"worthal_kulinarus"_s, array_of<String>({"RATE MAL - MAN"_s, "SIEHT DOCH, DASS"_s, "ICH HIER DAS"_s, "ESSEN MACHE"_s})},
         {"worthal_dolph"_s, array_of<String>({"ICH BIN HIER"_s, "DER WIRT"_s})},
         {"gaht_elrond"_s, array_of<String>({"ICH BEDIENE UND"_s, "MACH'S ESSEN"_s})},
         {"ackbah_ali"_s, array_of<String>({"ICH KOCHEN GUT"_s, "ESSEN"_s})},
         {"damraskan_talenc"_s, array_of<String>({"ICH BEREITE DAS"_s, "ESSEN"_s})},
         {"damraskan_selver"_s, array_of<String>({"ICH BIN HIER"_s, "DER WIRT"_s})},
         {"muspel_osmond"_s, array_of<String>({"ICH BEREITE DAS"_s, "ESSEN"_s})},
         {"mubrak_raskell"_s, array_of<String>({"ICH BEREITE DAS"_s, "ESSEN"_s})}});
    return value;
}

const Dictionary& InnkeeperConversation::FAREWELL_LINES_BY_INNKEEPER() {
    static const Dictionary value = dict(
        {{"castle_corollus"_s, array_of<String>({"GUTEN APPETIT"_s})},
         {"trisdic_quorus"_s, array_of<String>({"TRINK 'N BIER"_s})},
         {"worthal_kulinarus"_s, array_of<String>({"ISS TÜCHTIG"_s})},
         {"worthal_dolph"_s, array_of<String>({"TRINK 'N BIER"_s})},
         {"gaht_elrond"_s, array_of<String>({"TRINK 'N BIER"_s})},
         {"ackbah_ali"_s, array_of<String>({"TRINK 'N BIER"_s})},
         {"damraskan_talenc"_s, array_of<String>({"GUTEN HUNGER"_s})},
         {"damraskan_selver"_s, array_of<String>({"GEH' MAL WAS"_s, "TRINKEN"_s})},
         {"muspel_osmond"_s, array_of<String>({"GUTEN HUNGER"_s})},
         {"mubrak_raskell"_s, array_of<String>({"HAU 'REIN"_s})}});
    return value;
}

const Dictionary& InnkeeperConversation::OFFER_LINES_BY_INNKEEPER() {
    static const Dictionary value = dict(
        {{"castle_corollus"_s,
          array_of<String>({"ICH KOCHE SEHR"_s, "GUT. WILLST DU"_s, "EIN LUNCHPAKET"_s, "MIT 25 LUXUSPOR-"_s, "TIONEN KAUFEN?"_s})},
         {"trisdic_quorus"_s,
          array_of<String>({"HIER GIBT'S "_s, "GUTE HAUSMANNS-"_s, "KOST. WILLST DU"_s, "EIN PAKET MIT 20"_s, "RATIONEN?"_s})},
         {"worthal_kulinarus"_s,
          array_of<String>({"HIER GIBT'S "_s, "LECKERE FISCH-"_s, "GERICHTE. WILLST"_s, "DU EIN PAKET MIT"_s, "15 RATIONEN?"_s})},
         {"gaht_elrond"_s, array_of<String>(
                               {"ICH BEREITE DIE"_s, "KÖSTLICHEN SPE-"_s, "ZIALITÄTEN DER"_s, "ELFEN ZU. WIE"_s, "WÄR'S MIT ZEHN"_s,
                                "RATIONEN?"_s})},  // `twng` Z. 1042: die G64 verkauft hier **10** Rationen, die
                                                   // Referenzauflage 20 (Projektregel 2026-08-23: bei Zweifel gilt die
                                                   // G64). Die uebrigen Wirte sind in beiden Auflagen gleich.

         {"ackbah_ali"_s, array_of<String>({"ICH MACHEN"_s, "LECKER KUSKUS"_s, "MIT KNOBLAUCH."_s, "WOLLEN KAUFEN"_s, "10 RATIONEN?"_s})},
         {"damraskan_talenc"_s, array_of<String>({"ICH MACHE GANZ"_s, "LECKERE BRATEN."_s, "MÖCHTEST DU"_s, "12 RATIONEN?"_s})},
         {"muspel_osmond"_s, array_of<String>({"UNSERE SPEZIALI-"_s, "TÄT IST RAGOUT."_s, "MÖCHTEST DU"_s, "16 RATIONEN?"_s})},
         {"mubrak_raskell"_s, array_of<String>(
                                  {"DIE POMMESBUDE"_s, "BRAUCHT ZWAR"_s, "DRINGEND EINEN"_s, "ÖLWECHSEL, ABER"_s, "MÖCHTEST DU"_s,
                                   "TROTZDEM"_s, "10 RATIONEN?"_s})}});
    return value;
}

const Dictionary& InnkeeperConversation::DECLINE_LINES_BY_INNKEEPER() {
    static const Dictionary value = dict(
        {{"castle_corollus"_s, array_of<String>({"WIE DU WILLST."_s})},
         {"trisdic_quorus"_s, array_of<String>({"DANN LASS ES."_s})},
         {"worthal_kulinarus"_s, array_of<String>({"DANN LASS ES."_s})},
         {"gaht_elrond"_s, array_of<String>({"DANN LASS ES."_s})},
         {"ackbah_ali"_s, array_of<String>({"ICH BELEIDIGT."_s})},
         {"damraskan_talenc"_s, array_of<String>({"WIE DU WILLST."_s})},
         {"muspel_osmond"_s, array_of<String>({"DANN LASS ES."_s})},
         {"mubrak_raskell"_s, array_of<String>({"DANN LASS ES."_s})}});
    return value;
}

const Dictionary& InnkeeperConversation::REPEAT_LINE_BY_INNKEEPER() {
    static const Dictionary value = dict(
        {{"castle_corollus"_s, "NOCH EINS?"_s},
         {"trisdic_quorus"_s, "NOCH EINS?"_s},
         {"worthal_kulinarus"_s, "NOCH EINS?"_s},
         {"gaht_elrond"_s, "NOCH EINS?"_s},
         {"ackbah_ali"_s, "NOCH MEHR?"_s},
         {"damraskan_talenc"_s, "NOCH MEHR?"_s},
         {"muspel_osmond"_s, "NOCH MEHR?"_s},
         {"mubrak_raskell"_s, "NOCH MEHR?"_s}});
    return value;
}

const Dictionary& InnkeeperConversation::EXTRA_BLANKS_BEFORE_REPEAT_BY_INNKEEPER() {
    static const Dictionary value = dict({{"castle_corollus"_s, 1}});
    return value;
}

const Dictionary& InnkeeperConversation::INN_DIALOG_PAGES_BY_INNKEEPER() {
    static const Dictionary value = dict(
        {{"worthal_dolph"_s,
          array_of<TypedArray<String>>({array_of<String>({"JA, SETZ DICH"_s, "AN EINEN TISCH,"_s, "ICH KOMME"_s, "GLEICH."_s})})},
         {"damraskan_selver"_s,
          array_of<TypedArray<String>>(
              {array_of<String>({"DU WEISST DOCH:"_s, "WER NIX WIRD,"_s, "WIRD WIRT."_s}),
               array_of<String>(
                   {"ABER SPASS BEI-"_s, "SEITE, MIR"_s, "GEHÖRT DER"_s, "SCHUPPEN HIER."_s, "WIR HABEN EINE"_s, "BAR, EINE GRILL-"_s,
                    "STUBE, EIN"_s, "SCHWIMMBAD, EINE"_s, "SAUNA UND SOGAR"_s, "EIN SOLARIUM."_s}),
               array_of<String>(
                   {"DAS SOLARIUM IST"_s, "DRAUSSEN VOR DER"_s, "TÜR - ABER NUR"_s, "WENN DIE SONNE"_s, "SCHEINT, HAHA."_s})})}});
    return value;
}

const TypedArray<String>& InnkeeperConversation::PRICE_LINES() {
    static const TypedArray<String> value =
        array_of<String>({"DAS KOSTET DICH"_s, "ABER {cost} GOLD-"_s, "STÜCKE. WILLST"_s, "DU BEZAHLEN?"_s});
    return value;
}

const TypedArray<String>& InnkeeperConversation::PAYMENT_DECLINE_LINES() {
    static const TypedArray<String> value = array_of<String>({"NA, DANN NICHT."_s});
    return value;
}

const TypedArray<String>& InnkeeperConversation::NO_GOLD_LINES() {
    static const TypedArray<String> value = array_of<String>({"DU HAST NICHT"_s, "GENUG GOLD!"_s});
    return value;
}

const TypedArray<String>& InnkeeperConversation::DEFAULT_LINES() {
    static const TypedArray<String> value = array_of<String>({"DAZU KANN"_s, "ICH DIR NICHTS"_s, "SAGEN."_s});
    return value;
}

const TypedArray<String>& InnkeeperConversation::CLOSING_LINES() {
    static const TypedArray<String> value = array_of<String>({"ER WENDET SICH"_s, "AB."_s});
    return value;
}

void InnkeeperConversation::_init(
    Ref<InnkeeperData> innkeeper, Ref<CharacterData> character, Ref<GameStateData> game_state, Ref<RandomNumberGenerator> rng) {
    _innkeeper = innkeeper;
    _character = character;
    _game_state = game_state;
    _rng = rng != nullptr ? rng : make<RandomNumberGenerator>();
    state->innkeeper_id = innkeeper != nullptr ? innkeeper->id : ""_s;
    state->npc_id = innkeeper != nullptr ? innkeeper->npc_id : ""_s;
}

// Z. 280-297 + GOSUB900: Anrede in Cyan, danach die Schluesselwortabfrage.
TypedArray<Ref<LocationDialogueStep>> InnkeeperConversation::start() {
    is_active = true;
    input_buffer = ""_s;
    state->interaction_locked = true;
    TypedArray<Ref<LocationDialogueStep>> steps;
    if (_innkeeper == nullptr || _character == nullptr) {
        is_active = false;
        state->mode = InnkeeperConversationState::Mode::CLOSED;
        steps.append(LocationDialogueStep::line(NO_ANSWER_LINE, LocationDialogueStep::Role::ALERT));
        steps.append(LocationDialogueStep::blank());
        steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::END));
        return steps;
    }
    state->mode = InnkeeperConversationState::Mode::KEYWORD_INPUT;
    for (Variant line : _greeting_lines()) {
        steps.append(LocationDialogueStep::line(to_string(line), LocationDialogueStep::Role::GREETING));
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

TypedArray<Ref<LocationDialogueStep>> InnkeeperConversation::handle_letter(String letter) {
    TypedArray<Ref<LocationDialogueStep>> empty;
    if (!is_active || state->mode != InnkeeperConversationState::Mode::KEYWORD_INPUT) {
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

void InnkeeperConversation::handle_backspace() {
    if (!is_active || state->mode != InnkeeperConversationState::Mode::KEYWORD_INPUT) {
        return;
    }
    if (input_buffer.length() > 0) {
        input_buffer = input_buffer.substr(0, input_buffer.length() - 1);
    }
}

// Z. 910: Enter mit leerem Puffer sendet "WIED".
TypedArray<Ref<LocationDialogueStep>> InnkeeperConversation::handle_enter() {
    TypedArray<Ref<LocationDialogueStep>> steps;
    if (!is_active || state->mode != InnkeeperConversationState::Mode::KEYWORD_INPUT) {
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
bool InnkeeperConversation::can_say_farewell() {
    return is_active && state->mode == InnkeeperConversationState::Mode::KEYWORD_INPUT && input_buffer.is_empty();
}

// Z. 910 und Z. 400 zusammen: der Abbruchwurf nach einem Leer-RETURN.
//
// Z. 910 hat `WIED` schon gedruckt (`PRINTN$;`), Z. 400 haengt sein
// Leerzeichen an, und die Wortergaenzung `ERSEHEN.` aus Z. 420 wird
// uebersprungen -- auf dem Schirm bleibt `WIED ` stehen. Deshalb steht hier
// der Schluesselwortname VOR den Schritten aus abort(), anders als beim
// Buchstabenpfad, wo der Renderer die vier Buchstaben schon gedruckt hat
// (Abweichung Nr. 214.8.5).
TypedArray<Ref<LocationDialogueStep>> InnkeeperConversation::abort_farewell() {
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
TypedArray<Ref<LocationDialogueStep>> InnkeeperConversation::abort() {
    TypedArray<Ref<LocationDialogueStep>> steps;
    if (!is_active) {
        return steps;
    }
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::APPEND, DEFAULT_ECHO));
    steps.append_array(_farewell_steps());
    return steps;
}

// J/N auf eines der beiden Gates. Welches gemeint ist, sagt `state.mode` --
// deshalb braucht es keinen zusaetzlichen Unterzustand.
TypedArray<Ref<LocationDialogueStep>> InnkeeperConversation::handle_yes_no(bool answer) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    switch (state->mode) {
        case InnkeeperConversationState::Mode::OFFER_CONFIRM: {
            steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::APPEND, answer ? "J"_s : "N"_s));
            steps.append_array(_answer_offer(answer));
            break;
        }
        case InnkeeperConversationState::Mode::PAYMENT_CONFIRM: {
            steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::APPEND, answer ? "J"_s : "N"_s));
            steps.append_array(_answer_payment(answer));
            break;
        }
    }
    return steps;
}

// Z. 1043: `N` verlaesst die Kaufschleife per GOTO400, `J` fuehrt zur
// Preisfrage (Z. 1044 GOSUB9000).
TypedArray<Ref<LocationDialogueStep>> InnkeeperConversation::_answer_offer(bool answer) {
    if (!answer) {
        state->mode = InnkeeperConversationState::Mode::KEYWORD_INPUT;
        state->pending_confirmation = false;
        state->selected_rule_id = ""_s;
        _pending_rule = nullptr;
        TypedArray<Ref<LocationDialogueStep>> steps = _answer_steps(_decline_lines());
        steps.append_array(_closing_steps());
        return steps;
    }
    Ref<InnkeeperQuote> quote = InnkeeperService::quote_innkeeper_service(_build_request(_pending_rule), _character);
    state->quote = quote;
    state->mode = InnkeeperConversationState::Mode::PAYMENT_CONFIRM;
    state->pending_confirmation = true;
    TypedArray<String> lines;
    for (String line : PRICE_LINES()) {
        lines.append(line.replace("{cost}"_s, str(quote->calculated_cost)));
    }
    // Z. 9001 endet mit `PRINT"DU BEZAHLEN?";` OHNE `%` -- die Rede bleibt
    // offen, weil die J/N-Antwort direkt dahinter erscheint.
    TypedArray<Ref<LocationDialogueStep>> steps = _answer_steps(lines, false);
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::ASK, LocationDialogueStep::ASK_YES_NO));
    return steps;
}

// Z. 9001-9004 + Z. 1045: `N` und Goldmangel verlassen die Schleife per
// GOTO400, Erfolg fragt "NOCH EINS?"/"NOCH MEHR?" und springt auf Gate 1
// zurueck (GOTO1043).
TypedArray<Ref<LocationDialogueStep>> InnkeeperConversation::_answer_payment(bool answer) {
    state->pending_confirmation = false;
    if (!answer) {
        state->mode = InnkeeperConversationState::Mode::KEYWORD_INPUT;
        state->selected_rule_id = ""_s;
        _pending_rule = nullptr;
        TypedArray<Ref<LocationDialogueStep>> steps = _answer_steps(PAYMENT_DECLINE_LINES());
        steps.append_array(_closing_steps());
        return steps;
    }
    Ref<InnkeeperRuleData> rule = _pending_rule;
    Ref<InnkeeperRequest> request = _build_request(rule);
    request->confirmed = true;
    Ref<InnkeeperResult> result = InnkeeperService::apply_innkeeper_service(request, _character, _game_state);
    state->last_result = result;
    if (!result->success) {
        state->mode = InnkeeperConversationState::Mode::KEYWORD_INPUT;
        state->selected_rule_id = ""_s;
        _pending_rule = nullptr;
        TypedArray<String> lines = result->blocked_reason == InnkeeperService::NO_GOLD_REASON ? NO_GOLD_LINES() : DEFAULT_LINES();
        TypedArray<Ref<LocationDialogueStep>> steps = _answer_steps(lines);
        steps.append_array(_closing_steps());
        return steps;
    }
    state->mode = InnkeeperConversationState::Mode::OFFER_CONFIRM;
    state->pending_confirmation = true;
    TypedArray<Ref<LocationDialogueStep>> steps;
    Int extra = to_int(
        EXTRA_BLANKS_BEFORE_REPEAT_BY_INNKEEPER().get(_innkeeper != nullptr ? _innkeeper->id : ""_s, EXTRA_BLANKS_BEFORE_REPEAT_DEFAULT));
    for (Int i = 0, i_end = extra; i < i_end; ++i) {
        steps.append(LocationDialogueStep::blank());
    }
    steps.append_array(_answer_steps(array({_repeat_line()}), false));
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::ASK, LocationDialogueStep::ASK_YES_NO));
    return steps;
}

TypedArray<Ref<LocationDialogueStep>> InnkeeperConversation::_process_keyword(String keyword) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    // Die Wortergaenzung kann auch aus einer Verteilerregel kommen
    // (Abweichung Nr. 149). In der Referenzauflage ergaenzte `RAST` zu
    // `ULLAH`; seit Nr. 171 heisst das Wort OPEC und ergaenzt nichts.
    // Reihenfolge und Sonderfall (stehender Cursor, Z. 1120 der G64) stehen
    // in ServiceKeywordFallback.echo_step() -- eine Stelle fuer alle fuenf
    // Dienstleisterklassen (Nr. 214.8.2).
    steps.append(ServiceKeywordFallback::echo_step(_fallback_location_id(), _fallback_npc_id(), keyword, _own_echo(keyword), DEFAULT_ECHO));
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
    if (_innkeeper == nullptr) {
        steps.append_array(_speech_steps(DEFAULT_LINES()));
        steps.append_array(_closing_steps());
        return steps;
    }
    Ref<InnkeeperRuleData> rule = InnkeeperCatalog::get_rule_for_keyword(_innkeeper->id, keyword);
    if (rule != nullptr && rule->service_type == "food"_s) {
        steps.append_array(_offer_steps(rule));
        return steps;
    }
    if (rule != nullptr && rule->service_type == "dialog_only"_s) {
        steps.append_array(_inn_dialog_steps());
        return steps;
    }
    steps.append_array(_speech_steps(_flavor_lines(keyword)));
    steps.append_array(_closing_steps());
    return steps;
}

// Nr. 441: das `N` hinter `ESSE` druckt erst Z. 1040 -- der Wirt ohne Kueche
// springt dort nie hin (`twne`/`twnh` Z. 409 `IFH=5ANDN$="ESSE"`).
String InnkeeperConversation::_own_echo(String keyword) {
    if (keyword == FOOD_KEYWORD) {
        Ref<InnkeeperRuleData> rule =
            _innkeeper != nullptr ? InnkeeperCatalog::get_rule_for_keyword(_innkeeper->id, keyword) : Ref<InnkeeperRuleData>(nullptr);
        return rule != nullptr && rule->service_type == "food"_s ? "N"_s : ""_s;
    }
    return to_string(ECHOES().get(keyword, ""_s));
}

// Z. 1040-1042: Kopfzeile, Angebotstext, Mengenfrage -- danach Gate 1.
TypedArray<Ref<LocationDialogueStep>> InnkeeperConversation::_offer_steps(Ref<InnkeeperRuleData> rule) {
    state->selected_rule_id = rule->rule_id;
    _pending_rule = rule;
    state->mode = InnkeeperConversationState::Mode::OFFER_CONFIRM;
    state->pending_confirmation = true;
    TypedArray<Ref<LocationDialogueStep>> steps = _speech_steps(_offer_lines(), false);
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::ASK, LocationDialogueStep::ASK_YES_NO));
    return steps;
}

// Z. 1140-1142 / 1200-1210: reiner Dialog mit Seitenumbruechen, keine
// Zustandsaenderung, danach zurueck zum Schluesselwort-Prompt (GOTO400).
TypedArray<Ref<LocationDialogueStep>> InnkeeperConversation::_inn_dialog_steps() {
    Array pages = INN_DIALOG_PAGES_BY_INNKEEPER().get(_innkeeper->id, Array()).to<Array>();
    if (pages.is_empty()) {
        TypedArray<Ref<LocationDialogueStep>> fallback = _speech_steps(DEFAULT_LINES());
        fallback.append_array(_closing_steps());
        return fallback;
    }
    TypedArray<Ref<LocationDialogueStep>> steps;
    steps.append(LocationDialogueStep::blank());
    for (String header : _speaker_header_lines()) {
        steps.append(LocationDialogueStep::line(header, LocationDialogueStep::Role::HEADER));
    }
    for (Int index = 0, index_end = pages.size(); index < index_end; ++index) {
        if (index > 0) {
            steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::WAIT));
        }
        steps.append_array(_quoted_lines(pages[index].to<Array>(), index == 0, index == pages.size() - 1));
    }
    steps.append_array(_closing_steps());
    return steps;
}

Ref<InnkeeperRequest> InnkeeperConversation::_build_request(Ref<InnkeeperRuleData> rule) {
    Ref<InnkeeperRequest> request = make<InnkeeperRequest>();
    request->innkeeper_id = _innkeeper->id;
    request->city_id = _innkeeper->city_id;
    request->npc_id = _innkeeper->npc_id;
    request->innkeeper_rule_id = rule != nullptr ? rule->rule_id : ""_s;
    request->food = _character->food;
    request->gold = _character->gold;
    request->interaction_id = "%s:%s"_s % array({_innkeeper->city_id, _innkeeper->npc_id});
    return request;
}

// --- Originaltexte je Wirt (siehe docs/innkeeper_system_analysis.md) ---

Array InnkeeperConversation::_greeting_lines() {
    return GREETING_LINES_BY_INNKEEPER().get(_innkeeper->id, array({"DU SPRICHST"_s, "DEN GASTWIRT"_s, "AN."_s})).to<Array>();
}

// Z. 800 + 805/807: "DER " plus der Rollenname, den das `title`-Feld fuehrt.
TypedArray<String> InnkeeperConversation::_speaker_header_lines() {
    return array_of<String>({"DER %s"_s % _innkeeper->title.to_upper(), "SAGT:"_s});
}

Array InnkeeperConversation::_flavor_lines(String keyword) {
    if (keyword == "GOLD"_s) {
        // Z. 403/1016: `GOLD` beantwortet JEDE Rolle mit demselben Satz.
        return GenericNpcReplyCatalog::GOLD_LINES();
    } else if (keyword == "NAME"_s) {
        return NAME_LINES_BY_INNKEEPER().get(_innkeeper->id, array({NAME_INTRO_LINE, _innkeeper->display_name.to_upper()})).to<Array>();
    } else if (keyword == "BERU"_s) {
        return PROFESSION_LINES_BY_INNKEEPER().get(_innkeeper->id, DEFAULT_LINES()).to<Array>();
    } else if (keyword == "GESU"_s) {
        return HEALTH_LINES_BY_INNKEEPER().get(_innkeeper->id, DEFAULT_LINES()).to<Array>();
    }
    // Kein eigenes Wort -- erst den Verteiler fragen (Abweichung Nr. 149).
    TypedArray<String> from_rules = _fallback_lines(keyword);
    if (!from_rules.is_empty()) {
        return from_rules;
    }
    return DEFAULT_LINES();
}

Array InnkeeperConversation::_offer_lines() {
    return OFFER_LINES_BY_INNKEEPER().get(_innkeeper->id, Array()).to<Array>();
}

Array InnkeeperConversation::_decline_lines() {
    return DECLINE_LINES_BY_INNKEEPER().get(_innkeeper->id, array({"DANN LASS ES."_s})).to<Array>();
}

String InnkeeperConversation::_repeat_line() {
    return to_string(REPEAT_LINE_BY_INNKEEPER().get(_innkeeper->id, "NOCH EINS?"_s));
}

// Z. 880-885/897-898: Abschiedssatz, dann der gelbe Erzaehlertext.
TypedArray<Ref<LocationDialogueStep>> InnkeeperConversation::_farewell_steps() {
    is_active = false;
    state->mode = InnkeeperConversationState::Mode::CLOSED;
    state->completed = true;
    state->pending_confirmation = false;
    _pending_rule = nullptr;
    Array lines = _innkeeper != nullptr ? FAREWELL_LINES_BY_INNKEEPER().get(_innkeeper->id, array({"LEBE WOHL"_s})).to<Array>()
                                        : array({"LEBE WOHL"_s});
    TypedArray<Ref<LocationDialogueStep>> steps = _speech_steps(lines);
    steps.append(LocationDialogueStep::blank());
    for (String line : CLOSING_LINES()) {
        steps.append(LocationDialogueStep::line(line, LocationDialogueStep::Role::NARRATOR));
    }
    steps.append(LocationDialogueStep::blank());
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::END));
    return steps;
}

// GOSUB800: Leerzeile, gelbe Sprecherkopfzeile, dann die Rede in Hellgruen.
TypedArray<Ref<LocationDialogueStep>> InnkeeperConversation::_speech_steps(Array lines, bool closes_quote) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    steps.append(LocationDialogueStep::blank());
    for (String header : _speaker_header_lines()) {
        steps.append(LocationDialogueStep::line(header, LocationDialogueStep::Role::HEADER));
    }
    steps.append_array(_quoted_lines(lines, true, closes_quote));
    return steps;
}

// Antwort direkt nach einer J/N-Frage: eine Leerzeile, dann der Text ohne
// erneute Kopfzeile und ohne oeffnendes Anfuehrungszeichen (Z. 971/999).
TypedArray<Ref<LocationDialogueStep>> InnkeeperConversation::_answer_steps(Array lines, bool closes_quote) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    steps.append(LocationDialogueStep::blank());
    steps.append_array(_quoted_lines(lines, false, closes_quote));
    return steps;
}

// Setzt das oeffnende Anfuehrungszeichen und schliesst die letzte Zeile ab.
// Zeilen, die bereits mit einem Satzzeichen enden, bekommen keinen zweiten
// Punkt -- das Original schreibt ihn nur dort, wo `PRINT".%"` folgt.
TypedArray<Ref<LocationDialogueStep>> InnkeeperConversation::_quoted_lines(Array lines, bool opens_quote, bool closes_quote) {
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

// Nach jeder Antwort folgt eine Leerzeile und die naechste
// Schluesselwortabfrage (Z. 442/1043/1210 `GOTO400`).
TypedArray<Ref<LocationDialogueStep>> InnkeeperConversation::_closing_steps() {
    TypedArray<Ref<LocationDialogueStep>> steps;
    steps.append(LocationDialogueStep::blank());
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::PROMPT));
    return steps;
}

// --- Rueckfallweg in den Schluesselwortverteiler (Abweichung Nr. 149) ---
//
// Das Original hat pro NPC EINEN Verteiler (Z. 400-449); das
// Wirtgespraech ist darin nur ein Zweig. Diese Klasse ersetzt den
// Verteiler, weil `CityController` sie vor ihm abfaengt -- deshalb fragt
// sie ihn hier fuer jedes Wort, das sie selbst nicht kennt, bevor sie mit
// "DAZU KANN ICH DIR NICHTS SAGEN." antwortet.
//
// Belegfall: `twng` Z. 412 `IFN$="OPEC"GOTO1120` -- der einzige
// Verteilerzweig aller acht Stadttreiber OHNE `IFH=`-Bedingung. Er gilt
// damit auch fuer diese Rolle. Siehe ServiceKeywordFallback.
String InnkeeperConversation::_fallback_location_id() {
    return _innkeeper != nullptr ? _innkeeper->city_id : ""_s;
}

String InnkeeperConversation::_fallback_npc_id() {
    return _innkeeper != nullptr ? _innkeeper->npc_id : ""_s;
}

TypedArray<String> InnkeeperConversation::_fallback_lines(String keyword) {
    return ServiceKeywordFallback::lines_for(_fallback_location_id(), _fallback_npc_id(), keyword);
}

String InnkeeperConversation::_fallback_echo(String keyword) {
    return ServiceKeywordFallback::echo_for(_fallback_location_id(), _fallback_npc_id(), keyword);
}

static const ClassBinder<InnkeeperConversation> binder_InnkeeperConversation(
    "InnkeeperConversation", "res://scripts/innkeepers/innkeeper_conversation.gd", [](ClassInfo& c) {
        c.field("is_active", &InnkeeperConversation::is_active);
        c.field("input_buffer", &InnkeeperConversation::input_buffer);
        c.field("state", &InnkeeperConversation::state);
        c.field("_rng", &InnkeeperConversation::_rng);
        c.method("start", &InnkeeperConversation::start);
        c.method("handle_letter", &InnkeeperConversation::handle_letter);
        c.method("handle_enter", &InnkeeperConversation::handle_enter);
        c.method("can_say_farewell", &InnkeeperConversation::can_say_farewell);
        c.method("abort_farewell", &InnkeeperConversation::abort_farewell);
        c.method("abort", &InnkeeperConversation::abort);
    });

}  // namespace ddd
