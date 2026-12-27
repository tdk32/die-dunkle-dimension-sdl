// Uebersetzt aus tests/test_world_monster_service.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/combat/combat_enemy_stats.h"
#include "game/core/game_state.h"
#include "game/map/map_data.h"
#include "game/savegame/save_game_data.h"
#include "game/savegame/save_game_restore_service.h"
#include "game/savegame/save_game_snapshot_service.h"
#include "game/world/world_monster_service.h"
#include "game/world/world_monster_slot.h"
#include "game/world/world_monster_state.h"

namespace ddd {

// Wandernde Weltkarten-Gegner (siehe
// docs/world_map_monster_pursuit_analysis.md). Alle Erwartungswerte stammen
// aus dem Assembler-Listing `ddd.asmb.asm` und wurden am 2026-08-06 live in
// VICE gegengeprueft (Analyse Abschnitt 10) -- die drei gestaffelten
// Reichweiten sind der Kern und deshalb einzeln festgenagelt.
class TestWorldMonsterService : public McpTestSuite {
    DDD_CLASS(TestWorldMonsterService, McpTestSuite)
public:
    static constexpr Int GRASSLAND = 3;
    static constexpr Int WATER_DEEP = 0;
    static constexpr Int MOUNTAIN = 9;
    static constexpr Int LAVA = 10;
    // --- Stufenabhaengiger Zeitfilter (ddd.twna.prg Z. 0-2) ---
    //
    // Das Original rechnet die Spawnmaske beim Betreten der Weltkarte aus der
    // Charakterstufe und schreibt sie per `POKE5797` in das Operandenbyte des
    // `and #$xx` in `l16A1`. Live in VICE nachgewiesen: im Speicher stand
    // `29 80`, obwohl `ddd.asmb.prg` `29 F0` enthaelt.
    //
    //   0 GOSUB471:K=.:J=INT((SU-1)/3.3):IFJTHENFORI=1TOJ:K=K+2^(8-I):NEXT
    //   1 POKE5797,KAND240:IFSU>17THENPOKE5797,224:IFSU=21THENPOKE5797,192
    //   2 IFSU=1THENPOKE5797,128
    static const Dictionary& ORIGINAL_SPAWN_MASKS();

    String suite_name() override;
    Ref<MapData> _grass_map(Int size = 60);
    Ref<CharacterData> _character(Int level = 20);
    Ref<RandomNumberGenerator> _rng(Int seed_value = 1);
    Ref<WorldMonsterState> _state_with(Int enemy_index, Vector2i offset, Int movement_type = 0);
    void test_state_has_exactly_ten_slots();
    void test_tile_id_is_enemy_index_plus_32();
    void test_pursuit_moves_one_field_diagonally_towards_the_player();
    void test_pursuit_steps_only_on_the_axis_that_differs();
    void test_monsters_block_each_other();
    void test_monster_inside_pursuit_range_moves();
    void test_monster_beyond_pursuit_range_freezes_but_survives();
    void test_monster_at_distance_fifteen_survives();
    void test_monster_at_distance_sixteen_is_removed();
    void test_only_slots_within_five_fields_are_visible();
    void test_the_lowest_slot_is_drawn_last();
    void test_movement_terrain_rules_match_the_original();
    void test_spawn_terrain_rules_are_stricter_than_movement();
    void test_water_monster_makes_no_progress_over_land();
    void test_water_monster_reaches_the_player_from_the_shore();
    void test_contact_is_reported_when_a_monster_reaches_the_player();
    void test_contact_slot_is_cleared_before_the_next_contact_check();
    void test_spawn_places_a_monster_on_the_edge_of_the_visible_window();
    void test_spawn_respects_the_minimum_level_gate();
    void test_no_spawn_when_all_slots_are_taken();
    void test_state_survives_a_serialisation_round_trip();
    void test_monsters_are_written_to_the_save_game_and_restored();
    void test_old_save_games_without_monsters_load_into_an_empty_state();
    void test_spawn_mask_matches_the_original_poke_table();
    void test_spawn_denominator_follows_the_mask_bits();
    void test_levels_two_to_four_attempt_a_spawn_every_single_turn();
    void test_the_old_fixed_sixteenth_only_holds_for_levels_fifteen_to_seventeen();
    void test_session_start_freezes_the_rate_of_the_current_level();
    void test_levelling_up_mid_session_does_not_change_the_rate();
    void test_re_entering_the_world_map_picks_up_the_new_level();
    void test_an_uninitialised_state_falls_back_to_the_current_level();
    void test_the_frozen_rate_is_not_serialised();
    void test_player_step_shifts_every_offset_against_the_direction();
    void test_player_step_leaves_free_slots_untouched();
    void test_a_frozen_monster_keeps_its_world_position_while_the_player_walks();
    void test_a_pursuer_closes_in_by_its_own_step_not_by_the_players();
    void test_the_water_counter_cell_above_the_view_lets_land_monsters_pass_by_chance();
};

String TestWorldMonsterService::suite_name() {
    return "world_monster_service"_s;
}

// Gleichfoermige Graslandkarte: Landgegner koennen sich ueberall bewegen,
// damit die Tests die REICHWEITEN pruefen und nicht das Terrain.
Ref<MapData> TestWorldMonsterService::_grass_map(Int size) {
    TypedArray<PackedInt32Array> tiles;
    for (Int _y = 0, y_end = size; _y < y_end; ++_y) {
        PackedInt32Array row;
        for (Int _x = 0, x_end = size; _x < x_end; ++_x) {
            row.append(GRASSLAND);
        }
        tiles.append(row);
    }
    return make<MapData>(size, size, tiles);
}

Ref<CharacterData> TestWorldMonsterService::_character(Int level) {
    Ref<CharacterData> character = make<CharacterData>();
    character->character_name = "TESTHELD"_s;
    character->level = level;
    return character;
}

Ref<RandomNumberGenerator> TestWorldMonsterService::_rng(Int seed_value) {
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(seed_value);
    return rng;
}

Ref<WorldMonsterState> TestWorldMonsterService::_state_with(Int enemy_index, Vector2i offset, Int movement_type) {
    Ref<WorldMonsterState> state = make<WorldMonsterState>();
    Ref<WorldMonsterSlot> slot = state->slots[0];
    slot->enemy_index = enemy_index;
    slot->movement_type = movement_type;
    slot->offset = offset;
    return state;
}

// --- Struktur ---

void TestWorldMonsterService::test_state_has_exactly_ten_slots() {
    // "Kein freier Platz = kein Spawn" ist eine Spielregel, keine
    // Implementierungsgrenze -- deshalb fest verankert.
    Ref<WorldMonsterState> state = make<WorldMonsterState>();
    assert_eq(state->slots.size(), 10);
    assert_eq(WorldMonsterService::SLOT_COUNT, 10);
    assert_eq(state->active_count(), 0);
}

void TestWorldMonsterService::test_tile_id_is_enemy_index_plus_32() {
    // Original `l16A1` (`txa : adc #$20`) und Kampfstart `K=PEEK(892)-32`.
    Ref<WorldMonsterState> state = _state_with(20, Vector2i(1, 0));
    assert_eq(state->slots[0]->tile_id(), 52);
    assert_eq(WorldMonsterService::TILE_ID_OFFSET, 32);
}

// --- Verfolgung ---

void TestWorldMonsterService::test_pursuit_moves_one_field_diagonally_towards_the_player() {
    Ref<WorldMonsterState> state = _state_with(20, Vector2i(3, 2));
    [&] {
        const Ref<WorldMonsterState> part1 = state;
        const Ref<MapData> part2 = _grass_map();
        const Vector2i part3 = Vector2i(30, 30);
        const Ref<CharacterData> part4 = _character();
        const Ref<RandomNumberGenerator> part5 = _rng();
        return WorldMonsterService::advance(part1, part2, part3, part4, part5);
    }();
    assert_eq(state->slots[0]->offset, Vector2i(2, 1), "je Achse hoechstens ein Feld, Diagonale erlaubt"_s);
}

void TestWorldMonsterService::test_pursuit_steps_only_on_the_axis_that_differs() {
    Ref<WorldMonsterState> state = _state_with(20, Vector2i(4, 0));
    [&] {
        const Ref<WorldMonsterState> part1 = state;
        const Ref<MapData> part2 = _grass_map();
        const Vector2i part3 = Vector2i(30, 30);
        const Ref<CharacterData> part4 = _character();
        const Ref<RandomNumberGenerator> part5 = _rng();
        return WorldMonsterService::advance(part1, part2, part3, part4, part5);
    }();
    assert_eq(state->slots[0]->offset, Vector2i(3, 0));
}

void TestWorldMonsterService::test_monsters_block_each_other() {
    // `l15DA`/`l15E2`: das Zielfeld muss auch von anderen Gegnern frei sein.
    // Nr. 422b: das Original zieht von Platz 10 nach Platz 1 -- der hintere
    // Platz ist zuerst dran und trifft den vorderen noch an seinem alten Feld.
    Ref<WorldMonsterState> state = make<WorldMonsterState>();
    state->slots[1]->enemy_index = 20;
    state->slots[1]->offset = Vector2i(2, 0);
    // Blockiert das Diagonal-/X-Ziel (1,0) UND das Y-Ziel bleibt (2,0) selbst.
    state->slots[0]->enemy_index = 21;
    state->slots[0]->offset = Vector2i(1, 0);
    [&] {
        const Ref<WorldMonsterState> part1 = state;
        const Ref<MapData> part2 = _grass_map();
        const Vector2i part3 = Vector2i(30, 30);
        const Ref<CharacterData> part4 = _character();
        const Ref<RandomNumberGenerator> part5 = _rng();
        return WorldMonsterService::advance(part1, part2, part3, part4, part5);
    }();
    assert_eq(state->slots[1]->offset, Vector2i(2, 0), "blockierter Gegner bleibt stehen"_s);
}

// --- Die drei gestaffelten Reichweiten (Kernbefund) ---

void TestWorldMonsterService::test_monster_inside_pursuit_range_moves() {
    // Live-VICE-Gegenprobe: dx=6 wandert.
    Ref<WorldMonsterState> state = _state_with(20, Vector2i(6, 0));
    [&] {
        const Ref<WorldMonsterState> part1 = state;
        const Ref<MapData> part2 = _grass_map();
        const Vector2i part3 = Vector2i(30, 30);
        const Ref<CharacterData> part4 = _character();
        const Ref<RandomNumberGenerator> part5 = _rng();
        return WorldMonsterService::advance(part1, part2, part3, part4, part5);
    }();
    assert_eq(state->slots[0]->offset, Vector2i(5, 0));
}

void TestWorldMonsterService::test_monster_beyond_pursuit_range_freezes_but_survives() {
    // Live-VICE-Gegenprobe: dx=7 steht still -- und bleibt erhalten.
    // Das ist der vom Nutzer beobachtete Effekt "die despawnen nicht sofort".
    Ref<WorldMonsterState> state = _state_with(20, Vector2i(7, 0));
    for (Int _turn = 0; _turn < 8; ++_turn) {
        [&] {
            const Ref<WorldMonsterState> part1 = state;
            const Ref<MapData> part2 = _grass_map();
            const Vector2i part3 = Vector2i(30, 30);
            const Ref<CharacterData> part4 = _character();
            const Ref<RandomNumberGenerator> part5 = _rng();
            return WorldMonsterService::advance(part1, part2, part3, part4, part5);
        }();
    }
    assert_eq(state->slots[0]->offset, Vector2i(7, 0), "eingefroren, nicht bewegt"_s);
    assert_true(state->slots[0]->is_active(), "und ausdruecklich NICHT entfernt"_s);
}

void TestWorldMonsterService::test_monster_at_distance_fifteen_survives() {
    Ref<WorldMonsterState> state = _state_with(20, Vector2i(15, 0));
    [&] {
        const Ref<WorldMonsterState> part1 = state;
        const Ref<MapData> part2 = _grass_map();
        const Vector2i part3 = Vector2i(30, 30);
        const Ref<CharacterData> part4 = _character();
        const Ref<RandomNumberGenerator> part5 = _rng();
        return WorldMonsterService::advance(part1, part2, part3, part4, part5);
    }();
    assert_true(state->slots[0]->is_active());
}

void TestWorldMonsterService::test_monster_at_distance_sixteen_is_removed() {
    // Live-VICE-Gegenprobe: bei genau 16 wird der Slot geloescht.
    Ref<WorldMonsterState> state = _state_with(20, Vector2i(16, 0));
    [&] {
        const Ref<WorldMonsterState> part1 = state;
        const Ref<MapData> part2 = _grass_map();
        const Vector2i part3 = Vector2i(30, 30);
        const Ref<CharacterData> part4 = _character();
        const Ref<RandomNumberGenerator> part5 = _rng();
        return WorldMonsterService::advance(part1, part2, part3, part4, part5);
    }();
    assert_false(state->slots[0]->is_active());
}

void TestWorldMonsterService::test_only_slots_within_five_fields_are_visible() {
    // `l13DA`: gezeichnet wird nur das 11x11-Sichtfenster.
    Ref<WorldMonsterState> state = make<WorldMonsterState>();
    state->slots[0]->enemy_index = 20;
    state->slots[0]->offset = Vector2i(5, 0);
    state->slots[1]->enemy_index = 21;
    state->slots[1]->offset = Vector2i(6, 0);
    TypedArray<Ref<WorldMonsterSlot>> visible = WorldMonsterService::visible_slots(state);
    assert_eq(visible.size(), 1);
    assert_eq(visible[0]->offset, Vector2i(5, 0));
}

// Nr. 492: gezeichnet wird von hinten, der niedrigste Slot liegt obenauf.
void TestWorldMonsterService::test_the_lowest_slot_is_drawn_last() {
    Ref<WorldMonsterState> state = make<WorldMonsterState>();
    for (Int index = 0; index < 3; ++index) {
        state->slots[index]->enemy_index = 20 + index;
        state->slots[index]->offset = Vector2i(2, 1);
    }
    TypedArray<Ref<WorldMonsterSlot>> visible = WorldMonsterService::visible_slots(state);
    assert_eq(visible.size(), 3);
    assert_eq(visible[2]->enemy_index, 20);
}

// --- Terrainregeln ---

void TestWorldMonsterService::test_movement_terrain_rules_match_the_original() {
    // Land: Wasser/Gebirge/Lava blockiert, Bruecke und Ortsfelder erlaubt.
    assert_true(WorldMonsterService::can_move_onto(0, GRASSLAND));
    assert_true(WorldMonsterService::can_move_onto(0, 11), "Bruecke"_s);
    assert_true(WorldMonsterService::can_move_onto(0, 12), "Ortsfeld"_s);
    assert_false(WorldMonsterService::can_move_onto(0, WATER_DEEP));
    assert_false(WorldMonsterService::can_move_onto(0, MOUNTAIN));
    assert_false(WorldMonsterService::can_move_onto(0, LAVA));
    // Wasser: nur Kacheln 0-2.
    assert_true(WorldMonsterService::can_move_onto(1, WATER_DEEP));
    assert_false(WorldMonsterService::can_move_onto(1, GRASSLAND));
    // Luft: alles.
    assert_true(WorldMonsterService::can_move_onto(2, MOUNTAIN));
    assert_true(WorldMonsterService::can_move_onto(2, LAVA));
}

void TestWorldMonsterService::test_spawn_terrain_rules_are_stricter_than_movement() {
    // Spawn an Land nur auf 3..8 -- Bruecke/Ortsfelder sind erlaubt zu
    // betreten, aber kein Entstehungsort.
    assert_true(WorldMonsterService::can_spawn_onto(0, GRASSLAND));
    assert_true(WorldMonsterService::can_spawn_onto(0, 8));
    assert_false(WorldMonsterService::can_spawn_onto(0, 11));
    assert_false(WorldMonsterService::can_spawn_onto(0, MOUNTAIN));
    assert_false(WorldMonsterService::can_spawn_onto(2, 20), "ab Kachel 20 nie"_s);
}

// KORRIGIERT 2026-09-06 (Abweichung Nr. 275): dieser Test hiess
// `test_water_monster_cannot_reach_a_player_on_land` und hielt damit genau
// den Fehler fest, fuer den er gebaut war. Ueber LAND kommt ein
// Wassergegner tatsaechlich keinen Schritt weit -- das SPIELERFELD
// erreicht er aber sehr wohl (siehe der Test darunter).
void TestWorldMonsterService::test_water_monster_makes_no_progress_over_land() {
    Ref<WorldMonsterState> state = _state_with(0, Vector2i(3, 0), 1);  // Bewegungsart Wasser
    for (Int _turn = 0; _turn < 5; ++_turn) {
        [&] {
            const Ref<WorldMonsterState> part1 = state;
            const Ref<MapData> part2 = _grass_map();
            const Vector2i part3 = Vector2i(30, 30);
            const Ref<CharacterData> part4 = _character();
            const Ref<RandomNumberGenerator> part5 = _rng();
            return WorldMonsterService::advance(part1, part2, part3, part4, part5);
        }();
    }
    assert_eq(state->slots[0]->offset, Vector2i(3, 0), "kommt auf Land keinen Schritt weit"_s);
}

// Abweichung Nr. 275: das Spielerfeld ist kein Terrainfeld.
//
// `u11B9` schreibt den Spieler als `$C005 + 26` ins Pufferzentrum, und
// `twna` Z. 418 (`POKE49157,1`) zeigt: zu Fuss ist die Fortbewegungsart
// **1**, der Spieler steht also als **27** im Puffer. Der Wasserzweig
// `l1495` sperrt nur 3..26 (`cmp #$1B : bmi`) -- 27 laeuft durch.
//
// Am 2026-09-06 im laufenden Original gemessen, waehrend der Kampf stand:
// `$C005` = 1 (zu Fuss), Slot 0 = Typ 35 (Gegnerindex 3 = SEESCHLANGE),
// Bewegungsart 1 (Wasser), Offset (0|0) -- also auf dem Spielerfeld.
void TestWorldMonsterService::test_water_monster_reaches_the_player_from_the_shore() {
    Ref<WorldMonsterState> state = _state_with(3, Vector2i(1, 0), 1);  // SEESCHLANGE, Bewegungsart Wasser
    Ref<WorldMonsterService::TurnResult> result = [&] {
        const Ref<WorldMonsterState> part1 = state;
        const Ref<MapData> part2 = _grass_map();
        const Vector2i part3 = Vector2i(30, 30);
        const Ref<CharacterData> part4 = _character();
        const Ref<RandomNumberGenerator> part5 = _rng();
        return WorldMonsterService::advance(part1, part2, part3, part4, part5);
    }();
    assert_true(result->has_contact(), "ein Wassergegner neben dem Spieler zieht auf dessen Feld"_s);
    if (!result->has_contact()) {
        return;
    }
    assert_eq(result->contact_slot->enemy_index, 3);
}

// --- Kontakt und ESC-Rueckkehr ---

void TestWorldMonsterService::test_contact_is_reported_when_a_monster_reaches_the_player() {
    Ref<WorldMonsterState> state = _state_with(20, Vector2i(1, 0));
    Ref<WorldMonsterService::TurnResult> result = [&] {
        const Ref<WorldMonsterState> part1 = state;
        const Ref<MapData> part2 = _grass_map();
        const Vector2i part3 = Vector2i(30, 30);
        const Ref<CharacterData> part4 = _character();
        const Ref<RandomNumberGenerator> part5 = _rng();
        return WorldMonsterService::advance(part1, part2, part3, part4, part5);
    }();
    assert_true(result->has_contact());
    assert_eq(result->contact_slot->enemy_index, 20);
}

void TestWorldMonsterService::test_contact_slot_is_cleared_before_the_next_contact_check() {
    // Original `l16CB`. Ohne diesen Schritt wuerde der Kampf nach der
    // Rueckkehr sofort erneut starten -- betrifft auch den ESC-Abbruch
    // (CombatFieldController.perform_debug_return()), der ausdruecklich
    // weiter funktionieren soll.
    Ref<WorldMonsterState> state = _state_with(20, Vector2i(0, 0));
    Ref<WorldMonsterService::TurnResult> result = [&] {
        const Ref<WorldMonsterState> part1 = state;
        const Ref<MapData> part2 = _grass_map();
        const Vector2i part3 = Vector2i(30, 30);
        const Ref<CharacterData> part4 = _character();
        const Ref<RandomNumberGenerator> part5 = _rng();
        return WorldMonsterService::advance(part1, part2, part3, part4, part5);
    }();
    assert_false(result->has_contact(), "der Kontakt des Vorzuges loest nicht erneut aus"_s);
    assert_false(state->slots[0]->is_active(), "der Gegner ist weggeraeumt"_s);
}

// --- Spawn ---

void TestWorldMonsterService::test_spawn_places_a_monster_on_the_edge_of_the_visible_window() {
    // Eine Achse muss exakt +-5 sein (Rand des 11x11-Fensters).
    Ref<MapData> map = _grass_map();
    bool found = false;
    for (Int seed_value = 0; seed_value < 300; ++seed_value) {
        Ref<WorldMonsterState> state = make<WorldMonsterState>();
        Ref<WorldMonsterService::TurnResult> result = [&] {
            const Ref<WorldMonsterState> part1 = state;
            const Ref<MapData> part2 = map;
            const Vector2i part3 = Vector2i(30, 30);
            const Ref<CharacterData> part4 = _character();
            const Ref<RandomNumberGenerator> part5 = _rng(seed_value);
            return WorldMonsterService::advance(part1, part2, part3, part4, part5);
        }();
        if (result->spawned_slot == nullptr) {
            continue;
        }
        Vector2i offset = result->spawned_slot->offset;
        assert_true(absi(offset.x) == 5 || absi(offset.y) == 5, "eine Achse muss auf dem Rand liegen, war %s"_s % offset);
        assert_true(absi(offset.x) <= 5 && absi(offset.y) <= 5);
        found = true;
        break;
    }
    assert_true(found, "innerhalb von 300 Seeds muss ein Spawn auftreten"_s);
}

void TestWorldMonsterService::test_spawn_respects_the_minimum_level_gate() {
    // Mit Stufe 1 duerfen nur Gegner mit minimum_level <= 1 erscheinen.
    Ref<MapData> map = _grass_map();
    Int checked = 0;
    for (Int seed_value = 0; seed_value < 400; ++seed_value) {
        Ref<WorldMonsterState> state = make<WorldMonsterState>();
        Ref<WorldMonsterService::TurnResult> result = [&] {
            const Ref<WorldMonsterState> part1 = state;
            const Ref<MapData> part2 = map;
            const Vector2i part3 = Vector2i(30, 30);
            const Ref<CharacterData> part4 = _character(1);
            const Ref<RandomNumberGenerator> part5 = _rng(seed_value);
            return WorldMonsterService::advance(part1, part2, part3, part4, part5);
        }();
        if (result->spawned_slot == nullptr) {
            continue;
        }
        Dictionary stats = CombatEnemyStats::get_stats_by_index(result->spawned_slot->enemy_index);
        assert_true(to_int(stats.get("minimum_level"_s, 99)) <= 1, "Gegner ueber Spielerstufe erschienen"_s);
        checked += 1;
    }
    assert_gt(checked, 0, "es muss mindestens ein zulaessiger Spawn vorkommen"_s);
}

void TestWorldMonsterService::test_no_spawn_when_all_slots_are_taken() {
    Ref<MapData> map = _grass_map();
    Ref<WorldMonsterState> state = make<WorldMonsterState>();
    for (Ref<WorldMonsterSlot> slot : state->slots) {
        slot->enemy_index = 20;
        slot->offset = Vector2i(7, 7);  // ausserhalb der Verfolgung, damit nichts wandert
    }
    for (Int seed_value = 0; seed_value < 60; ++seed_value) {
        Ref<WorldMonsterService::TurnResult> result = [&] {
            const Ref<WorldMonsterState> part1 = state;
            const Ref<MapData> part2 = map;
            const Vector2i part3 = Vector2i(30, 30);
            const Ref<CharacterData> part4 = _character();
            const Ref<RandomNumberGenerator> part5 = _rng(seed_value);
            return WorldMonsterService::advance(part1, part2, part3, part4, part5);
        }();
        assert_true(result->spawned_slot == nullptr, "voller Zustand darf nie spawnen"_s);
    }
    assert_eq(state->active_count(), 10);
}

// --- Speichern/Laden ---

void TestWorldMonsterService::test_state_survives_a_serialisation_round_trip() {
    Ref<WorldMonsterState> state = _state_with(7, Vector2i(-3, 4), 2);
    Ref<WorldMonsterState> restored = WorldMonsterState::from_dict(state->to_dict());
    assert_eq(restored->slots.size(), 10);
    assert_eq(restored->slots[0]->enemy_index, 7);
    assert_eq(restored->slots[0]->movement_type, 2);
    assert_eq(restored->slots[0]->offset, Vector2i(-3, 4));
}

void TestWorldMonsterService::test_monsters_are_written_to_the_save_game_and_restored() {
    // Im Original gehoert der Slot-Zustand zu den gespeicherten 209 Bytes
    // (BASIC Z. 612) -- ein geladener Stand hat dieselben Verfolger.
    Ref<GameStateData> game_state = make<GameStateData>();
    game_state->begin_new_game();
    // begin_new_game() setzt die feste Startseeschlange in Slot 0 (siehe
    // docs/new_game_start_analysis.md Abschnitt 4). Hier geht es nur um den
    // Rundlauf durch den Spielstand, deshalb raeumen wir sie weg und pruefen
    // einen selbst gesetzten Slot.
    game_state->world_monster_state->clear_all();
    game_state->world_monster_state->slots[3]->enemy_index = 20;
    game_state->world_monster_state->slots[3]->movement_type = 0;
    game_state->world_monster_state->slots[3]->offset = Vector2i(-4, 2);
    Ref<SaveGameData> save = make<SaveGameSnapshotService>()->create_snapshot(game_state, game_state->character);
    assert_true(save->world.has("monsters"_s), "Weltabschnitt muss die Gegner enthalten"_s);
    Ref<GameStateData> restored = make<SaveGameRestoreService>()->restore_to_new_state(save);
    assert_true(restored != nullptr);
    assert_eq(restored->world_monster_state->active_count(), 1);
    assert_eq(restored->world_monster_state->slots[3]->enemy_index, 20);
    assert_eq(restored->world_monster_state->slots[3]->offset, Vector2i(-4, 2));
    game_state->free();
}

void TestWorldMonsterService::test_old_save_games_without_monsters_load_into_an_empty_state() {
    // Abwaertskompatibilitaet: Spielstaende von vor dieser Funktion haben
    // keinen "monsters"-Abschnitt -- sie muessen ohne Migrationsschritt
    // laden und einfach gegnerfrei starten.
    Ref<GameStateData> game_state = make<GameStateData>();
    game_state->begin_new_game();
    Ref<SaveGameData> save = make<SaveGameSnapshotService>()->create_snapshot(game_state, game_state->character);
    save->world.erase("monsters"_s);
    Ref<GameStateData> restored = make<SaveGameRestoreService>()->restore_to_new_state(save);
    assert_true(restored != nullptr);
    assert_true(restored->world_monster_state != nullptr, "Ersatzzustand statt null"_s);
    assert_eq(restored->world_monster_state->active_count(), 0);
    game_state->free();
}

const Dictionary& TestWorldMonsterService::ORIGINAL_SPAWN_MASKS() {
    static const Dictionary value = dict({{1, 128},  {2, 0},    {3, 0},    {4, 0},    {5, 128},  {6, 128},  {7, 128},  {8, 192},  {9, 192},
                                          {10, 192}, {11, 224}, {12, 224}, {13, 224}, {14, 224}, {15, 240}, {16, 240}, {17, 240}, {18, 224},
                                          {19, 224}, {20, 224}, {21, 192}, {22, 224}, {23, 224}, {24, 224}, {25, 224}});
    return value;
}

void TestWorldMonsterService::test_spawn_mask_matches_the_original_poke_table() {
    for (Int level : each<Int>(ORIGINAL_SPAWN_MASKS().keys())) {
        assert_eq(
            WorldMonsterService::spawn_mask_for_level(level), ORIGINAL_SPAWN_MASKS()[level].to<Int>(),
            "Stufe %d: Maske weicht von POKE5797 ab"_s % level);
    }
}

// `($DC04 AND maske) = 0` trifft auf 2^(8-bits) von 256 Werten zu.
void TestWorldMonsterService::test_spawn_denominator_follows_the_mask_bits() {
    Dictionary expected = dict({{1, 2}, {2, 1}, {3, 1}, {4, 1}, {5, 2}, {8, 4}, {11, 8}, {15, 16}, {18, 8}, {21, 4}, {30, 8}});
    for (Variant level : expected.keys()) {
        assert_eq(WorldMonsterService::spawn_chance_denominator_for_level(level.to<Int>()), to_int(expected[level]), "Stufe %d"_s % level);
    }
}

// Die Stufen 2-4 haben Maske 0 -- da laeuft der Zeitfilter NIE ins Leere.
// Genau das war die Nutzermeldung "im Original spawnen viel mehr Gegner".
void TestWorldMonsterService::test_levels_two_to_four_attempt_a_spawn_every_single_turn() {
    for (Int level : array_of<Int>({2, 3, 4})) {
        assert_eq(WorldMonsterService::spawn_chance_denominator_for_level(level), 1);
    }
}

// Gegenprobe: der bisherige Portwert 1/16 gilt im Original nur fuer 15-17.
void TestWorldMonsterService::test_the_old_fixed_sixteenth_only_holds_for_levels_fifteen_to_seventeen() {
    for (Int level = 1; level < 26; ++level) {
        bool is_sixteenth = WorldMonsterService::spawn_chance_denominator_for_level(level) == 16;
        assert_eq(is_sixteenth, level >= 15 && level <= 17, "Stufe %d"_s % level);
    }
}

// --- Die Rate ist eingefroren, nicht pro Zug gerechnet ---
//
// `ddd.twna.prg` Z. 0-2 laufen beim `RUN` des Treibers, nicht in der
// Zugschleife. Wer unterwegs aufsteigt, spielt bis zum naechsten
// Ortsbesuch mit der alten Rate weiter.

void TestWorldMonsterService::test_session_start_freezes_the_rate_of_the_current_level() {
    Ref<WorldMonsterState> state = make<WorldMonsterState>();
    WorldMonsterService::begin_world_map_session(state, _character(3));
    assert_eq(state->spawn_chance_denominator, 1, "Stufe 3 -> Maske $00"_s);
    WorldMonsterService::begin_world_map_session(state, _character(15));
    assert_eq(state->spawn_chance_denominator, 16, "Stufe 15 -> Maske $F0"_s);
}

// Der Kern der Regel: Aufstieg MITTEN auf der Weltkarte aendert nichts.
void TestWorldMonsterService::test_levelling_up_mid_session_does_not_change_the_rate() {
    Ref<WorldMonsterState> state = make<WorldMonsterState>();
    Ref<CharacterData> character = _character(3);
    WorldMonsterService::begin_world_map_session(state, character);
    assert_eq(state->spawn_chance_denominator, 1);
    character->level = 15;
    Ref<MapData> map = _grass_map();
    // 40 Zuege mit der eingefrorenen Rate 1/1: es MUSS gespawnt werden,
    // obwohl die aktuelle Stufe 15 (1/16) waere.
    Int spawns = 0;
    Ref<RandomNumberGenerator> rng = _rng(4711);
    for (Int _i = 0; _i < 40; ++_i) {
        state->clear_all();
        if (WorldMonsterService::advance(state, map, Vector2i(30, 30), character, rng)->spawned_slot != nullptr) {
            spawns += 1;
        }
    }
    assert_gt(spawns, 8, "die eingefrorene Rate 1/1 muss weiterwirken"_s);
    assert_eq(state->spawn_chance_denominator, 1, "der Nenner darf sich nicht mitziehen"_s);
}

// Erst das erneute Betreten (Ortsbesuch, Laden, Kampfrueckkehr) rechnet neu.
void TestWorldMonsterService::test_re_entering_the_world_map_picks_up_the_new_level() {
    Ref<WorldMonsterState> state = make<WorldMonsterState>();
    Ref<CharacterData> character = _character(3);
    WorldMonsterService::begin_world_map_session(state, character);
    character->level = 15;
    WorldMonsterService::begin_world_map_session(state, character);
    assert_eq(state->spawn_chance_denominator, 16);
}

// Nicht gesetzt = wie beim Betreten mit der aktuellen Stufe (Rueckfallweg
// fuer Aufrufer, die advance() direkt benutzen).
void TestWorldMonsterService::test_an_uninitialised_state_falls_back_to_the_current_level() {
    Ref<WorldMonsterState> state = make<WorldMonsterState>();
    assert_eq(state->spawn_chance_denominator, 0, "frisch = nicht gesetzt"_s);
    Ref<MapData> map = _grass_map();
    Ref<CharacterData> character = _character(15);
    Ref<RandomNumberGenerator> rng = _rng(99);
    Int spawns = 0;
    for (Int _i = 0; _i < 200; ++_i) {
        state->clear_all();
        if (WorldMonsterService::advance(state, map, Vector2i(30, 30), character, rng)->spawned_slot != nullptr) {
            spawns += 1;
        }
    }
    // 1/16 mal Gegnerwurf mal Gate -- deutlich unter dem 1/1-Fall oben.
    assert_true(spawns < 40, "ohne Sitzungsstart muss die Stufe-15-Rate greifen, war %d"_s % spawns);
}

// Der eingefrorene Nenner gehoert NICHT in den Spielstand -- das Original
// pokt die Maske beim Laden genauso neu wie bei jedem anderen Betreten.
void TestWorldMonsterService::test_the_frozen_rate_is_not_serialised() {
    Ref<WorldMonsterState> state = make<WorldMonsterState>();
    WorldMonsterService::begin_world_map_session(state, _character(3));
    Ref<WorldMonsterState> restored = WorldMonsterState::from_dict(state->to_dict());
    assert_eq(restored->spawn_chance_denominator, 0);
}

// --- Der Spielerschritt wird aus den Offsets herausgerechnet ---
//
// Die Positionen sind relativ zum Spieler gespeichert; jede der vier
// Schrittroutinen des Originals zieht den eigenen Schritt aus allen zehn
// Slots heraus (`$11D3`/`$120D`/`$124D`/`$128F`, je `LDX #$0A` + INC/DEC).
// Fehlte das, klebte jeder Gegner am Spieler fest -- so gefunden am
// 2026-08-20 (Nutzerbeobachtung zur Startseeschlange).

void TestWorldMonsterService::test_player_step_shifts_every_offset_against_the_direction() {
    Ref<WorldMonsterState> state = _state_with(3, Vector2i(-9, 2));
    Int shifted = WorldMonsterService::shift_offsets_after_player_step(state, Vector2i(1, 0));
    assert_eq(shifted, 1);
    assert_eq(state->slots[0]->offset, Vector2i(-10, 2), "ein Schritt nach Osten senkt dx um 1"_s);
    WorldMonsterService::shift_offsets_after_player_step(state, Vector2i(0, -1));
    assert_eq(state->slots[0]->offset, Vector2i(-10, 3), "ein Schritt nach Norden hebt dy um 1"_s);
}

void TestWorldMonsterService::test_player_step_leaves_free_slots_untouched() {
    Ref<WorldMonsterState> state = make<WorldMonsterState>();
    Int shifted = WorldMonsterService::shift_offsets_after_player_step(state, Vector2i(1, 0));
    assert_eq(shifted, 0);
    for (Ref<WorldMonsterSlot> slot : state->slots) {
        assert_false(slot->is_active());
    }
}

// Der eigentliche Zweck: ein Gegner, der sich nicht bewegt, muss auf seinem
// WELTFELD stehen bleiben, waehrend der Spieler laeuft. Geprueft mit einem
// Gegner ausserhalb der Verfolgungsreichweite (|dx| > 6, Abschnitt 5 der
// Analyse) -- der bewegt sich garantiert nicht selbst.
void TestWorldMonsterService::test_a_frozen_monster_keeps_its_world_position_while_the_player_walks() {
    Ref<WorldMonsterState> state = _state_with(3, Vector2i(-9, 0), 1);
    Vector2i player = Vector2i(65, 89);
    Vector2i world_before = player + state->slots[0]->offset;
    for (Int _step = 0; _step < 4; ++_step) {
        player += Vector2i(1, 0);
        WorldMonsterService::shift_offsets_after_player_step(state, Vector2i(1, 0));
        assert_eq(player + state->slots[0]->offset, world_before, "das Weltfeld des Gegners darf sich nicht mit dem Spieler mitbewegen"_s);
    }
}

// Gegenprobe mit beweglichem Gegner: ein Verfolger INNERHALB der Reichweite
// haelt seinen Abstand, weil er genauso schnell ist wie der Spieler -- das
// ist originalgetreu und kein Rueckfall in den alten Fehler. Der
// Unterschied zeigt sich am Weltfeld, das um genau einen Schritt wandert,
// nicht um den vollen Spielerweg.
void TestWorldMonsterService::test_a_pursuer_closes_in_by_its_own_step_not_by_the_players() {
    // Landgegner auf Grasland -- die Terrainfrage ist hier nicht der Punkt.
    Ref<MapData> map_data = _grass_map();
    Ref<WorldMonsterState> state = _state_with(3, Vector2i(-3, 0), 0);
    Vector2i player = Vector2i(65, 89);
    Vector2i world_before = player + state->slots[0]->offset;
    player += Vector2i(1, 0);
    WorldMonsterService::shift_offsets_after_player_step(state, Vector2i(1, 0));
    [&] {
        const Ref<WorldMonsterState> part1 = state;
        const Ref<MapData> part2 = map_data;
        const Vector2i part3 = player;
        const Ref<CharacterData> part4 = _character();
        const Ref<RandomNumberGenerator> part5 = _rng();
        return WorldMonsterService::advance(part1, part2, part3, part4, part5);
    }();
    Vector2i world_after = player + state->slots[0]->offset;
    Vector2i travelled = (world_after - world_before).abs();
    assert_true(maxi(travelled.x, travelled.y) <= 1, "ein Gegner darf je Zug hoechstens ein Feld zuruecklegen, waren %s"_s % travelled);
}

// Abweichung Nr. 483: ueber dem Kartenausschnitt liest das Original leere Zellen
// (Wasser), nur zwei Felder rechts vom Spieler den Zaehler der Wasserbewegung.
void TestWorldMonsterService::test_the_water_counter_cell_above_the_view_lets_land_monsters_pass_by_chance() {
    for (Array entry : array_of<Array>({array({3, true}), array({4, false})})) {
        Int moved = 0;
        for (Int seed_value = 0; seed_value < 60; ++seed_value) {
            TypedArray<PackedInt32Array> tiles;
            for (Int y = 0; y < 41; ++y) {
                PackedInt32Array row;
                row.resize(41);
                row.fill(y == 15 ? 0 : GRASSLAND);
                tiles.append(row);
            }
            Ref<WorldMonsterState> state = _state_with(20, Vector2i(entry[0].to<Int>(), -6));
            [&] {
                const Ref<WorldMonsterState> part1 = state;
                const Ref<MapData> part2 = make<MapData>(41, 41, tiles);
                const Vector2i part3 = Vector2i(20, 20);
                const Ref<CharacterData> part4 = _character(18);
                const Ref<RandomNumberGenerator> part5 = _rng(seed_value);
                return WorldMonsterService::advance(part1, part2, part3, part4, part5);
            }();
            if (state->slots[0]->offset.x < to_int(entry[0])) {
                moved += 1;
            }
        }
        if (truthy(entry[1])) {
            assert_true(moved > 25 && moved < 55, "8 von 12 Zaehlerstaenden sind begehbar, war %d/60"_s % moved);
        } else {
            assert_eq(moved, 0);
        }
    }
}

static const ClassBinder<TestWorldMonsterService> binder_TestWorldMonsterService(
    "TestWorldMonsterService", "res://tests/test_world_monster_service.gd", [](ClassInfo& c) {
        c.test("test_state_has_exactly_ten_slots", &TestWorldMonsterService::test_state_has_exactly_ten_slots);
        c.test("test_tile_id_is_enemy_index_plus_32", &TestWorldMonsterService::test_tile_id_is_enemy_index_plus_32);
        c.test(
            "test_pursuit_moves_one_field_diagonally_towards_the_player",
            &TestWorldMonsterService::test_pursuit_moves_one_field_diagonally_towards_the_player);
        c.test(
            "test_pursuit_steps_only_on_the_axis_that_differs", &TestWorldMonsterService::test_pursuit_steps_only_on_the_axis_that_differs);
        c.test("test_monsters_block_each_other", &TestWorldMonsterService::test_monsters_block_each_other);
        c.test("test_monster_inside_pursuit_range_moves", &TestWorldMonsterService::test_monster_inside_pursuit_range_moves);
        c.test(
            "test_monster_beyond_pursuit_range_freezes_but_survives",
            &TestWorldMonsterService::test_monster_beyond_pursuit_range_freezes_but_survives);
        c.test("test_monster_at_distance_fifteen_survives", &TestWorldMonsterService::test_monster_at_distance_fifteen_survives);
        c.test("test_monster_at_distance_sixteen_is_removed", &TestWorldMonsterService::test_monster_at_distance_sixteen_is_removed);
        c.test("test_only_slots_within_five_fields_are_visible", &TestWorldMonsterService::test_only_slots_within_five_fields_are_visible);
        c.test("test_the_lowest_slot_is_drawn_last", &TestWorldMonsterService::test_the_lowest_slot_is_drawn_last);
        c.test("test_movement_terrain_rules_match_the_original", &TestWorldMonsterService::test_movement_terrain_rules_match_the_original);
        c.test(
            "test_spawn_terrain_rules_are_stricter_than_movement",
            &TestWorldMonsterService::test_spawn_terrain_rules_are_stricter_than_movement);
        c.test("test_water_monster_makes_no_progress_over_land", &TestWorldMonsterService::test_water_monster_makes_no_progress_over_land);
        c.test(
            "test_water_monster_reaches_the_player_from_the_shore",
            &TestWorldMonsterService::test_water_monster_reaches_the_player_from_the_shore);
        c.test(
            "test_contact_is_reported_when_a_monster_reaches_the_player",
            &TestWorldMonsterService::test_contact_is_reported_when_a_monster_reaches_the_player);
        c.test(
            "test_contact_slot_is_cleared_before_the_next_contact_check",
            &TestWorldMonsterService::test_contact_slot_is_cleared_before_the_next_contact_check);
        c.test(
            "test_spawn_places_a_monster_on_the_edge_of_the_visible_window",
            &TestWorldMonsterService::test_spawn_places_a_monster_on_the_edge_of_the_visible_window);
        c.test("test_spawn_respects_the_minimum_level_gate", &TestWorldMonsterService::test_spawn_respects_the_minimum_level_gate);
        c.test("test_no_spawn_when_all_slots_are_taken", &TestWorldMonsterService::test_no_spawn_when_all_slots_are_taken);
        c.test("test_state_survives_a_serialisation_round_trip", &TestWorldMonsterService::test_state_survives_a_serialisation_round_trip);
        c.test(
            "test_monsters_are_written_to_the_save_game_and_restored",
            &TestWorldMonsterService::test_monsters_are_written_to_the_save_game_and_restored);
        c.test(
            "test_old_save_games_without_monsters_load_into_an_empty_state",
            &TestWorldMonsterService::test_old_save_games_without_monsters_load_into_an_empty_state);
        c.test(
            "test_spawn_mask_matches_the_original_poke_table", &TestWorldMonsterService::test_spawn_mask_matches_the_original_poke_table);
        c.test("test_spawn_denominator_follows_the_mask_bits", &TestWorldMonsterService::test_spawn_denominator_follows_the_mask_bits);
        c.test(
            "test_levels_two_to_four_attempt_a_spawn_every_single_turn",
            &TestWorldMonsterService::test_levels_two_to_four_attempt_a_spawn_every_single_turn);
        c.test(
            "test_the_old_fixed_sixteenth_only_holds_for_levels_fifteen_to_seventeen",
            &TestWorldMonsterService::test_the_old_fixed_sixteenth_only_holds_for_levels_fifteen_to_seventeen);
        c.test(
            "test_session_start_freezes_the_rate_of_the_current_level",
            &TestWorldMonsterService::test_session_start_freezes_the_rate_of_the_current_level);
        c.test(
            "test_levelling_up_mid_session_does_not_change_the_rate",
            &TestWorldMonsterService::test_levelling_up_mid_session_does_not_change_the_rate);
        c.test(
            "test_re_entering_the_world_map_picks_up_the_new_level",
            &TestWorldMonsterService::test_re_entering_the_world_map_picks_up_the_new_level);
        c.test(
            "test_an_uninitialised_state_falls_back_to_the_current_level",
            &TestWorldMonsterService::test_an_uninitialised_state_falls_back_to_the_current_level);
        c.test("test_the_frozen_rate_is_not_serialised", &TestWorldMonsterService::test_the_frozen_rate_is_not_serialised);
        c.test(
            "test_player_step_shifts_every_offset_against_the_direction",
            &TestWorldMonsterService::test_player_step_shifts_every_offset_against_the_direction);
        c.test("test_player_step_leaves_free_slots_untouched", &TestWorldMonsterService::test_player_step_leaves_free_slots_untouched);
        c.test(
            "test_a_frozen_monster_keeps_its_world_position_while_the_player_walks",
            &TestWorldMonsterService::test_a_frozen_monster_keeps_its_world_position_while_the_player_walks);
        c.test(
            "test_a_pursuer_closes_in_by_its_own_step_not_by_the_players",
            &TestWorldMonsterService::test_a_pursuer_closes_in_by_its_own_step_not_by_the_players);
        c.test(
            "test_the_water_counter_cell_above_the_view_lets_land_monsters_pass_by_chance",
            &TestWorldMonsterService::test_the_water_counter_cell_above_the_view_lets_land_monsters_pass_by_chance);
    });

}  // namespace ddd
