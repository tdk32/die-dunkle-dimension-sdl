// Uebersetzt aus tests/test_ddd_player_status_panel.gd
#include "tests/suite.h"

#include "game/character/character_creation_rules.h"
#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/ui/c64_palette.h"
#include "game/ui/ddd_bitmap_font.h"
#include "game/ui/ddd_bitmap_label.h"
#include "game/ui/ddd_player_status_panel.h"
#include "game/ui/ingame_screen.h"

namespace ddd {

// Prueft die originalgetreue Statusanzeige (siehe
// docs/ingame_screen_layout_analysis.md Abschnitt 3/4).
class TestDddPlayerStatusPanel : public McpTestSuite {
    DDD_CLASS(TestDddPlayerStatusPanel, McpTestSuite)
public:
    Ref<GameStateData> _created_game_state;

    String suite_name() override;
    Ref<SceneTree> _scene_tree();
    Ref<GameStateData> _game_state();
    Ref<GameStateData> _reset_state();
    void _cleanup_created_state();
    void _notify_ready(Ref<Node> node);
    Ref<DddPlayerStatusPanel> _load_panel();
    Ref<CharacterData> _make_character();
    void test_uses_original_att_par_labels_not_screenshot_labels();
    void test_vitality_uses_three_digit_zero_padding();
    void test_colors_match_screenshot_derived_palette();
    void test_clears_to_empty_state_without_character();
    void test_bind_game_state_updates_automatically_on_heal();
    void test_condition_shows_poison_prefix_g();
    void test_condition_shows_white_g_when_healthy();
    void test_condition_poison_uses_light_green_color();
    void test_condition_shows_violet_b_beside_the_health_letter();
    void test_poison_and_stun_are_shown_at_the_same_time();
    void test_condition_drops_the_color_split_when_the_stun_ends();
    void test_spell_effects_are_empty_when_no_active_effects();
    void test_spell_effect_letters_use_their_own_cells_and_colors();
    void test_a_single_expired_effect_only_clears_its_own_cell();
    void test_clear_status_line_resets_condition_and_spell_effects();
    void test_name_row_shows_the_gender_symbol();
    void test_both_gender_glyphs_exist_in_the_original_font();
    void test_gender_symbol_disappears_without_a_character();
    void test_name_is_cut_to_the_original_field_width();
    void test_oversized_values_are_cut_from_the_right_like_right_dollar();
    void test_the_dead_condition_line_uses_colour_index_twelve();
    void test_the_dead_condition_line_replaces_poison_and_stun();
    void test_the_stun_letter_uses_c64_colour_index_four();
    void test_the_stun_letter_sits_three_columns_behind_the_health_letter();
};

String TestDddPlayerStatusPanel::suite_name() {
    return "ddd_player_status_panel"_s;
}

Ref<SceneTree> TestDddPlayerStatusPanel::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<GameStateData> TestDddPlayerStatusPanel::_game_state() {
    Ref<SceneTree> tree = _scene_tree();
    Ref<GameStateData> existing = cast<GameStateData>(tree->root->get_node_or_null("GameState"_s));
    if (existing != nullptr) {
        return existing;
    }
    _created_game_state = make<GameStateData>();
    _created_game_state->name = "GameState"_s;
    tree->root->add_child(_created_game_state);
    return _created_game_state;
}

Ref<GameStateData> TestDddPlayerStatusPanel::_reset_state() {
    Ref<GameStateData> state = _game_state();
    state->reset_for_tests();
    return state;
}

void TestDddPlayerStatusPanel::_cleanup_created_state() {
    if (_created_game_state != nullptr) {
        _created_game_state->queue_free();
        _created_game_state = nullptr;
    }
}

// **Ohne das ist jedes `@onready`-Feld der Szene null.** `add_child()`
// stellt NOTIFICATION_READY nicht selbst zu -- Godot tut das im naechsten
// Frame, und der headless-Ersatzlaeufer arbeitet alle Suiten in
// `_initialize()` ab, ohne einen einzigen Frame laufen zu lassen.
//
// Am 2026-09-07 gemessen (`IngameScreen`): der Knoten
// `ContentRoot/StatusPanelContainer` war im Baum, trug das richtige
// Skript, `node is DddPlayerStatusPanel` war wahr -- und
// `screen._status_panel_container` war null. Nach
// `propagate_notification(NOTIFICATION_READY)` ist die Referenz gesetzt
// und `get_status_panel()` liefert den Knoten.
//
// `is_node_ready()` bleibt dabei falsch (diese Flagge setzt nur die
// Engine); im Editor, wo Frames laufen, aendert der Aufruf nichts, weil
// die Felder dort ohnehin gesetzt sind.
void TestDddPlayerStatusPanel::_notify_ready(Ref<Node> node) {
    if (!node->is_node_ready()) {
        node->propagate_notification(Node::NOTIFICATION_READY);
    }
}

Ref<DddPlayerStatusPanel> TestDddPlayerStatusPanel::_load_panel() {
    Ref<PackedScene> packed_scene = cast<PackedScene>(load("res://scenes/ui/ingame_screen.tscn"_s));
    Ref<IngameScreen> screen = cast<IngameScreen>(packed_scene->instantiate());
    _scene_tree()->root->add_child(screen);
    _notify_ready(screen);
    Ref<DddPlayerStatusPanel> panel = screen->get_status_panel();
    assert_true(panel != nullptr, "DddPlayerStatusPanel nicht gefunden"_s);
    return panel;
}

Ref<CharacterData> TestDddPlayerStatusPanel::_make_character() {
    Ref<CharacterCreationRules> rules = make<CharacterCreationRules>();
    Ref<CharacterData> character = rules->create_base_character("ANDREAS"_s, CharacterData::Gender::MALE);
    rules->apply_chosen_stat_bonus(character, 1);
    rules->apply_difficulty_bonus(character, CharacterData::Difficulty::MEDIUM);
    rules->apply_combat_focus(character, CharacterData::CombatFocus::ATTACK);
    rules->finalize_start_state(character);
    return character;
}

void TestDddPlayerStatusPanel::test_uses_original_att_par_labels_not_screenshot_labels() {
    Ref<DddPlayerStatusPanel> panel = _load_panel();
    Ref<CharacterData> character = _make_character();
    panel->update_from_character(character);
    Ref<DddBitmapLabel> attack_label = cast<DddBitmapLabel>(panel->get_node("AttackLabel"_s));
    Ref<DddBitmapLabel> defense_label = cast<DddBitmapLabel>(panel->get_node("DefenseLabel"_s));
    assert_contains(attack_label->text, "ANG."_s);
    assert_contains(defense_label->text, "VER."_s);
    panel->get_parent()->queue_free();
}

void TestDddPlayerStatusPanel::test_vitality_uses_three_digit_zero_padding() {
    Ref<DddPlayerStatusPanel> panel = _load_panel();
    Ref<CharacterData> character = _make_character();
    panel->update_from_character(character);
    Ref<DddBitmapLabel> vitality_label = cast<DddBitmapLabel>(panel->get_node("VitalityLabel"_s));
    assert_eq(vitality_label->text, "VITAL.:099(099)"_s);
    panel->get_parent()->queue_free();
}

void TestDddPlayerStatusPanel::test_colors_match_screenshot_derived_palette() {
    Ref<DddPlayerStatusPanel> panel = _load_panel();
    Ref<DddBitmapLabel> vitality_label = cast<DddBitmapLabel>(panel->get_node("VitalityLabel"_s));
    Ref<DddBitmapLabel> astral_label = cast<DddBitmapLabel>(panel->get_node("AstralLabel"_s));
    assert_eq(vitality_label->font_color, DddPlayerStatusPanel::COLOR_LIGHT_GREEN);
    assert_eq(astral_label->font_color, DddPlayerStatusPanel::COLOR_CYAN);
    panel->get_parent()->queue_free();
}

void TestDddPlayerStatusPanel::test_clears_to_empty_state_without_character() {
    Ref<DddPlayerStatusPanel> panel = _load_panel();
    panel->clear();
    Ref<DddBitmapLabel> name_label = cast<DddBitmapLabel>(panel->get_node("NameLabel"_s));
    assert_eq(name_label->text, DddPlayerStatusPanel::NO_CHARACTER_TEXT);
    panel->get_parent()->queue_free();
}

void TestDddPlayerStatusPanel::test_bind_game_state_updates_automatically_on_heal() {
    Ref<GameStateData> state = _reset_state();
    Ref<CharacterData> character = _make_character();
    character->vitality = 1;
    state->apply_character_creation_result(character);
    Ref<DddPlayerStatusPanel> panel = _load_panel();
    panel->bind_game_state(state);
    Ref<DddBitmapLabel> vitality_label = cast<DddBitmapLabel>(panel->get_node("VitalityLabel"_s));
    assert_eq(vitality_label->text, "VITAL.:001(099)"_s);
    state->heal_player();
    assert_eq(vitality_label->text, "VITAL.:099(099)"_s);
    panel->get_parent()->queue_free();
    _cleanup_created_state();
}

void TestDddPlayerStatusPanel::test_condition_shows_poison_prefix_g() {
    Ref<DddPlayerStatusPanel> panel = _load_panel();
    Ref<CharacterData> character = _make_character();
    character->poison_level = 4;
    panel->update_from_character(character);
    Ref<DddBitmapLabel> condition_label = cast<DddBitmapLabel>(panel->get_node("ConditionLabel"_s));
    assert_eq(condition_label->text, "G4"_s);
    panel->get_parent()->queue_free();
}

// Statuszeile (docs/status_panel_analysis.md Abschnitt 4): weisses "G" =
// gesund, hellgruenes "G"+Ziffer = vergiftet, violettes "B" in Spalte 27 =
// betaeubt. Farben aus dem Farb-RAM der laufenden Originalpartie.
void TestDddPlayerStatusPanel::test_condition_shows_white_g_when_healthy() {
    Ref<DddPlayerStatusPanel> panel = _load_panel();
    Ref<CharacterData> character = _make_character();
    panel->update_from_character(character);
    Ref<DddBitmapLabel> condition_label = cast<DddBitmapLabel>(panel->get_node("ConditionLabel"_s));
    assert_eq(condition_label->text, "G"_s);
    assert_eq(condition_label->font_color, DddPlayerStatusPanel::COLOR_WHITE);
    panel->get_parent()->queue_free();
}

// Z. 200/267 poken Farbe 13 ins Farb-RAM, und 13 ist HELLgruen. Live
// bestaetigt: nach `POKE49245,3` steht in Zeile 10 Spalte 24/25 die
// Farbe $D, nicht $5 (dunkelgruen).
void TestDddPlayerStatusPanel::test_condition_poison_uses_light_green_color() {
    Ref<DddPlayerStatusPanel> panel = _load_panel();
    Ref<CharacterData> character = _make_character();
    character->poison_level = 3;
    panel->update_from_character(character);
    Ref<DddBitmapLabel> condition_label = cast<DddBitmapLabel>(panel->get_node("ConditionLabel"_s));
    assert_eq(condition_label->font_color, DddPlayerStatusPanel::COLOR_LIGHT_GREEN);
    panel->get_parent()->queue_free();
}

// Das `B` steht im Original NEBEN der Giftanzeige und ersetzt sie nicht:
// `G` in Spalte 24, der Giftfaktor in 25, eine Leerspalte in 26, das `B`
// in **27** -- also **drei** Spalten Abstand zum `G`
// (`STUN_COLUMN_OFFSET`).
//
// **Am 2026-09-12 im laufenden `twna` gemessen** (der letzte der fuenf
// Statusleisten-Buchstaben, offen seit der 80. Sitzung): Bildschirmzeile 10
// des intakten Spielbilds traegt `G` (Screencode `$07`) in Spalte 24 und
// `B` (`$02`) in Spalte 27, das Farb-RAM dort den Index **4**. Beides
// wortgetreu aus `twna` Z. 198 `POKE55723,4:POKE1451,2` -- und dass diese
// Zeile im echten Ablauf laeuft, ist ebenfalls belegt: ein `GOTO197` mit
// `J=4` druckt `UND BETAEUBT!` und setzt beide Zellen, bevor der `GOTO217`
// am Zeilenende in den (harmlosen) `?NEXT WITHOUT FOR ERROR` laeuft.
void TestDddPlayerStatusPanel::test_condition_shows_violet_b_beside_the_health_letter() {
    Ref<DddPlayerStatusPanel> panel = _load_panel();
    Ref<CharacterData> character = _make_character();
    character->stunned = true;
    panel->update_from_character(character);
    Ref<DddBitmapLabel> condition_label = cast<DddBitmapLabel>(panel->get_node("ConditionLabel"_s));
    assert_eq(condition_label->text, "G  B"_s);
    assert_eq(condition_label->text.find("B"_s), DddPlayerStatusPanel::STUN_COLUMN_OFFSET);
    assert_eq(condition_label->line_color_splits, array({DddPlayerStatusPanel::STUN_COLUMN_OFFSET}));
    assert_eq(condition_label->line_colors_secondary, array({DddPlayerStatusPanel::COLOR_PURPLE}));
    panel->get_parent()->queue_free();
}

void TestDddPlayerStatusPanel::test_poison_and_stun_are_shown_at_the_same_time() {
    Ref<DddPlayerStatusPanel> panel = _load_panel();
    Ref<CharacterData> character = _make_character();
    character->poison_level = 5;
    character->stunned = true;
    panel->update_from_character(character);
    Ref<DddBitmapLabel> condition_label = cast<DddBitmapLabel>(panel->get_node("ConditionLabel"_s));
    assert_eq(condition_label->text, "G5 B"_s);
    assert_eq(condition_label->line_colors, array({DddPlayerStatusPanel::COLOR_LIGHT_GREEN}));
    panel->get_parent()->queue_free();
}

// Faellt die Betaeubung weg, darf kein Farbwechsel stehen bleiben.
void TestDddPlayerStatusPanel::test_condition_drops_the_color_split_when_the_stun_ends() {
    Ref<DddPlayerStatusPanel> panel = _load_panel();
    Ref<CharacterData> character = _make_character();
    character->stunned = true;
    panel->update_from_character(character);
    character->stunned = false;
    panel->update_from_character(character);
    Ref<DddBitmapLabel> condition_label = cast<DddBitmapLabel>(panel->get_node("ConditionLabel"_s));
    assert_eq(condition_label->text, "G"_s);
    assert_true(condition_label->line_color_splits.is_empty());
    panel->get_parent()->queue_free();
}

void TestDddPlayerStatusPanel::test_spell_effects_are_empty_when_no_active_effects() {
    Ref<DddPlayerStatusPanel> panel = _load_panel();
    Ref<CharacterData> character = _make_character();
    panel->update_from_character(character);
    for (String node_name : array_of<String>({"SpellShieldLabel"_s, "SpellAgilityLabel"_s, "SpellFreezeLabel"_s})) {
        Ref<DddBitmapLabel> spell_label = cast<DddBitmapLabel>(panel->get_node(node_name));
        assert_eq(spell_label->text, ""_s, "%s muss leer sein"_s % node_name);
    }
    panel->get_parent()->queue_free();
}

// Die vier Buchstaben stehen an drei FESTEN Spalten (30/32/34) und haben je
// eine eigene Farbe: S/L gelb (Z. 325/341 POKE55726,7), G cyan (Z. 345
// POKE55728,3), Z hellgrau (Z. 373 POKE55730,15).
void TestDddPlayerStatusPanel::test_spell_effect_letters_use_their_own_cells_and_colors() {
    Ref<DddPlayerStatusPanel> panel = _load_panel();
    panel->set_spell_effects("LGZ"_s);
    Ref<DddBitmapLabel> shield = cast<DddBitmapLabel>(panel->get_node("SpellShieldLabel"_s));
    Ref<DddBitmapLabel> agility = cast<DddBitmapLabel>(panel->get_node("SpellAgilityLabel"_s));
    Ref<DddBitmapLabel> freeze = cast<DddBitmapLabel>(panel->get_node("SpellFreezeLabel"_s));
    assert_eq(shield->text, "L"_s);
    assert_eq(agility->text, "G"_s);
    assert_eq(freeze->text, "Z"_s);
    assert_eq(shield->font_color, DddPlayerStatusPanel::COLOR_YELLOW);
    assert_eq(agility->font_color, DddPlayerStatusPanel::COLOR_CYAN);
    assert_eq(freeze->font_color, DddPlayerStatusPanel::COLOR_LIGHT_GREY);
    panel->get_parent()->queue_free();
}

// Eine abgelaufene Wirkung loescht genau ihre Zelle (Z. 275-279), die
// anderen bleiben stehen.
void TestDddPlayerStatusPanel::test_a_single_expired_effect_only_clears_its_own_cell() {
    Ref<DddPlayerStatusPanel> panel = _load_panel();
    panel->set_spell_effects("SG"_s);
    panel->set_spell_effects("G"_s);
    Ref<DddBitmapLabel> shield = cast<DddBitmapLabel>(panel->get_node("SpellShieldLabel"_s));
    Ref<DddBitmapLabel> agility = cast<DddBitmapLabel>(panel->get_node("SpellAgilityLabel"_s));
    assert_eq(shield->text, ""_s);
    assert_eq(agility->text, "G"_s);
    panel->get_parent()->queue_free();
}

void TestDddPlayerStatusPanel::test_clear_status_line_resets_condition_and_spell_effects() {
    Ref<DddPlayerStatusPanel> panel = _load_panel();
    Ref<CharacterData> character = _make_character();
    character->poison_level = 2;
    panel->update_from_character(character);
    panel->set_spell_effects("S"_s);
    panel->clear_status_line();
    Ref<DddBitmapLabel> condition_label = cast<DddBitmapLabel>(panel->get_node("ConditionLabel"_s));
    Ref<DddBitmapLabel> shield = cast<DddBitmapLabel>(panel->get_node("SpellShieldLabel"_s));
    assert_eq(condition_label->text, ""_s);
    assert_eq(shield->text, ""_s);
    panel->get_parent()->queue_free();
}

// Zeile 1 Spalte 38, weiss: die Maschinenroutine $15CB rechnet
// `$1E + Geschlecht`, und $1E/$1F sind im Zeichensatz Mars und Venus
// (ddd.chra.prg Zeichen 30/31).
void TestDddPlayerStatusPanel::test_name_row_shows_the_gender_symbol() {
    Ref<DddPlayerStatusPanel> panel = _load_panel();
    Ref<CharacterCreationRules> rules = make<CharacterCreationRules>();
    panel->update_from_character(rules->create_base_character("ANDREAS"_s, CharacterData::Gender::MALE));
    Ref<DddBitmapLabel> gender_label = cast<DddBitmapLabel>(panel->get_node("GenderLabel"_s));
    assert_eq(gender_label->text, "♂"_s);
    assert_eq(gender_label->font_color, DddPlayerStatusPanel::COLOR_WHITE);
    panel->update_from_character(rules->create_base_character("SHEILA"_s, CharacterData::Gender::FEMALE));
    assert_eq(gender_label->text, "♀"_s);
    panel->get_parent()->queue_free();
}

// Beide Glyphen muessen im Original-Zeichensatz auch wirklich vorhanden
// sein, sonst zeigt das Label nur das Fallback-Fragezeichen.
void TestDddPlayerStatusPanel::test_both_gender_glyphs_exist_in_the_original_font() {
    Ref<DddPlayerStatusPanel> panel = _load_panel();
    Ref<DddBitmapLabel> gender_label = cast<DddBitmapLabel>(panel->get_node("GenderLabel"_s));
    Ref<DddBitmapFont> font = gender_label->get_font();
    assert_true(font->has_codepoint("♂"_s.unicode_at(0)), "Mars-Symbol fehlt im Font"_s);
    assert_true(font->has_codepoint("♀"_s.unicode_at(0)), "Venus-Symbol fehlt im Font"_s);
    panel->get_parent()->queue_free();
}

void TestDddPlayerStatusPanel::test_gender_symbol_disappears_without_a_character() {
    Ref<DddPlayerStatusPanel> panel = _load_panel();
    panel->update_from_character(_make_character());
    panel->clear();
    Ref<DddBitmapLabel> gender_label = cast<DddBitmapLabel>(panel->get_node("GenderLabel"_s));
    assert_eq(gender_label->text, ""_s);
    panel->get_parent()->queue_free();
}

// Der Name belegt im Original genau 13 Spalten (24-36, Maschinenroutine
// $15B6 kopiert 13 Bytes); Spalte 37 bleibt leer, in 38 steht das Symbol.
// Ein laengerer Name darf das Symbol nicht ueberschreiben.
void TestDddPlayerStatusPanel::test_name_is_cut_to_the_original_field_width() {
    Ref<DddPlayerStatusPanel> panel = _load_panel();
    Ref<CharacterData> character = _make_character();
    character->character_name = "ABCDEFGHIJKLMNOPQRST"_s;
    panel->update_from_character(character);
    Ref<DddBitmapLabel> name_label = cast<DddBitmapLabel>(panel->get_node("NameLabel"_s));
    assert_eq(name_label->text.length(), DddPlayerStatusPanel::NAME_MAX_COLUMNS);
    assert_eq(name_label->text, "ABCDEFGHIJKLM"_s);
    panel->get_parent()->queue_free();
}

// Das Original baut jedes Zahlenfeld mit `RIGHT$(..., n)` -- es schneidet
// von rechts ab, statt die Zeile zu verschieben (Z. 466-469).
void TestDddPlayerStatusPanel::test_oversized_values_are_cut_from_the_right_like_right_dollar() {
    Ref<DddPlayerStatusPanel> panel = _load_panel();
    Ref<CharacterData> character = _make_character();
    character->vitality = 1234;
    character->experience = 1000042;
    character->gold = 123456;
    panel->update_from_character(character);
    Ref<DddBitmapLabel> vitality_label = cast<DddBitmapLabel>(panel->get_node("VitalityLabel"_s));
    Ref<DddBitmapLabel> experience_label = cast<DddBitmapLabel>(panel->get_node("ExperienceLabel"_s));
    Ref<DddBitmapLabel> gold_label = cast<DddBitmapLabel>(panel->get_node("GoldLabel"_s));
    assert_eq(vitality_label->text.length(), 15);
    assert_contains(vitality_label->text, "VITAL.:234("_s);
    assert_eq(experience_label->text, "ERF.:000042(01)"_s);
    assert_eq(gold_label->text, "GOLDSTCK.:23456"_s);
    panel->get_parent()->queue_free();
}

// Abweichung Nr. 249: die "TOT"-Zeile des Todestreibers ist MITTELGRAU.
// `ddd.twnr.prg` Z. 10019 lautet `PRINTSPC(24)"{98}TOT`; `{98}` ist PETSCII
// 152 und damit Farbindex 12, nicht Index 15. Das Pruefmass haengt an der
// Palettentabelle statt an einer zweiten Literalkopie -- eine Aenderung an
// C64Palette muss hier auffallen (siehe MEMORY: ein Literaltest bestaetigt
// nur den Fehler, den er abschreibt).
void TestDddPlayerStatusPanel::test_the_dead_condition_line_uses_colour_index_twelve() {
    Ref<DddPlayerStatusPanel> panel = _load_panel();
    panel->show_dead_condition();
    Ref<DddBitmapLabel> condition = cast<DddBitmapLabel>(panel->get_node("ConditionLabel"_s));
    assert_eq(condition->text, "TOT"_s);
    assert_eq(condition->font_color, C64Palette::color(12));
    assert_true(condition->font_color != C64Palette::color(15), "Index 12 und Index 15 sind verschiedene Grautoene"_s);
    panel->get_parent()->queue_free();
}

// `twnr` ist der einzige der achtzehn Treiber, der in Zeile 10 Spalte 24
// KEIN `G` zeigt -- die uebrigen siebzehn schreiben dort die Giftzelle.
// Nach dem Tod darf deshalb weder die Gift- noch die Betaeubungsanzeige
// stehenbleiben, auch wenn beide vorher aktiv waren.
void TestDddPlayerStatusPanel::test_the_dead_condition_line_replaces_poison_and_stun() {
    Ref<DddPlayerStatusPanel> panel = _load_panel();
    panel->set_poison_status(7);
    panel->set_stunned_status(true);
    panel->set_spell_effects("SGZ"_s);
    panel->show_dead_condition();
    Ref<DddBitmapLabel> condition = cast<DddBitmapLabel>(panel->get_node("ConditionLabel"_s));
    assert_eq(condition->text, "TOT"_s);
    assert_eq(condition->line_colors.size(), 0);
    for (String node_name : array_of<String>({"SpellShieldLabel"_s, "SpellAgilityLabel"_s, "SpellFreezeLabel"_s})) {
        Ref<DddBitmapLabel> spell_label = cast<DddBitmapLabel>(panel->get_node(node_name));
        assert_eq(spell_label->text, ""_s, "%s muss nach dem Tod leer sein"_s % node_name);
    }
    panel->get_parent()->queue_free();
}

// **Die Farbe des `B` ist der C64-Index 4** -- am 2026-09-12 im Farb-RAM
// des laufenden `twna` gemessen (Zeile 10, Spalte 27). Der Test bindet die
// Portfarbe an genau diesen Index: wer `COLOR_PURPLE` nachtraeglich
// "schoener" macht, faellt hier durch.
//
// Dieselbe Bindung fuer die vier anderen Buchstaben steht in der
// 88. Sitzung (`S`/`L` gelb 7, `G` cyan 3, `Z` hellgrau 15) -- deren
// Farben sind live ausgeloest, dieser hier ist der letzte der fuenf.
void TestDddPlayerStatusPanel::test_the_stun_letter_uses_c64_colour_index_four() {
    assert_eq(
        DddPlayerStatusPanel::COLOR_PURPLE, C64Palette::color(4),
        "twna Z. 198 POKE55723,4 -- Index 4 der Palette, nicht ein aehnliches Violett"_s);
}

// Und die Gegenprobe zur Spalte: das `B` muss DREI Spalten hinter dem `G`
// stehen (24 -> 27), nicht zwei. Die Zahl stand bis zum 2026-09-12 als
// "zwei Spalten" im Kommentar dieser Suite, waehrend die Konstante 3 war.
void TestDddPlayerStatusPanel::test_the_stun_letter_sits_three_columns_behind_the_health_letter() {
    assert_eq(DddPlayerStatusPanel::STUN_COLUMN_OFFSET, 3, "G in Bildschirmspalte 24, B in 27 -- live gemessen"_s);
}

static const ClassBinder<TestDddPlayerStatusPanel> binder_TestDddPlayerStatusPanel(
    "TestDddPlayerStatusPanel", "res://tests/test_ddd_player_status_panel.gd", [](ClassInfo& c) {
        c.test(
            "test_uses_original_att_par_labels_not_screenshot_labels",
            &TestDddPlayerStatusPanel::test_uses_original_att_par_labels_not_screenshot_labels);
        c.test("test_vitality_uses_three_digit_zero_padding", &TestDddPlayerStatusPanel::test_vitality_uses_three_digit_zero_padding);
        c.test("test_colors_match_screenshot_derived_palette", &TestDddPlayerStatusPanel::test_colors_match_screenshot_derived_palette);
        c.test("test_clears_to_empty_state_without_character", &TestDddPlayerStatusPanel::test_clears_to_empty_state_without_character);
        c.test(
            "test_bind_game_state_updates_automatically_on_heal",
            &TestDddPlayerStatusPanel::test_bind_game_state_updates_automatically_on_heal);
        c.test("test_condition_shows_poison_prefix_g", &TestDddPlayerStatusPanel::test_condition_shows_poison_prefix_g);
        c.test("test_condition_shows_white_g_when_healthy", &TestDddPlayerStatusPanel::test_condition_shows_white_g_when_healthy);
        c.test("test_condition_poison_uses_light_green_color", &TestDddPlayerStatusPanel::test_condition_poison_uses_light_green_color);
        c.test(
            "test_condition_shows_violet_b_beside_the_health_letter",
            &TestDddPlayerStatusPanel::test_condition_shows_violet_b_beside_the_health_letter);
        c.test(
            "test_poison_and_stun_are_shown_at_the_same_time", &TestDddPlayerStatusPanel::test_poison_and_stun_are_shown_at_the_same_time);
        c.test(
            "test_condition_drops_the_color_split_when_the_stun_ends",
            &TestDddPlayerStatusPanel::test_condition_drops_the_color_split_when_the_stun_ends);
        c.test(
            "test_spell_effects_are_empty_when_no_active_effects",
            &TestDddPlayerStatusPanel::test_spell_effects_are_empty_when_no_active_effects);
        c.test(
            "test_spell_effect_letters_use_their_own_cells_and_colors",
            &TestDddPlayerStatusPanel::test_spell_effect_letters_use_their_own_cells_and_colors);
        c.test(
            "test_a_single_expired_effect_only_clears_its_own_cell",
            &TestDddPlayerStatusPanel::test_a_single_expired_effect_only_clears_its_own_cell);
        c.test(
            "test_clear_status_line_resets_condition_and_spell_effects",
            &TestDddPlayerStatusPanel::test_clear_status_line_resets_condition_and_spell_effects);
        c.test("test_name_row_shows_the_gender_symbol", &TestDddPlayerStatusPanel::test_name_row_shows_the_gender_symbol);
        c.test(
            "test_both_gender_glyphs_exist_in_the_original_font",
            &TestDddPlayerStatusPanel::test_both_gender_glyphs_exist_in_the_original_font);
        c.test(
            "test_gender_symbol_disappears_without_a_character",
            &TestDddPlayerStatusPanel::test_gender_symbol_disappears_without_a_character);
        c.test("test_name_is_cut_to_the_original_field_width", &TestDddPlayerStatusPanel::test_name_is_cut_to_the_original_field_width);
        c.test(
            "test_oversized_values_are_cut_from_the_right_like_right_dollar",
            &TestDddPlayerStatusPanel::test_oversized_values_are_cut_from_the_right_like_right_dollar);
        c.test(
            "test_the_dead_condition_line_uses_colour_index_twelve",
            &TestDddPlayerStatusPanel::test_the_dead_condition_line_uses_colour_index_twelve);
        c.test(
            "test_the_dead_condition_line_replaces_poison_and_stun",
            &TestDddPlayerStatusPanel::test_the_dead_condition_line_replaces_poison_and_stun);
        c.test(
            "test_the_stun_letter_uses_c64_colour_index_four", &TestDddPlayerStatusPanel::test_the_stun_letter_uses_c64_colour_index_four);
        c.test(
            "test_the_stun_letter_sits_three_columns_behind_the_health_letter",
            &TestDddPlayerStatusPanel::test_the_stun_letter_sits_three_columns_behind_the_health_letter);
    });

}  // namespace ddd
