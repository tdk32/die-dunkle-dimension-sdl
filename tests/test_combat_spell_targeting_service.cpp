// Uebersetzt aus tests/test_combat_spell_targeting_service.gd
#include "tests/suite.h"

#include "game/combat/combat_actor_state.h"
#include "game/combat/combat_map_data.h"
#include "game/combat/combat_state.h"
#include "game/magic/combat_spell_targeting_service.h"
#include "game/magic/spell_catalog.h"
#include "game/magic/spell_data.h"
#include "game/magic/spell_target_result.h"
#include "game/map/world_tile_types.h"
#include "game/world/world_encounter_data.h"

namespace ddd {

// Prueft CombatSpellTargetingService (Aufgabenstufe 2, siehe
// docs/combat_magic_analysis.md Abschnitt 5). Verwendet dasselbe manuell
// gebaute, vollstaendig begehbare 11x11-Testfeld wie
// tests/test_combat_line_of_sight.gd.
class TestCombatSpellTargetingService : public McpTestSuite {
    DDD_CLASS(TestCombatSpellTargetingService, McpTestSuite)
public:
    // --- Die Reichweite des TODESBLITZes (Abweichung Nr. 259) ---------------
    //
    // `twna` Z. 114 setzt fuer JEDEN Zauber `Z=1` -- die Geschossbahn laeuft
    // dann Feld fuer Feld, bis sie ein Ziel, ein Hindernis oder den Rand
    // trifft (Z. 119 `IFZGOTO116`). **Z. 115 nimmt das fuer ZZ=5 wieder
    // zurueck:**
    //
    //   114 IFZZTHENZ=1:LD=2:HH=22:POKE51222,14:IFZZ=2THENPOKE51222,13
    //   115 IFZZ>2THENPOKE51222,10:IFZZ=5THENZ=0:HH=23:POKE51223,1
    //
    // `ZZ=5` ist der TODESBLITZ (Z. 374-377). Ohne `Z` faellt Z. 119 durch,
    // und die Bahn endet nach **einem** Feld. Steht dort kein Gegner, meldet
    // Z. 121 „DANEBEN!".
    //
    // Dieselbe Regel kennt der Port fuer den Nahkampf laengst -- der Kommentar
    // an `CombatState._apply_attack_action()` zitiert genau dieses `Z=0`. Fuer
    // den TODESBLITZ war sie nie angewandt: `docs/combat_magic_analysis.md`
    // Abschnitt 5 fuehrt ihn als „identisch zum Fernkampf".
    static constexpr Int TODESBLITZ_SPELL_ID = 15;
    static constexpr Int TODESBLITZ_MAX_RANGE = 1;
    // --- Die Geschossbahn der Zauber (Abweichung Nr. 260) -------------------
    //
    // `twna` Z. 351 laesst den Zauber durch DENSELBEN Bahncode laufen wie den
    // Angriff (Z. 110-121); Z. 114/115 setzen Zeichen und Farbe je `ZZ`:
    //
    //   ZZ=1 DONNERKEIL     Kachel 22, Farbe 14
    //   ZZ=2 GIFT U. GALLE  Kachel 22, Farbe 13
    //   ZZ=3 FEUERBALL      Kachel 22, Farbe 10
    //   ZZ=4 FLAMMENSPUR    Kachel 22, Farbe 10 -- fliegt nach dem Treffer weiter
    //   ZZ=5 TODESBLITZ     Kachel 23, Farbe  1 -- genau ein Feld (Nr. 259)
    //   --   MAG. BOMBE     Kachel 23, Farbe  7 -- kein Flug, Marker auf allen
    static const Dictionary& SPELL_PROJECTILE();

    String suite_name() override;
    Ref<RandomNumberGenerator> _rng(Int seed_value);
    Ref<WorldEncounterData> _bridge_encounter(Int enemy_count = 1);
    Ref<CombatMapData> _open_map();
    Ref<CombatState> _combat(Int enemy_count = 1);
    void test_self_target_always_resolves_to_caster();
    void test_direction_first_enemy_finds_target_along_line();
    void test_direction_first_enemy_without_target_is_blocked();
    void test_direction_first_enemy_without_direction_is_blocked();
    void test_direction_all_in_line_hits_every_enemy_in_the_line();
    void test_direction_first_enemy_stops_at_nearer_target_but_all_in_line_continues();
    void test_all_matching_enemies_only_selects_filtered_types();
    void test_all_matching_enemies_excludes_non_matching_types();
    void test_all_enemies_and_self_selects_everyone();
    void test_player_implicit_target_resolves_to_player();
    void test_missing_context_reports_error_without_crash();
    void test_todesblitz_reaches_exactly_one_field();
    void test_todesblitz_hits_the_neighbouring_field();
    void test_todesblitz_does_not_reach_the_second_field();
    void test_every_flying_spell_carries_its_marker_and_colour();
    void test_self_targeted_spells_have_no_projectile();
    void test_the_path_holds_the_cells_between_caster_and_target();
    void test_the_todesblitz_path_is_empty();
    void test_the_flammenspur_path_runs_past_the_first_hit();
};

String TestCombatSpellTargetingService::suite_name() {
    return "combat_spell_targeting_service"_s;
}

Ref<RandomNumberGenerator> TestCombatSpellTargetingService::_rng(Int seed_value) {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(seed_value);
    return rng;
}

Ref<WorldEncounterData> TestCombatSpellTargetingService::_bridge_encounter(Int enemy_count) {
    Ref<WorldEncounterData> encounter = make<WorldEncounterData>("spell_target_test"_s);
    encounter->enemy_name = "Brueckentrolle"_s;
    encounter->enemy_count = enemy_count;
    encounter->terrain_id = WorldTileTypes::Id::TERRAIN_BRIDGE;
    encounter->world_position = Vector2i(70, 70);
    encounter->player_level = 1;
    encounter->travel_mode = WorldTileTypes::TravelMode::FOOT;
    return encounter;
}

Ref<CombatMapData> TestCombatSpellTargetingService::_open_map() {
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

Ref<CombatState> TestCombatSpellTargetingService::_combat(Int enemy_count) {
    Ref<CombatState> combat = make<CombatState>();
    [&] {
        const Ref<WorldEncounterData> part1 = _bridge_encounter(enemy_count);
        const Ref<RandomNumberGenerator> part2 = _rng(1);
        return combat->initialize_from_encounter(part1, part2);
    }();
    assert_true(combat->is_ready(), "Kampf muss erfolgreich initialisiert sein"_s);
    combat->map_data = _open_map();
    combat->player_actor->position = Vector2i(5, 5);
    for (Int i = 0, i_end = combat->enemy_actors.size(); i < i_end; ++i) {
        combat->enemy_actors[i]->position = Vector2i(-1, -1);
    }
    return combat;
}

void TestCombatSpellTargetingService::test_self_target_always_resolves_to_caster() {
    Ref<CombatState> combat = _combat(0);
    Ref<SpellData> spell = SpellCatalog::get_spell(3);  // SCHUTZSCHILD
    Ref<SpellTargetResult> result = CombatSpellTargetingService::resolve(combat, spell, combat->player_actor, Vector2i::ZERO);
    assert_true(result->valid);
    assert_eq(result->selected_actor_ids, array({combat->player_actor->actor_instance_id}));
    assert_eq(result->selected_position, combat->player_actor->position);
}

void TestCombatSpellTargetingService::test_direction_first_enemy_finds_target_along_line() {
    Ref<CombatState> combat = _combat(1);
    combat->enemy_actors[0]->position = Vector2i(8, 5);
    Ref<SpellData> spell = SpellCatalog::get_spell(9);  // DONNERKEIL
    Ref<SpellTargetResult> result = CombatSpellTargetingService::resolve(combat, spell, combat->player_actor, Vector2i::RIGHT);
    assert_true(result->valid);
    assert_eq(result->selected_actor_ids, array({combat->enemy_actors[0]->actor_instance_id}));
    assert_true(result->line_of_sight_clear);
}

void TestCombatSpellTargetingService::test_direction_first_enemy_without_target_is_blocked() {
    Ref<CombatState> combat = _combat(0);
    Ref<SpellData> spell = SpellCatalog::get_spell(9);
    Ref<SpellTargetResult> result = CombatSpellTargetingService::resolve(combat, spell, combat->player_actor, Vector2i::RIGHT);
    assert_false(result->valid);
    assert_false(result->in_range);
    assert_eq(result->blocked_reason, "out_of_range"_s);
}

void TestCombatSpellTargetingService::test_direction_first_enemy_without_direction_is_blocked() {
    Ref<CombatState> combat = _combat(1);
    Ref<SpellData> spell = SpellCatalog::get_spell(9);
    Ref<SpellTargetResult> result = CombatSpellTargetingService::resolve(combat, spell, combat->player_actor, Vector2i::ZERO);
    assert_false(result->valid);
    assert_eq(result->blocked_reason, "no_direction"_s);
}

// FLAMMENSPUR (Analyse Abschnitt 5/6): trifft ALLE Gegner entlang der Linie.
void TestCombatSpellTargetingService::test_direction_all_in_line_hits_every_enemy_in_the_line() {
    Ref<CombatState> combat = _combat(3);
    combat->enemy_actors[0]->position = Vector2i(7, 5);
    combat->enemy_actors[1]->position = Vector2i(9, 5);
    combat->enemy_actors[2]->position = Vector2i(5, 8);  // nicht in der Linie
    Ref<SpellData> spell = SpellCatalog::get_spell(12);  // FLAMMENSPUR
    Ref<SpellTargetResult> result = CombatSpellTargetingService::resolve(combat, spell, combat->player_actor, Vector2i::RIGHT);
    assert_true(result->valid);
    assert_eq(result->selected_actor_ids.size(), 2);
    assert_true(result->selected_actor_ids.has(combat->enemy_actors[0]->actor_instance_id));
    assert_true(result->selected_actor_ids.has(combat->enemy_actors[1]->actor_instance_id));
    assert_false(result->selected_actor_ids.has(combat->enemy_actors[2]->actor_instance_id));
}

void TestCombatSpellTargetingService::test_direction_first_enemy_stops_at_nearer_target_but_all_in_line_continues() {
    Ref<CombatState> combat = _combat(2);
    combat->enemy_actors[0]->position = Vector2i(6, 5);
    combat->enemy_actors[1]->position = Vector2i(7, 5);
    Ref<SpellData> single_target_spell = SpellCatalog::get_spell(11);  // FEUERBALL
    Ref<SpellTargetResult> single_result =
        CombatSpellTargetingService::resolve(combat, single_target_spell, combat->player_actor, Vector2i::RIGHT);
    assert_eq(single_result->selected_actor_ids.size(), 1);
    Ref<SpellData> line_spell = SpellCatalog::get_spell(12);  // FLAMMENSPUR
    Ref<SpellTargetResult> line_result = CombatSpellTargetingService::resolve(combat, line_spell, combat->player_actor, Vector2i::RIGHT);
    assert_eq(line_result->selected_actor_ids.size(), 2);
}

// TOTENBANN (Analyse Abschnitt 5/12): nur passende Original-Gegnertypen.
void TestCombatSpellTargetingService::test_all_matching_enemies_only_selects_filtered_types() {
    Ref<CombatState> combat = _combat(2);
    combat->enemy_actors[0]->original_enemy_id = 28;  // ZOMBIE
    combat->enemy_actors[0]->position = Vector2i(3, 3);
    combat->enemy_actors[1]->original_enemy_id = 22;  // kein TOTENBANN-Zieltyp in dieser Testliste (siehe unten)
    combat->enemy_actors[1]->position = Vector2i(4, 4);
    Ref<SpellData> spell = SpellCatalog::get_spell(8);  // TOTENBANN
    Ref<SpellTargetResult> result = CombatSpellTargetingService::resolve(combat, spell, combat->player_actor, Vector2i::ZERO);
    assert_true(result->valid);
    assert_true(result->selected_actor_ids.has(combat->enemy_actors[0]->actor_instance_id));
    assert_true(
        result->selected_actor_ids.has(combat->enemy_actors[1]->actor_instance_id),
        "TROLL (22) ist ebenfalls in der TOTENBANN-Liste enthalten"_s);
}

void TestCombatSpellTargetingService::test_all_matching_enemies_excludes_non_matching_types() {
    Ref<CombatState> combat = _combat(1);
    combat->enemy_actors[0]->original_enemy_id = 19;  // GOBLIN, nicht in TOTENBANN-Liste
    combat->enemy_actors[0]->position = Vector2i(3, 3);
    Ref<SpellData> spell = SpellCatalog::get_spell(8);
    Ref<SpellTargetResult> result = CombatSpellTargetingService::resolve(combat, spell, combat->player_actor, Vector2i::ZERO);
    assert_true(result->valid);
    assert_true(result->selected_actor_ids.is_empty());
    assert_eq(result->blocked_reason, "no_target_found"_s);
}

void TestCombatSpellTargetingService::test_all_enemies_and_self_selects_everyone() {
    Ref<CombatState> combat = _combat(2);
    combat->enemy_actors[0]->position = Vector2i(3, 3);
    combat->enemy_actors[1]->position = Vector2i(4, 4);
    Ref<SpellData> spell = SpellCatalog::get_spell(16);  // MAG. BOMBE
    Ref<SpellTargetResult> result = CombatSpellTargetingService::resolve(combat, spell, combat->player_actor, Vector2i::ZERO);
    assert_true(result->valid);
    assert_eq(result->selected_actor_ids.size(), 3);
    assert_true(result->selected_actor_ids.has(combat->player_actor->actor_instance_id));
}

void TestCombatSpellTargetingService::test_player_implicit_target_resolves_to_player() {
    Ref<CombatState> combat = _combat(0);
    Ref<SpellData> spell = SpellCatalog::get_spell(100);  // Gegnerzauber
    Ref<SpellTargetResult> result = CombatSpellTargetingService::resolve(combat, spell, combat->player_actor, Vector2i::ZERO);
    assert_true(result->valid);
    assert_eq(result->selected_actor_ids, array({combat->player_actor->actor_instance_id}));
}

void TestCombatSpellTargetingService::test_missing_context_reports_error_without_crash() {
    Ref<SpellTargetResult> result = CombatSpellTargetingService::resolve(nullptr, nullptr, nullptr, Vector2i::ZERO);
    assert_false(result->valid);
    assert_false(result->errors.is_empty());
}

void TestCombatSpellTargetingService::test_todesblitz_reaches_exactly_one_field() {
    Ref<SpellData> spell = SpellCatalog::get_spell(TODESBLITZ_SPELL_ID);
    assert_true(spell != nullptr, "TODESBLITZ fehlt im Katalog"_s);
    assert_eq(spell->maximum_range, TODESBLITZ_MAX_RANGE, "twna Z. 115 `IFZZ=5THENZ=0` -- die Bahn endet nach einem Feld"_s);
    // Bewegliches Pruefmass: die anderen Richtungszauber reichen weiter.
    for (Int other_id : array_of<Int>({9, 10, 11})) {
        Ref<SpellData> other = SpellCatalog::get_spell(other_id);
        assert_true(other != nullptr, "Zauber %d fehlt"_s % other_id);
        assert_eq(other->maximum_range, -1, "Zauber %d hat `Z=1` und laeuft bis Rand oder Hindernis"_s % other_id);
    }
}

void TestCombatSpellTargetingService::test_todesblitz_hits_the_neighbouring_field() {
    Ref<CombatState> combat = _combat(1);
    combat->enemy_actors[0]->position = Vector2i(6, 5);
    Ref<SpellData> spell = SpellCatalog::get_spell(TODESBLITZ_SPELL_ID);
    Ref<SpellTargetResult> result = CombatSpellTargetingService::resolve(combat, spell, combat->player_actor, Vector2i::RIGHT);
    assert_true(result->valid, "der Gegner steht direkt daneben"_s);
    assert_eq(result->selected_actor_ids, array({combat->enemy_actors[0]->actor_instance_id}));
}

// **Der Kern der Abweichung.** Zwei Felder weiter traf der Port bis zum
// 2026-09-05 noch; das Original meldet „DANEBEN!".
void TestCombatSpellTargetingService::test_todesblitz_does_not_reach_the_second_field() {
    Ref<CombatState> combat = _combat(1);
    combat->enemy_actors[0]->position = Vector2i(7, 5);
    Ref<SpellData> spell = SpellCatalog::get_spell(TODESBLITZ_SPELL_ID);
    Ref<SpellTargetResult> result = CombatSpellTargetingService::resolve(combat, spell, combat->player_actor, Vector2i::RIGHT);
    assert_false(result->valid, "twna Z. 115 -- zwei Felder sind ausser Reichweite"_s);
    assert_false(result->in_range);
    assert_eq(result->blocked_reason, "out_of_range"_s);
    // Und die Gegenprobe: derselbe Gegner ist fuer DONNERKEIL erreichbar.
    Ref<SpellData> donnerkeil = SpellCatalog::get_spell(9);
    Ref<SpellTargetResult> reachable = CombatSpellTargetingService::resolve(combat, donnerkeil, combat->player_actor, Vector2i::RIGHT);
    assert_true(reachable->valid, "DONNERKEIL hat `Z=1` und trifft ihn"_s);
}

const Dictionary& TestCombatSpellTargetingService::SPELL_PROJECTILE() {
    static const Dictionary value = dict(
        {{9, array_of<Int>({22, 14})},
         {10, array_of<Int>({22, 13})},
         {11, array_of<Int>({22, 10})},
         {12, array_of<Int>({22, 10})},
         {15, array_of<Int>({23, 1})},
         {16, array_of<Int>({23, 7})}});
    return value;
}

void TestCombatSpellTargetingService::test_every_flying_spell_carries_its_marker_and_colour() {
    for (Variant spell_id : SPELL_PROJECTILE().keys()) {
        Ref<SpellData> spell = SpellCatalog::get_spell(to_int(spell_id));
        assert_true(spell != nullptr, "Zauber %d fehlt"_s % spell_id);
        Array expected = SPELL_PROJECTILE()[spell_id].to<TypedArray<Int>>();
        assert_eq(spell->projectile_graphic_id, to_int(expected[0]), "Zauber %d -- twna Z. 114/115 setzen die Kachel"_s % spell_id);
        assert_eq(spell->projectile_color_index, to_int(expected[1]), "Zauber %d -- twna Z. 114/115 setzen die Farbe"_s % spell_id);
    }
}

// Bewegliches Pruefmass: die Selbstzauber fliegen NICHT. Ohne diese Zeile
// waere der Test oben auch fuer einen Bau gruen, der jedem Zauber eine
// Bahn gibt.
void TestCombatSpellTargetingService::test_self_targeted_spells_have_no_projectile() {
    for (Int spell_id : array_of<Int>({1, 2, 3, 4, 6, 7, 14})) {
        Ref<SpellData> spell = SpellCatalog::get_spell(spell_id);
        assert_true(spell != nullptr, "Zauber %d fehlt"_s % spell_id);
        assert_eq(spell->projectile_graphic_id, -1, "Zauber %d fliegt nicht"_s % spell_id);
        assert_eq(spell->projectile_color_index, -1, "Zauber %d fliegt nicht"_s % spell_id);
    }
}

// Die Zwischenfelder, ohne Start- und ohne Zielfeld.
void TestCombatSpellTargetingService::test_the_path_holds_the_cells_between_caster_and_target() {
    Ref<CombatState> combat = _combat(1);
    combat->enemy_actors[0]->position = Vector2i(8, 5);
    Ref<SpellData> spell = SpellCatalog::get_spell(9);  // DONNERKEIL
    Ref<SpellTargetResult> result = CombatSpellTargetingService::resolve(combat, spell, combat->player_actor, Vector2i::RIGHT);
    assert_true(result->valid);
    assert_eq(
        result->path, array_of<Vector2i>({Vector2i(6, 5), Vector2i(7, 5)}),
        "das Startfeld (5,5) und das Zielfeld (8,5) gehoeren nicht dazu"_s);
}

// Der TODESBLITZ hat keine Zwischenfelder -- sein Ziel liegt direkt daneben.
void TestCombatSpellTargetingService::test_the_todesblitz_path_is_empty() {
    Ref<CombatState> combat = _combat(1);
    combat->enemy_actors[0]->position = Vector2i(6, 5);
    Ref<SpellData> spell = SpellCatalog::get_spell(15);
    Ref<SpellTargetResult> result = CombatSpellTargetingService::resolve(combat, spell, combat->player_actor, Vector2i::RIGHT);
    assert_true(result->valid);
    assert_eq(result->path.size(), 0, "ein Feld weit heisst: kein Zwischenfeld"_s);
}

// FLAMMENSPUR sammelt die Felder ueber ALLE Treffer hinweg (Z. 120
// `IFZZ=4GOTO116`), nicht nur bis zum ersten.
void TestCombatSpellTargetingService::test_the_flammenspur_path_runs_past_the_first_hit() {
    Ref<CombatState> combat = _combat(2);
    combat->enemy_actors[0]->position = Vector2i(7, 5);
    combat->enemy_actors[1]->position = Vector2i(9, 5);
    Ref<SpellData> spell = SpellCatalog::get_spell(12);
    Ref<SpellTargetResult> result = CombatSpellTargetingService::resolve(combat, spell, combat->player_actor, Vector2i::RIGHT);
    assert_true(result->valid);
    assert_eq(result->selected_actor_ids.size(), 2, "beide Gegner stehen in der Linie"_s);
    // (6,5) vor dem ersten Treffer und (8,5) zwischen den beiden.
    assert_true(result->path.has(Vector2i(6, 5)), "das Feld vor dem ersten Gegner"_s);
    assert_true(result->path.has(Vector2i(8, 5)), "das Feld zwischen beiden Gegnern"_s);
    assert_true(result->path.has(Vector2i(7, 5)), "auch das Feld des Getroffenen -- sie fliegt hindurch"_s);
    assert_eq(result->path[-1], Vector2i(10, 5), "bis an den Rand, Nr. 435"_s);
}

static const ClassBinder<TestCombatSpellTargetingService> binder_TestCombatSpellTargetingService(
    "TestCombatSpellTargetingService", "res://tests/test_combat_spell_targeting_service.gd", [](ClassInfo& c) {
        c.test("test_self_target_always_resolves_to_caster", &TestCombatSpellTargetingService::test_self_target_always_resolves_to_caster);
        c.test(
            "test_direction_first_enemy_finds_target_along_line",
            &TestCombatSpellTargetingService::test_direction_first_enemy_finds_target_along_line);
        c.test(
            "test_direction_first_enemy_without_target_is_blocked",
            &TestCombatSpellTargetingService::test_direction_first_enemy_without_target_is_blocked);
        c.test(
            "test_direction_first_enemy_without_direction_is_blocked",
            &TestCombatSpellTargetingService::test_direction_first_enemy_without_direction_is_blocked);
        c.test(
            "test_direction_all_in_line_hits_every_enemy_in_the_line",
            &TestCombatSpellTargetingService::test_direction_all_in_line_hits_every_enemy_in_the_line);
        c.test(
            "test_direction_first_enemy_stops_at_nearer_target_but_all_in_line_continues",
            &TestCombatSpellTargetingService::test_direction_first_enemy_stops_at_nearer_target_but_all_in_line_continues);
        c.test(
            "test_all_matching_enemies_only_selects_filtered_types",
            &TestCombatSpellTargetingService::test_all_matching_enemies_only_selects_filtered_types);
        c.test(
            "test_all_matching_enemies_excludes_non_matching_types",
            &TestCombatSpellTargetingService::test_all_matching_enemies_excludes_non_matching_types);
        c.test("test_all_enemies_and_self_selects_everyone", &TestCombatSpellTargetingService::test_all_enemies_and_self_selects_everyone);
        c.test(
            "test_player_implicit_target_resolves_to_player",
            &TestCombatSpellTargetingService::test_player_implicit_target_resolves_to_player);
        c.test(
            "test_missing_context_reports_error_without_crash",
            &TestCombatSpellTargetingService::test_missing_context_reports_error_without_crash);
        c.test("test_todesblitz_reaches_exactly_one_field", &TestCombatSpellTargetingService::test_todesblitz_reaches_exactly_one_field);
        c.test(
            "test_todesblitz_hits_the_neighbouring_field", &TestCombatSpellTargetingService::test_todesblitz_hits_the_neighbouring_field);
        c.test(
            "test_todesblitz_does_not_reach_the_second_field",
            &TestCombatSpellTargetingService::test_todesblitz_does_not_reach_the_second_field);
        c.test(
            "test_every_flying_spell_carries_its_marker_and_colour",
            &TestCombatSpellTargetingService::test_every_flying_spell_carries_its_marker_and_colour);
        c.test(
            "test_self_targeted_spells_have_no_projectile", &TestCombatSpellTargetingService::test_self_targeted_spells_have_no_projectile);
        c.test(
            "test_the_path_holds_the_cells_between_caster_and_target",
            &TestCombatSpellTargetingService::test_the_path_holds_the_cells_between_caster_and_target);
        c.test("test_the_todesblitz_path_is_empty", &TestCombatSpellTargetingService::test_the_todesblitz_path_is_empty);
        c.test(
            "test_the_flammenspur_path_runs_past_the_first_hit",
            &TestCombatSpellTargetingService::test_the_flammenspur_path_runs_past_the_first_hit);
    });

}  // namespace ddd
