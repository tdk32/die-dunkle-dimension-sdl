// Uebersetzt aus tests/test_encounter_enemy_stands_on_the_player_cell.gd
#include "tests/suite.h"

#include "game/character/character_creation_rules.h"
#include "game/character/character_data.h"
#include "game/core/game_state.h"
#include "game/map/map_tileset_builder.h"
#include "game/map/world_map_view.h"
#include "game/map/world_tile_types.h"
#include "game/map/world_viewport_renderer.h"
#include "game/world/world_encounter_data.h"
#include "game/world/world_encounter_roller.h"
#include "game/world/world_enemy_catalog.h"
#include "game/world/world_enemy_data.h"
#include "game/world/world_monster_slot.h"
#include "game/world/world_monster_state.h"

namespace ddd {

// Abweichung Nr. 301 — **der Gegner steht auf dem Spielerfeld, bevor der
// Kampfbildschirm kommt.**
//
// Am Gerät gemeldet (2026-09-13), als Nachtrag zu Nr. 292: *„allerdings
// sollte auf der weltkarte beim zug der gegnerfigur auf die spielerfigur
// beim kampf erst noch vor dem kampfbildschirm der gegner auf dem
// spielerfeld kurz angezeigt werden."*
//
// ## Das Original zeichnet in EINEN Puffer, und die Gegner kommen zuletzt
//
// `u174E` (`SYS5966`, Z. 4 — jeder Zug), siehe
// docs/world_map_monster_pursuit_analysis.md Abschnitt 2:
//
// ```
// u174E: jsr u1085   ; 11x11-Kartenausschnitt in den Puffer $0335..
//        jsr u16EC   ; abgestellte FAHRZEUGE einzeichnen
//        jsr u11B9   ; Spielerfigur ins Zentrum $037C
//        …
//        jsr u13F3   ; Gegner in den Puffer zeichnen
//        jmp u1109   ; Puffer auf den Bildschirm rendern
// ```
//
// `u13F3` läuft **nach** `u11B9`. Ein Gegner mit Offset (0|0) überschreibt
// die Spielerfigur also — und das ist der einzige Fall, in dem sich beide je
// ein Feld teilen: der Spieler kann kein Gegnerfeld betreten (`l12EC` sperrt
// jede Zielkachel >= 28), der Gegner läuft in IHN hinein, und `l16CB` räumt
// den Kontakt zu Beginn des nächsten Zuges wieder weg.
//
// Und für die drei terraingebundenen Sonderbegegnungen steht es wörtlich in
// der Quelle:
//
// ```
// 490 K=22:POKE892,54:SYS4361:PRINT"{9D}{96}BRÜCKENTROLLE{13}
// 492 K=26:POKE892,58:SYS4361:PRINT"{9D}{96}WALDSCHRATE{13}":GOTO491
// 493 K=28:POKE892,60:SYS4361:PRINT"{9D}{96}MOORLEICHEN{13}":GOTO491
// ```
//
// `892` ist die Mittelzelle des Puffers ab 832, der Wert ist `32 + K`, und
// `SYS4361` rendert — alles **vor** der Ansage aus Z. 57.
//
// ## Was der Port tat
//
// Die Gegnerebene lag auf `z_index 9`, die Spielerfigur auf 10. Der Gegner
// wurde also gezeichnet und war trotzdem nie zu sehen. Die drei
// Sonderbegegnungen zeichneten gar nichts — sie kommen nicht aus einem
// Gegnerslot.
class TestEncounterEnemyStandsOnThePlayerCell : public McpTestSuite {
    DDD_CLASS(TestEncounterEnemyStandsOnThePlayerCell, McpTestSuite)
public:
    class NoEncounterRoller : public WorldEncounterRoller {
        DDD_CLASS(TestEncounterEnemyStandsOnThePlayerCell::NoEncounterRoller, WorldEncounterRoller)
    public:
        Ref<WorldEncounterData> roll(Vector2i _world_position, Int _terrain_id, Ref<CharacterData> _character, Int _travel_mode) override;
    };

    Ref<GameStateData> _created_game_state;

    String suite_name() override;
    Ref<SceneTree> _scene_tree();
    Ref<GameStateData> _game_state();
    void teardown() override;
    Ref<WorldMapView> _load_world_scene();
    Ref<WorldMapView> _prepared_scene();
    void test_the_monster_layer_is_drawn_above_the_player();
    void test_a_pursuer_on_the_player_cell_is_drawn_there();
    void test_the_three_special_encounters_carry_the_original_indices();
    void test_the_transition_draws_the_enemy_before_it_waits();
    Ref<WorldEncounterData> _rolled_special_encounter();
    void test_a_monster_is_drawn_only_where_the_player_can_see();
};

String TestEncounterEnemyStandsOnThePlayerCell::suite_name() {
    return "encounter_enemy_stands_on_the_player_cell"_s;
}

Ref<SceneTree> TestEncounterEnemyStandsOnThePlayerCell::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<GameStateData> TestEncounterEnemyStandsOnThePlayerCell::_game_state() {
    Ref<SceneTree> tree = _scene_tree();
    if (tree == nullptr) {
        return nullptr;
    }
    Ref<GameStateData> existing = cast<GameStateData>(tree->root->get_node_or_null("GameState"_s));
    if (existing != nullptr) {
        return existing;
    }
    _created_game_state = make<GameStateData>();
    _created_game_state->name = "GameState"_s;
    tree->root->add_child(_created_game_state);
    return _created_game_state;
}

void TestEncounterEnemyStandsOnThePlayerCell::teardown() {
    if (_created_game_state != nullptr) {
        _created_game_state->queue_free();
        _created_game_state = nullptr;
    }
}

Ref<WorldMapView> TestEncounterEnemyStandsOnThePlayerCell::_load_world_scene() {
    // CACHE_MODE_IGNORE_DEEP: in einer langlaufenden Editorsitzung misst die
    // Suite sonst die Vorgaengerfassung von WorldMapView.
    Ref<PackedScene> packed_scene =
        cast<PackedScene>(ResourceLoader::load("res://scenes/map/world_map.tscn"_s, ""_s, ResourceLoader::CACHE_MODE_IGNORE_DEEP));
    assert_true(packed_scene != nullptr, "world_map.tscn konnte nicht geladen werden"_s);
    if (packed_scene == nullptr) {
        return nullptr;
    }
    Ref<WorldMapView> scene = cast<WorldMapView>(packed_scene->instantiate());
    assert_true(scene != nullptr, "world_map.tscn hat kein WorldMapView-Skript"_s);
    if (scene == nullptr) {
        return nullptr;
    }
    scene->set_encounter_roller(make<TestEncounterEnemyStandsOnThePlayerCell::NoEncounterRoller>());
    _scene_tree()->root->add_child(scene);
    if (!scene->is_node_ready()) {
        scene->propagate_notification(Node::NOTIFICATION_READY);
    }
    return scene;
}

Ref<WorldMapView> TestEncounterEnemyStandsOnThePlayerCell::_prepared_scene() {
    Ref<GameStateData> state = _game_state();
    assert_true(state != nullptr, "GameState ist nicht verfuegbar"_s);
    if (state == nullptr) {
        return nullptr;
    }
    state->reset_for_tests();
    state->begin_new_game();
    state->character->food = CharacterCreationRules::START_FOOD;
    state->player_map_position = Vector2i(65, 89);
    return _load_world_scene();
}

// --- Die Zeichenreihenfolge ---------------------------------------------------

// `u13F3` läuft nach `u11B9`: die Gegner liegen ÜBER der Spielerfigur.
// Die Zahl selbst ist nebensächlich, das Verhältnis nicht — deshalb wird das
// Verhältnis geprüft und nicht die 11.
void TestEncounterEnemyStandsOnThePlayerCell::test_the_monster_layer_is_drawn_above_the_player() {
    Ref<WorldMapView> scene = _prepared_scene();
    if (scene == nullptr) {
        return;
    }
    assert_true(scene->_ensure_monster_layer(), "Gegnerebene konnte nicht angelegt werden"_s);
    assert_true(scene->_actor_layer != nullptr, "Akteursebene fehlt"_s);
    if (scene->_monster_layer == nullptr || scene->_actor_layer == nullptr) {
        scene->queue_free();
        return;
    }
    assert_true(
        scene->_monster_layer->z_index > scene->_actor_layer->z_index,
        "u13F3 zeichnet NACH u11B9 -- die Gegnerebene (%d) muss ueber der Spielerfigur (%d) liegen"_s
            % array({scene->_monster_layer->z_index, scene->_actor_layer->z_index}));
    // Und der Geschossmarker bleibt über beiden: im Original wird er
    // ebenfalls in den Puffer gepokt, unmittelbar vor dem Rendern.
    if (scene->_effect_layer != nullptr) {
        assert_true(
            scene->_effect_layer->z_index > scene->_monster_layer->z_index,
            "der Ereignismarker (%d) muss ueber der Gegnerebene (%d) bleiben"_s
                % array({scene->_effect_layer->z_index, scene->_monster_layer->z_index}));
    }
    scene->queue_free();
}

// Der wandernde Verfolger auf dem Spielerfeld: `_draw_world_monsters()` ist
// die Zeichenroutine, die JEDER Zug aufruft (siehe `_advance_world_monsters()`),
// und sie muss die Mittelzelle belegen.
void TestEncounterEnemyStandsOnThePlayerCell::test_a_pursuer_on_the_player_cell_is_drawn_there() {
    Ref<WorldMapView> scene = _prepared_scene();
    if (scene == nullptr) {
        return;
    }
    Ref<WorldMonsterState> monster_state = scene->get_monster_state();
    assert_true(monster_state != nullptr, "WorldMonsterState fehlt"_s);
    if (monster_state == nullptr) {
        scene->queue_free();
        return;
    }
    Ref<WorldMonsterSlot> slot = monster_state->slots[0];
    slot->enemy_index = 3;  // SEESCHLANGE
    slot->movement_type = 1;
    slot->offset = Vector2i::ZERO;
    scene->_draw_world_monsters();
    assert_true(scene->_monster_layer != nullptr, "Gegnerebene fehlt nach dem Zeichnen"_s);
    if (scene->_monster_layer == nullptr) {
        scene->queue_free();
        return;
    }
    Vector2i center = scene->_viewport_renderer->get_center();
    assert_eq(
        scene->_monster_layer->get_cell_source_id(center), MapTilesetBuilder::SOURCE_ID,
        "Z. 9 `PEEK(892)`: der Verfolger steht in der Mittelzelle und muss dort gezeichnet sein"_s);
    assert_eq(
        scene->_monster_layer->get_cell_atlas_coords(center).x, MapTilesetBuilder::get_monster_atlas_x_for_enemy_index(3),
        "und zwar mit SEINEM Zeichen"_s);
    scene->queue_free();
}

// --- Die drei Sonderbegegnungen -----------------------------------------------

// Z. 490/492/493 poken `32 + K` mit K = 22/26/28 in die Mittelzelle. Genau
// diese drei Indizes stehen als `original_id` in world_enemies.json — der
// Test liest sie von dort, damit er nicht seine eigene Tabelle pflegt.
void TestEncounterEnemyStandsOnThePlayerCell::test_the_three_special_encounters_carry_the_original_indices() {
    Dictionary expected = dict({{"Brueckentrolle"_s, 22}, {"Waldschrate"_s, 26}, {"Moorleichen"_s, 28}});
    Dictionary found;
    for (Ref<WorldEnemyData> enemy : WorldEnemyCatalog::build()) {
        if (enemy->is_special_encounter_only) {
            found.set(enemy->name, enemy->original_id);
        }
    }
    for (Variant enemy_name : expected.keys()) {
        assert_true(found.has(enemy_name), "%s fehlt unter den Sonderbegegnungen"_s % enemy_name);
        if (found.has(enemy_name)) {
            assert_eq(
                to_int(found[enemy_name]), to_int(expected[enemy_name]),
                "Z. 490/492/493 poken 32+%d fuer %s"_s % array({to_int(expected[enemy_name]), enemy_name}));
        }
    }
}

// Eine echte Sonderbegegnung, mit dem echten Würfler gebaut, durch den
// echten Übergang geschickt: `_begin_encounter_transition()` läuft bis zu
// seinem ersten `await` synchron durch — und bis dahin MUSS der Gegner
// stehen, denn im Original steht er vor der Ansage aus Z. 57.
void TestEncounterEnemyStandsOnThePlayerCell::test_the_transition_draws_the_enemy_before_it_waits() {
    Ref<WorldMapView> scene = _prepared_scene();
    if (scene == nullptr) {
        return;
    }
    Ref<WorldEncounterData> encounter = _rolled_special_encounter();
    if (encounter == nullptr) {
        skip("kein Sonderbegegnungs-Gegner im Katalog -- nichts zu messen"_s);
        scene->queue_free();
        return;
    }
    scene->_begin_encounter_transition(encounter);
    assert_true(scene->_monster_layer != nullptr, "Gegnerebene fehlt"_s);
    if (scene->_monster_layer == nullptr) {
        scene->queue_free();
        return;
    }
    Vector2i center = scene->_viewport_renderer->get_center();
    assert_eq(
        scene->_monster_layer->get_cell_source_id(center), MapTilesetBuilder::SOURCE_ID,
        "Z. 490 `POKE892,54:SYS4361`: der Gegner steht auf dem Spielerfeld, BEVOR gewartet wird"_s);
    assert_eq(
        scene->_monster_layer->get_cell_atlas_coords(center).x,
        MapTilesetBuilder::get_monster_atlas_x_for_enemy_index(encounter->enemy_original_id),
        "mit dem Zeichen des gewuerfelten Gegners (Index %d)"_s % encounter->enemy_original_id);
    // Die Szene wird freigegeben; der Zeitgeber hinter dem `await` findet
    // den Knoten dann nicht mehr im Baum und bricht ab (die Wache steht in
    // `_begin_encounter_transition()`). Ohne sie liefe der Szenenwechsel
    // mitten in den naechsten Test.
    scene->queue_free();
}

// Der Würfler selbst, nicht nachgebaut: er liefert ausschliesslich die drei
// Sonderbegegnungen, und `_build_special_encounter()` traegt die
// `original_id` ein.
Ref<WorldEncounterData> TestEncounterEnemyStandsOnThePlayerCell::_rolled_special_encounter() {
    Ref<GameStateData> state = _game_state();
    if (state == nullptr) {
        return nullptr;
    }
    Ref<WorldEncounterRoller> roller = make<WorldEncounterRoller>();
    for (Ref<WorldEnemyData> enemy : WorldEnemyCatalog::build()) {
        if (!enemy->is_special_encounter_only) {
            continue;
        }
        return roller->_build_special_encounter(
            enemy, Vector2i(65, 89), WorldTileTypes::Id::TERRAIN_SWAMP, state->character->level, WorldTileTypes::TravelMode::FOOT);
    }
    return nullptr;
}

// Ein Wuerfler, der NIE ausloest -- gesetzt VOR `add_child()`, weil der
// Eintritts-Rundenkopf in `_ready()` seit Nr. 93 auch den Begegnungswurf aus
// Z. 10-12 enthaelt. Diese Suite stellt ihre Begegnungen selbst.

// Nr. 371: `$161F` laesst schwarze Felder schwarz. Am Tempel des Weissen
// Zirkels steht das Gebirge im Bild -- jede der 121 Zellen wird geprueft.
void TestEncounterEnemyStandsOnThePlayerCell::test_a_monster_is_drawn_only_where_the_player_can_see() {
    Ref<GameStateData> state = _game_state();
    if (state == nullptr) {
        return;
    }
    state->reset_for_tests();
    state->begin_new_game();
    state->player_map_position = Vector2i(87, 12);
    Ref<WorldMapView> scene = _load_world_scene();
    if (scene == nullptr) {
        return;
    }
    Ref<WorldMonsterSlot> slot = scene->get_monster_state()->slots[0];
    slot->enemy_index = 3;  // SEESCHLANGE
    slot->movement_type = 1;
    scene->_draw_original_viewport();
    Vector2i center = scene->_viewport_renderer->get_center();
    Int hidden = 0;
    TypedArray<Vector2i> wrong;
    for (Int y = -5; y < 6; ++y) {
        for (Int x = -5; x < 6; ++x) {
            slot->offset = Vector2i(x, y);
            scene->_draw_world_monsters();
            Vector2i cell = center + slot->offset;
            bool seen = scene->_viewport_renderer->is_cell_drawable(scene->_last_viewport_cells[cell.y][cell.x]);
            if (!seen) {
                hidden += 1;
            }
            if (seen != scene->_monster_layer->get_cell_source_id(cell) >= 0) {
                wrong.append(slot->offset);
            }
        }
    }
    assert_true(hidden > 0, "ohne verdeckte Felder prueft der Test nichts"_s);
    assert_eq(wrong, TypedArray<Vector2i>());
    scene->queue_free();
}

static const ClassBinder<TestEncounterEnemyStandsOnThePlayerCell> binder_TestEncounterEnemyStandsOnThePlayerCell(
    "TestEncounterEnemyStandsOnThePlayerCell", "res://tests/test_encounter_enemy_stands_on_the_player_cell.gd", [](ClassInfo& c) {
        c.test(
            "test_the_monster_layer_is_drawn_above_the_player",
            &TestEncounterEnemyStandsOnThePlayerCell::test_the_monster_layer_is_drawn_above_the_player);
        c.test(
            "test_a_pursuer_on_the_player_cell_is_drawn_there",
            &TestEncounterEnemyStandsOnThePlayerCell::test_a_pursuer_on_the_player_cell_is_drawn_there);
        c.test(
            "test_the_three_special_encounters_carry_the_original_indices",
            &TestEncounterEnemyStandsOnThePlayerCell::test_the_three_special_encounters_carry_the_original_indices);
        c.test(
            "test_the_transition_draws_the_enemy_before_it_waits",
            &TestEncounterEnemyStandsOnThePlayerCell::test_the_transition_draws_the_enemy_before_it_waits);
        c.test(
            "test_a_monster_is_drawn_only_where_the_player_can_see",
            &TestEncounterEnemyStandsOnThePlayerCell::test_a_monster_is_drawn_only_where_the_player_can_see);
    });

Ref<WorldEncounterData> TestEncounterEnemyStandsOnThePlayerCell::NoEncounterRoller::roll(
    Vector2i _world_position, Int _terrain_id, Ref<CharacterData> _character, Int _travel_mode) {
    return nullptr;
}

static const ClassBinder<TestEncounterEnemyStandsOnThePlayerCell::NoEncounterRoller>
    binder_TestEncounterEnemyStandsOnThePlayerCell_NoEncounterRoller(
        "TestEncounterEnemyStandsOnThePlayerCell::NoEncounterRoller", "", [](ClassInfo&) {

        });

}  // namespace ddd
