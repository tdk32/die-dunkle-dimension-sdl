#include "game/character/character_creation_controller.h"

#include "game/boot/start_menu_cursor.h"
#include "game/character/attribute_values_view.h"
#include "game/character/character_creation_rules.h"
#include "game/character/character_data.h"
#include "game/character/character_name_field_view.h"
#include "game/core/game_state.h"
#include "game/core/keyboard_layout.h"
#include "game/ui/ddd_bitmap_label.h"

namespace ddd {

CharacterCreationController::CharacterCreationController() {
    target_scene_path = DEFAULT_TARGET_SCENE;
    _guessed_gender = CharacterData::Gender::MALE;
}

void CharacterCreationController::_onready() {
    Control::_onready();
    _header = cast<TextureRect>(get_node_or_null("Header"_s));
    _paragraph_label = cast<DddBitmapLabel>(get_node_or_null("ParagraphLabel"_s));
    _name_field_view = cast<CharacterNameFieldView>(get_node_or_null("NameFieldView"_s));
    _gender_question_label = cast<DddBitmapLabel>(get_node_or_null("GenderQuestionLabel"_s));
    _gender_result_label = cast<DddBitmapLabel>(get_node_or_null("GenderResultLabel"_s));
    _attribute_intro_label = cast<DddBitmapLabel>(get_node_or_null("AttributeIntroLabel"_s));
    _attribute_values_header_label = cast<DddBitmapLabel>(get_node_or_null("AttributeValuesHeaderLabel"_s));
    _attribute_values_view = cast<AttributeValuesView>(get_node_or_null("AttributeValuesView"_s));
    _primary_stat_prompt_label = cast<DddBitmapLabel>(get_node_or_null("PrimaryStatPromptLabel"_s));
    _primary_stat_prompt_highlight_label = cast<DddBitmapLabel>(get_node_or_null("PrimaryStatPromptHighlightLabel"_s));
    _chosen_stat_result_label = cast<DddBitmapLabel>(get_node_or_null("ChosenStatResultLabel"_s));
    _difficulty_prompt_label = cast<DddBitmapLabel>(get_node_or_null("DifficultyPromptLabel"_s));
    _difficulty_prompt_highlight_label = cast<DddBitmapLabel>(get_node_or_null("DifficultyPromptHighlightLabel"_s));
    _combat_focus_prompt_label = cast<DddBitmapLabel>(get_node_or_null("CombatFocusPromptLabel"_s));
    _combat_focus_prompt_highlight_label = cast<DddBitmapLabel>(get_node_or_null("CombatFocusPromptHighlightLabel"_s));
    _final_text_label = cast<DddBitmapLabel>(get_node_or_null("FinalTextLabel"_s));
    _final_confirm_label = cast<DddBitmapLabel>(get_node_or_null("FinalConfirmLabel"_s));
    _prompt_cursor = cast<StartMenuCursor>(get_node_or_null("PromptCursor"_s));
}

const TypedArray<String>& CharacterCreationController::PRIMARY_STAT_CLASS_NAMES() {
    static const TypedArray<String> value = array_of<String>({"KRIEGER"_s, "DIEB"_s, "MAGIER"_s, "ABENTEURER"_s});
    return value;
}

void CharacterCreationController::_ready() {
    _update_display();
}

// `true` waehrend der Original-Bildschirm fuer Namenseingabe/Geschlechts-
// nachfrage noch sichtbar sein soll (inkl. der kurzen Anzeige der
// Bestaetigungs-/Entschuldigungsnachricht, siehe GENDER_RESULT_DISPLAY_SECONDS).
bool CharacterCreationController::is_showing_name_or_gender_screen() {
    return step == Step::NAME_INPUT || step == Step::GENDER_CONFIRM || _showing_gender_result;
}

Int CharacterCreationController::get_step() {
    return step;
}

Ref<CharacterData> CharacterCreationController::get_character() {
    return _character;
}

Ref<CharacterCreationRules> CharacterCreationController::_get_rules() {
    if (_rules == nullptr) {
        _rules = make<CharacterCreationRules>(rng);
    }
    return _rules;
}

// Schritt 1: Namenseingabe. Original Zeilen 1050-1160: 3..13 Zeichen,
// eingeschraenktes Alphabet (siehe CharacterCreationRules).
bool CharacterCreationController::submit_name(String player_name) {
    if (step != Step::NAME_INPUT) {
        return false;
    }
    // Nr. 498: Leerzeichen am Rand zaehlen mit (Z. 1120, 1160).
    String typed_name = player_name.to_upper();
    if (!CharacterCreationRules::is_valid_name(typed_name)) {
        last_error = "Ungültiger Name (3-13 Zeichen: A-Z, 0-9, Leerzeichen, . ! ' Ä Ö Ü -)."_s;
        _update_display();
        return false;
    }
    last_error = ""_s;
    _guessed_gender = CharacterCreationRules::guess_gender_from_name(typed_name);
    _character = _get_rules()->create_base_character(typed_name, _guessed_gender);
    step = Step::GENDER_CONFIRM;
    _update_display();
    return true;
}

// Schritt 2: Sicherheitsnachfrage zum Geschlecht (Original Zeilen
// 1164-1182). `is_guess_correct=false` kehrt das Geschlecht um und
// verschiebt den Geschlechtsbonus entsprechend (Original: "K=1-K", danach
// bleiben die Grundwerte gleich, nur der Bonus wandert). Original Zeile
// 1168/1180-1182: die Bestaetigungs-/Entschuldigungsnachricht nutzt bei der
// Ablehnung noch den ALTEN (falschen) Geschlechtswert, um den korrekten
// (gegenteiligen) Begriff zu waehlen -- siehe MID$("MÄDCHENJUNGE",...).
void CharacterCreationController::confirm_gender(bool is_guess_correct) {
    if (step != Step::GENDER_CONFIRM) {
        return;
    }
    if (is_guess_correct) {
        // Original Zeile 1168: "{11}{11}{11}{1D}{1D}{1D}..." -- 3x Cursor
        // runter + 3x Cursor rechts ab Zeile18/Spalte0, landet auf
        // Zeile21/Spalte3 (siehe docs/assets/character_creation/
        // character_creation_screen_state.json fuer die Herleitung).
        gender_result_message = "\n   SIEHST DU, HATTE ICH DOCH RECHT!"_s;
    } else {
        String apology_noun = _guessed_gender == CharacterData::Gender::MALE ? "MÄDCHEN"_s : "JUNGE"_s;
        // Nr. 497: Z. 1180 endet mit einem Zeilenwechsel. Fuellt die Zeile die
        // 40 Spalten genau ("MÄDCHEN"), kommt eine Leerzeile dazu.
        String first_line = "OH, ENTSCHULDIGE BITTE, MEIN %s, DA"_s % apology_noun;
        String gap = first_line.length() == SCREEN_COLUMNS ? "\n\n"_s : "\n"_s;
        gender_result_message = first_line + gap + "HABE ICH MICH WOHL GEIRRT..."_s;
        Int corrected_gender = _guessed_gender == CharacterData::Gender::MALE ? CharacterData::Gender::FEMALE : CharacterData::Gender::MALE;
        _character = _get_rules()->create_base_character(_character->character_name, corrected_gender);
    }
    if (_attribute_values_view != nullptr) {
        _attribute_values_view->set_values(_character->strength, _character->dexterity, _character->intelligence, _character->charisma);
    }
    _showing_gender_result = true;
    step = Step::PRIMARY_STAT_CHOICE;
    _update_display();
    _start_gender_result_timer();
}

void CharacterCreationController::_start_gender_result_timer() {
    Ref<SceneTree> tree = is_inside_tree() ? get_tree() : Ref<SceneTree>(nullptr);
    if (tree == nullptr) {
        _on_gender_result_timeout();
        return;
    }
    tree->create_timer(GENDER_RESULT_DISPLAY_SECONDS)
        ->timeout.connect(method(this, &CharacterCreationController::_on_gender_result_timeout, "_on_gender_result_timeout"_s));
}

void CharacterCreationController::_on_gender_result_timeout() {
    _showing_gender_result = false;
    _update_display();
}

// Schritt 3: frei waehlbare Haupteigenschaft (Original Zeilen 1250-1270).
// `stat_index` folgt CharacterCreationRules.STAT_FIELD_NAMES (0=Staerke,
// 1=Geschicklichkeit, 2=Klugheit, 3=Charisma).
void CharacterCreationController::choose_primary_stat(Int stat_index) {
    if (step != Step::PRIMARY_STAT_CHOICE) {
        return;
    }
    _get_rules()->apply_chosen_stat_bonus(_character, stat_index);
    if (_attribute_values_view != nullptr) {
        _attribute_values_view->set_values(_character->strength, _character->dexterity, _character->intelligence, _character->charisma);
    }
    if (_chosen_stat_result_label != nullptr) {
        _chosen_stat_result_label->set_text(_chosen_stat_result_text(stat_index));
    }
    step = Step::DIFFICULTY_CHOICE;
    _update_display();
}

// Schritt 4: Schwierigkeitsgrad -> zufaellige Bonuspunkte (Original
// Zeilen 1330-1376). Die Werteanzeige selbst zaehlt die Punkte einzeln mit
// Original-Timing hoch (siehe AttributeValuesView.animate_bonus_points) --
// rein kosmetisch, der Charakter besitzt die finalen Werte bereits sofort.
void CharacterCreationController::choose_difficulty(Int difficulty) {
    if (step != Step::DIFFICULTY_CHOICE) {
        return;
    }
    // Der Rueckfallzweig braucht seinen Typ AUSGESCHRIEBEN. Ein blankes
    // `[...]`-Literal ist ein untypisiertes `Array`, waehrend
    // `get_values()` ein `Array[int]` liefert -- `base_values` wird aus dem
    // ersten Zweig abgeleitet, und `animate_bonus_points(…: Array[int], …)`
    // lehnt das Literal dann zur LAUFZEIT ab ("Trying to assign an array of
    // type Array to a variable of type Array[int]"). Im Spiel greift der
    // Zweig nie, die View steht in der Szene; gefunden wurde er, weil ein
    // Pruefskript sie nicht aufgeloest bekam. Ein Rueckfallwert, der im
    // Ernstfall scheitert, ist keiner.
    TypedArray<Int> fallback_values =
        array_of<Int>({_character->strength, _character->dexterity, _character->intelligence, _character->charisma});
    TypedArray<Int> base_values = _attribute_values_view != nullptr ? _attribute_values_view->get_values() : fallback_values;
    TypedArray<Int> applied_stat_indices = _get_rules()->apply_difficulty_bonus(_character, difficulty);
    step = Step::COMBAT_FOCUS_CHOICE;
    // Nr. 274: die Vergabe ZUERST anwerfen, dann anzeigen -- sonst steht
    // die A/V-Frage (Z. 1380) einen Moment lang da, obwohl die Punkte
    // noch laufen.
    if (_attribute_values_view != nullptr) {
        _attribute_values_view->animate_bonus_points(base_values, applied_stat_indices);
    }
    _was_revealing = _bonus_reveal_running();
    _update_display();
}

// Schritt 5: Angriff oder Verteidigung (Original Zeilen 1380-1392).
void CharacterCreationController::choose_combat_focus(Int focus) {
    if (step != Step::COMBAT_FOCUS_CHOICE) {
        return;
    }
    _get_rules()->apply_combat_focus(_character, focus);
    if (_attribute_values_view != nullptr) {
        _attribute_values_view->set_combat_values(_character->attack, _character->defense);
    }
    step = Step::FINAL_CONFIRM;
    _update_display();
}

// Original Zeilen 1300/1310/1320: Klassenname folgt der gewaehlten
// Haupteigenschaft, Grammatik (EIN/EINE, GUTEN/GUTE, Endung -IN) folgt dem
// Geschlecht. Die Einrueckung beider Zeilen ebenfalls -- siehe
// VERDICT_FIRST_COLUMN (Abweichung Nr. 184).
String CharacterCreationController::_chosen_stat_result_text(Int stat_index) {
    String class_name_base = PRIMARY_STAT_CLASS_NAMES()[stat_index];
    bool is_female = _character->gender == CharacterData::Gender::FEMALE;
    String article_suffix = is_female ? ""_s : "N"_s;
    String class_suffix = is_female ? "IN"_s : ""_s;
    // Das abschliessende Leerzeichen steht so im Original (Zeile 1300 endet
    // auf `" ";`) und zaehlt fuer die Spaltenrechnung mit, obwohl man es
    // nicht sieht.
    String first_line = "DU WÜRDEST BESTIMMT EINE%s GUTE%s "_s % array({article_suffix, article_suffix});
    Int second_column = imod(VERDICT_FIRST_COLUMN + first_line.length() + VERDICT_SPACING, SCREEN_COLUMNS);
    return "%s%s\n%s%s%s ABGEBEN, %s."_s
           % array(
               {" "_s.repeat(VERDICT_FIRST_COLUMN), first_line, " "_s.repeat(second_column), class_name_base, class_suffix,
                _character->character_name});
}

// Original Zeile 1396/1397: Anrede folgt dem Geschlecht (MID$("MR",K+1,1),
// MID$("EI",K+1,1)).
String CharacterCreationController::_final_confirm_text() {
    bool is_female = _character->gender == CharacterData::Gender::FEMALE;
    String possessive = is_female ? "R"_s : "M"_s;
    String hero_suffix = is_female ? "IN"_s : "EN"_s;
    return "BIST DU MIT DEINE%s HELD%s ZUFRIEDEN?"_s % array({possessive, hero_suffix});
}

// Original Zeilen 1201-1210: Anrede-/Geschlechtsbonus-Text der
// Eigenschaftenvergabe.
String CharacterCreationController::_attribute_intro_text() {
    bool is_female = _character->gender == CharacterData::Gender::FEMALE;
    String gender_word = is_female ? "WEIBLICH"_s : "MÄNNLICH"_s;
    String bonus_stat_word = is_female ? "CHARISMA"_s : "STÄRKE"_s;
    return ("SO, NUN WOLLEN WIR DEINE EIGENSCHAFTEN\nFESTLEGEN, %s. AUF JEDE DER\n"_s
            + "VIER EIGENSCHAFTEN VERTEILE ICH ZUNÄCHST\nJEWEILS FÜNF PUNKTE. DA DU ABER %s\n"_s
            + "BIST, BEKOMMST DU NOCH EINEN ZUSÄTZLI-\nCHEN %sPUNKT."_s)
           % array({_character->character_name, gender_word, bonus_stat_word});
}

// Schritt 6: Abschlussbestaetigung (Original Zeilen 1396-1410). Ablehnung
// startet die **gesamte** Charaktererstellung neu (Original: `RUN` setzt
// alle Variablen zurueck und beginnt bei Zeile 0 neu, siehe
// docs/character_creation_analysis.md Abschnitt 2.8).
void CharacterCreationController::confirm_character(bool accept) {
    if (step != Step::FINAL_CONFIRM) {
        return;
    }
    if (!accept) {
        restart_creation();
        start_menu_requested.emit();
        if (change_scene_on_finish && is_inside_tree()) {
            get_tree()->change_scene_to_file(START_MENU_SCENE);
        }
        return;
    }
    _get_rules()->finalize_start_state(_character);
    step = Step::DONE;
    _update_display();
    _finish();
}

// Setzt die Charaktererstellung vollstaendig auf den Anfang zurueck.
void CharacterCreationController::restart_creation() {
    step = Step::NAME_INPUT;
    _character = nullptr;
    _guessed_gender = CharacterData::Gender::MALE;
    _typed_name_buffer = ""_s;
    gender_result_message = ""_s;
    _showing_gender_result = false;
    last_error = ""_s;
    if (_attribute_values_view != nullptr) {
        _attribute_values_view->set_values(5, 5, 5, 5);
        // Abweichung Nr. 278: LEEREN, nicht auf null setzen. ATTACKE und
        // PARADE erscheinen im Original erst mit Z. 1392, also nach der
        // A/V-Wahl. Z. 1402 (`IFU$="N"THENRUN`) startet das ganze Programm
        // neu -- der zweite Anlauf erreicht den Attributbildschirm wieder
        // ohne diese Zeile. Bis zum 2026-09-07 stand dort "ATTACKE: 0".
        _attribute_values_view->clear_combat_values();
    }
    if (_chosen_stat_result_label != nullptr) {
        _chosen_stat_result_label->set_text(""_s);
    }
    if (_final_confirm_label != nullptr) {
        _final_confirm_label->set_text(""_s);
    }
    _update_display();
}

void CharacterCreationController::_finish() {
    finish_count += 1;
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state != nullptr) {
        game_state->apply_character_creation_result(_character);
    }
    creation_finished.emit(_character);
    if (change_scene_on_finish && is_inside_tree()) {
        get_tree()->change_scene_to_file(target_scene_path);
    }
}

Ref<GameStateData> CharacterCreationController::_get_game_state() {
    Ref<SceneTree> scene_tree = cast<SceneTree>(Engine::get_main_loop());
    if (scene_tree == nullptr) {
        return nullptr;
    }
    return cast<GameStateData>(scene_tree->root->get_node_or_null("GameState"_s));
}

// Laeuft die Punktevergabe gerade? (Abweichung Nr. 274)
bool CharacterCreationController::_bonus_reveal_running() {
    return _attribute_values_view != nullptr && _attribute_values_view->has_pending_bonus_reveal();
}

// Die Enthuellung laeuft in `AttributeValuesView._process()`. Endet sie,
// muss die A/V-Frage erscheinen -- in diesem Schritt ruft sonst nichts
// `_update_display()`, und die Frage bliebe fuer immer aus.
void CharacterCreationController::_process(double _delta) {
    bool revealing = _bonus_reveal_running();
    if (revealing == _was_revealing) {
        return;
    }
    _was_revealing = revealing;
    _update_display();
}

// Original-Einzeltasten je Schritt (siehe docs/character_creation_analysis.md
// Abschnitt 7). Ein Textfeld ist nur fuer die Namenseingabe vorgesehen --
// an allen weiteren Stellen fragt bereits das Original nur Einzeltasten ab.
void CharacterCreationController::_unhandled_input(Ref<InputEvent> event) {
    Ref<InputEventKey> key_event = cast<InputEventKey>(event);
    if (key_event == nullptr || !key_event->pressed || key_event->echo) {
        return;
    }
    // Abweichung Nr. 274: waehrend der Punktevergabe nimmt das Original
    // nichts an. In der Schleife Z. 1370-1374 (`FORI=1TOL` ...
    // `FORJ=0TO250:NEXT` ... `NEXT`) steht KEIN `GET` -- Z. 1380 druckt die
    // A/V-Frage erst nach dem letzten Punkt, Z. 1396 die Zufriedenheitsfrage
    // noch spaeter. Der Port liess die Enthuellung in
    // `AttributeValuesView._process()` parallel laufen und nahm sofort
    // Tasten an; die naechste Frage stand dann ueber den noch
    // hochzaehlenden Werten. Am Geraet gemeldet (2026-09-06).
    //
    // **Bewusste Vereinfachung** (Auftraggeberentscheidung 2026-09-06): das
    // Original PUFFERT die Tasten -- Z. 1384 liest den C64-Tastaturpuffer
    // ohne vorheriges `POKE198,0`, ein waehrend der Vergabe gedruecktes `A`
    // wirkt dort also nachtraeglich. Der Port verwirft sie stattdessen:
    // „den Tastenpuffer brauchen wir nicht nachbauen“.
    if (_bonus_reveal_running()) {
        return;
    }
    switch (step) {
        case Step::NAME_INPUT: {
            _handle_name_input_key(key_event);
            break;
        }
        case Step::GENDER_CONFIRM: {
            _handle_gender_confirm_key(key_event);
            break;
        }
        case Step::PRIMARY_STAT_CHOICE: {
            _handle_primary_stat_key(key_event);
            break;
        }
        case Step::DIFFICULTY_CHOICE: {
            _handle_difficulty_key(key_event);
            break;
        }
        case Step::COMBAT_FOCUS_CHOICE: {
            _handle_combat_focus_key(key_event);
            break;
        }
        case Step::FINAL_CONFIRM: {
            _handle_final_confirm_key(key_event);
            break;
        }
    }
}

// Original Zeilen 1100-1152: zeichenweise Eingabe per GETU$ statt eines
// modernen Textfelds (siehe docs/character_creation_analysis.md Abschnitt
// 2.1). Folgt derselben Tastenkonvention wie die uebrigen Original-
// Freitexteingaben im Projekt (siehe z.B. CityController._letter_from_key_event).
void CharacterCreationController::_handle_name_input_key(Ref<InputEventKey> key_event) {
    if (key_event->physical_keycode == KEY_BACKSPACE) {
        if (_typed_name_buffer.length() > 0) {
            _typed_name_buffer = _typed_name_buffer.substr(0, _typed_name_buffer.length() - 1);
            _update_display();
        }
        _consume_input();
        return;
    }
    if (key_event->physical_keycode == KEY_ENTER || key_event->physical_keycode == KEY_KP_ENTER) {
        // Original Zeile 1120: "IFU$=CHR$(13)THENIFT>2GOTO1160" -- Enter wird
        // unterhalb von 3 Zeichen stillschweigend ignoriert, keine Fehlermeldung.
        if (_typed_name_buffer.length() >= CharacterCreationRules::MIN_NAME_LENGTH) {
            submit_name(_typed_name_buffer);
        }
        _consume_input();
        return;
    }
    String typed_character = _character_from_key_event(key_event);
    if (typed_character != ""_s && _typed_name_buffer.length() < CharacterCreationRules::MAX_NAME_LENGTH) {
        _typed_name_buffer += typed_character;
        _update_display();
        _consume_input();
    }
}

// Original Zeilen 1140/1142: A-Z, 0-9, Leerzeichen, . ! ' Ä Ö Ü -.
//
// Buchstaben liefert KeyboardLayout.letter_from() -- **das Zeichen auf der
// Taste**, nicht die US-QWERTY-Position (Abweichung Nr. 264). Bis zum
// 2026-09-06 stand hier `char(physical_keycode)`, und auf einem deutschen
// Layout wurde aus einem getippten `Z` ein `Y` im Namen.
//
// Ziffern bleiben bei der Position: die Zahlenreihe liegt auf beiden
// Layouts gleich, und `keycode` traegt bei gedrueckter Umschalttaste dort
// das Satzzeichen. Satzzeichen/Umlaute nutzen wie bisher `unicode`.
String CharacterCreationController::_character_from_key_event(Ref<InputEventKey> key_event) {
    String letter = KeyboardLayout::letter_from(key_event);
    if (!letter.is_empty()) {
        return letter;
    }
    if (key_event->physical_keycode >= KEY_0 && key_event->physical_keycode <= KEY_9) {
        return chr(key_event->physical_keycode);
    }
    if (key_event->unicode != 0) {
        String typed_character = chr(key_event->unicode).to_upper();
        if (CharacterCreationRules::is_allowed_name_character(typed_character)) {
            return typed_character;
        }
    }
    return ""_s;
}

void CharacterCreationController::_handle_gender_confirm_key(Ref<InputEventKey> key_event) {
    if (KeyboardLayout::matches(key_event, KEY_J)) {
        confirm_gender(true);
        _consume_input();
    } else if (KeyboardLayout::matches(key_event, KEY_N)) {
        confirm_gender(false);
        _consume_input();
    }
}

void CharacterCreationController::_handle_primary_stat_key(Ref<InputEventKey> key_event) {
    // Nr. 264: die Befehlstaste nach dem Zeichen auf der Taste, nicht nach
    // ihrer US-QWERTY-Position (auf einem deutschen Layout sind `Y` und `Z`
    // vertauscht).
    switch (KeyboardLayout::command_keycode(key_event)) {
        case KEY_S: {
            choose_primary_stat(0);
            _consume_input();
            break;
        }
        case KEY_G: {
            choose_primary_stat(1);
            _consume_input();
            break;
        }
        case KEY_K: {
            choose_primary_stat(2);
            _consume_input();
            break;
        }
        case KEY_C: {
            choose_primary_stat(3);
            _consume_input();
            break;
        }
    }
}

void CharacterCreationController::_handle_difficulty_key(Ref<InputEventKey> key_event) {
    // Nr. 264: die Befehlstaste nach dem Zeichen auf der Taste, nicht nach
    // ihrer US-QWERTY-Position (auf einem deutschen Layout sind `Y` und `Z`
    // vertauscht).
    switch (KeyboardLayout::command_keycode(key_event)) {
        case KEY_L: {
            choose_difficulty(CharacterData::Difficulty::EASY);
            _consume_input();
            break;
        }
        case KEY_M: {
            choose_difficulty(CharacterData::Difficulty::MEDIUM);
            _consume_input();
            break;
        }
        case KEY_S: {
            choose_difficulty(CharacterData::Difficulty::HARD);
            _consume_input();
            break;
        }
    }
}

void CharacterCreationController::_handle_combat_focus_key(Ref<InputEventKey> key_event) {
    if (KeyboardLayout::matches(key_event, KEY_A)) {
        choose_combat_focus(CharacterData::CombatFocus::ATTACK);
        _consume_input();
    } else if (KeyboardLayout::matches(key_event, KEY_V)) {
        choose_combat_focus(CharacterData::CombatFocus::DEFENSE);
        _consume_input();
    }
}

void CharacterCreationController::_handle_final_confirm_key(Ref<InputEventKey> key_event) {
    if (KeyboardLayout::matches(key_event, KEY_J)) {
        confirm_character(true);
        _consume_input();
    } else if (KeyboardLayout::matches(key_event, KEY_N)) {
        confirm_character(false);
        _consume_input();
    }
}

void CharacterCreationController::_consume_input() {
    Ref<Viewport> viewport = get_viewport();
    if (viewport != nullptr) {
        viewport->set_input_as_handled();
    }
}

void CharacterCreationController::_update_display() {
    bool show_name_screen = is_showing_name_or_gender_screen();
    bool show_attributes = !show_name_screen && _character != nullptr;
    if (_header != nullptr) {
        _header->visible = show_name_screen;
    }
    if (_paragraph_label != nullptr) {
        _paragraph_label->visible = show_name_screen;
    }
    if (_name_field_view != nullptr) {
        _name_field_view->visible = show_name_screen;
        _name_field_view->set_input_active(step == Step::NAME_INPUT);
        _name_field_view->set_typed_text(
            step == Step::NAME_INPUT ? _typed_name_buffer
            : _character != nullptr  ? _character->character_name
                                     : ""_s);
    }
    if (_gender_question_label != nullptr) {
        _gender_question_label->visible = show_name_screen && _character != nullptr && step != Step::NAME_INPUT;
        // Nr. 496: Z. 1164/1166 drucken die Frage EINMAL; Z. 1182 dreht das
        // Geschlecht erst danach.
        if (_character != nullptr && step == Step::GENDER_CONFIRM) {
            _gender_question_label->set_text(
                "%s? - ICH WETTE, DU\nBIST %s, ODER? (J/N)"_s
                % array({_character->character_name, _character->get_gender_display_name().to_upper()}));
        }
    }
    if (_gender_result_label != nullptr) {
        _gender_result_label->visible = _showing_gender_result;
        _gender_result_label->set_text(gender_result_message);
    }
    if (_attribute_intro_label != nullptr) {
        _attribute_intro_label->visible = show_attributes;
        if (show_attributes) {
            _attribute_intro_label->set_text(_attribute_intro_text());
        }
    }
    if (_attribute_values_header_label != nullptr) {
        _attribute_values_header_label->visible = show_attributes;
    }
    if (_attribute_values_view != nullptr) {
        _attribute_values_view->visible = show_attributes;
    }
    // Abweichung Nr. 271: die Abfragen des Attributbildschirms hingen am
    // SCHRITT allein -- der Namensbildschirm laeuft aber noch, solange die
    // Geschlechtsantwort steht (`_showing_gender_result`), und `step` steht
    // da bereits auf `PRIMARY_STAT_CHOICE`. Ergebnis waren zwei Textebenen
    // uebereinander: die Geschlechtsfrage auf y=128-144 und die
    // Attributabfrage auf y=120-144. Am Geraet gemeldet (2026-09-06), im
    // Port nachgestellt und an den Label-Rechtecken gemessen.
    //
    // Die ATTRIBUTlabels darueber hatten es die ganze Zeit richtig: sie
    // haengen an `show_attributes`, dem Gegenteil des Namensbildschirms.
    // Genau daran haengen die Abfragen jetzt auch.
    if (_primary_stat_prompt_label != nullptr) {
        _primary_stat_prompt_label->visible = show_attributes && step == Step::PRIMARY_STAT_CHOICE;
    }
    if (_primary_stat_prompt_highlight_label != nullptr) {
        _primary_stat_prompt_highlight_label->visible = show_attributes && step == Step::PRIMARY_STAT_CHOICE;
    }
    if (_chosen_stat_result_label != nullptr) {
        _chosen_stat_result_label->visible = show_attributes && step == Step::DIFFICULTY_CHOICE;
    }
    if (_difficulty_prompt_label != nullptr) {
        _difficulty_prompt_label->visible = show_attributes && step == Step::DIFFICULTY_CHOICE;
    }
    if (_difficulty_prompt_highlight_label != nullptr) {
        _difficulty_prompt_highlight_label->visible = show_attributes && step == Step::DIFFICULTY_CHOICE;
    }
    if (_combat_focus_prompt_label != nullptr) {
        _combat_focus_prompt_label->visible = show_attributes && !_bonus_reveal_running() && step == Step::COMBAT_FOCUS_CHOICE;
    }
    if (_combat_focus_prompt_highlight_label != nullptr) {
        _combat_focus_prompt_highlight_label->visible = show_attributes && !_bonus_reveal_running() && step == Step::COMBAT_FOCUS_CHOICE;
    }
    if (_final_text_label != nullptr) {
        _final_text_label->visible = show_attributes && step == Step::FINAL_CONFIRM;
    }
    if (_final_confirm_label != nullptr) {
        _final_confirm_label->visible = show_attributes && step == Step::FINAL_CONFIRM;
        if (step == Step::FINAL_CONFIRM && _character != nullptr) {
            _final_confirm_label->set_text(_final_confirm_text());
        }
    }
    _update_prompt_cursor();
}

void CharacterCreationController::_update_prompt_cursor() {
    if (_prompt_cursor == nullptr) {
        return;
    }
    // Waehrend der Punktevergabe (Z. 1370-1374) steht noch keine Frage --
    // Z. 1380 druckt sie erst danach, und mit ihr den Cursor. Der Port
    // blendete die Frage schon aus (Nr. 274), den Cursor aber nicht: er
    // blinkte ueber den hochzaehlenden Werten (am Geraet gemeldet
    // 2026-12-24). Nr. 496: dasselbe waehrend der Antwort auf die
    // Geschlechtsfrage (Z. 1200).
    if (_bonus_reveal_running() || _showing_gender_result) {
        _prompt_cursor->visible = false;
        return;
    }
    switch (step) {
        case Step::PRIMARY_STAT_CHOICE: {
            _prompt_cursor->visible = true;
            _prompt_cursor->position = PRIMARY_STAT_CURSOR_POSITION;
            break;
        }
        case Step::DIFFICULTY_CHOICE: {
            _prompt_cursor->visible = true;
            _prompt_cursor->position = DIFFICULTY_CURSOR_POSITION;
            break;
        }
        case Step::COMBAT_FOCUS_CHOICE: {
            _prompt_cursor->visible = true;
            _prompt_cursor->position = COMBAT_FOCUS_CURSOR_POSITION;
            break;
        }
        case Step::FINAL_CONFIRM: {
            _prompt_cursor->visible = true;
            _prompt_cursor->position = FINAL_CONFIRM_CURSOR_POSITION;
            break;
        }
        default: {
            _prompt_cursor->visible = false;
            break;
        }
    }
}

static const ClassBinder<CharacterCreationController> binder_CharacterCreationController(
    "CharacterCreationController", "res://scripts/character/character_creation_controller.gd", [](ClassInfo& c) {
        c.field("target_scene_path", &CharacterCreationController::target_scene_path);
        c.field("change_scene_on_finish", &CharacterCreationController::change_scene_on_finish);
        c.field("rng", &CharacterCreationController::rng);
        c.field("step", &CharacterCreationController::step);
        c.field("_header", &CharacterCreationController::_header);
        c.field("_paragraph_label", &CharacterCreationController::_paragraph_label);
        c.field("_name_field_view", &CharacterCreationController::_name_field_view);
        c.field("_gender_question_label", &CharacterCreationController::_gender_question_label);
        c.field("_gender_result_label", &CharacterCreationController::_gender_result_label);
        c.field("_attribute_intro_label", &CharacterCreationController::_attribute_intro_label);
        c.field("_attribute_values_header_label", &CharacterCreationController::_attribute_values_header_label);
        c.field("_attribute_values_view", &CharacterCreationController::_attribute_values_view);
        c.field("_primary_stat_prompt_label", &CharacterCreationController::_primary_stat_prompt_label);
        c.field("_chosen_stat_result_label", &CharacterCreationController::_chosen_stat_result_label);
        c.field("_difficulty_prompt_label", &CharacterCreationController::_difficulty_prompt_label);
        c.field("_combat_focus_prompt_label", &CharacterCreationController::_combat_focus_prompt_label);
        c.field("_final_text_label", &CharacterCreationController::_final_text_label);
        c.field("_final_confirm_label", &CharacterCreationController::_final_confirm_label);
        c.method("_get_game_state", &CharacterCreationController::_get_game_state);
    });

}  // namespace ddd
