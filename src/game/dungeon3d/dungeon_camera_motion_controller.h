// Uebersetzt aus scripts/dungeon3d/dungeon_camera_motion_controller.gd
#pragma once

#include "engine/engine.h"
#include "game/dungeon3d/dungeon_geometry_builder.h"

namespace ddd {

// Kamera auf Rastermittelpunkt, feste Augenhoehe, nur 90-Grad-Drehungen,
// atomare Bewegung, Eingabe waehrend der Animation gesperrt (siehe
// docs/dungeon3d_camera_and_movement.md). Kennt selbst KEINE Dungeon-Logik
// (reine Darstellungsschicht) -- erhaelt Rasterkoordinate/Blickrichtung von
// aussen (dungeon_3d_view.gd/dungeon_3d_controller.gd) und leitet daraus
// den Kamera-Transform ab. Position/Blickrichtung werden NIE hier
// gespeichert -- DungeonRuntimeState bleibt die einzige Quelle der
// Wahrheit (Architekturregel).
class DungeonCameraMotionController : public Node3D {
    DDD_CLASS(DungeonCameraMotionController, Node3D)
public:
    static constexpr double CELL_SIZE = DungeonGeometryBuilder::CELL_SIZE;
    static constexpr double EYE_HEIGHT = DungeonGeometryBuilder::EYE_HEIGHT;

    // Feuert jedes Mal, wenn `is_busy` von true auf false wechselt (regulaeres
    // Animationsende, Watchdog-Notfall oder `snap_to()`). dungeon_3d_controller.gd
    // nutzt dies, um eine waehrend der Sperre zwischengespeicherte Eingabe
    // nachzuholen (siehe docs/dungeon3d_camera_and_movement.md Abschnitt
    // "Eingabepufferung").
    Signal animation_finished{this, "animation_finished"_s};

    // Konfigurierbare Animationsdauern (Sekunden).
    double move_duration = 0.18;
    double turn_duration = 0.14;
    // Fuer Tests/Editor-Vorschau: keine Tween-Wartezeit, Transform sofort setzen.
    bool instant = false;
    Ref<Camera3D> camera;
    bool is_busy = false;
    Ref<Tween> _tween;
    // Generationszaehler gegen veraltete Watchdog-Timer (siehe
    // `_on_watchdog_timeout()`): jeder `animate_to()`-Aufruf erhoeht diesen Wert
    // und bindet ihn an seinen eigenen Watchdog. Ein Watchdog, dessen Wert nicht
    // mehr dem aktuellen Zaehler entspricht, gehoert zu einer laengst
    // abgeschlossenen, ueberholten Animation und darf nichts mehr tun --
    // Timer koennen (anders als Tweens) nicht per `kill()` storniert werden.
    Int _animation_generation = 0;

    void _ready() override;
    static Vector3 grid_to_world(Int row, Int col);
    void snap_to(Int row, Int col, Int facing);
    void animate_to(Int row, Int col, Int facing, bool is_turn_only);
    Quaternion _target_quaternion(Int facing);
    void _on_animation_finished();
    void _on_watchdog_timeout(Int generation, Vector3 target_position, Quaternion target_quaternion);
};

}  // namespace ddd
