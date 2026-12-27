// Uebersetzt aus scripts/world/world_encounter_data.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

// Reine Datenklasse fuer eine konkrete, ausgeloeste Zufallsbegegnung.
// Wird von WorldEncounterRoller erzeugt und von GameState als
// `pending_encounter` gehalten (siehe docs/turn_and_encounter_system_analysis.md
// Abschnitt 2). Enthaelt keine Logik, keine Kampfmechanik.
class WorldEncounterData : public RefCounted {
    DDD_CLASS(WorldEncounterData, RefCounted)
public:
    String encounter_id;
    // -1 fuer terraingebundene Sonderbegegnungen ohne Original-Tabellenindex
    // (siehe WorldEnemyData.is_special_encounter_only).
    Int enemy_original_id = -1;
    String enemy_name;
    Int enemy_count = 1;
    // WorldTileTypes.Id-Wert des Feldes, auf dem die Begegnung ausgeloest wurde.
    Int terrain_id = -1;
    Vector2i world_position = Vector2i::ZERO;
    Int player_level = 1;
    // WorldTileTypes.TravelMode-Wert des Spielers zum Zeitpunkt der Begegnung.
    Int travel_mode = 0;
    bool is_special_encounter = false;
    // Freitext-Kennung fuer terraingebundene Sonderbegegnungen (z. B.
    // "MOORLEICHEN", "BRUECKENTROLLE", "WALDSCHRATE"), leer bei generischen
    // Begegnungen.
    String special_encounter_type;
    // Nachvollziehbarkeit der Zufallsentscheidung (z. B. gewuerfelte Werte je
    // Pruefschritt), rein diagnostisch, keine Spiellogik.
    Array source_rolls;
    // Szenenpfad, zu dem nach Abschluss/Debug-Abbruch der Begegnung
    // zurueckgekehrt werden soll (siehe GameState.complete_encounter_debug_return).
    String return_scene;
    // Original-Dungeon-Monsterindex (0-31, M=FNR(32)-1), NUR bei
    // Dungeon-Zufallskaempfen gesetzt (siehe DungeonEncounterService,
    // DungeonMonsterStats). -1 = kein Dungeon-Ursprung. EIGENER Indexraum,
    // NICHT identisch mit enemy_original_id (Weltkarten-/Kampfwertindex
    // 0-37) -- siehe docs/monster_catalog_id_space_analysis.md, niemals
    // vermischen.
    Int dungeon_monster_index = -1;
    // Index 0-37 in der Weltkarten-Kampfwerttabelle, NUR bei einem Kampf
    // gegen einen wandernden Weltkarten-Gegner gesetzt (WorldMonsterService,
    // siehe docs/world_map_monster_pursuit_analysis.md). -1 = anderer Ursprung.
    //
    // Eigenes Feld statt `enemy_original_id`, weil dieser Weg die Kampfgrafik
    // direkt ueber `original_graphic_id = index + 32` aufloest und NICHT ueber
    // das `project_encounter_mapping`, das nur die sechs benannten
    // Sonderbegegnungen kennt.
    Int world_monster_index = -1;
    // 1-basierte Dungeon-Gewoelbenummer zum Zeitpunkt der Begegnung, NUR bei
    // Dungeon-Zufallskaempfen gesetzt. Wird u.a. fuer die originalgetreue
    // ebenenabhaengige Goldformel benoetigt (siehe LootRollService.roll_dungeon_gold()).
    Int dungeon_level_number = -1;
    // Bereits vollstaendig aufgeloeste Kampfwerte (siehe
    // DungeonMonsterStats.get_stats()), NUR bei Dungeon-Zufallskaempfen
    // gesetzt. Wenn nicht leer, verwendet CombatState._build_enemy_actors()
    // diese Werte DIREKT statt der ueblichen enemy_name->CombatActorCatalog->
    // CombatEnemyStats-Aufloesungskette (Architekturregel "CombatState
    // erhaelt vollstaendige aufgeloeste Gegnerdaten", siehe
    // docs/dungeon_encounter_service_correction.md).
    Dictionary resolved_stats;

    void _init(String p_encounter_id = ""_s);
    String describe();
};

}  // namespace ddd
