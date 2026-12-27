// Uebersetzt aus scripts/savegame/save_load_controller.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class GameStateData;
class RuntimeStateRebuildService;
class SaveGameOperationResult;
class SaveGameRepository;
class SaveGameRestoreService;
class SaveGameSnapshotService;

class SaveLoadController : public Resource {
    DDD_CLASS(SaveLoadController, Resource)
public:
    Signal game_saved{this, "game_saved"_s};              // result
    Signal game_loaded{this, "game_loaded"_s};            // result
    Signal save_load_failed{this, "save_load_failed"_s};  // result

    Ref<SaveGameRepository> repository;
    Ref<SaveGameSnapshotService> snapshot_service;
    Ref<SaveGameRestoreService> restore_service;
    // ENTFERNT 2026-08-16 (Nr. 70.6): hier stand
    // `var conversation: SaveLoadConversation`. Die Klasse hielt einen eigenen
    // Dialogzustand mit dem erfundenen Text `"ABSPEICHERN?"` bereit, wurde aber
    // von keinem Produktivpfad gerufen -- nur von ihrer eigenen Testsuite. Der
    // echte Speicherdialog (twna Z. 460-465) liegt seit Nr. 70 in
    // `WorldMapView`. Toter Code, der aussieht wie die Sache selbst, ist eine
    // Falle fuer die naechste Sitzung.
    Int current_slot_id = 1;
    String last_save_time;
    String last_load_time;
    Ref<SaveGameOperationResult> last_result;

    SaveLoadController();
    Ref<SaveGameOperationResult> can_save(Ref<GameStateData> game_state, String context_id = ""_s);
    Ref<SaveGameOperationResult> save_game(Ref<GameStateData> game_state, String context_id = ""_s);
    Ref<SaveGameOperationResult> load_game_into(Ref<GameStateData> game_state);
    Ref<SaveGameOperationResult> load_game_with_rebuild(Ref<GameStateData> game_state, Ref<RuntimeStateRebuildService> rebuild_service);
};

}  // namespace ddd
