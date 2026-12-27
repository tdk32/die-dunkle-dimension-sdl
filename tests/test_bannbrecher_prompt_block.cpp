// Uebersetzt aus tests/test_bannbrecher_prompt_block.gd
#include "tests/suite.h"

#include "game/core/game_state.h"
#include "game/magic/non_combat_spell_conversation.h"
#include "game/magic/non_combat_spell_conversation_state.h"
#include "game/ui/ingame_screen.h"

namespace ddd {

// Abweichung Nr. 284 — der Bannbrecher-Block, Zeile für Zeile.
//
// `Z. 3000-3004` steht in **drei** Treibern zeichengleich (`twnq`, `twnk`,
// `twnl`, gegen die G64 geprüft 2026-09-08):
//
//   3000 PRINT"ZAUBERSPRUCH{13}":SYS5681:SYS5681:PRINT"{9F}DER EINZIGE{13}
//   3001 SYS5681:PRINT"ZAUBER, DER HIER{13}":SYS5681:PRINT"AUSGELÖST WERDEN{13}
//   3002 SYS5681:PRINT"KANN, IST DER{13}":SYS5681:PRINT"BANNBRECHER.{13}
//   3004 SYS5681:SYS5681:PRINT"{9E}MÖCHTEST DU{13}":SYS5681:PRINT"DAS?";:GOSUB970
//
// Daraus sechs Aussagen, und der Port erfüllte am 2026-09-08 **keine**:
//
// | | Original | Port vorher |
// |---|---|---|
// | „ZAUBERSPRUCH" | Cursorzeile (kein `SYS5681` davor) | eigene Zeile im Tempel |
// | vor „DER EINZIGE" | `SYS5681:SYS5681` → Leerzeile | fehlte |
// | Rumpf | `{9F}` cyan | weiss |
// | vor „MÖCHTEST DU" | `SYS5681:SYS5681` → Leerzeile | fehlte |
// | Frage | `{9E}` gelb | weiss |
// | hinter „DAS?" | `GOSUB970` → Inline-Cursor | eigene `▶`-Zeile |
//
// **Beide Orte werden geprüft**, weil sie bis zum Bau zwei getrennte
// Zeichenwege hatten — die Schädelfeste hatte seit Nr. 280 das Dreieck, der
// Tempel nicht. Seit dem Bau teilen sie sich
// `NonCombatSpellConversation.render_bannbrecher_prompt()`; dieses Maß hält
// fest, dass das so bleibt.
class TestBannbrecherPromptBlock : public McpTestSuite {
    DDD_CLASS(TestBannbrecherPromptBlock, McpTestSuite)
public:
    static const TypedArray<Dictionary>& LOCATIONS();

    TypedArray<Ref<Node>> _created;

    String suite_name() override;
    Ref<SceneTree> _scene_tree();
    Ref<GameStateData> _game_state();
    Ref<Node> _open_prompt(Dictionary entry);
    void teardown() override;
    Variant _screen(Ref<Node> scene);
    void test_the_block_carries_both_blank_lines_in_every_location();
    void test_the_block_carries_its_two_colours_in_every_location();
    void test_the_question_keeps_the_cursor_inline_in_every_location();
    void test_both_controllers_use_the_shared_renderer();
    void test_the_answer_keeps_the_question_line_in_every_location();
};

const TypedArray<Dictionary>& TestBannbrecherPromptBlock::LOCATIONS() {
    static const TypedArray<Dictionary> value = array_of<Dictionary>(
        {dict(
             {{"id"_s, "skull_keep"_s},
              {"scene"_s, "res://scenes/locations/skull_keep.tscn"_s},
              {"method"_s, "begin_bannbrecher_conversation"_s},
              {"source"_s, "twnq Z. 3000-3004"_s}}),
         dict(
             {{"id"_s, "white_circle_temple"_s},
              {"scene"_s, "res://scenes/magic_orders/white_circle_temple.tscn"_s},
              {"method"_s, "_start_bannbrecher_conversation"_s},
              {"source"_s, "twnk Z. 3000-3004"_s}}),
         dict(
             {{"id"_s, "black_circle_tower"_s},
              {"scene"_s, "res://scenes/magic_orders/black_circle_tower.tscn"_s},
              {"method"_s, "_start_bannbrecher_conversation"_s},
              {"source"_s, "twnl Z. 3000-3004"_s}})});
    return value;
}

String TestBannbrecherPromptBlock::suite_name() {
    return "bannbrecher_prompt_block"_s;
}

Ref<SceneTree> TestBannbrecherPromptBlock::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<GameStateData> TestBannbrecherPromptBlock::_game_state() {
    Ref<SceneTree> tree = _scene_tree();
    Ref<GameStateData> existing = cast<GameStateData>(tree->root->get_node_or_null("GameState"_s));
    if (existing != nullptr) {
        return existing;
    }
    Ref<GameStateData> created = make<GameStateData>();
    created->name = "GameState"_s;
    tree->root->add_child(created);
    _created.append(created);
    return created;
}

Ref<Node> TestBannbrecherPromptBlock::_open_prompt(Dictionary entry) {
    Ref<PackedScene> packed =
        cast<PackedScene>(ResourceLoader::load(to_string(entry["scene"_s]), ""_s, ResourceLoader::CACHE_MODE_IGNORE_DEEP));
    assert_true(packed != nullptr, "%s konnte nicht geladen werden"_s % entry["scene"_s]);
    if (packed == nullptr) {
        return nullptr;
    }
    Ref<Node> scene = packed->instantiate();
    _scene_tree()->root->add_child(scene);
    if (!scene->is_node_ready()) {
        scene->propagate_notification(Node::NOTIFICATION_READY);
    }
    _created.append(scene);
    scene->call(to_string(entry["method"_s]));
    return scene;
}

void TestBannbrecherPromptBlock::teardown() {
    for (Ref<Node> node : _created) {
        if (is_instance_valid(node)) {
            node->queue_free();
        }
    }
    _created.clear();
}

// Unter dem headless-Ersatzläufer baut die Szene kein Textfenster auf.
Variant TestBannbrecherPromptBlock::_screen(Ref<Node> scene) {
    if (scene == nullptr) {
        return Variant();
    }
    return invoke(scene, "get_ingame_screen"_s);
}

// Die zwei Leerzeilen aus den doppelten `SYS5681`, und der Kopf auf der
// Cursorzeile.
void TestBannbrecherPromptBlock::test_the_block_carries_both_blank_lines_in_every_location() {
    Ref<GameStateData> state = _game_state();
    for (Dictionary entry : LOCATIONS()) {
        state->reset_for_tests();
        state->begin_new_game();
        Ref<Node> scene = _open_prompt(entry);
        Variant screen = _screen(scene);
        if (screen == nullptr) {
            skip("ohne Textfenster ist nichts zu messen -- braucht den Editor"_s);
            return;
        }
        Array lines = prop(screen, "_message_lines"_s).to<Array>();
        Int head = -1;
        Int body = -1;
        Int question = -1;
        for (Int i = 0, i_end = lines.size(); i < i_end; ++i) {
            String text = to_string(lines[i]);
            if (text.ends_with("ZAUBERSPRUCH"_s)) {
                head = i;
            } else if (text == "DER EINZIGE"_s) {
                body = i;
            } else if (text == "MÖCHTEST DU"_s) {
                question = i;
            }
        }
        assert_true(
            head >= 0 && body >= 0 && question >= 0,
            "%s (%s): der Block fehlt: %s"_s % array({entry["id"_s].to<String>(), entry["source"_s].to<String>(), str(lines)}));
        if (head < 0 || body < 0 || question < 0) {
            continue;
        }
        assert_true(
            to_string(lines[head]).begins_with(IngameScreen::MOVEMENT_CURSOR),
            "%s: Z. 3000 hat kein SYS5681 davor -- ZAUBERSPRUCH gehoert auf die Cursorzeile: %s"_s
                % array({entry["id"_s].to<String>(), str(lines)}));
        assert_eq(
            body, head + 2,
            "%s (%s): zwischen ZAUBERSPRUCH und DER EINZIGE fehlt die Leerzeile (SYS5681:SYS5681): %s"_s
                % array({entry["id"_s].to<String>(), entry["source"_s].to<String>(), str(lines)}));
        assert_eq(
            to_string(lines[head + 1]), ""_s,
            "%s: die erste Leerzeile ist nicht leer: %s"_s % array({entry["id"_s].to<String>(), str(lines)}));
        assert_eq(
            question, body + 6,
            "%s (%s): zwischen BANNBRECHER. und MÖCHTEST DU fehlt die Leerzeile: %s"_s
                % array({entry["id"_s].to<String>(), entry["source"_s].to<String>(), str(lines)}));
        assert_eq(
            to_string(lines[question - 1]), ""_s,
            "%s: die zweite Leerzeile ist nicht leer: %s"_s % array({entry["id"_s].to<String>(), str(lines)}));
    }
}

// `{9F}` cyan für den Rumpf, `{9E}` gelb für die Frage — und der Kopf bleibt
// weiss, weil Z. 3000 vor „ZAUBERSPRUCH" kein Farbbyte trägt.
void TestBannbrecherPromptBlock::test_the_block_carries_its_two_colours_in_every_location() {
    Ref<GameStateData> state = _game_state();
    for (Dictionary entry : LOCATIONS()) {
        state->reset_for_tests();
        state->begin_new_game();
        Ref<Node> scene = _open_prompt(entry);
        Variant screen = _screen(scene);
        if (screen == nullptr) {
            skip("ohne Textfenster ist nichts zu messen -- braucht den Editor"_s);
            return;
        }
        Array lines = prop(screen, "_message_lines"_s).to<Array>();
        Array colors = prop(screen, "_message_line_colors"_s).to<Array>();
        for (Int i = 0, i_end = lines.size(); i < i_end; ++i) {
            String text = to_string(lines[i]);
            if (i >= colors.size()) {
                continue;
            }
            Color color = colors[i].to<Color>();
            if (NonCombatSpellConversation::BANNBRECHER_BODY_LINES().has(text)) {
                assert_eq(
                    color, IngameScreen::CYAN_MESSAGE_COLOR(),
                    "%s (%s): \"%s\" steht im Original hinter {9F} (cyan)"_s
                        % array({entry["id"_s].to<String>(), entry["source"_s].to<String>(), text}));
            } else if (text == "MÖCHTEST DU"_s || text.begins_with("DAS?"_s)) {
                assert_eq(
                    color, IngameScreen::PROMPT_COLOR(),
                    "%s (%s): \"%s\" steht im Original hinter {9E} (gelb)"_s
                        % array({entry["id"_s].to<String>(), entry["source"_s].to<String>(), text}));
            } else if (text.ends_with("ZAUBERSPRUCH"_s)) {
                assert_eq(
                    color, IngameScreen::DEFAULT_MESSAGE_COLOR,
                    "%s: Z. 3000 traegt vor ZAUBERSPRUCH kein Farbbyte"_s % entry["id"_s].to<String>());
            }
        }
    }
}

// `GOSUB970` setzt den Cursor INLINE hinter „DAS?" — erkennbar am
// abschliessenden Leerschritt, nicht an einer eigenen Dreieckszeile.
void TestBannbrecherPromptBlock::test_the_question_keeps_the_cursor_inline_in_every_location() {
    Ref<GameStateData> state = _game_state();
    for (Dictionary entry : LOCATIONS()) {
        state->reset_for_tests();
        state->begin_new_game();
        Ref<Node> scene = _open_prompt(entry);
        Variant screen = _screen(scene);
        if (screen == nullptr) {
            skip("ohne Textfenster ist nichts zu messen -- braucht den Editor"_s);
            return;
        }
        Array lines = prop(screen, "_message_lines"_s).to<Array>();
        assert_eq(
            to_string(lines[lines.size() - 1]), "DAS? "_s,
            "%s (%s): GOSUB970 setzt den Cursor hinter die Frage, nicht auf eine eigene Zeile: %s"_s
                % array({entry["id"_s].to<String>(), entry["source"_s].to<String>(), str(lines)}));
    }
}

// Das Prüfmaß auf die QUELLE: beide Orte müssen dieselbe Zeichenroutine
// rufen. Vorher hatte jeder seine eigene, und sie sind auseinandergelaufen.
void TestBannbrecherPromptBlock::test_both_controllers_use_the_shared_renderer() {
    Array paths = array({"res://scripts/locations/skull_keep_controller.gd"_s, "res://scripts/magic_orders/magic_order_controller.gd"_s});
    for (Variant path : paths) {
        Ref<FileAccess> file = FileAccess::open(path.to<String>(), FileAccess::READ);
        assert_true(file != nullptr, "%s nicht lesbar"_s % path);
        if (file == nullptr) {
            continue;
        }
        String source = file->get_as_text();
        file->close();
        assert_true(
            source.contains("NonCombatSpellConversation.render_bannbrecher_prompt("_s),
            "%s zeichnet den Bannbrecher-Block wieder selbst (Nr. 284)"_s % path);
    }
}

// Nr. 369: die Taste bleibt hinter "DAS?" stehen, dann die Leerzeile aus
// Z. 999, die Meldung und der Zugkopf auf eigener Zeile.
void TestBannbrecherPromptBlock::test_the_answer_keeps_the_question_line_in_every_location() {
    Ref<GameStateData> state = _game_state();
    for (Dictionary entry : LOCATIONS()) {
        for (bool confirmed : array_of<bool>({false, true})) {
            state->reset_for_tests();
            state->begin_new_game();
            Ref<Node> scene = _open_prompt(entry);
            Variant screen = _screen(scene);
            if (screen == nullptr) {
                skip("ohne Textfenster ist nichts zu messen -- braucht den Editor"_s);
                return;
            }
            Ref<NonCombatSpellConversation> conversation = scene->get("_non_combat_spell_conversation"_s).to<NonCombatSpellConversation>();
            conversation->handle_keycode(confirmed ? KEY_J : KEY_N);
            conversation->render_bannbrecher_answer(screen.to<IngameScreen>());
            Array expected = array({"DAS? N"_s, ""_s, ""_s});
            if (confirmed) {
                // Ohne Karte (headless) kommt eine andere Absage; gemessen wird die Anordnung.
                assert_false(conversation->state->last_messages.is_empty(), entry["id"_s].to<String>());
                expected = array({"DAS? J"_s, ""_s}) + Array(conversation->state->last_messages);
            }
            Array lines = prop(screen, "_message_lines"_s).to<Array>();
            assert_eq(lines.slice(lines.size() - expected.size()), expected, "%s: %s"_s % array({entry["id"_s].to<String>(), str(lines)}));
        }
    }
}

static const ClassBinder<TestBannbrecherPromptBlock> binder_TestBannbrecherPromptBlock(
    "TestBannbrecherPromptBlock", "res://tests/test_bannbrecher_prompt_block.gd", [](ClassInfo& c) {
        c.test(
            "test_the_block_carries_both_blank_lines_in_every_location",
            &TestBannbrecherPromptBlock::test_the_block_carries_both_blank_lines_in_every_location);
        c.test(
            "test_the_block_carries_its_two_colours_in_every_location",
            &TestBannbrecherPromptBlock::test_the_block_carries_its_two_colours_in_every_location);
        c.test(
            "test_the_question_keeps_the_cursor_inline_in_every_location",
            &TestBannbrecherPromptBlock::test_the_question_keeps_the_cursor_inline_in_every_location);
        c.test("test_both_controllers_use_the_shared_renderer", &TestBannbrecherPromptBlock::test_both_controllers_use_the_shared_renderer);
        c.test(
            "test_the_answer_keeps_the_question_line_in_every_location",
            &TestBannbrecherPromptBlock::test_the_answer_keeps_the_question_line_in_every_location);
    });

}  // namespace ddd
