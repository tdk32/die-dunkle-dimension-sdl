// Uebersetzt aus scripts/character/character_creation_controller.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class AttributeValuesView;
class CharacterCreationRules;
class CharacterData;
class CharacterNameFieldView;
class DddBitmapLabel;
class GameStateData;
class StartMenuCursor;

// Originalgetreue Charaktererstellung (siehe
// docs/character_creation_analysis.md). Ablauf und Zahlenwerte sind
// verbindlich aus ddd.prep.prg rekonstruiert. Alle sechs Schritte (Name,
// Geschlecht, Haupteigenschaft, Schwierigkeitsgrad, Angriff/Verteidigung,
// Abschlussbestaetigung) sind pixelgenau nachgebaut (siehe
// CharacterNameFieldView, AttributeValuesView,
// docs/assets/character_creation/) und verwenden ausschliesslich die
// Original-Einzeltasten.
class CharacterCreationController : public Control {
    DDD_CLASS(CharacterCreationController, Control)
public:
    struct Step {
        static constexpr Int NAME_INPUT = 0;
        static constexpr Int GENDER_CONFIRM = 1;
        static constexpr Int PRIMARY_STAT_CHOICE = 2;
        static constexpr Int DIFFICULTY_CHOICE = 3;
        static constexpr Int COMBAT_FOCUS_CHOICE = 4;
        static constexpr Int FINAL_CONFIRM = 5;
        static constexpr Int DONE = 6;
    };
    inline static const String DEFAULT_TARGET_SCENE = "res://scenes/map/world_map.tscn"_s;
    // Nr. 495: Z. 1402 `RUN` beginnt `ddd.prep` von vorn, und das Programm
    // beginnt mit dem Startmenue (Z. 100-122).
    inline static const String START_MENU_SCENE = "res://scenes/boot/boot.tscn"_s;
    // Original Zeile 1200: "FORI=0TO2E3:NEXT:FORI=49152TO49400:POKEI,0:NEXT" --
    // live per Echtzeit-Sampling gemessen (siehe
    // docs/assets/character_creation/character_creation_screen_state.json),
    // keine feste Hardware-Taktkonstante.
    static constexpr double GENDER_RESULT_DISPLAY_SECONDS = 1.6;
    // Original-Klassennamen je frei gewaehlter Haupteigenschaft (Original Zeile
    // 1310: MID$("KRIEGER...DIEB...MAGIER...ABENTEURER", L*10+1, 10)), Reihenfolge
    // folgt CharacterCreationRules.STAT_FIELD_NAMES.
    static const TypedArray<String>& PRIMARY_STAT_CLASS_NAMES();
    // Abweichung Nr. 184 -- die Einrueckung der Klassenbescheinigung ist keine
    // freie Wahl, sie faellt aus dem Druckablauf des Originals:
    //
    //   1270  ... :FORI=0TO50:PRINT"    ";:NEXT     51 x 4 = 204 Zeichen;
    //                                               204 MOD 40 = 4, der Cursor
    //                                               steht danach auf Spalte 4
    //   1300  PRINT"{91}{91}{1D}{91}..."            ein CRSR RIGHT -> Spalte 5
    //   1310  PRINTSPC(7)MID$(...)                  haengt DIREKT an den Text an
    //
    // Die erste Zeile beginnt damit auf Spalte 5. Die zweite beginnt dort, wo
    // `SPC(7)` nach dem Zeilenumbruch landet -- und das haengt an der LAENGE der
    // ersten Zeile, also am Geschlecht: maennlich druckt 32 Zeichen (Spalte 4),
    // weiblich nur 30 (Spalte 2). Live gemessen am Original (Referenzauflage,
    // maennlich): Zeile 1 ab Spalte 5, Zeile 2 ab Spalte 4.
    static constexpr Int VERDICT_FIRST_COLUMN = 5;
    // Original Zeile 1310: `SPC(7)`.
    static constexpr Int VERDICT_SPACING = 7;
    static constexpr Int SCREEN_COLUMNS = 40;
    // Original-Cursorpositionen je Prompt (Screencode $47, siehe
    // docs/assets/character_creation/attribute_screen_state.json). In
    // Pixelkoordinaten (Spalte*8, Zeile*8).
    static constexpr Vector2 PRIMARY_STAT_CURSOR_POSITION = Vector2(296.0, 136.0);
    static constexpr Vector2 DIFFICULTY_CURSOR_POSITION = Vector2(136.0, 184.0);
    static constexpr Vector2 COMBAT_FOCUS_CURSOR_POSITION = Vector2(176.0, 128.0);
    static constexpr Vector2 FINAL_CONFIRM_CURSOR_POSITION = Vector2(304.0, 176.0);

    Signal creation_finished{this, "creation_finished"_s};  // character
    // Nr. 495: der Spieler ist mit dem Helden nicht zufrieden.
    Signal start_menu_requested{this, "start_menu_requested"_s};

    String target_scene_path;
    bool change_scene_on_finish = true;
    // Optionaler fester Seed fuer deterministische Tests (siehe
    // docs/character_creation_analysis.md Abschnitt 2.6). Wird erst beim
    // ersten tatsaechlichen Zufallsbedarf (Schwierigkeitsgrad-Bonus) in eine
    // RandomNumberGenerator-Instanz uebernommen, damit Tests ihn nach dem
    // Instanziieren, aber vor der Schwierigkeitswahl setzen koennen.
    Ref<RandomNumberGenerator> rng;
    Int step = Step::NAME_INPUT;
    String last_error;
    Int finish_count = 0;
    Ref<CharacterCreationRules> _rules;
    Ref<CharacterData> _character;
    Int _guessed_gender = 0;
    // Original Zeilen 1100-1152: Namenspuffer waehrend der zeichenweisen
    // GETU$-Eingabe (siehe docs/character_creation_analysis.md Abschnitt 2.1).
    String _typed_name_buffer;
    // Original Zeilen 1168/1180-1182: Text der Sicherheitsnachfrage-Antwort,
    // bleibt fuer GENDER_RESULT_DISPLAY_SECONDS sichtbar (siehe Zeile 1200).
    String gender_result_message;
    bool _showing_gender_result = false;
    // Nr. 274: Flanke der Punktevergabe, siehe _process().
    bool _was_revealing = false;
    Ref<TextureRect> _header;
    Ref<DddBitmapLabel> _paragraph_label;
    Ref<CharacterNameFieldView> _name_field_view;
    Ref<DddBitmapLabel> _gender_question_label;
    Ref<DddBitmapLabel> _gender_result_label;
    Ref<DddBitmapLabel> _attribute_intro_label;
    Ref<DddBitmapLabel> _attribute_values_header_label;
    Ref<AttributeValuesView> _attribute_values_view;
    Ref<DddBitmapLabel> _primary_stat_prompt_label;
    Ref<DddBitmapLabel> _primary_stat_prompt_highlight_label;
    Ref<DddBitmapLabel> _chosen_stat_result_label;
    Ref<DddBitmapLabel> _difficulty_prompt_label;
    Ref<DddBitmapLabel> _difficulty_prompt_highlight_label;
    Ref<DddBitmapLabel> _combat_focus_prompt_label;
    Ref<DddBitmapLabel> _combat_focus_prompt_highlight_label;
    Ref<DddBitmapLabel> _final_text_label;
    Ref<DddBitmapLabel> _final_confirm_label;
    Ref<StartMenuCursor> _prompt_cursor;

    CharacterCreationController();
    void _onready() override;
    void _ready() override;
    bool is_showing_name_or_gender_screen();
    Int get_step();
    Ref<CharacterData> get_character();
    Ref<CharacterCreationRules> _get_rules();
    bool submit_name(String player_name);
    void confirm_gender(bool is_guess_correct);
    void _start_gender_result_timer();
    void _on_gender_result_timeout();
    void choose_primary_stat(Int stat_index);
    void choose_difficulty(Int difficulty);
    void choose_combat_focus(Int focus);
    String _chosen_stat_result_text(Int stat_index);
    String _final_confirm_text();
    String _attribute_intro_text();
    void confirm_character(bool accept);
    void restart_creation();
    void _finish();
    Ref<GameStateData> _get_game_state();
    bool _bonus_reveal_running();
    void _process(double _delta) override;
    void _unhandled_input(Ref<InputEvent> event) override;
    void _handle_name_input_key(Ref<InputEventKey> key_event);
    String _character_from_key_event(Ref<InputEventKey> key_event);
    void _handle_gender_confirm_key(Ref<InputEventKey> key_event);
    void _handle_primary_stat_key(Ref<InputEventKey> key_event);
    void _handle_difficulty_key(Ref<InputEventKey> key_event);
    void _handle_combat_focus_key(Ref<InputEventKey> key_event);
    void _handle_final_confirm_key(Ref<InputEventKey> key_event);
    void _consume_input();
    void _update_display();
    void _update_prompt_cursor();
};

}  // namespace ddd
