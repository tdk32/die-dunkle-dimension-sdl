// Uebersetzt aus scripts/death/death_request.gd
#pragma once

#include "engine/engine.h"
#include "game/death/death_cause_data.h"

namespace ddd {

class CharacterData;

// Eingabestruktur fuer DeathService.check_and_apply(). Reine Datenklasse
// (siehe docs/death_architecture.md), kein Node, kein Signal.
class DeathRequest : public RefCounted {
    DDD_CLASS(DeathRequest, RefCounted)
public:
    Ref<CharacterData> character;
    Int cause = 0;
    // Frei waehlbare Kennung der ausloesenden Quelle (z.B. Gegner-Anzeigename
    // bei Cause.MONSTER, leer bei Gift/Hunger).
    String source_id;
    // Zusaetzlicher Diagnosekontext fuer das F3-Debugoverlay (z.B. "combat",
    // "world_turn", "poison_tick") -- keine Anzeigelogik.
    String source_context;
    // Bester bekannter Aussenwelt-Zugzaehler zum Zeitpunkt des Todes (Analyse
    // Abschnitt 2, Z. 529). `-1` bedeutet "nicht ermittelbar" (z.B. Kampftod --
    // der Kampf fuehrt keinen eigenen Aussenwelt-Zugzaehler, siehe
    // docs/death_scene_implementation.md "Bekannte Abweichungen").
    Int turns_played = -1;

    DeathRequest();
    void _init(
        Ref<CharacterData> p_character = nullptr, Int p_cause = DeathCauseData::Cause::NONE, String p_source_id = ""_s,
        String p_source_context = ""_s, Int p_turns_played = -1);
};

}  // namespace ddd
