#include "game/ui/ddd_player_status_panel.h"

#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/ui/ddd_bitmap_label.h"

namespace ddd {

void DddPlayerStatusPanel::_onready() {
    Control::_onready();
    _name_label = cast<DddBitmapLabel>(get_node_or_null("NameLabel"_s));
    _gender_label = cast<DddBitmapLabel>(get_node_or_null("GenderLabel"_s));
    _vitality_label = cast<DddBitmapLabel>(get_node_or_null("VitalityLabel"_s));
    _astral_label = cast<DddBitmapLabel>(get_node_or_null("AstralLabel"_s));
    _attack_label = cast<DddBitmapLabel>(get_node_or_null("AttackLabel"_s));
    _defense_label = cast<DddBitmapLabel>(get_node_or_null("DefenseLabel"_s));
    _strength_label = cast<DddBitmapLabel>(get_node_or_null("StrengthLabel"_s));
    _dexterity_label = cast<DddBitmapLabel>(get_node_or_null("DexterityLabel"_s));
    _intelligence_label = cast<DddBitmapLabel>(get_node_or_null("IntelligenceLabel"_s));
    _charisma_label = cast<DddBitmapLabel>(get_node_or_null("CharismaLabel"_s));
    _experience_label = cast<DddBitmapLabel>(get_node_or_null("ExperienceLabel"_s));
    _gold_label = cast<DddBitmapLabel>(get_node_or_null("GoldLabel"_s));
    _food_label = cast<DddBitmapLabel>(get_node_or_null("FoodLabel"_s));
    _condition_label = cast<DddBitmapLabel>(get_node_or_null("ConditionLabel"_s));
    _spell_shield_label = cast<DddBitmapLabel>(get_node_or_null("SpellShieldLabel"_s));
    _spell_agility_label = cast<DddBitmapLabel>(get_node_or_null("SpellAgilityLabel"_s));
    _spell_freeze_label = cast<DddBitmapLabel>(get_node_or_null("SpellFreezeLabel"_s));
}

const Dictionary& DddPlayerStatusPanel::GENDER_GLYPHS() {
    static const Dictionary value = dict({{CharacterData::Gender::MALE, "♂"_s}, {CharacterData::Gender::FEMALE, "♀"_s}});
    return value;
}

const TypedArray<String>& DddPlayerStatusPanel::SPELL_SHIELD_LETTERS() {
    static const TypedArray<String> value = array_of<String>({"S"_s, "L"_s});
    return value;
}

void DddPlayerStatusPanel::_ready() {
    _configure_colors();
    clear();
}

void DddPlayerStatusPanel::_configure_colors() {
    if (_name_label != nullptr) {
        _name_label->set_font_color(COLOR_WHITE);
    }
    if (_gender_label != nullptr) {
        // $15C6/$15C8 setzt das Farb-RAM der Symbolzelle auf 1 -- dasselbe
        // Weiss wie der Name daneben.
        _gender_label->set_font_color(COLOR_WHITE);
    }
    if (_vitality_label != nullptr) {
        _vitality_label->set_font_color(COLOR_LIGHT_GREEN);
    }
    if (_astral_label != nullptr) {
        _astral_label->set_font_color(COLOR_CYAN);
    }
    if (_attack_label != nullptr) {
        _attack_label->set_font_color(COLOR_LIGHT_RED);
    }
    if (_defense_label != nullptr) {
        _defense_label->set_font_color(COLOR_GREEN);
    }
    if (_strength_label != nullptr) {
        _strength_label->set_font_color(COLOR_PURPLE);
    }
    if (_dexterity_label != nullptr) {
        _dexterity_label->set_font_color(COLOR_YELLOW);
    }
    if (_intelligence_label != nullptr) {
        _intelligence_label->set_font_color(COLOR_LIGHT_GREY);
    }
    if (_charisma_label != nullptr) {
        _charisma_label->set_font_color(COLOR_LIGHT_BLUE);
    }
    if (_experience_label != nullptr) {
        _experience_label->set_font_color(COLOR_LIGHT_GREEN);
    }
    if (_gold_label != nullptr) {
        _gold_label->set_font_color(COLOR_YELLOW);
    }
    if (_food_label != nullptr) {
        _food_label->set_font_color(COLOR_ORANGE);
    }
    // ConditionLabel-Farbe ist zustandsabhaengig (weiss/hellgruen/violett,
    // siehe docs/status_panel_analysis.md Abschnitt 4) und wird deshalb
    // nicht hier fest gesetzt, sondern in _redraw_condition().
    //
    // Die drei Zaubereffekt-Zellen haben dagegen je eine feste Farbe, die
    // das Original beim Zaubern ins Farb-RAM pokt: Schutz-/Lichtschild
    // gelb (Z. 325/341: POKE55726,7), Gewandtheit cyan (Z. 345:
    // POKE55728,3), Zeit gefrieren hellgrau (Z. 373: POKE55730,15).
    if (_spell_shield_label != nullptr) {
        _spell_shield_label->set_font_color(COLOR_YELLOW);
    }
    if (_spell_agility_label != nullptr) {
        _spell_agility_label->set_font_color(COLOR_CYAN);
    }
    if (_spell_freeze_label != nullptr) {
        _spell_freeze_label->set_font_color(COLOR_LIGHT_GREY);
    }
}

void DddPlayerStatusPanel::bind_game_state(Ref<GameStateData> game_state) {
    if (_bound_game_state == game_state) {
        return;
    }
    if (_bound_game_state != nullptr
        && _bound_game_state->character_updated.is_connected(
            method(this, &DddPlayerStatusPanel::_on_character_updated, "_on_character_updated"_s))) {
        _bound_game_state->character_updated.disconnect(
            method(this, &DddPlayerStatusPanel::_on_character_updated, "_on_character_updated"_s));
    }
    _bound_game_state = game_state;
    if (_bound_game_state != nullptr) {
        // Ein neuer Kasten zeigt immer den Stand von jetzt (Nr. 542).
        _bound_game_state->status_gold_held = false;
        _bound_game_state->status_values_held = false;
        _bound_game_state->character_updated.connect(method(this, &DddPlayerStatusPanel::_on_character_updated, "_on_character_updated"_s));
        update_from_character(_bound_game_state->character);
    }
}

void DddPlayerStatusPanel::_on_character_updated(Ref<CharacterData> character) {
    bool gold_held = character != nullptr && _bound_game_state->status_gold_held;
    if (character != nullptr && _bound_game_state->status_values_held) {
        if (!gold_held) {
            _show_gold(character);
        }
        return;
    }
    String gold_text = _gold_label != nullptr ? _gold_label->text : ""_s;
    update_from_character(character);
    if (gold_held && _gold_label != nullptr) {
        _gold_label->set_text(gold_text);
    }
}

void DddPlayerStatusPanel::_show_gold(Ref<CharacterData> character) {
    if (_gold_label != nullptr) {
        _gold_label->set_text("GOLDSTCK.:%s"_s % _digits(character->gold, 5));
    }
}

void DddPlayerStatusPanel::clear() {
    update_from_character(nullptr);
}

void DddPlayerStatusPanel::update_from_character(Ref<CharacterData> character) {
    if (character == nullptr) {
        _set_all_labels_to_empty_state();
        clear_status_line();
        return;
    }
    if (_name_label != nullptr) {
        _name_label->set_text(character->character_name.substr(0, NAME_MAX_COLUMNS));
    }
    if (_gender_label != nullptr) {
        _gender_label->set_text(GENDER_GLYPHS().get(character->gender, ""_s).to<String>());
    }
    if (_vitality_label != nullptr) {
        _vitality_label->set_text("VITAL.:%s(%s)"_s % array({_digits(character->vitality, 3), _digits(character->vitality_max, 3)}));
    }
    if (_astral_label != nullptr) {
        _astral_label->set_text(
            "ASTRAL:%s(%s)"_s % array({_digits(character->astral_energy, 3), _digits(character->astral_energy_max, 3)}));
    }
    if (_attack_label != nullptr) {
        _attack_label->set_text("ANG.:%s"_s % _digits(character->attack, 2));
    }
    if (_defense_label != nullptr) {
        _defense_label->set_text("VER.:%s"_s % _digits(character->defense, 2));
    }
    if (_strength_label != nullptr) {
        _strength_label->set_text("STR.:%s"_s % _digits(character->strength, 2));
    }
    if (_dexterity_label != nullptr) {
        _dexterity_label->set_text("GES.:%s"_s % _digits(character->dexterity, 2));
    }
    if (_intelligence_label != nullptr) {
        _intelligence_label->set_text("KLG.:%s"_s % _digits(character->intelligence, 2));
    }
    if (_charisma_label != nullptr) {
        _charisma_label->set_text("CHA.:%s"_s % _digits(character->charisma, 2));
    }
    if (_experience_label != nullptr) {
        _experience_label->set_text("ERF.:%s(%s)"_s % array({_digits(character->experience, 6), _digits(character->level, 2)}));
    }
    _show_gold(character);
    if (_food_label != nullptr) {
        _food_label->set_text("NAHR.VORRAT:%s"_s % _digits(character->food, 3));
    }
    refresh_status_line(character);
}

// Ein Zahlenfeld des Statuskastens, genau wie das Original es baut:
// `RIGHT$("00…"+MID$(STR$(wert),2), breite)` (Z. 466-469). Das heisst mit
// Nullen von links auffuellen UND von rechts abschneiden -- ein zu grosser
// Wert verschiebt die Zeile also nicht, er verliert seine hoechsten
// Stellen. Ohne das Abschneiden wuerde z.B. eine sechsstellige
// Erfahrungsanzeige ab 1.000.000 die Klammer mit der Stufe aus dem Kasten
// druecken. Negative Werte kommen im Original nicht vor (alle
// Schreibstellen klemmen auf >= 0), deshalb genuegt hier maxi().
String DddPlayerStatusPanel::_digits(Int value, Int width) {
    String padded = str(maxi(value, 0)).lpad(width, "0"_s);
    return padded.substr(padded.length() - width, width);
}

// Originalgetreue Statuszeile (siehe docs/status_panel_analysis.md
// Abschnitt 4): Zeile 10 des Statuskastens mit sechs unabhaengig
// beschriebenen Zellen -- Gift (Spalte 24/25), Betaeubung (27) und die drei
// Zaubereffekt-Zellen (30/32/34). Signalbasiert ueber
// update_from_character()/character_updated aufgerufen, kein Polling pro
// Frame.
void DddPlayerStatusPanel::refresh_status_line(Ref<CharacterData> character) {
    if (character == nullptr) {
        clear_status_line();
        return;
    }
    set_poison_status(character->poison_level);
    set_stunned_status(character->stunned);
    set_spell_effects(_format_active_effects(character->active_effects));
}

void DddPlayerStatusPanel::clear_status_line() {
    set_poison_status(0);
    set_stunned_status(false);
    set_spell_effects(""_s);
    if (_condition_label != nullptr) {
        _condition_label->set_text(""_s);
        _clear_condition_color_split();
    }
}

// Original (docs/status_panel_analysis.md Abschnitt 4): das `G` in Spalte
// 24 ist IMMER sichtbar -- weiss wenn gesund (Z. 469 ueberdruckt es mit
// `{9D}{9D}{05}G`), hellgruen sobald Gift wirkt (Z. 200/267:
// `POKE55720,13`). Der Giftfaktor 1-9 steht als Ziffer daneben in Spalte 25
// (`POKE1449,48+PO`).
void DddPlayerStatusPanel::set_poison_status(Int factor) {
    _poison_factor = factor;
    _redraw_condition();
}

// Original: violettes `B` in Spalte 27 (Z. 198: `POKE55723,4:POKE1451,2`).
// Es ersetzt die Giftanzeige NICHT -- beide Zellen sind unabhaengig und
// koennen gleichzeitig stehen.
void DddPlayerStatusPanel::set_stunned_status(bool active) {
    _is_stunned = active;
    _redraw_condition();
}

void DddPlayerStatusPanel::_redraw_condition() {
    if (_condition_label == nullptr) {
        return;
    }
    String health_text = "G"_s;
    Color health_color = COLOR_WHITE;
    if (_poison_factor > 0) {
        health_text = "G%d"_s % _poison_factor;
        health_color = COLOR_LIGHT_GREEN;
    }
    if (!_is_stunned) {
        _condition_label->set_text(health_text);
        _condition_label->set_font_color(health_color);
        _clear_condition_color_split();
        return;
    }
    // Gift und Betaeubung stehen im Original in derselben Bildschirmzeile,
    // aber in verschiedenen Spalten und verschiedenen Farben. Ein
    // DddBitmapLabel kann genau EINEN Farbwechsel je Zeile -- mehr braucht
    // es hier auch nicht, weil die Betaeubung immer rechts steht.
    _condition_label->set_text(health_text.rpad(STUN_COLUMN_OFFSET) + "B"_s);
    _condition_label->set_font_color(health_color);
    _condition_label->set_line_colors(array_of<Color>({health_color}));
    _condition_label->set_line_color_splits(array_of<Int>({STUN_COLUMN_OFFSET}));
    _condition_label->set_line_colors_secondary(array_of<Color>({COLOR_PURPLE}));
}

void DddPlayerStatusPanel::_clear_condition_color_split() {
    if (_condition_label == nullptr) {
        return;
    }
    _condition_label->set_line_colors(TypedArray<Color>());
    _condition_label->set_line_color_splits(TypedArray<Int>());
    _condition_label->set_line_colors_secondary(TypedArray<Color>());
}

// Original (live per vice-mcp gegen die Totenkopf-Sequenz auf
// Golden_Disk_89-05_s1.d64 verifiziert, siehe
// docs/death_scene_implementation.md): nach dem Tod ersetzt das graue
// Wort "TOT" die Gift-/Betaeubungsanzeige in der Statuszeile; der
// Zaubereffekt-Bereich bleibt leer. Alle anderen Statuswerte (Name,
// Vitalitaet, Kampfwerte usw.) bleiben unveraendert sichtbar -- nur diese
// eine Zeile aendert sich.
//
// **Die Farbe ist Index 12 (Mittelgrau), nicht Index 15 (Hellgrau)**
// (Abweichung Nr. 249, 2026-09-04). `ddd.twnr.prg` Z. 10019 lautet
// `PRINTSPC(24)"{98}TOT` -- `{98}` ist PETSCII 152, also Farbindex 12; der
// Farb-RAM-Dump der Todesszene hatte denselben Index 12 gemessen und
// docs/death_scene_implementation.md schrieb ihn seit dem 2026-08-11
// namentlich hin. Die Umsetzung griff trotzdem zu COLOR_LIGHT_GREY, weil
// das die einzige Graukonstante der Klasse war -- und kein Pruefmass sah
// hin. `twnr` ist der einzige der achtzehn Treiber ohne die
// Gift-/Betaeubungszelle; alle uebrigen siebzehn zeigen dort das `G`.
void DddPlayerStatusPanel::show_dead_condition() {
    if (_condition_label != nullptr) {
        _condition_label->set_text("TOT"_s);
        _condition_label->set_font_color(COLOR_MEDIUM_GREY);
        _clear_condition_color_split();
    }
    set_spell_effects(""_s);
}

// Die aktiven Zaubereffekte als Buchstabenmenge (`S`/`L`/`G`/`Z`). Sie
// landen an den drei festen Spalten des Originals (30/32/34, siehe
// docs/status_panel_analysis.md Abschnitt 4), nicht aneinandergereiht:
// jedes Zeichen hat dort seine eigene Bildschirmzelle und seine eigene
// Farbe, und eine abgelaufene Wirkung loescht genau ihre Zelle
// (Z. 275-279).
void DddPlayerStatusPanel::set_spell_effects(String letters) {
    _spell_effect_letters = letters;
    _redraw_spell_effects();
}

void DddPlayerStatusPanel::_redraw_spell_effects() {
    String shield = ""_s;
    for (String letter : SPELL_SHIELD_LETTERS()) {
        if (_spell_effect_letters.contains(letter)) {
            shield = letter;
            break;
        }
    }
    _set_spell_cell(_spell_shield_label, shield);
    _set_spell_cell(_spell_agility_label, _spell_effect_letters.contains(SPELL_AGILITY_LETTER) ? SPELL_AGILITY_LETTER : ""_s);
    _set_spell_cell(_spell_freeze_label, _spell_effect_letters.contains(SPELL_FREEZE_LETTER) ? SPELL_FREEZE_LETTER : ""_s);
}

void DddPlayerStatusPanel::_set_spell_cell(Ref<DddBitmapLabel> label, String letter) {
    if (label != nullptr) {
        label->set_text(letter);
    }
}

String DddPlayerStatusPanel::_format_active_effects(Array active_effects) {
    if (active_effects.is_empty()) {
        return ""_s;
    }
    TypedArray<String> letters;
    for (Variant effect : active_effects) {
        letters.append(to_string(effect));
    }
    return ""_s.join(PackedStringArray(letters));
}

void DddPlayerStatusPanel::_set_all_labels_to_empty_state() {
    if (_name_label != nullptr) {
        _name_label->set_text(NO_CHARACTER_TEXT);
    }
    if (_gender_label != nullptr) {
        _gender_label->set_text(""_s);
    }
    for (Ref<DddBitmapLabel> label : array_of<Ref<DddBitmapLabel>>(
             {_vitality_label, _astral_label, _attack_label, _defense_label, _strength_label, _dexterity_label, _intelligence_label,
              _charisma_label, _experience_label, _gold_label, _food_label})) {
        if (label != nullptr) {
            label->set_text(""_s);
        }
    }
}

static const ClassBinder<DddPlayerStatusPanel> binder_DddPlayerStatusPanel(
    "DddPlayerStatusPanel", "res://scripts/ui/ddd_player_status_panel.gd", [](ClassInfo& c) {
        c.constant("COLOR_LIGHT_GREEN", [] { return Variant(DddPlayerStatusPanel::COLOR_LIGHT_GREEN); });
        c.constant("COLOR_LIGHT_RED", [] { return Variant(DddPlayerStatusPanel::COLOR_LIGHT_RED); });
        c.constant("COLOR_YELLOW", [] { return Variant(DddPlayerStatusPanel::COLOR_YELLOW); });
        c.constant("COLOR_LIGHT_BLUE", [] { return Variant(DddPlayerStatusPanel::COLOR_LIGHT_BLUE); });
        c.field("_attack_label", &DddPlayerStatusPanel::_attack_label);
    });

}  // namespace ddd
