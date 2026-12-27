// Uebersetzt aus tests/test_heal_amount_line.gd
#include "tests/suite.h"

#include "game/audio/original_audio_controller.h"
#include "game/audio/original_sound_effect_state.h"
#include "game/audio/sound_effect_event_catalog.h"
#include "game/character/character_creation_rules.h"
#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/magic/non_combat_spell_conversation.h"
#include "game/magic/non_combat_spell_conversation_state.h"
#include "game/magic/spell_casting_service.h"
#include "game/map/world_map_view.h"
#include "game/ui/ddd_bitmap_label.h"
#include "game/ui/ingame_screen.h"

namespace ddd {

// Abweichung Nr. 305 — **der Mengendialog der WUNDERHEILUNG**, der letzte
// Punkt des Ablaufvergleichs J.
//
// Am laufenden Original gemessen (2026-09-15, `ddd.twnm`, Schatzhoehle),
// Bildschirm- und Farb-RAM nach jedem Tastendruck:
//
// ```
// ES GELINGT!                     cyan
// -WIEVIEL? 000                   gelb, 000 blau        (keine Leerzeile)
//  Taste 1  -> -WIEVIEL? 100      1 weiss, 00 blau
//  Taste X  -> unveraendert       (Z. 4208 ignoriert sie)
//  DEL      -> -WIEVIEL? 000      alles zurueck, blau
//  12 s     -> unveraendert       (kein Zeitablauf)
//  0, 2, 5  -> -WIEVIEL? 025      025 weiss, dann Klang und Blitz
// ```
//
// Vitalitaet 50 -> 75, Astral 99 -> 64 (Z. 4201 -10, Z. 4220 `AS-J-1`,
// `GOSUB3302` +1).
//
// ## Was der Port anders machte
//
// 1. **Die dritte Ziffer erschien nie.** `_handle_heal_amount_key()` gab
//    nach ihr `[]` zurueck, und kein Controller zeichnete neu — auf dem
//    Schirm blieb `-WIEVIEL? 020` stehen. Weltkarte, Dungeon und Stadt
//    gleichermassen. Der Taktikkampf hat eine eigene Abfrage und zeichnet
//    VOR der Laengenpruefung — dort stimmte es.
// 2. **Die Weltkarte faerbte die Zeile gar nicht** (Nr. 253 hatte sie
//    ausgelassen): ganz weiss statt gelb/weiss/blau.
// 3. **Der Heilklang lief auf der Weltkarte viermal** — bei `D` und bei
//    jeder Ziffer, der gruene Blitz aus demselben Ereignis mit. Z. 319
//    spielt ihn EINMAL, hinter der dritten Ziffer.
// 4. **ESC schloss die Abfrage mit `KEINER`.** Das Original hat hier keinen
//    Ausweg und druckt `KEINER` nie.
class TestHealAmountLine : public McpTestSuite {
    DDD_CLASS(TestHealAmountLine, McpTestSuite)
public:
    static constexpr Int WUNDERHEILUNG = 4;
    inline static const String HEAL_SOUND_EFFECT = "twna_l319"_s;

    Ref<GameStateData> _created_game_state;

    String suite_name() override;
    Ref<SceneTree> _scene_tree();
    Ref<GameStateData> _game_state();
    void teardown() override;
    void _prepare(Ref<CharacterData> character);
    Ref<GameStateData> _prepared_state();
    Ref<WorldMapView> _world_scene();
    void _press(Ref<Node> scene, Int keycode);
    Int _heal_line_index(Ref<IngameScreen> screen);
    Ref<DddBitmapLabel> _label(Ref<IngameScreen> screen);
    void test_the_third_digit_is_printed_before_the_dialogue_closes();
    void test_escape_does_not_leave_the_amount_prompt();
    void test_escape_still_answers_the_letter_prompt_with_keiner();
    void test_the_world_map_shows_all_three_digits();
    void test_the_world_map_colours_the_amount_line();
    void test_the_world_map_plays_the_heal_sound_only_after_the_third_digit();
    void test_the_amount_prompt_has_no_timeout();
    void test_the_dungeon_shows_all_three_digits();
};

String TestHealAmountLine::suite_name() {
    return "heal_amount_line"_s;
}

Ref<SceneTree> TestHealAmountLine::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<GameStateData> TestHealAmountLine::_game_state() {
    Ref<GameStateData> existing = cast<GameStateData>(_scene_tree()->root->get_node_or_null("GameState"_s));
    if (existing != nullptr) {
        return existing;
    }
    _created_game_state = make<GameStateData>();
    _created_game_state->name = "GameState"_s;
    _scene_tree()->root->add_child(_created_game_state);
    return _created_game_state;
}

void TestHealAmountLine::teardown() {
    if (_created_game_state != nullptr) {
        _created_game_state->queue_free();
        _created_game_state = nullptr;
    }
}

// Der Pruefcharakter der Messung: WUNDERHEILUNG bekannt, jeder Wurf gelingt
// (Charisma 20), genug Astral, und viel fehlende Vitalitaet.
void TestHealAmountLine::_prepare(Ref<CharacterData> character) {
    character->known_spell_ids = array_of<Int>({WUNDERHEILUNG});
    character->charisma = 20;
    character->astral_energy = 99;
    character->astral_energy_max = 99;
    character->vitality = 50;
    character->vitality_max = 999;
    for (Int ingredient_id = 0; ingredient_id < 8; ++ingredient_id) {
        character->set_ingredient_quantity(ingredient_id, 9);
    }
}

Ref<GameStateData> TestHealAmountLine::_prepared_state() {
    Ref<GameStateData> state = _game_state();
    state->reset_for_tests();
    state->begin_new_game();
    state->character->food = CharacterCreationRules::START_FOOD;
    _prepare(state->character);
    return state;
}

Ref<WorldMapView> TestHealAmountLine::_world_scene() {
    Ref<PackedScene> packed =
        cast<PackedScene>(ResourceLoader::load("res://scenes/map/world_map.tscn"_s, ""_s, ResourceLoader::CACHE_MODE_IGNORE_DEEP));
    Ref<WorldMapView> scene = cast<WorldMapView>(packed->instantiate());
    _scene_tree()->root->add_child(scene);
    if (!scene->is_node_ready()) {
        scene->propagate_notification(Node::NOTIFICATION_READY);
    }
    scene->get_ingame_screen()->spell_concentration_seconds = 0.0;
    return scene;
}

void TestHealAmountLine::_press(Ref<Node> scene, Int keycode) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->keycode = keycode;
    event->physical_keycode = keycode;
    event->pressed = true;
    scene->_unhandled_input(event);
}

// Die Mengenzeile im Fenster — die unterste, die mit `-WIEVIEL? ` beginnt.
// Nicht einfach "die letzte Zeile": nach dem Schliessen legt der Rundenkopf
// eine Cursorzeile darunter.
Int TestHealAmountLine::_heal_line_index(Ref<IngameScreen> screen) {
    for (Int index = screen->_message_lines.size() - 1; index > -1; --index) {
        if (screen->_message_lines[index].begins_with(NonCombatSpellConversation::HEAL_AMOUNT_LABEL)) {
            return index;
        }
    }
    return -1;
}

Ref<DddBitmapLabel> TestHealAmountLine::_label(Ref<IngameScreen> screen) {
    return cast<DddBitmapLabel>(screen->get_node("ContentRoot/MessageArea/MessageLabel"_s));
}

// --- Das Gespraech selbst ------------------------------------------------------

// Z. 4210 `PRINT"{05}"U$;` druckt auch die dritte Ziffer.
void TestHealAmountLine::test_the_third_digit_is_printed_before_the_dialogue_closes() {
    Ref<CharacterData> character = make<CharacterData>();
    _prepare(character);
    Ref<NonCombatSpellConversation> conversation = make<NonCombatSpellConversation>();
    conversation->start(character, SpellCastingService::CONTEXT_WORLD);
    conversation->handle_keycode(KEY_D);
    conversation->handle_keycode(KEY_0);
    conversation->handle_keycode(KEY_2);
    TypedArray<String> last = conversation->handle_keycode(KEY_5);
    assert_eq(last, array_of<String>({"-WIEVIEL? 025"_s}));
    assert_false(conversation->is_active);
    assert_true(conversation->shows_heal_amount_line(), "die fertige Zeile ist noch die Mengenzeile"_s);
    assert_eq(conversation->heal_amount_placeholder_length(), 0, "nichts mehr blau"_s);
    assert_eq(character->vitality, 75);
    assert_eq(character->astral_energy, 64, "99 - 10 - 25 - 1 + 1"_s);
}

// Z. 4208 `IFU$<"0"ORU$>"9"GOTO4206`: jede andere Taste faellt wortlos
// zurueck — auch ESC, die es auf dem C64 gar nicht gibt.
void TestHealAmountLine::test_escape_does_not_leave_the_amount_prompt() {
    Ref<CharacterData> character = make<CharacterData>();
    _prepare(character);
    Ref<NonCombatSpellConversation> conversation = make<NonCombatSpellConversation>();
    conversation->start(character, SpellCastingService::CONTEXT_WORLD);
    conversation->handle_keycode(KEY_D);
    conversation->handle_keycode(KEY_1);
    assert_eq(conversation->handle_keycode(KEY_ESCAPE), TypedArray<String>());
    assert_eq(conversation->handle_keycode(KEY_X), TypedArray<String>());
    assert_true(conversation->is_awaiting_heal_amount(), "die Abfrage steht noch"_s);
    assert_eq(conversation->state->input_buffer, "1"_s, "und die getippte Ziffer auch"_s);
}

// Die Gegenprobe: vor dem Wurf ist ESC weiterhin die Absage der
// Buchstabenabfrage (Z. 293/294 — jede Taste ausser A-P).
void TestHealAmountLine::test_escape_still_answers_the_letter_prompt_with_keiner() {
    Ref<CharacterData> character = make<CharacterData>();
    _prepare(character);
    Ref<NonCombatSpellConversation> conversation = make<NonCombatSpellConversation>();
    conversation->start(character, SpellCastingService::CONTEXT_WORLD);
    assert_eq(conversation->handle_keycode(KEY_ESCAPE), array_of<String>({"KEINER"_s}));
}

// --- Die Weltkarte ------------------------------------------------------------

void TestHealAmountLine::test_the_world_map_shows_all_three_digits() {
    Ref<GameStateData> state = _prepared_state();
    Ref<WorldMapView> scene = _world_scene();
    Ref<IngameScreen> screen = scene->get_ingame_screen();
    _press(scene, KEY_Z);
    _press(scene, KEY_D);
    for (Int key : array_of<Int>({KEY_0, KEY_2, KEY_5})) {
        _press(scene, key);
    }
    Int index = _heal_line_index(screen);
    assert_true(index >= 0, "keine Mengenzeile im Fenster: %s"_s % str(screen->_message_lines));
    if (index >= 0) {
        assert_eq(screen->_message_lines[index], "-WIEVIEL? 025"_s, "war: %s"_s % str(screen->_message_lines));
    }
    assert_eq(state->character->vitality, 75);
    scene->queue_free();
}

// Am Farb-RAM gemessen: gelb, weiss, blau — und nach der dritten Ziffer
// kein Blau mehr.
void TestHealAmountLine::test_the_world_map_colours_the_amount_line() {
    _prepared_state();
    Ref<WorldMapView> scene = _world_scene();
    Ref<IngameScreen> screen = scene->get_ingame_screen();
    Ref<DddBitmapLabel> label = _label(screen);
    _press(scene, KEY_Z);
    _press(scene, KEY_D);
    Int index = _heal_line_index(screen);
    assert_true(index >= 0, "keine Mengenzeile"_s);
    if (index < 0) {
        scene->queue_free();
        return;
    }
    assert_eq(label->line_colors[index], IngameScreen::PROMPT_COLOR(), "Aufforderung gelb"_s);
    assert_eq(label->line_color_splits[index], 10, "Ziffernfeld hinter `-WIEVIEL? `"_s);
    assert_eq(label->line_color_splits_second[index], 10, "000 ganz blau"_s);
    _press(scene, KEY_1);
    index = _heal_line_index(screen);
    assert_eq(label->line_color_splits_second[index], 11, "nach `1` nur noch 00 blau"_s);
    _press(scene, KEY_0);
    _press(scene, KEY_5);
    index = _heal_line_index(screen);
    assert_eq(label->line_colors[index], IngameScreen::PROMPT_COLOR(), "fertige Zeile: Aufforderung gelb"_s);
    assert_eq(label->line_color_splits[index], 10);
    assert_eq(label->line_color_splits_second[index], -1, "fertige Zeile: kein Blau"_s);
    scene->queue_free();
}

// Z. 319: der Klang steht HINTER der dritten Ziffer, einmal.
void TestHealAmountLine::test_the_world_map_plays_the_heal_sound_only_after_the_third_digit() {
    _prepared_state();
    Ref<OriginalAudioController> audio = OriginalAudioController::find_shared();
    assert_true(audio != nullptr, "Autoload OriginalAudio fehlt"_s);
    if (audio == nullptr) {
        return;
    }
    audio->event_catalog->load_from_file();
    Ref<WorldMapView> scene = _world_scene();
    TypedArray<String> heard;
    for (Int key : array_of<Int>({KEY_Z, KEY_D, KEY_0, KEY_2, KEY_5})) {
        audio->reset_event_chain();
        audio->effect_state->last_audio_id = ""_s;
        _press(scene, key);
        heard.append(audio->effect_state->last_audio_id);
    }
    assert_eq(heard, array_of<String>({""_s, ""_s, ""_s, ""_s, HEAL_SOUND_EFFECT}));
    scene->queue_free();
}

// Die Schleife Z. 316-317 zaehlt nicht — der Rundentimer darf die Abfrage
// nicht schliessen.
void TestHealAmountLine::test_the_amount_prompt_has_no_timeout() {
    _prepared_state();
    Ref<WorldMapView> scene = _world_scene();
    Ref<IngameScreen> screen = scene->get_ingame_screen();
    _press(scene, KEY_Z);
    _press(scene, KEY_D);
    scene->_advance_round_timer(0.0);
    scene->_advance_round_timer(30.0);
    assert_true(invoke(scene->_non_combat_spell_conversation, "is_awaiting_heal_amount"_s).to<bool>(), "nach 30 s noch offen"_s);
    assert_eq(screen->_message_lines[_heal_line_index(screen)], "-WIEVIEL? 000"_s);
    scene->queue_free();
}

// --- Der Dungeon ----------------------------------------------------------------

void TestHealAmountLine::test_the_dungeon_shows_all_three_digits() {
    Ref<GameStateData> state = _prepared_state();
    Ref<PackedScene> packed = cast<PackedScene>(load("res://scenes/dungeon3d/schatzhoehle.tscn"_s));
    Ref<Node> scene = packed->instantiate();
    _scene_tree()->root->add_child(scene);
    if (!scene->is_node_ready()) {
        scene->propagate_notification(Node::NOTIFICATION_READY);
    }
    _scene_tree()->current_scene = scene;
    invoke(scene, "_load_and_start"_s);
    Ref<IngameScreen> screen = prop(scene, "_ingame_screen"_s).to<IngameScreen>();
    if (screen == nullptr) {
        skip("ohne aufgebauten Bildschirm ist nichts zu messen -- braucht den Editor"_s);
        scene->queue_free();
        return;
    }
    screen->spell_concentration_seconds = 0.0;
    _press(scene, KEY_Z);
    _press(scene, KEY_D);
    for (Int key : array_of<Int>({KEY_0, KEY_2, KEY_5})) {
        _press(scene, key);
    }
    Int index = _heal_line_index(screen);
    assert_true(index >= 0, "keine Mengenzeile"_s);
    if (index >= 0) {
        assert_eq(screen->_message_lines[index], "-WIEVIEL? 025"_s);
        assert_eq(_label(screen)->line_color_splits_second[index], -1, "fertige Zeile: kein Blau"_s);
    }
    assert_eq(state->character->vitality, 75);
    scene->queue_free();
}

static const ClassBinder<TestHealAmountLine> binder_TestHealAmountLine(
    "TestHealAmountLine", "res://tests/test_heal_amount_line.gd", [](ClassInfo& c) {
        c.test(
            "test_the_third_digit_is_printed_before_the_dialogue_closes",
            &TestHealAmountLine::test_the_third_digit_is_printed_before_the_dialogue_closes);
        c.test("test_escape_does_not_leave_the_amount_prompt", &TestHealAmountLine::test_escape_does_not_leave_the_amount_prompt);
        c.test(
            "test_escape_still_answers_the_letter_prompt_with_keiner",
            &TestHealAmountLine::test_escape_still_answers_the_letter_prompt_with_keiner);
        c.test("test_the_world_map_shows_all_three_digits", &TestHealAmountLine::test_the_world_map_shows_all_three_digits);
        c.test("test_the_world_map_colours_the_amount_line", &TestHealAmountLine::test_the_world_map_colours_the_amount_line);
        c.test(
            "test_the_world_map_plays_the_heal_sound_only_after_the_third_digit",
            &TestHealAmountLine::test_the_world_map_plays_the_heal_sound_only_after_the_third_digit);
        c.test("test_the_amount_prompt_has_no_timeout", &TestHealAmountLine::test_the_amount_prompt_has_no_timeout);
        c.test("test_the_dungeon_shows_all_three_digits", &TestHealAmountLine::test_the_dungeon_shows_all_three_digits);
    });

}  // namespace ddd
