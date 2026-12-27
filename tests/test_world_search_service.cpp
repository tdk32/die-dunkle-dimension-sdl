// Uebersetzt aus tests/test_world_search_service.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/magic/ingredient_catalog.h"
#include "game/map/world_search_result.h"
#include "game/map/world_search_service.h"
#include "game/quests/game_flag_state.h"
#include "game/quests/world_flag_catalog.h"
#include "game/ui/ingame_screen.h"

namespace ddd {

// Prueft WorldSearchService (SUCHEN-Mechanik der Weltkarte, siehe dortige
// Klassendoku fuer die vollstaendige Quellcode-Herleitung).
class TestWorldSearchService : public McpTestSuite {
    DDD_CLASS(TestWorldSearchService, McpTestSuite)
public:
    String suite_name() override;
    Ref<GameFlagState> _flag_state();
    Ref<RandomNumberGenerator> _rng(Int seed_value = 1);
    void test_empty_position_finds_nothing();
    void test_uyrp_treasure_grants_1000_gold_once();
    void test_uyrp_treasure_respects_gold_cap();
    void test_sicaria_draconem_flavor_text_found_once();
    void test_magische_axt_flavor_text_found_once();
    void test_alraune_root_is_repeatable_and_capped_at_99();
    void test_alraune_amount_is_within_original_range();
    void test_the_amount_stays_on_the_first_line();
    void test_no_message_line_is_wider_than_the_window();
    bool _messages_contain(TypedArray<String> messages, String keyword);
};

String TestWorldSearchService::suite_name() {
    return "world_search_service"_s;
}

Ref<GameFlagState> TestWorldSearchService::_flag_state() {
    Ref<WorldFlagCatalog> catalog = make<WorldFlagCatalog>();
    catalog->load_default();
    Ref<GameFlagState> flag_state = make<GameFlagState>();
    flag_state->configure(catalog);
    return flag_state;
}

Ref<RandomNumberGenerator> TestWorldSearchService::_rng(Int seed_value) {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(seed_value);
    return rng;
}

void TestWorldSearchService::test_empty_position_finds_nothing() {
    Ref<CharacterData> character = make<CharacterData>();
    Ref<WorldSearchResult> result = [&] {
        const Ref<CharacterData> part1 = character;
        const Ref<GameFlagState> part2 = _flag_state();
        const Vector2i part3 = Vector2i(0, 0);
        const Ref<RandomNumberGenerator> part4 = _rng();
        return WorldSearchService::search(part1, part2, part3, part4);
    }();
    assert_false(result->found_something);
    assert_eq(result->messages, array({"NICHTS."_s}));
}

void TestWorldSearchService::test_uyrp_treasure_grants_1000_gold_once() {
    Ref<CharacterData> character = make<CharacterData>();
    character->gold = 0;
    Ref<GameFlagState> flag_state = _flag_state();
    Ref<WorldSearchResult> result = WorldSearchService::search(character, flag_state, Vector2i(45, 138), _rng());
    assert_true(result->found_something);
    assert_eq(result->gold_added, 1000);
    assert_eq(character->gold, 1000);
    assert_true(flag_state->has_flag("original_49353_treasure_uyrp_found"_s));
    // Zweiter Versuch am selben Ort: Original vergibt den Schatz nur einmal.
    Ref<WorldSearchResult> second_result = WorldSearchService::search(character, flag_state, Vector2i(45, 138), _rng());
    assert_false(second_result->found_something);
    assert_eq(character->gold, 1000, "kein zweites Gold beim wiederholten Suchen"_s);
}

void TestWorldSearchService::test_uyrp_treasure_respects_gold_cap() {
    Ref<CharacterData> character = make<CharacterData>();
    character->gold = 49500;
    Ref<GameFlagState> flag_state = _flag_state();
    Ref<WorldSearchResult> result = WorldSearchService::search(character, flag_state, Vector2i(45, 138), _rng());
    assert_eq(character->gold, 50000, "Golddeckel 50000 (5E4) darf nicht ueberschritten werden"_s);
    assert_eq(result->gold_added, 500);
}

void TestWorldSearchService::test_sicaria_draconem_flavor_text_found_once() {
    Ref<CharacterData> character = make<CharacterData>();
    Ref<GameFlagState> flag_state = _flag_state();
    Ref<WorldSearchResult> result = WorldSearchService::search(character, flag_state, Vector2i(45, 106), _rng());
    assert_true(result->found_something);
    assert_true(_messages_contain(result->messages, "SICARIA DRACONEM"_s));
    assert_true(flag_state->has_flag("original_49265_sicaria_draconem_found"_s));
    Ref<WorldSearchResult> second_result = WorldSearchService::search(character, flag_state, Vector2i(45, 106), _rng());
    assert_false(second_result->found_something, "Flavourtext erscheint nur einmal"_s);
}

void TestWorldSearchService::test_magische_axt_flavor_text_found_once() {
    Ref<CharacterData> character = make<CharacterData>();
    Ref<GameFlagState> flag_state = _flag_state();
    Ref<WorldSearchResult> result = WorldSearchService::search(character, flag_state, Vector2i(14, 63), _rng());
    assert_true(result->found_something);
    assert_true(_messages_contain(result->messages, "MAGISCHE AXT."_s));
    assert_true(flag_state->has_flag("original_49263_magische_axt_found"_s));
}

void TestWorldSearchService::test_alraune_root_is_repeatable_and_capped_at_99() {
    Ref<CharacterData> character = make<CharacterData>();
    character->set_ingredient_quantity(IngredientCatalog::ALRAUNE, 95);
    Ref<GameFlagState> flag_state = _flag_state();
    Ref<WorldSearchResult> result = WorldSearchService::search(character, flag_state, Vector2i(73, 121), _rng(1));
    assert_true(result->found_something);
    assert_eq(character->get_ingredient_quantity(IngredientCatalog::ALRAUNE), 99, "Original deckelt bei 99 (IFJ>99THENJ=99)"_s);
    // Wiederholt aufrufbar (kein Fund-Flag fuer diese Position, im Gegensatz
    // zu den drei anderen).
    Ref<WorldSearchResult> second_result = WorldSearchService::search(character, flag_state, Vector2i(73, 121), _rng(2));
    assert_true(second_result->found_something, "Alraune-Wurzel ist im Original wiederholbar"_s);
}

void TestWorldSearchService::test_alraune_amount_is_within_original_range() {
    Ref<CharacterData> character = make<CharacterData>();
    Ref<GameFlagState> flag_state = _flag_state();
    for (Int seed_value = 0; seed_value < 20; ++seed_value) {
        character->set_ingredient_quantity(IngredientCatalog::ALRAUNE, 0);
        [&] {
            const Ref<CharacterData> part1 = character;
            const Ref<GameFlagState> part2 = _flag_state();
            const Vector2i part3 = Vector2i(73, 121);
            const Ref<RandomNumberGenerator> part4 = _rng(seed_value);
            return WorldSearchService::search(part1, part2, part3, part4);
        }();
        Int amount = character->get_ingredient_quantity(IngredientCatalog::ALRAUNE);
        assert_true(amount >= 1 && amount <= 12, "FNR(12) muss 1-12 liefern, war %d"_s % amount);
    }
}

// Z. 437: `SYS5681:PRINT"DU HAST JETZT"J;:SYS5681:PRINT"STÜCK.{13}"`
//
// Das Semikolon haelt die Zahl in DERSELBEN Zeile -- erst das folgende
// `SYS5681` beginnt "STÜCK." neu. Und BASIC stellt jeder positiven Zahl
// den Vorzeichenplatz als Leerzeichen voran. Die zwei Zeilen lauten also
// "DU HAST JETZT 7" und "STÜCK.".
//
// Bis zum 2026-08-22 stand im Port "DU HAST JETZT" und "7 STÜCK." -- die
// Zahl eine Zeile zu tief (Abweichung Nr. 166).
void TestWorldSearchService::test_the_amount_stays_on_the_first_line() {
    Ref<CharacterData> character = make<CharacterData>();
    character->set_ingredient_quantity(IngredientCatalog::ALRAUNE, 0);
    Ref<WorldSearchResult> result = [&] {
        const Ref<CharacterData> part1 = character;
        const Ref<GameFlagState> part2 = _flag_state();
        const Vector2i part3 = Vector2i(73, 121);
        const Ref<RandomNumberGenerator> part4 = _rng(1);
        return WorldSearchService::search(part1, part2, part3, part4);
    }();
    Int amount = character->get_ingredient_quantity(IngredientCatalog::ALRAUNE);
    assert_true(
        result->messages.has("DU HAST JETZT %d"_s % amount),
        "die Zahl gehoert hinter \"DU HAST JETZT\", Zeilen: %s"_s % array({result->messages}));
    assert_true(result->messages.has("STÜCK."_s), "\"STÜCK.\" steht allein in der naechsten Zeile"_s);
    // Bewegliches Pruefmass: die alte Form darf nicht zurueckkommen.
    assert_false(result->messages.has("DU HAST JETZT"_s), "ohne Zahl gibt es diese Zeile im Original nicht"_s);
}

// Und keine Meldungszeile darf breiter sein als das Fenster -- bei 99
// Stück ist "DU HAST JETZT 99" genau 16 Zeichen lang.
void TestWorldSearchService::test_no_message_line_is_wider_than_the_window() {
    Ref<CharacterData> character = make<CharacterData>();
    character->set_ingredient_quantity(IngredientCatalog::ALRAUNE, 95);
    Ref<WorldSearchResult> result = [&] {
        const Ref<CharacterData> part1 = character;
        const Ref<GameFlagState> part2 = _flag_state();
        const Vector2i part3 = Vector2i(73, 121);
        const Ref<RandomNumberGenerator> part4 = _rng(1);
        return WorldSearchService::search(part1, part2, part3, part4);
    }();
    for (String message : result->messages) {
        assert_true(message.length() <= IngameScreen::MESSAGE_LOG_LINE_WIDTH, "zu breit (%d): %s"_s % array({message.length(), message}));
    }
}

bool TestWorldSearchService::_messages_contain(TypedArray<String> messages, String keyword) {
    for (String message : messages) {
        if (message.contains(keyword)) {
            return true;
        }
    }
    return false;
}

static const ClassBinder<TestWorldSearchService> binder_TestWorldSearchService(
    "TestWorldSearchService", "res://tests/test_world_search_service.gd", [](ClassInfo& c) {
        c.test("test_empty_position_finds_nothing", &TestWorldSearchService::test_empty_position_finds_nothing);
        c.test("test_uyrp_treasure_grants_1000_gold_once", &TestWorldSearchService::test_uyrp_treasure_grants_1000_gold_once);
        c.test("test_uyrp_treasure_respects_gold_cap", &TestWorldSearchService::test_uyrp_treasure_respects_gold_cap);
        c.test("test_sicaria_draconem_flavor_text_found_once", &TestWorldSearchService::test_sicaria_draconem_flavor_text_found_once);
        c.test("test_magische_axt_flavor_text_found_once", &TestWorldSearchService::test_magische_axt_flavor_text_found_once);
        c.test(
            "test_alraune_root_is_repeatable_and_capped_at_99", &TestWorldSearchService::test_alraune_root_is_repeatable_and_capped_at_99);
        c.test("test_alraune_amount_is_within_original_range", &TestWorldSearchService::test_alraune_amount_is_within_original_range);
        c.test("test_the_amount_stays_on_the_first_line", &TestWorldSearchService::test_the_amount_stays_on_the_first_line);
        c.test("test_no_message_line_is_wider_than_the_window", &TestWorldSearchService::test_no_message_line_is_wider_than_the_window);
    });

}  // namespace ddd
