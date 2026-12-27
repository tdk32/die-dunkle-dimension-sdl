// Uebersetzt aus tests/test_screen_flash.gd
#include "tests/suite.h"

#include "game/audio/original_audio_controller.h"
#include "game/audio/original_sound_effect_catalog.h"
#include "game/audio/sid_effect_render_result.h"
#include "game/audio/sid_effect_renderer.h"
#include "game/audio/sound_effect_event_catalog.h"
#include "game/character/character_data.h"
#include "game/dungeon3d/dungeon_combat_state.h"
#include "game/dungeon3d/dungeon_monster_graphics.h"
#include "game/ui/c64_palette.h"
#include "game/ui/ingame_screen.h"

namespace ddd {

// Prueft den Bildschirmblitz: die zweite Haelfte des Klangereignisses.
//
// Im Original setzt dieselbe BASIC-Zeile SID UND Bildschirmfarbe -- es ist ein
// Ereignis, nicht zwei (siehe docs/original_sound_effect_synthesis.md
// Abschnitt 3). Der Port hat das bisher nur zur Haelfte umgesetzt: die
// Signale lagen seit Stufe A3 bereit, aber kein Bildschirm hoerte darauf.
//
// Geprueft wird deshalb beides -- dass die Farbe ankommt UND dass sie aus
// demselben Aufruf kommt wie der Ton.
class TestScreenFlash : public McpTestSuite {
    DDD_CLASS(TestScreenFlash, McpTestSuite)
public:
    inline static const String SPELL_SWEEP = "twna_l345"_s;  // Zauber GEWANDTHEIT, blitzt 200-mal
    inline static const String HIT_EFFECT = "twna_l590"_s;   // Kampftreffer, blitzt gar nicht
    // --- Die Farbe haengt am Aufrufer (Abweichung Nr. 148) ---
    //
    //     twnd 1033 GOSUB9000:POKE49245,0:Z=5            ENTGIFTEN
    //     twnd 1039 GOSUB9000:...:Z=18:GOTO1034          REGENERIEREN
    //     twnc 1211 POKE49233,...:Z=19:GOTO1034          Koenigsaufstieg
    //     twnd 1034 ...:K=5
    //     twnd 1035 FORI=5TO255STEP5:...:K=Z-K:POKE53281,K:POKE53280,K:NEXT
    //
    // Eine Klangzeile, drei Farbenpaare. `Z` steht in der aufrufenden Zeile, der
    // Katalog kann es also nicht kennen -- es geht als Vorbelegung an den
    // Renderer. Bis zum 2026-08-23 blieb der Blitz in den Staedten ganz aus.

    inline static const String HEALER_SWEEP = "twnd_l1035"_s;  // die Blitzschleife der Behandlung
    // Farbenpaar je `Z`, aus `K=Z-K` mit Startwert `K=5` gerechnet.
    static const Dictionary& FLASH_PAIRS();

    String suite_name() override;
    Ref<IngameScreen> _screen();
    Ref<ColorRect> _background(Ref<IngameScreen> screen);
    void test_palette_matches_the_combat_tile_profile();
    void test_palette_clamps_out_of_range_values();
    void test_background_poke_changes_the_background();
    void test_border_poke_is_remembered_but_never_painted();
    void test_a_flash_lights_every_black_area();
    void test_reset_returns_to_black();
    void test_one_call_drives_sound_and_flash();
    void test_every_screen_follows_the_shared_sound();
    void test_a_new_sound_ends_the_running_flash();
    void test_effect_without_flashes_leaves_the_screen_alone();
    void test_every_dungeon_step_has_a_mapped_sound();
    void test_flash_list_matches_the_steps_that_flash();
    void test_a_new_action_replaces_the_previous_steps();
    Ref<DungeonCombatState> _dungeon_combat(Int seed_value);
    Array _render_healer_flash(Dictionary variables);
    void test_the_healer_flash_pair_follows_the_calling_line();
    void test_without_the_calling_variable_the_pair_is_not_the_same();
    void test_the_loop_flashes_once_per_iteration_and_register();
};

String TestScreenFlash::suite_name() {
    return "screen_flash"_s;
}

Ref<IngameScreen> TestScreenFlash::_screen() {
    Ref<PackedScene> packed = cast<PackedScene>(load("res://scenes/ui/ingame_screen.tscn"_s));
    assert_true(packed != nullptr, "ingame_screen.tscn konnte nicht geladen werden"_s);
    Ref<IngameScreen> screen = cast<IngameScreen>(packed->instantiate());
    cast<SceneTree>(Engine::get_main_loop())->root->add_child(screen);
    // NOTIFICATION_READY von Hand: `add_child()` stellt sie nicht selbst zu.
    // Godot tut das im naechsten Frame, und der headless-Ersatzlaeufer
    // arbeitet alle Suiten in `_initialize()` ab, ohne einen einzigen
    // Frame -- jedes `@onready`-Feld der Szene bliebe null (2026-09-07
    // gemessen). Im EDITOR stellt `add_child()` READY dagegen SOFORT zu --
    // dort liefe `_ready()` sonst ein zweites Mal (am 2026-09-07 gemessen:
    // `is_node_ready()` ist direkt hinter `add_child()` schon wahr). Daher
    // die Abfrage davor.
    if (!screen->is_node_ready()) {
        screen->propagate_notification(Node::NOTIFICATION_READY);
    }
    return screen;
}

Ref<ColorRect> TestScreenFlash::_background(Ref<IngameScreen> screen) {
    return cast<ColorRect>(screen->get_node_or_null("Background"_s));
}

// --- Die Palette -------------------------------------------------------------

// Die Werte stammen aus dem dschwen-Profil, demselben, das das
// Kampf-Tilemanifest benutzt. Waere hier eine andere Tabelle hinterlegt,
// saehe der Blitz neben den Grafiken falsch aus, hinter denen er erscheint.
void TestScreenFlash::test_palette_matches_the_combat_tile_profile() {
    assert_eq(C64Palette::COLORS().size(), 16);
    assert_eq(C64Palette::COLORS()[0], Color8(0, 0, 0));
    assert_eq(C64Palette::COLORS()[1], Color8(255, 255, 255));
    for (Int index = 0; index < 16; ++index) {
        assert_eq(
            C64Palette::COLORS()[index], DungeonMonsterGraphics::C64_PALETTE()[index],
            "Index %d weicht vom Kampf-/Dungeonprofil ab"_s % index);
    }
}

// Das Original maskiert den Farbwert auf vier Bit; ein Ausreisser darf hier
// deshalb nicht als Fehler durchschlagen.
void TestScreenFlash::test_palette_clamps_out_of_range_values() {
    assert_eq(C64Palette::color(-1), C64Palette::COLORS()[0]);
    assert_eq(C64Palette::color(16), C64Palette::COLORS()[0]);
    assert_eq(C64Palette::color(3), C64Palette::COLORS()[3]);
}

// --- Der Bildschirm ----------------------------------------------------------

void TestScreenFlash::test_background_poke_changes_the_background() {
    Ref<IngameScreen> screen = _screen();
    screen->apply_screen_flash(C64Palette::BACKGROUND_REGISTER, 3);
    assert_eq(screen->last_background_color_index, 3);
    assert_eq(_background(screen)->color, C64Palette::COLORS()[3]);
    screen->queue_free();
}

// Der C64-Rahmen liegt AUSSERHALB der 320x200, die der Port rendert -- es gibt
// dafuer keine Flaeche, und seit dem 2026-08-28 wird auch keine gebaut
// (Auftraggeberentscheidung, Abweichung Nr. 223; Begruendung in
// `IngameScreen.apply_screen_flash()`).
//
// Der Test bleibt trotzdem, und zwar nicht als Platzhalter: er haelt fest,
// dass ein Rahmenpoke **den Hintergrund nicht mitfaerbt**. Ohne ihn koennte
// ein spaeterer Umbau von `apply_screen_flash()` beide Register auf dasselbe
// Rechteck legen -- und die vier reinen Hintergrundblitze
// (`twna` 309/319/325/341) waeren dann falsch bunt.
void TestScreenFlash::test_border_poke_is_remembered_but_never_painted() {
    Ref<IngameScreen> screen = _screen();
    Color before = _background(screen)->color;
    screen->apply_screen_flash(C64Palette::BORDER_REGISTER, 7);
    assert_eq(screen->last_border_color_index, 7);
    assert_eq(_background(screen)->color, before, "der Rahmenpoke darf den Hintergrund nicht mitfaerben"_s);
    screen->queue_free();
}

// Nr. 509: Schwarz ist auf dem C64 die Bildschirmfarbe. Beim Blitz leuchten
// deshalb auch die schwarzen Flaechen der Karte und der Figuren mit -- das
// macht eine Schicht UEBER allem, die nur waehrend des Blitzes steht.
void TestScreenFlash::test_a_flash_lights_every_black_area() {
    Ref<IngameScreen> screen = _screen();
    Ref<ColorRect> paper = cast<ColorRect>(screen->get_node_or_null("PaperFlash"_s));
    assert_true(paper != nullptr, "die Schicht fuer die schwarzen Flaechen fehlt"_s);
    if (paper != nullptr) {
        assert_false(paper->visible, "ohne Blitz darf die Schicht nicht stehen"_s);
        screen->apply_screen_flash(C64Palette::BACKGROUND_REGISTER, 2);
        assert_true(paper->visible, "der Blitz laesst die schwarzen Flaechen dunkel"_s);
        assert_eq(cast<ShaderMaterial>(paper->material)->get_shader_parameter("paper"_s), C64Palette::COLORS()[2]);
        assert_eq(paper->get_size(), Vector2(320.0, 200.0), "die Schicht deckt nicht den ganzen Schirm"_s);
        screen->reset_screen_flash();
        assert_false(paper->visible, "nach dem Blitz bleibt die Schicht stehen"_s);
    }
    screen->free();
}

void TestScreenFlash::test_reset_returns_to_black() {
    Ref<IngameScreen> screen = _screen();
    screen->apply_screen_flash(C64Palette::BACKGROUND_REGISTER, 10);
    screen->reset_screen_flash();
    assert_eq(screen->last_background_color_index, 0);
    assert_eq(_background(screen)->color, Color::BLACK);
    screen->queue_free();
}

// --- Ton und Blitz aus einem Aufruf ------------------------------------------

// Der Kern der Sache: ein einziger play_event()-Aufruf muss beides ausloesen.
void TestScreenFlash::test_one_call_drives_sound_and_flash() {
    Ref<OriginalAudioController> controller = make<OriginalAudioController>();
    cast<SceneTree>(Engine::get_main_loop())->root->add_child(controller);
    // NOTIFICATION_READY von Hand: `add_child()` stellt sie nicht selbst zu.
    // Godot tut das im naechsten Frame, und der headless-Ersatzlaeufer
    // arbeitet alle Suiten in `_initialize()` ab, ohne einen einzigen
    // Frame -- jedes `@onready`-Feld der Szene bliebe null (2026-09-07
    // gemessen). Im EDITOR stellt `add_child()` READY dagegen SOFORT zu --
    // dort liefe `_ready()` sonst ein zweites Mal (am 2026-09-07 gemessen:
    // `is_node_ready()` ist direkt hinter `add_child()` schon wahr). Daher
    // die Abfrage davor.
    if (!controller->is_node_ready()) {
        controller->propagate_notification(Node::NOTIFICATION_READY);
    }
    Ref<IngameScreen> screen = _screen();
    controller->screen_flash_changed.connect(method(screen, &IngameScreen::apply_screen_flash, "apply_screen_flash"_s));
    assert_true(controller->play_original_effect(SPELL_SWEEP));
    // twna Z. 345 blitzt erst IM Schleifenrumpf, hinter dem ersten
    // Frequenzschritt -- bei 0 s steht der Hintergrund noch auf Schwarz.
    assert_eq(screen->last_background_color_index, 0);
    controller->_process(1.0 / 60.0);
    assert_eq(screen->last_background_color_index, 3, "POKE53281,3 aus dem Rumpf"_s);
    screen->queue_free();
    controller->queue_free();
}

// Nr. 512: der Bildschirm verbindet sich selbst mit dem gemeinsamen Klang,
// also blitzt jeder Ort -- auch die Weltkarte bei GIFT NEUTRAL (Z. 309).
void TestScreenFlash::test_every_screen_follows_the_shared_sound() {
    Ref<OriginalAudioController> audio = OriginalAudioController::find_shared();
    assert_true(audio != nullptr, "Autoload OriginalAudio fehlt"_s);
    Ref<IngameScreen> screen = _screen();
    audio->screen_flash_changed.emit(C64Palette::BACKGROUND_REGISTER, 13);
    assert_eq(screen->get_background_color(), C64Palette::COLORS()[13]);
    audio->screen_flash_finished.emit();
    assert_eq(screen->get_background_color(), Color::BLACK);
    cast<SceneTree>(Engine::get_main_loop())->root->remove_child(screen);
    assert_false(
        audio->screen_flash_changed.is_connected(method(screen, &IngameScreen::apply_screen_flash, "apply_screen_flash"_s)),
        "ein verlassener Bildschirm darf nicht verbunden bleiben"_s);
    screen->free();
}

// Nr. 510: ein Klang ohne Farbe schneidet einen blitzenden ab. Dann endet
// auch der Blitz -- im Dungeon blieb der Schirm nach SCHUTZSCHILD rot stehen.
void TestScreenFlash::test_a_new_sound_ends_the_running_flash() {
    Ref<OriginalAudioController> controller = make<OriginalAudioController>();
    cast<SceneTree>(Engine::get_main_loop())->root->add_child(controller);
    if (!controller->is_node_ready()) {
        controller->propagate_notification(Node::NOTIFICATION_READY);
    }
    Ref<IngameScreen> screen = _screen();
    controller->screen_flash_changed.connect(method(screen, &IngameScreen::apply_screen_flash, "apply_screen_flash"_s));
    controller->screen_flash_finished.connect(method(screen, &IngameScreen::reset_screen_flash, "reset_screen_flash"_s));
    assert_true(controller->play_original_effect(SPELL_SWEEP));
    controller->_process(1.0 / 60.0);
    assert_eq(screen->last_background_color_index, 3);
    assert_true(controller->play_original_effect(HIT_EFFECT));
    assert_eq(screen->last_background_color_index, 0, "der Blitz des abgeschnittenen Klangs bleibt stehen"_s);
    screen->queue_free();
    controller->queue_free();
}

// Ein Effekt ohne Farbpokes darf den Bildschirm nicht anfassen.
void TestScreenFlash::test_effect_without_flashes_leaves_the_screen_alone() {
    Ref<OriginalAudioController> controller = make<OriginalAudioController>();
    cast<SceneTree>(Engine::get_main_loop())->root->add_child(controller);
    // NOTIFICATION_READY von Hand: `add_child()` stellt sie nicht selbst zu.
    // Godot tut das im naechsten Frame, und der headless-Ersatzlaeufer
    // arbeitet alle Suiten in `_initialize()` ab, ohne einen einzigen
    // Frame -- jedes `@onready`-Feld der Szene bliebe null (2026-09-07
    // gemessen). Im EDITOR stellt `add_child()` READY dagegen SOFORT zu --
    // dort liefe `_ready()` sonst ein zweites Mal (am 2026-09-07 gemessen:
    // `is_node_ready()` ist direkt hinter `add_child()` schon wahr). Daher
    // die Abfrage davor.
    if (!controller->is_node_ready()) {
        controller->propagate_notification(Node::NOTIFICATION_READY);
    }
    Ref<IngameScreen> screen = _screen();
    screen->apply_screen_flash(C64Palette::BACKGROUND_REGISTER, 5);
    controller->screen_flash_changed.connect(method(screen, &IngameScreen::apply_screen_flash, "apply_screen_flash"_s));
    assert_true(controller->play_original_effect(HIT_EFFECT));
    controller->_process(1.0 / 60.0);
    assert_eq(screen->last_background_color_index, 5, "twna Z. 590 setzt keine Farbe"_s);
    screen->queue_free();
    controller->queue_free();
}

// --- Dungeonkampf: Blitz und Klang gehoeren zusammen -------------------------

// Im Original haben nur DREI der sechs Kampfausgaenge eine Farbe:
//
//   1512  PRINT"VERFEHLT!";:GOSUB30050         Klang, kein Blitz
//   1540  GOSUB30052:PRINT"HAT PARIERT."       Klang, kein Blitz
//   1520  ...:POKE53281,6:GOSUB30054           beides
//   1600  PRINT"IST ";:POKE53281,5:GOSUB30054  beides
//   2330  GOSUB30052:...PRINT"DU PARIERST."    Klang, kein Blitz
//   2340  POKE53281,2:GOSUB30054               beides
//
// Zwei parallele Listen waeren deshalb falsch -- wer sie nach Position paart,
// haengt den falschen Klang an den falschen Blitz. Der Zustand fuehrt eine
// Liste von Schritten mit optionalem Blitz.
void TestScreenFlash::test_every_dungeon_step_has_a_mapped_sound() {
    Ref<SoundEffectEventCatalog> catalog = make<SoundEffectEventCatalog>();
    assert_true(catalog->load_from_file());
    Int checked = 0;
    for (Int seed_value = 0; seed_value < 200; ++seed_value) {
        Ref<DungeonCombatState> state = _dungeon_combat(seed_value);
        if (state == nullptr) {
            continue;
        }
        state->monster_vitality_max = 100;
        state->monster_vitality = 100;
        state->attack();
        for (Dictionary entry : state->last_combat_steps) {
            Dictionary step = entry;
            String event_id = to_string(step.get("sound_event_id"_s, ""_s));
            assert_true(catalog->has_event(event_id), "Klangereignis '%s' fehlt in der Zuordnung"_s % event_id);
            checked += 1;
        }
    }
    assert_gt(checked, 0, "in 200 Seeds muss ein Kampfschritt auftreten"_s);
}

// Nicht jeder Schritt blitzt -- und die Blitzliste muss genau die Schritte
// enthalten, die es tun.
void TestScreenFlash::test_flash_list_matches_the_steps_that_flash() {
    for (Int seed_value = 0; seed_value < 200; ++seed_value) {
        Ref<DungeonCombatState> state = _dungeon_combat(seed_value);
        if (state == nullptr) {
            continue;
        }
        state->monster_vitality_max = 100;
        state->monster_vitality = 100;
        state->attack();
        TypedArray<Int> expected;
        for (Dictionary entry : state->last_combat_steps) {
            Int flash = to_int(entry.get("flash_color_index"_s, -1));
            if (flash >= 0) {
                expected.append(flash);
            }
        }
        assert_eq(
            state->last_flash_color_indices, expected, "Blitzliste und Schrittliste sind auseinandergelaufen (Seed %d)"_s % seed_value);
    }
}

// Eine neue Aktion darf die Schritte der vorigen nicht mitschleppen -- sonst
// spielt der naechste Zug einen alten Treffer nach.
void TestScreenFlash::test_a_new_action_replaces_the_previous_steps() {
    Ref<DungeonCombatState> state = _dungeon_combat(1);
    if (state == nullptr) {
        return;
    }
    state->monster_vitality_max = 100;
    state->monster_vitality = 100;
    state->attack();
    TypedArray<Dictionary> first = state->last_combat_steps.duplicate(true);
    state->attack();
    assert_true(state->last_combat_steps != first || first.is_empty(), "die Schritte muessen je Aktion neu entstehen, nicht anwachsen"_s);
    assert_true(
        state->last_combat_steps.size() <= 4,
        "eine einzelne Aktion erzeugt hoechstens wenige Schritte, hier %d"_s % state->last_combat_steps.size());
}

Ref<DungeonCombatState> TestScreenFlash::_dungeon_combat(Int seed_value) {
    Ref<CharacterData> character = make<CharacterData>();
    character->vitality = 200;
    character->vitality_max = 200;
    character->attack = 15;
    character->defense = 10;
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(seed_value);
    Ref<DungeonCombatState> state = make<DungeonCombatState>();
    if (!state->initialize(0, character, 1, rng)) {
        return nullptr;
    }
    return state;
}

const Dictionary& TestScreenFlash::FLASH_PAIRS() {
    static const Dictionary value = dict(
        {{5, array_of<Int>({
                 0, 5  // ENTGIFTEN: schwarz/gruen
             })},
         {18, array_of<Int>({
                  13, 5  // REGENERIEREN: hellgruen/gruen
              })},
         {19, array_of<Int>({
                  14, 5  // Koenigsaufstieg: hellblau/gruen
              })}});
    return value;
}

Array TestScreenFlash::_render_healer_flash(Dictionary variables) {
    Ref<OriginalSoundEffectCatalog> catalog = make<OriginalSoundEffectCatalog>();
    catalog->load_from_file();
    Dictionary effect = catalog->get_effect(HEALER_SWEEP);
    assert_true(true && !effect.is_empty(), "Klangstelle %s fehlt"_s % HEALER_SWEEP);
    if (false || effect.is_empty()) {
        return Array();
    }
    Ref<SidEffectRenderer> renderer = make<SidEffectRenderer>();
    Ref<SidEffectRenderResult> rendered = renderer->render(effect, variables);
    Array colours;
    for (Dictionary step : rendered->flash_steps) {
        colours.append(to_int(step.get("color_index"_s, -1)));
    }
    return colours;
}

void TestScreenFlash::test_the_healer_flash_pair_follows_the_calling_line() {
    for (Int z : each<Int>(FLASH_PAIRS().keys())) {
        Array colours = _render_healer_flash(dict({{"K"_s, 5}, {"Z"_s, z}}));
        assert_false(colours.is_empty(), "Z=%d erzeugt gar keine Blitze"_s % z);
        Array seen;
        for (Variant colour : colours) {
            if (!seen.has(colour)) {
                seen.append(colour);
            }
        }
        seen.sort();
        Array expected = FLASH_PAIRS()[z].to<TypedArray<Int>>().duplicate();
        expected.sort();
        assert_eq(seen, expected, "Z=%d muss zwischen genau diesen zwei Farben pendeln"_s % z);
    }
}

// Bewegliches Pruefmass: OHNE die Vorbelegung kommt kein brauchbares Paar
// heraus -- sonst waere der Test oben auch dann gruen, wenn der Renderer die
// Variablen ignorierte und immer dasselbe lieferte.
void TestScreenFlash::test_without_the_calling_variable_the_pair_is_not_the_same() {
    Array with_five = _render_healer_flash(dict({{"K"_s, 5}, {"Z"_s, 5}}));
    Array with_eighteen = _render_healer_flash(dict({{"K"_s, 5}, {"Z"_s, 18}}));
    assert_ne(with_five, with_eighteen, "Z=5 und Z=18 muessen verschiedene Blitzfolgen ergeben"_s);
}

// Und die Schleife blitzt so oft, wie sie laeuft: `FORI=5TO255STEP5` sind
// 51 Durchlaeufe, in jedem zwei Register (53281 und 53280).
void TestScreenFlash::test_the_loop_flashes_once_per_iteration_and_register() {
    Array colours = _render_healer_flash(dict({{"K"_s, 5}, {"Z"_s, 5}}));
    assert_eq(colours.size(), Int(51) * 2, "51 Durchlaeufe, Hintergrund und Rahmen"_s);
}

static const ClassBinder<TestScreenFlash> binder_TestScreenFlash("TestScreenFlash", "res://tests/test_screen_flash.gd", [](ClassInfo& c) {
    c.test("test_palette_matches_the_combat_tile_profile", &TestScreenFlash::test_palette_matches_the_combat_tile_profile);
    c.test("test_palette_clamps_out_of_range_values", &TestScreenFlash::test_palette_clamps_out_of_range_values);
    c.test("test_background_poke_changes_the_background", &TestScreenFlash::test_background_poke_changes_the_background);
    c.test("test_border_poke_is_remembered_but_never_painted", &TestScreenFlash::test_border_poke_is_remembered_but_never_painted);
    c.test("test_a_flash_lights_every_black_area", &TestScreenFlash::test_a_flash_lights_every_black_area);
    c.test("test_reset_returns_to_black", &TestScreenFlash::test_reset_returns_to_black);
    c.test("test_one_call_drives_sound_and_flash", &TestScreenFlash::test_one_call_drives_sound_and_flash);
    c.test("test_every_screen_follows_the_shared_sound", &TestScreenFlash::test_every_screen_follows_the_shared_sound);
    c.test("test_a_new_sound_ends_the_running_flash", &TestScreenFlash::test_a_new_sound_ends_the_running_flash);
    c.test("test_effect_without_flashes_leaves_the_screen_alone", &TestScreenFlash::test_effect_without_flashes_leaves_the_screen_alone);
    c.test("test_every_dungeon_step_has_a_mapped_sound", &TestScreenFlash::test_every_dungeon_step_has_a_mapped_sound);
    c.test("test_flash_list_matches_the_steps_that_flash", &TestScreenFlash::test_flash_list_matches_the_steps_that_flash);
    c.test("test_a_new_action_replaces_the_previous_steps", &TestScreenFlash::test_a_new_action_replaces_the_previous_steps);
    c.test("test_the_healer_flash_pair_follows_the_calling_line", &TestScreenFlash::test_the_healer_flash_pair_follows_the_calling_line);
    c.test(
        "test_without_the_calling_variable_the_pair_is_not_the_same",
        &TestScreenFlash::test_without_the_calling_variable_the_pair_is_not_the_same);
    c.test(
        "test_the_loop_flashes_once_per_iteration_and_register", &TestScreenFlash::test_the_loop_flashes_once_per_iteration_and_register);
});

}  // namespace ddd
