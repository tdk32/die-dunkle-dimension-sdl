// Uebersetzt aus tests/test_death_keeps_the_map_view.gd
#include "tests/suite.h"

#include "game/character/character_data.h"
#include "game/cities/city_map_renderer.h"
#include "game/combat/combat_action.h"
#include "game/combat/combat_actor_catalog.h"
#include "game/combat/combat_actor_state.h"
#include "game/combat/combat_field_controller.h"
#include "game/combat/combat_state.h"
#include "game/core/game_state.h"
#include "game/death/death_flow_controller.h"
#include "game/death/death_scene_controller.h"
#include "game/death/death_state.h"
#include "game/death/death_viewport_snapshot.h"
#include "game/dragon_lair/dragon_lair_controller.h"
#include "game/dragon_lair/dragon_lair_scene_view.h"
#include "game/locations/skull_keep_controller.h"
#include "game/map/map_tileset_builder.h"
#include "game/map/world_map_view.h"
#include "game/map/world_tile_types.h"
#include "game/map/world_viewport_renderer.h"
#include "game/ui/c64_palette.h"
#include "game/world/world_encounter_data.h"
#include "game/world/world_turn_result.h"

namespace ddd {

// Abweichung Nr. 290 — beim Tod bleibt der **Kartenausschnitt stehen**.
//
// Das Original wechselt den Bildschirm gar nicht. Aus der G64 (`ddd.twna`):
//
//   194 PRINT"GETROFFEN!{9D}";:SYS4361:HP=HP-K:IFHP<1THENHP=0:POKEH,26:SYS4361:K=3:GOTO530
//   260 IFHP<1THENHP=0:POKE892,26:SYS4361:GOTO530
//   285 …HP=HP-30:…:IFHP<1THENK=4:GOTO530
//   530 POKE51226,15:SYS4361:POKE49230,0:GOSUB466:SYS5681:GOSUB527:…
//   534 POKE56295,1:POKE2023,71:POKE198,0:WAIT198,1:POKE2,17:GOTO402
//
// Drei Aussagen, die dieser Bau prüft:
//
// 1. **Der Ausschnitt überlebt den Tod.** Z. 530 ist reine Textausgabe
//    (Nr. 289) plus ein `SYS4361`; erst Z. 534 wartet auf eine Taste, und
//    erst Phase 2 (`twnr`) ersetzt das Bild durch den Totenkopf. Der Port
//    baut die Szene ab und braucht deshalb einen Zellabzug.
// 2. **Die Leiche wird hellgrau.** `POKE51226,15` ist `$C800 + 26`, die
//    gemeinsame Kachelfarbtabelle — nicht der Bildschirm, sondern genau die
//    eine Kachel. Kachel 26 ist die liegende Spielfigur (Nr. 285) und in
//    beiden Atlanten rein weiß, die Modulation trifft den Registerwert
//    deshalb exakt.
// 3. **Der Lavatod legt die Figur nicht.** Z. 285 springt ohne `POKE…,26`
//    direkt zu Z. 530 — der Unterschied zu Z. 260 steht in der Zeile selbst
//    und ist keine Nachlässigkeit dieses Baus.
class TestDeathKeepsTheMapView : public McpTestSuite {
    DDD_CLASS(TestDeathKeepsTheMapView, McpTestSuite)
public:
    inline static const String VIEWPORT_PATH = "IngameScreen/ContentRoot/GameViewportContainer"_s;

    Ref<GameStateData> _created_game_state;

    String suite_name() override;
    Ref<SceneTree> _scene_tree();
    Ref<GameStateData> _game_state();
    Ref<GameStateData> _reset_state();
    void _cleanup_created_state();
    Ref<Node2D> _probe_container();
    Ref<Node2D> _rebuild_target();
    TypedArray<Ref<TileMapLayer>> _layers_of(Ref<Node2D> container);
    void test_the_snapshot_keeps_every_layer_and_cell();
    void test_an_empty_snapshot_builds_nothing();
    void test_the_corpse_cell_gets_its_own_light_grey_layer();
    void test_the_corpse_tile_is_white_in_both_atlases();
    void test_a_poison_death_lays_the_player_down_on_the_map();
    void test_a_lava_death_leaves_the_player_standing();
    void test_the_combat_death_lays_the_figure_down_before_the_death_flow();
    void test_the_combat_field_hands_over_the_battlefield_with_the_corpse();
    void test_the_death_flow_takes_the_snapshot_before_the_scene_falls();
    void test_the_death_scene_puts_the_snapshot_back();
    Ref<WorldEncounterData> _bridge_encounter();
    Ref<WorldMapView> _load_world_scene();
    Ref<CombatFieldController> _load_combat_field();
    Ref<DeathSceneController> _load_death_scene();
    void test_the_dungeon_view_stays_behind_the_death_message();
    void test_the_dragon_stays_behind_the_death_message();
    void test_the_figure_lies_down_in_the_skull_keep();
};

String TestDeathKeepsTheMapView::suite_name() {
    return "death_keeps_the_map_view"_s;
}

Ref<SceneTree> TestDeathKeepsTheMapView::_scene_tree() {
    return cast<SceneTree>(Engine::get_main_loop());
}

Ref<GameStateData> TestDeathKeepsTheMapView::_game_state() {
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

Ref<GameStateData> TestDeathKeepsTheMapView::_reset_state() {
    Ref<GameStateData> state = _game_state();
    assert_true(state != nullptr, "GameState ist nicht verfuegbar"_s);
    state->reset_for_tests();
    return state;
}

void TestDeathKeepsTheMapView::_cleanup_created_state() {
    if (_created_game_state != nullptr) {
        _created_game_state->queue_free();
        _created_game_state = nullptr;
    }
}

// Ein Container mit zwei Ebenen und bekannten Zellen — misst den Abzug
// selbst, ohne eine Spielszene laden zu muessen.
Ref<Node2D> TestDeathKeepsTheMapView::_probe_container() {
    Ref<Node2D> container = make<Node2D>();
    container->name = "GameViewportContainer"_s;
    Ref<TileSet> tile_set = MapTilesetBuilder::build_actor_tileset(16);
    Ref<TileMapLayer> ground = make<TileMapLayer>();
    ground->name = "TileLayer"_s;
    ground->tile_set = tile_set;
    ground->position = Vector2(8.0, 8.0);
    ground->z_index = 0;
    container->add_child(ground);
    ground->set_cell(Vector2i(0, 0), MapTilesetBuilder::SOURCE_ID, Vector2i(0, 0));
    ground->set_cell(Vector2i(1, 0), MapTilesetBuilder::SOURCE_ID, Vector2i(1, 0));
    Ref<TileMapLayer> actors = make<TileMapLayer>();
    actors->name = "ActorLayer"_s;
    actors->tile_set = tile_set;
    actors->position = Vector2(8.0, 8.0);
    actors->z_index = 10;
    container->add_child(actors);
    actors->set_cell(Vector2i(5, 5), MapTilesetBuilder::SOURCE_ID, Vector2i(5, 0));
    _scene_tree()->root->add_child(container);
    return container;
}

Ref<Node2D> TestDeathKeepsTheMapView::_rebuild_target() {
    Ref<Node2D> target = make<Node2D>();
    target->name = "RebuildTarget"_s;
    _scene_tree()->root->add_child(target);
    return target;
}

TypedArray<Ref<TileMapLayer>> TestDeathKeepsTheMapView::_layers_of(Ref<Node2D> container) {
    TypedArray<Ref<TileMapLayer>> layers;
    for (Ref<Node> child : container->get_children()) {
        Ref<TileMapLayer> layer = cast<TileMapLayer>(child);
        if (layer != nullptr) {
            layers.append(layer);
        }
    }
    return layers;
}

// Aussage 1a: jede Ebene und jede belegte Zelle kommt mit — der Abzug ist
// das, was `SYS4361` stehen laesst.
void TestDeathKeepsTheMapView::test_the_snapshot_keeps_every_layer_and_cell() {
    Ref<Node2D> container = _probe_container();
    Ref<DeathViewportSnapshot> snapshot = DeathViewportSnapshot::capture_from_container(container);
    assert_eq(snapshot->layers.size(), 2, "beide Ebenen des Kartenbereichs"_s);
    assert_eq(snapshot->cell_count(), 3, "zwei Gelaendezellen und die Spielfigur"_s);
    Ref<Node2D> target = _rebuild_target();
    assert_eq(snapshot->rebuild_into(target), 2, "beide Ebenen werden wieder aufgesetzt"_s);
    TypedArray<Ref<TileMapLayer>> rebuilt = _layers_of(target);
    assert_eq(rebuilt.size(), 2);
    Int total = 0;
    for (Ref<TileMapLayer> layer : rebuilt) {
        total += layer->get_used_cells().size();
        assert_true(layer->tile_set != nullptr, "ohne TileSet waere die Ebene leer"_s);
    }
    assert_eq(total, 3, "kein Zellverlust beim Wiederaufsetzen"_s);
    assert_eq(rebuilt[0]->position, Vector2(8.0, 8.0), "der Bildursprung reist mit"_s);
    assert_eq(rebuilt[1]->z_index, 10, "und die Schichtreihenfolge auch"_s);
    container->queue_free();
    target->queue_free();
}

// Aussage 1b: ohne Abzug bleibt der Bereich leer — genau der bisherige
// Stand. Das gilt fuer den 3D-Dungeon, der gar keine Kachelansicht hat.
void TestDeathKeepsTheMapView::test_an_empty_snapshot_builds_nothing() {
    Ref<DeathViewportSnapshot> snapshot = make<DeathViewportSnapshot>();
    assert_true(snapshot->is_empty());
    Ref<Node2D> target = _rebuild_target();
    assert_eq(snapshot->rebuild_into(target), 0);
    assert_eq(_layers_of(target).size(), 0);
    target->queue_free();
}

// Aussage 2: `POKE51226,15` faerbt NUR die Leiche. Sie bekommt deshalb eine
// eigene Ebene mit der Modulation, und ihre Ursprungsebene traegt sie nicht
// mehr — sonst stuende sie doppelt da, einmal weiss.
void TestDeathKeepsTheMapView::test_the_corpse_cell_gets_its_own_light_grey_layer() {
    Ref<Node2D> container = _probe_container();
    Ref<DeathViewportSnapshot> snapshot = DeathViewportSnapshot::capture_from_container(
        container, dict({{"corpse_layer"_s, "ActorLayer"_s}, {"corpse_cell"_s, Vector2i(5, 5)}}));
    assert_true(snapshot->has_corpse);
    Ref<Node2D> target = _rebuild_target();
    snapshot->rebuild_into(target);
    Ref<TileMapLayer> corpse = cast<TileMapLayer>(target->get_node_or_null(DeathViewportSnapshot::CORPSE_LAYER_NAME));
    assert_true(corpse != nullptr, "die Leiche braucht eine eigene Ebene fuer die Umfaerbung"_s);
    if (corpse != nullptr) {
        assert_eq(corpse->get_used_cells().size(), 1, "genau eine Zelle wird umgefaerbt"_s);
        assert_eq(corpse->get_cell_atlas_coords(Vector2i(5, 5)), Vector2i(5, 0), "und es ist die Kachel 26 aus dem Akteuratlas"_s);
        assert_eq(corpse->modulate, C64Palette::color(15), "POKE51226,15 -- Farbe 15 ist hellgrau"_s);
    }
    Ref<TileMapLayer> actors = cast<TileMapLayer>(target->get_node_or_null("DeathActorLayer"_s));
    assert_true(actors != nullptr);
    if (actors != nullptr) {
        assert_eq(actors->get_used_cells().size(), 0, "die Zelle darf nicht zusaetzlich in Weiss stehen bleiben"_s);
    }
    container->queue_free();
    target->queue_free();
}

// Die Farbe ist nicht geschaetzt: die Leichenkachel ist in BEIDEN Atlanten
// rein weiss (`foreground_color_index: 1`), eine Modulation mit Farbe 15
// ergibt deshalb genau den Registerwert und nichts dazwischen.
void TestDeathKeepsTheMapView::test_the_corpse_tile_is_white_in_both_atlases() {
    Dictionary world = MapTilesetBuilder::load_actor_tile_data();
    bool found_world = false;
    for (Variant actor : each<Variant>(world.get("actors"_s, Array()))) {
        if (to_int(invoke(actor, "get"_s, "graphic_id"_s, -1)) == MapTilesetBuilder::PLAYER_DOWN_GRAPHIC_ID) {
            found_world = true;
            assert_eq(to_int(invoke(actor, "get"_s, "foreground_color_index"_s, -1)), 1, "world_actors_16x16.json: Kachel 26 ist weiss"_s);
        }
    }
    assert_true(found_world, "Kachel 26 fehlt im Weltkarten-Akteuratlas (Nr. 285)"_s);
    Dictionary combat = CombatActorCatalog::get_player_actor(true);
    assert_false(combat.is_empty(), "player_down fehlt im Kampfatlas"_s);
    assert_eq(to_int(combat.get("foreground_color_index"_s, -1)), 1, "combat_actors.json: player_down ist weiss"_s);
}

// Z. 260: Gift- und Hungertod legen die Figur auf das Spielerfeld, und das
// ist im Port die Mitte des 11x11-Ausschnitts auf der Akteurebene.
void TestDeathKeepsTheMapView::test_a_poison_death_lays_the_player_down_on_the_map() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->player_map_position = Vector2i(65, 89);
    Ref<WorldMapView> scene = _load_world_scene();
    Ref<WorldTurnResult> death = make<WorldTurnResult>();
    death->is_dead = true;
    death->death_cause = WorldTurnResult::DeathCause::POISON;
    scene->_last_death_result = death;
    // Nr. 505: der Abzug kommt erst, wenn der Zug fertig gemeldet ist.
    scene->_update_status();
    Dictionary reported = scene->prepare_death_viewport();
    assert_false(reported.is_empty(), "Z. 260 meldet die Leichenzelle"_s);
    Vector2i center = scene->get_viewport_renderer()->get_center();
    assert_eq(reported.get("corpse_cell"_s, Vector2i(-1, -1)), center, "Pufferzelle 892 ist die Mitte des Ausschnitts"_s);
    assert_eq(to_string(reported.get("corpse_layer"_s, ""_s)), "ActorLayer"_s);
    Int expected_atlas = MapTilesetBuilder::get_actor_atlas_x_for_graphic_id(MapTilesetBuilder::PLAYER_DOWN_GRAPHIC_ID);
    assert_eq(
        scene->get_actor_layer()->get_cell_atlas_coords(center), Vector2i(expected_atlas, 0),
        "POKE892,26 -- die liegende Figur, nicht die stehende"_s);
    // Und der Abzug traegt sie als Leiche weiter.
    Ref<DeathViewportSnapshot> snapshot = DeathViewportSnapshot::capture_from_scene(scene, reported);
    assert_true(snapshot->has_corpse);
    assert_eq(snapshot->corpse_cell, center);
    assert_true(snapshot->cell_count() > 1, "der ganze Ausschnitt, nicht nur die Leiche"_s);
    scene->queue_free();
    _cleanup_created_state();
}

// Aussage 3: Z. 285 hat kein `POKE…,26`. Wer verbrennt, bleibt stehen — auf
// seinem Feld liegt der Ereignismarker, den Z. 285 gesetzt und nie
// zurueckgenommen hat.
void TestDeathKeepsTheMapView::test_a_lava_death_leaves_the_player_standing() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->player_map_position = Vector2i(65, 89);
    Ref<WorldMapView> scene = _load_world_scene();
    Vector2i center = scene->get_viewport_renderer()->get_center();
    Vector2i standing = scene->get_actor_layer()->get_cell_atlas_coords(center);
    Ref<WorldTurnResult> death = make<WorldTurnResult>();
    death->is_dead = true;
    death->death_cause = WorldTurnResult::DeathCause::BURNED;
    scene->_last_death_result = death;
    assert_true(scene->prepare_death_viewport().is_empty(), "Z. 285 springt ohne POKE 26 direkt zu Z. 530"_s);
    assert_eq(scene->get_actor_layer()->get_cell_atlas_coords(center), standing, "die Figur auf dem Feld bleibt unveraendert"_s);
    // Nr. 506: darueber liegt weiter das orange Zeichen 23.
    assert_eq(
        scene->_effect_layer->get_cell_atlas_coords(center),
        Vector2i(MapTilesetBuilder::get_marker_atlas_x_for_color(WorldMapView::LAVA_MARKER_COLOR_INDEX), 0));
    scene->queue_free();
    _cleanup_created_state();
}

// Z. 194 legt die Figur, BEVOR Z. 530 laeuft. Im Port heisst das: wenn
// `death_triggered` feuert — und damit der Abzug gezogen wird —, muss die
// Spielergrafik schon 26 sein. Bis 2026-09-08 stand die Zeile danach.
void TestDeathKeepsTheMapView::test_the_combat_death_lays_the_figure_down_before_the_death_flow() {
    Ref<GameStateData> state = _reset_state();
    bool found = false;
    for (Int seed_value = 0; seed_value < 300; ++seed_value) {
        Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
        rng->set_seed(seed_value);
        Ref<CharacterData> character = make<CharacterData>();
        character->character_name = "TESTHELD"_s;
        character->vitality = 1;
        character->vitality_max = 99;
        character->strength = 10;
        Ref<CombatState> combat = make<CombatState>();
        combat->initialize_from_encounter(_bridge_encounter(), rng);
        combat->character = character;
        combat->game_state = state;
        state->character = character;
        state->death_state = make<DeathState>();
        combat->enemy_actors[0]->position = combat->player_actor->position + Vector2i::RIGHT;
        Array graphic_at_signal = array({-1});
        Callable handler =
            lambda(this, [=, this](Variant _result) mutable -> void { graphic_at_signal.set(0, combat->player_actor->graphic_id); });
        state->death_triggered.connect(handler);
        Ref<CombatAction> action = make<CombatAction>();
        action->actor_instance_id = combat->player_actor->actor_instance_id;
        action->action_type = CombatAction::Type::WAIT;
        combat->apply_player_action(action);
        state->death_triggered.disconnect(handler);
        if (character->vitality <= 0) {
            found = true;
            assert_eq(
                graphic_at_signal[0], MapTilesetBuilder::PLAYER_DOWN_GRAPHIC_ID,
                "Z. 194: POKEH,26 steht VOR GOTO530 -- sonst faengt der Abzug die stehende Figur"_s);
            break;
        }
    }
    assert_true(found, "kein toedlicher Treffer innerhalb von 300 Seeds"_s);
    _cleanup_created_state();
}

// Und der Kampf (Z. 194): das Kampffeld liefert einen vollstaendigen Abzug
// mit der liegenden Figur auf ihrem Feld. Das ist das `SYS4361` direkt hinter
// `POKEH,26` -- die Zugschleife zeichnet nach einem toedlichen Zug sonst
// nicht mehr.
void TestDeathKeepsTheMapView::test_the_combat_field_hands_over_the_battlefield_with_the_corpse() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->character->character_name = "TESTHELD"_s;
    state->player_map_position = Vector2i(70, 70);
    state->begin_encounter(_bridge_encounter());
    Ref<CombatFieldController> scene = _load_combat_field();
    assert_true(state->has_active_combat(), "der Kampf muss stehen"_s);
    if (!state->has_active_combat()) {
        scene->queue_free();
        _cleanup_created_state();
        return;
    }
    Ref<CombatState> combat = state->active_combat;
    // Was Z. 194 tut, bevor es nach Z. 530 springt.
    combat->character->vitality = 0;
    combat->_set_player_graphic(true);
    Dictionary reported = scene->prepare_death_viewport();
    assert_eq(to_string(reported.get("corpse_layer"_s, ""_s)), "CombatActorLayer"_s);
    assert_eq(reported.get("corpse_cell"_s, Vector2i(-1, -1)), combat->player_actor->position);
    Ref<DeathViewportSnapshot> snapshot = DeathViewportSnapshot::capture_from_scene(scene, reported);
    assert_true(snapshot->has_corpse);
    assert_true(snapshot->layers.size() >= 2, "Gelaende UND Akteure des Kampffelds"_s);
    assert_true(snapshot->cell_count() > 10, "das ganze Kampffeld, nicht nur die Leiche"_s);
    Int expected = to_int(CombatActorCatalog::get_player_actor(true)["atlas_position"_s]["x"_s]);
    assert_eq(
        scene->get_actor_layer()->get_cell_atlas_coords(combat->player_actor->position), Vector2i(expected, 0),
        "POKEH,26 -- auf dem Kampffeld liegt die Figur"_s);
    scene->queue_free();
    _cleanup_created_state();
}

// Die Verkabelung: `begin_death_flow()` zieht den Abzug, BEVOR es die Szene
// wechselt — danach gibt es keinen Ausschnitt mehr zu sichern. Und
// `capture_death_viewport()` fragt die sterbende Szene vorher nach ihrer
// Leiche (`prepare_death_viewport()`), so wie Z. 260 vor Z. 530 steht.
void TestDeathKeepsTheMapView::test_the_death_flow_takes_the_snapshot_before_the_scene_falls() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->player_map_position = Vector2i(65, 89);
    state->death_state = make<DeathState>();
    Ref<DeathFlowController> flow = make<DeathFlowController>();
    flow->change_scene_on_death = false;
    _scene_tree()->root->add_child(flow);
    flow->begin_death_flow();
    assert_true(state->death_state->death_viewport_snapshot != nullptr, "der Abzug muss vor dem Szenenwechsel im DeathState stehen"_s);
    Ref<WorldMapView> scene = _load_world_scene();
    Ref<WorldTurnResult> death = make<WorldTurnResult>();
    death->is_dead = true;
    death->death_cause = WorldTurnResult::DeathCause::STARVATION;
    scene->_last_death_result = death;
    Ref<DeathViewportSnapshot> snapshot = flow->capture_death_viewport(scene);
    assert_false(snapshot->is_empty(), "die Weltkarte liefert Ebenen"_s);
    assert_true(snapshot->has_corpse, "capture_death_viewport() muss prepare_death_viewport() rufen -- Z. 260 vor Z. 530"_s);
    assert_eq(snapshot->corpse_cell, scene->get_viewport_renderer()->get_center());
    scene->queue_free();
    flow->queue_free();
    _cleanup_created_state();
}

// Die Todesszene setzt den Abzug in Phase 1 auf …
void TestDeathKeepsTheMapView::test_the_death_scene_puts_the_snapshot_back() {
    Ref<GameStateData> state = _reset_state();
    state->begin_new_game();
    state->death_state = make<DeathState>();
    Ref<Node2D> container = _probe_container();
    state->death_state->death_viewport_snapshot = DeathViewportSnapshot::capture_from_container(
        container, dict({{"corpse_layer"_s, "ActorLayer"_s}, {"corpse_cell"_s, Vector2i(5, 5)}}));
    container->queue_free();
    Ref<DeathSceneController> scene = _load_death_scene();
    if (scene == nullptr) {
        _cleanup_created_state();
        return;
    }
    Ref<Node2D> viewport = cast<Node2D>(scene->get_node_or_null(VIEWPORT_PATH));
    assert_true(viewport != nullptr);
    if (viewport != nullptr) {
        assert_eq(_layers_of(viewport).size(), 3, "zwei Ebenen des Ausschnitts plus die umgefaerbte Leiche"_s);
        assert_true(
            viewport->get_node_or_null(DeathViewportSnapshot::CORPSE_LAYER_NAME) != nullptr,
            "die Leiche liegt grau auf dem Todesfeld (POKE51226,15)"_s);
    }
    // … und Phase 2 (`twnr`) raeumt ihn fuer den Totenkopf weg.
    scene->begin_skull_phase();
    if (viewport != nullptr) {
        for (Ref<TileMapLayer> layer : _layers_of(viewport)) {
            assert_true(layer->is_queued_for_deletion(), "erst der Totenkopf ersetzt den Ausschnitt"_s);
        }
    }
    // Nr. 338: der Totenkopf selbst blendet erst mit Z. 3021 ein -- die
    // Animation laeuft, das Kartenfeld ist bis dahin leer.
    assert_true(scene->_skull_image != nullptr && !scene->_skull_image->visible);
    assert_true(scene->get_animation() != nullptr, "die Animation des Todesbildschirms"_s);
    scene->queue_free();
    _cleanup_created_state();
}

Ref<WorldEncounterData> TestDeathKeepsTheMapView::_bridge_encounter() {
    Ref<WorldEncounterData> encounter = make<WorldEncounterData>("death_viewport_test"_s);
    encounter->enemy_name = "Brueckentrolle"_s;
    encounter->enemy_count = 1;
    encounter->terrain_id = WorldTileTypes::Id::TERRAIN_BRIDGE;
    encounter->world_position = Vector2i(70, 70);
    encounter->player_level = 1;
    encounter->travel_mode = WorldTileTypes::TravelMode::FOOT;
    encounter->return_scene = "res://scenes/combat/combat_field.tscn"_s;
    return encounter;
}

Ref<WorldMapView> TestDeathKeepsTheMapView::_load_world_scene() {
    Ref<PackedScene> packed = cast<PackedScene>(load("res://scenes/map/world_map.tscn"_s));
    assert_true(packed != nullptr, "world_map.tscn konnte nicht geladen werden"_s);
    Ref<WorldMapView> scene = cast<WorldMapView>(packed->instantiate());
    assert_true(scene != nullptr, "world_map.tscn hat kein WorldMapView-Skript"_s);
    _scene_tree()->root->add_child(scene);
    if (!scene->is_node_ready()) {
        scene->propagate_notification(Node::NOTIFICATION_READY);
    }
    return scene;
}

Ref<CombatFieldController> TestDeathKeepsTheMapView::_load_combat_field() {
    Ref<PackedScene> packed = cast<PackedScene>(load("res://scenes/combat/combat_field.tscn"_s));
    assert_true(packed != nullptr, "combat_field.tscn konnte nicht geladen werden"_s);
    Ref<CombatFieldController> scene = cast<CombatFieldController>(packed->instantiate());
    assert_true(scene != nullptr, "combat_field.tscn hat kein CombatFieldController-Skript"_s);
    Ref<RandomNumberGenerator> rng = make<RandomNumberGenerator>();
    rng->set_seed(1);
    scene->set_rng(rng);
    _scene_tree()->root->add_child(scene);
    if (!scene->is_node_ready()) {
        scene->propagate_notification(Node::NOTIFICATION_READY);
    }
    return scene;
}

Ref<DeathSceneController> TestDeathKeepsTheMapView::_load_death_scene() {
    Ref<PackedScene> packed =
        cast<PackedScene>(ResourceLoader::load("res://scenes/death/death_scene.tscn"_s, ""_s, ResourceLoader::CACHE_MODE_IGNORE_DEEP));
    assert_true(packed != nullptr, "death_scene.tscn konnte nicht geladen werden"_s);
    if (packed == nullptr) {
        return nullptr;
    }
    Ref<DeathSceneController> scene = cast<DeathSceneController>(packed->instantiate());
    _scene_tree()->root->add_child(scene);
    if (!scene->is_node_ready()) {
        scene->propagate_notification(Node::NOTIFICATION_READY);
    }
    return scene;
}

// Nr. 502: `twnm`/`twnp` Z. 13000 ff. schreiben nur ins Meldungsfenster. Die
// Ansicht samt Gegner, die Kopfzeile und der Kompass bleiben stehen.
void TestDeathKeepsTheMapView::test_the_dungeon_view_stays_behind_the_death_message() {
    Ref<ImageTexture> texture = ImageTexture::create_from_image(Image::create_empty(176, 176, false, Image::FORMAT_RGBA8));
    Ref<DeathViewportSnapshot> snapshot = DeathViewportSnapshot::capture_from_container(
        nullptr,
        dict(
            {{"pictures"_s,
              array({dict(
                  {{"texture"_s, texture}, {"position"_s, Vector2(8.0, 8.0)}, {"scale"_s, Vector2::ONE}, {"modulate"_s, Color::WHITE}})})},
             {"map_name"_s, "GEWÖLBE  2"_s},
             {"compass"_s, "SÜDEN"_s}}));
    assert_false(snapshot->is_empty());
    assert_eq(snapshot->map_name, "GEWÖLBE  2"_s);
    assert_eq(snapshot->compass, "SÜDEN"_s);
    Ref<Node2D> target = make<Node2D>();
    assert_eq(snapshot->rebuild_into(target), 1);
    assert_eq(cast<TextureRect>(target->get_child(0))->texture, texture);
    assert_eq(cast<TextureRect>(target->get_child(0))->position, Vector2(8.0, 8.0));
    target->free();
}

// Nr. 504: `twnn` Z. 2052 legt die Figur hin, Z. 13000 laesst das Bild stehen.
void TestDeathKeepsTheMapView::test_the_dragon_stays_behind_the_death_message() {
    Ref<DragonLairSceneView> view = make<DragonLairSceneView>();
    view->_build_nodes();
    view->refresh_from_heads(array({0, 100, 100}));
    view->update_player_position(4, 9);
    Ref<DragonLairController> controller = make<DragonLairController>();
    controller->_scene_view = view;
    Ref<DeathViewportSnapshot> snapshot = DeathViewportSnapshot::capture_from_container(nullptr, controller->prepare_death_viewport());
    assert_eq(snapshot->pictures.size(), 3, "Hintergrund, eine Wundmarke, die Figur"_s);
    Dictionary fallen = snapshot->pictures[-1];
    assert_eq(fallen["position"_s], DragonLairSceneView::VIEWPORT_ORIGIN + Vector2(64.0, 144.0));
    assert_eq(fallen["modulate"_s], C64Palette::color(15));
    assert_eq(cast<AtlasTexture>(fallen["texture"_s])->atlas->resource_path, MapTilesetBuilder::ACTOR_ATLAS_PATH);
    controller->free();
    view->free();
}

// Nr. 504: `twnq` Z. 13000 `POKE892,26` -- grau nur im Waechterkampf (Z. 1231).
void TestDeathKeepsTheMapView::test_the_figure_lies_down_in_the_skull_keep() {
    for (bool guarded : array_of<bool>({true, false})) {
        Ref<GameStateData> state = _reset_state();
        state->begin_new_game();
        Ref<SkullKeepController> scene =
            cast<SkullKeepController>(cast<PackedScene>(load("res://scenes/locations/skull_keep.tscn"_s))->instantiate());
        _scene_tree()->root->add_child(scene);
        if (!scene->is_node_ready()) {
            scene->propagate_notification(Node::NOTIFICATION_READY);
        }
        scene->_is_combat_field_open = guarded;
        assert_true(scene->has_method("prepare_death_viewport"_s));
        scene->prepare_death_viewport();
        assert_eq(scene->_actor_layer->get_cell_atlas_coords(CityMapRenderer::VIEWPORT_SIZE / 2), Vector2i(26, 0));
        assert_eq(scene->_tile_data(26)->modulate, C64Palette::color(guarded ? 15 : 11));
        scene->queue_free();
    }
}

static const ClassBinder<TestDeathKeepsTheMapView> binder_TestDeathKeepsTheMapView(
    "TestDeathKeepsTheMapView", "res://tests/test_death_keeps_the_map_view.gd", [](ClassInfo& c) {
        c.test("test_the_snapshot_keeps_every_layer_and_cell", &TestDeathKeepsTheMapView::test_the_snapshot_keeps_every_layer_and_cell);
        c.test("test_an_empty_snapshot_builds_nothing", &TestDeathKeepsTheMapView::test_an_empty_snapshot_builds_nothing);
        c.test(
            "test_the_corpse_cell_gets_its_own_light_grey_layer",
            &TestDeathKeepsTheMapView::test_the_corpse_cell_gets_its_own_light_grey_layer);
        c.test("test_the_corpse_tile_is_white_in_both_atlases", &TestDeathKeepsTheMapView::test_the_corpse_tile_is_white_in_both_atlases);
        c.test(
            "test_a_poison_death_lays_the_player_down_on_the_map",
            &TestDeathKeepsTheMapView::test_a_poison_death_lays_the_player_down_on_the_map);
        c.test("test_a_lava_death_leaves_the_player_standing", &TestDeathKeepsTheMapView::test_a_lava_death_leaves_the_player_standing);
        c.test(
            "test_the_combat_death_lays_the_figure_down_before_the_death_flow",
            &TestDeathKeepsTheMapView::test_the_combat_death_lays_the_figure_down_before_the_death_flow);
        c.test(
            "test_the_combat_field_hands_over_the_battlefield_with_the_corpse",
            &TestDeathKeepsTheMapView::test_the_combat_field_hands_over_the_battlefield_with_the_corpse);
        c.test(
            "test_the_death_flow_takes_the_snapshot_before_the_scene_falls",
            &TestDeathKeepsTheMapView::test_the_death_flow_takes_the_snapshot_before_the_scene_falls);
        c.test("test_the_death_scene_puts_the_snapshot_back", &TestDeathKeepsTheMapView::test_the_death_scene_puts_the_snapshot_back);
        c.test(
            "test_the_dungeon_view_stays_behind_the_death_message",
            &TestDeathKeepsTheMapView::test_the_dungeon_view_stays_behind_the_death_message);
        c.test("test_the_dragon_stays_behind_the_death_message", &TestDeathKeepsTheMapView::test_the_dragon_stays_behind_the_death_message);
        c.test("test_the_figure_lies_down_in_the_skull_keep", &TestDeathKeepsTheMapView::test_the_figure_lies_down_in_the_skull_keep);
    });

}  // namespace ddd
