#include "game/death/death_flow_controller.h"

#include "game/audio/original_audio_controller.h"
#include "game/boot/runtime_state_rebuild_service.h"
#include "game/core/game_state.h"
#include "game/death/death_scene_controller.h"
#include "game/death/death_state.h"
#include "game/death/death_viewport_snapshot.h"
#include "game/ui/ingame_screen.h"

namespace ddd {

DeathFlowController::DeathFlowController() {
    runtime_rebuild_service = make<RuntimeStateRebuildService>();
}

void DeathFlowController::_ready() {
    if (Engine::is_editor_hint()) {
        return;
    }
    _connect_to_game_state();
}

void DeathFlowController::_connect_to_game_state() {
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state != nullptr
        && !game_state->death_triggered.is_connected(method(this, &DeathFlowController::_on_death_triggered, "_on_death_triggered"_s))) {
        game_state->death_triggered.connect(method(this, &DeathFlowController::_on_death_triggered, "_on_death_triggered"_s));
    }
}

void DeathFlowController::_on_death_triggered(Ref<DeathResult> _result) {
    begin_death_flow();
}

// Oeffentlich testbar (siehe tests/test_death_flow_controller.gd): Schritte
// 2/3 (Szene abbauen, Todesszene starten). Ignoriert einen zweiten Aufruf,
// solange bereits eine Todesabwicklung laeuft (Doppelschutz, analog zu
// DeathService/DeathState -- verhindert einen zweiten Szenenwechsel bei
// theoretisch mehrfachem Signal).
Task<void> DeathFlowController::begin_death_flow() {
    if (_handling_death) {
        co_return;
    }
    _handling_death = true;
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state != nullptr && game_state->death_state != nullptr) {
        game_state->death_state->death_scene_active = true;
        // Abweichung Nr. 290: VOR dem Szenenabbau, sonst ist der Ausschnitt
        // weg. Das Original wechselt den Bildschirm ueberhaupt nicht.
        if (change_scene_on_death) {
            co_await _let_the_last_turn_finish();
        }
        game_state->death_state->death_viewport_snapshot = capture_death_viewport();
    }
    requested_death_scene_path = DEATH_SCENE_PATH;
    transition_count += 1;
    if (!change_scene_on_death) {
        co_return;
    }
    Ref<SceneTree> tree = is_inside_tree() ? get_tree() : Ref<SceneTree>(nullptr);
    if (tree == nullptr) {
        co_return;
    }
    _watch_for_death_scene(tree);
    tree->change_scene_to_file(DEATH_SCENE_PATH);
}

// Nr. 559: ein Bild nach change_scene_to_file() ist die Todesszene noch nicht
// da, wenn der Wechsel aus einem Zeitgeber kommt. Hier stand ein einzelnes
// `await process_frame`; die Verbindung kam nie zustande, und das Spiel blieb
// beim Totenkopf stehen.
void DeathFlowController::_watch_for_death_scene(Ref<SceneTree> tree) {
    if (!tree->scene_changed.is_connected(method(this, &DeathFlowController::_connect_to_death_scene, "_connect_to_death_scene"_s))) {
        tree->scene_changed.connect(
            method(this, &DeathFlowController::_connect_to_death_scene, "_connect_to_death_scene"_s), CONNECT_ONE_SHOT);
    }
}

// Nr. 505: Feuer, Hieb und Treffermeldung laufen im Original VOR der
// Todesmeldung ab. `request_death()` kommt mitten aus dem Zug: Klaenge und
// Texte stehen erst fest, wenn er zu Ende gerechnet ist, deshalb das eine
// Bild Abstand. Eingaben und Leerlaufzaehler gelten ab sofort nicht mehr.
Task<void> DeathFlowController::_let_the_last_turn_finish() {
    Ref<SceneTree> tree = is_inside_tree() ? get_tree() : Ref<SceneTree>(nullptr);
    Ref<Node> scene = tree != nullptr ? tree->current_scene : Ref<Node>(nullptr);
    if (scene == nullptr) {
        co_return;
    }
    scene->set_process(false);
    scene->set_process_input(false);
    scene->set_process_unhandled_input(false);
    scene->set_process_unhandled_key_input(false);
    co_await tree->process_frame;
    if (is_instance_valid(scene)) {
        co_await tree->create_timer(seconds_until_the_last_turn_is_over(scene) + STATUS_REDRAW_SECONDS)->timeout;
    }
}

// Klang, Text und -- wo eine Szene laengere Bilder zeigt -- deren Rest.
double DeathFlowController::seconds_until_the_last_turn_is_over(Ref<Node> scene) {
    double seconds = OriginalAudioController::shared_remaining_turn_seconds();
    Ref<IngameScreen> screen = cast<IngameScreen>(scene->get_node_or_null("IngameScreen"_s));
    if (screen != nullptr) {
        seconds = maxf(seconds, screen->get_pending_reveal_seconds());
    }
    if (scene->has_method("seconds_until_turn_end"_s)) {
        seconds = maxf(seconds, to_float(scene->call("seconds_until_turn_end"_s)));
    }
    return seconds;
}

// Abweichung Nr. 290 -- Schritt 2a: den Kartenausschnitt sichern, bevor
// change_scene_to_file() die Szene freigibt.
//
// Zweistufig, weil das Original es auch ist: `twna` Z. 194/260 legen ERST
// die Leiche auf das Spielerfeld und zeichnen neu (`POKE…,26:SYS4361`), und
// erst danach laeuft Z. 530. Die sterbende Szene bekommt deshalb mit
// `prepare_death_viewport()` die Gelegenheit, ihr Bild noch fertigzustellen;
// sie meldet dabei zurueck, wo die Leiche liegt (`POKE51226,15` faerbt sie
// in Z. 530 um). Die Hoehlen melden ihre gemalten Bilder (Nr. 502). Szenen
// ohne beides liefern schlicht einen leeren Abzug.
//
// `scene` ist im Betrieb immer die laufende Szene; der Parameter existiert,
// damit eine Suite den Abzug an einer selbst geladenen Szene pruefen kann,
// ohne dass `current_scene` im Editor die Hauptszene liefert.
Ref<DeathViewportSnapshot> DeathFlowController::capture_death_viewport(Ref<Node> scene) {
    if (scene == nullptr) {
        Ref<SceneTree> tree = is_inside_tree() ? get_tree() : Ref<SceneTree>(nullptr);
        if (tree == nullptr) {
            return make<DeathViewportSnapshot>();
        }
        scene = tree->current_scene;
    }
    if (scene == nullptr) {
        return make<DeathViewportSnapshot>();
    }
    Dictionary corpse;
    if (scene->has_method("prepare_death_viewport"_s)) {
        Variant reported = scene->call("prepare_death_viewport"_s);
        if (typeof_(reported) == TYPE_DICTIONARY) {
            corpse = reported.to<Dictionary>();
        }
    }
    return DeathViewportSnapshot::capture_from_scene(scene, corpse);
}

void DeathFlowController::_connect_to_death_scene() {
    Ref<SceneTree> tree = is_inside_tree() ? get_tree() : Ref<SceneTree>(nullptr);
    if (tree == nullptr) {
        return;
    }
    Ref<DeathSceneController> death_scene = cast<DeathSceneController>(tree->current_scene);
    if (death_scene != nullptr
        && !death_scene->continue_requested.is_connected(
            method(this, &DeathFlowController::finish_death_and_return_to_title, "finish_death_and_return_to_title"_s))) {
        death_scene->continue_requested.connect(
            method(this, &DeathFlowController::finish_death_and_return_to_title, "finish_death_and_return_to_title"_s), CONNECT_ONE_SHOT);
    }
}

// Oeffentlich testbar: Schritte 4/5 (Runtime verwerfen, Startmenue wieder
// anbieten). Nutzt bewusst den bereits bestehenden zentralen Rebuild-Pfad
// (RuntimeStateRebuildService.rebuild_for_new_game(), siehe
// docs/runtime_state_rebuild.md) -- keine zweite, abweichende
// Aufraeumimplementierung. Kein Autosave, keine Savegame-Aenderung.
void DeathFlowController::finish_death_and_return_to_title() {
    Ref<GameStateData> game_state = _get_game_state();
    if (game_state != nullptr && game_state->death_state != nullptr) {
        game_state->death_state->return_to_title_pending = true;
    }
    discard_runtime(game_state);
    requested_boot_scene_path = BOOT_SCENE_PATH;
    _handling_death = false;
    if (!change_scene_on_death) {
        return;
    }
    Ref<SceneTree> tree = is_inside_tree() ? get_tree() : Ref<SceneTree>(nullptr);
    if (tree != nullptr) {
        tree->change_scene_to_file(BOOT_SCENE_PATH);
    }
}

// Oeffentlich testbar ohne echten SceneTree-Ablauf: baut die Runtime
// vollstaendig neu auf (frisches GameStateData/CharacterData/Quest-/Flag-/
// Mutationszustand, DeathState wieder ALIVE, kein Encounter/Combat, siehe
// RuntimeStateRebuildService.rebuild_for_new_game()). Kein
// Savegame-Lesevorgang.
bool DeathFlowController::discard_runtime(Ref<GameStateData> game_state) {
    if (game_state == nullptr) {
        return false;
    }
    return runtime_rebuild_service->rebuild_for_new_game(game_state);
}

Ref<GameStateData> DeathFlowController::_get_game_state() {
    Ref<SceneTree> tree = cast<SceneTree>(Engine::get_main_loop());
    if (tree == nullptr) {
        return nullptr;
    }
    return cast<GameStateData>(tree->root->get_node_or_null("GameState"_s));
}

static const ClassBinder<DeathFlowController> binder_DeathFlowController(
    "DeathFlowController", "res://scripts/death/death_flow_controller.gd", [](ClassInfo& c) {
        c.field("change_scene_on_death", &DeathFlowController::change_scene_on_death);
        c.method("seconds_until_the_last_turn_is_over", &DeathFlowController::seconds_until_the_last_turn_is_over);
        c.method("_get_game_state", &DeathFlowController::_get_game_state);
    });

}  // namespace ddd
