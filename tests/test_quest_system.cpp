// Uebersetzt aus tests/test_quest_system.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/cities/city_map_data.h"
#include "game/cities/city_map_loader.h"
#include "game/core/game_state.h"
#include "game/dungeon3d/dungeon_cell_data.h"
#include "game/dungeon3d/dungeon_door_service.h"
#include "game/dungeon3d/dungeon_item_use_service.h"
#include "game/dungeon3d/dungeon_level_data.h"
#include "game/dungeon3d/dungeon_runtime_state.h"
#include "game/kings/king_catalog.h"
#include "game/kings/king_conversation.h"
#include "game/kings/king_conversation_state.h"
#include "game/magic/bannbrecher_effect_service.h"
#include "game/magic/non_combat_spell_conversation.h"
#include "game/magic/non_combat_spell_conversation_state.h"
#include "game/magic/spell_cast_result.h"
#include "game/quests/game_flag_state.h"
#include "game/quests/keyword_catalog.h"
#include "game/quests/keyword_interaction_request.h"
#include "game/quests/keyword_interaction_result.h"
#include "game/quests/keyword_interaction_service.h"
#include "game/quests/quest_item_state.h"
#include "game/quests/quest_state_service.h"

namespace ddd {

class TestQuestSystem : public McpTestSuite {
    DDD_CLASS(TestQuestSystem, McpTestSuite)
public:
    inline static const String QUEST_ID = "king_mubrak_location_reward"_s;
    inline static const String MUBRAK_FLAG = "original_49352_mubrak_reported_to_king"_s;

    String suite_name() override;
    Ref<GameStateData> _state();
    Ref<KeywordInteractionRequest> _request(
        Ref<GameStateData> state, String keyword, String followup = "BIEJ"_s, String npc_id = "castle_king_01"_s,
        String location_id = "castle"_s);
    Ref<KeywordInteractionService> _service();
    Ref<CityMapData> _white_circle_map();
    TypedArray<Vector2i> _bannbrecher_positions(Ref<CityMapData> map_data);
    Ref<NonCombatSpellConversation> _cast_bannbrecher(Ref<GameStateData> state, Ref<CityMapData> map_data);
    void test_world_flag_defaults_and_invalid_id();
    void test_quest_item_grant_and_consume();
    void test_keyword_normalization_variants();
    void test_king_quest_initial_state();
    void test_keyword_service_wrong_npc_location_and_keyword_do_not_change_state();
    void test_keyword_service_wrong_followup_and_missing_prerequisites_are_atomic();
    void test_keyword_service_applies_mubrak_reward_atomically();
    void test_keyword_service_repeat_policy_blocks_second_reward();
    void test_keyword_service_unknown_flag_and_item_ids_have_no_partial_change();
    Dictionary _custom_rule(Dictionary overrides);
    void test_king_mubrak_conversation_decline_and_wrong_followup();
    void test_king_mubrak_conversation_full_flow_signals_repeat_and_double_guard();
    void test_king_mubrak_gold_cap_and_scene_change_runtime_state();
    void test_quest_state_unknown_steps_conditions_and_completion();
    void test_bannbrecher_success_and_repetition_without_any_flag();
    void test_bannbrecher_insufficient_astral_and_missing_ingredient_are_atomic();
    void test_white_circle_map_has_the_expected_nine_barrier_tiles();
    void test_bannbrecher_new_runtime_state_starts_unmutated();
    void test_without_the_armour_the_treasure_room_door_stays_shut();
    void test_the_magic_armour_is_not_for_sale_anywhere();
    TypedArray<Int> _armour_indices_on_sale(Variant node);
};

String TestQuestSystem::suite_name() {
    return "quest_system"_s;
}

Ref<GameStateData> TestQuestSystem::_state() {
    Ref<GameStateData> state = make<GameStateData>();
    state->begin_new_game();
    state->character->character_name = "TESTHELD"_s;
    state->character->gold = 100;
    state->character->charisma = 21;
    state->character->astral_energy = 100;
    state->character->astral_energy_max = 100;
    state->character->known_spell_ids = array_of<Int>({5});
    // Die drei Zutaten des BANNBRECHERs: BLUTFLECHTE (3), TOTENBLUME (5),
    // ALRAUNE (7). Bis zum 2026-08-23 stand hier ZIRBELKRAUT (4) -- die
    // Maske der Referenzauflage. Die G64 tauscht sie gegen BLUTFLECHTE, und
    // das deckt sich mit dem Rezepttext, der in BEIDEN Auflagen
    // "BLUT-/FLECHTE, TOTEN-/BLUME UND DIE SELTENE ALRAUNE" lautet
    // (siehe AGENTS.md und IngredientCatalog.SPELL_INGREDIENTS).
    for (Int ingredient_id : array_of<Int>({3, 5, 7})) {
        state->character->set_ingredient_quantity(ingredient_id, 2);
    }
    return state;
}

Ref<KeywordInteractionRequest> TestQuestSystem::_request(
    Ref<GameStateData> state, String keyword, String followup, String npc_id, String location_id) {
    Ref<KeywordInteractionRequest> request = make<KeywordInteractionRequest>();
    request->npc_id = npc_id;
    request->location_id = location_id;
    request->keyword_text = keyword;
    request->followup_text = followup;
    request->character_state = state->character;
    request->flag_state = state->game_flag_state;
    request->quest_item_state = state->quest_item_state;
    request->interaction_id = "%s:%s:%s"_s % array({location_id, npc_id, keyword});
    return request;
}

Ref<KeywordInteractionService> TestQuestSystem::_service() {
    return make<KeywordInteractionService>();
}

Ref<CityMapData> TestQuestSystem::_white_circle_map() {
    Ref<CityMapLoader> loader = make<CityMapLoader>();
    Ref<CityMapData> map_data = loader->load_path("res://data/magic_orders/white_circle.json"_s);
    assert_true(map_data != nullptr, loader->last_error);
    return map_data;
}

TypedArray<Vector2i> TestQuestSystem::_bannbrecher_positions(Ref<CityMapData> map_data) {
    TypedArray<Vector2i> positions;
    for (Int offset = BannbrecherEffectService::WHITE_CIRCLE_OFFSET_START,
             offset_end = BannbrecherEffectService::WHITE_CIRCLE_OFFSET_END + 1;
         offset < offset_end; ++offset) {
        Vector2i pos = Vector2i(imod(offset, map_data->width), idiv(offset, map_data->width));
        if (map_data->is_inside(pos) && map_data->tiles[pos.y][pos.x] == BannbrecherEffectService::SOURCE_TILE_ID) {
            positions.append(pos);
        }
    }
    return positions;
}

Ref<NonCombatSpellConversation> TestQuestSystem::_cast_bannbrecher(Ref<GameStateData> state, Ref<CityMapData> map_data) {
    Ref<NonCombatSpellConversation> conversation = make<NonCombatSpellConversation>();
    conversation->start_bannbrecher_special(state->character, "white_circle"_s, map_data, state->map_mutation_service);
    conversation->handle_keycode(KEY_J);
    return conversation;
}

void TestQuestSystem::test_world_flag_defaults_and_invalid_id() {
    Ref<GameStateData> state = _state();
    assert_false(state->game_flag_state->has_flag(MUBRAK_FLAG));
    assert_false(state->game_flag_state->set_flag("unknown_flag"_s, true));
    assert_contains(state->game_flag_state->last_error, "unknown_flag"_s);
    // Regression: has_flag() rief frueher bool(null) auf und stuerzte bei
    // einer unbekannten ID ab -- aufgefallen beim Entfernen der zwei
    // Bannbrecher-Flags (docs/bannbrecher_persistence_measurement.md).
    assert_false(state->game_flag_state->has_flag("unknown_flag"_s));
    assert_false(state->game_flag_state->has_flag("original_bannbrecher_white_circle_released"_s));
}

void TestQuestSystem::test_quest_item_grant_and_consume() {
    Ref<GameStateData> state = _state();
    assert_false(state->quest_item_state->has_quest_item("crystal_shard"_s));
    assert_true(state->quest_item_state->grant_quest_item("crystal_shard"_s));
    assert_true(state->quest_item_state->has_quest_item("crystal_shard"_s));
    assert_true(state->quest_item_state->consume_quest_item("crystal_shard"_s));
    assert_false(state->quest_item_state->has_quest_item("crystal_shard"_s));
}

void TestQuestSystem::test_keyword_normalization_variants() {
    assert_eq(KeywordCatalog::normalize_keyword("mubrak"_s), "MUBR"_s);
    assert_eq(KeywordCatalog::normalize_keyword("  MUBR  "_s), "MUBR"_s);
    assert_eq(KeywordCatalog::normalize_keyword("mubraksiedlung"_s), "MUBR"_s);
    assert_eq(KeywordCatalog::normalize_keyword("ab"_s), "AB"_s);
    assert_eq(KeywordCatalog::normalize_keyword(""_s), ""_s);
    assert_eq(KeywordCatalog::normalize_keyword("  ?!?  "_s), ""_s);
    assert_eq(KeywordCatalog::normalize_keyword("  muebrak "_s), "MUEB"_s);
}

void TestQuestSystem::test_king_quest_initial_state() {
    Ref<GameStateData> state = _state();
    assert_false(state->game_flag_state->has_flag(MUBRAK_FLAG));
    assert_false(state->quest_state_service->is_completed(QUEST_ID));
    assert_eq(state->quest_state_service->get_current_step(QUEST_ID, state->game_flag_state), ""_s);
    assert_eq(state->character->gold, 100);
}

void TestQuestSystem::test_keyword_service_wrong_npc_location_and_keyword_do_not_change_state() {
    Ref<GameStateData> state = _state();
    Ref<RefCounted> wrong_npc = _service()->interact(_request(state, "MUBR"_s, "BIEJ"_s, "castle_guard"_s, "castle"_s));
    Ref<RefCounted> wrong_location = _service()->interact(_request(state, "MUBR"_s, "BIEJ"_s, "castle_king_01"_s, "world"_s));
    // Kein Wort aus den Treibern: "LAND" stand hier frueher, ist beim Koenig
    // aber ein echtes Schluesselwort (twnc Z. 424 -> 1111).
    Ref<RefCounted> wrong_keyword = _service()->interact(_request(state, "XYZQ"_s));
    assert_false(prop(wrong_npc, "success"_s).to<bool>());
    assert_false(prop(wrong_location, "success"_s).to<bool>());
    assert_false(prop(wrong_keyword, "success"_s).to<bool>());
    assert_false(state->game_flag_state->has_flag(MUBRAK_FLAG));
    assert_eq(state->character->gold, 100);
}

void TestQuestSystem::test_keyword_service_wrong_followup_and_missing_prerequisites_are_atomic() {
    Ref<GameStateData> state = _state();
    Ref<RefCounted> wrong_followup = _service()->interact(_request(state, "MUBR"_s, "AAAA"_s));
    assert_false(prop(wrong_followup, "success"_s).to<bool>());
    assert_contains(prop(wrong_followup, "blocked_reason"_s), "wrong_followup"_s);
    assert_false(state->game_flag_state->has_flag(MUBRAK_FLAG));
    assert_eq(state->character->gold, 100);
}

void TestQuestSystem::test_keyword_service_applies_mubrak_reward_atomically() {
    Ref<GameStateData> state = _state();
    Ref<RefCounted> result = _service()->interact(_request(state, "MUBR"_s));
    assert_true(prop(result, "success"_s).to<bool>());
    assert_true(state->game_flag_state->has_flag(MUBRAK_FLAG));
    assert_eq(state->character->gold, 2100);
    assert_eq(prop(result, "rewards"_s)["gold_delta"_s], 2000);
    assert_eq(prop(result, "flags_before"_s)[MUBRAK_FLAG], false);
    assert_eq(prop(result, "flags_after"_s)[MUBRAK_FLAG], true);
}

void TestQuestSystem::test_keyword_service_repeat_policy_blocks_second_reward() {
    Ref<GameStateData> state = _state();
    assert_true(prop(_service()->interact(_request(state, "MUBR"_s)), "success"_s).to<bool>());
    Ref<RefCounted> repeat = _service()->interact(_request(state, "MUBR"_s));
    assert_true(prop(repeat, "success"_s).to<bool>());
    assert_true(prop(repeat, "repeat_blocked"_s).to<bool>());
    assert_eq(state->character->gold, 2100);
    assert_contains("\n"_s.join(prop(repeat, "messages"_s).to<PackedStringArray>()), "MUBRAK"_s);
}

void TestQuestSystem::test_keyword_service_unknown_flag_and_item_ids_have_no_partial_change() {
    Ref<GameStateData> state = _state();
    Ref<KeywordCatalog> catalog = make<KeywordCatalog>();
    catalog->rules =
        array_of<Dictionary>({_custom_rule(dict({{"set_flag_ids"_s, array({"unknown_flag"_s})}, {"reward"_s, dict({{"gold"_s, 2000}})}}))});
    Ref<RefCounted> flag_result = make<KeywordInteractionService>(catalog)->interact(_request(state, "MUBR"_s));
    assert_false(prop(flag_result, "success"_s).to<bool>());
    assert_contains(prop(flag_result, "blocked_reason"_s), "unknown_flag"_s);
    assert_eq(state->character->gold, 100);
    catalog->rules = array_of<Dictionary>(
        {_custom_rule(dict({{"grant_item_ids"_s, array({"unknown_item"_s})}, {"reward"_s, dict({{"gold"_s, 2000}})}}))});
    Ref<RefCounted> item_result = make<KeywordInteractionService>(catalog)->interact(_request(state, "MUBR"_s));
    assert_false(prop(item_result, "success"_s).to<bool>());
    assert_contains(prop(item_result, "blocked_reason"_s), "unknown_item"_s);
    assert_eq(state->character->gold, 100);
}

Dictionary TestQuestSystem::_custom_rule(Dictionary overrides) {
    Dictionary rule = dict(
        {{"keyword_id"_s, "kw_mubr"_s},
         {"location_id"_s, "castle"_s},
         {"npc_id"_s, "castle_king_01"_s},
         {"normalized_text"_s, "MUBR"_s},
         {"required_followup_text"_s, "BIEJ"_s},
         {"set_flag_ids"_s, Array()},
         {"grant_item_ids"_s, Array()},
         {"consume_item_ids"_s, Array()},
         {"messages"_s, array({"OK"_s})}});
    for (Variant key : overrides.keys()) {
        rule.set(key, overrides[key]);
    }
    return rule;
}

void TestQuestSystem::test_king_mubrak_conversation_decline_and_wrong_followup() {
    Ref<GameStateData> state = _state();
    Ref<KingConversation> decline = make<KingConversation>(KingCatalog::get_king("casiodorus_rex"_s), state->character, nullptr, state);
    decline->start();
    for (Int i = 0, i_end = "MUBR"_s.length(); i < i_end; ++i) {
        decline->handle_letter("MUBR"_s[i]);
    }
    assert_eq(decline->state->mode, KingConversationState::Mode::MUBRAK_CONFIRM);
    decline->handle_yes_no(false);
    assert_false(state->game_flag_state->has_flag(MUBRAK_FLAG));
    assert_eq(state->character->gold, 100);
    Ref<KingConversation> wrong = make<KingConversation>(KingCatalog::get_king("casiodorus_rex"_s), state->character, nullptr, state);
    wrong->start();
    for (Int i = 0, i_end = "MUBR"_s.length(); i < i_end; ++i) {
        wrong->handle_letter("MUBR"_s[i]);
    }
    wrong->handle_yes_no(true);
    for (Int i = 0, i_end = "AAAA"_s.length(); i < i_end; ++i) {
        wrong->handle_letter("AAAA"_s[i]);
    }
    assert_false(state->game_flag_state->has_flag(MUBRAK_FLAG));
    assert_eq(state->character->gold, 100);
}

void TestQuestSystem::test_king_mubrak_conversation_full_flow_signals_repeat_and_double_guard() {
    Ref<GameStateData> state = _state();
    Dictionary counts = dict({{"character"_s, 0}, {"flag"_s, 0}, {"quest"_s, 0}});
    state->character_updated.connect(lambda(
        this, [=, this](Ref<CharacterData> _character) mutable -> void { counts.set("character"_s, to_int(counts["character"_s]) + 1); }));
    state->world_flag_changed.connect(lambda(this, [=, this](String flag_id, Variant _old, Variant _new) mutable -> void {
        if (flag_id == MUBRAK_FLAG) {
            counts.set("flag"_s, to_int(counts["flag"_s]) + 1);
        }
    }));
    state->quest_completed.connect(lambda(this, [=, this](String quest_id) mutable -> void {
        if (quest_id == QUEST_ID) {
            counts.set("quest"_s, to_int(counts["quest"_s]) + 1);
        }
    }));
    Ref<KingConversation> conversation =
        make<KingConversation>(KingCatalog::get_king("casiodorus_rex"_s), state->character, nullptr, state);
    conversation->start();
    for (Int i = 0, i_end = "MUBR"_s.length(); i < i_end; ++i) {
        conversation->handle_letter("MUBR"_s[i]);
    }
    assert_eq(conversation->state->mode, KingConversationState::Mode::MUBRAK_CONFIRM);
    conversation->handle_yes_no(true);
    for (Int i = 0, i_end = "BIEJ"_s.length(); i < i_end; ++i) {
        conversation->handle_letter("BIEJ"_s[i]);
    }
    assert_true(state->game_flag_state->has_flag(MUBRAK_FLAG));
    assert_true(state->quest_state_service->is_completed(QUEST_ID));
    assert_eq(state->character->gold, 2100);
    assert_eq(counts["character"_s], 1);
    assert_eq(counts["flag"_s], 1);
    assert_eq(counts["quest"_s], 1);
    for (Int i = 0, i_end = "BIEJ"_s.length(); i < i_end; ++i) {
        conversation->handle_letter("BIEJ"_s[i]);
    }
    assert_eq(state->character->gold, 2100);
    Ref<KingConversation> repeat = make<KingConversation>(KingCatalog::get_king("casiodorus_rex"_s), state->character, nullptr, state);
    repeat->start();
    for (Int i = 0, i_end = "MUBR"_s.length(); i < i_end; ++i) {
        repeat->handle_letter("MUBR"_s[i]);
    }
    assert_true(repeat->state->last_keyword_result->repeat_blocked);
    assert_eq(state->character->gold, 2100);
    assert_eq(counts["flag"_s], 1);
    assert_eq(counts["quest"_s], 1);
}

void TestQuestSystem::test_king_mubrak_gold_cap_and_scene_change_runtime_state() {
    Ref<GameStateData> state = _state();
    state->character->gold = 49500;
    assert_true(prop(_service()->interact(_request(state, "MUBR"_s)), "success"_s).to<bool>());
    state->quest_state_service->mark_step(QUEST_ID, "completed"_s);
    state->quest_state_service->mark_completed(QUEST_ID);
    state->enter_location(3, Vector2i(16, 2));
    state->leave_location();
    state->enter_location(3, Vector2i(17, 36));
    Ref<RefCounted> repeat = _service()->interact(_request(state, "MUBR"_s));
    assert_eq(state->character->gold, 50000);
    assert_true(state->game_flag_state->has_flag(MUBRAK_FLAG));
    assert_true(state->quest_state_service->is_completed(QUEST_ID));
    assert_true(prop(repeat, "repeat_blocked"_s).to<bool>());
}

void TestQuestSystem::test_quest_state_unknown_steps_conditions_and_completion() {
    Ref<GameStateData> state = _state();
    assert_eq(state->quest_state_service->get_current_step("unknown"_s, state->game_flag_state), ""_s);
    assert_false(state->quest_state_service->mark_step("unknown"_s, "completed"_s));
    assert_false(state->quest_state_service->mark_step(QUEST_ID, "invalid"_s));
    assert_true(state->quest_state_service->are_start_conditions_met(QUEST_ID, state->game_flag_state));
    assert_false(state->quest_state_service->are_completion_conditions_met(QUEST_ID, state->game_flag_state));
    assert_true(state->quest_state_service->mark_step(QUEST_ID, "report_mubrak_coordinates"_s));
    assert_eq(state->quest_state_service->get_current_step(QUEST_ID, state->game_flag_state), "report_mubrak_coordinates"_s);
    assert_true(state->game_flag_state->set_flag(MUBRAK_FLAG, true));
    assert_true(state->quest_state_service->are_completion_conditions_met(QUEST_ID, state->game_flag_state));
    assert_true(state->quest_state_service->mark_completed(QUEST_ID));
    assert_false(state->quest_state_service->mark_step(QUEST_ID, "report_mubrak_coordinates"_s));
    assert_true(state->quest_state_service->is_completed(QUEST_ID));
    assert_false(state->quest_state_service->mark_completed(QUEST_ID));
}

// Der Bannbrecher fuehrt KEINEN Zustand: kein Flag, keine
// Wiederholungssperre (Analyse Abschnitt 3.3). Ein zweiter Spruch auf
// dieselbe, bereits geoeffnete Karte kostet erneut und wirkt nicht --
// eine frisch geladene Karte laesst sich dagegen wieder oeffnen, weil das
// Original bei jedem Ortswechsel `DDD.MAP<X>` neu laedt (`ddd.konj.prg`
// Z. 60, live gemessen: docs/bannbrecher_persistence_measurement.md).
void TestQuestSystem::test_bannbrecher_success_and_repetition_without_any_flag() {
    Ref<GameStateData> state = _state();
    Ref<CityMapData> map_data = _white_circle_map();
    TypedArray<Vector2i> positions = _bannbrecher_positions(map_data);
    Dictionary counts = dict({{"mutation"_s, 0}});
    state->map_mutation_applied.connect(lambda(this, [=, this](String _mutation_id, Int _changed_tiles) mutable -> void {
        counts.set("mutation"_s, to_int(counts["mutation"_s]) + 1);
    }));
    assert_eq(positions.size(), 9);
    TypedArray<Int> before_ingredients = state->character->ingredient_quantities.duplicate();
    Ref<NonCombatSpellConversation> conversation = _cast_bannbrecher(state, map_data);
    assert_true(conversation->state->last_result->success, "erster Spruch: %s"_s % conversation->state->last_result->blocked_reason);
    assert_eq(to_int(conversation->state->last_result->movement_result.get("changed_tiles"_s, -1)), 9);
    for (Vector2i pos : positions) {
        assert_eq(map_data->tiles[pos.y][pos.x], 11);
    }
    assert_eq(state->character->astral_energy, 70);
    // G64-Maske $A8: BLUTFLECHTE (3), TOTENBLUME (5), ALRAUNE (7).
    for (Int ingredient_id : array_of<Int>({3, 5, 7})) {
        assert_eq(state->character->get_ingredient_quantity(ingredient_id), before_ingredients[ingredient_id] - 1);
    }
    assert_eq(counts["mutation"_s], 1);
    // Zweiter Spruch auf DERSELBEN Karte: kostet, findet aber keine
    // 0-Kachel mehr.
    Ref<NonCombatSpellConversation> second = _cast_bannbrecher(state, map_data);
    assert_true(second->state->last_result->success, "zweiter Spruch: %s"_s % second->state->last_result->blocked_reason);
    assert_eq(to_int(second->state->last_result->movement_result.get("changed_tiles"_s, -1)), 0);
    assert_eq(state->character->astral_energy, 40);
    assert_eq(counts["mutation"_s], 1, "eine wirkungslose Mutation feuert kein Signal"_s);
    // Ort verlassen und neu betreten heisst im Original: Karte neu von
    // Diskette. Der Bann steht wieder, und ein dritter Spruch wirkt wieder.
    state->enter_location(10, Vector2i(17, 36));
    state->leave_location();
    state->enter_location(10, Vector2i(17, 36));
    for (Int ingredient_id : array_of<Int>({3, 5, 7})) {
        state->character->set_ingredient_quantity(ingredient_id, 1);
    }
    Ref<CityMapData> reloaded_map = _white_circle_map();
    assert_eq(_bannbrecher_positions(reloaded_map).size(), 9, "frische Karte hat die Barriere wieder"_s);
    Ref<NonCombatSpellConversation> third = _cast_bannbrecher(state, reloaded_map);
    assert_true(third->state->last_result->success, "dritter Spruch: %s"_s % third->state->last_result->blocked_reason);
    assert_eq(to_int(third->state->last_result->movement_result.get("changed_tiles"_s, -1)), 9);
    assert_eq(state->character->astral_energy, 10);
    assert_eq(counts["mutation"_s], 2);
}

void TestQuestSystem::test_bannbrecher_insufficient_astral_and_missing_ingredient_are_atomic() {
    Ref<GameStateData> low_astral = _state();
    Ref<CityMapData> low_map = _white_circle_map();
    low_astral->character->astral_energy = 29;
    Ref<NonCombatSpellConversation> low_result = _cast_bannbrecher(low_astral, low_map);
    assert_eq(low_result->state->last_result->blocked_reason, "insufficient_astral"_s);
    assert_eq(low_astral->character->get_ingredient_quantity(3), 2);
    Ref<GameStateData> missing_item = _state();
    Ref<CityMapData> missing_map = _white_circle_map();
    missing_item->character->set_ingredient_quantity(5, 0);
    Ref<NonCombatSpellConversation> missing_result = _cast_bannbrecher(missing_item, missing_map);
    assert_eq(missing_result->state->last_result->blocked_reason, "insufficient_ingredients"_s);
    assert_eq(missing_item->character->astral_energy, 100);
    assert_eq(missing_item->character->get_ingredient_quantity(3), 2);
    // Eine bereits veraenderte Karte ist KEIN Fehlerfall: das Original kennt
    // keine Sollmenge, es schreibt jede gefundene 0-Kachel um und laesst den
    // Rest liegen. Frueher sperrte hier ein Portwaechter
    // ("unexpected_old_tile_count") -- der hat einen laut Original
    // zulaessigen zweiten Spruch faelschlich blockiert.
    Ref<GameStateData> tampered = _state();
    Ref<CityMapData> tampered_map = _white_circle_map();
    TypedArray<Vector2i> positions = _bannbrecher_positions(tampered_map);
    tampered_map->tiles[positions[0].y].set(positions[0].x, 99);
    Ref<NonCombatSpellConversation> tampered_result = _cast_bannbrecher(tampered, tampered_map);
    assert_true(tampered_result->state->last_result->success);
    assert_eq(to_int(tampered_result->state->last_result->movement_result.get("changed_tiles"_s, -1)), 8);
    assert_eq(tampered_map->tiles[positions[0].y][positions[0].x], 99, "Fremdkachel bleibt unberuehrt"_s);
    assert_eq(tampered->character->astral_energy, 70);
}

// Datenpruefung statt Laufzeitwaechter: die unberuehrte Tempelkarte hat
// genau die neun Barrierefelder, die BannbrecherEffectService erwartet.
void TestQuestSystem::test_white_circle_map_has_the_expected_nine_barrier_tiles() {
    Ref<CityMapData> map_data = _white_circle_map();
    assert_eq(_bannbrecher_positions(map_data).size(), BannbrecherEffectService::WHITE_CIRCLE_EXPECTED_CHANGE_COUNT);
}

void TestQuestSystem::test_bannbrecher_new_runtime_state_starts_unmutated() {
    Ref<GameStateData> state = _state();
    Ref<CityMapData> map_data = _white_circle_map();
    _cast_bannbrecher(state, map_data);
    assert_eq(_bannbrecher_positions(map_data).size(), 0, "die benutzte Karte ist geoeffnet"_s);
    Ref<CityMapData> fresh_map = _white_circle_map();
    assert_eq(_bannbrecher_positions(fresh_map).size(), 9, "eine frisch geladene nicht"_s);
}

// ----- Der Quizgewinn ist die magische Rüstung (Abweichung Nr. 214.6) -----
// Die Vergabe selbst prueft test_npc_keyword_conversation -- sie haengt am
// Quizpfad, nicht am schlichten interact(). Hier stehen die beiden Saetze
// drumherum: dass sie noetig ist, und dass es keinen zweiten Weg gibt.

// **Der eigentliche Befund war ein Spielblocker.** Ohne die Ruestung sperrt
// die Schatzkammertuer (`DungeonItemUseService`, G64-Regel aus Nr. 173) --
// und dahinter liegt der Kristallsplitter. Ein Test, der die Kette als
// Ganzes prueft: ohne Ruestung kein Durchkommen, mit Ruestung schon.
void TestQuestSystem::test_without_the_armour_the_treasure_room_door_stays_shut() {
    Ref<DungeonLevelData> level = make<DungeonLevelData>(0, 9, 3, 1);
    level->cells = array_of<Ref<DungeonCellData>>(
        {make<DungeonCellData>(DungeonCellData::FREE, 0, 0), make<DungeonCellData>(DungeonCellData::LOCKED, 0, 1),
         make<DungeonCellData>(DungeonCellData::WALL, 0, 2)});
    Ref<DungeonRuntimeState> runtime = make<DungeonRuntimeState>();
    runtime->row = 0;
    runtime->col = 0;
    runtime->facing = DungeonRuntimeState::Facing::EAST;
    Ref<QuestItemState> quest = make<QuestItemState>();
    quest->load_default();
    quest->grant_quest_item(DungeonItemUseService::DRAGON_CLAW_ITEM);
    Ref<CharacterData> character = make<CharacterData>();
    character->vitality = 100;
    character->vitality_max = 100;
    character->equipped_armor_id = DungeonDoorService::MAGIC_ARMOR_ID - 1;
    TypedArray<String> sounds;
    assert_eq(
        DungeonItemUseService::use_word(level, runtime, quest, "DRAC"_s, sounds, character), array({DungeonItemUseService::MSG_NOT_NOW}),
        "ohne magische Ruestung bleibt die Tuer zu"_s);
    character->equipped_armor_id = DungeonDoorService::MAGIC_ARMOR_ID;
    TypedArray<String> sounds_2;
    assert_eq(
        DungeonItemUseService::use_word(level, runtime, quest, "DRAC"_s, sounds_2, character),
        DungeonItemUseService::MSG_DOOR_OPENS_LINES(), "mit ihr geht sie auf"_s);
}

// Und der Weg dorthin ist wirklich der einzige: der Handel fuehrt die
// magische Ruestung nicht. Ein bewegliches Pruefmass -- wer sie eines Tages
// kaeuflich macht, muss diesen Test bewusst anfassen.
void TestQuestSystem::test_the_magic_armour_is_not_for_sale_anywhere() {
    Ref<FileAccess> file = FileAccess::open("res://data/merchants/merchant_inventories.json"_s, FileAccess::READ);
    assert_true(file != nullptr, "Haendlerdaten nicht lesbar"_s);
    String text = file->get_as_text();
    file->close();
    Variant parsed = JSON::parse_string(text);
    assert_true(parsed != nullptr, "Haendlerdaten sind kein gueltiges JSON"_s);
    TypedArray<Int> found = _armour_indices_on_sale(parsed);
    assert_false(
        found.has(DungeonDoorService::MAGIC_ARMOR_ID),
        "die magische Ruestung darf nirgends kaeuflich sein, gefunden: %s"_s % array({found}));
}

TypedArray<Int> TestQuestSystem::_armour_indices_on_sale(Variant node) {
    TypedArray<Int> found;
    if (is<Dictionary>(node)) {
        Dictionary entry = node.to<Dictionary>();
        String slot = to_string(entry.get("category"_s, entry.get("slot"_s, ""_s)));
        if (slot == "armor"_s) {
            Int index = to_int(entry.get("catalog_index"_s, entry.get("item_id"_s, -1)));
            if (index >= 0 && !found.has(index)) {
                found.append(index);
            }
        }
        for (Variant value : entry.values()) {
            for (Int nested : _armour_indices_on_sale(value)) {
                if (!found.has(nested)) {
                    found.append(nested);
                }
            }
        }
    } else if (is<Array>(node)) {
        for (Variant value : node.to<Array>()) {
            for (Int nested : _armour_indices_on_sale(value)) {
                if (!found.has(nested)) {
                    found.append(nested);
                }
            }
        }
    }
    return found;
}

static const ClassBinder<TestQuestSystem> binder_TestQuestSystem("TestQuestSystem", "res://tests/test_quest_system.gd", [](ClassInfo& c) {
    c.test("test_world_flag_defaults_and_invalid_id", &TestQuestSystem::test_world_flag_defaults_and_invalid_id);
    c.test("test_quest_item_grant_and_consume", &TestQuestSystem::test_quest_item_grant_and_consume);
    c.test("test_keyword_normalization_variants", &TestQuestSystem::test_keyword_normalization_variants);
    c.test("test_king_quest_initial_state", &TestQuestSystem::test_king_quest_initial_state);
    c.test(
        "test_keyword_service_wrong_npc_location_and_keyword_do_not_change_state",
        &TestQuestSystem::test_keyword_service_wrong_npc_location_and_keyword_do_not_change_state);
    c.test(
        "test_keyword_service_wrong_followup_and_missing_prerequisites_are_atomic",
        &TestQuestSystem::test_keyword_service_wrong_followup_and_missing_prerequisites_are_atomic);
    c.test(
        "test_keyword_service_applies_mubrak_reward_atomically", &TestQuestSystem::test_keyword_service_applies_mubrak_reward_atomically);
    c.test(
        "test_keyword_service_repeat_policy_blocks_second_reward",
        &TestQuestSystem::test_keyword_service_repeat_policy_blocks_second_reward);
    c.test(
        "test_keyword_service_unknown_flag_and_item_ids_have_no_partial_change",
        &TestQuestSystem::test_keyword_service_unknown_flag_and_item_ids_have_no_partial_change);
    c.test(
        "test_king_mubrak_conversation_decline_and_wrong_followup",
        &TestQuestSystem::test_king_mubrak_conversation_decline_and_wrong_followup);
    c.test(
        "test_king_mubrak_conversation_full_flow_signals_repeat_and_double_guard",
        &TestQuestSystem::test_king_mubrak_conversation_full_flow_signals_repeat_and_double_guard);
    c.test(
        "test_king_mubrak_gold_cap_and_scene_change_runtime_state",
        &TestQuestSystem::test_king_mubrak_gold_cap_and_scene_change_runtime_state);
    c.test(
        "test_quest_state_unknown_steps_conditions_and_completion",
        &TestQuestSystem::test_quest_state_unknown_steps_conditions_and_completion);
    c.test(
        "test_bannbrecher_success_and_repetition_without_any_flag",
        &TestQuestSystem::test_bannbrecher_success_and_repetition_without_any_flag);
    c.test(
        "test_bannbrecher_insufficient_astral_and_missing_ingredient_are_atomic",
        &TestQuestSystem::test_bannbrecher_insufficient_astral_and_missing_ingredient_are_atomic);
    c.test(
        "test_white_circle_map_has_the_expected_nine_barrier_tiles",
        &TestQuestSystem::test_white_circle_map_has_the_expected_nine_barrier_tiles);
    c.test("test_bannbrecher_new_runtime_state_starts_unmutated", &TestQuestSystem::test_bannbrecher_new_runtime_state_starts_unmutated);
    c.test(
        "test_without_the_armour_the_treasure_room_door_stays_shut",
        &TestQuestSystem::test_without_the_armour_the_treasure_room_door_stays_shut);
    c.test("test_the_magic_armour_is_not_for_sale_anywhere", &TestQuestSystem::test_the_magic_armour_is_not_for_sale_anywhere);
});

}  // namespace ddd
