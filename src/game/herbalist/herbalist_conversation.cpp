#include "game/herbalist/herbalist_conversation.h"

#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/dialogue/city_insult_filter.h"
#include "game/dialogue/location_dialogue_step.h"
#include "game/herbalist/herbalist_catalog.h"
#include "game/herbalist/herbalist_data.h"
#include "game/magic/ingredient_catalog.h"
#include "game/quests/generic_npc_reply_catalog.h"
#include "game/quests/service_keyword_fallback.h"

namespace ddd {

HerbalistConversation::HerbalistConversation() {
    _rng = make<RandomNumberGenerator>();
}

const Dictionary& HerbalistConversation::ECHOES() {
    static const Dictionary value = dict(
        {{"NAME"_s, "?"_s},
         {"BERU"_s, "F?"_s},
         {"WIED"_s, "ERSEHEN."_s},
         {"GESU"_s, "NDHEIT?"_s},
         {"KRAE"_s, "UTER"_s},
         {"GIFT"_s, " DER NACHT"_s},
         {"DOMI"_s, "CK"_s}});
    return value;
}

const TypedArray<String>& HerbalistConversation::GREETING_LINES() {
    static const TypedArray<String> value = array_of<String>({"DU SPRICHST"_s, "EINE ALTE FRAU"_s, "AN."_s});
    return value;
}

const TypedArray<String>& HerbalistConversation::SPEAKER_HEADER_LINES() {
    static const TypedArray<String> value = array_of<String>({"DIE ALTE"_s, "SAGT:"_s});
    return value;
}

const TypedArray<String>& HerbalistConversation::CLOSING_LINES() {
    static const TypedArray<String> value = array_of<String>({"SIE WENDET SICH"_s, "AB."_s});
    return value;
}

const TypedArray<String>& HerbalistConversation::PROFESSION_LINES() {
    static const TypedArray<String> value = array_of<String>({"ICH BIN EIN"_s, "KRÄUTERWEIB"_s});
    return value;
}

const TypedArray<String>& HerbalistConversation::FAREWELL_LINES() {
    static const TypedArray<String> value = array_of<String>({"MÖGE DIE MAGIE"_s, "MIT DIR SEIN"_s});
    return value;
}

const Dictionary& HerbalistConversation::HEALTH_LINES_BY_CITY() {
    static const Dictionary value = dict(
        {{"trisdic"_s, array_of<String>({"ICH BIN ALT"_s, "UND SCHWACH"_s})},
         {"gaht"_s, array_of<String>({"ICH BIN BLIND"_s, "ABER ICH SEHE"_s, "ALLES"_s})},
         {"ackbah"_s, array_of<String>({"ICH BIN BLIND"_s, "ABER ICH SEHE"_s, "ALLES"_s})},
         {"damraskan"_s, array_of<String>({"ICH FÜHLE"_s, "GROSSES UNHEIL"_s})},
         {"muspel"_s, array_of<String>({"ICH FÜHLE"_s, "GROSSES UNHEIL"_s})},
         {"mubrak"_s, array_of<String>({"DAS RHEUMA"_s, "PLAGT MICH"_s})}});
    return value;
}

const TypedArray<String>& HerbalistConversation::MSG_ASK_MAGIC_USER() {
    static const TypedArray<String> value = array_of<String>({"AH, BIST DU"_s, "MAGIEKUNDIG?"_s});
    return value;
}

const TypedArray<String>& HerbalistConversation::MSG_NOT_MAGIC_USER() {
    static const TypedArray<String> value = array_of<String>({"WOZU BRAUCHST"_s, "DENN DANN"_s, "INGREDIENZEN?"_s});
    return value;
}

const Dictionary& HerbalistConversation::MSG_NOT_MAGIC_USER_BY_CITY() {
    static const Dictionary value = dict(
        {{"muspel"_s, array_of<String>({"WOZU BRAUCHST"_s, "DU DENN DANN"_s, "INGREDIENZEN?"_s})},
         {"mubrak"_s, array_of<String>({"WOZU BRAUCHST"_s, "DU DENN DANN"_s, "INGREDIENZEN?"_s})}});
    return value;
}

const TypedArray<String>& HerbalistConversation::MSG_PRICE() {
    static const TypedArray<String> value = array_of<String>({"KOSTET 1 GOLD-"_s, "STÜCK, OK?"_s});
    return value;
}

const TypedArray<String>& HerbalistConversation::MSG_UNKNOWN_ITEM() {
    static const TypedArray<String> value = array_of<String>({"TUT MIR LEID,"_s, "ABER DAS HABE"_s, "ICH NICHT."_s});
    return value;
}

const TypedArray<String>& HerbalistConversation::MSG_DECLINE() {
    static const TypedArray<String> value = array_of<String>({"NA, DANN NICHT."_s});
    return value;
}

const TypedArray<String>& HerbalistConversation::MSG_NOT_ENOUGH_GOLD() {
    static const TypedArray<String> value = array_of<String>({"DU HAST NICHT"_s, "GENUG GOLD!"_s});
    return value;
}

const TypedArray<String>& HerbalistConversation::MSG_DOMICK_OFFER() {
    static const TypedArray<String> value = array_of<String>(
        {"FÜR GANZ BESON-"_s, "DERE KUNDEN HABE"_s, "ICH EINEN KLEI-"_s, "NEN VORRAT DIE-"_s, "SER MACHTVOLLEN"_s, "REAGENZ."_s,
         "MÖCHTEST DU"_s, "ETWAS DAVON?"_s});
    return value;
}

const TypedArray<String>& HerbalistConversation::MSG_DOMICK_DECLINE() {
    static const TypedArray<String> value = array_of<String>({"WIE DU WILLST."_s});
    return value;
}

const TypedArray<String>& HerbalistConversation::MSG_DOMICK_PORTION_HINT() {
    static const TypedArray<String> value = array_of<String>({"EIN PILZ REICHT"_s, "FÜR VIER ZAUBER"_s, "SPRÜCHE AUS."_s});
    return value;
}

const TypedArray<String>& HerbalistConversation::MSG_DOMICK_PRICE() {
    static const TypedArray<String> value =
        array_of<String>({"DAS KOSTET DICH"_s, "ABER 10 GOLD-"_s, "STÜCKE. WILLST"_s, "DU BEZAHLEN?"_s});
    return value;
}

const TypedArray<String>& HerbalistConversation::MSG_DOMICK_REPEAT() {
    static const TypedArray<String> value = array_of<String>({"PORTIONEN. NOCH"_s, "MEHR?"_s});
    return value;
}

const TypedArray<TypedArray<String>>& HerbalistConversation::POISON_HINT_PAGES() {
    static const TypedArray<TypedArray<String>> value = array_of<TypedArray<String>>(
        {array_of<String>({"PSST!"_s}), array_of<String>({"SPRICH DOCH"_s, "LEISER!"_s}),
         array_of<String>({"WER HAT DIR DAS"_s, "ERZÄHLT?"_s})});
    return value;
}

const TypedArray<String>& HerbalistConversation::DEFAULT_LINES() {
    static const TypedArray<String> value = array_of<String>({"DAZU KANN"_s, "ICH DIR NICHTS"_s, "SAGEN."_s});
    return value;
}

// Z. 280-297 + GOSUB900.
TypedArray<Ref<LocationDialogueStep>> HerbalistConversation::start(Ref<HerbalistData> p_herbalist) {
    herbalist = p_herbalist;
    last_result = nullptr;
    _pending_letter = ""_s;
    input_buffer = ""_s;
    TypedArray<Ref<LocationDialogueStep>> steps;
    if (herbalist == nullptr) {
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

bool HerbalistConversation::is_active() {
    return mode != Mode::CLOSED;
}

TypedArray<Ref<LocationDialogueStep>> HerbalistConversation::handle_letter(String letter) {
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

void HerbalistConversation::handle_backspace() {
    if (mode != Mode::KEYWORD_INPUT) {
        return;
    }
    if (input_buffer.length() > 0) {
        input_buffer = input_buffer.substr(0, input_buffer.length() - 1);
    }
}

// Z. 910: Enter mit leerem Puffer sendet "WIED".
TypedArray<Ref<LocationDialogueStep>> HerbalistConversation::handle_enter() {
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
bool HerbalistConversation::can_say_farewell() {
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
TypedArray<Ref<LocationDialogueStep>> HerbalistConversation::abort_farewell() {
    TypedArray<Ref<LocationDialogueStep>> steps;
    if (!can_say_farewell()) {
        return steps;
    }
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::APPEND, FAREWELL_KEYWORD));
    steps.append_array(abort());
    return steps;
}

// Z. 400: der 5 %-Abbruch verwirft das eingegebene Wort und verabschiedet.
TypedArray<Ref<LocationDialogueStep>> HerbalistConversation::abort() {
    TypedArray<Ref<LocationDialogueStep>> steps;
    if (mode == Mode::CLOSED) {
        return steps;
    }
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::APPEND, DEFAULT_ECHO));
    steps.append_array(_farewell_steps());
    return steps;
}

// Antwort auf "BIST DU MAGIEKUNDIG?" (Gate 1) bzw. "OK?"/"NOCH EINE?"
// (Gate 3). Welches gemeint ist, sagt `mode`.
TypedArray<Ref<LocationDialogueStep>> HerbalistConversation::handle_yes_no(bool is_yes) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    switch (mode) {
        case Mode::MAGIC_CONFIRM: {
            steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::APPEND, is_yes ? "J"_s : "N"_s));
            steps.append_array(_answer_magic(is_yes));
            break;
        }
        case Mode::PURCHASE_CONFIRM: {
            steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::APPEND, is_yes ? "J"_s : "N"_s));
            steps.append_array(_answer_purchase(is_yes));
            break;
        }
        case Mode::DOMICK_OFFER: {
            steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::APPEND, is_yes ? "J"_s : "N"_s));
            steps.append_array(_answer_domick_offer(is_yes));
            break;
        }
        case Mode::DOMICK_PAY: {
            steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::APPEND, is_yes ? "J"_s : "N"_s));
            steps.append_array(_answer_domick_pay(is_yes));
            break;
        }
    }
    return steps;
}

// Warenauswahl per Buchstabe A-D (Gate 2, Z. 2106-2110).
//
// `letter` darf leer sein: Z. 2106 `GETU$:IFU$=""GOTO2106` nimmt JEDE Taste
// an, erst Z. 2107 prueft die Spanne -- und schickt alles ausserhalb per
// `GOTO2025` in die **Kauf**absage des Haendlerblocks, obwohl die
// Kraeuterfrau gar keine Warenkategorie hat. Eine falsche Taste beendet
// damit den Handel (`GOTO400`), sie wird nicht ignoriert.
TypedArray<Ref<LocationDialogueStep>> HerbalistConversation::handle_item_letter(String letter) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    if (mode != Mode::CHOOSE_ITEM) {
        return steps;
    }
    String upper = letter.to_upper();
    Dictionary slot = _slot_for(upper);
    if (slot.is_empty()) {
        // Z. 2025: Leerzeichen statt des getippten Zeichens, dann die Absage.
        mode = Mode::KEYWORD_INPUT;
        steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::APPEND, UNKNOWN_ITEM_ECHO));
        steps.append(LocationDialogueStep::blank());
        steps.append_array(_quoted_lines(MSG_UNKNOWN_ITEM(), false, true));
        steps.append_array(_closing_steps());
        return steps;
    }
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::APPEND, upper));
    _pending_letter = upper;
    mode = Mode::PURCHASE_CONFIRM;
    TypedArray<String> lines;
    // Z. 2109: die Packungsgroesse wird NUR fuer A-C genannt -- Slot D ist
    // immer eine Einheit und bekommt keinen "'ER PACK"-Satz.
    if (to_int(slot.get("quantity"_s, 1)) > 1) {
        lines.append("GIBT'S IM %d'ER"_s % to_int(slot["quantity"_s]));
        lines.append("PACK UND"_s);
    }
    for (String line : MSG_PRICE()) {
        lines.append(line);
    }
    // Z. 2108: nach dem Buchstaben folgt GOSUB999, also eine Leerzeile.
    steps.append(LocationDialogueStep::blank());
    steps.append_array(_plain_lines(lines));
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::ASK, LocationDialogueStep::ASK_YES_NO));
    return steps;
}

// Z. 2103-2105: Kopfzeile, Leerzeile, die vier Waren, Leerzeile, Frage.
TypedArray<Ref<LocationDialogueStep>> HerbalistConversation::offer_steps() {
    TypedArray<Ref<LocationDialogueStep>> steps;
    steps.append(LocationDialogueStep::line(MSG_OFFER_HEADER, LocationDialogueStep::Role::SPEECH));
    steps.append(LocationDialogueStep::blank());
    for (String line : offer_lines()) {
        steps.append(LocationDialogueStep::line(line, LocationDialogueStep::Role::SPEECH));
    }
    steps.append(LocationDialogueStep::blank());
    steps.append(LocationDialogueStep::line(MSG_OFFER_PROMPT, LocationDialogueStep::Role::SPEECH));
    // Z. 2105 `PRINT"WAS WILLST DU? {05}{C7}{9D}";` -- Cursor inline, das
    // Leerzeichen steht schon in MSG_OFFER_PROMPT (Nr. 244).
    steps.append(LocationDialogueStep::ask_inline(ITEM_KEYS));
    return steps;
}

// Nur die vier Warenzeilen (ohne Kopfzeile und Frage).
TypedArray<String> HerbalistConversation::offer_lines() {
    TypedArray<String> lines;
    for (Dictionary slot : HerbalistCatalog::offer_slots(herbalist)) {
        Int ingredient_id = to_int(slot.get("ingredient_id"_s, -1));
        if (ingredient_id < 0) {
            continue;
        }
        lines.append("%s %s"_s % array({to_string(slot.get("letter"_s, ""_s)), IngredientCatalog::NAMES()[ingredient_id]}));
    }
    return lines;
}

TypedArray<Ref<LocationDialogueStep>> HerbalistConversation::_process_keyword(String keyword) {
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
    if (keyword == KEYWORD) {
        mode = Mode::MAGIC_CONFIRM;
        steps.append_array(_speech_steps(MSG_ASK_MAGIC_USER(), false));
        steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::ASK, LocationDialogueStep::ASK_YES_NO));
        return steps;
    }
    if (keyword == POISON_KEYWORD && _is_domick_seller()) {
        steps.append_array(_poison_hint_steps());
        return steps;
    }
    // Z. 441: nur die Mubraker Kraeuterfrau verkauft den Pilz. Bei jeder
    // anderen faellt DOMI auf Z. 440-441 zurueck.
    if (keyword == DOMICK_KEYWORD && _is_domick_seller()) {
        mode = Mode::DOMICK_OFFER;
        steps.append_array(_speech_steps(MSG_DOMICK_OFFER(), false));
        steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::ASK, LocationDialogueStep::ASK_YES_NO));
        return steps;
    }
    steps.append_array(_speech_steps(_flavor_lines(keyword)));
    steps.append_array(_closing_steps());
    return steps;
}

TypedArray<Ref<LocationDialogueStep>> HerbalistConversation::_answer_magic(bool is_yes) {
    if (!is_yes) {
        mode = Mode::KEYWORD_INPUT;
        Array lines = MSG_NOT_MAGIC_USER_BY_CITY().get(herbalist->city_id, MSG_NOT_MAGIC_USER()).to<Array>();
        TypedArray<Ref<LocationDialogueStep>> steps = _answer_steps(lines);
        steps.append_array(_closing_steps());
        return steps;
    }
    mode = Mode::CHOOSE_ITEM;
    TypedArray<Ref<LocationDialogueStep>> steps;
    steps.append(LocationDialogueStep::blank());
    steps.append_array(offer_steps());
    return steps;
}

// Z. 2120-2125: sowohl "STÜCK, OK?" als auch "NOCH EINE?" landen hier.
TypedArray<Ref<LocationDialogueStep>> HerbalistConversation::_answer_purchase(bool is_yes) {
    if (!is_yes) {
        mode = Mode::KEYWORD_INPUT;
        _pending_letter = ""_s;
        TypedArray<Ref<LocationDialogueStep>> steps = _answer_steps(MSG_DECLINE());
        steps.append_array(_closing_steps());
        return steps;
    }
    Ref<CharacterData> character = _character();
    Ref<HerbalistService::Result> result = HerbalistService::buy(character, herbalist, _pending_letter);
    last_result = result;
    if (!result->success) {
        mode = Mode::KEYWORD_INPUT;
        _pending_letter = ""_s;
        Array lines = result->blocked_reason == HerbalistService::BLOCKED_NOT_ENOUGH_GOLD ? MSG_NOT_ENOUGH_GOLD() : DEFAULT_LINES();
        TypedArray<Ref<LocationDialogueStep>> blocked = _answer_steps(lines);
        blocked.append_array(_closing_steps());
        return blocked;
    }
    // Z. 2124: Singular "EINHEIT.", ab 2 "EINHEITEN.".
    TypedArray<Ref<LocationDialogueStep>> steps;
    for (Int _i = 0, i_end = herbalist->thanks_leading_blank_lines; _i < i_end; ++_i) {
        steps.append(LocationDialogueStep::blank());
    }
    steps.append_array(_answer_steps(array({MSG_THANKS}), false));
    // Z. 2122 endet auf `SYS5681`, Z. 2123 setzt vor "DU HAST NUN" noch eines:
    // eine Leerzeile (Nr. 358).
    steps.append(LocationDialogueStep::blank());
    steps.append(LocationDialogueStep::line(MSG_YOU_NOW_HAVE, LocationDialogueStep::Role::SPEECH));
    steps.append(
        LocationDialogueStep::line(
            "%d EINHEIT%s"_s % array({result->quantity_after, result->quantity_after > 1 ? "EN."_s : "."_s}),
            LocationDialogueStep::Role::SPEECH));
    steps.append(LocationDialogueStep::line(MSG_REPEAT, LocationDialogueStep::Role::SPEECH));
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::ASK, LocationDialogueStep::ASK_YES_NO));
    mode = Mode::PURCHASE_CONFIRM;
    return steps;
}

bool HerbalistConversation::_is_domick_seller() {
    return herbalist != nullptr && herbalist->city_id == DOMICK_CITY_ID;
}

// Z. 1076: dieselbe Frage beantwortet den Einstieg ("ETWAS DAVON?") und
// jeden weiteren Durchlauf ("NOCH MEHR?") -- Z. 1080 springt genau hierher
// zurueck.
TypedArray<Ref<LocationDialogueStep>> HerbalistConversation::_answer_domick_offer(bool is_yes) {
    if (!is_yes) {
        mode = Mode::KEYWORD_INPUT;
        TypedArray<Ref<LocationDialogueStep>> declined = _answer_steps(MSG_DOMICK_DECLINE());
        declined.append_array(_closing_steps());
        return declined;
    }
    // Z. 1077-1078: der Portionshinweis steht VOR der Preisfrage und wird
    // deshalb in jedem Schleifendurchlauf erneut gedruckt.
    mode = Mode::DOMICK_PAY;
    // Z. 1078 endet OHNE `%`: das Anfuehrungszeichen aus Z. 1072 bleibt
    // ueber die ganze Kaufschleife offen und wird erst von einer Absage
    // (Z. 1076/9002/9003) geschlossen.
    // Z. 1078 setzt nur EIN `SYS5681` vor `GOSUB9000`: keine Leerzeile.
    TypedArray<Ref<LocationDialogueStep>> steps = _answer_steps(MSG_DOMICK_PORTION_HINT(), false);
    steps.append_array(_plain_lines(MSG_DOMICK_PRICE()));
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::ASK, LocationDialogueStep::ASK_YES_NO));
    return steps;
}

// Z. 9001-9004 und Z. 1078-1080: bezahlen, vier Portionen dazu (Deckel 99),
// dann zurueck auf Z. 1076.
TypedArray<Ref<LocationDialogueStep>> HerbalistConversation::_answer_domick_pay(bool is_yes) {
    if (!is_yes) {
        mode = Mode::KEYWORD_INPUT;
        TypedArray<Ref<LocationDialogueStep>> declined = _answer_steps(MSG_DECLINE());
        declined.append_array(_closing_steps());
        return declined;
    }
    Ref<CharacterData> character = _character();
    if (character == nullptr || character->gold < DOMICK_PRICE_GOLD) {
        mode = Mode::KEYWORD_INPUT;
        TypedArray<Ref<LocationDialogueStep>> blocked = _answer_steps(MSG_NOT_ENOUGH_GOLD());
        blocked.append_array(_closing_steps());
        return blocked;
    }
    character->gold -= DOMICK_PRICE_GOLD;
    // Z. 1078 `IFJ>99THENJ=99` -- der Deckel kappt die Menge, das Gold ist
    // trotzdem weg. Dieselbe Regel wie beim Ingredienzienhandel Z. 2122.
    Int before = character->get_ingredient_quantity(IngredientCatalog::GIFT_DER_NACHT);
    Int after = mini(before + DOMICK_PORTIONS_PER_PURCHASE, HerbalistCatalog::maximum_quantity());
    character->set_ingredient_quantity(IngredientCatalog::GIFT_DER_NACHT, after);
    mode = Mode::DOMICK_OFFER;
    // Z. 1079 druckt die Zahl OHNE `MID$(STR$(J),2)` -- das fuehrende
    // Leerzeichen von BASIC gehoert zur Zeile ("JETZT 8").
    // Z. 1079 `SYS5681` nach `GOSUB9000`: eine zweite Leerzeile (Nr. 367).
    TypedArray<Ref<LocationDialogueStep>> steps = array_of<Ref<LocationDialogueStep>>({LocationDialogueStep::blank()});
    steps.append_array(_answer_steps(array({MSG_DOMICK_YOU_NOW_HAVE}), false));
    steps.append(LocationDialogueStep::line("JETZT %d"_s % after, LocationDialogueStep::Role::SPEECH));
    for (String line : MSG_DOMICK_REPEAT()) {
        steps.append(LocationDialogueStep::line(line, LocationDialogueStep::Role::SPEECH));
    }
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::ASK, LocationDialogueStep::ASK_YES_NO));
    return steps;
}

// Z. 1070-1071/1090: hinter den ersten beiden Seiten je eine Kunstpause,
// danach `SYS5681:SYS5681` -- eine Leerzeile.
TypedArray<Ref<LocationDialogueStep>> HerbalistConversation::_poison_hint_steps() {
    TypedArray<Ref<LocationDialogueStep>> steps;
    steps.append(LocationDialogueStep::blank());
    for (String header : SPEAKER_HEADER_LINES()) {
        steps.append(LocationDialogueStep::line(header, LocationDialogueStep::Role::HEADER));
    }
    for (Int index = 0, index_end = POISON_HINT_PAGES().size(); index < index_end; ++index) {
        if (index > 0) {
            steps.append(LocationDialogueStep::delay(POISON_HINT_PAUSE_SECONDS));
            steps.append(LocationDialogueStep::blank());
        }
        steps.append_array(_quoted_lines(POISON_HINT_PAGES()[index], index == 0, false));
    }
    steps.append_array(_closing_steps());
    return steps;
}

// Nr. 441: `GIFT DER NACHT` (Z. 1070) und `DOMICK` (Z. 1072) ergaenzt nur die
// Frau in Mubrak; bei allen anderen bleibt das Wort, wie es getippt wurde.
String HerbalistConversation::_own_echo(String keyword) {
    if (one_of(keyword, {POISON_KEYWORD, DOMICK_KEYWORD}) && !_is_domick_seller()) {
        return ""_s;
    }
    return to_string(ECHOES().get(keyword, ""_s));
}

Dictionary HerbalistConversation::_slot_for(String letter) {
    for (Dictionary slot : HerbalistCatalog::offer_slots(herbalist)) {
        if (to_string(slot.get("letter"_s, ""_s)) == letter && to_int(slot.get("ingredient_id"_s, -1)) >= 0) {
            return slot;
        }
    }
    return Dictionary();
}

Ref<CharacterData> HerbalistConversation::_character() {
    if (character_override != nullptr) {
        return character_override;
    }
    Ref<SceneTree> tree = cast<SceneTree>(Engine::get_main_loop());
    if (tree == nullptr) {
        return nullptr;
    }
    Ref<GameStateData> game_state = cast<GameStateData>(tree->root->get_node_or_null("GameState"_s));
    return game_state != nullptr ? game_state->character : Ref<CharacterData>(nullptr);
}

Array HerbalistConversation::_flavor_lines(String keyword) {
    if (keyword == "GOLD"_s) {
        // Z. 403/1016: `GOLD` beantwortet JEDE Rolle mit demselben Satz.
        return GenericNpcReplyCatalog::GOLD_LINES();
    } else if (keyword == "NAME"_s) {
        return array({NAME_INTRO_LINE, herbalist->display_name.to_upper()});
    } else if (keyword == "BERU"_s) {
        return PROFESSION_LINES();
    } else if (keyword == "GESU"_s) {
        return HEALTH_LINES_BY_CITY().get(herbalist->city_id, DEFAULT_LINES()).to<Array>();
    }
    // Kein eigenes Wort -- erst den Verteiler fragen (Abweichung Nr. 149).
    TypedArray<String> from_rules = _fallback_lines(keyword);
    if (!from_rules.is_empty()) {
        return from_rules;
    }
    return DEFAULT_LINES();
}

TypedArray<Ref<LocationDialogueStep>> HerbalistConversation::_farewell_steps() {
    mode = Mode::CLOSED;
    _pending_letter = ""_s;
    TypedArray<Ref<LocationDialogueStep>> steps = _speech_steps(FAREWELL_LINES());
    steps.append(LocationDialogueStep::blank());
    for (String line : CLOSING_LINES()) {
        steps.append(LocationDialogueStep::line(line, LocationDialogueStep::Role::NARRATOR));
    }
    steps.append(LocationDialogueStep::blank());
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::END));
    return steps;
}

TypedArray<Ref<LocationDialogueStep>> HerbalistConversation::_speech_steps(Array lines, bool closes_quote) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    steps.append(LocationDialogueStep::blank());
    for (String header : SPEAKER_HEADER_LINES()) {
        steps.append(LocationDialogueStep::line(header, LocationDialogueStep::Role::HEADER));
    }
    steps.append_array(_quoted_lines(lines, true, closes_quote));
    return steps;
}

TypedArray<Ref<LocationDialogueStep>> HerbalistConversation::_answer_steps(Array lines, bool closes_quote) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    steps.append(LocationDialogueStep::blank());
    steps.append_array(_quoted_lines(lines, false, closes_quote));
    return steps;
}

// Die Warenliste und die Preisangabe stehen im Original ohne
// Anfuehrungszeichen (Z. 2103-2110).
TypedArray<Ref<LocationDialogueStep>> HerbalistConversation::_plain_lines(Array lines) {
    return _quoted_lines(lines, false, false);
}

TypedArray<Ref<LocationDialogueStep>> HerbalistConversation::_quoted_lines(Array lines, bool opens_quote, bool closes_quote) {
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

TypedArray<Ref<LocationDialogueStep>> HerbalistConversation::_closing_steps() {
    TypedArray<Ref<LocationDialogueStep>> steps;
    steps.append(LocationDialogueStep::blank());
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::PROMPT));
    return steps;
}

// --- Rueckfallweg in den Schluesselwortverteiler (Abweichung Nr. 149) ---
//
// Das Original hat pro NPC EINEN Verteiler (Z. 400-449); das
// Kraeuterweibgespraech ist darin nur ein Zweig. Diese Klasse ersetzt den
// Verteiler, weil `CityController` sie vor ihm abfaengt -- deshalb fragt
// sie ihn hier fuer jedes Wort, das sie selbst nicht kennt, bevor sie mit
// "DAZU KANN ICH DIR NICHTS SAGEN." antwortet.
//
// Belegfall: `twng` Z. 412 `IFN$="OPEC"GOTO1120` -- der einzige
// Verteilerzweig aller acht Stadttreiber OHNE `IFH=`-Bedingung. Er gilt
// damit auch fuer diese Rolle. Siehe ServiceKeywordFallback.
String HerbalistConversation::_fallback_location_id() {
    return herbalist != nullptr ? herbalist->city_id : ""_s;
}

String HerbalistConversation::_fallback_npc_id() {
    if (!npc_id_override.is_empty()) {
        return npc_id_override;
    }
    if (herbalist == nullptr || herbalist->city_id.is_empty()) {
        return ""_s;
    }
    return "%s_herbalist_01"_s % herbalist->city_id;
}

TypedArray<String> HerbalistConversation::_fallback_lines(String keyword) {
    return ServiceKeywordFallback::lines_for(_fallback_location_id(), _fallback_npc_id(), keyword);
}

String HerbalistConversation::_fallback_echo(String keyword) {
    return ServiceKeywordFallback::echo_for(_fallback_location_id(), _fallback_npc_id(), keyword);
}

static const ClassBinder<HerbalistConversation> binder_HerbalistConversation(
    "HerbalistConversation", "res://scripts/herbalist/herbalist_conversation.gd", [](ClassInfo& c) {
        c.constant("MSG_ASK_MAGIC_USER", [] { return Variant(HerbalistConversation::MSG_ASK_MAGIC_USER()); });
        c.constant("MSG_NOT_MAGIC_USER", [] { return Variant(HerbalistConversation::MSG_NOT_MAGIC_USER()); });
        c.constant("MSG_NOT_MAGIC_USER_BY_CITY", [] { return Variant(HerbalistConversation::MSG_NOT_MAGIC_USER_BY_CITY()); });
        c.constant("MSG_OFFER_HEADER", [] { return Variant(HerbalistConversation::MSG_OFFER_HEADER); });
        c.constant("MSG_OFFER_PROMPT", [] { return Variant(HerbalistConversation::MSG_OFFER_PROMPT); });
        c.constant("MSG_PRICE", [] { return Variant(HerbalistConversation::MSG_PRICE()); });
        c.constant("MSG_UNKNOWN_ITEM", [] { return Variant(HerbalistConversation::MSG_UNKNOWN_ITEM()); });
        c.constant("MSG_DECLINE", [] { return Variant(HerbalistConversation::MSG_DECLINE()); });
        c.constant("MSG_NOT_ENOUGH_GOLD", [] { return Variant(HerbalistConversation::MSG_NOT_ENOUGH_GOLD()); });
        c.constant("MSG_THANKS", [] { return Variant(HerbalistConversation::MSG_THANKS); });
        c.constant("MSG_YOU_NOW_HAVE", [] { return Variant(HerbalistConversation::MSG_YOU_NOW_HAVE); });
        c.constant("MSG_REPEAT", [] { return Variant(HerbalistConversation::MSG_REPEAT); });
        c.constant("MSG_DOMICK_OFFER", [] { return Variant(HerbalistConversation::MSG_DOMICK_OFFER()); });
        c.constant("MSG_DOMICK_DECLINE", [] { return Variant(HerbalistConversation::MSG_DOMICK_DECLINE()); });
        c.constant("MSG_DOMICK_PORTION_HINT", [] { return Variant(HerbalistConversation::MSG_DOMICK_PORTION_HINT()); });
        c.constant("MSG_DOMICK_PRICE", [] { return Variant(HerbalistConversation::MSG_DOMICK_PRICE()); });
        c.constant("MSG_DOMICK_YOU_NOW_HAVE", [] { return Variant(HerbalistConversation::MSG_DOMICK_YOU_NOW_HAVE); });
        c.constant("MSG_DOMICK_REPEAT", [] { return Variant(HerbalistConversation::MSG_DOMICK_REPEAT()); });
        c.field("mode", &HerbalistConversation::mode);
        c.field("input_buffer", &HerbalistConversation::input_buffer);
        c.field("herbalist", &HerbalistConversation::herbalist);
        c.field("last_result", &HerbalistConversation::last_result);
        c.field("_rng", &HerbalistConversation::_rng);
        c.method("start", &HerbalistConversation::start);
        c.method("is_active", &HerbalistConversation::is_active);
        c.method("handle_letter", &HerbalistConversation::handle_letter);
        c.method("handle_enter", &HerbalistConversation::handle_enter);
        c.method("can_say_farewell", &HerbalistConversation::can_say_farewell);
        c.method("abort_farewell", &HerbalistConversation::abort_farewell);
        c.method("abort", &HerbalistConversation::abort);
    });

}  // namespace ddd
