#include "game/locations/cerfax_conversation.h"

#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/dialogue/location_dialogue_step.h"
#include "game/dialogue/status_panel_hold.h"

namespace ddd {

void CerfaxConversation::_init(Ref<CerfaxDialogueData> dialogue, Ref<GameStateData> game_state, Ref<RandomNumberGenerator> rng) {
    _dialogue = dialogue;
    _game_state = game_state;
    _rng = rng != nullptr ? rng : make<RandomNumberGenerator>();
}

// Beginnt das Gespraech (ddd.twnb.prg Zeilen 400-410). Original: 50%
// Zufallschance auf die direkte Kurzantwort ("ICH BIN CERFAX."), sonst wird
// sofort die Schluesselwort-Eingabe erwartet.
TypedArray<Ref<LocationDialogueStep>> CerfaxConversation::start() {
    is_active = true;
    is_awaiting_yes_no = false;
    input_buffer = ""_s;
    _pending_topic = nullptr;
    TypedArray<Ref<LocationDialogueStep>> steps;
    for (String line : _dialogue->greeting_lines) {
        steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::LINE, line, LocationDialogueStep::Role::GREETING));
    }
    // Original Z. 401: die Magie-Empfaenglichkeit wird VOR der 50%-Kurzantwort
    // geprueft und ersetzt sie -- Z. 1006 springt direkt auf 442 (Leerzeile +
    // Schluesselwortabfrage).
    TypedArray<Ref<LocationDialogueStep>> receptivity_steps = _magic_receptivity_steps();
    if (!receptivity_steps.is_empty()) {
        steps.append_array(receptivity_steps);
        steps.append_array(_closing_steps(false));
        return steps;
    }
    if (_rng->randf() < _dialogue->quick_answer_chance) {
        Ref<CerfaxDialogueData::Topic> quick_topic = _dialogue->get_topic(_dialogue->quick_answer_keyword);
        if (quick_topic != nullptr) {
            steps.append_array(_speech_steps(quick_topic->pages));
            steps.append_array(_closing_steps(false));
            return steps;
        }
    }
    // KEINE Leerzeile vor "DEIN BEGEHR?" -- und das ist hier richtig: `twnb`
    // Z. 900 beginnt mit einem einzelnen `SYS5681` statt mit `GOSUB999`
    // (= `SYS5681:SYS5681`) wie twnc-twnl/twno. Die Druidenhuette ist der
    // einzige Ort ohne diese Leerzeile; die Leerzeile hinter einer Antwort
    // entsteht hier aus Z. 442 `SYS5681` PLUS dem `SYS5681` aus Z. 900
    // (`_closing_steps`). Siehe docs/city_dialogue_greeting_blank_line_analysis.md.
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::PROMPT));
    return steps;
}

TypedArray<Ref<LocationDialogueStep>> CerfaxConversation::handle_letter(String letter) {
    TypedArray<Ref<LocationDialogueStep>> empty;
    if (!is_active || is_awaiting_yes_no) {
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

void CerfaxConversation::handle_backspace() {
    if (!is_active || is_awaiting_yes_no) {
        return;
    }
    if (input_buffer.length() > 0) {
        input_buffer = input_buffer.substr(0, input_buffer.length() - 1);
    }
}

// Original: Enter mit leerem Eingabepuffer sendet "WIED" und schreibt dieses
// Wort selbst in die Eingabezeile (ddd.twnb.prg Zeile 910). Enter mit
// unvollstaendiger, aber nicht leerer Eingabe hat im Original keine Wirkung.
TypedArray<Ref<LocationDialogueStep>> CerfaxConversation::handle_enter() {
    TypedArray<Ref<LocationDialogueStep>> steps;
    if (!is_active || is_awaiting_yes_no) {
        return steps;
    }
    if (input_buffer.length() != 0) {
        return steps;
    }
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::APPEND, EMPTY_INPUT_KEYWORD));
    steps.append_array(_process_keyword(EMPTY_INPUT_KEYWORD));
    return steps;
}

// Original ddd.twnb.prg Zeile 971: der getippte Buchstabe erscheint hinter
// der Frage, danach folgt die Antwort ohne erneute Sprecher-Kopfzeile.
TypedArray<Ref<LocationDialogueStep>> CerfaxConversation::handle_yes_no(bool answer) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    if (!is_awaiting_yes_no || _pending_topic == nullptr) {
        return steps;
    }
    Ref<CerfaxDialogueData::Topic> topic = _pending_topic;
    is_awaiting_yes_no = false;
    _pending_topic = nullptr;
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::APPEND, answer ? "J"_s : "N"_s));
    bool triggers_heal = !answer && topic->no_triggers_heal;
    if (triggers_heal) {
        _game_state->status_values_held = true;
        _game_state->heal_player();
        heal_triggered.emit();
    }
    steps.append_array(_answer_steps(answer ? topic->yes_pages : topic->no_pages));
    steps.append_array(_closing_steps(triggers_heal));
    return steps;
}

TypedArray<Ref<LocationDialogueStep>> CerfaxConversation::_process_keyword(String keyword) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    // Original Z. 410: mit 5 % Wahrscheinlichkeit ignoriert der Druide das
    // eingegebene Wort und verabschiedet sich (Sprung auf dieselbe Antwort wie
    // "WIED", nur mit einem Leerzeichen statt "ERSEHEN." als Ergaenzung).
    if (_rng->randf() < _dialogue->abort_chance) {
        steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::APPEND, _dialogue->abort_echo));
        Ref<CerfaxDialogueData::Topic> farewell = _dialogue->get_topic(EMPTY_INPUT_KEYWORD);
        if (farewell != nullptr) {
            steps.append_array(_speech_steps(farewell->pages));
        }
        is_active = false;
        steps.append_array(_closing_steps(false));
        return steps;
    }
    if (_dialogue->is_insult(keyword)) {
        steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::APPEND, _dialogue->insult_echo));
        steps.append_array(_speech_steps(_dialogue->insult_pages));
        steps.append_array(_closing_steps(false));
        return steps;
    }
    Ref<CerfaxDialogueData::Topic> topic = _dialogue->get_topic(keyword);
    if (topic == nullptr) {
        steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::APPEND, _dialogue->default_echo));
        steps.append_array(_speech_steps(_dialogue->default_pages));
        steps.append_array(_closing_steps(false));
        return steps;
    }
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::APPEND, topic->echo));
    steps.append_array(_speech_steps(topic->pages));
    if (topic->has_yes_no) {
        is_awaiting_yes_no = true;
        _pending_topic = topic;
        steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::ASK));
        return steps;
    }
    if (topic->triggers_heal) {
        _game_state->status_values_held = true;
        _game_state->heal_player();
        heal_triggered.emit();
    }
    if (topic->ends_conversation) {
        is_active = false;
    }
    steps.append_array(_closing_steps(topic->triggers_heal));
    return steps;
}

// Original Z. 401/1000-1006: liegt `Stufe * 25 - 26` ueber dem aktuellen
// Astralmaximum, hebt Cerfax es ungefragt an. Die Zustandsaenderung geschieht
// hier (analog zur Heilung), der Bildschirmeffekt kommt als eigener Schritt
// danach -- das Original spielt ihn erst nach der Textausgabe ab.
TypedArray<Ref<LocationDialogueStep>> CerfaxConversation::_magic_receptivity_steps() {
    TypedArray<Ref<LocationDialogueStep>> steps;
    if (_dialogue->magic_receptivity_pages.is_empty()) {
        return steps;
    }
    Ref<CharacterData> character = _game_state != nullptr ? _game_state->character : Ref<CharacterData>(nullptr);
    if (character == nullptr) {
        return steps;
    }
    Int new_maximum = _dialogue->magic_receptivity_for_level(character->level);
    if (new_maximum <= character->astral_energy_max) {
        return steps;
    }
    TypedArray<PackedStringArray> pages;
    for (PackedStringArray page : _dialogue->magic_receptivity_pages) {
        PackedStringArray filled;
        for (String line : page) {
            filled.append(line.replace(LEVEL_PLACEHOLDER, str(character->level)));
        }
        pages.append(filled);
    }
    steps.append_array(_speech_steps(pages));
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::EFFECT, EFFECT_MAGIC));
    steps.append(LocationDialogueStep::wait_for_sound_loop());
    steps.append(StatusPanelHold::show_values_step());  // Z. 1006
    _game_state->status_values_held = true;
    _game_state->raise_magic_receptivity(new_maximum);
    magic_receptivity_raised.emit(new_maximum);
    return steps;
}

// Original Z. 280-294: die Katzen sind ebenfalls ansprechbar. Anders als beim
// Druiden gibt es keine Schluesselwortabfrage -- ein zufaelliger Laut, dann
// zurueck in die Bewegungsschleife. Statisch, weil dafuer keine
// Gespraechssitzung noetig ist.
TypedArray<Ref<LocationDialogueStep>> CerfaxConversation::build_cat_steps(
    Ref<CerfaxDialogueData> dialogue, Ref<RandomNumberGenerator> rng) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    if (dialogue == nullptr || dialogue->cat_sounds.is_empty()) {
        return steps;
    }
    for (String line : dialogue->cat_greeting_lines) {
        steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::LINE, line, LocationDialogueStep::Role::GREETING));
    }
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::BLANK));
    steps.append(
        LocationDialogueStep::make(LocationDialogueStep::Kind::LINE, dialogue->cat_speaker_header, LocationDialogueStep::Role::HEADER));
    String sound = dialogue->cat_sounds[rng->randi_range(0, dialogue->cat_sounds.size() - 1)];
    steps.append(
        LocationDialogueStep::make(
            LocationDialogueStep::Kind::LINE, "%s%s!%s"_s % array({QUOTE_GLYPH, sound, QUOTE_GLYPH}), LocationDialogueStep::Role::SPEECH));
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::BLANK));
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::END));
    return steps;
}

// Original GOSUB950/952: erst ein NPC-Zyklus (`GOSUB300`, die Katzen ziehen
// auch waehrend des Gespraechs weiter), dann Leerzeile, gelbe
// Sprecher-Kopfzeile und die Rede in Hellgruen -- die erste Zeile beginnt mit
// dem Anfuehrungszeichen. Zwischen zwei Seiten steht der Wartepunkt GOSUB960.
TypedArray<Ref<LocationDialogueStep>> CerfaxConversation::_speech_steps(TypedArray<PackedStringArray> pages) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    if (pages.is_empty()) {
        return steps;
    }
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::NPC_TURN));
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::BLANK));
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::LINE, SPEAKER_HEADER, LocationDialogueStep::Role::HEADER));
    steps.append_array(_page_steps(pages, QUOTE_GLYPH));
    return steps;
}

// Original Zeile 971 (`GOSUB999`) + Antworttext: eine Leerzeile, dann die
// Antwort -- ohne erneute Kopfzeile und ohne oeffnendes Anfuehrungszeichen.
TypedArray<Ref<LocationDialogueStep>> CerfaxConversation::_answer_steps(TypedArray<PackedStringArray> pages) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    if (pages.is_empty()) {
        return steps;
    }
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::BLANK));
    steps.append_array(_page_steps(pages, ""_s));
    return steps;
}

TypedArray<Ref<LocationDialogueStep>> CerfaxConversation::_page_steps(TypedArray<PackedStringArray> pages, String first_line_prefix) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    String prefix = first_line_prefix;
    for (Int page_index = 0, page_index_end = pages.size(); page_index < page_index_end; ++page_index) {
        if (page_index > 0) {
            steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::WAIT));
        }
        for (String line : pages[page_index]) {
            steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::LINE, prefix + line, LocationDialogueStep::Role::SPEECH));
            prefix = ""_s;
        }
    }
    return steps;
}

// Original Zeile 442 (`SYS5681:GOTO410`) bzw. Zeile 452 (`SYS5681:GOTO100`):
// nach jeder Antwort folgt eine Leerzeile und danach entweder die naechste
// Schluesselwortabfrage oder -- bei beendetem Gespraech -- die
// Bewegungsschleife. Der Heilungseffekt (Z. 510-516) laeuft im Original
// NACH der Textausgabe, deshalb steht er hier vor dem Abschluss.
TypedArray<Ref<LocationDialogueStep>> CerfaxConversation::_closing_steps(bool with_heal_effect) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    if (with_heal_effect) {
        steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::EFFECT, EFFECT_HEAL));
        steps.append(LocationDialogueStep::wait_for_sound_loop());
        steps.append(StatusPanelHold::show_values_step());  // Z. 516
    }
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::BLANK));
    steps.append(LocationDialogueStep::make(!is_active ? LocationDialogueStep::Kind::END : LocationDialogueStep::Kind::PROMPT));
    return steps;
}

static const ClassBinder<CerfaxConversation> binder_CerfaxConversation(
    "CerfaxConversation", "res://scripts/locations/cerfax_conversation.gd", [](ClassInfo& c) {
        c.field("is_active", &CerfaxConversation::is_active);
        c.field("input_buffer", &CerfaxConversation::input_buffer);
        c.field("_rng", &CerfaxConversation::_rng);
        c.method("start", &CerfaxConversation::start);
        c.method("handle_letter", &CerfaxConversation::handle_letter);
        c.method("handle_enter", &CerfaxConversation::handle_enter);
    });

}  // namespace ddd
