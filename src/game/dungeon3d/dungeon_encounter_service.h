// Uebersetzt aus scripts/dungeon3d/dungeon_encounter_service.gd
#pragma once

#include "engine/engine.h"
#include "game/dungeon3d/dungeon_monster_stats.h"

namespace ddd {

class CharacterData;
class WorldEncounterData;

// Zufallsbegegnung (Original Zeile 240, siehe
// docs/original_3d_dungeon_movement_and_turn_order.md Abschnitt 5,
// docs/dungeon_monster_to_combat_entry_mapping.md fuer die vollstaendige
// Herleitung). Wiederverwendet bewusst das zentrale Kampfsystem
// (GameStateData.begin_encounter() + scenes/combat/combat_field.tscn) --
// KEINE eigene Kampflogik, aber eine EIGENE Gegnerdatenquelle
// (DungeonMonsterStats), weil das Original fuer Dungeons eine eigene,
// von der Weltkarte unabhaengige 32-Eintraege-Kampfwerttabelle laedt
// (`DDD.ASSM`, nicht `DDD.CODE`).
//
// KORRIGIERT (siehe docs/dungeon_encounter_service_correction.md): Diese
// Klasse griff zuvor faelschlich auf WorldEnemyCatalog/world_enemies.json
// zu (den Weltkarten-Begegnungskatalog). Dessen `original_id` indiziert die
// 38-Eintraege-Weltkartentabelle, der hier benoetigte Dungeon-Index die
// 32-Eintraege-Tabelle aus `DDD.ASSM` -- **zwei verschiedene Tabellen**,
// deren gleiche Zahlen verschiedene Monster bezeichnen. Der damalige Filter
// `0 <= original_id <= 31` lief deshalb leer, und Dungeon-Zufallskaempfe
// loesten nie aus.
//
// *Praezisiert 2026-08-15:* Frueher stand hier als Begruendung, der
// Index-Raum sei „(34/36)" und liege damit ausserhalb 0-31. Das war nur
// der damalige Dateiinhalt. `world_enemies.json` fuehrt inzwischen auch
// 2, 22, 26 und 28 -- Werte INNERHALB 0-31. Die Trennung der beiden
// Kataloge haengt also nicht am Zahlenbereich, sondern daran, dass es
// verschiedene Tabellen sind; ein Zahlentreffer waere reiner Zufall und
// ergaebe das falsche Monster. Jetzt: direkter Wuerfelwurf ueber
// den vollen 0-31-Bereich (originalgetreu GLEICHVERTEILT, nicht nur unter
// bereits freigeschalteten Kandidaten -- ein Wurf auf eine noch nicht
// freigeschaltete ID ergibt wie im Original KEINE Begegnung, kein
// Neuwurf), danach direkte Aufloesung ueber DungeonMonsterStats.
class DungeonEncounterService : public RefCounted {
    DDD_CLASS(DungeonEncounterService, RefCounted)
public:
    static constexpr Int ENCOUNTER_CHANCE_DENOMINATOR = 4;  // FNR(4)=1 bei M (Schatzhoehle), FNR(5) bei P (Burg Kroloc)
    // INT(idx/4)<Ebene bei M, INT(idx/11)<Ebene bei P (Burg Kroloc), Zeile 240.
    static constexpr Int ENCOUNTER_LEVEL_DIVISOR = 4;
    static constexpr Int DUNGEON_MONSTER_COUNT = DungeonMonsterStats::MONSTER_COUNT;

    static bool should_trigger(Ref<RandomNumberGenerator> rng, Int denominator = ENCOUNTER_CHANCE_DENOMINATOR);
    static Ref<WorldEncounterData> build_encounter(
        Int dungeon_level_number, Ref<CharacterData> character, Vector2i grid_position_placeholder, Ref<RandomNumberGenerator> rng,
        Int level_divisor = ENCOUNTER_LEVEL_DIVISOR);
};

}  // namespace ddd
