#include "game/training/training_conversation.h"

#include "game/character/character_data.h"
#include "game/dialogue/city_insult_filter.h"
#include "game/dialogue/location_dialogue_step.h"
#include "game/dialogue/status_panel_hold.h"
#include "game/quests/generic_npc_reply_catalog.h"
#include "game/quests/service_keyword_fallback.h"
#include "game/training/trainable_stat.h"
#include "game/training/trainer_catalog.h"
#include "game/training/trainer_data.h"
#include "game/training/training_conversation_state.h"
#include "game/training/training_point_type.h"
#include "game/training/training_request.h"
#include "game/training/training_result.h"
#include "game/training/training_rule_data.h"
#include "game/training/training_service.h"

namespace ddd {

TrainingConversation::TrainingConversation() {
    state = make<TrainingConversationState>();
}

const Dictionary& TrainingConversation::SHARED_ECHOES() {
    static const Dictionary value = dict({{"NAME"_s, "?"_s}, {"BERU"_s, "F?"_s}, {"WIED"_s, "ERSEHEN."_s}, {"GESU"_s, "NDHEIT?"_s}});
    return value;
}

const Dictionary& TrainingConversation::ECHOES_BY_TRAINER() {
    static const Dictionary value = dict(
        {{"ator"_s, dict({{"SCHW"_s, "ERTMEISTER?"_s}, {"TRAI"_s, "NIEREN"_s}, {"ANGR"_s, "IFF"_s}, {"VERT"_s, "EIDIGUNG"_s}})},
         {"arnold"_s, dict({{"BODY"_s, "BUILDER"_s}, {"TRAI"_s, "NIEREN"_s}, {"SCHW"_s, "ARZENEGGER"_s}})},
         {"questor"_s, dict({{"DIEB"_s, " "_s}})},
         {"ueselguer"_s, dict({{"GURU"_s, " "_s}, {"CHAR"_s, "ISMA"_s}})},
         {"jiovan"_s, dict({{"DENK"_s, "ER"_s}, {"KLUG"_s, " "_s}})}});
    return value;
}

const Dictionary& TrainingConversation::GREETING_LINES_BY_TRAINER() {
    static const Dictionary value = dict(
        {{"ator"_s, array_of<String>({"DU SPRICHST"_s, "EINEN KÄMPFER"_s, "AN."_s})},
         {"arnold"_s, array_of<String>({"DU SPRICHST"_s, "EINEN MUSKEL-"_s, "PROTZ AN."_s})},
         {"questor"_s, array_of<String>({"DU SPRICHST"_s, "EINEN JUNGEN"_s, "ELFEN AN."_s})},
         {"ueselguer"_s, array_of<String>({"DU SPRICHST"_s, "EINEN WEISEN"_s, "ALTEN MANN AN."_s})},
         {"jiovan"_s, array_of<String>({"DU SPRICHST"_s, "EINEN ALTEN"_s, "MANN AN."_s})}});
    return value;
}

const Dictionary& TrainingConversation::SPEAKER_ROLE_BY_TRAINER() {
    static const Dictionary value = dict(
        {{"ator"_s, "KRIEGER"_s},
         {"arnold"_s, "MUSKELMANN"_s},
         {"questor"_s, "ELF"_s},
         {"ueselguer"_s, "ALTE MANN"_s},
         {"jiovan"_s, "ALTE"_s}});
    return value;
}

const Dictionary& TrainingConversation::HEALTH_LINES_BY_TRAINER() {
    static const Dictionary value = dict(
        {{"ator"_s, array_of<String>({"AUSGEZEICHNET"_s})},
         {"arnold"_s, array_of<String>({"ICH FÜHLE MICH"_s, "SEHR STARK"_s})},
         {"questor"_s, array_of<String>({"MAN SCHLÄGT"_s, "SICH SO DURCH"_s})},
         {"ueselguer"_s, array_of<String>({"ICH BIN ALT"_s, "UND WEISE"_s})},
         {"jiovan"_s, array_of<String>({"ES GEHT"_s, "MIR GUT"_s})}});
    return value;
}

const Dictionary& TrainingConversation::PROFESSION_LINES_BY_TRAINER() {
    static const Dictionary value = dict(
        {{"ator"_s, array_of<String>({"ICH BIN DER"_s, "SCHWERTMEISTER"_s})},
         {"arnold"_s, array_of<String>({"ICH BIN EIN"_s, "BODYBUILDER"_s})},
         {"questor"_s, array_of<String>({"ICH BIN EIN"_s, "GEWANDTER DIEB"_s})},
         {"ueselguer"_s, array_of<String>({"ICH BIN EIN"_s, "WEISER GURU"_s})},
         {"jiovan"_s, array_of<String>({"ICH BIN EIN"_s, "DENKER"_s})}});
    return value;
}

const Dictionary& TrainingConversation::FAREWELL_LINES_BY_TRAINER() {
    static const Dictionary value = dict(
        {{"ator"_s, array_of<String>({"SEI TAPFER"_s})},
         {"arnold"_s, array_of<String>({"KAUF DIR MAL 'N"_s, "PAAR HANTELN"_s})},
         {"questor"_s, array_of<String>({"VIEL GLÜCK"_s})},
         {"ueselguer"_s, array_of<String>({"VIEL GLÜCK"_s})},
         {"jiovan"_s, array_of<String>({"COGITO ERGO"_s, "SUM"_s})}});
    return value;
}

const Dictionary& TrainingConversation::FLAVOR_LINES_BY_TRAINER() {
    static const Dictionary value = dict(
        {{"ator"_s, dict({{"SCHW"_s, array_of<String>({"ICH KANN DICH"_s, "IM KAMPF"_s, "TRAINIEREN."_s})}})},
         {"arnold"_s,
          dict(
              {{"BODY"_s, array_of<String>({"ICH BIN SPEZIA-"_s, "LIST FÜR KRAFT."_s, "ICH KÖNNTE AUCH"_s, "DICH TRAINIEREN."_s})},
               {"SCHW"_s, array_of<String>({"NEIN, DIE"_s, "NAMENSGLEICHHEIT"_s, "IST ZUFÄLLIG."_s})}})},
         {"ueselguer"_s, dict({{"GURU"_s, array_of<String>({"JA, EIN GURU"_s, "BRAUCHT VIEL"_s, "CHARME FÜR"_s, "SEINE JÜNGER."_s})}})},
         {"jiovan"_s, dict({{"DENK"_s, array_of<String>({"EIN DENKER MUSS"_s, "SEHR KLUG SEIN."_s})}})}});
    return value;
}

const Dictionary& TrainingConversation::FLAVOR_KEEPS_QUOTE_OPEN() {
    static const Dictionary value = Dictionary();
    return value;
}

const TypedArray<String>& TrainingConversation::ATOR_CHOICE_LINES() {
    static const TypedArray<String> value =
        array_of<String>({"GUT. WILLST DU"_s, "DEINEN ANGRIFF"_s, "ODER DIE VERTEI-"_s, "DIGUNG VERBES-"_s, "SERN?"_s});
    return value;
}

const Dictionary& TrainingConversation::OFFER_LINES_BY_TRAINER() {
    static const Dictionary value = dict(
        {{"arnold"_s, array_of<String>({"WILLST DU STÄR-"_s, "KER WERDEN? "_s})},
         {"questor"_s, array_of<String>({"SOLL ICH DIR"_s, "ZEIGEN, WIE MAN"_s, "GESCHICKTER"_s, "WIRD?"_s})},
         {"ueselguer"_s, array_of<String>({"SOLL ICH DICH"_s, "MEHR CHARME"_s, "LEHREN?"_s})},
         {"jiovan"_s, array_of<String>({"SOLL ICH DICH"_s, "KLUGHEIT"_s, "LEHREN?"_s})}});
    return value;
}

const TypedArray<String>& TrainingConversation::QUESTOR_INTRO_LINES() {
    static const TypedArray<String> value =
        array_of<String>({"JA, WIR ELFEN"_s, "SIND BERÜHMT FÜR"_s, "UNSERE GESCHICK-"_s, "LICHKEIT."_s});
    return value;
}

const TypedArray<String>& TrainingConversation::JIOVAN_QUALIFIER_LINES() {
    static const TypedArray<String> value = array_of<String>({"BIST DU KLUG"_s, "GENUG?"_s});
    return value;
}

const TypedArray<String>& TrainingConversation::JIOVAN_QUALIFIER_YES_LINES() {
    static const TypedArray<String> value = array_of<String>({"NIEMAND IST"_s, "DAS."_s});
    return value;
}

const TypedArray<String>& TrainingConversation::JIOVAN_ANSWER_ACK_LINES() {
    static const TypedArray<String> value = array_of<String>({"NA SCHÖN."_s});
    return value;
}

const Dictionary& TrainingConversation::DECLINE_LINES_BY_TRAINER() {
    static const Dictionary value = dict(
        {{"arnold"_s, array_of<String>({"KRAFT IST ABER"_s, "WICHTIG FÜR DEN"_s, "KAMPF UND DAS"_s, "TRAGEN VON"_s, "RÜSTUNGEN."_s})},
         {"questor"_s, array_of<String>({"DU WIRST ES ABER"_s, "BRAUCHEN!"_s})},
         {"ueselguer"_s, array_of<String>({"WENIG VOLLBRINGT"_s, "MAN OHNE!"_s})},
         {"jiovan"_s, Array()}});
    return value;
}

const Dictionary& TrainingConversation::CAPPED_LINES_BY_TRAINER() {
    static const Dictionary value = dict(
        {{"ator"_s, array_of<String>({"DA KANN ICH DIR"_s, "NICHTS MEHR"_s, "BEIBRINGEN."_s})},
         {"arnold"_s, array_of<String>({"DU BIST SCHON SO"_s, "STARK WIE ICH."_s})},
         {"questor"_s, array_of<String>({"DU BIST SCHON SO"_s, "GESCHICKT WIE"_s, "ICH."_s})},
         {"ueselguer"_s, array_of<String>({"DU HAST SO VIEL"_s, "CHARME WIE"_s, "ICH."_s})},
         {"jiovan"_s, array_of<String>({"DU BIST SCHON"_s, "SO KLUG WIE"_s, "ICH."_s})}});
    return value;
}

const TypedArray<String>& TrainingConversation::MISSING_POINTS_LINES() {
    static const TypedArray<String> value = array_of<String>({"DAZU MUSST DU"_s, "ERST NOCH ETWAS"_s, "ERFAHRENER"_s, "WERDEN."_s});
    return value;
}

const Dictionary& TrainingConversation::MISSING_POINTS_LINES_BY_TRAINER() {
    static const Dictionary value = dict({{"arnold"_s, array_of<String>({"DAZU MUSST DU"_s, "ERST NOCH ERFAH-"_s, "RENER WERDEN."_s})}});
    return value;
}

const Dictionary& TrainingConversation::SUCCESS_LINES_BY_TRAINER() {
    static const Dictionary value = dict(
        {{"ator"_s, array_of<String>({"OKAY, LASS UNS"_s, "KÄMPFEN!"_s})},
         {"arnold"_s, array_of<String>({"GUT, LASS UNS"_s, "TRAINIEREN."_s})},
         {"questor"_s, array_of<String>({"ALSO GUT, LASS"_s, "UNS ÜBEN..."_s})},
         {"ueselguer"_s, array_of<String>({"GUT, ICH ZEIGE"_s, "ES DIR..."_s})}});
    return value;
}

const Dictionary& TrainingConversation::SUCCESS_TAIL_LINES_BY_TRAINER() {
    static const Dictionary value = dict(
        {{"questor"_s, array_of<String>({"SO, NUN BIST DU"_s, "GESCHICKTER."_s})},
         {"ueselguer"_s, array_of<String>({"DU HAST ES JETZT"_s, "GELERNT."_s})}});
    return value;
}

const TypedArray<String>& TrainingConversation::JIOVAN_SUCCESS_NARRATION() {
    static const TypedArray<String> value = array_of<String>({"IHR DENKT..."_s, "ERLEUCHTUNG!"_s});
    return value;
}

const TypedArray<double>& TrainingConversation::JIOVAN_NARRATION_PAUSES() {
    static const TypedArray<double> value = array_of<double>({126.2 / 60.0, 63.1 / 60.0});
    return value;
}

const TypedArray<String>& TrainingConversation::JIOVAN_SUCCESS_LINES() {
    static const TypedArray<String> value = array_of<String>({"NUN BIST DU"_s, "KLÜGER."_s});
    return value;
}

const TypedArray<String>& TrainingConversation::DEFAULT_LINES() {
    static const TypedArray<String> value = array_of<String>({"DAZU KANN"_s, "ICH DIR NICHTS"_s, "SAGEN."_s});
    return value;
}

const TypedArray<String>& TrainingConversation::CLOSING_LINES() {
    static const TypedArray<String> value = array_of<String>({"ER WENDET SICH"_s, "AB."_s});
    return value;
}

void TrainingConversation::_init(Ref<TrainerData> trainer, Ref<CharacterData> character, Ref<RandomNumberGenerator> rng) {
    _trainer = trainer;
    _character = character;
    _rng = rng != nullptr ? rng : make<RandomNumberGenerator>();
    state->trainer_id = trainer != nullptr ? trainer->id : ""_s;
    state->npc_id = trainer != nullptr ? trainer->npc_id : ""_s;
    if (trainer != nullptr) {
        state->available_rules = TrainerCatalog::get_training_rules(trainer->id);
    }
}

// Z. 280-297 + GOSUB900: Anrede in Cyan, danach die Schluesselwortabfrage.
TypedArray<Ref<LocationDialogueStep>> TrainingConversation::start() {
    is_active = true;
    input_buffer = ""_s;
    state->interaction_locked = true;
    TypedArray<Ref<LocationDialogueStep>> steps;
    if (_trainer == nullptr || _character == nullptr) {
        is_active = false;
        state->mode = TrainingConversationState::Mode::CLOSED;
        steps.append(LocationDialogueStep::line(NO_ANSWER_LINE, LocationDialogueStep::Role::ALERT));
        steps.append(LocationDialogueStep::blank());
        steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::END));
        return steps;
    }
    state->mode = TrainingConversationState::Mode::KEYWORD_INPUT;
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

TypedArray<Ref<LocationDialogueStep>> TrainingConversation::handle_letter(String letter) {
    TypedArray<Ref<LocationDialogueStep>> empty;
    if (!is_active || state->mode != TrainingConversationState::Mode::KEYWORD_INPUT) {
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

void TrainingConversation::handle_backspace() {
    if (!is_active || state->mode != TrainingConversationState::Mode::KEYWORD_INPUT) {
        return;
    }
    if (input_buffer.length() > 0) {
        input_buffer = input_buffer.substr(0, input_buffer.length() - 1);
    }
}

// Z. 910: Enter mit leerem Puffer sendet "WIED".
TypedArray<Ref<LocationDialogueStep>> TrainingConversation::handle_enter() {
    TypedArray<Ref<LocationDialogueStep>> steps;
    if (!is_active || state->mode != TrainingConversationState::Mode::KEYWORD_INPUT) {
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
bool TrainingConversation::can_say_farewell() {
    return is_active && state->mode == TrainingConversationState::Mode::KEYWORD_INPUT && input_buffer.is_empty();
}

// Z. 910 und Z. 400 zusammen: der Abbruchwurf nach einem Leer-RETURN.
//
// Z. 910 hat `WIED` schon gedruckt (`PRINTN$;`), Z. 400 haengt sein
// Leerzeichen an, und die Wortergaenzung `ERSEHEN.` aus Z. 420 wird
// uebersprungen -- auf dem Schirm bleibt `WIED ` stehen. Deshalb steht hier
// der Schluesselwortname VOR den Schritten aus abort(), anders als beim
// Buchstabenpfad, wo der Renderer die vier Buchstaben schon gedruckt hat
// (Abweichung Nr. 214.8.5).
TypedArray<Ref<LocationDialogueStep>> TrainingConversation::abort_farewell() {
    TypedArray<Ref<LocationDialogueStep>> steps;
    if (!can_say_farewell()) {
        return steps;
    }
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::APPEND, FAREWELL_KEYWORD));
    steps.append_array(abort());
    return steps;
}

// Z. 400: der 5 %-Abbruch verwirft das eingegebene Wort und verabschiedet.
TypedArray<Ref<LocationDialogueStep>> TrainingConversation::abort() {
    TypedArray<Ref<LocationDialogueStep>> steps;
    if (!is_active) {
        return steps;
    }
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::APPEND, DEFAULT_ECHO));
    steps.append_array(_farewell_steps());
    return steps;
}

// J/N auf eine der beiden Fragen. Welche gemeint ist, sagt `state.mode`.
TypedArray<Ref<LocationDialogueStep>> TrainingConversation::handle_yes_no(bool answer) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    switch (state->mode) {
        case TrainingConversationState::Mode::QUALIFIER_CONFIRM: {
            steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::APPEND, answer ? "J"_s : "N"_s));
            steps.append_array(_answer_qualifier(answer));
            break;
        }
        case TrainingConversationState::Mode::TRAINING_CONFIRM: {
            steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::APPEND, answer ? "J"_s : "N"_s));
            steps.append_array(_answer_training(answer));
            break;
        }
    }
    return steps;
}

// Z. 1310-1312 (nur JIOVAN): "J" ist die Scherzantwort und beendet die
// Aktion, "N" fuehrt erst zur eigentlichen Trainingsfrage.
TypedArray<Ref<LocationDialogueStep>> TrainingConversation::_answer_qualifier(bool answer) {
    state->pending_confirmation = false;
    if (answer) {
        _pending_rule = nullptr;
        state->selected_rule_id = ""_s;
        state->mode = TrainingConversationState::Mode::KEYWORD_INPUT;
        TypedArray<Ref<LocationDialogueStep>> steps = _answer_steps(JIOVAN_QUALIFIER_YES_LINES());
        steps.append_array(_closing_steps());
        return steps;
    }
    state->mode = TrainingConversationState::Mode::TRAINING_CONFIRM;
    state->pending_confirmation = true;
    // Z. 1312 setzt KEINE neue Sprecherkopfzeile und laesst das
    // Anfuehrungszeichen offen, weil die J/N-Antwort dahinter erscheint.
    TypedArray<Ref<LocationDialogueStep>> steps =
        _answer_steps(OFFER_LINES_BY_TRAINER().get(_trainer->id, DEFAULT_LINES()).to<Array>(), false);
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::ASK, LocationDialogueStep::ASK_YES_NO));
    return steps;
}

TypedArray<Ref<LocationDialogueStep>> TrainingConversation::_answer_training(bool answer) {
    state->pending_confirmation = false;
    state->mode = TrainingConversationState::Mode::KEYWORD_INPUT;
    Ref<TrainingRuleData> rule = _pending_rule;
    _pending_rule = nullptr;
    TypedArray<Ref<LocationDialogueStep>> steps;
    // Z. 1313: JIOVAN quittiert beide Antworten, bevor es weitergeht.
    if (_trainer->id == "jiovan"_s) {
        steps.append_array(_answer_steps(JIOVAN_ANSWER_ACK_LINES(), false));
    }
    if (!answer) {
        state->selected_rule_id = ""_s;
        Array decline = DECLINE_LINES_BY_TRAINER().get(_trainer->id, Array()).to<Array>();
        if (!decline.is_empty()) {
            if (steps.is_empty()) {
                steps.append_array(_answer_steps(decline));
            } else {
                steps.append_array(_quoted_lines(decline, false, true));
            }
        }
        steps.append_array(_closing_steps());
        return steps;
    }
    TypedArray<Ref<LocationDialogueStep>> outcome = _apply_rule(rule);
    if (steps.is_empty()) {
        steps.append(LocationDialogueStep::blank());
    }
    steps.append_array(outcome);
    return steps;
}

TypedArray<Ref<LocationDialogueStep>> TrainingConversation::_process_keyword(String keyword) {
    TypedArray<Ref<LocationDialogueStep>> steps;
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
    if (_trainer == nullptr) {
        steps.append_array(_speech_steps(DEFAULT_LINES()));
        steps.append_array(_closing_steps());
        return steps;
    }
    Ref<TrainingRuleData> direct_rule = TrainerCatalog::get_rule_for_selection_keyword(_trainer->id, keyword);
    if (direct_rule != nullptr) {
        steps.append_array(_handle_rule_selected(direct_rule));
        return steps;
    }
    if (keyword == _trainer->keyword) {
        steps.append_array(_handle_offer_keyword());
        return steps;
    }
    Dictionary flavor = FLAVOR_LINES_BY_TRAINER().get(_trainer->id, Dictionary()).to<Dictionary>();
    if (flavor.has(keyword)) {
        Array keeps_open = FLAVOR_KEEPS_QUOTE_OPEN().get(_trainer->id, Array()).to<Array>();
        steps.append_array(_speech_steps(flavor[keyword].to<Array>(), !keeps_open.has(keyword)));
        steps.append_array(_closing_steps());
        return steps;
    }
    // NAME/BERU/GESU stehen im gemeinsamen Rahmen (Z. 413/414/421) und
    // gelten fuer jeden NPC, nicht nur fuer Trainer.
    steps.append_array(_speech_steps(_flavor_lines(keyword)));
    steps.append_array(_closing_steps());
    return steps;
}

// Nur fuer ATOR erreichbar (Z. 1072-1076): die vier allgemeinen Trainer
// haben kein separates Angebots-Schluesselwort, ihr `trainer.keyword` ist
// bereits identisch mit dem einzigen `selection_keyword`.
TypedArray<Ref<LocationDialogueStep>> TrainingConversation::_handle_offer_keyword() {
    TypedArray<Ref<LocationDialogueStep>> steps;
    if (state->available_rules.is_empty()) {
        steps.append_array(_speech_steps(DEFAULT_LINES()));
        steps.append_array(_closing_steps());
        return steps;
    }
    Int point_type = state->available_rules[0]->point_type;
    Array lines = ATOR_CHOICE_LINES();
    if (_character->get_training_points(point_type) <= 0) {
        lines = _missing_points_lines();
    }
    steps.append_array(_speech_steps(lines));
    steps.append_array(_closing_steps());
    return steps;
}

TypedArray<Ref<LocationDialogueStep>> TrainingConversation::_handle_rule_selected(Ref<TrainingRuleData> rule) {
    state->selected_rule_id = rule->rule_id;
    if (!rule->confirmation_required) {
        // ATOR: die Schluesselwortwahl selbst ist die Bestaetigung
        // (Z. 1084/1086 -> 1077/1082), das Ergebnis folgt sofort.
        TypedArray<Ref<LocationDialogueStep>> steps;
        steps.append(LocationDialogueStep::blank());
        for (String header : _speaker_header_lines()) {
            steps.append(LocationDialogueStep::line(header, LocationDialogueStep::Role::HEADER));
        }
        steps.append_array(_apply_rule(rule, true));
        return steps;
    }
    _pending_rule = rule;
    state->pending_confirmation = true;
    if (_trainer->id == "jiovan"_s) {
        state->mode = TrainingConversationState::Mode::QUALIFIER_CONFIRM;
        TypedArray<Ref<LocationDialogueStep>> steps = _speech_steps(JIOVAN_QUALIFIER_LINES(), false);
        steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::ASK, LocationDialogueStep::ASK_YES_NO));
        return steps;
    }
    state->mode = TrainingConversationState::Mode::TRAINING_CONFIRM;
    Array offer = OFFER_LINES_BY_TRAINER().get(_trainer->id, DEFAULT_LINES()).to<Array>();
    TypedArray<Ref<LocationDialogueStep>> steps =
        _speech_steps(_trainer->id == "questor"_s ? Array(QUESTOR_INTRO_LINES()) : Array(offer), false);
    if (_trainer->id == "questor"_s) {
        // Z. 1104: GOSUB960 -- Seitenumbruch mitten in der Rede.
        steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::WAIT));
        steps.append_array(_quoted_lines(offer, false, false));
    }
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::ASK, LocationDialogueStep::ASK_YES_NO));
    return steps;
}

// `opens_quote` ist nur beim sofort wirkenden ATOR-Pfad noetig, wo die
// Kopfzeile direkt davor steht.
TypedArray<Ref<LocationDialogueStep>> TrainingConversation::_apply_rule(Ref<TrainingRuleData> rule, bool opens_quote) {
    Ref<TrainingRequest> request = make<TrainingRequest>();
    request->trainer_id = _trainer->id;
    request->city_id = _trainer->city_id;
    request->npc_id = _trainer->npc_id;
    request->rule_id = rule->rule_id;
    request->target_stat = rule->target_stat;
    request->current_value = _character->get_trainable_stat(rule->target_stat);
    request->combat_training_points = _character->get_training_points(TrainingPointType::Type::COMBAT);
    request->general_training_points = _character->get_training_points(TrainingPointType::Type::GENERAL);
    request->gold = _character->gold;
    request->confirmed = true;
    request->interaction_id = "%s:%s"_s % array({_trainer->city_id, _trainer->npc_id});
    Ref<TrainingResult> result = TrainingService::apply_training(request, _character, _rng);
    state->last_result = result;
    state->mode = TrainingConversationState::Mode::KEYWORD_INPUT;
    state->selected_rule_id = ""_s;
    if (!result->success) {
        Array lines = result->capped ? CAPPED_LINES_BY_TRAINER().get(_trainer->id, DEFAULT_LINES()).to<Array>() : _missing_points_lines();
        TypedArray<Ref<LocationDialogueStep>> blocked = _quoted_lines(lines, opens_quote, true);
        blocked.append_array(_closing_steps());
        return blocked;
    }
    if (_trainer->id == "jiovan"_s) {
        return _jiovan_success_steps();
    }
    TypedArray<Ref<LocationDialogueStep>> steps = _quoted_lines(
        SUCCESS_LINES_BY_TRAINER().get(_trainer->id, DEFAULT_LINES()).to<Array>(), opens_quote,
        !SUCCESS_TAIL_LINES_BY_TRAINER().has(_trainer->id));
    Ref<LocationDialogueStep> effect = LocationDialogueStep::make(
        LocationDialogueStep::Kind::EFFECT, EFFECT_TRAINING_PREFIX + TrainableStat::to_string_value(rule->target_stat));
    if (SUCCESS_TAIL_LINES_BY_TRAINER().has(_trainer->id)) {
        // Z. 1114/1117: zwischen den beiden Bloecken laufen Klang und
        // Rahmenblitz; im Text bleibt davon eine Leerzeile.
        steps.append(LocationDialogueStep::blank());
        steps.append(effect);
        steps.append(LocationDialogueStep::wait_for_sound_loop());
        steps.append(StatusPanelHold::show_values_step());  // Z. 1116
        steps.append_array(_quoted_lines(SUCCESS_TAIL_LINES_BY_TRAINER()[_trainer->id].to<TypedArray<String>>(), false, true));
    } else {
        // Ator (Z. 1079-1081) und Arnold (Z. 1161-1164) haben keinen zweiten
        // Textblock -- dort steht die Uebung HINTER dem Satz und direkt vor
        // der Rueckkehr zur Eingabe.
        steps.append(effect);
        steps.append(LocationDialogueStep::wait_for_sound_loop());
        steps.append(StatusPanelHold::show_values_step());  // Z. 1081/1166
    }
    steps.append_array(_closing_steps());
    return steps;
}

// Z. 1320-1322: zwei gelbe Zwischenzeilen ohne Anfuehrungszeichen, danach
// eine neue Sprecherkopfzeile. Vor ihr stehen ZWEI Leerzeilen: Z. 1322
// beginnt mit einem eigenen `SYS5681`, und `GOSUB800` setzt ueber Z. 999
// noch zwei dazu (Abweichung Nr. 326, am Original gemessen).
TypedArray<Ref<LocationDialogueStep>> TrainingConversation::_jiovan_success_steps() {
    TypedArray<Ref<LocationDialogueStep>> steps;
    for (Int index = 0, index_end = JIOVAN_SUCCESS_NARRATION().size(); index < index_end; ++index) {
        steps.append(LocationDialogueStep::blank());
        steps.append(LocationDialogueStep::line(JIOVAN_SUCCESS_NARRATION()[index], LocationDialogueStep::Role::NARRATOR));
        steps.append(LocationDialogueStep::delay(JIOVAN_NARRATION_PAUSES()[index]));
    }
    steps.append(StatusPanelHold::show_values_step());  // Z. 1321
    steps.append(LocationDialogueStep::blank());
    steps.append_array(_speech_steps(JIOVAN_SUCCESS_LINES()));
    steps.append_array(_closing_steps());
    return steps;
}

// --- Originaltexte je Trainer (siehe docs/training_system_analysis.md) ---

// Nur die Ergaenzungen, die der Trainer SELBST kennt -- ohne Rueckfallweg
// und ohne Vorgabe. Alles Weitere entscheidet
// `ServiceKeywordFallback.echo_step()`.
String TrainingConversation::_own_echo(String keyword) {
    Dictionary trainer_echoes = _trainer != nullptr ? ECHOES_BY_TRAINER().get(_trainer->id, Dictionary()).to<Dictionary>() : Dictionary();
    if (trainer_echoes.has(keyword)) {
        return to_string(trainer_echoes[keyword]);
    }
    if (SHARED_ECHOES().has(keyword)) {
        return SHARED_ECHOES()[keyword].to<String>();
    }
    return ""_s;
}

String TrainingConversation::_echo_for(String keyword) {
    String own = _own_echo(keyword);
    if (!own.is_empty()) {
        return own;
    }
    // Die Wortergaenzung kann auch aus einer Verteilerregel kommen
    // (Abweichung Nr. 149). In der Referenzauflage ergaenzte `RAST` zu
    // `ULLAH`; seit Nr. 171 heisst das Wort OPEC und ergaenzt nichts.
    String from_rules = _fallback_echo(keyword);
    if (!from_rules.is_empty()) {
        return from_rules;
    }
    return DEFAULT_ECHO;
}

Array TrainingConversation::_greeting_lines() {
    return GREETING_LINES_BY_TRAINER().get(_trainer->id, array({"DU SPRICHST"_s, "JEMANDEN"_s, "AN."_s})).to<Array>();
}

TypedArray<String> TrainingConversation::_speaker_header_lines() {
    return array_of<String>({"DER %s"_s % to_string(SPEAKER_ROLE_BY_TRAINER().get(_trainer->id, _trainer->title.to_upper())), "SAGT:"_s});
}

Array TrainingConversation::_missing_points_lines() {
    return MISSING_POINTS_LINES_BY_TRAINER().get(_trainer->id, MISSING_POINTS_LINES()).to<Array>();
}

Array TrainingConversation::_flavor_lines(String keyword) {
    if (keyword == "GOLD"_s) {
        // Z. 403/1016: `GOLD` beantwortet JEDE Rolle mit demselben Satz.
        return GenericNpcReplyCatalog::GOLD_LINES();
    } else if (keyword == "NAME"_s) {
        return array({NAME_INTRO_LINE, _trainer->display_name.to_upper()});
    } else if (keyword == "BERU"_s) {
        return PROFESSION_LINES_BY_TRAINER().get(_trainer->id, DEFAULT_LINES()).to<Array>();
    } else if (keyword == "GESU"_s) {
        return HEALTH_LINES_BY_TRAINER().get(_trainer->id, DEFAULT_LINES()).to<Array>();
    }
    // Kein eigenes Wort -- erst den Verteiler fragen (Abweichung Nr. 149).
    TypedArray<String> from_rules = _fallback_lines(keyword);
    if (!from_rules.is_empty()) {
        return from_rules;
    }
    return DEFAULT_LINES();
}

// Z. 880-896/897-898: Abschiedssatz, dann der gelbe Erzaehlertext.
TypedArray<Ref<LocationDialogueStep>> TrainingConversation::_farewell_steps() {
    is_active = false;
    state->mode = TrainingConversationState::Mode::CLOSED;
    state->completed = true;
    state->pending_confirmation = false;
    _pending_rule = nullptr;
    Array lines =
        _trainer != nullptr ? FAREWELL_LINES_BY_TRAINER().get(_trainer->id, array({"LEBE WOHL"_s})).to<Array>() : array({"LEBE WOHL"_s});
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
TypedArray<Ref<LocationDialogueStep>> TrainingConversation::_speech_steps(Array lines, bool closes_quote) {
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
TypedArray<Ref<LocationDialogueStep>> TrainingConversation::_answer_steps(Array lines, bool closes_quote) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    steps.append(LocationDialogueStep::blank());
    steps.append_array(_quoted_lines(lines, false, closes_quote));
    return steps;
}

TypedArray<Ref<LocationDialogueStep>> TrainingConversation::_quoted_lines(Array lines, bool opens_quote, bool closes_quote) {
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
// Schluesselwortabfrage (`GOTO400`).
TypedArray<Ref<LocationDialogueStep>> TrainingConversation::_closing_steps() {
    TypedArray<Ref<LocationDialogueStep>> steps;
    steps.append(LocationDialogueStep::blank());
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::PROMPT));
    return steps;
}

// --- Rueckfallweg in den Schluesselwortverteiler (Abweichung Nr. 149) ---
//
// Das Original hat pro NPC EINEN Verteiler (Z. 400-449); das
// Trainergespraech ist darin nur ein Zweig. Diese Klasse ersetzt den
// Verteiler, weil `CityController` sie vor ihm abfaengt -- deshalb fragt
// sie ihn hier fuer jedes Wort, das sie selbst nicht kennt, bevor sie mit
// "DAZU KANN ICH DIR NICHTS SAGEN." antwortet.
//
// Belegfall: `twng` Z. 412 `IFN$="OPEC"GOTO1120` -- der einzige
// Verteilerzweig aller acht Stadttreiber OHNE `IFH=`-Bedingung. Er gilt
// damit auch fuer diese Rolle. Siehe ServiceKeywordFallback.
String TrainingConversation::_fallback_location_id() {
    return _trainer != nullptr ? _trainer->city_id : ""_s;
}

String TrainingConversation::_fallback_npc_id() {
    return _trainer != nullptr ? _trainer->npc_id : ""_s;
}

TypedArray<String> TrainingConversation::_fallback_lines(String keyword) {
    return ServiceKeywordFallback::lines_for(_fallback_location_id(), _fallback_npc_id(), keyword);
}

String TrainingConversation::_fallback_echo(String keyword) {
    return ServiceKeywordFallback::echo_for(_fallback_location_id(), _fallback_npc_id(), keyword);
}

static const ClassBinder<TrainingConversation> binder_TrainingConversation(
    "TrainingConversation", "res://scripts/training/training_conversation.gd", [](ClassInfo& c) {
        c.field("is_active", &TrainingConversation::is_active);
        c.field("input_buffer", &TrainingConversation::input_buffer);
        c.field("state", &TrainingConversation::state);
        c.field("_rng", &TrainingConversation::_rng);
        c.method("start", &TrainingConversation::start);
        c.method("handle_letter", &TrainingConversation::handle_letter);
        c.method("handle_enter", &TrainingConversation::handle_enter);
        c.method("can_say_farewell", &TrainingConversation::can_say_farewell);
        c.method("abort_farewell", &TrainingConversation::abort_farewell);
        c.method("abort", &TrainingConversation::abort);
    });

}  // namespace ddd
