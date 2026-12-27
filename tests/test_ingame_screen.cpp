// Uebersetzt aus tests/test_ingame_screen.gd
#include "tests/suite.h"

#include "game/ui/c64_palette.h"
#include "game/ui/ddd_bitmap_label.h"
#include "game/ui/ingame_screen.h"

namespace ddd {

// Prueft die zentrale Layoutkomponente IngameScreen (siehe
// docs/ingame_screen_layout_analysis.md, docs/ingame_screen_implementation.md).
class TestIngameScreen : public McpTestSuite {
    DDD_CLASS(TestIngameScreen, McpTestSuite)
public:
    String suite_name() override;
    Ref<IngameScreen> _load_screen();
    void test_internal_resolution_is_320x200();
    void test_integer_scaling_window_overrides();
    void test_stretch_mode_is_viewport_with_keep_aspect();
    void test_map_area_is_positioned_at_original_origin();
    void test_status_area_is_positioned_right_of_map();
    void test_message_area_places_log_lines_next_to_map_border();
    void test_all_layout_positions_are_integers();
    void test_message_area_and_status_line_nodes_exist();
    void test_debug_overlay_hidden_by_default();
    void test_set_debug_visible_toggles_overlay();
    void test_message_api_updates_message_label();
    void test_blocked_message_renders_in_special_color_and_is_followed_by_blank_line();
    void test_blocked_message_color_does_not_leak_after_scrolling_out();
    void test_cursor_starts_in_line_twelve_on_fresh_screen();
    void test_each_new_line_shifts_existing_lines_up_by_exactly_one();
    void test_message_area_preserves_twelve_lines_with_bottom_bar_below_map_border();
    void test_message_log_appends_via_idle_cursor_between_actions();
    void test_message_log_caps_at_twelve_lines_and_drops_oldest();
    void test_idle_cursor_stays_in_line_and_is_drawn_animated();
    void test_message_with_embedded_newlines_splits_into_separate_log_lines();
    void test_clear_message_resets_log_completely();
    void test_prompt_api_updates_prompt_label();
    void test_status_line_api_updates_status_line_label();
    void test_borders_use_nearest_filter_and_screenshot_color();
    void test_game_viewport_container_available_for_embedding();
    void test_status_line_spans_full_bottom_screen_width();
    void test_spell_menu_lines_keep_their_original_colors();
    void test_spell_menu_rejections_are_light_red_and_the_cancel_is_yellow();
    void test_not_here_is_light_red_like_blocked();
    void test_message_colours_come_from_the_project_palette();
    void test_the_seven_message_colours_stay_distinct();
    void test_the_second_colour_family_is_gone();
    void test_spell_block_messages_are_light_red();
    void test_the_ingredient_block_of_the_magic_order_is_light_green();
    void test_the_corner_wait_marker_sits_below_the_text_window();
    void test_dungeon_wall_bump_is_light_red_like_blocked();
    void test_dungeon_locked_door_lines_are_light_red();
    void test_dungeon_light_consumed_lines_are_light_blue();
    void test_a_snapshot_carries_every_visible_line_with_its_colour();
    void test_restoring_puts_the_lines_back_in_order();
    void test_restoring_drops_the_carried_cursor_line();
    void test_restoring_nothing_leaves_the_window_alone();
    void test_a_two_digit_answer_is_white_in_both_digits();
};

String TestIngameScreen::suite_name() {
    return "ingame_screen"_s;
}

Ref<IngameScreen> TestIngameScreen::_load_screen() {
    Ref<PackedScene> packed_scene = cast<PackedScene>(load("res://scenes/ui/ingame_screen.tscn"_s));
    assert_true(packed_scene != nullptr, "ingame_screen.tscn konnte nicht geladen werden"_s);
    Ref<IngameScreen> scene = cast<IngameScreen>(packed_scene->instantiate());
    assert_true(scene != nullptr, "ingame_screen.tscn hat kein IngameScreen-Skript"_s);
    cast<SceneTree>(Engine::get_main_loop())->root->add_child(scene);
    // NOTIFICATION_READY von Hand: `add_child()` stellt sie nicht selbst zu.
    // Godot tut das im naechsten Frame, und der headless-Ersatzlaeufer
    // arbeitet alle Suiten in `_initialize()` ab, ohne einen einzigen
    // Frame -- jedes `@onready`-Feld der Szene bliebe null (2026-09-07
    // gemessen). Im EDITOR stellt `add_child()` READY dagegen SOFORT zu --
    // dort liefe `_ready()` sonst ein zweites Mal (am 2026-09-07 gemessen:
    // `is_node_ready()` ist direkt hinter `add_child()` schon wahr). Daher
    // die Abfrage davor.
    if (!scene->is_node_ready()) {
        scene->propagate_notification(Node::NOTIFICATION_READY);
    }
    return scene;
}

void TestIngameScreen::test_internal_resolution_is_320x200() {
    assert_eq(IngameScreen::SCREEN_SIZE, Vector2i(320, 200));
    assert_eq(to_int(ProjectSettings::get_setting("display/window/size/viewport_width"_s)), 320);
    assert_eq(to_int(ProjectSettings::get_setting("display/window/size/viewport_height"_s)), 200);
}

void TestIngameScreen::test_integer_scaling_window_overrides() {
    Int viewport_width = to_int(ProjectSettings::get_setting("display/window/size/viewport_width"_s));
    Int viewport_height = to_int(ProjectSettings::get_setting("display/window/size/viewport_height"_s));
    Int window_width = to_int(ProjectSettings::get_setting("display/window/size/window_width_override"_s));
    Int window_height = to_int(ProjectSettings::get_setting("display/window/size/window_height_override"_s));
    assert_true(imod(window_width, viewport_width) == 0, "Fensterbreite ist kein ganzzahliges Vielfaches der internen Breite"_s);
    assert_true(imod(window_height, viewport_height) == 0, "Fensterhoehe ist kein ganzzahliges Vielfaches der internen Hoehe"_s);
    assert_eq(idiv(window_width, viewport_width), idiv(window_height, viewport_height));
}

void TestIngameScreen::test_stretch_mode_is_viewport_with_keep_aspect() {
    assert_eq(to_string(ProjectSettings::get_setting("display/window/stretch/mode"_s)), "viewport"_s);
    assert_eq(to_string(ProjectSettings::get_setting("display/window/stretch/aspect"_s)), "keep"_s);
}

void TestIngameScreen::test_map_area_is_positioned_at_original_origin() {
    assert_eq(IngameScreen::MAP_ORIGIN, Vector2i(8, 8));
    assert_eq(IngameScreen::MAP_SIZE, Vector2i(176, 176));
}

void TestIngameScreen::test_status_area_is_positioned_right_of_map() {
    assert_eq(IngameScreen::STATUS_AREA_ORIGIN, Vector2i(184, 0));
    // Pixelgenau aus den nativen 320x200-Referenzscreenshots vermessen
    // (siehe docs/ingame_border_analysis.md Abschnitt 10): die Statusbox ist
    // kuerzer als die Bildschirmhoehe, darunter liegt der unumrahmte
    // Meldungsbereich.
    assert_eq(IngameScreen::STATUS_AREA_SIZE, Vector2i(136, 96));
    // Statusbereich darf sich nicht mit der Kartenflaeche ueberlappen.
    assert_true(IngameScreen::STATUS_AREA_ORIGIN.x >= IngameScreen::MAP_ORIGIN.x + IngameScreen::MAP_SIZE.x);
}

void TestIngameScreen::test_message_area_places_log_lines_next_to_map_border() {
    Ref<IngameScreen> screen = _load_screen();
    Ref<Control> message_area = cast<Control>(screen->get_node("ContentRoot/MessageArea"_s));
    Ref<Control> message_label = cast<Control>(screen->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    // Die Prompt-Zeile liegt eine Zeichenzeile hoeher; die 12 Logzeilen
    // beginnen direkt nach der Statusbox und enden neben dem Kartenrahmen.
    assert_eq(message_area->get_offset_top(), double(IngameScreen::STATUS_AREA_SIZE.y - IngameScreen::CHAR_SIZE.y));
    assert_eq(message_area->get_offset_top() + message_label->get_offset_top(), double(IngameScreen::STATUS_AREA_SIZE.y));
    screen->queue_free();
}

void TestIngameScreen::test_all_layout_positions_are_integers() {
    for (Int value : array_of<Int>(
             {IngameScreen::MAP_ORIGIN.x, IngameScreen::MAP_ORIGIN.y, IngameScreen::MAP_SIZE.x, IngameScreen::MAP_SIZE.y,
              IngameScreen::STATUS_AREA_ORIGIN.x, IngameScreen::STATUS_AREA_ORIGIN.y, IngameScreen::STATUS_AREA_SIZE.x,
              IngameScreen::STATUS_AREA_SIZE.y, IngameScreen::CHAR_SIZE.x, IngameScreen::CHAR_SIZE.y})) {
        assert_eq(value, value, "Layoutwert ist nicht ganzzahlig: %s"_s % value);
    }
}

void TestIngameScreen::test_message_area_and_status_line_nodes_exist() {
    Ref<IngameScreen> screen = _load_screen();
    assert_true(screen->get_node_or_null("ContentRoot/MessageArea"_s) != nullptr, "Meldungsbereich fehlt"_s);
    assert_true(screen->get_node_or_null("ContentRoot/MessageArea/MessageLabel"_s) != nullptr);
    assert_true(screen->get_node_or_null("ContentRoot/StatusLine"_s) != nullptr, "Statuszeile fehlt"_s);
    assert_true(screen->get_node_or_null("ContentRoot/StatusLine/StatusLineLabel"_s) != nullptr);
    screen->queue_free();
}

void TestIngameScreen::test_debug_overlay_hidden_by_default() {
    Ref<IngameScreen> screen = _load_screen();
    assert_false(screen->is_debug_visible());
    screen->queue_free();
}

void TestIngameScreen::test_set_debug_visible_toggles_overlay() {
    Ref<IngameScreen> screen = _load_screen();
    screen->set_debug_visible(true);
    assert_true(screen->is_debug_visible());
    screen->set_debug_visible(false);
    assert_false(screen->is_debug_visible());
    screen->queue_free();
}

// Originalgetreues 12-Zeilen-Fenster (Nutzerhinweis-Korrektur): der
// Textbereich zeigt IMMER exakt 12 Zeilen, die zuletzt beschriebene Zeile
// steht dabei immer in Zeile 12 (unterste Zeile) -- fehlende Zeilen werden
// oben mit Leerzeilen aufgefuellt, nicht als kuerzere Anzeige gerendert.
void TestIngameScreen::test_message_api_updates_message_label() {
    Ref<IngameScreen> screen = _load_screen();
    screen->show_message("SÜDEN"_s);
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(screen->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    PackedStringArray lines = label->text.split("\n"_s);
    assert_eq(lines.size(), IngameScreen::MESSAGE_LOG_LINE_COUNT);
    assert_eq(lines[lines.size() - 1], "SÜDEN"_s);
    for (Int i = 0, i_end = lines.size() - 1; i < i_end; ++i) {
        assert_eq(lines[i], ""_s, "Zeile %d sollte vor Erreichen von 12 Meldungen leer sein"_s % i);
    }
    screen->clear_message();
    // Original-Startzustand ist eine wartende Cursor-Zeile in Zeile 12,
    // keine leere Anzeige (siehe docs/ingame_screen_layout_analysis.md
    // Abschnitt 10.3) -- die 11 Zeilen darueber bleiben leer.
    lines = label->text.split("\n"_s);
    assert_eq(lines.size(), IngameScreen::MESSAGE_LOG_LINE_COUNT);
    // Hinter dem Dreieck steht der animierte Cursor (CURSOR_FOLLOWUP_GLYPH),
    // deshalb begins_with statt exakter Gleichheit -- wie in
    // test_idle_cursor_stays_in_line_and_is_drawn_animated.
    assert_true(lines[lines.size() - 1].begins_with(IngameScreen::MOVEMENT_CURSOR));
    screen->queue_free();
}

// Nutzerkorrektur (Live-VICE-Referenzscreenshot, RGB(238,123,149) abgetastet):
// "BLOCKIERT!" erscheint in einer eigenen Farbe UND wird von einer
// Leerzeile gefolgt, bevor die naechste Meldung/der Cursor weitermacht.
void TestIngameScreen::test_blocked_message_renders_in_special_color_and_is_followed_by_blank_line() {
    Ref<IngameScreen> screen = _load_screen();
    screen->show_message("VORHER"_s);
    screen->show_message("BLOCKIERT!"_s);
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(screen->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    PackedStringArray lines = label->text.split("\n"_s);
    Int blocked_index = lines.size() - 2;
    assert_eq(lines[blocked_index], "BLOCKIERT!"_s);
    assert_eq(lines[blocked_index + 1], ""_s, "BLOCKIERT! muss von einer Leerzeile gefolgt sein"_s);
    assert_eq(label->line_colors[blocked_index], IngameScreen::BLOCKED_MESSAGE_COLOR());
    // Alle anderen Zeilen bleiben in der Standardfarbe.
    for (Int i = 0, i_end = lines.size(); i < i_end; ++i) {
        if (i != blocked_index) {
            assert_eq(label->line_colors[i], IngameScreen::DEFAULT_MESSAGE_COLOR, "Zeile %d sollte Standardfarbe behalten"_s % i);
        }
    }
    screen->queue_free();
}

// Wird die BLOCKIERT!-Zeile spaeter aus dem Fenster hinausgeschoben, darf
// ihre Sonderfarbe nicht an der neu nachgerueckten Position hangenbleiben
// (Regressionsschutz fuer die parallele _message_line_colors-Fuehrung in
// _push_line()). Scrollen geschieht real ausschliesslich ueber Aufrufe, die
// _push_line() ausloesen (show_idle_cursor()/append_movement_result(), am
// Ende jedes Aktionszyklus, siehe show_message()-Klassendoku) -- ein
// einfaches show_message()-nach-show_message() ersetzt dagegen nur
// wiederholt dieselbe Zeile in-place und scrollt gar nicht.
void TestIngameScreen::test_blocked_message_color_does_not_leak_after_scrolling_out() {
    Ref<IngameScreen> screen = _load_screen();
    screen->show_message("BLOCKIERT!"_s);
    for (Int i = 0, i_end = IngameScreen::MESSAGE_LOG_LINE_COUNT + 2; i < i_end; ++i) {
        screen->append_movement_result("X%d"_s % i);
        screen->show_idle_cursor();
    }
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(screen->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    for (Color color : label->line_colors) {
        assert_eq(color, IngameScreen::DEFAULT_MESSAGE_COLOR);
    }
    screen->queue_free();
}

// Cursor startet beim allerersten Aufbau des Bildschirms immer in Zeile 12
// (unterste Zeile des 12-Zeilen-Fensters), nicht in Zeile 1 -- siehe
// Korrekturauftrag zum 12-zeiligen Textbereich.
void TestIngameScreen::test_cursor_starts_in_line_twelve_on_fresh_screen() {
    Ref<IngameScreen> screen = _load_screen();
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(screen->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    PackedStringArray lines = label->text.split("\n"_s);
    assert_eq(lines.size(), IngameScreen::MESSAGE_LOG_LINE_COUNT);
    for (Int i = 0, i_end = lines.size() - 1; i < i_end; ++i) {
        assert_eq(lines[i], ""_s);
    }
    assert_true(lines[lines.size() - 1].begins_with(IngameScreen::MOVEMENT_CURSOR));
    screen->queue_free();
}

// Jede neue Zeile verschiebt alle vorhandenen Zeilen exakt eine Position
// nach oben -- auch waehrend die anfaengliche Leerzeilen-Fuellung noch
// nicht vollstaendig verdraengt ist (nicht erst nach Erreichen von 12
// echten Meldungen, siehe Korrekturauftrag).
void TestIngameScreen::test_each_new_line_shifts_existing_lines_up_by_exactly_one() {
    Ref<IngameScreen> screen = _load_screen();
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(screen->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    screen->append_movement_result("EINS"_s);
    screen->show_idle_cursor();
    PackedStringArray lines = label->text.split("\n"_s);
    assert_eq(lines.size(), IngameScreen::MESSAGE_LOG_LINE_COUNT);
    assert_eq(lines[10], "▶EINS"_s);
    assert_true(lines[11].begins_with(IngameScreen::MOVEMENT_CURSOR));
    for (Int i = 0; i < 10; ++i) {
        assert_eq(lines[i], ""_s);
    }
    screen->append_movement_result("ZWEI"_s);
    screen->show_idle_cursor();
    lines = label->text.split("\n"_s);
    assert_eq(lines[9], "▶EINS"_s);
    assert_eq(lines[10], "▶ZWEI"_s);
    assert_true(lines[11].begins_with(IngameScreen::MOVEMENT_CURSOR));
    for (Int i = 0; i < 9; ++i) {
        assert_eq(lines[i], ""_s);
    }
    screen->queue_free();
}

// Der Meldungsbereich behaelt 12 Zeilen. Die letzte Textzeile endet
// rechts neben dem unteren Kartenrahmen; darunter bleibt der
// durchgehende schwarze Balken.
void TestIngameScreen::test_message_area_preserves_twelve_lines_with_bottom_bar_below_map_border() {
    Ref<IngameScreen> screen = _load_screen();
    Ref<Control> message_area = cast<Control>(screen->get_node("ContentRoot/MessageArea"_s));
    Ref<Control> message_label = cast<Control>(screen->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    Ref<Control> status_line = cast<Control>(screen->get_node("ContentRoot/StatusLine"_s));
    assert_eq(
        message_area->get_offset_top() + message_label->get_offset_bottom(),
        double(IngameScreen::SCREEN_SIZE.y - IngameScreen::CHAR_SIZE.y));
    assert_eq(
        IngameScreen::MESSAGE_LOG_LINE_COUNT * IngameScreen::CHAR_SIZE.y,
        Int(message_label->get_offset_bottom() - message_label->get_offset_top()));
    Ref<NinePatchRect> map_border = cast<NinePatchRect>(screen->get_node("BorderLayer/MapBorder"_s));
    double expected_map_border_bottom = double(IngameScreen::SCREEN_SIZE.y - IngameScreen::CHAR_SIZE.y);
    assert_eq(
        map_border->position.y + map_border->get_size().y, expected_map_border_bottom,
        "Kartenrahmen muss vor der unteren schwarzen Bildschirmzeile enden"_s);
    assert_eq(status_line->get_offset_top(), expected_map_border_bottom);
    assert_eq(message_area->get_offset_bottom(), expected_map_border_bottom);
    screen->queue_free();
}

// Originalgetreues Textfenster (siehe docs/ingame_screen_layout_analysis.md
// Abschnitt 5/10.3, Nutzerhinweis): show_message() ersetzt die aktuelle
// (unterste) Zeile, append_movement_result() haengt an sie an,
// show_idle_cursor() startet eine frische Zeile -- erst das Zusammenspiel
// aller drei Methoden ergibt das originalgetreue Scrolling-Log.
void TestIngameScreen::test_message_log_appends_via_idle_cursor_between_actions() {
    Ref<IngameScreen> screen = _load_screen();
    screen->append_movement_result("SÜDEN"_s);
    screen->show_idle_cursor();
    screen->append_movement_result("SÜDEN"_s);
    screen->show_idle_cursor();
    screen->append_movement_result("WESTEN"_s);
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(screen->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    PackedStringArray lines = label->text.split("\n"_s);
    assert_eq(lines.size(), IngameScreen::MESSAGE_LOG_LINE_COUNT);
    assert_eq(lines[9], "▶SÜDEN"_s);
    assert_eq(lines[10], "▶SÜDEN"_s);
    assert_eq(lines[11], "▶WESTEN"_s);
    screen->queue_free();
}

void TestIngameScreen::test_message_log_caps_at_twelve_lines_and_drops_oldest() {
    Ref<IngameScreen> screen = _load_screen();
    for (Int i = 0; i < 15; ++i) {
        screen->append_movement_result("ZEILE %d"_s % i);
        screen->show_idle_cursor();
    }
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(screen->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    PackedStringArray lines = label->text.split("\n"_s);
    assert_eq(lines.size(), 12);
    assert_eq(lines[0], "▶ZEILE 4"_s);
    assert_eq(lines[10], "▶ZEILE 14"_s);
    assert_eq(lines[11], IngameScreen::MOVEMENT_CURSOR + IngameScreen::CURSOR_FOLLOWUP_GLYPH);
    screen->queue_free();
}

// Original (live gemessen, siehe
// docs/animated_input_cursor_reverse_engineering.md): **nicht** das Dreieck
// "▶" selbst ist animiert, sondern das Cursor-Folgezeichen dahinter --
// und es blinkt nicht, sondern rotiert durch acht Phasen desselben Musters.
// Das Zeichen steht deshalb dauerhaft in der Zeile; animiert wird beim
// Zeichnen (DddBitmapLabel.animated_cursor_codepoint).
void TestIngameScreen::test_idle_cursor_stays_in_line_and_is_drawn_animated() {
    Ref<IngameScreen> screen = _load_screen();
    screen->show_idle_cursor();
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(screen->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    Int cursor_line_index = label->text.split("\n"_s).size() - 1;
    // Der Cursor verschwindet nie aus dem Text -- frueher wechselte er hier
    // mit einem Leerzeichen.
    String expected = IngameScreen::MOVEMENT_CURSOR + IngameScreen::CURSOR_FOLLOWUP_GLYPH;
    assert_eq(label->text.split("\n"_s)[cursor_line_index], expected);
    assert_eq(label->animated_cursor_codepoint, IngameScreen::CURSOR_FOLLOWUP_GLYPH.unicode_at(0));
    // Sobald die Zeile beantwortet ist, ist der Cursor weg.
    screen->append_movement_result("NORDEN"_s);
    assert_eq(label->text.split("\n"_s)[cursor_line_index], "▶NORDEN"_s);
    screen->queue_free();
}

void TestIngameScreen::test_message_with_embedded_newlines_splits_into_separate_log_lines() {
    Ref<IngameScreen> screen = _load_screen();
    screen->show_message("ERSTE ZEILE\nZWEITE ZEILE"_s);
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(screen->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    PackedStringArray lines = label->text.split("\n"_s);
    assert_eq(lines.size(), IngameScreen::MESSAGE_LOG_LINE_COUNT);
    assert_eq(lines[10], "ERSTE ZEILE"_s);
    assert_eq(lines[11], "ZWEITE ZEILE"_s);
    screen->queue_free();
}

void TestIngameScreen::test_clear_message_resets_log_completely() {
    Ref<IngameScreen> screen = _load_screen();
    screen->show_message("A"_s);
    screen->show_message("B"_s);
    screen->clear_message();
    screen->show_message("C"_s);
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(screen->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    PackedStringArray lines = label->text.split("\n"_s);
    assert_eq(lines.size(), IngameScreen::MESSAGE_LOG_LINE_COUNT);
    assert_eq(lines[lines.size() - 1], "C"_s);
    for (Int i = 0, i_end = lines.size() - 1; i < i_end; ++i) {
        assert_eq(lines[i], ""_s, "clear_message() sollte auf 11 Leerzeilen + Cursor zuruecksetzen"_s);
    }
    screen->queue_free();
}

void TestIngameScreen::test_prompt_api_updates_prompt_label() {
    Ref<IngameScreen> screen = _load_screen();
    screen->show_prompt("RICHTUNG?"_s);
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(screen->get_node("ContentRoot/MessageArea/PromptLabel"_s));
    assert_eq(label->text, "RICHTUNG?"_s);
    screen->queue_free();
}

void TestIngameScreen::test_status_line_api_updates_status_line_label() {
    Ref<IngameScreen> screen = _load_screen();
    screen->set_status_line("ZU FUSS"_s);
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(screen->get_node("ContentRoot/StatusLine/StatusLineLabel"_s));
    assert_eq(label->text, "ZU FUSS"_s);
    screen->queue_free();
}

void TestIngameScreen::test_borders_use_nearest_filter_and_screenshot_color() {
    Ref<IngameScreen> screen = _load_screen();
    Ref<NinePatchRect> map_border = cast<NinePatchRect>(screen->get_node("BorderLayer/MapBorder"_s));
    Ref<NinePatchRect> status_border = cast<NinePatchRect>(screen->get_node("BorderLayer/StatusBorder"_s));
    assert_eq(map_border->texture_filter, CanvasItem::TEXTURE_FILTER_NEAREST);
    assert_eq(status_border->texture_filter, CanvasItem::TEXTURE_FILTER_NEAREST);
    assert_eq(map_border->modulate, IngameScreen::BORDER_COLOR());
    screen->queue_free();
}

void TestIngameScreen::test_game_viewport_container_available_for_embedding() {
    Ref<IngameScreen> screen = _load_screen();
    assert_true(screen->get_game_viewport_container() != nullptr);
    assert_true(screen->get_status_panel_container() != nullptr);
    screen->queue_free();
}

void TestIngameScreen::test_status_line_spans_full_bottom_screen_width() {
    Ref<IngameScreen> screen = _load_screen();
    Ref<Control> status_line = cast<Control>(screen->get_node("ContentRoot/StatusLine"_s));
    Ref<DddBitmapLabel> status_line_label = cast<DddBitmapLabel>(screen->get_node("ContentRoot/StatusLine/StatusLineLabel"_s));
    assert_eq(status_line->get_offset_left(), 0.0);
    assert_eq(status_line->get_offset_top(), double(IngameScreen::SCREEN_SIZE.y - IngameScreen::CHAR_SIZE.y));
    assert_eq(status_line->get_offset_right(), double(IngameScreen::SCREEN_SIZE.x));
    assert_eq(status_line->get_offset_bottom(), double(IngameScreen::SCREEN_SIZE.y));
    assert_eq(status_line_label->get_offset_right(), double(IngameScreen::SCREEN_SIZE.x));
    assert_eq(status_line_label->get_offset_bottom(), double(IngameScreen::CHAR_SIZE.y));
    assert_eq(status_line_label->max_columns, 40);
    screen->queue_free();
}

// Zaubermenue (`twna` Z. 294-306): der Zaubername bleibt weiss, die
// Konzentrationsmeldung ist orange ({81}), das Gelingen cyan ({9F}), die
// Absagen hellrot ({96}) und der Abbruch gelb ({9E}). Bis 2026-08-12 ging
// der ganze Block einfarbig weiss durch (siehe
// docs/port_vs_original_deviations.md Nr. 43).
void TestIngameScreen::test_spell_menu_lines_keep_their_original_colors() {
    Ref<IngameScreen> screen = _load_screen();
    TypedArray<String> lines = array_of<String>({"MAG. LICHT"_s, "DU KONZENTRIERST"_s, "DICH..."_s, "ES GELINGT!"_s});
    screen->append_new_lines(lines);
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(screen->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    PackedStringArray text_lines = label->text.split("\n"_s);
    Dictionary expected = dict(
        {{"MAG. LICHT"_s, IngameScreen::DEFAULT_MESSAGE_COLOR},
         {"DU KONZENTRIERST"_s, IngameScreen::SPELL_CONCENTRATION_COLOR()},
         {"DICH..."_s, IngameScreen::SPELL_CONCENTRATION_COLOR()},
         {"ES GELINGT!"_s, IngameScreen::CYAN_MESSAGE_COLOR()}});
    for (Int i = 0, i_end = text_lines.size(); i < i_end; ++i) {
        if (expected.has(text_lines[i])) {
            assert_eq(label->line_colors[i], expected[text_lines[i]], "falsche Farbe fuer '%s'"_s % text_lines[i]);
        }
    }
    screen->queue_free();
}

void TestIngameScreen::test_spell_menu_rejections_are_light_red_and_the_cancel_is_yellow() {
    Ref<IngameScreen> screen = _load_screen();
    TypedArray<String> lines = array_of<String>({"GELINGT NICHT!"_s, "WOZU JETZT?"_s, "KANNST DU NICHT!"_s, "KEINER"_s});
    screen->append_new_lines(lines);
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(screen->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    PackedStringArray text_lines = label->text.split("\n"_s);
    for (Int i = 0, i_end = text_lines.size(); i < i_end; ++i) {
        const String subject = text_lines[i];
        if (subject == "GELINGT NICHT!"_s || subject == "WOZU JETZT?"_s || subject == "KANNST DU NICHT!"_s) {
            assert_eq(label->line_colors[i], IngameScreen::MISS_MESSAGE_COLOR(), text_lines[i]);
        } else if (subject == "KEINER"_s) {
            assert_eq(label->line_colors[i], IngameScreen::PROMPT_COLOR(), text_lines[i]);
        }
    }
    screen->queue_free();
}

// Die orange Farbe ist am laufenden Original gemessen (Farbe 8, gelesen an
// der NAHR.VORRAT-Zeile) -- und dieselbe Aufnahme lieferte fuer drei schon
// hinterlegte Farben exakt deren Werte. Dieser Test haelt genau diese
// Gegenprobe fest: waeren die vier Konstanten aus verschiedenen Paletten,
// waere die Messung wertlos.
// `twnm`/`twnp` Z. 900 und `twna` Z. 56 drucken "NICHT HIER!" beide mit
// `{96}` -- derselben Farbe wie BLOCKIERT!. Der Port zeigte sie in der
// Standardfarbe.
void TestIngameScreen::test_not_here_is_light_red_like_blocked() {
    Ref<IngameScreen> screen = _load_screen();
    screen->show_message("NICHT HIER!"_s);
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(screen->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    PackedStringArray text_lines = label->text.split("\n"_s);
    Int index = text_lines.find("NICHT HIER!"_s);
    assert_true(index >= 0, "Meldung fehlt: %s"_s % array({text_lines}));
    assert_eq(label->line_colors[index], IngameScreen::BLOCKED_MESSAGE_COLOR());
    screen->queue_free();
}

// ENTSCHIEDEN 2026-08-23: eine Farbfamilie statt zweier. Bis dahin trugen
// die Textfensterfarben live in VICE abgetastete Werte, `C64Palette` das
// dschwen-Profil -- dasselbe PETSCII-Steuerbyte sah damit in einer Kachel
// anders aus als im Text daneben. Was die Abtastungen belegt haben, war der
// FARBINDEX jeder Meldung; den RGB-Wert liefert jetzt das Profil.
//
// Dieser Test prueft die Bindung, nicht mehr sieben Literale: er wird rot,
// sobald eine Konstante wieder einen eigenen Wert bekommt.
void TestIngameScreen::test_message_colours_come_from_the_project_palette() {
    Dictionary expected = dict({
        {10, IngameScreen::BLOCKED_MESSAGE_COLOR()},  // {96} hellrot

        {13, IngameScreen::LIGHT_GREEN_MESSAGE_COLOR()},  // {99}

        {3, IngameScreen::CYAN_MESSAGE_COLOR()},  // {9F}

        {7, IngameScreen::YELLOW_MESSAGE_COLOR()},  // {9E}

        {4, IngameScreen::PARRY_MESSAGE_COLOR()},  // {9C} "DU PARIERST."

        {8, IngameScreen::ORANGE_MESSAGE_COLOR()},  // {81}

        {14, IngameScreen::BORDER_COLOR()}  // Rahmen, hellblau
    });
    for (Variant index : expected.keys()) {
        assert_eq(expected[index], C64Palette::color(to_int(index)), "Farbindex %d weicht vom dschwen-Profil ab"_s % index);
    }
    // Die abgeleiteten Konstanten haengen weiter an ihren Quellen.
    assert_eq(IngameScreen::SPELL_CONCENTRATION_COLOR(), IngameScreen::ORANGE_MESSAGE_COLOR());
    assert_eq(IngameScreen::PROMPT_COLOR(), IngameScreen::YELLOW_MESSAGE_COLOR());
    assert_eq(IngameScreen::MISS_MESSAGE_COLOR(), IngameScreen::BLOCKED_MESSAGE_COLOR());
}

// Bewegliches Pruefmass daneben: die sieben Indizes muessen weiterhin
// VERSCHIEDEN sein. Ohne diesen Gegenfall waere der Test oben auch dann
// gruen, wenn C64Palette lauter gleiche Farben lieferte.
void TestIngameScreen::test_the_seven_message_colours_stay_distinct() {
    TypedArray<Color> seen;
    for (Int index : array_of<Int>({10, 13, 3, 7, 4, 8, 14})) {
        Color colour = C64Palette::color(index);
        assert_false(seen.has(colour), "Farbindex %d doppelt"_s % index);
        seen.append(colour);
    }
}

// Und die alten, helleren Abtastwerte duerfen nicht zurueckkommen.
void TestIngameScreen::test_the_second_colour_family_is_gone() {
    for (Color old_value : array_of<Color>(
             {Color8(183, 99, 30), Color8(183, 255, 134), Color8(126, 243, 214), Color8(255, 255, 70), Color8(170, 64, 245),
              Color8(238, 123, 149), Color8(162, 144, 249)})) {
        for (Int index = 0; index < 16; ++index) {
            assert_ne(C64Palette::color(index), old_value, "das Abtastprofil ist nicht das Projektprofil"_s);
        }
    }
}

// Die Sperrmeldungen des Zaubermenues sind hellrot -- teils mit eigenem
// {96}, teils als Folgezeile, die es erbt. Jede dieser Zeilen kommt im
// ganzen Original nur mit dieser einen Farbe vor.
void TestIngameScreen::test_spell_block_messages_are_light_red() {
    Ref<IngameScreen> screen = _load_screen();
    TypedArray<String> lines =
        array_of<String>({"ZU WENIG"_s, "INGREDENZIEN!"_s, "NICHT GENUG"_s, "ASTRALENERGIE!"_s, "DU KANNST DEN"_s, "SPRUCH NICHT!"_s});
    screen->append_new_lines(lines);
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(screen->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    PackedStringArray text_lines = label->text.split("\n"_s);
    for (Int i = 0, i_end = text_lines.size(); i < i_end; ++i) {
        if (lines.has(text_lines[i])) {
            assert_eq(label->line_colors[i], IngameScreen::MISS_MESSAGE_COLOR(), text_lines[i]);
        }
    }
    screen->queue_free();
}

// `ZU WENIG ZUTATEN` (twnk/twnl/twnq Z. 3010) ist die Ausnahme: kein
// eigenes Farbbyte, und der Weg dorthin fuehrt an Z. 3006/3008 vorbei --
// die letzte gesetzte Farbe stammt aus der J/N-Abfrage Z. 971 und ist
// HELLGRUEN. Die aehnlich beginnende Zeile `ZU WENIG` bleibt hellrot,
// die beiden duerfen sich nicht vermischen.
void TestIngameScreen::test_the_ingredient_block_of_the_magic_order_is_light_green() {
    Ref<IngameScreen> screen = _load_screen();
    TypedArray<String> lines = array_of<String>({"ZU WENIG"_s, "ZU WENIG ZUTATEN"_s});
    screen->append_new_lines(lines);
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(screen->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    PackedStringArray text_lines = label->text.split("\n"_s);
    for (Int i = 0, i_end = text_lines.size(); i < i_end; ++i) {
        const String subject = text_lines[i];
        if (subject == "ZU WENIG"_s) {
            assert_eq(label->line_colors[i], IngameScreen::MISS_MESSAGE_COLOR());
        } else if (subject == "ZU WENIG ZUTATEN"_s) {
            assert_eq(label->line_colors[i], IngameScreen::LIGHT_GREEN_MESSAGE_COLOR());
        }
    }
    screen->queue_free();
}

// Abweichung Nr. 374: `POKE2023,71` trifft Zeile 24, Spalte 39 -- die unterste
// Bildschirmzeile unter dem Textfenster. Der Text bleibt unberuehrt, auch wenn
// die letzte Zeile alle 16 Stellen fuellt.
void TestIngameScreen::test_the_corner_wait_marker_sits_below_the_text_window() {
    Ref<IngameScreen> screen = _load_screen();
    screen->append_message_line("ZURÜCKGETRIEBEN."_s, IngameScreen::BLOCKED_MESSAGE_COLOR());
    TypedArray<String> lines = screen->_message_lines.duplicate();
    screen->show_corner_wait_marker();
    assert_eq(screen->_message_lines, lines, "Z. 4405 hat kein SYS5681, der Text bleibt stehen"_s);
    assert_true(screen->has_corner_wait_marker());
    Ref<DddBitmapLabel> label = screen->_corner_marker_label;
    assert_eq(label->text.length(), 40, "Spalte 39"_s);
    assert_true(label->text.ends_with(IngameScreen::CURSOR_FOLLOWUP_GLYPH), "Zeichen 71"_s);
    assert_eq(label->get_global_position().y, 192.0, "Zeile 24"_s);
    assert_eq(label->font_color, IngameScreen::DEFAULT_MESSAGE_COLOR, "POKE56295,1 -- Weiss (Nr. 282)"_s);
    screen->clear_corner_wait_marker();
    assert_false(screen->has_corner_wait_marker(), "POKE2023,32"_s);
    assert_eq(screen->_message_lines, lines);
    screen->queue_free();
}

// Abweichung Nr. 179, im Durchspiellauf der 64. Sitzung live gemessen: die
// drei Meldungsgruppen der beiden Ego-3D-Dungeons laufen ueber
// `DungeonTurnResult.messages` und damit ueber show_message() -- und standen
// dort weiss auf dem Schirm, obwohl das Original sie faerbt:
//
//   212 …SYS5681:PRINT"{96}RUMMS!{13}"…
//   214 …SYS5681:PRINT"{96}DIE TÜR LÄSST{13}":SYS5681:PRINT"SICH NICHT{13}
//   216 …SYS5681:PRINT"ÖFFNEN.{13}":GOTO100
//   220 …IFF=1THENSYS5681:PRINT"{9A}DAS LICHT IST{13}":SYS5681:PRINT"VERBRAUCHT!{13}
//
// Die Folgezeilen tragen kein eigenes Farbbyte und erben es (eine
// PETSCII-Farbe gilt bis zur naechsten). Alle sechs Zeichenketten kommen im
// ganzen Spiel genau zweimal vor (`twnm` und `twnp`) und dort mit genau
// dieser einen Farbe -- nachgezaehlt ueber alle achtzehn Treiber.
void TestIngameScreen::test_dungeon_wall_bump_is_light_red_like_blocked() {
    Ref<IngameScreen> screen = _load_screen();
    screen->show_message("VORWÄRTS\nRUMMS!"_s);
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(screen->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    PackedStringArray text_lines = label->text.split("\n"_s);
    Int vorwaerts = text_lines.find("VORWÄRTS"_s);
    Int rumms = text_lines.find("RUMMS!"_s);
    assert_true(rumms >= 0, "Meldung fehlt: %s"_s % array({text_lines}));
    assert_eq(label->line_colors[rumms], IngameScreen::BLOCKED_MESSAGE_COLOR());
    assert_eq(label->line_colors[vorwaerts], IngameScreen::DEFAULT_MESSAGE_COLOR, "das Aktionswort selbst hat kein Farbbyte"_s);
    screen->queue_free();
}

void TestIngameScreen::test_dungeon_locked_door_lines_are_light_red() {
    Ref<IngameScreen> screen = _load_screen();
    screen->show_message("DIE TÜR LÄSST\nSICH NICHT\nÖFFNEN."_s);
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(screen->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    PackedStringArray text_lines = label->text.split("\n"_s);
    for (String zeile : array_of<String>({"DIE TÜR LÄSST"_s, "SICH NICHT"_s, "ÖFFNEN."_s})) {
        Int index = text_lines.find(zeile);
        assert_true(index >= 0, "Zeile fehlt: %s"_s % array({text_lines}));
        assert_eq(label->line_colors[index], IngameScreen::BLOCKED_MESSAGE_COLOR(), "'%s' erbt das {96} aus Z. 214"_s % zeile);
    }
    screen->queue_free();
}

void TestIngameScreen::test_dungeon_light_consumed_lines_are_light_blue() {
    Ref<IngameScreen> screen = _load_screen();
    screen->show_message("DAS LICHT IST\nVERBRAUCHT!"_s);
    Ref<DddBitmapLabel> label = cast<DddBitmapLabel>(screen->get_node("ContentRoot/MessageArea/MessageLabel"_s));
    PackedStringArray text_lines = label->text.split("\n"_s);
    for (String zeile : array_of<String>({"DAS LICHT IST"_s, "VERBRAUCHT!"_s})) {
        Int index = text_lines.find(zeile);
        assert_true(index >= 0, "Zeile fehlt: %s"_s % array({text_lines}));
        assert_eq(label->line_colors[index], IngameScreen::LIGHT_BLUE_MESSAGE_COLOR(), "'%s' traegt das {9A} aus Z. 220"_s % zeile);
    }
    // {9A} ist PETSCII 154 = C64-Farbindex 14 -- und der kommt aus demselben
    // Profil wie alle anderen Textfensterfarben (siehe
    // test_message_colours_come_from_the_project_palette).
    assert_eq(IngameScreen::LIGHT_BLUE_MESSAGE_COLOR(), C64Palette::COLORS()[14]);
    screen->queue_free();
}

// --- Abweichung Nr. 262: das Fenster ueberlebt den Szenenwechsel ---

// Kampf und Weltkarte sind im Original derselbe Treiber (`twna`): beim
// Kampfende wechselt kein Bildschirm, das Meldungsfenster laeuft mit seinem
// ganzen Inhalt weiter. Der Port wechselt die Szene und nimmt es deshalb mit.
void TestIngameScreen::test_a_snapshot_carries_every_visible_line_with_its_colour() {
    Ref<IngameScreen> screen = _load_screen();
    TypedArray<String> lines = array_of<String>({"WALDSCHRAT IST"_s, "GETÖTET!"_s});
    screen->append_new_lines(lines, IngameScreen::MISS_MESSAGE_COLOR());
    Array snapshot = screen->snapshot_message_lines();
    assert_eq(snapshot.size(), IngameScreen::MESSAGE_LOG_LINE_COUNT);
    TypedArray<String> texts;
    for (Variant entry : snapshot) {
        texts.append(to_string(invoke(entry, "get"_s, "text"_s, ""_s)));
    }
    assert_true(texts.has("WALDSCHRAT IST"_s), "Text fehlt im Schnappschuss: %s"_s % str(texts));
    assert_true(texts.has("GETÖTET!"_s));
    Int index = texts.find("GETÖTET!"_s);
    assert_eq(invoke(snapshot[index], "get"_s, "color"_s), IngameScreen::MISS_MESSAGE_COLOR(), "die Farbe geht verloren"_s);
    screen->queue_free();
}

void TestIngameScreen::test_restoring_puts_the_lines_back_in_order() {
    Ref<IngameScreen> screen = _load_screen();
    TypedArray<String> lines = array_of<String>({"----- SIEG -----"_s, ""_s, "DU ERBEUTEST"_s, "20 GOLDSTÜCKE!"_s});
    screen->append_new_lines(lines);
    Array snapshot = screen->snapshot_message_lines();
    Ref<IngameScreen> target = _load_screen();
    target->restore_message_lines(snapshot);
    Array restored = target->_message_lines;
    String joined = "\n"_s.join(PackedStringArray(restored));
    assert_true(joined.contains("----- SIEG -----"_s), "Siegzeile fehlt: %s"_s % joined);
    assert_true(joined.contains("20 GOLDSTÜCKE!"_s));
    // Die Reihenfolge bleibt erhalten.
    Int sieg = restored.find("----- SIEG -----"_s);
    Int gold = restored.find("20 GOLDSTÜCKE!"_s);
    assert_true(sieg >= 0 && gold > sieg, "Reihenfolge verdreht: %s"_s % joined);
    screen->queue_free();
    target->queue_free();
}

// Die uebernommene Cursorzeile faellt weg -- den Zugkopf schreibt die neue
// Szene selbst (`twna` Z. 9). Sonst stuende die erste Meldung ohne Dreieck
// da oder kleble am uebernommenen Text.
void TestIngameScreen::test_restoring_drops_the_carried_cursor_line() {
    Ref<IngameScreen> screen = _load_screen();
    TypedArray<String> lines = array_of<String>({"3 GOLDSTÜCKE!"_s});
    screen->append_new_lines(lines);
    screen->show_idle_cursor();
    Array snapshot = screen->snapshot_message_lines();
    Ref<IngameScreen> target = _load_screen();
    target->restore_message_lines(snapshot);
    Array restored = target->_message_lines;
    assert_eq(to_string(restored[restored.size() - 1]), "3 GOLDSTÜCKE!"_s, "die Cursorzeile wurde mituebernommen: %s"_s % str(restored));
    screen->queue_free();
    target->queue_free();
}

void TestIngameScreen::test_restoring_nothing_leaves_the_window_alone() {
    Ref<IngameScreen> screen = _load_screen();
    Array before = screen->_message_lines.duplicate();
    screen->restore_message_lines(Array());
    assert_eq(screen->_message_lines, before);
    screen->queue_free();
}

// Abweichung Nr. 475 (`twnh` Z. 1146/1153): beide Ziffern der Antwort stehen
// weiss, nicht nur die zuletzt getippte.
void TestIngameScreen::test_a_two_digit_answer_is_white_in_both_digits() {
    Ref<IngameScreen> screen = _load_screen();
    screen->append_message_line("TROLLS?"_s, IngameScreen::LIGHT_GREEN_MESSAGE_COLOR());
    screen->begin_inline_input();
    screen->append_movement_result("1"_s);
    screen->begin_inline_input(IngameScreen::DEFAULT_MESSAGE_COLOR, false);
    screen->append_movement_result("2"_s);
    Int last = screen->_message_lines.size() - 1;
    assert_eq(screen->_message_lines[last], "TROLLS? 12"_s);
    assert_eq(screen->_message_line_color_splits[last], 8);
    assert_eq(screen->_message_line_colors_secondary[last], IngameScreen::DEFAULT_MESSAGE_COLOR);
    screen->queue_free();
}

static const ClassBinder<TestIngameScreen> binder_TestIngameScreen(
    "TestIngameScreen", "res://tests/test_ingame_screen.gd", [](ClassInfo& c) {
        c.test("test_internal_resolution_is_320x200", &TestIngameScreen::test_internal_resolution_is_320x200);
        c.test("test_integer_scaling_window_overrides", &TestIngameScreen::test_integer_scaling_window_overrides);
        c.test("test_stretch_mode_is_viewport_with_keep_aspect", &TestIngameScreen::test_stretch_mode_is_viewport_with_keep_aspect);
        c.test("test_map_area_is_positioned_at_original_origin", &TestIngameScreen::test_map_area_is_positioned_at_original_origin);
        c.test("test_status_area_is_positioned_right_of_map", &TestIngameScreen::test_status_area_is_positioned_right_of_map);
        c.test(
            "test_message_area_places_log_lines_next_to_map_border",
            &TestIngameScreen::test_message_area_places_log_lines_next_to_map_border);
        c.test("test_all_layout_positions_are_integers", &TestIngameScreen::test_all_layout_positions_are_integers);
        c.test("test_message_area_and_status_line_nodes_exist", &TestIngameScreen::test_message_area_and_status_line_nodes_exist);
        c.test("test_debug_overlay_hidden_by_default", &TestIngameScreen::test_debug_overlay_hidden_by_default);
        c.test("test_set_debug_visible_toggles_overlay", &TestIngameScreen::test_set_debug_visible_toggles_overlay);
        c.test("test_message_api_updates_message_label", &TestIngameScreen::test_message_api_updates_message_label);
        c.test(
            "test_blocked_message_renders_in_special_color_and_is_followed_by_blank_line",
            &TestIngameScreen::test_blocked_message_renders_in_special_color_and_is_followed_by_blank_line);
        c.test(
            "test_blocked_message_color_does_not_leak_after_scrolling_out",
            &TestIngameScreen::test_blocked_message_color_does_not_leak_after_scrolling_out);
        c.test("test_cursor_starts_in_line_twelve_on_fresh_screen", &TestIngameScreen::test_cursor_starts_in_line_twelve_on_fresh_screen);
        c.test(
            "test_each_new_line_shifts_existing_lines_up_by_exactly_one",
            &TestIngameScreen::test_each_new_line_shifts_existing_lines_up_by_exactly_one);
        c.test(
            "test_message_area_preserves_twelve_lines_with_bottom_bar_below_map_border",
            &TestIngameScreen::test_message_area_preserves_twelve_lines_with_bottom_bar_below_map_border);
        c.test(
            "test_message_log_appends_via_idle_cursor_between_actions",
            &TestIngameScreen::test_message_log_appends_via_idle_cursor_between_actions);
        c.test(
            "test_message_log_caps_at_twelve_lines_and_drops_oldest",
            &TestIngameScreen::test_message_log_caps_at_twelve_lines_and_drops_oldest);
        c.test(
            "test_idle_cursor_stays_in_line_and_is_drawn_animated",
            &TestIngameScreen::test_idle_cursor_stays_in_line_and_is_drawn_animated);
        c.test(
            "test_message_with_embedded_newlines_splits_into_separate_log_lines",
            &TestIngameScreen::test_message_with_embedded_newlines_splits_into_separate_log_lines);
        c.test("test_clear_message_resets_log_completely", &TestIngameScreen::test_clear_message_resets_log_completely);
        c.test("test_prompt_api_updates_prompt_label", &TestIngameScreen::test_prompt_api_updates_prompt_label);
        c.test("test_status_line_api_updates_status_line_label", &TestIngameScreen::test_status_line_api_updates_status_line_label);
        c.test(
            "test_borders_use_nearest_filter_and_screenshot_color",
            &TestIngameScreen::test_borders_use_nearest_filter_and_screenshot_color);
        c.test(
            "test_game_viewport_container_available_for_embedding",
            &TestIngameScreen::test_game_viewport_container_available_for_embedding);
        c.test("test_status_line_spans_full_bottom_screen_width", &TestIngameScreen::test_status_line_spans_full_bottom_screen_width);
        c.test("test_spell_menu_lines_keep_their_original_colors", &TestIngameScreen::test_spell_menu_lines_keep_their_original_colors);
        c.test(
            "test_spell_menu_rejections_are_light_red_and_the_cancel_is_yellow",
            &TestIngameScreen::test_spell_menu_rejections_are_light_red_and_the_cancel_is_yellow);
        c.test("test_not_here_is_light_red_like_blocked", &TestIngameScreen::test_not_here_is_light_red_like_blocked);
        c.test("test_message_colours_come_from_the_project_palette", &TestIngameScreen::test_message_colours_come_from_the_project_palette);
        c.test("test_the_seven_message_colours_stay_distinct", &TestIngameScreen::test_the_seven_message_colours_stay_distinct);
        c.test("test_the_second_colour_family_is_gone", &TestIngameScreen::test_the_second_colour_family_is_gone);
        c.test("test_spell_block_messages_are_light_red", &TestIngameScreen::test_spell_block_messages_are_light_red);
        c.test(
            "test_the_ingredient_block_of_the_magic_order_is_light_green",
            &TestIngameScreen::test_the_ingredient_block_of_the_magic_order_is_light_green);
        c.test(
            "test_the_corner_wait_marker_sits_below_the_text_window",
            &TestIngameScreen::test_the_corner_wait_marker_sits_below_the_text_window);
        c.test("test_dungeon_wall_bump_is_light_red_like_blocked", &TestIngameScreen::test_dungeon_wall_bump_is_light_red_like_blocked);
        c.test("test_dungeon_locked_door_lines_are_light_red", &TestIngameScreen::test_dungeon_locked_door_lines_are_light_red);
        c.test("test_dungeon_light_consumed_lines_are_light_blue", &TestIngameScreen::test_dungeon_light_consumed_lines_are_light_blue);
        c.test(
            "test_a_snapshot_carries_every_visible_line_with_its_colour",
            &TestIngameScreen::test_a_snapshot_carries_every_visible_line_with_its_colour);
        c.test("test_restoring_puts_the_lines_back_in_order", &TestIngameScreen::test_restoring_puts_the_lines_back_in_order);
        c.test("test_restoring_drops_the_carried_cursor_line", &TestIngameScreen::test_restoring_drops_the_carried_cursor_line);
        c.test("test_restoring_nothing_leaves_the_window_alone", &TestIngameScreen::test_restoring_nothing_leaves_the_window_alone);
        c.test("test_a_two_digit_answer_is_white_in_both_digits", &TestIngameScreen::test_a_two_digit_answer_is_white_in_both_digits);
    });

}  // namespace ddd
