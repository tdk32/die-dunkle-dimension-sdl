#include "game/character/attribute_values_view.h"

#include "game/ui/ddd_bitmap_label.h"

namespace ddd {

AttributeValuesView::AttributeValuesView() {
    _values = array_of<Int>({5, 5, 5, 5});
}

void AttributeValuesView::_onready() {
    Control::_onready();
    _strength_label = cast<DddBitmapLabel>(get_node_or_null("StrengthLabel"_s));
    _dexterity_label = cast<DddBitmapLabel>(get_node_or_null("DexterityLabel"_s));
    _intelligence_label = cast<DddBitmapLabel>(get_node_or_null("IntelligenceLabel"_s));
    _charisma_label = cast<DddBitmapLabel>(get_node_or_null("CharismaLabel"_s));
    _attack_label = cast<DddBitmapLabel>(get_node_or_null("AttackLabel"_s));
    _defense_label = cast<DddBitmapLabel>(get_node_or_null("DefenseLabel"_s));
}

void AttributeValuesView::_ready() {
    _refresh_stat_labels();
}

void AttributeValuesView::_process(double delta) {
    if (_pending_reveal_indices.is_empty()) {
        return;
    }
    _reveal_elapsed += delta;
    while (_reveal_elapsed >= BONUS_POINT_REVEAL_SECONDS && !_pending_reveal_indices.is_empty()) {
        _reveal_elapsed -= BONUS_POINT_REVEAL_SECONDS;
        _reveal_one_point();
    }
}

TypedArray<Int> AttributeValuesView::get_values() {
    return _values.duplicate();
}

// Sofortige Anzeige (Original: GOSUB9000 direkt nach Grundwert-/Bonuswahl,
// siehe Zeile 1220/1270 -- kein Verzoegerungseffekt bei diesen Schritten).
void AttributeValuesView::set_values(Int strength, Int dexterity, Int intelligence, Int charisma) {
    _pending_reveal_indices.clear();
    _values = array_of<Int>({strength, dexterity, intelligence, charisma});
    _refresh_stat_labels();
}

void AttributeValuesView::set_combat_values(Int attack, Int defense) {
    if (_attack_label != nullptr) {
        _attack_label->set_text("ATTACKE: %d"_s % attack);
    }
    if (_defense_label != nullptr) {
        _defense_label->set_text("PARADE: %d"_s % defense);
    }
}

// Abweichung Nr. 278: **leer, nicht null.** ATTACKE und PARADE stehen im
// Original erst ab Z. 1392, also NACH der A/V-Wahl; davor ist die Zeile
// leer (belegt in `docs/assets/character_creation/attribute_screen_ram.json`
// und `chosen_stat_verdict_ram_male.json`, Zeile 14 in beiden).
//
// Beim ersten Durchlauf faellt das nicht auf -- die Szene startet mit
// `text = ""`. Erst Z. 1402 (`IFU$="N"THENRUN`) fuehrt zurueck, und ein
// `set_combat_values(0, 0)` haette dort `"ATTACKE: 0"` hinterlassen. Am
// laufenden Port nachgestellt (2026-09-07): im zweiten Anlauf standen
// beide Nullzeilen sichtbar auf Zeile 14.
void AttributeValuesView::clear_combat_values() {
    if (_attack_label != nullptr) {
        _attack_label->set_text(""_s);
    }
    if (_defense_label != nullptr) {
        _defense_label->set_text(""_s);
    }
}

// Startet die Original-Zufallsbonus-Enthuellung (siehe
// docs/assets/character_creation/attribute_screen_state.json,
// "random_bonus_animation"): zeigt zunaechst `base_values` und erhoeht sie
// anschliessend ueber `_process()` in der tatsaechlich gewuerfelten
// Reihenfolge `applied_stat_indices` (siehe
// CharacterCreationRules.apply_difficulty_bonus), mit
// BONUS_POINT_REVEAL_SECONDS Pause je Punkt. Rein kosmetisch -- der
// uebergebene Charakter besitzt zu diesem Zeitpunkt bereits die finalen
// Werte (siehe CharacterCreationController.choose_difficulty).
void AttributeValuesView::animate_bonus_points(TypedArray<Int> base_values, TypedArray<Int> applied_stat_indices) {
    _values = base_values.duplicate();
    _pending_reveal_indices = applied_stat_indices.duplicate();
    _reveal_elapsed = 0.0;
    _refresh_stat_labels();
}

// Fuer Tests: enthuellt sofort den naechsten noch ausstehenden Punkt, ohne
// auf `_process()`/Echtzeit zu warten (analog zu
// StartMenuCursor.advance_frame()). Gibt zurueck, ob noch ein Punkt anstand.
bool AttributeValuesView::advance_bonus_reveal() {
    if (_pending_reveal_indices.is_empty()) {
        return false;
    }
    _reveal_elapsed = 0.0;
    _reveal_one_point();
    return true;
}

bool AttributeValuesView::has_pending_bonus_reveal() {
    return !_pending_reveal_indices.is_empty();
}

void AttributeValuesView::_reveal_one_point() {
    Int stat_index = _pending_reveal_indices.pop_front();
    _values.set(stat_index, _values[stat_index] + 1);
    _refresh_stat_labels();
}

void AttributeValuesView::_refresh_stat_labels() {
    if (_strength_label != nullptr) {
        _strength_label->set_text("STÄRKE: %d"_s % _values[0]);
    }
    if (_dexterity_label != nullptr) {
        _dexterity_label->set_text("GESCHICKL.: %d"_s % _values[1]);
    }
    if (_intelligence_label != nullptr) {
        _intelligence_label->set_text("KLUGHEIT: %d"_s % _values[2]);
    }
    if (_charisma_label != nullptr) {
        _charisma_label->set_text("CHARISMA: %d"_s % _values[3]);
    }
    _apply_flowing_columns();
}

// Siehe DEXTERITY_COLUMN_BASE (Abweichung Nr. 185): die rechte Beschriftung
// folgt der Stellenzahl des linken Wertes derselben Zeile.
void AttributeValuesView::_apply_flowing_columns() {
    _move_to_column(_dexterity_label, DEXTERITY_COLUMN_BASE + digit_count(_values[0]));
    _move_to_column(_charisma_label, CHARISMA_COLUMN_BASE + digit_count(_values[2]));
}

// Stellenzahl so, wie das Original sie druckt. Negative Werte kommen in der
// Charaktererstellung nicht vor; kaeme je einer, druckte BASIC das
// Minuszeichen auf den Vorzeichenplatz und die Spalte bliebe gleich --
// deshalb zaehlt hier nur der Betrag.
Int AttributeValuesView::digit_count(Int value) {
    return str(absi(value)).length();
}

void AttributeValuesView::_move_to_column(Ref<Control> label, Int column) {
    if (label == nullptr) {
        return;
    }
    double target = double(column * CELL_WIDTH);
    double width = label->get_offset_right() - label->get_offset_left();
    label->set_offset_left(target);
    label->set_offset_right(target + width);
}

static const ClassBinder<AttributeValuesView> binder_AttributeValuesView(
    "AttributeValuesView", "res://scripts/character/attribute_values_view.gd", [](ClassInfo& c) {
        c.field("_attack_label", &AttributeValuesView::_attack_label);
        c.method("set_combat_values", &AttributeValuesView::set_combat_values);
        c.method("clear_combat_values", &AttributeValuesView::clear_combat_values);
        c.method("advance_bonus_reveal", &AttributeValuesView::advance_bonus_reveal);
    });

}  // namespace ddd
