#include "game/dungeon3d/dungeon_camera_motion_controller.h"

#include "game/dungeon3d/dungeon_runtime_state.h"

namespace ddd {

void DungeonCameraMotionController::_ready() {
    if (camera == nullptr) {
        camera = cast<Camera3D>(get_node_or_null("Camera3D"_s));
    }
}

Vector3 DungeonCameraMotionController::grid_to_world(Int row, Int col) {
    return Vector3(col * CELL_SIZE, EYE_HEIGHT, row * CELL_SIZE);
}

// Setzt die Kamera sofort ohne Animation (Initialisierung, Ebenenwechsel,
// Tests).
void DungeonCameraMotionController::snap_to(Int row, Int col, Int facing) {
    if (camera == nullptr) {
        return;
    }
    if (_tween != nullptr && _tween->is_valid()) {
        _tween->kill();
    }
    _animation_generation += 1;  // invalidiert jeden noch ausstehenden Watchdog einer vorherigen Animation.
    bool was_busy = is_busy;
    is_busy = false;
    camera->position = grid_to_world(row, col);
    camera->quaternion = _target_quaternion(facing);
    if (was_busy) {
        animation_finished.emit();
    }
}

// Animiert von der aktuellen Kameraposition zur neuen Raster-/
// Blickrichtungskombination. Waehrend der Animation ist is_busy true --
// der aufrufende Controller muss in dieser Zeit jede weitere Eingabe
// ignorieren (siehe dungeon_3d_controller.gd).
void DungeonCameraMotionController::animate_to(Int row, Int col, Int facing, bool is_turn_only) {
    if (camera == nullptr) {
        return;
    }
    if (instant) {
        snap_to(row, col, facing);
        return;
    }
    if (_tween != nullptr && _tween->is_valid()) {
        _tween->kill();
    }
    is_busy = true;
    Vector3 target_position = grid_to_world(row, col);
    Quaternion target_quaternion = _target_quaternion(facing);
    double duration = is_turn_only ? turn_duration : move_duration;
    _tween = create_tween();
    _tween->set_parallel(true);
    _tween->tween_property(camera, "position"_s, target_position, duration);
    _tween->tween_property(camera, "quaternion"_s, target_quaternion, duration);
    _tween->set_parallel(false);
    _tween->finished.connect(
        method(this, &DungeonCameraMotionController::_on_animation_finished, "_on_animation_finished"_s), CONNECT_ONE_SHOT);
    // Sicherheitsnetz gegen dauerhafte Eingabesperre (siehe
    // docs/dungeon3d_camera_and_movement.md): sollte das `finished`-Signal
    // aus irgendeinem Grund nie feuern (z. B. Engine-Hauptschleife friert
    // voruebergehend ein, weil das Spielfenster den OS-Fokus verliert --
    // in dieser Entwicklungsumgebung beobachtet, siehe
    // .claude/skills/ddd-reverse-engineering/SKILL.md Abschnitt 8), erzwingt
    // dieser Watchdog nach `duration` plus Sicherheitsspanne den Endzustand.
    // Wirkt im Normalfall nie, da `_on_animation_finished()` dank
    // `CONNECT_ONE_SHOT` beim regulaeren Tween-Abschluss bereits laeuft und
    // `is_busy` dann schon false ist.
    //
    // Wichtiger Fehlerkorrektur-Hinweis (Live-Test): Ein Watchdog aus einem
    // FRUEHEREN, laengst normal abgeschlossenen `animate_to()`-Aufruf durfte
    // NICHT mehr wirken, wenn er (verspaetet, nach `duration + 1.0`s) erst
    // feuert, waehrend zwischenzeitlich schon mehrere WEITERE Schritte
    // gelaufen sind -- sonst wirft er die Kamera auf eine laengst veraltete
    // Rasterposition zurueck, obwohl der echte Zustand (DungeonRuntimeState)
    // schon viel weiter ist ("Anzeige zeigt altes Feld, Spieler steht aber
    // schon davor"). Der reine `is_busy`-Check reichte dafuer NICHT aus, da
    // `is_busy` zum Zeitpunkt des verspaeteten Feuerns durch eine ganz andere,
    // neuere Animation ebenfalls wieder true sein kann. Der
    // Generationszaehler stellt sicher, dass nur der Watchdog der jeweils
    // AKTUELLEN Animation etwas bewirken darf.
    _animation_generation += 1;
    Int generation = _animation_generation;
    get_tree()
        ->create_timer(duration + 1.0)
        ->timeout.connect(method(this, &DungeonCameraMotionController::_on_watchdog_timeout, "_on_watchdog_timeout"_s)
                              .bind(generation, target_position, target_quaternion));
}

Quaternion DungeonCameraMotionController::_target_quaternion(Int facing) {
    return Basis::looking_at(DungeonRuntimeState::forward_vector(facing), Vector3::UP).get_rotation_quaternion();
}

void DungeonCameraMotionController::_on_animation_finished() {
    is_busy = false;
    animation_finished.emit();
}

void DungeonCameraMotionController::_on_watchdog_timeout(Int generation, Vector3 target_position, Quaternion target_quaternion) {
    // Veralteter Watchdog einer laengst abgeschlossenen/ueberholten
    // Animation -- siehe Kommentar in `animate_to()`. Nicht mehr die
    // aktuelle Generation, also nichts tun, egal was `is_busy` gerade sagt.
    if (generation != _animation_generation) {
        return;
    }
    if (!is_busy || camera == nullptr) {
        return;
    }
    push_warning(
        "DungeonCameraMotionController: Animation-Watchdog ausgeloest -- Tween ist nicht regulaer fertig geworden, erzwinge Endzustand."_s);
    if (_tween != nullptr && _tween->is_valid()) {
        _tween->kill();
    }
    camera->position = target_position;
    camera->quaternion = target_quaternion;
    is_busy = false;
    animation_finished.emit();
}

static const ClassBinder<DungeonCameraMotionController> binder_DungeonCameraMotionController(
    "DungeonCameraMotionController", "res://scripts/dungeon3d/dungeon_camera_motion_controller.gd", [](ClassInfo& c) {
        c.field("move_duration", &DungeonCameraMotionController::move_duration);
        c.field("turn_duration", &DungeonCameraMotionController::turn_duration);
        c.field("instant", &DungeonCameraMotionController::instant);
        c.method("_on_animation_finished", &DungeonCameraMotionController::_on_animation_finished);
    });

}  // namespace ddd
