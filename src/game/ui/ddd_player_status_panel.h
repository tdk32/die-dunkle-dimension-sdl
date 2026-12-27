// Uebersetzt aus scripts/ui/ddd_player_status_panel.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CharacterData;
class DddBitmapLabel;
class GameStateData;

// Originalgetreue Statusanzeige mit der DDD-Bitmapschrift. Ersetzt das
// provisorische PlayerStatusPanel (moderne Control-Labels) im normalen
// Ingame-Bildschirm.
//
// Massgebliche Analyse: docs/status_panel_analysis.md -- dort steht der
// Kasten Zeile fuer Zeile, mit den PETSCII-Farbbytes aus `ddd.twna.prg`
// Z. 466-469/475, der Namenszeile aus der Maschinenroutine $15B6 und einem
// Abgleich gegen Bildschirm- UND Farb-RAM einer laufenden Partie.
// `ANG.`/`VER.` (nicht `ATT.`/`PAR.`): die Referenzauflage schreibt in
// Z. 21/475 `ATT.:`/`PAR.:`, die G64 in JEDEM Treiber `ANG.:`/`VER.:`,
// und das Handbuch nennt die Werte ANGRIFF (ANG) und VERTEIDIGUNG (VER)
// (Kap. 1.5). Damit greift die Projektregel aus AGENTS.md samt ihrem
// Zusatz "die G64 gilt erst recht, wenn das Handbuch ihr recht gibt".
// Abweichung Nr. 171; die alte Gegenentscheidung stand in
// docs/ingame_screen_layout_analysis.md Abschnitt 4.
class DddPlayerStatusPanel : public Control {
    DDD_CLASS(DddPlayerStatusPanel, Control)
public:
    // dschwen-Palettenfarben je Feld. Zuordnung Farbindex -> Feld live gegen
    // das Farb-RAM $D800 der Originalpartie geprueft (siehe
    // docs/status_panel_analysis.md Abschnitt 5).
    static constexpr Color COLOR_WHITE = Color(1.0, 1.0, 1.0);
    static constexpr Color COLOR_LIGHT_GREEN = Color(154.0 / 255.0, 210.0 / 255.0, 132.0 / 255.0);
    static constexpr Color COLOR_CYAN = Color(112.0 / 255.0, 164.0 / 255.0, 178.0 / 255.0);
    static constexpr Color COLOR_LIGHT_RED = Color(154.0 / 255.0, 103.0 / 255.0, 89.0 / 255.0);
    static constexpr Color COLOR_GREEN = Color(88.0 / 255.0, 141.0 / 255.0, 67.0 / 255.0);
    static constexpr Color COLOR_PURPLE = Color(111.0 / 255.0, 61.0 / 255.0, 134.0 / 255.0);
    static constexpr Color COLOR_YELLOW = Color(184.0 / 255.0, 199.0 / 255.0, 111.0 / 255.0);
    static constexpr Color COLOR_LIGHT_GREY = Color(149.0 / 255.0, 149.0 / 255.0, 149.0 / 255.0);
    // Farbindex 12 (Mittelgrau). Einziger Verwender: die "TOT"-Zeile des
    // Todestreibers `twnr` (Z. 10019 `PRINTSPC(24)"{98}TOT`; `{98}` = PETSCII
    // 152 = Farbindex 12). Nicht mit COLOR_LIGHT_GREY (Index 15) verwechseln --
    // das war Abweichung Nr. 249.
    static constexpr Color COLOR_MEDIUM_GREY = Color(108.0 / 255.0, 108.0 / 255.0, 108.0 / 255.0);
    static constexpr Color COLOR_LIGHT_BLUE = Color(108.0 / 255.0, 94.0 / 255.0, 181.0 / 255.0);
    static constexpr Color COLOR_ORANGE = Color(111.0 / 255.0, 79.0 / 255.0, 37.0 / 255.0);
    inline static const String NO_CHARACTER_TEXT = "KEIN CHARAKTER"_s;
    static constexpr Int LINE_HEIGHT = 8;
    // Feldbreite des Namens im Original: die Maschinenroutine $15B6 kopiert
    // genau 13 Bytes aus $C03B nach Zeile 1 Spalte 24-36 (siehe
    // docs/status_panel_analysis.md Abschnitt 2) -- dieselbe Obergrenze, die
    // CharacterCreationRules.MAX_NAME_LENGTH schon bei der Eingabe durchsetzt.
    // Hier steht sie als Anzeigeschranke, damit ein zu langer Name das
    // Geschlechtssymbol in Spalte 38 nicht ueberschreiben kann.
    static constexpr Int NAME_MAX_COLUMNS = 13;
    // Bildschirmcode $1E + Geschlecht ($15CB: `LDA $C00E / ADC #$1E`), also
    // Mars fuer maennlich und Venus fuer weiblich. Die beiden Glyphen stehen im
    // Original-Zeichensatz an genau diesen zwei Stellen (ddd.chra.prg Zeichen
    // 30/31, siehe tools/extract_ingame_font.py).
    static const Dictionary& GENDER_GLYPHS();
    // Spaltenversatz der Betaeubungsanzeige innerhalb der Statuszeile: das
    // Original pokt sie nach $05AB (Zeile 10, Spalte 27, Z. 198), waehrend die
    // Giftanzeige in Spalte 24/25 stehen bleibt. Beide sind unabhaengig --
    // Betaeubung ersetzt die Giftanzeige NICHT.
    static constexpr Int STUN_COLUMN_OFFSET = 3;
    // Zaubereffekt-Buchstaben (Z. 325/341/345/373). `S` und `L` teilen sich
    // Spalte 30, weil sie sich im Original gegenseitig ausschliessen
    // (Z. 323/339 verweigern den zweiten Zauber, solange der erste laeuft).
    static const TypedArray<String>& SPELL_SHIELD_LETTERS();
    inline static const String SPELL_AGILITY_LETTER = "G"_s;
    inline static const String SPELL_FREEZE_LETTER = "Z"_s;

    Ref<DddBitmapLabel> _name_label;
    Ref<DddBitmapLabel> _gender_label;
    Ref<DddBitmapLabel> _vitality_label;
    Ref<DddBitmapLabel> _astral_label;
    Ref<DddBitmapLabel> _attack_label;
    Ref<DddBitmapLabel> _defense_label;
    Ref<DddBitmapLabel> _strength_label;
    Ref<DddBitmapLabel> _dexterity_label;
    Ref<DddBitmapLabel> _intelligence_label;
    Ref<DddBitmapLabel> _charisma_label;
    Ref<DddBitmapLabel> _experience_label;
    Ref<DddBitmapLabel> _gold_label;
    Ref<DddBitmapLabel> _food_label;
    Ref<DddBitmapLabel> _condition_label;
    Ref<DddBitmapLabel> _spell_shield_label;
    Ref<DddBitmapLabel> _spell_agility_label;
    Ref<DddBitmapLabel> _spell_freeze_label;
    Ref<GameStateData> _bound_game_state;
    Int _poison_factor = 0;
    bool _is_stunned = false;
    String _spell_effect_letters;

    void _onready() override;
    void _ready() override;
    void _configure_colors();
    void bind_game_state(Ref<GameStateData> game_state);
    void _on_character_updated(Ref<CharacterData> character);
    void _show_gold(Ref<CharacterData> character);
    void clear();
    void update_from_character(Ref<CharacterData> character);
    static String _digits(Int value, Int width);
    void refresh_status_line(Ref<CharacterData> character);
    void clear_status_line();
    void set_poison_status(Int factor);
    void set_stunned_status(bool active);
    void _redraw_condition();
    void _clear_condition_color_split();
    void show_dead_condition();
    void set_spell_effects(String letters);
    void _redraw_spell_effects();
    void _set_spell_cell(Ref<DddBitmapLabel> label, String letter);
    String _format_active_effects(Array active_effects);
    void _set_all_labels_to_empty_state();
};

}  // namespace ddd
