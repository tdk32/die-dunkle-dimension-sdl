// Uebersetzt aus scripts/death/death_state.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class DeathResult;
class DeathViewportSnapshot;

// Zentraler Todeszustand fuer genau einen Runtime-Lauf (siehe
// docs/death_architecture.md). Lebt auf GameStateData.death_state, analog zu
// GameStateData.active_combat -- ueberlebt Szenenwechsel innerhalb eines
// Laufs, wird bei jedem Runtime-Neuaufbau (neues Spiel/Laden) durch eine
// frische Instanz ersetzt (siehe GameStateData.replace_runtime_state()).
// Reine Datenklasse, kein Node, kein Signal (das Signal lebt auf
// GameStateData, siehe death_triggered).
class DeathState : public RefCounted {
    DDD_CLASS(DeathState, RefCounted)
public:
    struct Status {
        static constexpr Int ALIVE = 0;
        static constexpr Int DEAD = 1;
    };

    Int status = Status::ALIVE;
    Int cause = 0;
    String source_id;
    String source_context;
    Int turns_played = -1;
    Int vitality_before = 0;
    Int vitality_after = 0;
    // Diagnosefelder fuer das F3-Debugoverlay (Aufgabenstufe 6). Werden von
    // GameStateData.request_death() anhand des Zustands VOR dem Todesausloeser
    // gesetzt (siehe dortige Dokumentation) -- rein informativ, keine eigene
    // Abbruchlogik.
    bool combat_aborted = false;
    bool conversation_aborted = false;
    bool world_turn_aborted = false;
    // Von DeathFlowController gesetzt (siehe scripts/death/death_flow_controller.gd).
    bool death_scene_active = false;
    bool return_to_title_pending = false;
    Ref<DeathResult> last_death_result;
    // Abweichung Nr. 290: der Kartenausschnitt, wie er im Augenblick des Todes
    // stand. Das Original wechselt den Bildschirm nicht (Z. 530/534) -- der Port
    // baut die Szene ab und braucht deshalb einen Abzug, den die Todesszene
    // wieder aufsetzt. Gefuellt von DeathFlowController.begin_death_flow(),
    // gelesen von DeathSceneController. Faellt mit dem Runtime-Neuaufbau weg wie
    // jedes andere Feld dieser Klasse.
    Ref<DeathViewportSnapshot> death_viewport_snapshot;
    // Erhoeht sich bei jedem tatsaechlich ausgeloesten Tod (Doppelschutz-
    // Diagnose fuer F3, siehe Aufgabenstufe 6 "last_death_interaction_id").
    Int last_death_interaction_id = 0;

    DeathState();
    bool is_alive();
    bool is_dead();
    String status_name();
};

}  // namespace ddd
