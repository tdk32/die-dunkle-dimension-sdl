// Uebersetzt aus scripts/death/death_service.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class CharacterData;
class DeathRequest;
class DeathResult;
class DeathState;

// Zentrale, alleinige Instanz, die ueber Spielertod entscheidet (siehe
// docs/death_architecture.md, Architekturregel "DeathService entscheidet
// über Tod"). Reine Logikklasse (kein Node, kein Signal, analog zu
// WorldTurnProcessor) -- der Aufrufer (GameStateData.request_death()) ist
// fuer die Signalauskopplung zustaendig.
//
// Doppelschutz: sobald death_state bereits DEAD ist, liefert jeder weitere
// Aufruf blocked_reason="already_dead" und veraendert nichts mehr -- damit
// kann Mehrfachschaden im selben oder einem Folgezug niemals ein zweites
// Todessignal ausloesen (siehe Aufgabenstellung "genau ein Death-Signal").
class DeathService : public RefCounted {
    DDD_CLASS(DeathService, RefCounted)
public:
    static Ref<DeathResult> check_and_apply(Ref<CharacterData> character, Ref<DeathState> death_state, Ref<DeathRequest> request);
};

}  // namespace ddd
