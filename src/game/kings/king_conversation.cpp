#include "game/kings/king_conversation.h"

#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/dialogue/city_insult_filter.h"
#include "game/dialogue/location_dialogue_step.h"
#include "game/dialogue/status_panel_hold.h"
#include "game/kings/king_conversation_state.h"
#include "game/kings/king_data.h"
#include "game/kings/king_dragon_claw_reward_service.h"
#include "game/kings/king_level_up_request.h"
#include "game/kings/king_level_up_result.h"
#include "game/progression/progression_catalog.h"
#include "game/progression/progression_service.h"
#include "game/quests/generic_npc_reply_catalog.h"
#include "game/quests/keyword_interaction_request.h"
#include "game/quests/keyword_interaction_result.h"
#include "game/quests/keyword_interaction_service.h"
#include "game/quests/quest_state_service.h"
#include "game/quests/service_keyword_fallback.h"

namespace ddd {

KingConversation::KingConversation() {
    state = make<KingConversationState>();
    _keyword_service = make<KeywordInteractionService>();
}

const Dictionary& KingConversation::ECHOES() {
    static const Dictionary value = dict(
        {{"NAME"_s, "?"_s},
         {"BERU"_s, "F?"_s},
         {"WIED"_s, "ERSEHEN."_s},
         {"GESU"_s, "NDHEIT?"_s},
         {"KOEN"_s, "IG"_s},
         {"LAND"_s, " "_s},
         {"TOCH"_s, "TER"_s},
         {"ABKO"_s, "MMEN"_s},
         {"MUBR"_s, "AK"_s}});
    return value;
}

const TypedArray<String>& KingConversation::GREETING_LINES() {
    static const TypedArray<String> value = array_of<String>({"DU SPRICHST"_s, "DEN KÖNIG AN."_s});
    return value;
}

const TypedArray<String>& KingConversation::SPEAKER_HEADER_LINES() {
    static const TypedArray<String> value = array_of<String>({"DER KÖNIG"_s, "SAGT:"_s});
    return value;
}

const TypedArray<String>& KingConversation::CLOSING_LINES() {
    static const TypedArray<String> value = array_of<String>({"ER WENDET SICH"_s, "AB."_s});
    return value;
}

const TypedArray<String>& KingConversation::WELCOME_LINES() {
    static const TypedArray<String> value =
        array_of<String>({"SEI WILLKOMMEN,"_s, "MEIN RITTER."_s, "ICH HABE KUNDE"_s, "VON DEINEN TATEN"_s, "VERNOMMEN."_s});
    return value;
}

const TypedArray<String>& KingConversation::MAX_LEVEL_LINES() {
    static const TypedArray<String> value = array_of<String>({"GEH NUN UND VER-"_s, "NICHTE DAS BÖSE,"_s, "DAS UNS BE-"_s, "DROHT."_s});
    return value;
}

const TypedArray<String>& KingConversation::NOT_ENOUGH_EXPERIENCE_LINES() {
    static const TypedArray<String> value = array_of<String>({"VERSUCHE, NOCH"_s, "ERFAHRENER UND"_s, "BESSER ZU"_s, "WERDEN."_s});
    return value;
}

const TypedArray<String>& KingConversation::HEALTH_LINES() {
    static const TypedArray<String> value = array_of<String>({"MIR GEHT ES"_s, "ZWAR GUT, ABER"_s, "MEIN LAND IST"_s, "KRANK"_s});
    return value;
}

const TypedArray<String>& KingConversation::PROFESSION_LINES() {
    static const TypedArray<String> value = array_of<String>({"ICH BIN DER"_s, "KÖNIG DIESES"_s, "LANDES"_s});
    return value;
}

const TypedArray<String>& KingConversation::FAREWELL_LINES() {
    static const TypedArray<String> value = array_of<String>({"RETTE UNSERE"_s, "WELT"_s});
    return value;
}

const TypedArray<String>& KingConversation::REIGN_LINES() {
    static const TypedArray<String> value = array_of<String>({"ICH REGIERE"_s, "DIESES LAND."_s});
    return value;
}

const TypedArray<String>& KingConversation::LAND_LINES() {
    static const TypedArray<String> value = array_of<String>({"MEIN LAND WIRD"_s, "VON EINER FINS-"_s, "TEREN MACHT BE-"_s, "DROHT."_s});
    return value;
}

const TypedArray<String>& KingConversation::MUBRAK_QUESTION_LINES() {
    static const TypedArray<String> value = array_of<String>({"MUBRAK? WEISST"_s, "DU ETWA, WO"_s, "DIESES RATTEN-"_s, "NEST LIEGT? "_s});
    return value;
}

const TypedArray<String>& KingConversation::MUBRAK_DECLINE_LINES() {
    static const TypedArray<String> value = array_of<String>({"ZU SCHADE. ICH"_s, "HÄTTE ES ZU GERN"_s, "AUSGELÖSCHT."_s});
    return value;
}

const TypedArray<String>& KingConversation::MUBRAK_ASK_COORDINATES_LINES() {
    static const TypedArray<String> value =
        array_of<String>({"VERRATE MIR DIE"_s, "KOORDINATEN,"_s, "DANN WERDE ICH"_s, "DICH REICH"_s, "BELOHNEN:"_s});
    return value;
}

const TypedArray<String>& KingConversation::DEFAULT_LINES() {
    static const TypedArray<String> value = array_of<String>({"DAZU KANN"_s, "ICH DIR NICHTS"_s, "SAGEN."_s});
    return value;
}

void KingConversation::_init(
    Ref<KingData> king, Ref<CharacterData> character, Ref<RandomNumberGenerator> rng, Ref<GameStateData> game_state) {
    _king = king;
    _character = character;
    _rng = rng != nullptr ? rng : make<RandomNumberGenerator>();
    _game_state = game_state;
    state->king_id = king != nullptr ? king->id : ""_s;
    state->npc_id = king != nullptr ? king->npc_id : ""_s;
}

// Z. 289-297 + 1200-1204: Anrede, Begruessung, Seitenumbruch, danach
// ungefragt die Drachenklauen-Belohnung und der Stufenaufstieg.
TypedArray<Ref<LocationDialogueStep>> KingConversation::start() {
    is_active = true;
    state->mode = KingConversationState::Mode::GREETING;
    state->interaction_locked = true;
    input_buffer = ""_s;
    TypedArray<Ref<LocationDialogueStep>> steps;
    for (String line : GREETING_LINES()) {
        steps.append(LocationDialogueStep::line(line, LocationDialogueStep::Role::GREETING));
    }
    TypedArray<String> welcome;
    for (String line : WELCOME_LINES()) {
        welcome.append(line);
    }
    // Z. 1201: `IFPEEK(49166)THENPRINT"E KRIEGERIN."`.
    if (_character != nullptr && _character->gender == CharacterData::Gender::FEMALE) {
        welcome.set(1, WELCOME_LINE_FEMALE);
    }
    steps.append_array(_speech_steps(welcome, false));
    // Z. 1204: GOSUB960 -- Seitenumbruch vor der Belohnungs-/Aufstiegspruefung.
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::WAIT));
    // Z. 1204 GOSUB7000: die Drachenhort-Belohnung laeuft bei JEDER
    // Begruessung direkt vor der Aufstiegspruefung.
    if (_game_state != nullptr) {
        _game_state->status_gold_held = true;  // Nr. 542: bis Z. 7020
    }
    TypedArray<String> reward_lines = KingDragonClawRewardService::try_claim(_character, _game_state);
    if (reward_lines.is_empty()) {
        if (_game_state != nullptr) {
            _game_state->status_gold_held = false;
        }
    } else {
        // `closes_quote = false`: die Rede des Koenigs laeuft weiter. Ihr
        // `%` steht erst an ihrem ENDE -- Z. 1210 (Aufstieg), Z. 1221
        // (Maximalstufe) oder Z. 1223 (zu wenig Erfahrung). Der
        // Belohnungsblock Z. 7010-7020 enthaelt kein einziges `%`.
        //
        // KORRIGIERT 2026-08-21 (Abweichung Nr. 130): hier stand `true`,
        // also ein schliessendes Anfuehrungszeichen mitten in der Rede.
        //
        // Keine Leerzeile danach: Z. 7020 endet auf `SYS5681:PRINT"{99}";`,
        // die Rede geht in der naechsten Zeile weiter (Abweichung Nr. 404).
        steps.append_array(_reward_steps(reward_lines));
    }
    steps.append_array(_level_up_steps());
    steps.append_array(_closing_steps());
    state->mode = KingConversationState::Mode::KEYWORD_INPUT;
    return steps;
}

TypedArray<Ref<LocationDialogueStep>> KingConversation::handle_letter(String letter) {
    TypedArray<Ref<LocationDialogueStep>> empty;
    if (!is_active) {
        return empty;
    }
    if (state->mode == KingConversationState::Mode::MUBRAK_COORDINATES) {
        return _handle_coordinate_letter(letter);
    }
    if (state->mode != KingConversationState::Mode::KEYWORD_INPUT) {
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

void KingConversation::handle_backspace() {
    if (!is_active) {
        return;
    }
    if (state->mode == KingConversationState::Mode::MUBRAK_COORDINATES) {
        // Z. 2910 kennt keinen `CHR$(20)`-Zweig -- anders als die
        // Schluesselworteingabe in Z. 912. Die Ruecktaste war eine
        // Porterfindung (Abweichung Nr. 150).
        return;
    }
    if (state->mode != KingConversationState::Mode::KEYWORD_INPUT) {
        return;
    }
    if (input_buffer.length() > 0) {
        input_buffer = input_buffer.substr(0, input_buffer.length() - 1);
    }
}

TypedArray<Ref<LocationDialogueStep>> KingConversation::handle_enter() {
    TypedArray<Ref<LocationDialogueStep>> steps;
    if (!is_active) {
        return steps;
    }
    if (state->mode == KingConversationState::Mode::MUBRAK_COORDINATES) {
        return _submit_mubrak_coordinates();
    }
    if (state->mode != KingConversationState::Mode::KEYWORD_INPUT) {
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
bool KingConversation::can_say_farewell() {
    return is_active && state->mode == KingConversationState::Mode::KEYWORD_INPUT && input_buffer.is_empty();
}

// Z. 910 und Z. 400 zusammen: der Abbruchwurf nach einem Leer-RETURN.
//
// Z. 910 hat `WIED` schon gedruckt (`PRINTN$;`), Z. 400 haengt sein
// Leerzeichen an, und die Wortergaenzung `ERSEHEN.` aus Z. 420 wird
// uebersprungen -- auf dem Schirm bleibt `WIED ` stehen. Deshalb steht hier
// der Schluesselwortname VOR den Schritten aus abort(), anders als beim
// Buchstabenpfad, wo der Renderer die vier Buchstaben schon gedruckt hat
// (Abweichung Nr. 214.8.5).
TypedArray<Ref<LocationDialogueStep>> KingConversation::abort_farewell() {
    TypedArray<Ref<LocationDialogueStep>> steps;
    if (!can_say_farewell()) {
        return steps;
    }
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::APPEND, FAREWELL_KEYWORD));
    steps.append_array(abort());
    return steps;
}

// Z. 400: der 5 %-Abbruch verwirft das eingegebene Wort und verabschiedet.
TypedArray<Ref<LocationDialogueStep>> KingConversation::abort() {
    TypedArray<Ref<LocationDialogueStep>> steps;
    if (!is_active) {
        return steps;
    }
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::APPEND, DEFAULT_ECHO));
    steps.append_array(_farewell_steps());
    return steps;
}

// Z. 2002: J/N auf "WEISST DU ETWA, WO DIESES RATTENNEST LIEGT?".
TypedArray<Ref<LocationDialogueStep>> KingConversation::handle_yes_no(bool answer) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    if (state->mode != KingConversationState::Mode::MUBRAK_CONFIRM) {
        return steps;
    }
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::APPEND, answer ? "J"_s : "N"_s));
    if (!answer) {
        state->mode = KingConversationState::Mode::KEYWORD_INPUT;
        state->pending_keyword = ""_s;
        steps.append_array(_answer_steps(MUBRAK_DECLINE_LINES()));
        steps.append_array(_closing_steps());
        return steps;
    }
    state->mode = KingConversationState::Mode::MUBRAK_COORDINATES;
    state->coordinate_buffer = ""_s;
    steps.append_array(_answer_steps(MUBRAK_ASK_COORDINATES_LINES(), false));
    // Z. 2012: die Eingabemaske steht in Gelb, danach folgen die vier
    // Buchstaben.
    steps.append(LocationDialogueStep::blank());
    steps.append(_coordinate_mask_step(true));
    return steps;
}

TypedArray<Ref<LocationDialogueStep>> KingConversation::_level_up_steps() {
    if (_king == nullptr || _character == nullptr) {
        TypedArray<Ref<LocationDialogueStep>> missing;
        missing.append(LocationDialogueStep::line(NO_ANSWER_LINE, LocationDialogueStep::Role::ALERT));
        return missing;
    }
    _request = make<KingLevelUpRequest>();
    _request->king_id = _king->id;
    _request->city_id = _king->city_id;
    _request->npc_id = _king->npc_id;
    _request->level_before = _character->level;
    _request->experience = _character->experience;
    _request->available_level_ups = ProgressionCatalog::get_available_level_ups(_character);
    _request->confirmed = true;
    _request->interaction_id = "%s:%s"_s % array({_king->city_id, _king->npc_id});
    state->level_up_available = _request->available_level_ups > 0;
    Ref<KingLevelUpResult> result = ProgressionService::apply_level_up_at_king(_character, _king, _request, _rng);
    state->last_result = result;
    if (result->success) {
        // Z. 1211 `POKE49233,...:Z=19:GOTO1034` -- der Aufstieg endet im
        // selben Klang wie die Heilerbehandlung, nur mit `Z=19` (Farbenpaar
        // hellblau/gruen). Er kommt NACH dem Rangtext aus Z. 1208-1210.
        // Bis zum 2026-08-23 klang und blitzte der Aufstieg gar nicht
        // (Abweichung Nr. 148).
        TypedArray<Ref<LocationDialogueStep>> success_steps = _quoted_lines(_split_rank_line(result->messages), false, true);
        success_steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::EFFECT, EFFECT_LEVEL_UP));
        success_steps.append(LocationDialogueStep::wait_for_sound_loop());
        // Z. 1036: `...POKES+4,0:SYS5681:IFH=12THENGOSUB10000:GOTO400` -- eine
        // Leerzeile mehr als nach jeder anderen Antwort (Nr. 404).
        success_steps.append(LocationDialogueStep::blank());
        success_steps.append(StatusPanelHold::show_values_step());
        return success_steps;
    }
    // Z. 1204/1205: erst der Maximalstufen-, dann der Erfahrungsfall.
    if (result->max_level_reached) {
        return _quoted_lines(MAX_LEVEL_LINES(), false, true);
    }
    return _quoted_lines(NOT_ENOUGH_EXPERIENCE_LINES(), false, true);
}

// Z. 1210 druckt den Rang mit `PRINTR$(SU);` und "MEINER ARMEE." erst nach
// einem eigenen SYS5681 -- ProgressionService fasst beides zu einer Zeile
// zusammen.
Array KingConversation::_split_rank_line(Array messages) {
    Array lines;
    for (Variant message : messages) {
        String text = to_string(message);
        if (text.ends_with(ARMY_SUFFIX)) {
            lines.append(text.substr(0, text.length() - ARMY_SUFFIX.length()));
            lines.append(ARMY_LINE);
        } else {
            lines.append(text);
        }
    }
    return lines;
}

TypedArray<Ref<LocationDialogueStep>> KingConversation::_process_keyword(String keyword) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    // Die Wortergaenzung kann auch aus einer Verteilerregel kommen
    // (Abweichung Nr. 149). In der Referenzauflage ergaenzte `RAST` zu
    // `ULLAH`; seit Nr. 171 heisst das Wort OPEC und ergaenzt nichts.
    // Reihenfolge und Sonderfall (stehender Cursor, Z. 1120 der G64) stehen
    // in ServiceKeywordFallback.echo_step() -- eine Stelle fuer alle fuenf
    // Dienstleisterklassen (Nr. 214.8.2).
    //
    // Nr. 477: Z. 425/426 pruefen `PEEK(49358)=.` schon in der Sprungzeile.
    // Mit der Drachenklaue faellt das Wort in die Sammelabsage, also ohne
    // `TER`/`MMEN` dahinter.
    bool is_lore = keyword == "TOCH"_s || keyword == "ABKO"_s;
    if (is_lore) {
        state->last_keyword_result = cast<KeywordInteractionResult>(_keyword_service->interact(_build_keyword_request(keyword, ""_s)));
    }
    String echo = to_string(ECHOES().get(keyword, ""_s));
    if (is_lore && state->last_keyword_result->repeat_blocked) {
        echo = ""_s;
    }
    steps.append(ServiceKeywordFallback::echo_step(_fallback_location_id(), _fallback_npc_id(), keyword, echo, DEFAULT_ECHO));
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
    if (_king != nullptr && keyword == _king->keyword) {
        steps.append_array(_speech_steps(REIGN_LINES()));
        steps.append_array(_closing_steps());
        return steps;
    }
    if (keyword == "LAND"_s) {
        steps.append_array(_speech_steps(LAND_LINES()));
        steps.append_array(_closing_steps());
        return steps;
    }
    if (keyword == "MUBR"_s) {
        steps.append_array(_begin_mubrak_keyword());
        return steps;
    }
    if (is_lore) {
        steps.append_array(_keyword_service_steps());
        return steps;
    }
    steps.append_array(_speech_steps(_flavor_lines(keyword)));
    steps.append_array(_closing_steps());
    return steps;
}

// TOCH/ABKO sind reine Lore-Keywords ohne Zustandsaenderung (Nebenquest-
// Informationskette Lindwurm/Prinzessin Sheila).
TypedArray<Ref<LocationDialogueStep>> KingConversation::_keyword_service_steps() {
    Ref<KeywordInteractionResult> result = state->last_keyword_result;
    // Abweichung Nr. 328: ABKO traegt drei `GOSUB960` (`twnc` Z. 1118,
    // 1123, 1126) -- der Datensatz kannte sie, dieser Weg gab sie nicht weiter.
    TypedArray<Ref<LocationDialogueStep>> steps = _speech_steps(result->messages, true, result->message_page_breaks);
    steps.append_array(_closing_steps());
    return steps;
}

// Z. 2000-2002.
TypedArray<Ref<LocationDialogueStep>> KingConversation::_begin_mubrak_keyword() {
    Ref<RefCounted> request = _build_keyword_request("MUBR"_s, ""_s);
    Ref<RefCounted> repeat_probe = _keyword_service->interact(request);
    state->last_keyword_result = cast<KeywordInteractionResult>(repeat_probe);
    if (truthy(prop(repeat_probe, "repeat_blocked"_s))) {
        TypedArray<Ref<LocationDialogueStep>> blocked = _speech_steps(prop(repeat_probe, "messages"_s).to<Array>());
        blocked.append_array(_closing_steps());
        return blocked;
    }
    state->mode = KingConversationState::Mode::MUBRAK_CONFIRM;
    state->pending_keyword = "MUBR"_s;
    TypedArray<Ref<LocationDialogueStep>> steps = _speech_steps(MUBRAK_QUESTION_LINES(), false);
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::ASK, LocationDialogueStep::ASK_YES_NO));
    return steps;
}

const TypedArray<Int>& KingConversation::COORDINATE_COLUMNS() {
    static const TypedArray<Int> value = array_of<Int>({1, 3, 6, 8});
    return value;
}

TypedArray<Ref<LocationDialogueStep>> KingConversation::_handle_coordinate_letter(String letter) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    if (state->coordinate_buffer.length() >= 4) {
        return steps;
    }
    // Z. 2910: alles ausser A-P wird verworfen, ohne den Zaehler zu bewegen.
    if (letter < "A"_s || letter > COORDINATE_LAST_LETTER) {
        return steps;
    }
    state->coordinate_buffer += letter;
    // Z. 2920 `PRINTU$"{1D}";` -- der Buchstabe steht sofort auf dem Schirm.
    steps.append(_coordinate_mask_step(false));
    if (state->coordinate_buffer.length() < 4) {
        return steps;
    }
    steps.append_array(_submit_mubrak_coordinates());
    return steps;
}

// Die Maske mit den bisher getippten Buchstaben in ihren Luecken
// (Abweichung Nr. 362: der Port haengte sie hinter die Klammer).
Ref<LocationDialogueStep> KingConversation::_coordinate_mask_step(bool new_line) {
    String text = MUBRAK_COORDINATE_MASK;
    TypedArray<Int> filled;
    for (Int index = 0, index_end = state->coordinate_buffer.length(); index < index_end; ++index) {
        Int column = COORDINATE_COLUMNS()[index];
        text.set(column, state->coordinate_buffer[index]);
        filled.append(column);
    }
    Int cursor_at = filled.size() >= COORDINATE_COLUMNS().size() ? -1 : COORDINATE_COLUMNS()[filled.size()];
    return LocationDialogueStep::mask(text, filled, cursor_at, new_line);
}

TypedArray<Ref<LocationDialogueStep>> KingConversation::_submit_mubrak_coordinates() {
    Ref<RefCounted> request = _build_keyword_request(state->pending_keyword, state->coordinate_buffer);
    state->coordinate_buffer = ""_s;
    state->pending_keyword = ""_s;
    state->mode = KingConversationState::Mode::KEYWORD_INPUT;
    Ref<RefCounted> result = _keyword_service->interact(request);
    state->last_keyword_result = cast<KeywordInteractionResult>(result);
    if (truthy(prop(result, "success"_s)) && _game_state != nullptr) {
        _game_state->character_updated.emit(_character);
        if (truthy(invoke(prop(result, "flags_after"_s), "get"_s, "original_49352_mubrak_reported_to_king"_s, false))) {
            _game_state->quest_state_service->mark_step("king_mubrak_location_reward"_s, "completed"_s);
            _game_state->quest_state_service->mark_completed("king_mubrak_location_reward"_s);
        }
    }
    // Abweichung Nr. 328: `twnc` Z. 2024 `PRINT"TET.{13}":GOSUB960` -- der
    // Datensatz trug den Umbruch schon, nur dieser Weg gab ihn nicht weiter.
    TypedArray<Ref<LocationDialogueStep>> steps =
        _answer_steps(prop(result, "messages"_s).to<Array>(), true, prop(result, "message_page_breaks"_s).to<TypedArray<Int>>());
    steps.append_array(_closing_steps());
    return steps;
}

Ref<RefCounted> KingConversation::_build_keyword_request(String keyword, String followup) {
    Ref<RefCounted> request = make<KeywordInteractionRequest>();
    set_prop(request, "npc_id"_s, _king != nullptr ? _king->npc_id : ""_s);
    set_prop(request, "location_id"_s, _king != nullptr ? _king->city_id : ""_s);
    set_prop(request, "keyword_text"_s, keyword);
    set_prop(request, "followup_text"_s, followup);
    set_prop(request, "character_state"_s, _character);
    if (_game_state != nullptr) {
        set_prop(request, "flag_state"_s, _game_state->game_flag_state);
        set_prop(request, "quest_item_state"_s, _game_state->quest_item_state);
    }
    set_prop(request, "interaction_id"_s, "%s:%s:%s"_s % array({prop(request, "location_id"_s), prop(request, "npc_id"_s), keyword}));
    return request;
}

// --- Originaltexte (siehe docs/king_level_up_analysis.md) ---

Array KingConversation::_flavor_lines(String keyword) {
    if (keyword == "GOLD"_s) {
        // Z. 403/1016: `GOLD` beantwortet JEDE Rolle mit demselben Satz.
        return GenericNpcReplyCatalog::GOLD_LINES();
    } else if (keyword == "NAME"_s) {
        return array({NAME_INTRO_LINE, _king != nullptr ? _king->display_name.to_upper() : ""_s});
    } else if (keyword == "BERU"_s) {
        return PROFESSION_LINES();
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

TypedArray<Ref<LocationDialogueStep>> KingConversation::_farewell_steps() {
    is_active = false;
    state->mode = KingConversationState::Mode::CLOSED;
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

TypedArray<Ref<LocationDialogueStep>> KingConversation::_speech_steps(Array lines, bool closes_quote, TypedArray<Int> page_breaks) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    steps.append(LocationDialogueStep::blank());
    for (String header : SPEAKER_HEADER_LINES()) {
        steps.append(LocationDialogueStep::line(header, LocationDialogueStep::Role::HEADER));
    }
    steps.append_array(_with_page_breaks(_quoted_lines(lines, true, closes_quote), page_breaks));
    return steps;
}

TypedArray<Ref<LocationDialogueStep>> KingConversation::_answer_steps(Array lines, bool closes_quote, TypedArray<Int> page_breaks) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    steps.append(LocationDialogueStep::blank());
    steps.append_array(_with_page_breaks(_quoted_lines(lines, false, closes_quote), page_breaks));
    return steps;
}

// `GOSUB960` hinter den genannten Zeilenindizes. `_quoted_lines()` liefert
// genau einen Schritt je Zeile, der Index trifft also die Zeile.
TypedArray<Ref<LocationDialogueStep>> KingConversation::_with_page_breaks(
    TypedArray<Ref<LocationDialogueStep>> quoted, TypedArray<Int> page_breaks) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    for (Int index = 0, index_end = quoted.size(); index < index_end; ++index) {
        steps.append(quoted[index]);
        if (page_breaks.has(index)) {
            steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::WAIT));
        }
    }
    return steps;
}

// Z. 7010-7020 mit dem Wartepunkt aus Z. 7014 (Abweichung Nr. 151).
// `_quoted_lines()` kennt keine Seitenumbrueche, deshalb hier von Hand --
// der `Kind.WAIT` gehoert hinter "SHEILA GERETTET.".
TypedArray<Ref<LocationDialogueStep>> KingConversation::_reward_steps(TypedArray<String> lines) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    TypedArray<Ref<LocationDialogueStep>> quoted = _quoted_lines(lines, false, false);
    // `_quoted_lines()` liefert genau einen Schritt je Zeile.
    for (Int index = 0, index_end = quoted.size(); index < index_end; ++index) {
        steps.append(quoted[index]);
        if (KingDragonClawRewardService::MSG_REWARD_PAGE_BREAK_AFTER().has(index)) {
            steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::WAIT));
        }
    }
    steps.append(StatusPanelHold::show_gold_step());  // Z. 7020 `Z=-1E3:GOSUB9004`
    return steps;
}

TypedArray<Ref<LocationDialogueStep>> KingConversation::_quoted_lines(Array lines, bool opens_quote, bool closes_quote) {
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

TypedArray<Ref<LocationDialogueStep>> KingConversation::_closing_steps() {
    TypedArray<Ref<LocationDialogueStep>> steps;
    steps.append(LocationDialogueStep::blank());
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::PROMPT));
    return steps;
}

// --- Rueckfallweg in den Schluesselwortverteiler (Abweichung Nr. 149) ---
//
// Das Original hat pro NPC EINEN Verteiler (Z. 400-449); das
// Koeniggespraech ist darin nur ein Zweig. Diese Klasse ersetzt den
// Verteiler, weil `CityController` sie vor ihm abfaengt -- deshalb fragt
// sie ihn hier fuer jedes Wort, das sie selbst nicht kennt, bevor sie mit
// "DAZU KANN ICH DIR NICHTS SAGEN." antwortet.
//
// Belegfall: `twng` Z. 412 `IFN$="OPEC"GOTO1120` -- der einzige
// Verteilerzweig aller acht Stadttreiber OHNE `IFH=`-Bedingung. Er gilt
// damit auch fuer diese Rolle. Siehe ServiceKeywordFallback.
String KingConversation::_fallback_location_id() {
    return _king != nullptr ? _king->city_id : ""_s;
}

String KingConversation::_fallback_npc_id() {
    return _king != nullptr ? _king->npc_id : ""_s;
}

TypedArray<String> KingConversation::_fallback_lines(String keyword) {
    return ServiceKeywordFallback::lines_for(_fallback_location_id(), _fallback_npc_id(), keyword);
}

String KingConversation::_fallback_echo(String keyword) {
    return ServiceKeywordFallback::echo_for(_fallback_location_id(), _fallback_npc_id(), keyword);
}

static const ClassBinder<KingConversation> binder_KingConversation(
    "KingConversation", "res://scripts/kings/king_conversation.gd", [](ClassInfo& c) {
        c.field("is_active", &KingConversation::is_active);
        c.field("input_buffer", &KingConversation::input_buffer);
        c.field("state", &KingConversation::state);
        c.field("_rng", &KingConversation::_rng);
        c.method("start", &KingConversation::start);
        c.method("handle_letter", &KingConversation::handle_letter);
        c.method("handle_enter", &KingConversation::handle_enter);
        c.method("can_say_farewell", &KingConversation::can_say_farewell);
        c.method("abort_farewell", &KingConversation::abort_farewell);
        c.method("abort", &KingConversation::abort);
    });

}  // namespace ddd
