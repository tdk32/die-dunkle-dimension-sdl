// Uebersetzt aus tests/test_word_completion_reaches_the_dialogue.gd
#include "tests/suite.h"

#include "game/core/game_state.h"
#include "game/dialogue/location_dialogue_renderer.h"
#include "game/dialogue/location_dialogue_step.h"
#include "game/ui/ingame_screen.h"

namespace ddd {

// Abweichung Nr. 299 -- **die Wortergänzung kam im echten Stadtgespräch
// nie als Wortergänzung an.**
//
// Nr. 294 (beide Teile) baut zwei Wirkungen hinter eine Vierzeicheneingabe:
// die Ergänzung erscheint mit 30 ms je Zeichen (`ERSEHEN.` in 0,24 s), und
// dahinter hält das Fenster 0,1 s an (Nr. 349, vorher 0,4), bevor die Antwort folgt. Den
// Unterschied zwischen einer **Wortergänzung** und einem **Tastenecho**
// kennt allein `LocationDialogueRenderer`, und zwar an einem einzigen
// Merkmal: `_previous_pause == Pause.KEYWORD`.
//
// **Am Gerät gemessen (2026-09-12, Damraskan, Wache, `WIED`):** die
// Ergänzung stand nach vier Millisekunden da, die Pause fehlte. Die
// Aufbauwarteschlange trug 74 gewöhnliche Zeichen und **keinen einzigen**
// `REVEAL_STEP_COMPLETION_CHARACTER`.
//
// Die Ursache liegt nicht im Renderer, sondern im Weg dorthin: **jeder
// Controller ruft `render()` bei JEDEM Buchstaben** der Eingabe
// (`_handle_npc_keyword_conversation_input()` -> `handle_letter()`), und
// für die ersten drei Buchstaben liefert das Gespräch eine **leere**
// Schrittfolge. `render()` schrieb trotzdem ihr Ergebnis (`Pause.NONE`) in
// `_previous_pause` -- der Wartezustand war also schon beim ersten
// Buchstaben vergessen, und `follows_keyword_input` konnte beim vierten
// nicht mehr wahr werden.
//
// **Warum die bestehenden Prüfmaße das nicht sahen:**
// `test_word_completion_pause.gd` und `test_word_completion_is_revealed.gd`
// stellen den Zustand „wartet auf ein Schlüsselwort" selbst her (ein
// PROMPT-Schritt direkt in den Renderer) und reihen die Ergänzung sofort
// danach ein. Die drei leeren `render()`-Aufrufe der echten Tastenfolge
// kamen darin nie vor. Diese Suite fährt deshalb den **ganzen Weg**: eine
// echte Stadtszene, `K` + Richtung, und dann Buchstabe für Buchstabe.
//
// Geladen wird mit `CACHE_MODE_IGNORE_DEEP` -- der Editor hält das Skript
// einer einmal instanzierten Szene sonst über die ganze Sitzung fest
// (siehe Kopf von test_city_unknown_key.gd).
class TestWordCompletionReachesTheDialogue : public McpTestSuite {
    DDD_CLASS(TestWordCompletionReachesTheDialogue, McpTestSuite)
public:
    // `WIED` -> `ERSEHEN.` ist die längste Ergänzung des generischen
    // Schlüsselwortsatzes und in jedem der sieben Stadttreiber belegt
    // (`twnh` Z. 880ff, Abschiedspfad).
    inline static const String KEYWORD = "WIED"_s;
    inline static const String COMPLETION = "ERSEHEN."_s;

    TypedArray<Ref<Node>> _created;

    String suite_name() override;
    void teardown() override;
    Ref<SceneTree> _scene_tree();
    Ref<GameStateData> _game_state();
    Ref<Node> _load_city();
    void _press(Ref<Node> scene, Int keycode, Int unicode = 0);
    Vector2i _place_player_next_to_an_npc(Ref<Node> scene);
    Int _keycode_for_letter(String letter);
    bool _talk_and_type_all_but_the_last(Ref<Node> scene, double abort_chance = 0.0);
    Dictionary _reveal_step_counts(Ref<IngameScreen> screen);
    void test_the_fourth_letter_queues_the_completion_as_a_completion();
    void test_a_hit_of_the_random_abort_swallows_the_completion();
    void test_the_keyword_wait_state_survives_every_letter();
    void test_an_empty_render_call_changes_nothing();
};

String TestWordCompletionReachesTheDialogue::suite_name() {
    return "word_completion_reaches_the_dialogue"_s;
}

void TestWordCompletionReachesTheDialogue::teardown() {
    for (Ref<Node> node : _created) {
        if (is_instance_valid(node)) {
            node->queue_free();
        }
    }
    _created.clear();
}

Ref<SceneTree> TestWordCompletionReachesTheDialogue::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<GameStateData> TestWordCompletionReachesTheDialogue::_game_state() {
    Ref<SceneTree> tree = _scene_tree();
    Ref<GameStateData> existing = cast<GameStateData>(tree->root->get_node_or_null("GameState"_s));
    if (existing != nullptr) {
        existing->reset_for_tests();
        existing->begin_new_game();
        return existing;
    }
    Ref<GameStateData> created = make<GameStateData>();
    created->name = "GameState"_s;
    tree->root->add_child(created);
    _created.append(created);
    created->begin_new_game();
    return created;
}

Ref<Node> TestWordCompletionReachesTheDialogue::_load_city() {
    Ref<PackedScene> packed =
        cast<PackedScene>(ResourceLoader::load("res://scenes/cities/damraskan.tscn"_s, ""_s, ResourceLoader::CACHE_MODE_IGNORE_DEEP));
    assert_true(packed != nullptr, "damraskan.tscn konnte nicht geladen werden"_s);
    if (packed == nullptr) {
        return nullptr;
    }
    Ref<Node> scene = packed->instantiate();
    _scene_tree()->root->add_child(scene);
    if (!scene->is_node_ready()) {
        scene->propagate_notification(Node::NOTIFICATION_READY);
    }
    _created.append(scene);
    return scene;
}

void TestWordCompletionReachesTheDialogue::_press(Ref<Node> scene, Int keycode, Int unicode) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->keycode = keycode;
    event->physical_keycode = keycode;
    if (unicode > 0) {
        event->unicode = unicode;
    }
    event->pressed = true;
    event->echo = false;
    scene->_unhandled_input(event);
}

// Dieselbe Suche wie in test_location_greeting_blank_line.gd: die
// Kartenklasse beantwortet `get_npc_at()`, damit findet sich ein
// ansprechbarer NPC ohne festgeschriebene Koordinaten.
Vector2i TestWordCompletionReachesTheDialogue::_place_player_next_to_an_npc(Ref<Node> scene) {
    Variant map_data = invoke(scene, "get_map_data"_s);
    if (map_data == nullptr) {
        return Vector2i::ZERO;
    }
    for (Int y = 1; y < 60; ++y) {
        for (Int x = 0; x < 60; ++x) {
            Vector2i position = Vector2i(x, y);
            Dictionary npc = invoke(map_data, "get_npc_at"_s, position).to<Dictionary>();
            if (npc.is_empty()) {
                continue;
            }
            if (!truthy(npc.get("interaction_supported"_s, true))) {
                continue;
            }
            // Der Spieler steht südlich und spricht nach Norden.
            set_prop(invoke(scene, "get_player"_s), "map_position"_s, position - Vector2i::UP);
            return Vector2i::UP;
        }
    }
    return Vector2i::ZERO;
}

Int TestWordCompletionReachesTheDialogue::_keycode_for_letter(String letter) {
    return KEY_A + (letter.unicode_at(0) - "A"_s.unicode_at(0));
}

// Eröffnet das Gespräch und tippt das Schlüsselwort bis auf den LETZTEN
// Buchstaben -- der wird in den Tests einzeln gedrückt, weil erst er die
// Ergänzung einreiht.
//
// Der Zufallsabbruch von Z. 400 (`IFRND(TI)<.05`, CityKeywordAbort) wird
// hier abgeschaltet: er wuerfelt genau beim vierten Buchstaben und
// verschluckt bei einem Treffer die Ergaenzung. Bis 2026-12-24 lief er
// mit -- das war der "flatternde" Test, rot in rund jedem zwanzigsten Lauf
// ("Gezaehlt: { 1: 67, 0: 11 }", siehe den Gegentest unten).
bool TestWordCompletionReachesTheDialogue::_talk_and_type_all_but_the_last(Ref<Node> scene, double abort_chance) {
    set_prop(invoke(scene, "get_keyword_abort"_s), "chance"_s, abort_chance);
    Vector2i direction = _place_player_next_to_an_npc(scene);
    if (direction == Vector2i::ZERO) {
        return false;
    }
    _press(scene, KEY_K);
    _press(scene, KEY_UP);
    for (Int i = 0, i_end = KEYWORD.length() - 1; i < i_end; ++i) {
        _press(scene, _keycode_for_letter(KEYWORD[i]), KEYWORD.unicode_at(i));
    }
    return true;
}

Dictionary TestWordCompletionReachesTheDialogue::_reveal_step_counts(Ref<IngameScreen> screen) {
    Dictionary counts;
    for (Int i = 0, i_end = screen->_reveal_steps.size(); i < i_end; ++i) {
        Int kind = screen->_reveal_steps[i];
        counts.set(kind, to_int(counts.get(kind, 0)) + 1);
    }
    return counts;
}

// Der Kern: nach dem vierten Buchstaben müssen in der Warteschlange genau
// so viele Ergänzungszeichen stehen, wie die Ergänzung lang ist -- und die
// Pause dahinter.
void TestWordCompletionReachesTheDialogue::test_the_fourth_letter_queues_the_completion_as_a_completion() {
    _game_state();
    Ref<Node> scene = _load_city();
    if (scene == nullptr) {
        return;
    }
    assert_true(_talk_and_type_all_but_the_last(scene), "kein ansprechbarer NPC in Damraskan"_s);
    Ref<IngameScreen> screen = cast<IngameScreen>(invoke(scene, "get_ingame_screen"_s));
    Dictionary npc =
        invoke(invoke(scene, "get_map_data"_s), "get_npc_at"_s, prop(invoke(scene, "get_player"_s), "map_position"_s) + Vector2i::UP)
            .to<Dictionary>();
    String diagnosis = "npc=%s modus=%d pause=%d zeilen=%s"_s
                       % array(
                           {to_string(npc.get("npc_id"_s, "?"_s)), invoke(scene, "get_input_mode"_s),
                            to_int(prop(prop(scene, "_step_renderer"_s), "_previous_pause"_s)), str(screen->_message_lines.slice(-6))});
    _press(scene, _keycode_for_letter(KEYWORD[3]), KEYWORD.unicode_at(3));
    Dictionary counts = _reveal_step_counts(screen);
    assert_eq(
        to_int(counts.get(IngameScreen::REVEAL_STEP_COMPLETION_CHARACTER, 0)), COMPLETION.length(),
        ("Nr. 299: die acht Zeichen von \"%s\" müssen als Ergänzungsschritte in der "_s
         + "Warteschlange stehen (30 ms je Zeichen), nicht als gewöhnliche Zeichen. "_s
         + "Gezählt: %s. Vor dem vierten Buchstaben: %s. Danach: %s"_s)
            % array({COMPLETION, str(counts), diagnosis, str(screen->_message_lines.slice(-6))}));
    assert_true(
        to_int(counts.get(IngameScreen::REVEAL_STEP_PAUSE, 0)) >= 1,
        "Nr. 294: hinter der Ergänzung steht eine Pause. Gezählt: %s"_s % str(counts));
    teardown();
}

// Der Gegentest zum Flattern: trifft der Wurf von Z. 400, kommt KEINE
// Ergaenzung und keine Pause -- genau das Bild der roten Laeufe. Damit ist
// belegt, dass der Zufallsabbruch die Ursache war und nicht ein Rest aus
// einer vorherigen Suite.
void TestWordCompletionReachesTheDialogue::test_a_hit_of_the_random_abort_swallows_the_completion() {
    _game_state();
    Ref<Node> scene = _load_city();
    if (scene == nullptr) {
        return;
    }
    assert_true(_talk_and_type_all_but_the_last(scene, 1.0), "kein ansprechbarer NPC in Damraskan"_s);
    Ref<IngameScreen> screen = cast<IngameScreen>(invoke(scene, "get_ingame_screen"_s));
    _press(scene, _keycode_for_letter(KEYWORD[3]), KEYWORD.unicode_at(3));
    Dictionary counts = _reveal_step_counts(screen);
    // Genau die Zaehlung der roten Laeufe aus der 92. Sitzung.
    assert_eq(str(counts), "{ 1: 67, 0: 11 }"_s, "Bild eines Treffers"_s);
    assert_eq(
        to_int(counts.get(IngameScreen::REVEAL_STEP_COMPLETION_CHARACTER, 0)), 0,
        "Z. 400: ein Treffer verwirft das Wort. Gezählt: %s"_s % str(counts));
    assert_eq(
        to_int(counts.get(IngameScreen::REVEAL_STEP_PAUSE, 0)), 0, "ohne Ergänzung auch keine Pause dahinter. Gezählt: %s"_s % str(counts));
    teardown();
}

// Der Beleg für die Ursache: der Wartezustand des Renderers darf die drei
// Buchstaben überleben. Ohne diesen Test bleibt der Fix oben eine
// Behauptung über die Warteschlange, ohne zu sagen, WARUM sie vorher falsch
// war -- und ein Umbau, der `_previous_pause` anderswo verliert, fiele
// wieder unbemerkt durch.
void TestWordCompletionReachesTheDialogue::test_the_keyword_wait_state_survives_every_letter() {
    _game_state();
    Ref<Node> scene = _load_city();
    if (scene == nullptr) {
        return;
    }
    Vector2i direction = _place_player_next_to_an_npc(scene);
    assert_ne(direction, Vector2i::ZERO, "kein ansprechbarer NPC in Damraskan"_s);
    _press(scene, KEY_K);
    _press(scene, KEY_UP);
    Int after_prompt = prop(prop(scene, "_step_renderer"_s), "_previous_pause"_s).to<Int>();
    assert_eq(after_prompt, LocationDialogueRenderer::Pause::KEYWORD, "\"DEIN BEGEHR?\" muss den Renderer auf Pause.KEYWORD stellen"_s);
    for (Int i = 0, i_end = KEYWORD.length() - 1; i < i_end; ++i) {
        _press(scene, _keycode_for_letter(KEYWORD[i]), KEYWORD.unicode_at(i));
        assert_eq(
            to_int(prop(prop(scene, "_step_renderer"_s), "_previous_pause"_s)), LocationDialogueRenderer::Pause::KEYWORD,
            ("Nr. 299: Buchstabe %d hat den Wartezustand gelöscht. `handle_letter()` "_s
             + "liefert hier eine LEERE Schrittfolge, und ein `render()` ohne Schritte "_s
             + "darf `_previous_pause` nicht überschreiben."_s)
                % array({i + 1}));
    }
    teardown();
}

// Ein leerer `render()`-Aufruf darf den Zustand auch dann nicht verlieren,
// wenn gar kein Gespräch läuft -- sonst verschiebt sich der Fix beim
// nächsten Umbau auf „nur im Schlüsselwortfall".
void TestWordCompletionReachesTheDialogue::test_an_empty_render_call_changes_nothing() {
    Ref<LocationDialogueRenderer> renderer = make<LocationDialogueRenderer>();
    Ref<PackedScene> packed = cast<PackedScene>(load("res://scenes/ui/ingame_screen.tscn"_s));
    Ref<IngameScreen> screen = cast<IngameScreen>(packed->instantiate());
    _scene_tree()->root->add_child(screen);
    if (!screen->is_node_ready()) {
        screen->propagate_notification(Node::NOTIFICATION_READY);
    }
    _created.append(screen);
    TypedArray<Ref<LocationDialogueStep>> prompt =
        array_of<Ref<LocationDialogueStep>>({LocationDialogueStep::make(LocationDialogueStep::Kind::PROMPT)});
    assert_eq(renderer->render(screen, prompt), LocationDialogueRenderer::Pause::KEYWORD);
    TypedArray<Ref<LocationDialogueStep>> empty;
    renderer->render(screen, empty);
    renderer->render(screen, empty);
    assert_eq(renderer->_previous_pause, LocationDialogueRenderer::Pause::KEYWORD, "zwei leere Aufrufe haben den Wartezustand gelöscht"_s);
    teardown();
}

static const ClassBinder<TestWordCompletionReachesTheDialogue> binder_TestWordCompletionReachesTheDialogue(
    "TestWordCompletionReachesTheDialogue", "res://tests/test_word_completion_reaches_the_dialogue.gd", [](ClassInfo& c) {
        c.test(
            "test_the_fourth_letter_queues_the_completion_as_a_completion",
            &TestWordCompletionReachesTheDialogue::test_the_fourth_letter_queues_the_completion_as_a_completion);
        c.test(
            "test_a_hit_of_the_random_abort_swallows_the_completion",
            &TestWordCompletionReachesTheDialogue::test_a_hit_of_the_random_abort_swallows_the_completion);
        c.test(
            "test_the_keyword_wait_state_survives_every_letter",
            &TestWordCompletionReachesTheDialogue::test_the_keyword_wait_state_survives_every_letter);
        c.test(
            "test_an_empty_render_call_changes_nothing", &TestWordCompletionReachesTheDialogue::test_an_empty_render_call_changes_nothing);
    });

}  // namespace ddd
