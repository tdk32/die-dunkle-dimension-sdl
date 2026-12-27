#include "tests/suite.h"

namespace ddd {

// Lesen der Szenendateien. Von Hand geschrieben: im Godot-Projekt erledigt das die Engine.
class TestSceneFiles : public McpTestSuite {
    DDD_CLASS(TestSceneFiles, McpTestSuite)
public:
    String suite_name() override {
        return "scene_files"_s;
    }

    static Ref<PackedScene> scene_with(const String& properties) {
        const String path = "user://scene_files_test.tscn"_s;
        const Ref<FileAccess> file = FileAccess::open(path, FileAccess::WRITE);
        file->store_string("[gd_scene format=3]\n\n[node name=\"Wurzel\" type=\"Control\"]\n"_s + properties + "\n"_s);
        file->close();
        return PackedScene::parse(path);
    }
    static Variant property(const Ref<PackedScene>& scene, const String& name) {
        for (const auto& [key, value] : scene->nodes.front().properties)
            if (key == name)
                return value;
        return Variant();
    }

    // Die Fragen der Charaktererschaffung stehen als mehrzeilige Texte in der Szene; frueher blieb davon nur die erste Zeile.
    void test_multi_line_texts_are_kept_whole() {
        const Ref<PackedScene> scene = scene_with("text = \"  EINS\n\n ZWEI = 2\n[DREI]\"\nvisible = false"_s);
        assert_eq(property(scene, "text"_s), "  EINS\n\n ZWEI = 2\n[DREI]"_s);
        assert_eq(property(scene, "visible"_s), false);
    }
    void test_lists_may_span_lines_and_texts_may_hold_brackets() {
        const Ref<PackedScene> scene = scene_with("a = [1,\n2,\n\"(\\\"\"]\nb = 3"_s);
        assert_eq(property(scene, "a"_s), array({1, 2, "(\""_s}));
        assert_eq(property(scene, "b"_s), 3);
    }
    void test_a_cut_off_value_is_an_error() {
        bool failed = false;
        try {
            scene_with("text = \"OHNE ENDE"_s);
        } catch (const ScriptError&) {
            failed = true;
        }
        assert_true(failed, "ein abgeschnittener Text muss auffallen"_s);
    }
    void test_the_character_creation_shows_all_lines_of_its_prompts() {
        const Ref<PackedScene> scene = PackedScene::parse("res://scenes/character/character_creation.tscn"_s);
        Int lines = 0;
        for (const auto& node : scene->nodes)
            for (const auto& [key, value] : node.properties)
                if (key == "text"_s)
                    lines += str(value).count("\n"_s);
        assert_eq(lines, 21);
    }
};

static const ClassBinder<TestSceneFiles> binder_TestSceneFiles("TestSceneFiles", "res://tests/engine/test_scene_files.gd", [](ClassInfo& c) {
        c.test("test_multi_line_texts_are_kept_whole", &TestSceneFiles::test_multi_line_texts_are_kept_whole);
        c.test("test_lists_may_span_lines_and_texts_may_hold_brackets", &TestSceneFiles::test_lists_may_span_lines_and_texts_may_hold_brackets);
        c.test("test_a_cut_off_value_is_an_error", &TestSceneFiles::test_a_cut_off_value_is_an_error);
        c.test("test_the_character_creation_shows_all_lines_of_its_prompts", &TestSceneFiles::test_the_character_creation_shows_all_lines_of_its_prompts);
    });

}  // namespace ddd
