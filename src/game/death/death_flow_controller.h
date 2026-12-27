// Uebersetzt aus scripts/death/death_flow_controller.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class DeathResult;
class DeathViewportSnapshot;
class GameStateData;
class RuntimeStateRebuildService;

// Autoload (siehe project.godot [autoload]) -- einzige Instanz, die
// GameStateData.death_triggered ueber die gesamte Laufzeit empfaengt,
// unabhaengig davon, welche Szene (Kampf/Weltkarte/Ort) gerade aktiv ist
// (siehe docs/death_return_to_title_flow.md). Verantwortlich fuer:
// 1. Tod empfangen, 2. aktuelle Szene kontrolliert abbauen (durch
// change_scene_to_file(), das die gesamte alte Szene inkl. aller Timer/
// Signalverbindungen freigibt), 3. Todesszene starten/abwarten,
// 4. Runtime ueber den bestehenden zentralen Rebuild-Pfad verwerfen,
// 5. BootController wieder auf das Startmenue setzen.
//
// Aendert niemals die Savegame-Datei (kein Autosave, kein Loeschen, siehe
// Architekturregeln).
class DeathFlowController : public Node {
    DDD_CLASS(DeathFlowController, Node)
public:
    inline static const String DEATH_SCENE_PATH = "res://scenes/death/death_scene.tscn"_s;
    inline static const String BOOT_SCENE_PATH = "res://scenes/boot/boot.tscn"_s;
    // Nr. 505: vor der Todesmeldung schreibt jeder Treiber erst noch das ganze
    // Statusfeld neu (`twna` Z. 530 `GOSUB466`, sonst `GOSUB10000`) -- so lange
    // steht die letzte Meldung ueber dem fertigen Bild. Am Original 0,71-0,76 s.
    static constexpr double STATUS_REDRAW_SECONDS = 0.74;

    // Fuer Tests deaktivierbar (dann muss die Todesszene von Hand instanziert
    // und finish_death_and_return_to_title() direkt aufgerufen werden --
    // analog zu BootController.change_scene_on_start).
    bool change_scene_on_death = true;
    Ref<RuntimeStateRebuildService> runtime_rebuild_service;
    Int transition_count = 0;
    String requested_death_scene_path;
    String requested_boot_scene_path;
    bool _handling_death = false;

    DeathFlowController();
    void _ready() override;
    void _connect_to_game_state();
    void _on_death_triggered(Ref<DeathResult> _result);
    Task<void> begin_death_flow();
    void _watch_for_death_scene(Ref<SceneTree> tree);
    Task<void> _let_the_last_turn_finish();
    double seconds_until_the_last_turn_is_over(Ref<Node> scene);
    Ref<DeathViewportSnapshot> capture_death_viewport(Ref<Node> scene = nullptr);
    void _connect_to_death_scene();
    void finish_death_and_return_to_title();
    bool discard_runtime(Ref<GameStateData> game_state);
    Ref<GameStateData> _get_game_state();
};

}  // namespace ddd
