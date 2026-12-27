// Uebersetzt aus tests/test_castle_controller.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/cities/city_map_data.h"
#include "game/cities/city_map_loader.h"
#include "game/dialogue/location_dialogue_step.h"
#include "game/kings/king_catalog.h"
#include "game/kings/king_conversation.h"
#include "game/kings/king_conversation_state.h"

namespace ddd {

class TestCastleController : public McpTestSuite {
    DDD_CLASS(TestCastleController, McpTestSuite)
public:
    String suite_name() override;
    Ref<CharacterData> _character(Int experience);
    TypedArray<String> _texts(TypedArray<Ref<LocationDialogueStep>> steps);
    void test_talking_to_king_applies_level_up();
    void test_talking_to_king_without_experience_does_not_change_level();
    void test_the_treasury_guard_depends_on_the_players_cell();
    void test_every_guard_is_the_treasury_guard_from_that_cell();
};

String TestCastleController::suite_name() {
    return "castle_controller"_s;
}

Ref<CharacterData> TestCastleController::_character(Int experience) {
    Ref<CharacterData> character = make<CharacterData>();
    character->character_name = "TESTHELD"_s;
    character->level = 1;
    character->experience = experience;
    character->vitality = 50;
    character->vitality_max = 99;
    return character;
}

// Seit der Umstellung auf das originalgetreue Textfenster liefert
// KingConversation LocationDialogueStep statt Fliesstext.
TypedArray<String> TestCastleController::_texts(TypedArray<Ref<LocationDialogueStep>> steps) {
    TypedArray<String> out;
    for (Ref<LocationDialogueStep> step : steps) {
        if (step->kind == LocationDialogueStep::Kind::LINE) {
            out.append(step->text);
        }
    }
    return out;
}

void TestCastleController::test_talking_to_king_applies_level_up() {
    Ref<CharacterData> character = _character(100);
    Ref<KingConversation> conversation = make<KingConversation>(KingCatalog::get_king("casiodorus_rex"_s), character);
    TypedArray<String> lines = _texts(conversation->start());
    assert_true(conversation->is_active);
    assert_eq(conversation->state->mode, KingConversationState::Mode::KEYWORD_INPUT);
    assert_eq(character->level, 2);
    assert_eq(character->vitality_max, 144);
    assert_true(" "_s.join(PackedStringArray(lines)).contains("AUF STUFE 2 AN"_s));
}

void TestCastleController::test_talking_to_king_without_experience_does_not_change_level() {
    Ref<CharacterData> character = _character(99);
    Ref<KingConversation> conversation = make<KingConversation>(KingCatalog::get_king("casiodorus_rex"_s), character);
    TypedArray<String> lines = _texts(conversation->start());
    assert_true(conversation->is_active);
    assert_eq(conversation->state->mode, KingConversationState::Mode::KEYWORD_INPUT);
    assert_eq(character->level, 1);
    assert_eq(character->vitality_max, 99);
    assert_true(" "_s.join(PackedStringArray(lines)).contains("VERSUCHE"_s));
}

// --- Nr. 546: Schatzwaechter ist nur, wer vom Feld (11|6) aus angesprochen wird ---

void TestCastleController::test_the_treasury_guard_depends_on_the_players_cell() {
    // `twnc` Z. 260 `IFJ=21THENH=1:IFX=11ANDY=6THENH=2`.
    Ref<CityMapData> map = make<CityMapLoader>()->load_city("castle"_s);
    assert_true(map != nullptr, "Schlosskarte"_s);
    Vector2i chamber = Vector2i(11, 5);
    assert_eq(map->get_speaker_at(chamber, Vector2i(11, 6))["npc_id"_s], "castle_guard_01"_s, "von Sueden"_s);
    for (Vector2i side : array_of<Vector2i>({Vector2i(11, 4), Vector2i(10, 5), Vector2i(12, 5)})) {
        Dictionary speaker = map->get_speaker_at(chamber, side);
        assert_eq(speaker["speaker_header"_s], array({"DER WÄCHTER"_s}), "von %s"_s % side);
        assert_eq(speaker["npc_id"_s], "castle_guard_02"_s, "von %s"_s % side);
    }
}

void TestCastleController::test_every_guard_is_the_treasury_guard_from_that_cell() {
    // Eine laufende Wache neben (11|6) traegt dieselbe Kachel 21.
    Ref<CityMapData> map = make<CityMapLoader>()->load_city("castle"_s);
    for (Dictionary spawn : map->npc_spawns) {
        if (to_string(spawn["npc_id"_s]) == "castle_patrol_01"_s) {
            spawn.set("local_position"_s, dict({{"x"_s, 11}, {"y"_s, 7}}));
        }
    }
    assert_eq(map->get_speaker_at(Vector2i(11, 7), Vector2i(11, 6))["npc_id"_s], "castle_guard_01"_s);
    assert_eq(map->get_speaker_at(Vector2i(11, 7), Vector2i(11, 8))["npc_id"_s], "castle_patrol_01"_s);
    assert_true(map->get_speaker_at(Vector2i(11, 8), Vector2i(11, 7)).is_empty(), "leeres Feld"_s);
}

static const ClassBinder<TestCastleController> binder_TestCastleController(
    "TestCastleController", "res://tests/test_castle_controller.gd", [](ClassInfo& c) {
        c.test("test_talking_to_king_applies_level_up", &TestCastleController::test_talking_to_king_applies_level_up);
        c.test(
            "test_talking_to_king_without_experience_does_not_change_level",
            &TestCastleController::test_talking_to_king_without_experience_does_not_change_level);
        c.test(
            "test_the_treasury_guard_depends_on_the_players_cell",
            &TestCastleController::test_the_treasury_guard_depends_on_the_players_cell);
        c.test(
            "test_every_guard_is_the_treasury_guard_from_that_cell",
            &TestCastleController::test_every_guard_is_the_treasury_guard_from_that_cell);
    });

}  // namespace ddd
