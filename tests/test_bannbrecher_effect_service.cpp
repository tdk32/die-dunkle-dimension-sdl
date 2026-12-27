// Uebersetzt aus tests/test_bannbrecher_effect_service.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/cities/city_map_data.h"
#include "game/cities/city_map_loader.h"
#include "game/magic/bannbrecher_effect_service.h"
#include "game/magic/spell_cast_quote.h"
#include "game/magic/spell_cast_request.h"
#include "game/magic/spell_cast_result.h"
#include "game/magic/spell_casting_service.h"

namespace ddd {

class TestBannbrecherEffectService : public McpTestSuite {
    DDD_CLASS(TestBannbrecherEffectService, McpTestSuite)
public:
    String suite_name() override;
    void test_white_circle_original_memory_range_changes_only_zero_tiles();
    void test_the_removed_wall_becomes_walkable_on_the_real_maps();
    void test_unknown_location_is_not_applicable();
    Ref<CharacterData> _bannbrecher_character(Int astral = 100);
    Ref<SpellCastRequest> _magic_order_request();
    void test_the_special_location_uses_its_own_wording();
    void test_the_special_location_checks_astral_before_the_ingredients();
    void test_a_block_at_the_special_location_costs_nothing();
    void test_the_special_location_concentrates_without_naming_the_spell();
    void test_the_special_location_rolls_against_charisma();
};

String TestBannbrecherEffectService::suite_name() {
    return "bannbrecher_effect_service"_s;
}

void TestBannbrecherEffectService::test_white_circle_original_memory_range_changes_only_zero_tiles() {
    Ref<CityMapData> map_data = make<CityMapData>();
    map_data->city_id = "white_circle"_s;
    map_data->width = 35;
    map_data->height = 35;
    for (Int _y = 0; _y < 35; ++_y) {
        PackedInt32Array row;
        for (Int _x = 0; _x < 35; ++_x) {
            row.append(1);
        }
        map_data->tiles.append(row);
    }
    for (Int offset = 118; offset < 127; ++offset) {
        map_data->tiles[idiv(offset, map_data->width)].set(imod(offset, map_data->width), 0);  // offsets 118..126
    }
    map_data->tiles[3].set(12, 0);  // offset 117, ausserhalb
    Dictionary result = BannbrecherEffectService::apply_to_magic_order_map(map_data, "white_circle"_s);
    assert_true(truthy(result.get("applicable"_s, false)));
    assert_eq(to_int(result.get("changed_tiles"_s, -1)), 9);
    assert_eq(map_data->tiles[3][13], 11);
    assert_eq(map_data->tiles[3][21], 11);
    assert_eq(map_data->tiles[3][12], 0);
}

// Nr. 370: die weggezauberte Mauer muss auch begehbar werden. Bis zum
// 2026-12-25 blieb Garthim deshalb unerreichbar.
void TestBannbrecherEffectService::test_the_removed_wall_becomes_walkable_on_the_real_maps() {
    for (TypedArray<String> entry : array_of<TypedArray<String>>(
             {array_of<String>({"white_circle"_s, "res://data/magic_orders/white_circle.json"_s}),
              array_of<String>({"black_tower"_s, "res://data/magic_orders/black_tower.json"_s}),
              array_of<String>({"skull_keep"_s, "res://data/skull_keep/skull_keep.json"_s})})) {
        Ref<CityMapData> map_data = make<CityMapLoader>()->load_path(entry[1]);
        Vector2i wall = Vector2i(-1, -1);
        for (Int y = 0, y_end = map_data->height; y < y_end; ++y) {
            for (Int x = 0, x_end = map_data->width; x < x_end; ++x) {
                if (wall.x < 0 && map_data->tiles[y][x] == 0 && (entry[0] == "skull_keep"_s || y == 5)) {
                    wall = Vector2i(x, y);
                }
            }
        }
        assert_true(wall.x >= 0, "%s: keine Mauerkachel"_s % entry[0]);
        assert_false(map_data->is_walkable(wall), "%s: vorher gesperrt"_s % entry[0]);
        BannbrecherEffectService::apply_to_magic_order_map(map_data, entry[0], nullptr, wall);
        assert_eq(map_data->get_tile(wall), 11, entry[0]);
        assert_true(map_data->is_walkable(wall), "%s %s bleibt gesperrt"_s % array({entry[0], wall}));
    }
}

void TestBannbrecherEffectService::test_unknown_location_is_not_applicable() {
    Dictionary result = BannbrecherEffectService::apply_to_magic_order_map(make<CityMapData>(), "stadt"_s);
    assert_false(truthy(result.get("applicable"_s, true)));
}

// --- Der Sonderort hat eine EIGENE Zauberroutine ---

Ref<CharacterData> TestBannbrecherEffectService::_bannbrecher_character(Int astral) {
    Ref<CharacterData> character = make<CharacterData>();
    character->known_spell_ids = array_of<Int>({5});
    character->astral_energy = astral;
    character->astral_energy_max = 100;
    character->charisma = 21;
    for (Int ingredient_id = 0; ingredient_id < 8; ++ingredient_id) {
        character->set_ingredient_quantity(ingredient_id, 2);
    }
    return character;
}

Ref<SpellCastRequest> TestBannbrecherEffectService::_magic_order_request() {
    Ref<SpellCastRequest> request = make<SpellCastRequest>();
    request->spell_id = 5;
    request->usage_context = SpellCastingService::CONTEXT_MAGIC_ORDER;
    request->special_location_id = BannbrecherEffectService::LOCATION_WHITE_CIRCLE;
    return request;
}

// `twnk`/`twnl`/`twnq` Z. 3006-3010 haben eigene Worte -- sie stammen nicht
// aus dem allgemeinen Zaubermenue (Z. 291/4000) und duerfen nicht dessen
// Meldungen erben.
void TestBannbrecherEffectService::test_the_special_location_uses_its_own_wording() {
    Ref<CharacterData> unknowing = _bannbrecher_character();
    unknowing->known_spell_ids = TypedArray<Int>();
    assert_eq(
        SpellCastingService::quote(_magic_order_request(), unknowing)->messages, array_of<String>({"DU KANNST DEN"_s, "SPRUCH NICHT!"_s}));
    Ref<CharacterData> poor = _bannbrecher_character(29);
    assert_eq(SpellCastingService::quote(_magic_order_request(), poor)->messages, array_of<String>({"ZU WENIG"_s, "ASTRALENERGIE!"_s}));
    Ref<CharacterData> empty_handed = _bannbrecher_character();
    empty_handed->set_ingredient_quantity(5, 0);
    assert_eq(SpellCastingService::quote(_magic_order_request(), empty_handed)->messages, array_of<String>({"ZU WENIG ZUTATEN"_s}));
}

// Z. 3008 steht VOR Z. 3010 -- am Sonderort entscheidet das Astral zuerst.
// Im allgemeinen Zaubermenue ist es umgekehrt (Z. 297/4044 vor Z. 303/4085).
void TestBannbrecherEffectService::test_the_special_location_checks_astral_before_the_ingredients() {
    Ref<CharacterData> character = _bannbrecher_character(29);
    character->set_ingredient_quantity(5, 0);
    assert_eq(SpellCastingService::quote(_magic_order_request(), character)->blocked_reason, "insufficient_astral"_s);
}

// Z. 3012/3014 ziehen erst ab, NACHDEM beide Pruefungen bestanden sind: ein
// Abbruch am Sonderort kostet nichts. Das allgemeine Zaubermenue verbraucht
// dagegen schon in Z. 4047 (siehe test_non_combat_spell_conversation).
void TestBannbrecherEffectService::test_a_block_at_the_special_location_costs_nothing() {
    Ref<CharacterData> character = _bannbrecher_character(29);
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(5);
    Ref<SpellCastResult> result = SpellCastingService::begin_cast(_magic_order_request(), character, rng);
    assert_eq(result->blocked_reason, "insufficient_astral"_s);
    assert_eq(character->astral_energy, 29);
    assert_eq(character->get_ingredient_quantity(4), 2, "die Zutaten bleiben liegen"_s);
}

// Z. 3016 druckt die Konzentrationsmeldung, aber KEINE Zaubernamenszeile --
// Z. 3000-3002 nennt den Bannbrecher im Fliesstext.
void TestBannbrecherEffectService::test_the_special_location_concentrates_without_naming_the_spell() {
    Ref<CharacterData> character = _bannbrecher_character();
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(5);
    Ref<SpellCastResult> result = SpellCastingService::begin_cast(_magic_order_request(), character, rng);
    assert_true(result->success, result->blocked_reason);
    assert_eq(result->messages, array_of<String>({"DU KONZENTRIERST"_s, "DICH..."_s, "ES GELINGT!"_s}));
}

// Nr. 527: `twnk`/`twnl`/`twnq` Z. 3018 `IFRND(TI)*20+1>CHTHEN "GELINGT
// NICHT!"`. Der Wurf ist hier ungerundet, bei CHARME 10 gelingen also neun
// von zwanzig Wuerfen und nicht zehn. Bezahlt ist in beiden Faellen.
void TestBannbrecherEffectService::test_the_special_location_rolls_against_charisma() {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(527);
    Dictionary outcomes;
    for (Int _attempt = 0; _attempt < 400; ++_attempt) {
        Ref<CharacterData> character = _bannbrecher_character();
        character->charisma = 10;
        Ref<SpellCastResult> result = SpellCastingService::begin_cast(_magic_order_request(), character, rng);
        Int roll = result->rng_values[0];
        assert_eq(result->success, roll < 10, "Wurf %d"_s % roll);
        assert_eq(result->messages.back(), roll < 10 ? "ES GELINGT!"_s : "GELINGT NICHT!"_s);
        assert_eq(character->astral_energy, 70, "die Astralpunkte sind in jedem Fall weg"_s);
        outcomes.set(result->success, true);
    }
    assert_eq(outcomes.size(), 2, "beide Ausgaenge kommen vor"_s);
}

static const ClassBinder<TestBannbrecherEffectService> binder_TestBannbrecherEffectService(
    "TestBannbrecherEffectService", "res://tests/test_bannbrecher_effect_service.gd", [](ClassInfo& c) {
        c.test(
            "test_white_circle_original_memory_range_changes_only_zero_tiles",
            &TestBannbrecherEffectService::test_white_circle_original_memory_range_changes_only_zero_tiles);
        c.test(
            "test_the_removed_wall_becomes_walkable_on_the_real_maps",
            &TestBannbrecherEffectService::test_the_removed_wall_becomes_walkable_on_the_real_maps);
        c.test("test_unknown_location_is_not_applicable", &TestBannbrecherEffectService::test_unknown_location_is_not_applicable);
        c.test(
            "test_the_special_location_uses_its_own_wording",
            &TestBannbrecherEffectService::test_the_special_location_uses_its_own_wording);
        c.test(
            "test_the_special_location_checks_astral_before_the_ingredients",
            &TestBannbrecherEffectService::test_the_special_location_checks_astral_before_the_ingredients);
        c.test(
            "test_a_block_at_the_special_location_costs_nothing",
            &TestBannbrecherEffectService::test_a_block_at_the_special_location_costs_nothing);
        c.test(
            "test_the_special_location_concentrates_without_naming_the_spell",
            &TestBannbrecherEffectService::test_the_special_location_concentrates_without_naming_the_spell);
        c.test(
            "test_the_special_location_rolls_against_charisma",
            &TestBannbrecherEffectService::test_the_special_location_rolls_against_charisma);
    });

}  // namespace ddd
