// Uebersetzt aus tests/test_skull_keep_bannbrecher.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/cities/city_map_data.h"
#include "game/cities/city_map_loader.h"
#include "game/locations/skull_keep_tile_catalog.h"
#include "game/magic/bannbrecher_effect_service.h"
#include "game/magic/non_combat_spell_conversation.h"
#include "game/magic/non_combat_spell_conversation_state.h"
#include "game/magic/spell_cast_result.h"

namespace ddd {

// BANNBRECHER in der Schaedelfeste (twnq Z. 132 -> 3000-3030). Anders als
// in Tempel und Turm ist die Kartenwirkung spielerrelativ:
//
//   3020 ... H=5934+35*Y+X:FORI=0TO10:H=H+35
//   3021 FORJ=-5TO5:IFPEEK(H+J)=.THENPOKEH+J,11
//
// `5934` ist NICHT die Kartenbasis, sondern `6144 - 6*35`. Mit dem
// `H=H+35` vor der ersten Schreiboperation ergibt das einen um den Spieler
// ZENTRIERTEN 11x11-Block. Belege und Gegenprobe:
// docs/non_combat_spell_world_effects_implementation.md Abschnitt 3.
class TestSkullKeepBannbrecher : public McpTestSuite {
    DDD_CLASS(TestSkullKeepBannbrecher, McpTestSuite)
public:
    static constexpr Int BANNBRECHER = 5;

    String suite_name() override;
    Ref<CityMapData> _map_data();
    Ref<CharacterData> _character();
    Ref<NonCombatSpellConversation> _cast(Ref<CityMapData> map_data, Vector2i position);
    void test_region_is_eleven_by_eleven_centred_on_the_player();
    void test_cast_at_the_entry_opens_the_barrier_row();
    void test_only_source_tiles_change();
    void test_second_cast_costs_again_and_changes_nothing();
    void test_offsets_outside_the_map_are_dropped();
    void test_missing_player_position_is_reported_not_guessed();
};

String TestSkullKeepBannbrecher::suite_name() {
    return "skull_keep_bannbrecher"_s;
}

Ref<CityMapData> TestSkullKeepBannbrecher::_map_data() {
    Ref<CityMapLoader> loader = make<CityMapLoader>();
    Ref<CityMapData> map_data =
        loader->load_path("%s/%s.json"_s % array({SkullKeepTileCatalog::LOCATION_ROOT, SkullKeepTileCatalog::LOCATION_ID}));
    assert_true(map_data != nullptr, loader->last_error);
    return map_data;
}

Ref<CharacterData> TestSkullKeepBannbrecher::_character() {
    Ref<CharacterData> character = make<CharacterData>();
    character->character_name = "TESTHELD"_s;
    character->known_spell_ids = array_of<Int>({BANNBRECHER});
    character->astral_energy = 100;
    character->astral_energy_max = 100;
    character->charisma = 21;
    // BLUTFLECHTE (3), TOTENBLUME (5), ALRAUNE (7) -- die G64-Maske des
    // BANNBRECHERs ($A8). Bis zum 2026-08-23 stand hier ZIRBELKRAUT (4)
    // aus der Referenzauflage; siehe AGENTS.md und Abweichung Nr. 168.
    for (Int ingredient_id : array_of<Int>({3, 5, 7})) {
        character->set_ingredient_quantity(ingredient_id, 2);
    }
    return character;
}

Ref<NonCombatSpellConversation> TestSkullKeepBannbrecher::_cast(Ref<CityMapData> map_data, Vector2i position) {
    Ref<NonCombatSpellConversation> conversation = make<NonCombatSpellConversation>();
    conversation->rng->set_seed(1);
    conversation->start_bannbrecher_special(_character(), BannbrecherEffectService::LOCATION_SKULL_KEEP, map_data, nullptr, position);
    conversation->handle_keycode(KEY_J);
    return conversation;
}

// Der Block ist 11 Zeilen hoch, 11 Spalten breit und liegt zentriert.
void TestSkullKeepBannbrecher::test_region_is_eleven_by_eleven_centred_on_the_player() {
    Ref<CityMapData> map_data = _map_data();
    TypedArray<Int> offsets = BannbrecherEffectService::skull_keep_offsets(map_data, Vector2i(17, 36));
    assert_eq(offsets.size(), 121);
    Dictionary rows;
    Dictionary columns;
    for (Int offset : offsets) {
        rows.set(idiv(offset, map_data->width), true);
        columns.set(imod(offset, map_data->width), true);
    }
    Array row_list = rows.keys();
    row_list.sort();
    Array column_list = columns.keys();
    column_list.sort();
    assert_eq(row_list, array({31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41}));
    assert_eq(column_list, array({12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22}));
}

// Die entscheidende Gegenprobe gegen die Fehllesart "5934 ist die
// Kartenbasis": waere der Block suedlich statt zentriert, traefe er an der
// Eintrittsposition ueberhaupt keine 0-Kachel und der Zauber waere dort
// wirkungslos. Zentriert oeffnet er genau die Barriere in Zeile 31.
void TestSkullKeepBannbrecher::test_cast_at_the_entry_opens_the_barrier_row() {
    Ref<CityMapData> map_data = _map_data();
    for (Int x : array_of<Int>({15, 16, 17, 18})) {
        assert_eq(map_data->tiles[31][x], 0, "Barriere bei (%d|31) erwartet"_s % x);
    }
    Ref<NonCombatSpellConversation> conversation = _cast(map_data, Vector2i(17, 36));
    assert_true(conversation->state->last_result->success);
    assert_eq(to_int(conversation->state->last_result->movement_result.get("changed_tiles"_s, -1)), 4);
    for (Int x : array_of<Int>({15, 16, 17, 18})) {
        assert_eq(map_data->tiles[31][x], 11);
    }
}

// Regel wie an den anderen beiden Orten: NUR Kachel 0 wird zu 11.
void TestSkullKeepBannbrecher::test_only_source_tiles_change() {
    Ref<CityMapData> map_data = _map_data();
    TypedArray<Int> before;
    for (Int offset : BannbrecherEffectService::skull_keep_offsets(map_data, Vector2i(17, 36))) {
        before.append(map_data->tiles[idiv(offset, map_data->width)][imod(offset, map_data->width)]);
    }
    _cast(map_data, Vector2i(17, 36));
    Int index = 0;
    for (Int offset : BannbrecherEffectService::skull_keep_offsets(map_data, Vector2i(17, 36))) {
        Int after = map_data->tiles[idiv(offset, map_data->width)][imod(offset, map_data->width)];
        if (before[index] == 0) {
            assert_eq(after, 11);
        } else {
            assert_eq(after, before[index]);
        }
        index += 1;
    }
}

// Der Ort fuehrt kein Flag (Analyse Abschnitt 3.3) -- ein zweiter Aufruf
// kostet erneut und findet nur nichts mehr vor.
void TestSkullKeepBannbrecher::test_second_cast_costs_again_and_changes_nothing() {
    Ref<CityMapData> map_data = _map_data();
    Ref<CharacterData> character = _character();
    Ref<NonCombatSpellConversation> conversation = make<NonCombatSpellConversation>();
    conversation->rng->set_seed(1);
    conversation->start_bannbrecher_special(character, BannbrecherEffectService::LOCATION_SKULL_KEEP, map_data, nullptr, Vector2i(17, 36));
    conversation->handle_keycode(KEY_J);
    assert_eq(character->astral_energy, 70);
    Ref<NonCombatSpellConversation> second = make<NonCombatSpellConversation>();
    second->rng->set_seed(1);
    second->start_bannbrecher_special(character, BannbrecherEffectService::LOCATION_SKULL_KEEP, map_data, nullptr, Vector2i(17, 36));
    second->handle_keycode(KEY_J);
    assert_eq(to_int(second->state->last_result->movement_result.get("changed_tiles"_s, -1)), 0);
    assert_eq(character->astral_energy, 40, "auch der wirkungslose zweite Spruch kostet 30 Astral"_s);
    assert_eq(character->get_ingredient_quantity(3), 0);
}

// Am Kartenrand rechnet das Original auf flachen Adressen weiter; Offsets
// ausserhalb der Karte fallen im Port weg, statt in fremden Speicher zu
// schreiben.
void TestSkullKeepBannbrecher::test_offsets_outside_the_map_are_dropped() {
    Ref<CityMapData> map_data = _map_data();
    TypedArray<Int> top_left = BannbrecherEffectService::skull_keep_offsets(map_data, Vector2i(0, 0));
    assert_true(top_left.size() < 121, "oberhalb der Karte muss abgeschnitten werden"_s);
    for (Int offset : top_left) {
        assert_true(offset >= 0 && offset < map_data->width * map_data->height);
    }
    TypedArray<Int> bottom = BannbrecherEffectService::skull_keep_offsets(map_data, Vector2i(17, 42));
    for (Int offset : bottom) {
        assert_true(offset >= 0 && offset < map_data->width * map_data->height);
    }
}

void TestSkullKeepBannbrecher::test_missing_player_position_is_reported_not_guessed() {
    Ref<CityMapData> map_data = _map_data();
    Dictionary preview =
        BannbrecherEffectService::preview_magic_order_map(map_data, BannbrecherEffectService::LOCATION_SKULL_KEEP, Vector2i(-1, -1));
    assert_false(truthy(preview.get("applicable"_s, true)));
    assert_eq(to_string(preview.get("blocked_reason"_s, ""_s)), "player_position_missing"_s);
}

static const ClassBinder<TestSkullKeepBannbrecher> binder_TestSkullKeepBannbrecher(
    "TestSkullKeepBannbrecher", "res://tests/test_skull_keep_bannbrecher.gd", [](ClassInfo& c) {
        c.test(
            "test_region_is_eleven_by_eleven_centred_on_the_player",
            &TestSkullKeepBannbrecher::test_region_is_eleven_by_eleven_centred_on_the_player);
        c.test("test_cast_at_the_entry_opens_the_barrier_row", &TestSkullKeepBannbrecher::test_cast_at_the_entry_opens_the_barrier_row);
        c.test("test_only_source_tiles_change", &TestSkullKeepBannbrecher::test_only_source_tiles_change);
        c.test(
            "test_second_cast_costs_again_and_changes_nothing",
            &TestSkullKeepBannbrecher::test_second_cast_costs_again_and_changes_nothing);
        c.test("test_offsets_outside_the_map_are_dropped", &TestSkullKeepBannbrecher::test_offsets_outside_the_map_are_dropped);
        c.test(
            "test_missing_player_position_is_reported_not_guessed",
            &TestSkullKeepBannbrecher::test_missing_player_position_is_reported_not_guessed);
    });

}  // namespace ddd
