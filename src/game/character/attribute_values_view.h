// Uebersetzt aus scripts/character/attribute_values_view.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class DddBitmapLabel;

// Pixelgenaue Anzeige der vier Eigenschaftswerte (+ Kampfwerte) waehrend der
// Charaktererstellung (siehe docs/character_creation_analysis.md Abschnitt
// 2.4-2.7 und docs/assets/character_creation/attribute_screen_state.json).
// Original-Subroutine GOSUB9000 (ddd.prep.prg Zeile 9000/9010): STÄRKE
// hellrot, GESCHICKL. gelb, KLUGHEIT hellgruen, CHARISMA cyan; ATTACKE lila,
// PARADE orange (Zeile 1392).
class AttributeValuesView : public Control {
    DDD_CLASS(AttributeValuesView, Control)
public:
    // Abweichung Nr. 185: die rechte Beschriftung einer Zeile steht NICHT auf
    // einer festen Spalte. BASIC druckt eine Zahl mit einem Vorzeichenplatz
    // davor UND einem Leerzeichen dahinter -- wird der linke Wert zweistellig,
    // wandert alles rechts davon eine Spalte weiter:
    //
    //   9000 PRINTSPC(8)"...STÄRKE:"A(0)" ...GESCHICKL.:"A(1)
    //        Spalte 8 + "STÄRKE:" (7) -> Wert ab 15, ein Literalleerzeichen
    //        -> "GESCHICKL.:" auf Spalte 18 + Stellenzahl von A(0)
    //   9010 PRINT"...{1D}x6 KLUGHEIT:"A(2)"   ...CHARISMA:"A(3)
    //        Spalte 6 + "KLUGHEIT:" (9) -> Wert ab 15, drei Literalleerzeichen
    //        -> "CHARISMA:" auf Spalte 20 + Stellenzahl von A(2)
    //
    // Das ist der Regelfall, nicht der Sonderfall: Zeile 1372 deckelt die vier
    // Grundeigenschaften erst bei 12, und schon "mittel" verteilt sechs
    // Zufallspunkte. Live gemessen (Original, STÄRKE 10): "GESCHICKL.:" steht
    // auf Spalte 20, der Port setzte sie fest auf 19.
    static constexpr Int CELL_WIDTH = 8;
    static constexpr Int DEXTERITY_COLUMN_BASE = 18;
    static constexpr Int CHARISMA_COLUMN_BASE = 20;
    // Original Zeile 1374: "FORJ=0TO250:NEXT" -- live per Echtzeit-Sampling
    // gemessen (docs/assets/character_creation/attribute_screen_state.json,
    // Abschnitt "random_bonus_animation"), keine feste Hardware-Taktkonstante.
    static constexpr double BONUS_POINT_REVEAL_SECONDS = 0.42;

    // Reihenfolge folgt CharacterCreationRules.STAT_FIELD_NAMES
    // (0=Staerke, 1=Geschickl., 2=Klugheit, 3=Charisma).
    Ref<DddBitmapLabel> _strength_label;
    Ref<DddBitmapLabel> _dexterity_label;
    Ref<DddBitmapLabel> _intelligence_label;
    Ref<DddBitmapLabel> _charisma_label;
    Ref<DddBitmapLabel> _attack_label;
    Ref<DddBitmapLabel> _defense_label;
    TypedArray<Int> _values;
    // Original Zeilen 1372-1376: Warteschlange der noch anzuzeigenden
    // Zufallsbonuspunkte (siehe animate_bonus_points). Laeuft ueber `_process()`
    // ab (analog zu StartMenuCursor/CharacterNameFieldView), damit sie ueber
    // `advance_bonus_reveal()` auch deterministisch in Tests steuerbar ist --
    // das Projekt-Testframework unterstuetzt kein `await` in Testfunktionen.
    TypedArray<Int> _pending_reveal_indices;
    double _reveal_elapsed = 0.0;

    AttributeValuesView();
    void _onready() override;
    void _ready() override;
    void _process(double delta) override;
    TypedArray<Int> get_values();
    void set_values(Int strength, Int dexterity, Int intelligence, Int charisma);
    void set_combat_values(Int attack, Int defense);
    void clear_combat_values();
    void animate_bonus_points(TypedArray<Int> base_values, TypedArray<Int> applied_stat_indices);
    bool advance_bonus_reveal();
    bool has_pending_bonus_reveal();
    void _reveal_one_point();
    void _refresh_stat_labels();
    void _apply_flowing_columns();
    static Int digit_count(Int value);
    void _move_to_column(Ref<Control> label, Int column);
};

}  // namespace ddd
