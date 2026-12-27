#include "game/quests/npc_keyword_conversation.h"

#include "game/core/game_state.h"
#include "game/dialogue/city_insult_filter.h"
#include "game/dialogue/location_dialogue_step.h"
#include "game/items/inventory_service.h"
#include "game/magic/spell_learning_conversation.h"
#include "game/magic_orders/spell_teacher_data.h"
#include "game/merchant/merchant_conversation.h"
#include "game/quests/game_flag_state.h"
#include "game/quests/generic_npc_reply_catalog.h"
#include "game/quests/keyword_catalog.h"
#include "game/quests/keyword_interaction_request.h"
#include "game/quests/keyword_interaction_result.h"
#include "game/quests/keyword_interaction_service.h"
#include "game/quests/location_greeting_override_catalog.h"
#include "game/quests/npc_keyword_conversation_state.h"

namespace ddd {

NpcKeywordConversation::NpcKeywordConversation() {
    state = make<NpcKeywordConversationState>();
    rng = make<RandomNumberGenerator>();
    _keyword_service = make<KeywordInteractionService>();
}

void NpcKeywordConversation::_init(
    String npc_id, String location_id, String display_name, Ref<CharacterData> character, Ref<GameStateData> game_state,
    TypedArray<String> speaker_header, bool is_female, TypedArray<String> greeting_lines) {
    _npc_id = npc_id;
    _location_id = location_id;
    _display_name = display_name;
    _speaker_header = speaker_header;
    _greeting = greeting_lines;
    _is_female = is_female;
    _character = character;
    _game_state = game_state;
    _generic_replies = GenericNpcReplyCatalog::get_entry(location_id, npc_id);
    state->npc_id = npc_id;
    state->location_id = location_id;
}

// Z. 404/405: haengt den Handelszweig an diesen NPC. `merchant_id` steht in
// den Stadtdaten (data/cities/*.json), die Haendlerdaten in
// data/merchants/merchants.json. Ohne Aufruf verhaelt sich der NPC wie
// jeder andere -- `RUES`/`WAFF` fallen dann auf Z. 440 zurueck.
void NpcKeywordConversation::attach_merchant(Ref<MerchantData> merchant) {
    if (merchant == nullptr || _character == nullptr) {
        return;
    }
    merchant_conversation = make<MerchantConversation>(merchant, _character);
    // GOSUB800 nimmt die Kopfzeile aus den Stadtdaten (Z. 801-817), damit
    // der Handel dieselbe Sprecherzeile bekommt wie jede andere Antwort.
    merchant_conversation->speaker_header_lines = _speech_header_lines();
}

// Z. 405-412: haengt den Zauberlernzweig an diesen NPC. `spell_teacher_id`
// steht in den Ortsdaten (data/magic_orders/*.json), die Angebotsdaten in
// data/magic_orders/spell_offers.json. Ohne Aufruf verhaelt sich der NPC
// wie jeder andere -- sein Themenwort faellt dann auf Z. 440 zurueck.
void NpcKeywordConversation::attach_spell_teacher(Ref<SpellTeacherData> teacher) {
    if (teacher == nullptr || _character == nullptr || teacher->is_spell_master()) {
        return;
    }
    spell_conversation = make<SpellLearningConversation>(teacher, _character);
    spell_conversation->speaker_header_lines = _speech_header_lines();
}

// GOSUB800 + Z. 819: Rollenzeilen aus den Ortsdaten plus "SAGT:".
TypedArray<String> NpcKeywordConversation::_speech_header_lines() {
    TypedArray<String> header = _speaker_header.duplicate();
    if (!header.is_empty()) {
        header.append("SAGT:"_s);
    }
    return header;
}

TypedArray<Ref<LocationDialogueStep>> NpcKeywordConversation::start() {
    is_active = true;
    state->mode = NpcKeywordConversationState::Mode::KEYWORD_INPUT;
    state->interaction_locked = true;
    input_buffer = ""_s;
    TypedArray<Ref<LocationDialogueStep>> steps;
    for (String line : _greeting_lines()) {
        steps.append(LocationDialogueStep::line(line, LocationDialogueStep::Role::GREETING));
    }
    // Z. 297 `PRINT"AN.":IFPEEK(49352)GOTO1200`: hinter dem "AN." kann ein
    // Weltzustand das ganze Gespraech ersetzen -- in Mubrak nach dem
    // Koenigsverrat. Das steht VOR dem Wurf der Selbstvorstellung und vor
    // dem Verteiler, gilt also fuer jede Rolle.
    TypedArray<Ref<LocationDialogueStep>> override_steps = _greeting_override_steps();
    if (!override_steps.is_empty()) {
        steps.append_array(override_steps);
        return steps;
    }
    // Z. 298/299 `IFH=13ORRND(TI)<.5GOTO400` sonst `GOTO820`: mit 50 %
    // Wahrscheinlichkeit stellt sich der NPC ungefragt vor -- mit genau der
    // Antwort, die sonst auf `NAME` folgt. H=13 tut das nie.
    if (GenericNpcReplyCatalog::introduces_itself(_generic_replies) && rng->randf() < self_introduction_chance) {
        TypedArray<String> introduction = _generic_lines("NAME"_s);
        if (!introduction.is_empty()) {
            steps.append_array(_line_steps(introduction, _no_breaks(), true));
        }
    }
    // Z. 297 -> 400 -> 900 `GOSUB999` (= `SYS5681:SYS5681`): zwischen der
    // Anrede und "DEIN BEGEHR?" steht eine Leerzeile, genauso wie hinter
    // jeder Antwort (Z. 839 nimmt denselben Weg). Am Original in VICE
    // gemessen, siehe docs/city_dialogue_greeting_blank_line_analysis.md.
    steps.append(LocationDialogueStep::blank());
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::PROMPT));
    state->speech_block_open = false;
    return steps;
}

// Z. 297 -> 1200: die ortsweite Antwort auf einen eingetretenen
// Weltzustand. `GOTO897` heisst: Erzaehlertext, keine Abschiedsfloskel,
// Gespraech zu -- der Verteiler wird gar nicht erst erreicht.
TypedArray<Ref<LocationDialogueStep>> NpcKeywordConversation::_greeting_override_steps() {
    TypedArray<Ref<LocationDialogueStep>> steps;
    Dictionary override = LocationGreetingOverrideCatalog::get_override(_location_id, _flag_state());
    if (override.is_empty()) {
        return steps;
    }
    steps.append_array([&] {
        const TypedArray<String> part1 = LocationGreetingOverrideCatalog::messages_of(override);
        const TypedArray<Int> part2 = LocationGreetingOverrideCatalog::page_breaks_of(override);
        return _line_steps(part1, part2, true);
    }());
    if (truthy(override.get("ends_conversation"_s, true))) {
        is_active = false;
        state->mode = NpcKeywordConversationState::Mode::CLOSED;
        state->completed = true;
        steps.append_array(_closing_narration_steps());
    }
    return steps;
}

// Z. 280-297: das Original nennt beim Ansprechen die **Rolle**, nie den
// Namen -- "DU SPRICHST / EINEN ÄLTEREN / MANN AN.", nicht "ZACHARION AN.".
// Den Namen erfaehrt der Spieler erst ueber das Schluesselwort `NAME`
// (Z. 820-836). Die Umbrueche sitzen dort, wo die Originalzeile mit `{13}`
// endet statt mit `;` -- deshalb stehen sie als fertige Zeilen in den
// Stadtdaten (`greeting_lines`) und werden hier nicht zusammengesetzt.
//
// Rueckfall auf den Anzeigenamen fuer NPCs, die noch keine `greeting_lines`
// in ihren Ortsdaten haben (siehe docs/port_vs_original_deviations.md
// Nr. 52.2) -- dieselbe Ausgabe wie vor dem 2026-08-13.
TypedArray<String> NpcKeywordConversation::_greeting_lines() {
    if (!_greeting.is_empty()) {
        return _greeting;
    }
    return array_of<String>({"DU SPRICHST"_s, "%s AN."_s % _display_name.to_upper()});
}

TypedArray<Ref<LocationDialogueStep>> NpcKeywordConversation::handle_letter(String letter) {
    TypedArray<Ref<LocationDialogueStep>> empty;
    if (!is_active || state->mode != NpcKeywordConversationState::Mode::KEYWORD_INPUT) {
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

TypedArray<Ref<LocationDialogueStep>> NpcKeywordConversation::handle_digit(String digit) {
    TypedArray<Ref<LocationDialogueStep>> empty;
    if (!is_active) {
        return empty;
    }
    // Z. 1134/1136: die Stueckzahl nimmt genauso viele Ziffern an wie die
    // Regel nennt (zwei beim Fackelkauf) und kennt weder Abbruchzeichen
    // noch Zeitschranke.
    if (state->mode == NpcKeywordConversationState::Mode::QUANTITY_INPUT) {
        state->quantity_digit_buffer += digit;
        if (state->quantity_digit_buffer.length() < state->quantity_digits) {
            return empty;
        }
        Int quantity = to_int(state->quantity_digit_buffer);
        state->quantity_digit_buffer = ""_s;
        return _submit_quantity(quantity);
    }
    if (state->mode != NpcKeywordConversationState::Mode::QUIZ_DIGIT_INPUT) {
        return empty;
    }
    state->quiz_digit_buffer += digit;
    if (state->quiz_digit_buffer.length() < 2) {
        // Z. 1153 `IFK=1THENJ=J*10:GOTO1150`: der Cursor rueckt hinter die
        // erste Ziffer.
        return array_of<Ref<LocationDialogueStep>>({LocationDialogueStep::ask_inline(DIGIT_KEYS)});
    }
    Int answer = to_int(state->quiz_digit_buffer);
    state->quiz_digit_buffer = ""_s;
    return _submit_quiz_answer(answer);
}

// Z. 1137: die fertige Zahl geht zurueck in den Dienst. `00` hat dort einen
// eigenen Ausgang ("OH.") ohne Bezahlfrage.
TypedArray<Ref<LocationDialogueStep>> NpcKeywordConversation::_submit_quantity(Int quantity) {
    state->quantity = quantity;
    state->quantity_supplied = true;
    Ref<RefCounted> request = _build_request(state->pending_keyword);
    set_prop(request, "gates_confirmed"_s, true);
    Ref<KeywordInteractionResult> result = cast<KeywordInteractionResult>(_keyword_service->interact(request));
    state->last_result = result;
    return _route_confirmation_or_finish(result);
}

void NpcKeywordConversation::handle_backspace() {
    if (!is_active || state->mode != NpcKeywordConversationState::Mode::KEYWORD_INPUT) {
        return;
    }
    if (input_buffer.length() > 0) {
        input_buffer = input_buffer.substr(0, input_buffer.length() - 1);
    }
}

TypedArray<Ref<LocationDialogueStep>> NpcKeywordConversation::handle_enter() {
    TypedArray<Ref<LocationDialogueStep>> steps;
    if (!is_active || state->mode != NpcKeywordConversationState::Mode::KEYWORD_INPUT) {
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
bool NpcKeywordConversation::can_say_farewell() {
    return is_active && state->mode == NpcKeywordConversationState::Mode::KEYWORD_INPUT && input_buffer.is_empty();
}

// Z. 910 und Z. 400 zusammen: der Abbruchwurf nach einem Leer-RETURN.
//
// Z. 910 hat `WIED` schon gedruckt (`PRINTN$;`), Z. 400 haengt sein
// Leerzeichen an, und die Wortergaenzung `ERSEHEN.` aus Z. 420 wird
// uebersprungen -- auf dem Schirm bleibt `WIED ` stehen. Deshalb steht hier
// der Schluesselwortname VOR den Schritten aus abort(), anders als beim
// Buchstabenpfad, wo der Renderer die vier Buchstaben schon gedruckt hat
// (Abweichung Nr. 214.8.5).
TypedArray<Ref<LocationDialogueStep>> NpcKeywordConversation::abort_farewell() {
    TypedArray<Ref<LocationDialogueStep>> steps;
    if (!can_say_farewell()) {
        return steps;
    }
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::APPEND, FAREWELL_KEYWORD));
    steps.append_array(abort());
    return steps;
}

// Z. 400 `IFRND(TI)<.05THENPRINT" {13}":GOTO880`: der 5 %-Abbruch verwirft
// das eingegebene Wort und springt DIREKT auf Z. 880. Die Wortergaenzung
// "ERSEHEN." steht in Z. 420 und wird dabei uebersprungen -- gedruckt wird
// nur das Leerzeichen, das den Cursorblock ueberschreibt. Deshalb NICHT
// ueber _process_keyword("WIED") gehen; die acht Dienstleisterklassen
// machen es seit jeher richtig (`abort()` dort: Leerzeichen + Abschied).
TypedArray<Ref<LocationDialogueStep>> NpcKeywordConversation::abort() {
    TypedArray<Ref<LocationDialogueStep>> steps;
    if (!is_active) {
        return steps;
    }
    is_active = false;
    state->mode = NpcKeywordConversationState::Mode::CLOSED;
    state->completed = true;
    state->speech_block_open = false;
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::APPEND, " "_s));
    steps.append_array(_farewell_reply_steps());
    return steps;
}

TypedArray<Ref<LocationDialogueStep>> NpcKeywordConversation::handle_yes_no(bool answer) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    Int mode = state->mode;
    if (mode != NpcKeywordConversationState::Mode::COST_CONFIRM && mode != NpcKeywordConversationState::Mode::QUIZ_CONFIRM
        && mode != NpcKeywordConversationState::Mode::PRE_CONFIRM) {
        return steps;
    }
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::APPEND, answer ? "J"_s : "N"_s));
    switch (mode) {
        case NpcKeywordConversationState::Mode::COST_CONFIRM: {
            steps.append_array(_handle_cost_confirm(answer));
            break;
        }
        case NpcKeywordConversationState::Mode::QUIZ_CONFIRM: {
            steps.append_array(_handle_quiz_confirm(answer));
            break;
        }
        default: {
            steps.append_array(_handle_pre_confirm(answer));
            break;
        }
    }
    return steps;
}

TypedArray<Ref<LocationDialogueStep>> NpcKeywordConversation::_process_keyword(String keyword) {
    // Jede Sprungzeile hinter Z. 400 beginnt mit `GOSUB800` (Z. 440 unbekanntes
    // Wort, Z. 449 Beleidigung, Z. 880 Abschied, Z. 1000ff die Ortsworte) --
    // ein getipptes Schluesselwort oeffnet also immer einen frischen Block.
    state->speech_block_open = false;
    // Z. 415/449: der Beleidigungsfilter des gemeinsamen Rahmens gilt
    // fuer jeden NPC. Z. 449 beginnt mit einem Leerzeichen statt einer
    // Wortergaenzung.
    if (CityInsultFilter::is_insult(keyword)) {
        TypedArray<Ref<LocationDialogueStep>> insult_steps;
        insult_steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::APPEND, " "_s));
        insult_steps.append_array(_reply_steps(_string_array(CityInsultFilter::LINES()), _no_breaks()));
        return insult_steps;
    }
    if (keyword == FAREWELL_KEYWORD) {
        is_active = false;
        state->mode = NpcKeywordConversationState::Mode::CLOSED;
        state->completed = true;
        // Z. 420: `PRINT"ERSEHEN."` -- aus WIED wird WIEDERSEHEN.
        TypedArray<Ref<LocationDialogueStep>> farewell_steps;
        farewell_steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::APPEND, FAREWELL_ECHO));
        farewell_steps.append_array(_farewell_reply_steps());
        return farewell_steps;
    }
    // Z. 403/413/414/421: die vier generischen Woerter stehen wortgleich in
    // allen acht Treibern und liegen VOR wie NACH den rollenspezifischen
    // Sprungzeilen -- kein Ortswort teilt sich eines von ihnen, die
    // Reihenfolge ist deshalb frei.
    TypedArray<Ref<LocationDialogueStep>> generic_steps = _generic_reply_steps(keyword);
    if (!generic_steps.is_empty()) {
        return generic_steps;
    }
    // Z. 404 `IFH=2ANDN$="RUES"GOTO2000` / Z. 405 `IFH=3ANDN$="WAFF"GOTO2040`:
    // der Handelszweig ist ein Zweig DIESES Verteilers, kein eigenes
    // Gespraech -- deshalb behaelt der NPC daneben seine Questwoerter
    // (`MAGI`/`HELD` in Madraskan, `ELBE`/`THYR` in Gaht, `BLAS` in Mubrak).
    TypedArray<Ref<LocationDialogueStep>> trade_steps = _merchant_trade_steps(keyword);
    if (!trade_steps.is_empty()) {
        return trade_steps;
    }
    // Z. 405-412 `IFH=2ANDN$="LICH"GOTO2000`: dasselbe fuer den
    // Zauberlernzweig der beiden Magierorden.
    TypedArray<Ref<LocationDialogueStep>> learning_steps = _spell_learning_steps(keyword);
    if (!learning_steps.is_empty()) {
        return learning_steps;
    }
    // Jedes neue Schluesselwort beginnt ohne Stueckzahl -- sonst schleppte
    // ein zweiter Fackelkauf die Zahl des ersten mit.
    state->quantity = 0;
    state->quantity_supplied = false;
    state->quantity_digit_buffer = ""_s;
    Ref<RefCounted> request = _build_request(keyword);
    Ref<KeywordInteractionResult> result = cast<KeywordInteractionResult>(_keyword_service->interact(request));
    state->last_result = result;
    state->pending_keyword = keyword;
    // Z. 3030/1172/...: die Sprungzeile beginnt mit der Wortergaenzung, die
    // das getippte Vierbuchstabenwort sichtbar vervollstaendigt (TAFE ->
    // TAFEL, SCHI -> SCHIFF). Ohne Ergaenzung druckt Z. 440 ein Leerzeichen.
    TypedArray<Ref<LocationDialogueStep>> steps;
    String echo = !result->echo.is_empty() ? result->echo : " "_s;
    if (result->echo_keeps_cursor) {
        // Z. 1120 der G64 (`PRINT"{11}{13}"`): weder Ergaenzung noch
        // Leerzeichen -- der Eingabecursor bleibt stehen (Nr. 214.8.2).
        steps.append(LocationDialogueStep::cursor_keeping_append());
    } else if (result->echo_backspaces > 0) {
        steps.append(LocationDialogueStep::correcting_append(echo, result->echo_backspaces));
    } else {
        steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::APPEND, echo));
    }
    steps.append_array(_route_confirmation_or_finish(result));
    return steps;
}

// Z. 404/405 -> Z. 2000/2040. Leeres Ergebnis heisst "kein Handelswort"
// (oder gar kein Haendler) -- dann laeuft die regulaere Regelsuche weiter.
TypedArray<Ref<LocationDialogueStep>> NpcKeywordConversation::_merchant_trade_steps(String keyword) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    if (merchant_conversation == nullptr || keyword != merchant_conversation->merchant_keyword()) {
        return steps;
    }
    state->mode = NpcKeywordConversationState::Mode::MERCHANT_TRADE;
    // Z. 980 ruft GOSUB800 -- der Block ist danach offen, die Warenliste und
    // die Preisfrage bekommen keine zweite Kopfzeile.
    state->speech_block_open = true;
    return merchant_conversation->begin_trade();
}

// Z. 405-412 -> Z. 2000ff. Leeres Ergebnis heisst "kein Themenwort" (oder
// gar kein Lehrer) -- dann laeuft die regulaere Regelsuche weiter.
TypedArray<Ref<LocationDialogueStep>> NpcKeywordConversation::_spell_learning_steps(String keyword) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    if (spell_conversation == nullptr || keyword != spell_conversation->selection_keyword()) {
        return steps;
    }
    TypedArray<Ref<LocationDialogueStep>> learning_steps = spell_conversation->begin_learning();
    if (learning_steps.is_empty()) {
        return steps;
    }
    // Z. 2000 ruft GOSUB800 -- der Block ist danach offen.
    state->speech_block_open = true;
    if (spell_conversation->state == SpellLearningConversation::State::FINISHED) {
        state->speech_block_open = false;
    } else {
        state->mode = NpcKeywordConversationState::Mode::SPELL_LEARNING;
    }
    return learning_steps;
}

// Die J/N-Antwort des Zauberlernzweigs (Interessefrage und Preisfrage).
TypedArray<Ref<LocationDialogueStep>> NpcKeywordConversation::handle_spell_learning_yes_no(bool answer) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    if (spell_conversation == nullptr || state->mode != NpcKeywordConversationState::Mode::SPELL_LEARNING) {
        return steps;
    }
    steps = spell_conversation->handle_yes_no(answer);
    if (spell_conversation->state == SpellLearningConversation::State::FINISHED) {
        // GOTO400: zurueck in die Schluesselwortabfrage, der Block ist zu.
        state->mode = NpcKeywordConversationState::Mode::KEYWORD_INPUT;
        state->speech_block_open = false;
        input_buffer = ""_s;
    }
    return steps;
}

// Die drei Eingaben des Handelszweigs. Sie laufen ueber diese Klasse, damit
// der Rueckweg (GOTO400) den Verteiler wieder freigibt, ohne dass der
// Stadtcontroller zwei Zustaende gleichzeitig fuehren muss.
TypedArray<Ref<LocationDialogueStep>> NpcKeywordConversation::handle_merchant_buy_or_sell(bool is_buy) {
    return _merchant_result(lambda(this, [=, this]() mutable -> Variant { return merchant_conversation->handle_buy_or_sell(is_buy); }));
}

TypedArray<Ref<LocationDialogueStep>> NpcKeywordConversation::handle_merchant_item_letter(String letter) {
    return _merchant_result(lambda(this, [=, this]() mutable -> Variant { return merchant_conversation->handle_item_letter(letter); }));
}

TypedArray<Ref<LocationDialogueStep>> NpcKeywordConversation::handle_merchant_yes_no(bool answer) {
    return _merchant_result(lambda(this, [=, this]() mutable -> Variant { return merchant_conversation->handle_yes_no(answer); }));
}

TypedArray<Ref<LocationDialogueStep>> NpcKeywordConversation::_merchant_result(Callable action) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    if (merchant_conversation == nullptr || state->mode != NpcKeywordConversationState::Mode::MERCHANT_TRADE) {
        return steps;
    }
    steps = action.call().to<TypedArray<Ref<LocationDialogueStep>>>();
    if (merchant_conversation->state == MerchantConversation::State::FINISHED) {
        // GOTO400: zurueck in die Schluesselwortabfrage, der Redeblock ist zu.
        state->mode = NpcKeywordConversationState::Mode::KEYWORD_INPUT;
        state->speech_block_open = false;
        input_buffer = ""_s;
    }
    return steps;
}

// Z. 403/413/414/421 -> Z. 1016/820/860/840. Leeres Ergebnis heisst "kein
// generisches Wort" -- dann laeuft die regulaere Regelsuche weiter.
TypedArray<Ref<LocationDialogueStep>> NpcKeywordConversation::_generic_reply_steps(String keyword) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    if (!GenericNpcReplyCatalog::KEYWORDS().has(keyword)) {
        return steps;
    }
    TypedArray<String> lines = _generic_lines(keyword);
    if (lines.is_empty()) {
        return steps;
    }
    // Z. 413 `PRINT"?"` / Z. 414+860 `PRINT"F?"` / Z. 421 `PRINT"NDHEIT?"`:
    // das getippte Wort wird sichtbar vervollstaendigt. GOLD hat statt einer
    // Ergaenzung nur das Leerzeichen aus Z. 1016.
    String echo = to_string(GenericNpcReplyCatalog::ECHOES().get(keyword, GenericNpcReplyCatalog::GOLD_ECHO));
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::APPEND, echo));
    steps.append_array(_reply_steps(lines, _no_breaks()));
    return steps;
}

TypedArray<String> NpcKeywordConversation::_generic_lines(String keyword) {
    return GenericNpcReplyCatalog::keyword_lines(_generic_replies, keyword, _flag_state());
}

// Z. 880-896: die rollenabhaengige Abschiedsfloskel VOR dem Erzaehlertext.
// Sie haengt am `GOTO880`-Pfad -- also an `WIED`, an der leeren Eingabe
// (Z. 910) und am 5 %-Abbruch (Z. 400). Wer stattdessen auf `GOTO897`
// springt (abgelehntes Gate, falsche Quizantwort, Z. 1222 nach dem
// Reittierkauf), bekommt sie nicht.
TypedArray<Ref<LocationDialogueStep>> NpcKeywordConversation::_farewell_reply_steps() {
    TypedArray<String> lines = GenericNpcReplyCatalog::farewell_lines(_generic_replies, _flag_state());
    if (lines.is_empty()) {
        return _closing_narration_steps();
    }
    TypedArray<Ref<LocationDialogueStep>> steps = _line_steps(lines, _no_breaks(), true);
    steps.append_array(_closing_narration_steps());
    return steps;
}

Ref<GameFlagState> NpcKeywordConversation::_flag_state() {
    return _game_state != nullptr ? _game_state->game_flag_state : Ref<GameFlagState>(nullptr);
}

// Gemeinsame Auswertung eines KeywordInteractionResult, sowohl direkt nach
// _process_keyword als auch nach dem letzten confirm_gates-Schritt (siehe
// _handle_pre_confirm). Reihenfolge spiegelt KeywordInteractionService.interact():
// confirm_gates -> quiz -> cost -> direkter Erfolg/Ablehnung.
TypedArray<Ref<LocationDialogueStep>> NpcKeywordConversation::_route_confirmation_or_finish(Ref<KeywordInteractionResult> result) {
    if (result->needs_confirmation) {
        if (!result->confirm_gates.is_empty()) {
            state->mode = NpcKeywordConversationState::Mode::PRE_CONFIRM;
            state->confirm_gate_queue = result->confirm_gates;
            state->confirm_gate_index = 0;
        } else if (!result->quantity_prompt.is_empty()) {
            // Z. 1133: keine J/N-Frage, sondern eine Zifferneingabe --
            // deshalb ein ASK-Schritt mit Ziffern statt LocationDialogueStep.ASK_YES_NO.
            state->mode = NpcKeywordConversationState::Mode::QUANTITY_INPUT;
            state->quantity_digits = to_int(result->quantity_prompt.get("digits"_s, 2));
            state->quantity_digit_buffer = ""_s;
            state->quantity_placeholder = to_string(result->quantity_prompt.get("placeholder"_s, ""_s));
            TypedArray<Ref<LocationDialogueStep>> quantity_steps = _line_steps(
                result->messages, result->message_page_breaks, false, Dictionary(), result->message_delays,
                result->message_page_break_blank_lines);
            Ref<LocationDialogueStep> ask_step = LocationDialogueStep::make(LocationDialogueStep::Kind::ASK, DIGIT_KEYS);
            // Nr. 253: wo die Regel eine Schablone nennt, tritt sie an die
            // Stelle des Eingabecursors (Z. 1133 druckt kein `{C7}`).
            ask_step->digit_placeholder = state->quantity_placeholder;
            quantity_steps.append(ask_step);
            return quantity_steps;
        } else if (!result->quiz.is_empty()) {
            state->mode = NpcKeywordConversationState::Mode::QUIZ_CONFIRM;
            state->quiz_questions = result->quiz.get("questions"_s, Array()).to<Array>();
        } else {
            state->mode = NpcKeywordConversationState::Mode::COST_CONFIRM;
        }
        return _asking_steps(
            result->messages, result->message_page_breaks, result->message_page_break_blank_lines, result->message_tail_colours);
    }
    state->mode = NpcKeywordConversationState::Mode::KEYWORD_INPUT;
    state->pending_keyword = ""_s;
    _emit_character_updated_if_success(result);
    return _finish_steps(result);
}

// Originalmuster mehrerer aufeinanderfolgender J/N-Gates vor einer Kosten-
// bestaetigung (siehe ddd.twnf.prg Z. 1147-1153, Waffenschmied Gaht,
// Keyword THYR: "bist du wuerdig?" -> "willst du kaufen?" -> GOSUB9000
// "willst du bezahlen?"). Jedes Gate lehnt bei "N" sofort ab (eigene
// decline_messages, kein Zustandswechsel); erst nach "J" auf dem letzten
// Gate wird der Service mit gates_confirmed=true erneut aufgerufen, damit
// ein eventuell folgendes quiz/cost-Gate regulaer weiterlaeuft.
TypedArray<Ref<LocationDialogueStep>> NpcKeywordConversation::_handle_pre_confirm(bool answer) {
    Dictionary gate = state->confirm_gate_queue[state->confirm_gate_index].to<Dictionary>();
    if (!answer) {
        state->pending_keyword = ""_s;
        TypedArray<String> decline = _string_array(gate.get("decline_messages"_s, Array()));
        TypedArray<Int> decline_breaks = _breaks(gate, "decline_messages"_s);
        // Drei Bloecke schicken den Spieler beim "N" weg statt zurueck zum
        // Prompt: ihr Nein-Zweig endet auf GOTO897 (Abschiedsfloskel) statt
        // auf GOTO400. Belegt in `twnj` Z. 1004 (Stadttor), Z. 1055
        // (Koerper) und Z. 1101 (Peep-Show-Tuersteher). Wie beim falsch
        // beantworteten Quiz darf hier KEIN Schluesselwort-Prompt mehr
        // folgen -- er waere ein Wartepunkt, hinter dem die Narration
        // liegen bliebe.
        if (truthy(gate.get("decline_ends_conversation"_s, false))) {
            is_active = false;
            state->mode = NpcKeywordConversationState::Mode::CLOSED;
            state->completed = true;
            TypedArray<Ref<LocationDialogueStep>> closing = _line_steps(decline, decline_breaks, true);
            closing.append_array(_closing_narration_steps());
            return closing;
        }
        state->mode = NpcKeywordConversationState::Mode::KEYWORD_INPUT;
        return _reply_steps(decline, decline_breaks);
    }
    state->confirm_gate_index += 1;
    if (state->confirm_gate_index < state->confirm_gate_queue.size()) {
        Dictionary next_gate = state->confirm_gate_queue[state->confirm_gate_index].to<Dictionary>();
        TypedArray<Ref<LocationDialogueStep>> asking = _blank_steps(to_int(next_gate.get("prompt_messages_leading_blank_lines"_s, 0)));
        asking.append_array([&] {
            const TypedArray<String> part1 = _string_array(next_gate.get("prompt_messages"_s, Array()));
            const TypedArray<Int> part2 = _breaks(next_gate, "prompt_messages"_s);
            return _asking_steps(part1, part2);
        }());
        return asking;
    }
    Ref<RefCounted> request = _build_request(state->pending_keyword);
    set_prop(request, "gates_confirmed"_s, true);
    Ref<KeywordInteractionResult> result = cast<KeywordInteractionResult>(_keyword_service->interact(request));
    state->last_result = result;
    return _route_confirmation_or_finish(result);
}

// Der Erfolgspfad von Z. 9000 hat eine Leerzeile mehr als die beiden
// Fehlschlaege. Z. 9001 kehrt ueber `GOSUB970` -> `GOTO999`
// (`SYS5681:SYS5681`) zurueck, und JEDE aufrufende Zeile setzt danach noch
// ein einzelnes `SYS5681` davor, bevor der Erfolgstext kommt:
//
//     twnf 1153  Z=1E3:GOSUB9000:SYS5681:PRINT"ER SEI DEIN!"
//     twne 1175  Z=1E3:GOSUB9000:SYS5681
//     twni 1139  ...:SYS5681:PRINT"{99}BITTE SEHR!%"
//     twni 1146  GOSUB9000:SYS5681:POKE49355,1:PRINT"{99}HIER, NIMM.%"
//     twni 1193  Z=500:GOSUB9000:SYS5681:PRINT"{99}ALSO GUT, DAS"
//     twnj 1134  GOSUB9000:SYS5681:PRINT"{99}BITTE SEHR.%"
//     twnj 1171  GOSUB9000:SYS5681:PRINT"{99}BITTE SEHR.%"
//
// Z. 9002 ("NA, DANN NICHT.") und Z. 9003 ("DU HAST NICHT GENUG GOLD!")
// drucken dagegen sofort -- sie stehen NOCH IN der Unterroutine, hinter
// ihnen kommt kein zweites `SYS5681`. Dasselbe Muster bildet
// `CityGateConversation._continuation_lines(..., leading_blank, ...)` fuer
// den Stadtzoll (Z. 1009) ab.
TypedArray<Ref<LocationDialogueStep>> NpcKeywordConversation::_handle_cost_confirm(bool answer) {
    state->mode = NpcKeywordConversationState::Mode::KEYWORD_INPUT;
    if (!answer) {
        TypedArray<String> decline = state->last_result != nullptr ? state->last_result->cost_decline_messages : TypedArray<String>();
        state->pending_keyword = ""_s;
        // `twnj` Z. 1126: die Absage des Bettlers ("GEIZHALS") endet auf
        // `GOTO897`, also in der Abschiedszeile -- nicht auf `GOTO400`.
        // Dieselbe Unterscheidung wie bei den confirm_gates, siehe
        // _handle_pre_confirm().
        if (state->last_result != nullptr && state->last_result->cost_decline_ends_conversation) {
            is_active = false;
            state->mode = NpcKeywordConversationState::Mode::CLOSED;
            state->completed = true;
            TypedArray<Ref<LocationDialogueStep>> closing = _line_steps(decline, _no_breaks(), true);
            closing.append_array(_closing_narration_steps());
            return closing;
        }
        return _reply_steps(decline, _no_breaks());
    }
    Ref<RefCounted> request = _build_request(state->pending_keyword);
    set_prop(request, "confirmed"_s, true);
    set_prop(request, "gates_confirmed"_s, true);
    state->pending_keyword = ""_s;
    Ref<KeywordInteractionResult> result = cast<KeywordInteractionResult>(_keyword_service->interact(request));
    state->last_result = result;
    _emit_character_updated_if_success(result);
    TypedArray<Ref<LocationDialogueStep>> steps;
    if (result->success) {
        steps.append(LocationDialogueStep::blank());
    }
    steps.append_array(_finish_steps(result));
    return steps;
}

// Gemeinsamer Ausgang aller nicht-interaktiven Ergebnisse. Regel ohne
// `ends_conversation`: Antwort, Leerzeile, neuer Schluesselwort-Prompt
// (GOTO400). Regel mit: Z. 1222 springt nach `GOTO897` in die
// Abschiedszeile, das Gespraech ist vorbei. Wie beim falsch beantworteten
// Quiz darf danach KEIN Prompt mehr folgen -- er waere ein Wartepunkt,
// hinter dem die Narration liegen bliebe.
TypedArray<Ref<LocationDialogueStep>> NpcKeywordConversation::_finish_steps(Ref<KeywordInteractionResult> result) {
    _record_player_move(result);
    TypedArray<Ref<LocationDialogueStep>> steps = _blank_steps(result->message_leading_blank_lines);
    if (!result->ends_conversation) {
        steps.append_array(_reply_steps(
            result->messages, result->message_page_breaks, result->message_emphasis, result->message_page_break_blank_lines,
            result->message_tail_colours));
        return steps;
    }
    is_active = false;
    state->mode = NpcKeywordConversationState::Mode::CLOSED;
    state->completed = true;
    steps.append_array(_line_steps(
        result->messages, result->message_page_breaks, true, Dictionary(), Dictionary(), result->message_page_break_blank_lines,
        result->message_tail_colours));
    steps.append_array(_closing_narration_steps());
    return steps;
}

TypedArray<Ref<LocationDialogueStep>> NpcKeywordConversation::_blank_steps(Int count) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    for (Int _i = 0, i_end = count; _i < i_end; ++_i) {
        steps.append(LocationDialogueStep::blank());
    }
    return steps;
}

// Z. 1222 `X=29:Y=36`: nur der Erfolgspfad versetzt den Spieler; eine
// abgesagte oder blockierte Regel darf ihn nicht bewegen.
void NpcKeywordConversation::_record_player_move(Ref<KeywordInteractionResult> result) {
    if (!result->success || !result->has_player_position) {
        return;
    }
    state->pending_player_position = result->player_position;
    state->has_pending_player_position = true;
}

TypedArray<Ref<LocationDialogueStep>> NpcKeywordConversation::_handle_quiz_confirm(bool answer) {
    if (!answer) {
        state->mode = NpcKeywordConversationState::Mode::KEYWORD_INPUT;
        TypedArray<String> decline = state->last_result != nullptr ? state->last_result->quiz_decline_messages : TypedArray<String>();
        state->pending_keyword = ""_s;
        return _reply_steps(decline, _no_breaks());
    }
    state->quiz_index = 0;
    state->mode = NpcKeywordConversationState::Mode::QUIZ_DIGIT_INPUT;
    Dictionary quiz = state->last_result->quiz;
    TypedArray<Ref<LocationDialogueStep>> steps = [&] {
        const TypedArray<String> part1 = _string_array(quiz.get("intro_lead_in_messages"_s, Array()));
        const TypedArray<Int> part2 = _breaks(quiz, "intro_lead_in_messages"_s);
        const Dictionary part6 = _blank_lines(quiz, "intro_lead_in_messages"_s);
        return _line_steps(part1, part2, false, Dictionary(), Dictionary(), part6);
    }();
    steps.append_array(_current_quiz_prompt());
    return steps;
}

// Z. 1146: die Gegnerfrage steht auf einer eigenen Zeile, dahinter wartet
// die zweistellige Zifferneingabe.
//
// **Davor steht der Vorspann -- bei JEDER der drei Fragen** (Abweichung
// Nr. 214.4):
//
//   1140 …:PRINT"KÄMPFER BIST.{13}":GOSUB960:FORI=0TO2:SYS5681:SYS5681
//   1142 PRINT"{99}WIEVIELE ERFAH-{13}":SYS5681:PRINT"RUNGSPUNKTE GIBT{13}
//   1144 SYS5681:PRINT"ES FÜR DAS{13}":SYS5681:PRINT"TÖTEN EINES{13}":SYS5681
//   1146 PRINTMID$("TROLLS{92}BALROGSDRACHEN",I*7+1,7)"? {05}";
//   1160 IFJ=12+6*ITHENNEXT:GOTO1170
//
// Das `FOR` steht am ENDE von Z. 1140, die Zeilen 1142/1144 also INNERHALB
// der Schleife -- und `NEXT` springt hinter das `FOR` zurueck. Der Port gab
// den Vorspann bis 2026-09-02 genau einmal aus; Frage 2 und 3 standen als
// nackte Zeilen "BALROGS?" und "DRACHEN?" da.
//
// Abweichung Nr. 327, am Original gemessen: die beiden `SYS5681` hinter dem
// `FOR` ergeben EINE Leerzeile hinter der Antwortzeile ("TROLLS? 12").
// Vor der ersten Frage kommt eine zweite dazu, weil `GOSUB960` selbst auf
// `SYS5681` endet -- zusammen mit der geleerten Wartemarke drei leere
// Zeilen. Das `SYS5681` am Ende von Z. 1144 ist nur der Zeilenwechsel zur
// Frage, KEINE Leerzeile ("TÖTEN EINES" / "TROLLS?" direkt untereinander).
TypedArray<Ref<LocationDialogueStep>> NpcKeywordConversation::_current_quiz_prompt() {
    TypedArray<Ref<LocationDialogueStep>> steps;
    if (state->quiz_index >= state->quiz_questions.size()) {
        return steps;
    }
    Dictionary quiz = state->last_result != nullptr ? state->last_result->quiz : Dictionary();
    TypedArray<String> lead_in = _string_array(quiz.get("question_lead_in_messages"_s, Array()));
    if (!lead_in.is_empty()) {
        if (state->quiz_index == 0) {
            steps.append(LocationDialogueStep::blank());
        }
        steps.append(LocationDialogueStep::blank());
        for (String line : lead_in) {
            steps.append(LocationDialogueStep::line(line, LocationDialogueStep::Role::SPEECH));
        }
    }
    Dictionary question = state->quiz_questions[state->quiz_index].to<Dictionary>();
    steps.append(LocationDialogueStep::line(to_string(question.get("prompt"_s, ""_s)), LocationDialogueStep::Role::SPEECH));
    // Abweichung Nr. 372: Z. 1146 `? {05}` + Z. 1150 `{C7}{9D}` -- hinter der
    // Frage steht der Cursor. Ohne diesen Schritt blieb der Controller nach
    // dem Seitenumbruch aus Z. 1140 im Wartezustand und nahm keine Ziffer an.
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::ASK, DIGIT_KEYS));
    return steps;
}

TypedArray<Ref<LocationDialogueStep>> NpcKeywordConversation::_submit_quiz_answer(Int answer) {
    Dictionary question = state->quiz_questions[state->quiz_index].to<Dictionary>();
    Int expected = to_int(question.get("expected_answer"_s, -1));
    if (answer != expected) {
        TypedArray<String> failure = _string_array(state->last_result->quiz.get("failure_messages"_s, Array()));
        state->pending_keyword = ""_s;
        state->mode = NpcKeywordConversationState::Mode::CLOSED;
        state->completed = true;
        is_active = false;
        // Z. 1162 `GOSUB800:PRINT"FALSCH! DU BIST{13}"`: nach der Fragerunde
        // macht das Original einen NEUEN Block auf -- Kopfzeile und `%`
        // kommen wieder. Das ist die einzige Ausnahme vom Fortsetzungsmodus
        // und haengt an `GOSUB960` (Z. 1140), der Tastendruck-Warteschleife.
        state->speech_block_open = false;
        // Z. 1164 `GOTO897`: die falsche Antwort beendet das Gespraech sofort.
        TypedArray<Ref<LocationDialogueStep>> steps = _line_steps(failure, _no_breaks(), true);
        steps.append_array(_closing_narration_steps());
        return steps;
    }
    state->quiz_index += 1;
    if (state->quiz_index >= state->quiz_questions.size()) {
        return _finish_quiz_success();
    }
    state->mode = NpcKeywordConversationState::Mode::QUIZ_DIGIT_INPUT;
    return _current_quiz_prompt();
}

TypedArray<Ref<LocationDialogueStep>> NpcKeywordConversation::_finish_quiz_success() {
    String normalized = KeywordCatalog::normalize_keyword(state->pending_keyword);
    Dictionary rule = _keyword_service->catalog->get_rule(_location_id, _npc_id, normalized);
    TypedArray<String> success_messages = _string_array(state->last_result->quiz.get("success_messages"_s, Array()));
    state->pending_keyword = ""_s;
    state->mode = NpcKeywordConversationState::Mode::KEYWORD_INPUT;
    // Z. 1170 `GOSUB800:PRINT"DAS WAR ALLES{13}"` -- wie der Fehlschlag ein
    // neuer Block, siehe _submit_quiz_answer().
    state->speech_block_open = false;
    if (_game_state != nullptr) {
        for (String flag_id : _string_array(rule.get("set_flag_ids"_s, Array()))) {
            _game_state->game_flag_state->set_flag(flag_id, true);
        }
        // Z. 1180 `POKE49272,1` legt die MAGISCHE RUESTUNG in den Besitz --
        // dieselbe Adresse, die der Ruestungsladen prueft (Abweichung
        // Nr. 214.6). Bis 2026-09-02 setzte der Port nur die Flagge, und die
        // Ruestung war damit **unerreichbar**: kaeuflich ist sie nirgends,
        // und ohne sie sperrt die Schatzkammertuer (Nr. 173).
        //
        // Der Quizzweig muss das selbst tun. Er kehrt nach den drei
        // Antworten NICHT in KeywordInteractionService.interact() zurueck,
        // sondern schliesst hier ab -- deshalb steht die Vergabe an zwei
        // Stellen, wie schon `set_flag_ids` darueber.
        _grant_rule_equipment(rule);
        _game_state->character_updated.emit(_character);
    }
    return _reply_steps(success_messages, _breaks(state->last_result->quiz, "success_messages"_s));
}

// Ausruestung aus `grant_equipment` einer Regel in den Besitz legen.
// Gegenstueck zu KeywordInteractionService._grant_equipment(), das den
// Weg OHNE Quiz abdeckt.
void NpcKeywordConversation::_grant_rule_equipment(Dictionary rule) {
    if (_character == nullptr) {
        return;
    }
    for (Variant raw : rule.get("grant_equipment"_s, Array()).to<Array>()) {
        Dictionary entry = raw.to<Dictionary>();
        InventoryService::grant_item(_character, to_string(entry.get("slot"_s, ""_s)), to_int(entry.get("id"_s, -1)));
    }
}

Ref<RefCounted> NpcKeywordConversation::_build_request(String keyword) {
    Ref<RefCounted> request = make<KeywordInteractionRequest>();
    set_prop(request, "npc_id"_s, _npc_id);
    set_prop(request, "location_id"_s, _location_id);
    set_prop(request, "keyword_text"_s, keyword);
    set_prop(request, "character_state"_s, _character);
    if (_game_state != nullptr) {
        set_prop(request, "flag_state"_s, _game_state->game_flag_state);
        set_prop(request, "quest_item_state"_s, _game_state->quest_item_state);
        // Ziel des `grant_vehicle`-Effekts (Schiffskauf in Thorwal, siehe
        // KeywordInteractionService._grant_vehicle()).
        set_prop(request, "travel_state"_s, _game_state->travel_state);
    }
    // Z. 1138 `Z=J*2`: die einmal getippte Stueckzahl gilt fuer jeden
    // weiteren Aufruf derselben Regel -- Preisfrage wie Abbuchung.
    set_prop(request, "quantity"_s, state->quantity);
    set_prop(request, "quantity_supplied"_s, state->quantity_supplied);
    set_prop(request, "interaction_id"_s, "%s:%s:%s"_s % array({_location_id, _npc_id, keyword}));
    return request;
}

void NpcKeywordConversation::_emit_character_updated_if_success(Ref<KeywordInteractionResult> result) {
    if (result->success && _game_state != nullptr) {
        _game_state->character_updated.emit(_character);
    }
}

TypedArray<String> NpcKeywordConversation::_string_array(Variant value) {
    TypedArray<String> out;
    if (is<Array>(value)) {
        for (Variant item : each<Variant>(value)) {
            out.append(to_string(item));
        }
    }
    return out;
}

// --- Darstellung -------------------------------------------------------
//
// Eine Antwort steht im Original als Rede in Hellgruen (GOSUB800 setzt das
// oeffnende Anfuehrungszeichen). `_reply_steps` schliesst sie ab und kehrt
// zum Schluesselwort-Prompt zurueck (GOTO400); `_asking_steps` laesst sie
// offen, weil direkt dahinter eine J/N-Antwort erscheint.

TypedArray<Ref<LocationDialogueStep>> NpcKeywordConversation::_reply_steps(
    TypedArray<String> lines, TypedArray<Int> page_breaks, Dictionary emphasis, Dictionary page_break_blank_lines,
    Dictionary tail_colours) {
    TypedArray<Ref<LocationDialogueStep>> steps =
        _line_steps(lines, page_breaks, true, emphasis, Dictionary(), page_break_blank_lines, tail_colours);
    steps.append(LocationDialogueStep::blank());
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::PROMPT));
    // GOTO400: der Block ist zu, das naechste Schluesselwort oeffnet einen
    // neuen (Z. 440/449/1000 rufen alle wieder GOSUB800).
    state->speech_block_open = false;
    return steps;
}

TypedArray<Ref<LocationDialogueStep>> NpcKeywordConversation::_asking_steps(
    TypedArray<String> lines, TypedArray<Int> page_breaks, Dictionary page_break_blank_lines, Dictionary tail_colours) {
    TypedArray<Ref<LocationDialogueStep>> steps =
        _line_steps(lines, page_breaks, false, Dictionary(), Dictionary(), page_break_blank_lines, tail_colours);
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::ASK, LocationDialogueStep::ASK_YES_NO));
    return steps;
}

// GOSUB800: Leerzeile, gelbe Sprecherkopfzeile, dann die Rede in Hellgruen.
//
// Kopfzeile und oeffnendes `%` kommen aber nur EINMAL je Antwortblock
// (`twnf` Z. 819 `SYS5681:PRINT"SAGT:{13}":SYS5681:PRINT"{99}%";:RETURN`).
// Was nach einer J/N-Antwort folgt, ist Fortsetzung derselben Rede: Z. 1147
// endet auf `GOSUB970`, Z. 1150 druckt `"NUN, ICH GLAUBE,{13}"` ohne
// `GOSUB800` und ohne `%`. Der Rueckweg aus Z. 971 laeuft ueber `GOTO999`
// (`SYS5681:SYS5681`), also bleibt genau die Leerzeile -- die steht hier
// deshalb vor beiden Faellen. Siehe docs/port_vs_original_deviations.md
// Nr. 56.4 und Nr. 57.
TypedArray<Ref<LocationDialogueStep>> NpcKeywordConversation::_line_steps(
    TypedArray<String> lines, TypedArray<Int> page_breaks, bool closes_quote, Dictionary emphasis, Dictionary delays,
    Dictionary page_break_blank_lines, Dictionary tail_colours) {
    bool opens_block = !state->speech_block_open;
    TypedArray<Ref<LocationDialogueStep>> steps;
    steps.append(LocationDialogueStep::blank());
    if (opens_block) {
        for (String header : _speaker_header) {
            steps.append(LocationDialogueStep::line(header, LocationDialogueStep::Role::HEADER));
        }
        if (!_speaker_header.is_empty()) {
            steps.append(LocationDialogueStep::line("SAGT:"_s, LocationDialogueStep::Role::HEADER));
        }
    }
    for (Int index = 0, index_end = lines.size(); index < index_end; ++index) {
        String text = lines[index];
        Int emphasis_length = to_int(emphasis.get(index, 0));
        if (index == 0 && opens_block) {
            text = LocationDialogueStep::opening_speech(text);
            // Das oeffnende Anfuehrungszeichen steht VOR der Hervorhebung.
            if (emphasis_length > 0) {
                emphasis_length += 1;
            }
        }
        if (index == lines.size() - 1 && closes_quote) {
            // Der Satzpunkt kommt nur dazu, wo das Original keinen setzt.
            // Geprueft wird am GETRIMMTEN Ende: `twnh` Z. 3037 schreibt
            // `PRINT"SUCHE DORT. %{13}"` -- mit Leerzeichen VOR dem
            // Anfuehrungszeichen. Ungetrimmt sah die Zeile wie ein
            // unfertiger Satz aus und bekam einen zweiten Punkt:
            // `SUCHE DORT. ."` (Abweichung Nr. 214.1).
            text = LocationDialogueStep::closing_speech(text);
        }
        if (emphasis_length > 0) {
            steps.append(LocationDialogueStep::emphasised_line(text, emphasis_length));
        } else {
            // Abweichung Nr. 295: traegt die Zeile ab einer Stelle ein
            // eigenes Farbsteuerbyte, wird sie in ZWEI Schritte zerlegt --
            // die Zeile bis dorthin, danach ein farbiger Anhang an
            // dieselbe Zeile. `twnc` Z. 1154
            // `PRINT"ICH...% {9E}(WEINT)"`: die Koenigin unterbricht ihre
            // Rede fuer eine Regieanweisung in Gelb.
            //
            // Das oeffnende Anfuehrungszeichen verschiebt die Stelle um
            // eins -- derselbe Ausgleich wie bei `emphasis_length` oben,
            // und aus demselben Grund: gezaehlt ist am ORIGINALTEXT, das
            // Zeichen setzt erst der Port.
            Dictionary tail = tail_colours.get(index, Dictionary()).to<Dictionary>();
            Int split = to_int(tail.get("split"_s, 0));
            if (index == 0 && opens_block && split > 0) {
                split += 1;
            }
            if (split == 0 && tail.has("petscii"_s)) {
                // Eine ganze Zeile Regieanweisung zwischen zwei Reden
                // (Nr. 443: `twnj` Z. 2220 `{9E}ER FLÜSTERT:`).
                steps.append(LocationDialogueStep::coloured_line(text, to_int(tail["petscii"_s])));
            } else if (split > 0 && split < text.length()) {
                steps.append(LocationDialogueStep::line(text.substr(0, split), LocationDialogueStep::Role::SPEECH));
                steps.append(LocationDialogueStep::coloured_append_petscii(text.substr(split), to_int(tail.get("petscii"_s, 0))));
            } else {
                steps.append(LocationDialogueStep::line(text, LocationDialogueStep::Role::SPEECH));
            }
        }
        if (page_breaks.has(index)) {
            steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::WAIT));
            // Abweichung Nr. 270: hinter dem Umbruch steht nur dort eine
            // Leerzeile, wo die fortsetzende Originalzeile mit einem eigenen
            // `SYS5681` anfaengt. In `dialogue_rules.json` sind das drei
            // Stellen: `twnc` Z. 1061 (Kartograf), `twnh` Z. 1140 (das
            // Ruestungsquiz, ZWEI Leerzeilen) und `twnk` Z. 2842 (der Name
            // des Boesen).
            for (Int _blank = 0, blank_end = to_int(page_break_blank_lines.get(index, 0)); _blank < blank_end; ++_blank) {
                steps.append(LocationDialogueStep::blank());
            }
        }
        // Die Kunstpause laeuft von selbst weiter -- deshalb DELAY und nicht
        // WAIT. Beide zusammen kaeme im Original nicht vor: `GOSUB960` und
        // `FORI=1TO2E3` stehen nie auf derselben Zeile.
        double delay = to_float(delays.get(index, 0.0));
        if (delay > 0.0) {
            steps.append(LocationDialogueStep::delay(delay));
        }
    }
    state->speech_block_open = true;
    return steps;
}

// Z. 897-898: der gelbe Erzaehlertext am Gespraechsende -- "SIE" statt
// "ER", wenn die Rolle im Original ueber H=13 liegt.
TypedArray<Ref<LocationDialogueStep>> NpcKeywordConversation::_closing_narration_steps() {
    state->speech_block_open = false;
    TypedArray<Ref<LocationDialogueStep>> steps;
    steps.append(LocationDialogueStep::blank());
    for (String line : array_of<String>({_is_female ? "SIE WENDET SICH"_s : "ER WENDET SICH"_s, "AB."_s})) {
        steps.append(LocationDialogueStep::line(line, LocationDialogueStep::Role::NARRATOR));
    }
    steps.append(LocationDialogueStep::blank());
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::END));
    return steps;
}

TypedArray<Int> NpcKeywordConversation::_breaks(Dictionary source, String field) {
    TypedArray<Int> out;
    for (Variant value : each<Variant>(source.get("%s_page_break_after"_s % field, Array()))) {
        out.append(to_int(value));
    }
    return out;
}

// `<feld>_page_break_blank_lines`: Zeilenindex -> Zahl der Leerzeilen hinter
// dem dortigen Seitenumbruch (Abweichung Nr. 270).
Dictionary NpcKeywordConversation::_blank_lines(Dictionary source, String field) {
    Dictionary out;
    Variant raw = source.get("%s_page_break_blank_lines"_s % field, Dictionary());
    if (is<Dictionary>(raw)) {
        for (Variant key : raw.to<Dictionary>().keys()) {
            out.set(to_int(key), to_int(raw.to<Dictionary>()[key]));
        }
    }
    return out;
}

TypedArray<Int> NpcKeywordConversation::_no_breaks() {
    TypedArray<Int> out;
    return out;
}

static const ClassBinder<NpcKeywordConversation> binder_NpcKeywordConversation(
    "NpcKeywordConversation", "res://scripts/quests/npc_keyword_conversation.gd", [](ClassInfo& c) {
        c.field("is_active", &NpcKeywordConversation::is_active);
        c.field("input_buffer", &NpcKeywordConversation::input_buffer);
        c.field("state", &NpcKeywordConversation::state);
        c.field("rng", &NpcKeywordConversation::rng);
        c.field("merchant_conversation", &NpcKeywordConversation::merchant_conversation);
        c.method("start", &NpcKeywordConversation::start);
        c.method("handle_letter", &NpcKeywordConversation::handle_letter);
        c.method("handle_enter", &NpcKeywordConversation::handle_enter);
        c.method("can_say_farewell", &NpcKeywordConversation::can_say_farewell);
        c.method("abort_farewell", &NpcKeywordConversation::abort_farewell);
        c.method("abort", &NpcKeywordConversation::abort);
    });

}  // namespace ddd
