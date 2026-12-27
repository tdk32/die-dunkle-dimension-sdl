// Uebersetzt aus scripts/world/world_enemy_catalog.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class WorldEnemyData;

// Zentrale Liste aller aktuell mit Terrain-/Ausloesebeleg modellierten
// Aussenwelt-Gegner (siehe docs/turn_and_encounter_system_analysis.md,
// Abschnitt 2.5). Enthaelt bewusst NUR die dort gelisteten sechs Gegner
// (2/34/36 Wasserbegegnung, 28/22/26 Sonderbegegnungen) -- kein
// Blindbefuellen der 38-Eintraege-Originaltabelle.
//
// Etikett korrigiert 2026-08-15 (Nr. 64): hier stand "fuenf" und "die
// vollstaendige (nicht rekonstruierte) 38-Eintraege-Originaltabelle
// (Abschnitt 2.2, als UNRESOLVED dokumentiert)". Beides ist ueberholt --
// data/enemies/world_enemies.json fuehrt sechs Eintraege, und die 38er-
// Tabelle ist seit 2026-08-09 vollstaendig rekonstruiert (siehe
// data/enemies/combat_enemy_stats.json, Tabellen 50596-50938, Namen aus
// DATA Z. 592/593; Abschnitt 2.2 sagt das im eigenen Nachtrag selbst).
// Den uebrigen 32 Eintraegen fehlt nicht der Index, sondern ein
// Terrain-/Ausloesebeleg fuer die Aussenwelt.
//
// Datenquelle: data/enemies/world_enemies.json (siehe AGENTS.md: "keine
// Zahlenwerte aus Tabellen fest im Programmcode einbauen"). Diese Klasse
// enthaelt nur noch Lade-/Nachschlagelogik, keine Gegnerwerte mehr.
//
// Bewusst kein static-var-Caching (siehe world_tile_types.gd fuer den
// dokumentierten Grund); die Liste wird bei jedem Aufruf frisch aus der
// JSON-Datei geladen.
class WorldEnemyCatalog : public RefCounted {
    DDD_CLASS(WorldEnemyCatalog, RefCounted)
public:
    // Tabellenindizes der Wasserbegegnung, alle drei aus der Namens-DATA-Zeile
    // Z. 592/593 und dem Code Z. 505-507 belegt (siehe
    // docs/mixed_enemy_groups_analysis.md Abschnitt 3.2):
    // 2 ist der Leittyp `K` (das Kartentile), 34/36 sind die Gruppenmitglieder.
    // Frueher hiess 34 hier "Piratenschiff" und 36 "Seeschlange" -- beides war aus
    // dem Handbuch geraten, solange die 38er-Tabelle als UNRESOLVED galt. Die
    // echte SEESCHLANGE ist Index 3 und kommt in diesem Zweig nicht vor.
    static constexpr Int ORIGINAL_ID_PIRATE_SHIP = 2;
    static constexpr Int ORIGINAL_ID_ROBBER = 34;
    static constexpr Int ORIGINAL_ID_WIZARD = 36;
    inline static const String SPECIAL_TYPE_MOOR_CORPSES = "MOORLEICHEN"_s;
    inline static const String SPECIAL_TYPE_BRIDGE_TROLLS = "BRÜCKENTROLLE"_s;
    inline static const String SPECIAL_TYPE_FOREST_SPRITES = "WALDSCHRATE"_s;
    inline static const String DATA_FILE_PATH = "res://data/enemies/world_enemies.json"_s;

    static TypedArray<Ref<WorldEnemyData>> build(String data_file_path = DATA_FILE_PATH);
    static Ref<WorldEnemyData> find_by_original_id(Int original_id);
    static bool is_special(Ref<WorldEnemyData> enemy);
    static String get_special_encounter_type_for(Ref<WorldEnemyData> enemy);
};

}  // namespace ddd
