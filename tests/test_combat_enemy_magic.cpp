// Uebersetzt aus tests/test_combat_enemy_magic.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/combat/combat_action.h"
#include "game/combat/combat_actor_state.h"
#include "game/combat/combat_map_data.h"
#include "game/combat/combat_state.h"
#include "game/combat/combat_status_effect_service.h"
#include "game/magic/spell_catalog.h"
#include "game/magic/spell_data.h"
#include "game/map/world_tile_types.h"
#include "game/world/world_encounter_data.h"

namespace ddd {

// Prueft den Gegner-Betaeubungszauber (Aufgabenstufe 3, siehe
// docs/combat_magic_analysis.md Abschnitt 9: DAEMON/FEUERECHSE/BALROG/
// ZAUBERER, special_ability_id 6/7/8/13, alle identisch behandelt).
class TestCombatEnemyMagic : public McpTestSuite {
    DDD_CLASS(TestCombatEnemyMagic, McpTestSuite)
public:
    String suite_name() override;
    Ref<RandomNumberGenerator> _rng(Int seed_value);
    Ref<WorldEncounterData> _bridge_encounter(Int enemy_count = 1);
    Ref<CombatMapData> _open_map();
    Ref<CombatState> _combat_with_caster(Int seed_value, Int intelligence = 0);
    Ref<CombatAction> _wait_action(Ref<CombatState> combat);
    void test_stun_caster_eventually_stuns_the_player();
    void test_stun_caster_never_deals_direct_damage();
    void test_high_intelligence_can_resist_indefinitely();
    void test_light_shield_blocks_the_stun_completely();
    void test_each_enemy_spell_sounds_exactly_once();
    void test_non_caster_enemy_never_stuns();
    void test_daemon_special_ability_grants_magic_ai_type();
    void test_all_four_special_ability_ids_map_to_the_same_spell();
};

String TestCombatEnemyMagic::suite_name() {
    return "combat_enemy_magic"_s;
}

Ref<RandomNumberGenerator> TestCombatEnemyMagic::_rng(Int seed_value) {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(seed_value);
    return rng;
}

Ref<WorldEncounterData> TestCombatEnemyMagic::_bridge_encounter(Int enemy_count) {
    Ref<WorldEncounterData> encounter = make<WorldEncounterData>("enemy_magic_test"_s);
    encounter->enemy_name = "Brueckentrolle"_s;
    encounter->enemy_count = enemy_count;
    encounter->terrain_id = WorldTileTypes::Id::TERRAIN_BRIDGE;
    encounter->world_position = Vector2i(70, 70);
    encounter->player_level = 1;
    encounter->travel_mode = WorldTileTypes::TravelMode::FOOT;
    return encounter;
}

Ref<CombatMapData> TestCombatEnemyMagic::_open_map() {
    Ref<CombatMapData> map_data = make<CombatMapData>();
    TypedArray<PackedInt32Array> tiles;
    for (Int _y = 0, y_end = map_data->height; _y < y_end; ++_y) {
        PackedInt32Array row;
        for (Int _x = 0, x_end = map_data->width; _x < x_end; ++_x) {
            // Tile 3 (Grasland-Grundflaeche) statt 5: Tile 5 ist zwar begehbar,
            // stoppt im Original aber jede Spieler-Geschossbahn (Z. 117, siehe
            // docs/combat_message_flow_analysis.md Abschnitt 11) und taugt daher
            // nicht als "freies Testfeld". Die echten Kampfkartenvorlagen nutzen
            // ohnehin 3/4/7 als Grundflaeche, nie 5 (CombatMapLoader._*_FILL).
            row.append(3);
        }
        tiles.append(row);
    }
    map_data->tiles = tiles;
    map_data->map_variant_id = "test_open_field"_s;
    map_data->source_type = "fixed_template"_s;
    map_data->player_spawn_candidates = array_of<Vector2i>({Vector2i(5, 5)});
    map_data->enemy_spawn_candidates = array_of<Vector2i>({Vector2i(5, 5)});
    return map_data;
}

// Baut einen Kampf mit einem einzelnen, weit entfernten (nicht
// nahkampf-benachbarten) Zauber-Gegner -- so kann nur die Magiepruefung,
// nicht der Nahkampfpfad, den Gegnerzug bestimmen.
Ref<CombatState> TestCombatEnemyMagic::_combat_with_caster(Int seed_value, Int intelligence) {
    Ref<CombatState> combat = make<CombatState>();
    [&] {
        const Ref<WorldEncounterData> part1 = _bridge_encounter(1);
        const Ref<RandomNumberGenerator> part2 = _rng(seed_value);
        return combat->initialize_from_encounter(part1, part2);
    }();
    assert_true(combat->is_ready());
    combat->map_data = _open_map();
    Ref<CharacterData> character = make<CharacterData>();
    character->character_name = "TESTHELD"_s;
    character->vitality = 99;
    character->vitality_max = 99;
    character->intelligence = intelligence;
    combat->character = character;
    combat->player_actor->position = Vector2i(5, 5);
    combat->enemy_actors[0]->position = Vector2i(9, 9);
    combat->enemy_actors[0]->magic_ai_type = "stun_caster"_s;
    combat->enemy_actors[0]->metadata.set("is_supported"_s, true);
    combat->enemy_actors[0]->metadata.set("attack_stat"_s, 0);  // kein zusaetzlicher Nahkampfangriff moeglich
    return combat;
}

Ref<CombatAction> TestCombatEnemyMagic::_wait_action(Ref<CombatState> combat) {
    Ref<CombatAction> action = make<CombatAction>();
    action->actor_instance_id = combat->player_actor->actor_instance_id;
    action->action_type = CombatAction::Type::WAIT;
    action->source_position = combat->player_actor->position;
    return action;
}

void TestCombatEnemyMagic::test_stun_caster_eventually_stuns_the_player() {
    Ref<CombatState> combat = _combat_with_caster(1, 0);  // Intelligenz 0 -> nie Widerstand
    bool found = false;
    for (Int _i = 0; _i < 200; ++_i) {
        combat->apply_player_action(_wait_action(combat));
        if (combat->character->stunned) {
            found = true;
            break;
        }
    }
    assert_true(found, "innerhalb von 200 Zuegen muss die 15%-Probe mindestens einmal auslösen"_s);
}

void TestCombatEnemyMagic::test_stun_caster_never_deals_direct_damage() {
    Ref<CombatState> combat = _combat_with_caster(1, 0);
    Int vitality_before = combat->character->vitality;
    for (Int _i = 0; _i < 200; ++_i) {
        combat->apply_player_action(_wait_action(combat));
    }
    assert_eq(combat->character->vitality, vitality_before, "der Betaeubungszauber verursacht keinen Schaden"_s);
}

void TestCombatEnemyMagic::test_high_intelligence_can_resist_indefinitely() {
    // Nicht deterministisch beweisbar (Widerstand ist selbst gewuerfelt),
    // aber mit Intelligenz 20 gegen einen FNR(20)-Wurf sehr wahrscheinlich.
    // Stattdessen wird die Widerstandslogik direkt und deterministisch
    // ueber viele Wiederholungen mit fixem Seed gegengeprueft (siehe
    // naechster Test) -- dieser Test bleibt bewusst statistisch, kleine
    // Toleranz.
    Ref<CombatState> combat = _combat_with_caster(7, 20);
    Int stunned_count = 0;
    for (Int _i = 0; _i < 50; ++_i) {
        combat->apply_player_action(_wait_action(combat));
        if (combat->character->stunned) {
            stunned_count += 1;
            CombatStatusEffectService::apply_player_stun(combat->character, 0);
        }
    }
    assert_true(stunned_count < 50, "hohe Intelligenz muss zumindest gelegentlich widerstehen"_s);
}

// Lichtschild dauert 13 Spielerzuege (Analyse Abschnitt 8) -- der Test
// bleibt bewusst innerhalb dieses Fensters (10 Zuege), da nach Ablauf
// wieder eine normale Betaeubung moeglich ist (kein unbegrenzter Schutz).
void TestCombatEnemyMagic::test_light_shield_blocks_the_stun_completely() {
    Ref<CombatState> combat = _combat_with_caster(1, 0);
    CombatStatusEffectService::apply_buff(combat->character, CombatStatusEffectService::EFFECT_LIGHT_SHIELD);
    for (Int _i = 0; _i < 10; ++_i) {
        combat->apply_player_action(_wait_action(combat));
        assert_false(combat->character->stunned, "Lichtschild muss die Betaeubung vollstaendig blockieren"_s);
    }
}

// Nr. 520: der wirkende Zauber ist EIN Ereignis -- der Wurfklang der Z. 219
// steckt mit seinem weissen Schirm schon darin.
void TestCombatEnemyMagic::test_each_enemy_spell_sounds_exactly_once() {
    for (Array setup : array_of<Array>({array({0, "world_combat_enemy_spell_hits"_s}), array({20, "world_combat_enemy_casts_spell"_s})})) {
        Ref<CombatState> combat = _combat_with_caster(1, to_int(setup[0]));
        TypedArray<String> heard;
        for (Int _i = 0; _i < 200; ++_i) {
            combat->apply_player_action(_wait_action(combat));
            heard = combat->last_enemy_turn_sound_events.filter(
                lambda(this, [=, this](String event) mutable -> bool { return event.contains("spell"_s); }));
            if (!heard.is_empty()) {
                break;
            }
        }
        assert_eq(heard, array_of<String>({setup[1].to<String>()}));
    }
}

void TestCombatEnemyMagic::test_non_caster_enemy_never_stuns() {
    Ref<CombatState> combat = _combat_with_caster(1, 0);
    combat->enemy_actors[0]->magic_ai_type = "none"_s;
    for (Int _i = 0; _i < 100; ++_i) {
        combat->apply_player_action(_wait_action(combat));
    }
    assert_false(combat->character->stunned);
}

// --- Datengetriebene Ableitung aus special_ability_id (Analyse Abschnitt 9) ---

void TestCombatEnemyMagic::test_daemon_special_ability_grants_magic_ai_type() {
    Ref<SpellData> enemy_spell = SpellCatalog::get_enemy_spell(6);  // DAEMON
    assert_true(enemy_spell != nullptr);
    assert_eq(enemy_spell->effect_type, "stun"_s);
}

void TestCombatEnemyMagic::test_all_four_special_ability_ids_map_to_the_same_spell() {
    TypedArray<Int> ids;
    for (Int special_ability_id : array_of<Int>({6, 7, 8, 13})) {
        Ref<SpellData> spell = SpellCatalog::get_enemy_spell(special_ability_id);
        assert_true(spell != nullptr);
        ids.append(spell->id);
    }
    assert_eq(ids[0], ids[1]);
    assert_eq(ids[0], ids[2]);
    assert_eq(ids[0], ids[3]);
}

static const ClassBinder<TestCombatEnemyMagic> binder_TestCombatEnemyMagic(
    "TestCombatEnemyMagic", "res://tests/test_combat_enemy_magic.gd", [](ClassInfo& c) {
        c.test("test_stun_caster_eventually_stuns_the_player", &TestCombatEnemyMagic::test_stun_caster_eventually_stuns_the_player);
        c.test("test_stun_caster_never_deals_direct_damage", &TestCombatEnemyMagic::test_stun_caster_never_deals_direct_damage);
        c.test("test_high_intelligence_can_resist_indefinitely", &TestCombatEnemyMagic::test_high_intelligence_can_resist_indefinitely);
        c.test("test_light_shield_blocks_the_stun_completely", &TestCombatEnemyMagic::test_light_shield_blocks_the_stun_completely);
        c.test("test_each_enemy_spell_sounds_exactly_once", &TestCombatEnemyMagic::test_each_enemy_spell_sounds_exactly_once);
        c.test("test_non_caster_enemy_never_stuns", &TestCombatEnemyMagic::test_non_caster_enemy_never_stuns);
        c.test("test_daemon_special_ability_grants_magic_ai_type", &TestCombatEnemyMagic::test_daemon_special_ability_grants_magic_ai_type);
        c.test(
            "test_all_four_special_ability_ids_map_to_the_same_spell",
            &TestCombatEnemyMagic::test_all_four_special_ability_ids_map_to_the_same_spell);
    });

}  // namespace ddd
