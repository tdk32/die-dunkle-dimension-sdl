#include "game/fire_castle/fire_castle_conversation.h"

#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/dialogue/location_dialogue_step.h"
#include "game/quests/game_flag_state.h"

namespace ddd {

const String& FireCastleConversation::QUOTE_GLYPH() {
    static const String value = LocationDialogueStep::QUOTE_GLYPH;
    return value;
}

// `conditions` bildet die Original-PEEKs ab, die das Gespraech liest:
// `kroloc_alive` (Z. 405 `PEEK(49359)=.`), `fire_lizard_present`
// (Z. 408 `PEEK(7153)=18`), `has_fire_ring` (Z. 2200 `PEEK(49348)`),
// `fire_lizard_taken` (Z. 2290 `PEEK(49161)<255`).
void FireCastleConversation::_init(
    Ref<FireCastleDialogueData> dialogue, String npc_role, Ref<GameStateData> game_state, Dictionary conditions,
    Ref<RandomNumberGenerator> rng) {
    _dialogue = dialogue;
    role = npc_role;
    _game_state = game_state;
    _conditions = conditions;
    _rng = rng != nullptr ? rng : make<RandomNumberGenerator>();
}

// Beginnt das Gespraech. Der Original-Anredetext ("DU SPRICHST ... AN.",
// Z. 280-297) steht im Controller, weil er auch ohne Gespraech gebraucht
// wird -- hier beginnt alles danach.
TypedArray<Ref<LocationDialogueStep>> FireCastleConversation::start() {
    is_active = true;
    is_awaiting_yes_no = false;
    input_buffer = ""_s;
    _pending_topic = nullptr;
    _pending_scene = nullptr;
    if (role == FireCastleDialogueData::ROLE_FIRE_DEMON) {
        return _start_fulgar();
    }
    // Z. 298: `IFRND(TI)<.5GOTO400` -- mit 50 % Wahrscheinlichkeit stellt
    // sich der Diener zuerst ungefragt vor (Z. 820), sonst kommt sofort die
    // Schluesselwortabfrage.
    TypedArray<Ref<LocationDialogueStep>> steps;
    if (_rng->randf() < _dialogue->self_intro_chance) {
        Ref<FireCastleDialogueData::Topic> intro = _dialogue->find_topic(_dialogue->self_intro_keyword, role, _conditions);
        if (intro != nullptr) {
            steps.append_array(_speech_steps(intro->pages));
            steps.append_array(_closing_steps());
            return steps;
        }
    }
    // Z. 297 -> 400 -> 900 `GOSUB999` (= `SYS5681:SYS5681`): zwischen der
    // Anrede und "DEIN BEGEHR?" steht eine Leerzeile, genauso wie hinter
    // jeder Antwort. Am Original in VICE gemessen, siehe
    // docs/city_dialogue_greeting_blank_line_analysis.md.
    steps.append_array(_closing_steps());
    return steps;
}

TypedArray<Ref<LocationDialogueStep>> FireCastleConversation::handle_letter(String letter) {
    TypedArray<Ref<LocationDialogueStep>> empty;
    if (!is_active || is_awaiting_yes_no || role == FireCastleDialogueData::ROLE_FIRE_DEMON) {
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

void FireCastleConversation::handle_backspace() {
    if (!is_active || is_awaiting_yes_no) {
        return;
    }
    if (input_buffer.length() > 0) {
        input_buffer = input_buffer.substr(0, input_buffer.length() - 1);
    }
}

// Z. 910: Enter mit leerem Puffer sendet "WIED" und schreibt das Wort selbst
// in die Eingabezeile. Enter mit unvollstaendiger Eingabe hat keine Wirkung.
TypedArray<Ref<LocationDialogueStep>> FireCastleConversation::handle_enter() {
    TypedArray<Ref<LocationDialogueStep>> steps;
    if (!is_active || is_awaiting_yes_no || role == FireCastleDialogueData::ROLE_FIRE_DEMON) {
        return steps;
    }
    if (input_buffer.length() != 0) {
        return steps;
    }
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::APPEND, EMPTY_INPUT_KEYWORD));
    steps.append_array(_process_keyword(EMPTY_INPUT_KEYWORD));
    return steps;
}

// Z. 971: die gedrueckte Taste erscheint hinter der Frage, danach folgt die
// Antwort ohne erneute Sprecherkopfzeile und ohne oeffnendes
// Anfuehrungszeichen.
TypedArray<Ref<LocationDialogueStep>> FireCastleConversation::handle_yes_no(bool answer) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    if (!is_awaiting_yes_no) {
        return steps;
    }
    is_awaiting_yes_no = false;
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::APPEND, answer ? "J"_s : "N"_s));
    if (_pending_scene != nullptr) {
        Ref<FireCastleDialogueData::Scene> scene = _pending_scene;
        _pending_scene = nullptr;
        String next_id = answer ? scene->yes_scene : scene->no_scene;
        steps.append_array(_enter_scene(next_id, SceneTransition::AFTER_ANSWER));
        return steps;
    }
    Ref<FireCastleDialogueData::Topic> topic = _pending_topic;
    _pending_topic = nullptr;
    if (topic == nullptr) {
        return steps;
    }
    steps.append_array(_answer_steps(answer ? topic->yes_pages : topic->no_pages));
    steps.append_array(_closing_steps());
    return steps;
}

// --- Schluesselwortsystem der Diener -----------------------------------------

TypedArray<Ref<LocationDialogueStep>> FireCastleConversation::_process_keyword(String keyword) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    // Z. 400: mit 5 % Wahrscheinlichkeit ignoriert der NPC das eingegebene
    // Wort und verabschiedet sich (Sprung auf dieselbe Antwort wie "WIED",
    // nur mit einem Leerzeichen statt "ERSEHEN." als Ergaenzung).
    if (_rng->randf() < _dialogue->abort_chance) {
        steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::APPEND, _dialogue->abort_echo));
        Ref<FireCastleDialogueData::Topic> farewell = _dialogue->find_topic(_dialogue->farewell_keyword, role, _conditions);
        if (farewell != nullptr) {
            steps.append_array(_speech_steps(farewell->pages));
        }
        is_active = false;
        steps.append_array(_closing_steps());
        return steps;
    }
    if (_dialogue->is_insult(keyword)) {
        steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::APPEND, _dialogue->insult_echo));
        steps.append_array(_speech_steps(_dialogue->insult_pages));
        steps.append_array(_closing_steps());
        return steps;
    }
    Ref<FireCastleDialogueData::Topic> topic = _dialogue->find_topic(keyword, role, _conditions);
    if (topic == nullptr) {
        steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::APPEND, _dialogue->default_echo));
        steps.append_array(_speech_steps(_dialogue->default_pages));
        steps.append_array(_closing_steps());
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
    if (topic->ends_conversation) {
        is_active = false;
    }
    steps.append_array(_closing_steps());
    return steps;
}

// --- FULGARs Szene -----------------------------------------------------------

// Z. 2000-2004: Begruessung mit dem Charakternamen, danach entscheidet der
// Zustand ueber den Einstieg -- Auftrag (Kroloc lebt), Belohnung
// (Kroloc besiegt, kein Ring) oder eine der beiden Begruessungsvarianten
// mit Ring.
TypedArray<Ref<LocationDialogueStep>> FireCastleConversation::_start_fulgar() {
    TypedArray<Ref<LocationDialogueStep>> steps;
    steps.append_array(_speaker_header_steps());
    steps.append_array(_page_steps(_fulgar_greeting_pages(), QUOTE_GLYPH(), false, LocationDialogueStep::Role::SPEECH));
    steps.append_array(_enter_scene(_fulgar_entry_scene_id(), SceneTransition::NONE));
    return steps;
}

TypedArray<PackedStringArray> FireCastleConversation::_fulgar_greeting_pages() {
    String name = ""_s;
    if (_game_state != nullptr && _game_state->character != nullptr) {
        name = _game_state->character->character_name;
    }
    TypedArray<PackedStringArray> pages;
    for (PackedStringArray page : _dialogue->fulgar_greeting_pages) {
        PackedStringArray filled;
        for (String line : page) {
            filled.append(line.replace(_dialogue->fulgar_name_placeholder, name));
        }
        pages.append(filled);
    }
    return pages;
}

// Z. 2004 (`IFPEEK(49359)GOTO2200`), Z. 2200 (`IFPEEK(49348)GOTO2290`) und
// Z. 2290 (`IFPEEK(49161)<255GOTO2400`).
String FireCastleConversation::_fulgar_entry_scene_id() {
    if (truthy(_conditions.get("kroloc_alive"_s, true))) {
        return to_string(_dialogue->fulgar_entry.get("kroloc_alive"_s, ""_s));
    }
    if (!truthy(_conditions.get("has_fire_ring"_s, false))) {
        return to_string(_dialogue->fulgar_entry.get("reward_pending"_s, ""_s));
    }
    if (truthy(_conditions.get("fire_lizard_taken"_s, false))) {
        return to_string(_dialogue->fulgar_entry.get("reward_done_lizard_taken"_s, ""_s));
    }
    return to_string(_dialogue->fulgar_entry.get("reward_done_lizard_home"_s, ""_s));
}

// Betritt eine Szene und arbeitet alle `next`-Folgeszenen ab, bis eine Frage
// oder das Ende erreicht ist.
TypedArray<Ref<LocationDialogueStep>> FireCastleConversation::_enter_scene(String scene_id, Int transition) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    Int current_transition = transition;
    String next_id = scene_id;
    while (!next_id.is_empty()) {
        Ref<FireCastleDialogueData::Scene> scene = _dialogue->get_scene(next_id);
        if (scene == nullptr) {
            break;
        }
        current_scene_id = scene->id;
        _apply_effects(scene);
        Int line_role = scene->narrator ? LocationDialogueStep::Role::NARRATOR : LocationDialogueStep::Role::SPEECH;
        if (scene->header) {
            // Z. 2212: erneutes GOSUB800 -- Seitenumbruch, ZWEI Leerzeilen,
            // Sprecherkopfzeile und ein frisch geoeffnetes
            // Anfuehrungszeichen.
            //
            //     2212 ...:GOSUB960:GOSUB800:PRINT"DIES IST EIN{13}"
            //      800 GOSUB999:PRINT"{9E}DER ";
            //      999 SYS5681:SYS5681:RETURN
            //
            // `GOSUB800` faengt ueber `GOSUB999` mit ZWEI `SYS5681` an; hinter
            // Z. 960 (die selbst auf `SYS5681` endet) bleiben dadurch zwei
            // Zeilen leer. Eine davon liefert `_speaker_header_steps()`, die
            // zweite steht hier -- Abweichung Nr. 270. Bis zum 2026-09-07 kam
            // sie aus dem bedingungslosen `push_blank_line()` des
            // Ortscontrollers; die Stelle sah damit richtig aus und war
            // trotzdem nur zufaellig richtig.
            steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::WAIT));
            steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::BLANK));
            steps.append_array(_speaker_header_steps());
            steps.append_array(_page_steps(scene->pages, QUOTE_GLYPH(), false, line_role, scene->page_break_blank_lines));
        } else if (current_transition == SceneTransition::AFTER_ANSWER) {
            steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::BLANK));
            steps.append_array(_page_steps(scene->pages, ""_s, false, line_role, scene->page_break_blank_lines));
        } else {
            steps.append_array(_page_steps(
                scene->pages, ""_s, current_transition == SceneTransition::PAGE_BREAK, line_role, scene->page_break_blank_lines));
        }
        if (scene->has_yes_no) {
            is_awaiting_yes_no = true;
            _pending_scene = scene;
            steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::ASK));
            return steps;
        }
        if (scene->ends_conversation) {
            is_active = false;
            steps.append_array(_closing_steps());
            return steps;
        }
        next_id = scene->next_scene;
        current_transition = SceneTransition::PAGE_BREAK;
    }
    // Sicherheitsnetz: eine Szene ohne Frage, Ende und Folgeszene beendet das
    // Gespraech, statt es haengen zu lassen.
    is_active = false;
    steps.append_array(_closing_steps());
    return steps;
}

// Z. 2222 (`POKE49348,1`) und Z. 2238 (`Z=-500:GOSUB9004`).
void FireCastleConversation::_apply_effects(Ref<FireCastleDialogueData::Scene> scene) {
    if (scene->effects.is_empty() || _game_state == nullptr) {
        return;
    }
    bool changed = false;
    for (String effect : scene->effects) {
        if (effect == FireCastleDialogueData::EFFECT_GRANT_FIRE_RING) {
            if (_game_state->game_flag_state != nullptr) {
                _game_state->game_flag_state->set_flag(FireCastleDialogueData::FIRE_RING_FLAG, true);
                _conditions.set("has_fire_ring"_s, true);
                changed = true;
            }
        } else if (effect == FireCastleDialogueData::EFFECT_GRANT_500_GOLD) {
            if (_game_state->character != nullptr) {
                _game_state->character->gold += GOLD_REWARD;
                changed = true;
            }
        }
    }
    if (changed) {
        character_state_changed.emit();
    }
}

// --- gemeinsame Bausteine ----------------------------------------------------

// Z. 800-819 (`GOSUB800`): Leerzeile, gelbe Sprecherkopfzeile in zwei Zeilen
// ("DER WÄCHTER" / "SAGT:"), danach beginnt die Rede in Hellgruen mit dem
// oeffnenden Anfuehrungszeichen.
TypedArray<Ref<LocationDialogueStep>> FireCastleConversation::_speaker_header_steps() {
    TypedArray<Ref<LocationDialogueStep>> steps;
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::BLANK));
    for (String line : _dialogue->speaker_header_lines(role)) {
        steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::LINE, line, LocationDialogueStep::Role::HEADER));
    }
    return steps;
}

// Eine vollstaendige Antwort eines Dieners: Kopfzeile und Rede.
//
// KORRIGIERT 2026-08-21 (Abweichung Nr. 141): hier stand "erst ein
// Wachenzyklus (die Wachen ziehen auch waehrend des Gespraechs weiter)".
// Das stimmt fuer die Druidenhuette (`twnb` Z. 950 `GOSUB300`), nicht fuer
// Burg Fulgar: `twno` Z. 800 ist `GOSUB999:PRINT"{9E}DER ";` und sonst
// nichts, und `GOSUB7` steht in diesem Treiber genau einmal -- in Z. 100.
// Der NPC_TURN-Schritt bleibt in der Folge stehen, sein Haken ist jetzt
// leer (FireCastleController._process_conversation_npc_turn()).
TypedArray<Ref<LocationDialogueStep>> FireCastleConversation::_speech_steps(TypedArray<PackedStringArray> pages) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    if (pages.is_empty()) {
        return steps;
    }
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::NPC_TURN));
    steps.append_array(_speaker_header_steps());
    steps.append_array(_page_steps(pages, QUOTE_GLYPH(), false, LocationDialogueStep::Role::SPEECH));
    return steps;
}

// Z. 971 + Antworttext: eine Leerzeile, dann die Antwort -- ohne erneute
// Kopfzeile und ohne oeffnendes Anfuehrungszeichen.
TypedArray<Ref<LocationDialogueStep>> FireCastleConversation::_answer_steps(TypedArray<PackedStringArray> pages) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    if (pages.is_empty()) {
        return steps;
    }
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::BLANK));
    steps.append_array(_page_steps(pages, ""_s, false, LocationDialogueStep::Role::SPEECH));
    return steps;
}

// `leading_wait` setzt vor die erste Seite einen zusaetzlichen
// Seitenumbruch -- so erreicht das Original jede Folgeszene (`GOSUB960` am
// Anfang von Z. 2100/2208).
TypedArray<Ref<LocationDialogueStep>> FireCastleConversation::_page_steps(
    TypedArray<PackedStringArray> pages, String first_line_prefix, bool leading_wait, Int line_role, Dictionary page_break_blank_lines) {
    TypedArray<Ref<LocationDialogueStep>> steps;
    String prefix = first_line_prefix;
    for (Int page_index = 0, page_index_end = pages.size(); page_index < page_index_end; ++page_index) {
        if (page_index > 0 || leading_wait) {
            steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::WAIT));
            // Abweichung Nr. 270: nur wo die fortsetzende Originalzeile mit
            // einem eigenen `SYS5681` anfaengt (in `twno` einzig Z. 2042).
            for (Int _index = 0, index_end = to_int(page_break_blank_lines.get(page_index, 0)); _index < index_end; ++_index) {
                steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::BLANK));
            }
        }
        for (String line : pages[page_index]) {
            steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::LINE, prefix + line, line_role));
            prefix = ""_s;
        }
    }
    return steps;
}

// Z. 442 (`SYS5681:GOTO400`) bzw. Z. 897-898: nach jeder Antwort folgt eine
// Leerzeile und danach entweder die naechste Schluesselwortabfrage oder --
// bei beendetem Gespraech -- der gelbe Abschied und die Bewegungsschleife.
TypedArray<Ref<LocationDialogueStep>> FireCastleConversation::_closing_steps() {
    TypedArray<Ref<LocationDialogueStep>> steps;
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::BLANK));
    if (is_active) {
        steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::PROMPT));
        return steps;
    }
    for (String line : _dialogue->farewell_lines) {
        steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::LINE, line, LocationDialogueStep::Role::NARRATOR));
    }
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::BLANK));
    steps.append(LocationDialogueStep::make(LocationDialogueStep::Kind::END));
    return steps;
}

static const ClassBinder<FireCastleConversation> binder_FireCastleConversation(
    "FireCastleConversation", "res://scripts/fire_castle/fire_castle_conversation.gd", [](ClassInfo& c) {
        c.field("is_active", &FireCastleConversation::is_active);
        c.field("input_buffer", &FireCastleConversation::input_buffer);
        c.field("role", &FireCastleConversation::role);
        c.field("_rng", &FireCastleConversation::_rng);
        c.method("start", &FireCastleConversation::start);
        c.method("handle_letter", &FireCastleConversation::handle_letter);
        c.method("handle_enter", &FireCastleConversation::handle_enter);
    });

}  // namespace ddd
